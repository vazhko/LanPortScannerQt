#pragma once

#include <QAtomicInt>
#include <QObject>
#include <QString>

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
    void hostScanned(const QString &ip, bool open, const QString &errorString, const QString &hostName);
    void scanFinished();

private:
    bool isHostReachable(const QString &ip, int timeoutMs);
    QString resolveHostName(const QString &ip);
    QAtomicInt m_cancelRequested;
};
