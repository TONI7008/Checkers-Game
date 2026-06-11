#ifndef SEARCHWIDGET_H
#define SEARCHWIDGET_H

#include <QWidget>

namespace Ui {
class SearchWidget;
}



class SearchWidget : public QWidget
{
    Q_OBJECT

public:
    explicit SearchWidget(QWidget *parent = nullptr);
    ~SearchWidget();

    void search();
signals:
    void foundOpponent(QString,quint16);
    void searchStarted();
    void searchFailed();

private:
    Ui::SearchWidget *ui;

    void handleData(QThread);

};

#endif // SEARCHWIDGET_H
