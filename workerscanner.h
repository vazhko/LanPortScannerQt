#pragma once

#include <QAtomicInt>
#include <QObject>
#include <QString>

class QProcess;
class QTcpSocket;

class WorkerScanner : public QObject
{
    Q_OBJECT
public:
    explicit WorkerScanner(QObject *parent = nullptr);

public slots:
    void scan(const QString &base,
              int startHost,
              int endHost,
              quint16 port,
              int timeoutMs);
    void stopScan();

signals:
    void hostScanned(const QString &ip,
                     bool open,
                     const QString &errorString,
                     const QString &hostName,
                     const QString &macAddress);
    void scanFinished();

private:
    bool isHostReachable(const QString &ip, int timeoutMs);
    QString resolveHostName(const QString &ip);
    QString resolveMacAddress(const QString &ip);
    bool waitForConnected(QTcpSocket &socket, int timeoutMs);
    bool waitForDisconnected(QTcpSocket &socket, int timeoutMs);
    bool waitForProcess(QProcess &process, int timeoutMs);
    bool shouldStop() const { return m_cancelRequested.loadAcquire(); }

    QAtomicInt m_cancelRequested;
};
