#include "searchwidget.h"
#include "ui_searchwidget.h"
#include <QRegularExpressionValidator>
#include <QLineEdit>
#include <QThread>
#include "dispatcher.h"


SearchWidget::SearchWidget(QWidget *parent)
    : QWidget(parent)
    , ui(new Ui::SearchWidget)
{
    ui->setupUi(this);

    ui->searchLineEdit->setText("");

    // 2. Set the Validator (The logic)
    // This Regex ensures each octet is between 0 and 255.
    QString octet = "(?:[0-1]?[0-9]?[0-9]|2[0-4][0-9]|25[0-5])";
    QRegularExpression ipRegex("^" + octet + "\\." + octet + "\\." + octet + "\\." + octet + "$");
    QRegularExpressionValidator *validator = new QRegularExpressionValidator(ipRegex, this);

    ui->searchLineEdit->setValidator(validator);

    connect(ui->searchButton,&QPushButton::clicked,this,&SearchWidget::search);
}

SearchWidget::~SearchWidget()
{
    delete ui;
}

void SearchWidget::search()
{
    ui->searchButton->setEnabled(false);
    emit searchStarted();

    QThread* thread = new QThread(nullptr);
    Searcher* s = new Searcher();
    s->moveToThread(thread);

    // 2. DISCONNECT logic: Handle the data signal
    // We use a QueuedConnection to ensure data crosses the thread boundary safely
    connect(s, &Searcher::data, this, [this, thread, s](const QString ip, const int port){
        ui->searchButton->setEnabled(true);
        // Once we find an opponent, stop listening to this worker
        if(ip.isEmpty() && port == 0){
            // Échec : notifié via le signal, affiché dans l'UI principale
            emit searchFailed();
        }else{
            emit foundOpponent(ip, port);
        }
        qDebug() << "ip: "<< ip <<" port:"<<port;

        disconnect(s, &Searcher::data, this, nullptr);
        thread->quit();
    }, Qt::QueuedConnection);

    // 3. Proper Startup: Use a signal to start the search IN the new thread
    connect(thread, &QThread::started, s, [s, this](){
        s->search(ui->searchLineEdit->text());
    });

    // 4. Clean up everything when finished
    connect(thread, &QThread::finished, s, &QObject::deleteLater);
    connect(thread, &QThread::finished, thread, &QObject::deleteLater);

    thread->start();
}

void SearchWidget::handleData(QThread)
{

}

