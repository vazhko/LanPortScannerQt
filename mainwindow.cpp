#include "mainwindow.h"
#include "workerscanner.h"

#include <QApplication>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QIcon>
#include <QLabel>
#include <QLineEdit>
#include <QPainter>
#include <QPixmap>
#include <QPushButton>
#include <QSpinBox>
#include <QTableWidget>
#include <QThread>
#include <QVBoxLayout>

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent), m_baseSubnetEdit(nullptr), m_startHostSpin(nullptr),
      m_endHostSpin(nullptr), m_portSpin(nullptr), m_timeoutSpin(nullptr),
      m_scanButton(nullptr), m_table(nullptr), m_isScanning(false),
      m_workerThread(new QThread(this)), m_worker(new WorkerScanner()) {
  setupUi();
  m_ledIcon = createLedIcon();

  // Переносимо робітника в окремий потік
  m_worker->moveToThread(m_workerThread);

  // Завершення потоку при знищенні MainWindow
  connect(m_workerThread, &QThread::finished, m_worker, &QObject::deleteLater);

  setupConnections();

  m_workerThread->start();
}

MainWindow::~MainWindow() {
  m_worker->stopScan();
  m_workerThread->quit();
  m_workerThread->wait();
}

void MainWindow::setupUi() {
  auto *central = new QWidget(this);
  auto *mainLayout = new QVBoxLayout(central);

  // Панель налаштувань
  auto *settingsLayout = new QHBoxLayout();

  auto *baseLabel = new QLabel(tr("Базова підмережа:"), this);
  m_baseSubnetEdit = new QLineEdit(this);
  m_baseSubnetEdit->setText(QStringLiteral("192.168.1."));

  auto *fromLabel = new QLabel(tr("Хост від:"), this);
  m_startHostSpin = new QSpinBox(this);
  m_startHostSpin->setRange(1, 254);
  m_startHostSpin->setValue(1);

  auto *toLabel = new QLabel(tr("до:"), this);
  m_endHostSpin = new QSpinBox(this);
  m_endHostSpin->setRange(1, 254);
  m_endHostSpin->setValue(254);

  auto *portLabel = new QLabel(tr("Порт:"), this);
  m_portSpin = new QSpinBox(this);
  m_portSpin->setRange(1, 65535);
  m_portSpin->setValue(80);

  auto *timeoutLabel = new QLabel(tr("Timeout, мс:"), this);
  m_timeoutSpin = new QSpinBox(this);
  m_timeoutSpin->setRange(10, 10000);
  m_timeoutSpin->setValue(300);

  m_scanButton = new QPushButton(tr("Сканувати"), this);

  settingsLayout->addWidget(baseLabel);
  settingsLayout->addWidget(m_baseSubnetEdit);
  settingsLayout->addWidget(fromLabel);
  settingsLayout->addWidget(m_startHostSpin);
  settingsLayout->addWidget(toLabel);
  settingsLayout->addWidget(m_endHostSpin);
  settingsLayout->addWidget(portLabel);
  settingsLayout->addWidget(m_portSpin);
  settingsLayout->addWidget(timeoutLabel);
  settingsLayout->addWidget(m_timeoutSpin);
  settingsLayout->addWidget(m_scanButton);

  // Таблиця результатів
  m_table = new QTableWidget(this);
  m_table->setColumnCount(4);
  QStringList headers;
  headers << tr("IP") << tr("Назва хоста") << tr("Порт відкритий")
          << tr("Помилка");
  m_table->setHorizontalHeaderLabels(headers);
  m_table->horizontalHeader()->setSectionResizeMode(
      0, QHeaderView::ResizeToContents);
  m_table->horizontalHeader()->setSectionResizeMode(
      1, QHeaderView::ResizeToContents);
  m_table->horizontalHeader()->setSectionResizeMode(
      2, QHeaderView::ResizeToContents);
  m_table->horizontalHeader()->setSectionResizeMode(3, QHeaderView::Stretch);
  m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
  m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
  m_table->setSelectionMode(QAbstractItemView::SingleSelection);

  mainLayout->addLayout(settingsLayout);
  mainLayout->addWidget(m_table);

  setCentralWidget(central);
  setWindowTitle(tr("LAN Port Scanner (TCP-connect)"));
  resize(900, 500);
}

void MainWindow::setupConnections() {
  // Кнопка "Сканувати / Стоп"
  connect(m_scanButton, &QPushButton::clicked, this,
          &MainWindow::onScanButtonClicked);

  // Сигнали від робітника (через queued connection)
  connect(m_worker, &WorkerScanner::hostScanned, this,
          &MainWindow::onHostScanned, Qt::QueuedConnection);

  connect(m_worker, &WorkerScanner::scanFinished, this,
          &MainWindow::onScanFinished, Qt::QueuedConnection);
}

void MainWindow::resetTable() {
  m_table->setRowCount(0);
}

void MainWindow::onScanButtonClicked() {
  if (m_isScanning) {
    m_worker->stopScan();
    m_isScanning = false;
    m_scanButton->setText(tr("Сканувати"));
    m_scanButton->setEnabled(true);
    return;
  }

  startScan();
}

void MainWindow::startScan() {
  m_isScanning = true;
  m_scanButton->setText(tr("Стоп"));
  m_scanButton->setEnabled(true);
  resetTable();

  const QString base = m_baseSubnetEdit->text().trimmed();
  const int startHost = m_startHostSpin->value();
  const int endHost = m_endHostSpin->value();
  const quint16 port = static_cast<quint16>(m_portSpin->value());
  const int timeoutMs = m_timeoutSpin->value();

  // Викликаємо слот робітника в його потоці
  QMetaObject::invokeMethod(m_worker, "scan", Qt::QueuedConnection,
                            Q_ARG(QString, base), Q_ARG(int, startHost),
                            Q_ARG(int, endHost), Q_ARG(quint16, port),
                            Q_ARG(int, timeoutMs));
}

void MainWindow::onHostScanned(const QString &ip, bool open,
                               const QString &errorString,
                               const QString &hostName) {
  const int row = m_table->rowCount();
  m_table->insertRow(row);

  auto *ipItem = new QTableWidgetItem(ip);
  const QString hostDisplay = hostName.isEmpty() ? tr(" ") : hostName;
  auto *hostItem = new QTableWidgetItem(hostDisplay);
  auto *openItem = new QTableWidgetItem();
  if (open) {
    openItem->setIcon(m_ledIcon);
    openItem->setToolTip(tr("Порт відкритий"));
  }
  openItem->setTextAlignment(Qt::AlignCenter);
  auto *errItem = new QTableWidgetItem(errorString);

  m_table->setItem(row, 0, ipItem);
  m_table->setItem(row, 1, hostItem);
  m_table->setItem(row, 2, openItem);
  m_table->setItem(row, 3, errItem);
}

void MainWindow::onScanFinished() {
  m_isScanning = false;
  m_scanButton->setText(tr("Сканувати"));
  m_scanButton->setEnabled(true);
}

QIcon MainWindow::createLedIcon() const {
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
