#include "workerscanner.h"

#include <QTcpSocket>
#include <QAbstractSocket>
#include <QHostAddress>
#include <QHostInfo>
#include <QProcess>
#include <QStringList>
#include <QtConcurrent/QtConcurrent>

WorkerScanner::WorkerScanner(QObject *parent)
    : QObject(parent)
{
}

void WorkerScanner::scan(const QString &base,
                         int startHost,
                         int endHost,
                         quint16 port,
                         int timeoutMs)
{
    int from = qMin(startHost, endHost);
    int to   = qMax(startHost, endHost);
    QStringList hosts;
    hosts.reserve(to - from + 1);

    for (int host = from; host <= to; ++host) {
        hosts << QStringLiteral("%1%2").arg(base).arg(host);
    }

    QtConcurrent::blockingMap(hosts, [this, port, timeoutMs](const QString &ip) {
        if (!isHostReachable(ip, timeoutMs)) {
            return;
        }

        QTcpSocket socket;
        socket.connectToHost(ip, port);

        bool ok = socket.waitForConnected(timeoutMs);
        QString err;

        if (!ok) {
            err = socket.errorString();
        }

        const QString hostName = resolveHostName(ip);
        emit hostScanned(ip, ok, err, hostName);

        if (ok) {
            socket.disconnectFromHost();
            if (socket.state() != QAbstractSocket::UnconnectedState) {
                socket.waitForDisconnected(50);
            }
        } else {
            socket.abort();
        }
    });

    emit scanFinished();
}

bool WorkerScanner::isHostReachable(const QString &ip, int timeoutMs)
{
    QProcess ping;
#ifdef Q_OS_WIN
    const QStringList args = {
        QStringLiteral("-n"), QStringLiteral("1"),
        QStringLiteral("-w"), QString::number(timeoutMs),
        ip
    };
#else
    const int timeoutSec = qMax(1, (timeoutMs + 999) / 1000);
    const QStringList args = {
        QStringLiteral("-c"), QStringLiteral("1"),
        QStringLiteral("-W"), QString::number(timeoutSec),
        ip
    };
#endif

    ping.start(QStringLiteral("ping"), args);
    if (!ping.waitForStarted(timeoutMs)) {
        return false;
    }

    ping.waitForFinished(timeoutMs + 500);
    return (ping.state() == QProcess::NotRunning) && (ping.exitCode() == 0);
}

QString WorkerScanner::resolveHostName(const QString &ip)
{
    QHostInfo info = QHostInfo::fromName(QHostAddress(ip).toString());
    if (info.error() != QHostInfo::NoError) {
        return {};
    }

    if (!info.hostName().isEmpty() && info.hostName() != ip) {
        return info.hostName();
    }

    return {};
}
