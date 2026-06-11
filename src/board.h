#ifndef BOARD_H
#define BOARD_H

#include <QWidget>
#include <QVector>
#include <QMouseEvent>
#include <QPainter>
#include <QGridLayout>
#include <QEasingCurve>
#include <QPropertyAnimation>

#include "piece.h"
#include "movevalidator.h"

struct Move;

class Board : public QWidget
{
    Q_OBJECT

public:
    enum ratio{
        r8x8, // 8x8
        r10x10 //10x10

    };
    enum gamePlayMode{
        PvP, // Player vs Player
        PvE, // Player vs Engine
        EvE // Engine vs Engine
    };

    explicit Board(ratio, QWidget *parent = nullptr);
    explicit Board(QWidget *parent = nullptr); // requis pour la promotion dans Qt Designer
    ~Board();
    
    // Gestion des pièces
    Piece* addPiece(Piece::player p,QColor color, int row, int col);
    bool addPiece(Piece* piece, int row, int col);
    void movePiece(Piece* piece, int toRow, int toCol,bool silent=false,bool animate=true);
    void removePiece(int row, int col);
    void removePiece(Piece* piece);
    Piece* pieceAt(int row, int col) const;
    bool isGameOver();

    
    // Configuration
    void setSquareSize(int size);
    void setColors(const QColor& light, const QColor& dark);
    void setCurrentPlayer(Piece::player player) { m_currentPlayer = player; }
    void startGame(Piece::player first);
    void clearBoard();
    void setGamePlayMode(gamePlayMode mode);
    void setMoveAnimationDuration(int ms) { m_moveAnimationDuration = qMax(0, ms); }
    int moveAnimationDuration() const { return m_moveAnimationDuration; }
    // Inverse les couleurs des camps : p1 (haut) noir et p2 (bas) blanc.
    // Pris en compte au prochain repeuplement (clearBoard / updateRatio).
    void setInvertedColors(bool inverted) { m_invertedColors = inverted; }
    bool invertedColors() const { return m_invertedColors; }
    
    
    // Getters
    int getRows() const { return m_rows; }
    int getCols() const { return m_cols; }
    Piece::player getCurrentPlayer() const { return m_currentPlayer; }
    QSize getBoardSize() const;
    QPoint boardToPixel(int row, int col) const;
    QPoint pixelToBoard(const QPoint& pixelPos) const;
    ratio getRatio() const;
    MoveValidator* getValidator() { return m_validator; }
    Move lastMove();


    // Logique de jeu
    void clearSelection();
    Piece* getSelectedPiece() const;
    QPoint getPiecePosition(Piece* piece) const;
    void handleClick(int row, int col);

    Piece::player winner() const;

signals:
    void squareClicked(int row, int col);
    void pieceSelected(Piece* piece, int row, int col);
    void pieceMoved(Piece* piece, int fromRow, int fromCol, int toRow, int toCol,bool isCapture);
    void pieceCaptured(Piece* capturedPiece);
    void playerChanged(Piece::player newPlayer);

protected:
    void paintEvent(QPaintEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;


private:
    Piece::player m_currentPlayer=Piece::player::None;
    Piece::player m_winner=Piece::player::None;
    gamePlayMode m_gamePlayMode=PvE;
    QList<Move> lastMoves;
    bool firstMove=true;
    // Dimensions du plateau
    ratio m_ratio;
    int m_rows;
    int m_cols;
    int m_squareSize;
    int offsetX=0;
    int offsetY=0;
    QEasingCurve m_moveEasingCurve=QEasingCurve::InOutQuad;
    int m_moveAnimationDuration=250;
    bool m_invertedColors=false;
    bool m_dirty=false;              // un coup a été joué depuis le dernier peuplement
    bool m_populatedInverted=false;  // inversion des couleurs au dernier peuplement
    // Couleurs
    QColor m_lightColor;
    QColor m_darkColor;
    
    // Grille de pièces
    QVector<QVector<Piece*>> m_board;
    
    // Calculs
    void calculateSquareSize();
    void updatePiecePositions(bool animate=true);
    
    // Dessin
    void drawBoard(QPainter& painter);
    void drawSquares(QPainter& painter);
    
    // Pièce sélectionnée
    Piece* m_selectedPiece=nullptr;
    MoveValidator* m_validator=nullptr;
    void updateRatio();
    QVector<Piece *> getPlayerPieces(Piece::player player) const;
    void switchPlayer(bool silent=false);

    friend class MoveValidator;
};

#endif // BOARD_H
