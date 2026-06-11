#ifndef CHECKERSWIDGET_H
#define CHECKERSWIDGET_H

#include <QWidget>
#include "twidget.h"
#include "piece.h"

class bWidget;
class Board;
class AIPlayer;
class SearchWidget;
class Dispatcher;

QT_BEGIN_NAMESPACE
namespace Ui {
class checkersWidget;
}
QT_END_NAMESPACE

class checkersWidget : public TWidget
{
    Q_OBJECT

public:
    explicit checkersWidget(QWidget *parent = nullptr);
    ~checkersWidget() override;

private:
    enum class GameMode { None, PvP, PvE, EvE };

    Ui::checkersWidget *ui;
    Board* m_Board=nullptr;
    GameMode m_mode=GameMode::None;
    AIPlayer* m_AIPlayer=nullptr;
    AIPlayer* m_AIPlayer_2=nullptr;
    SearchWidget* m_sWidget=nullptr;
    Dispatcher* m_dispatcher=nullptr;
    bWidget* m_overlayPanel=nullptr;  // panneau de fin de partie
    QWidget* m_overlayDim=nullptr;    // voile sombre derrière le panneau

    void initbWidget();
    void restart();
    void showGameOver(const QString& message);
    void hideGameOver();
    void restartCurrentMode();
    void updateModeButtons();
    void updateSwatches();
    void startPvP();
    void startPvE();
    void startEvE();
    void checkGameOver();
    void onPlayerChanged(Piece::player newPlayer);
    void setupNetworkPlayer(QString ip, quint16 port);
    void handleCalculatedMove(int fR, int fC, int tR, int tC);
    void handleMoveReceived(int fR, int fC, int tR, int tC);
    void updatePieceCounts();
};
#endif // CHECKERSWIDGET_H
