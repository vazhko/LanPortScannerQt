#pragma once

#include <QIcon>
#include <QMainWindow>
#include <QString>

class QLineEdit;
class QSpinBox;
class QPushButton;
class QTableWidget;
class QThread;

class WorkerScanner;

class MainWindow : public QMainWindow
{
    Q_OBJECT
public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;

private slots:
    void startScan();
    void onScanButtonClicked();
    void onHostScanned(const QString &ip, bool open, const QString &errorString, const QString &hostName);
    void onScanFinished();

private:
    void setupUi();
    void setupConnections();
    void resetTable();
    QIcon createLedIcon() const;

private:
    QLineEdit   *m_baseSubnetEdit;
    QSpinBox    *m_startHostSpin;
    QSpinBox    *m_endHostSpin;
    QSpinBox    *m_portSpin;
    QSpinBox    *m_timeoutSpin;
    QPushButton *m_scanButton;
    QTableWidget *m_table;
    bool m_isScanning;
    QIcon m_ledIcon;

    QThread      *m_workerThread;
    WorkerScanner *m_worker;
};
