#include <QDataStream>
#include <QEventLoop>
#include <QTimer>
#include <QDateTime>
#include <QElapsedTimer>
#include <QNetworkDatagram>
#include <QHostAddress>
#include <QNetworkInterface>
#include "tcpworker.hpp"
#include "dispatcher.h"

Dispatcher::Dispatcher(const QString &host, quint16 port, QObject *parent)
    : QThread(parent), host_(host), port_(port)
{
}

Dispatcher::~Dispatcher()
{
    if (isRunning()) {
        if (worker_) {
            QMetaObject::invokeMethod(worker_, "stop", Qt::BlockingQueuedConnection);
        }
        quit();
        wait();
    }
}

void Dispatcher::run()
{
    // Create the worker INSIDE the thread
    worker_ = new TcpWorker(host_, port_);
    worker_->moveToThread(this);

    // Forward worker signals to outside listeners
    connect(worker_, &TcpWorker::move, this, &Dispatcher::move);
    connect(worker_, &TcpWorker::connected, this, &Dispatcher::connected);
    connect(worker_, &TcpWorker::disconnected, this, &Dispatcher::disconnected);
    connect(worker_, &TcpWorker::errorOccurred, this, &Dispatcher::errorOccurred);

    // Start the worker after the event loop begins
    QMetaObject::invokeMethod(worker_, "start", Qt::QueuedConnection);

    exec(); // thread event loop

    if (worker_) {
        worker_->deleteLater();
        worker_ = nullptr;
    }
}

void Dispatcher::sendData(const Move& m)
{
    // Serialize as ASCII with newline framing
    QByteArray data;
    data += QByteArray::number(m.fromRow) + '\n';
    data += QByteArray::number(m.fromCol) + '\n';
    data += QByteArray::number(m.toRow)  + '\n';
    data += QByteArray::number(m.toCol)  + '\n';

    if (worker_) {
        QMetaObject::invokeMethod(worker_, "sendBytes",
                                  Qt::QueuedConnection,
                                  Q_ARG(QByteArray, data));
    } else {
        qWarning() << "[Dispatcher] sendData called before thread started; call start() first.";
    }
}

void Dispatcher::Wait(int ms)
{
    QEventLoop loop;
    QTimer::singleShot(ms, &loop, &QEventLoop::quit);
    loop.exec();
}

bool Searcher::iAmServer(const QString& myIp, const QString& peerIp) {
    return QHostAddress(myIp).toIPv4Address() < QHostAddress(peerIp).toIPv4Address();
}

void Searcher::search(QString targetIp)
{
    m_Usocket = new QUdpSocket(this);
    // Allow multiple apps to bind same discovery port locally
    if (!m_Usocket->bind(5000, QUdpSocket::ShareAddress | QUdpSocket::ReuseAddressHint)) {
        qWarning() << "UDP bind failed:" << m_Usocket->errorString();
        emit data("", 0);
        m_Usocket->deleteLater();
        m_Usocket = nullptr;
        return;
    }

    // Find our IPv4
    QString myIp;
    for (const QHostAddress &address : QNetworkInterface::allAddresses()) {
        if (address.protocol() == QAbstractSocket::IPv4Protocol && address != QHostAddress::LocalHost) {
            myIp = address.toString();
            break;
        }
    }
    const quint16 GAME_PORT = 5001; // your TCP game port
    QByteArray message = "CHECKERSV1|" + myIp.toUtf8() + "|" + QByteArray::number(GAME_PORT);

    QElapsedTimer total;
    total.start();
    found = false;
    QString opponentIp;

    // search up to 10s
    while (total.elapsed() < 5000) {
        // LISTEN window (~500ms slice)
        qint64 sliceStart = QDateTime::currentMSecsSinceEpoch();
        while (QDateTime::currentMSecsSinceEpoch() - sliceStart < 500) {
            while (m_Usocket->hasPendingDatagrams()) {
                QNetworkDatagram d = m_Usocket->receiveDatagram();
                const QString payload = QString::fromUtf8(d.data());
                if (!payload.startsWith("CHECKERSV1|")) continue;

                const QStringList parts = payload.split('|');
                if (parts.size() < 3) continue;
                const QString peerIp = parts.at(1);
                const int peerGamePort = parts.at(2).toInt();

                if (peerIp == myIp) continue; // ignore own broadcast

                if (targetIp.isEmpty() || peerIp == targetIp) {
                    opponentIp = peerIp;
                    found = true;

                    // Immediately send unicast hello back to peer (optional but helpful)
                    m_Usocket->writeDatagram(message, d.senderAddress(), d.senderPort());
                    // Also: we can break here; but we keep listening in grace period
                    break;
                }
            }
            Dispatcher::Wait(10);
        }

        // Broadcast presence (whether found or not)
        m_Usocket->writeDatagram(message, QHostAddress::Broadcast, 5000);

        if (found) break;
    }

    // *** GRACE PERIOD: keep advertising for 2 more seconds so the other side catches us ***
    if (found) {
        QElapsedTimer grace; grace.start();
        while (grace.elapsed() < 2000) {
            // keep sending both broadcast and unicast hello to the discovered peer
            m_Usocket->writeDatagram(message, QHostAddress::Broadcast, 5000);
            if (!opponentIp.isEmpty()) {
                m_Usocket->writeDatagram(message, QHostAddress(opponentIp), 5000);
            }
            // still process any incoming (optional)
            QElapsedTimer slice; slice.start();
            while (slice.elapsed() < 200) {
                if (m_Usocket->hasPendingDatagrams())
                    (void)m_Usocket->receiveDatagram();
                Dispatcher::Wait(10);
            }
        }
        if(iAmServer(myIp, opponentIp)) {
           emit data(QString(), GAME_PORT);
        }else{
            emit data(opponentIp, GAME_PORT);
        }
    } else {
        emit data("", 0);
    }

    m_Usocket->deleteLater();
    m_Usocket = nullptr;
}