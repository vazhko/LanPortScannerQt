#pragma once

#include <QIcon>
#include <QMainWindow>
#include <QSoundEffect>
#include <QString>

class QThread;
class WorkerScanner;

namespace Ui {
class MainWindow;
}

class MainWindow : public QMainWindow
{
    Q_OBJECT
public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;

private slots:
    void startScan();
    void onScanButtonClicked();
    void onHostScanned(const QString &ip,
                       bool open,
                       const QString &errorString,
                       const QString &hostName,
                       const QString &macAddress);
    void onScanFinished();

private:
    void setupConnections();
    void resetTable();
    void adjustTableHeaders();
    QIcon createLedIcon() const;

private:
    Ui::MainWindow *ui;
    bool m_isScanning;
    QIcon m_ledIcon;
    QSoundEffect m_completionSound;
    QThread *m_workerThread;
    WorkerScanner *m_worker;
};
