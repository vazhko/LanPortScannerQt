#include "mainwindow.h"
#include "ui_mainwindow.h"
#include "workerscanner.h"

#include <QAbstractItemView>
#include <QHeaderView>
#include <QIcon>
#include <QMetaObject>
#include <QPainter>
#include <QPixmap>
#include <QTableWidgetItem>
#include <QThread>
#include <QUrl>
#include <Qt>

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent),
      ui(new Ui::MainWindow),
      m_isScanning(false),
      m_workerThread(new QThread(this)),
      m_worker(new WorkerScanner())
{
    ui->setupUi(this);
    m_ledIcon = createLedIcon();
    adjustTableHeaders();
    m_completionSound.setSource(
        QUrl(QStringLiteral("qrc:/sounds/CHIMES.WAV")));
    m_completionSound.setLoopCount(1);
    m_completionSound.setVolume(0.9);

    // Робітник працює в окремому потоці
    m_worker->moveToThread(m_workerThread);
    connect(m_workerThread, &QThread::finished, m_worker, &QObject::deleteLater);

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
    header->setSectionResizeMode(4, QHeaderView::Stretch);
}

void MainWindow::resetTable()
{
    ui->resultTable->setRowCount(0);
}

void MainWindow::onScanButtonClicked()
{
    if (m_isScanning) {
        m_worker->stopScan();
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

    const QString base = ui->baseSubnetEdit->text().trimmed();
    const int startHost = ui->startHostSpin->value();
    const int endHost = ui->endHostSpin->value();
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
    const int row = ui->resultTable->rowCount();
    ui->resultTable->insertRow(row);

    auto *ipItem = new QTableWidgetItem(ip);
    const QString hostDisplay = hostName.isEmpty() ? tr(" ") : hostName;
    auto *hostItem = new QTableWidgetItem(hostDisplay);
    const QString macDisplay = macAddress.isEmpty() ? tr(" ") : macAddress;
    auto *macItem = new QTableWidgetItem(macDisplay);
    auto *openItem = new QTableWidgetItem();
    if (open) {
        openItem->setIcon(m_ledIcon);
        openItem->setToolTip(tr("Порт відкритий"));
    }
    openItem->setTextAlignment(Qt::AlignCenter);
    auto *errItem = new QTableWidgetItem(errorString);

    ui->resultTable->setItem(row, 0, ipItem);
    ui->resultTable->setItem(row, 1, hostItem);
    ui->resultTable->setItem(row, 2, macItem);
    ui->resultTable->setItem(row, 3, openItem);
    ui->resultTable->setItem(row, 4, errItem);
}

void MainWindow::onScanFinished()
{
    const bool wasScanning = m_isScanning;
    m_isScanning = false;
    ui->scanButton->setText(tr("Сканувати"));
    ui->scanButton->setEnabled(true);

    if (wasScanning) {
        m_completionSound.play();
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
