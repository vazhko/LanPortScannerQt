#pragma once

#include <QHash>
#include <QIcon>
#include <QMainWindow>
#include <QProgressBar>
#include <QSoundEffect>
#include <QColor>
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
    struct HostInfo {
        QString hostName;
        QString macAddress;
        QString error;
        bool portOpen = false;
    };

    void setupConnections();
    void resetTable();
    void adjustTableHeaders();
    void appendMissingHosts();
    void appendHostRow(const QString &ip,
                       const QString &hostName,
                       const QString &macAddress,
                       bool open,
                       const QString &error,
                       const QIcon &changeIndicator,
                       const QString &indicatorTooltip,
                       int changeValue = 0);
    QIcon createLedIcon() const;
    QIcon createArrowIcon(const QColor &color, bool up) const;

private:
    Ui::MainWindow *ui;
    bool m_isScanning;
    bool m_showDifferences;
    bool m_hasPreviousResults;
    bool m_scanWasCancelled;
    QIcon m_ledIcon;
    QIcon m_arrowUpIcon;
    QIcon m_arrowDownIcon;
    QSoundEffect m_completionSound;
    QThread *m_workerThread;
    WorkerScanner *m_worker;
    QHash<QString, HostInfo> m_previousHosts;
    QHash<QString, HostInfo> m_currentHosts;
    QProgressBar *m_progressBar;
    int m_totalHosts;
    int m_scannedHosts;
};
