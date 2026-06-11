#include <QObject>
#include <QTcpServer>
#include <QTcpSocket>
#include <QByteArray>

class TcpWorker : public QObject
{
    Q_OBJECT
public:
    TcpWorker(QString host, quint16 port, QObject* parent = nullptr);
    ~TcpWorker() override;

public slots:
    void start();                    // create server or connect as client
    void stop();                     // close sockets/cleanup
    void sendBytes(const QByteArray& data); // immediate send (queue until connected if needed)

signals:
    void move(int fromR,int fromC,int toR,int toC);
    void connected();
    void disconnected();
    void errorOccurred(const QString&);

private slots:
    void onNewConnection();
    void onReadyRead();
    void onSocketError(QAbstractSocket::SocketError);
    void onDisconnected();

private:
    void hookSocket(QTcpSocket* s);
    void processBuffer();
    void flushOutbox();

private:
    QString host_;
    quint16 port_;
    QTcpServer* server_ = nullptr;
    QTcpSocket* socket_ = nullptr;

    QByteArray buffer_;
    QList<QByteArray> outbox_; // holds messages if send happens before connection
};
