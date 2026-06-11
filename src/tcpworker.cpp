#include "tcpworker.hpp"
#include <QHostAddress>
#include <QNetworkInterface>
#include <QDebug>

TcpWorker::TcpWorker(QString host, quint16 port, QObject* parent)
    : QObject(parent), host_(std::move(host)), port_(port) {}

TcpWorker::~TcpWorker() {
    stop();
}

void TcpWorker::start() {
    if (host_.isEmpty()) {
        // SERVER role
        server_ = new QTcpServer(this);
        connect(server_, &QTcpServer::newConnection, this, &TcpWorker::onNewConnection);
        QString myIp;
        for (const QHostAddress &address : QNetworkInterface::allAddresses()) {
            if (address.protocol() == QAbstractSocket::IPv4Protocol && address != QHostAddress::LocalHost) {
                myIp = address.toString();
                break;
            }
        }

        if (!server_->listen(QHostAddress(myIp), port_)) {
            emit errorOccurred(QStringLiteral("Listen failed: %1").arg(server_->errorString()));
            return;
        }
        qInfo() << "[TCP] Listening on" << port_ << "with IP" << myIp;
    } else {
        // CLIENT role
        socket_ = new QTcpSocket(this);
        hookSocket(socket_);
        qInfo() << "[TCP] Connecting to" << host_ << ":" << port_;
        socket_->connectToHost(host_, port_);
    }
}

void TcpWorker::stop() {
    if (socket_) {
        socket_->disconnect(this);
        socket_->disconnectFromHost();
        socket_->deleteLater();
        socket_ = nullptr;
    }
    if (server_) {
        server_->close();
        server_->deleteLater();
        server_ = nullptr;
    }
    buffer_.clear();
    outbox_.clear();
}

void TcpWorker::sendBytes(const QByteArray& data) {
    qDebug() << "[TCP] Sending data:" << data;
    if (socket_ && socket_->state() == QAbstractSocket::ConnectedState) {
        if (socket_->write(data) < 0) {
            emit errorOccurred(QStringLiteral("write failed: %1").arg(socket_->errorString()));
            return;
        }
        socket_->flush();
    } else {
        // Not connected yet; queue and flush on connect
        outbox_.append(data);
    }
}

void TcpWorker::onNewConnection() {
    if (!server_) return;
    QTcpSocket* s = server_->nextPendingConnection();
    if (socket_) {
        // Already connected; close extra
        s->close();
        s->deleteLater();
        return;
    }
    socket_ = s;
    hookSocket(socket_);
    emit connected();
    flushOutbox();
}

void TcpWorker::onReadyRead() {
    buffer_.append(socket_->readAll());
    qDebug() << "[TCP] buffer data :" << buffer_;
    processBuffer();
}

void TcpWorker::onSocketError(QAbstractSocket::SocketError) {
    emit errorOccurred(socket_ ? socket_->errorString() : QStringLiteral("Socket error"));
}

void TcpWorker::onDisconnected() {
    emit disconnected();
    if (socket_) {
        socket_->deleteLater();
        socket_ = nullptr;
    }
}

void TcpWorker::hookSocket(QTcpSocket* s) {
    connect(s, &QTcpSocket::readyRead,     this, &TcpWorker::onReadyRead);
    connect(s, &QTcpSocket::disconnected,  this, &TcpWorker::onDisconnected);
    connect(s, &QTcpSocket::errorOccurred, this, &TcpWorker::onSocketError);
    connect(s, &QTcpSocket::connected,     this, &TcpWorker::connected);
}

void TcpWorker::processBuffer()
{
    // Split buffer by newline
    QList<QByteArray> parts = buffer_.split('\n');

    // We need at least 4 complete lines for one move
    if (parts.size() < 5)  // last part may be incomplete
        return;

    QList<int> nums;
    for (int i = 0; i < 4; ++i) {
        bool ok = false;
        int val = parts[i].toInt(&ok);
        if (!ok) {
            emit errorOccurred(QStringLiteral("Parse error (non-integer token)"));
            // Drop the bad line and resync
            buffer_.remove(0, parts[i].size() + 1);
            return;
        }
        nums << val;
    }

    // Remove consumed data (4 lines + 4 '\n')
    int consumed = 0;
    for (int i = 0; i < 4; ++i)
        consumed += parts[i].size() + 1;

    buffer_.remove(0, consumed);

    emit move(nums[0], nums[1], nums[2], nums[3]);
}


void TcpWorker::flushOutbox() {
    if (!socket_ || socket_->state() != QAbstractSocket::ConnectedState) return;
    while (!outbox_.isEmpty()) {
        const QByteArray data = outbox_.takeFirst();
        if (socket_->write(data) < 0) {
            emit errorOccurred(QStringLiteral("write failed during flush: %1").arg(socket_->errorString()));
            break;
        }
    }
    socket_->flush();
}
