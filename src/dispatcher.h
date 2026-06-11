#ifndef DISPATCHER_H
#define DISPATCHER_H

#include <QThread>
#include <QObject>
#include <QByteArray>
#include <QUdpSocket>
#include "struct.hpp"   // defines struct Move { int fromRow, fromCol, toRow, toCol; }

class TcpWorker; // forward declaration

class Dispatcher : public QThread
{
    Q_OBJECT
public:
    // If host == "", we act as TCP server (listen) on port.
    // If host != "", we act as TCP client and connect to host:port.
    explicit Dispatcher(const QString &host, quint16 port, QObject *parent = nullptr);
    ~Dispatcher() override;

    // Send immediately (or queue until connected if not ready yet)
    void sendData(const Move& m);

    // Utility wait (kept because Searcher may still call it)
    static void Wait(int ms);

signals:
    void move(int fromR, int fromC, int toR, int toC);
    void connected();
    void disconnected();
    void errorOccurred(const QString &errorString);

protected:
    void run() override;

private:
    TcpWorker* worker_ = nullptr;  // lives in the worker thread
    QString host_;
    quint16 port_;
};


// ------------------- UDP Searcher --------------------
class Searcher : public QObject
{
    Q_OBJECT
public:
    Searcher() {}
    ~Searcher() {}
    void search(QString ip = QString());
    static bool iAmServer(const QString& myIp, const QString& peerIp);


signals:
    void data(const QString ip,const int port);

private:
    QByteArray m_data;
    QUdpSocket* m_Usocket=nullptr;
    bool found=false;
};

#endif // DISPATCHER_H