#include "workerscanner.h"

#include <QTcpSocket>
#include <QAbstractSocket>
#include <QElapsedTimer>
#include <QHostAddress>
#include <QHostInfo>
#include <QProcess>
#include <QRegularExpression>
#include <QStringList>
#include <QtConcurrent/QtConcurrent>

WorkerScanner::WorkerScanner(QObject *parent)
    : QObject(parent),
      m_cancelRequested(0)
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

    m_cancelRequested.storeRelease(0);

    QtConcurrent::blockingMap(hosts, [this, port, timeoutMs](const QString &ip) {
        if (shouldStop()) {
            return;
        }

        if (!isHostReachable(ip, timeoutMs)) {
            return;
        }

        if (shouldStop()) {
            return;
        }

        QTcpSocket socket;
        socket.connectToHost(ip, port);

        const bool ok = waitForConnected(socket, timeoutMs);
        if (shouldStop() && !ok) {
            return;
        }

        QString err;
        if (!ok) {
            err = socket.errorString();
        }

        const QString hostName = resolveHostName(ip);
        const QString macAddress = resolveMacAddress(ip);
        emit hostScanned(ip, ok, err, hostName, macAddress);

        if (ok) {
            socket.disconnectFromHost();
            if (socket.state() != QAbstractSocket::UnconnectedState) {
                waitForDisconnected(socket, 500);
            }
        } else {
            socket.abort();
        }
    });

    emit scanFinished();
}

void WorkerScanner::stopScan()
{
    m_cancelRequested.storeRelease(1);
}

bool WorkerScanner::isHostReachable(const QString &ip, int timeoutMs)
{
    if (shouldStop()) {
        return false;
    }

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
    if (!ping.waitForStarted(250)) {
        return false;
    }

    if (!waitForProcess(ping, timeoutMs + 500)) {
        return false;
    }

    return true;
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

QString WorkerScanner::resolveMacAddress(const QString &ip)
{
    if (shouldStop()) {
        return {};
    }

    QProcess arp;
#ifdef Q_OS_WIN
    const QStringList args = {
        QStringLiteral("-a"),
        ip
    };
#else
    const QStringList args = {
        QStringLiteral("-n"),
        ip
    };
#endif

    arp.start(QStringLiteral("arp"), args);
    if (!arp.waitForStarted(250)) {
        return {};
    }

    waitForProcess(arp, 1500);
    if (shouldStop()) {
        return {};
    }

    const QString output = arp.readAllStandardOutput();
    static const QRegularExpression macRe(QStringLiteral("([0-9A-Fa-f]{2}(?:[:-][0-9A-Fa-f]{2}){5})"));
    const QRegularExpressionMatch match = macRe.match(output);
    if (!match.hasMatch()) {
        return {};
    }

    QString macAddress = match.captured(1).toUpper();
    macAddress.replace(QStringLiteral("-"), QStringLiteral(":"));
    return macAddress;
}

bool WorkerScanner::waitForConnected(QTcpSocket &socket, int timeoutMs)
{
    const int interval = 50;
    QElapsedTimer timer;
    timer.start();

    while (timer.elapsed() < timeoutMs) {
        if (socket.waitForConnected(interval)) {
            return true;
        }

        if (shouldStop()) {
            socket.abort();
            return false;
        }

        if (socket.state() == QAbstractSocket::UnconnectedState) {
            break;
        }
    }

    return socket.state() == QAbstractSocket::ConnectedState;
}

bool WorkerScanner::waitForDisconnected(QTcpSocket &socket, int timeoutMs)
{
    const int interval = 50;
    QElapsedTimer timer;
    timer.start();

    while (timer.elapsed() < timeoutMs) {
        if (socket.waitForDisconnected(interval)) {
            return true;
        }

        if (shouldStop()) {
            socket.abort();
            return false;
        }
    }

    return socket.state() == QAbstractSocket::UnconnectedState;
}

bool WorkerScanner::waitForProcess(QProcess &process, int timeoutMs)
{
    const int interval = 50;
    int elapsed = 0;

    while (elapsed < timeoutMs) {
        if (process.waitForFinished(interval)) {
            break;
        }

        elapsed += interval;

        if (shouldStop()) {
            process.kill();
            return false;
        }
    }

    if (shouldStop()) {
        process.kill();
        return false;
    }

    return (process.state() == QProcess::NotRunning) && (process.exitCode() == 0);
}
