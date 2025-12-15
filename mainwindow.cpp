#include "mainwindow.h"
#include "ui_mainwindow.h"
#include "workerscanner.h"

#include <QAbstractItemView>
#include <QAbstractSocket>
#include <QHeaderView>
#include <QIcon>
#include <QMetaObject>
#include <QPainter>
#include <QPixmap>
#include <QProgressBar>
#include <QStatusBar>
#include <QTableWidgetItem>
#include <QThread>
#include <QUrl>
#include <Qt>
#include <QColor>
#include <QHostAddress>
#include <QPolygon>

// Спеціальний айтем для сортування колонок, які показують лише іконки.
class IconSortItem : public QTableWidgetItem
{
public:
    explicit IconSortItem(int sortValue)
        : QTableWidgetItem()
        , m_sortValue(sortValue)
    {
    }

    IconSortItem(const QIcon &icon, const QString &tooltip, int sortValue)
        : QTableWidgetItem(icon, QString())
        , m_sortValue(sortValue)
    {
        if (!tooltip.isEmpty()) {
            setToolTip(tooltip);
        }
    }

    bool operator<(const QTableWidgetItem &other) const override
    {
        if (const auto *otherItem = dynamic_cast<const IconSortItem *>(&other)) {
            return m_sortValue < otherItem->m_sortValue;
        }
        return QTableWidgetItem::operator<(other);
    }

private:
    int m_sortValue;
};

class IpSortItem : public QTableWidgetItem
{
public:
    explicit IpSortItem(const QString &text)
        : QTableWidgetItem(text)
        , m_value(ipToInt(text))
    {
    }

    bool operator<(const QTableWidgetItem &other) const override
    {
        if (const auto *otherItem = dynamic_cast<const IpSortItem *>(&other)) {
            return m_value < otherItem->m_value;
        }
        return QTableWidgetItem::operator<(other);
    }

private:
    static quint32 ipToInt(const QString &text)
    {
        QHostAddress address(text);
        if (address.protocol() == QAbstractSocket::IPv4Protocol) {
            return address.toIPv4Address();
        }

        return 0;
    }

    quint32 m_value;
};

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent),
      ui(new Ui::MainWindow),
      m_isScanning(false),
      m_showDifferences(false),
      m_hasPreviousResults(false),
      m_scanWasCancelled(false),
      m_completionSound(this),
      m_progressBar(new QProgressBar(this)),
      m_totalHosts(0),
      m_scannedHosts(0),
      m_workerThread(new QThread(this)),
      m_worker(new WorkerScanner())
{
    ui->setupUi(this);
    m_ledIcon = createLedIcon();
    m_arrowUpIcon = createArrowIcon(QColor(Qt::green), true);
    m_arrowDownIcon = createArrowIcon(QColor(Qt::red), false);
    adjustTableHeaders();
    m_completionSound.setSource(
        QUrl(QStringLiteral("qrc:/sounds/CHIMES.WAV")));
    m_completionSound.setLoopCount(1);
    m_completionSound.setVolume(0.9);

    // Робітник працює в окремому потоці
    m_worker->moveToThread(m_workerThread);
    connect(m_workerThread, &QThread::finished, m_worker, &QObject::deleteLater);

    statusBar()->addPermanentWidget(m_progressBar);
    m_progressBar->setVisible(false);
    m_progressBar->setMinimum(0);
    m_progressBar->setMaximum(1);
    m_progressBar->setValue(0);
    m_progressBar->setFormat(tr("%v/%m"));

    setupConnections();

    m_workerThread->start();
}

MainWindow::~MainWindow()
{
    m_worker->stopScan();
    m_workerThread->quit();
    m_workerThread->wait();
    delete ui;
}

void MainWindow::setupConnections()
{
    connect(ui->scanButton, &QPushButton::clicked, this,
            &MainWindow::onScanButtonClicked);

    connect(m_worker, &WorkerScanner::hostScanned, this,
            &MainWindow::onHostScanned, Qt::QueuedConnection);

    connect(m_worker, &WorkerScanner::scanFinished, this,
            &MainWindow::onScanFinished, Qt::QueuedConnection);
}

void MainWindow::adjustTableHeaders()
{
    ui->resultTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    ui->resultTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    ui->resultTable->setSelectionMode(QAbstractItemView::SingleSelection);

    auto *header = ui->resultTable->horizontalHeader();
    header->setSectionResizeMode(QHeaderView::Interactive);
    header->setSectionResizeMode(5, QHeaderView::Stretch);
    const int defaultSize = header->defaultSectionSize();
    header->resizeSection(1, defaultSize * 3 / 2);
    header->resizeSection(2, defaultSize * 3 / 2);
    ui->resultTable->setSortingEnabled(true);
    header->setSortIndicator(0, Qt::DescendingOrder);
}

void MainWindow::resetTable()
{
    ui->resultTable->setSortingEnabled(false);
    ui->resultTable->setRowCount(0);
}

void MainWindow::onScanButtonClicked()
{
    if (m_isScanning) {
        m_worker->stopScan();
        m_scanWasCancelled = true;
        m_isScanning = false;
        ui->scanButton->setText(tr("Сканувати"));
        ui->scanButton->setEnabled(true);
        return;
    }

    startScan();
}

void MainWindow::startScan()
{
    m_isScanning = true;
    ui->scanButton->setText(tr("Стоп"));
    ui->scanButton->setEnabled(true);
    resetTable();
    m_showDifferences = m_hasPreviousResults;
    m_scanWasCancelled = false;
    m_currentHosts.clear();

    const QString base = ui->baseSubnetEdit->text().trimmed();
    const int startHost = ui->startHostSpin->value();
    const int endHost = ui->endHostSpin->value();
    const int hostFrom = qMin(startHost, endHost);
    const int hostTo = qMax(startHost, endHost);
    m_totalHosts = qMax(1, hostTo - hostFrom + 1);
    m_scannedHosts = 0;
    m_progressBar->setRange(0, m_totalHosts);
    m_progressBar->setValue(0);
    m_progressBar->setFormat(tr("%v/%m"));
    m_progressBar->setVisible(true);
    statusBar()->showMessage(
        tr("Сканування %1/%2").arg(m_scannedHosts).arg(m_totalHosts));
    const quint16 port = static_cast<quint16>(ui->portSpin->value());
    const int timeoutMs = ui->timeoutSpin->value();

    QMetaObject::invokeMethod(m_worker, "scan", Qt::QueuedConnection,
                              Q_ARG(QString, base), Q_ARG(int, startHost),
                              Q_ARG(int, endHost), Q_ARG(quint16, port),
                              Q_ARG(int, timeoutMs));
}

void MainWindow::onHostScanned(const QString &ip,
                               bool open,
                               const QString &errorString,
                               const QString &hostName,
                               const QString &macAddress)
{
    const bool shouldHighlightNew = m_showDifferences &&
        !m_previousHosts.contains(ip);
    const QIcon &changeIndicator = shouldHighlightNew ? m_arrowUpIcon : QIcon();
    const QString tooltip = shouldHighlightNew ? tr("Новий хост") : QString();
    const int changeValue = shouldHighlightNew ? 1 : 0;
    appendHostRow(ip, hostName, macAddress, open, errorString,
                  changeIndicator, tooltip, changeValue);

    HostInfo info;
    info.hostName = hostName;
    info.macAddress = macAddress;
    info.error = errorString;
    info.portOpen = open;
    m_currentHosts.insert(ip, info);
    ++m_scannedHosts;
    m_progressBar->setValue(qMin(m_totalHosts, m_scannedHosts));
    statusBar()->showMessage(
        tr("Скановано %1 з %2").arg(m_scannedHosts).arg(m_totalHosts));
}

void MainWindow::onScanFinished()
{
    const bool wasScanning = m_isScanning;
    m_isScanning = false;
    ui->scanButton->setText(tr("Сканувати"));
    ui->scanButton->setEnabled(true);
    m_progressBar->setVisible(false);
    statusBar()->clearMessage();

    if (wasScanning && !m_scanWasCancelled) {
        m_completionSound.play();
    }

    ui->resultTable->setSortingEnabled(true);

    if (!m_scanWasCancelled) {
        appendMissingHosts();
        m_previousHosts = m_currentHosts;
        m_hasPreviousResults = true;
        ui->resultTable->sortItems(0, Qt::DescendingOrder);
        ui->resultTable->horizontalHeader()->setSortIndicator(0,
                                                               Qt::DescendingOrder);
    }
}

QIcon MainWindow::createLedIcon() const
{
    constexpr int size = 12;
    QPixmap pixmap(size, size);
    pixmap.fill(Qt::transparent);

    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.setBrush(Qt::green);
    painter.setPen(Qt::NoPen);
    painter.drawEllipse(1, 1, size - 2, size - 2);

    return QIcon(pixmap);
}

void MainWindow::appendMissingHosts()
{
    if (m_previousHosts.isEmpty()) {
        return;
    }

    for (auto it = m_previousHosts.constBegin(); it != m_previousHosts.constEnd();
         ++it) {
        if (m_currentHosts.contains(it.key())) {
            continue;
        }

        appendHostRow(it.key(),
                      it.value().hostName,
                      it.value().macAddress,
                      false,
                      tr("Хост відсутній у новому скануванні"),
                      m_arrowDownIcon,
                      tr("Хост зник"),
                      -1);
    }
}

void MainWindow::appendHostRow(const QString &ip,
                               const QString &hostName,
                               const QString &macAddress,
                               bool open,
                               const QString &error,
                               const QIcon &changeIndicator,
                               const QString &indicatorTooltip,
                               int changeValue)
{
    const int row = ui->resultTable->rowCount();
    ui->resultTable->insertRow(row);

    auto *ipItem = new IpSortItem(ip);
    const QString hostDisplay = hostName.isEmpty() ? tr(" ") : hostName;
    auto *hostItem = new QTableWidgetItem(hostDisplay);
    const QString macDisplay = macAddress.isEmpty() ? tr(" ") : macAddress;
    auto *macItem = new QTableWidgetItem(macDisplay);

    auto openTooltip = open ? tr("Порт відкритий") : QString();
    auto *openItem =
        new IconSortItem(open ? m_ledIcon : QIcon(), openTooltip, open ? 1 : 0);
    openItem->setTextAlignment(Qt::AlignCenter);

    auto *changeItem =
        new IconSortItem(changeIndicator, indicatorTooltip, changeValue);
    changeItem->setTextAlignment(Qt::AlignCenter);

    const QString errorDisplay = error.isEmpty() ? tr(" ") : error;
    auto *errItem = new QTableWidgetItem(errorDisplay);

    ui->resultTable->setItem(row, 0, ipItem);
    ui->resultTable->setItem(row, 1, hostItem);
    ui->resultTable->setItem(row, 2, macItem);
    ui->resultTable->setItem(row, 3, openItem);
    ui->resultTable->setItem(row, 4, changeItem);
    ui->resultTable->setItem(row, 5, errItem);
}

QIcon MainWindow::createArrowIcon(const QColor &color, bool up) const
{
    constexpr int size = 14;
    const int margin = 3;
    QPixmap pixmap(size, size);
    pixmap.fill(Qt::transparent);

    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.setBrush(color);
    painter.setPen(Qt::NoPen);

    QPolygon polygon;
    if (up) {
        polygon << QPoint(size / 2, margin) << QPoint(size - margin, size - margin)
                << QPoint(margin, size - margin);
    } else {
        polygon << QPoint(margin, margin) << QPoint(size - margin, margin)
                << QPoint(size / 2, size - margin);
    }
    painter.drawPolygon(polygon);

    return QIcon(pixmap);
}
