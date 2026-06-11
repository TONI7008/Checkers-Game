#ifndef MOVEVALIDATOR_H
#define MOVEVALIDATOR_H

#include <QObject>
#include <QPoint>

class Board;

#include "piece.h"    

class MoveValidator : public QObject
{
    Q_OBJECT
public:
    explicit MoveValidator(Board* board, QObject *parent = nullptr);
    ~MoveValidator();

    // Fonctions pour gérer les captures
    QVector<QPoint> getPossibleCaptures(Piece* piece);
    QVector<QPoint> getPossibleMoves(Piece* piece);
    QVector<QPair<Piece*,QPoint>> getPossibleMoves(Piece::player p);
    bool isCaptureMove(Piece* piece, int toRow, int toCol,
                       int capturedRow, int capturedCol);

    bool hasAvailableCaptures(Piece::player) const;
    bool hasAvailableCaptures(Piece* piece) const;

    QVector<Piece*> getPiecesWithCaptures(Piece::player p) const;
    

signals:
    void pieceCaptured(Piece* capturedPiece);

private:
    bool isValidPosition(int row, int col) const;
    bool isDarkSquare(int row, int col) const;
    bool isEmptySquare(int row, int col) const;
    bool isOpponentPiece(Piece* piece, int row, int col) const;
    Piece* pieceAt(int row, int col) const;

    // Fonctions de validation
    bool isValidSimpleMove(Piece* piece, int fromRow, int fromCol,
                           int toRow, int toCol);
    bool isValidCaptureMove(Piece* piece, int fromRow, int fromCol,
                            int toRow, int toCol,
                            int capturedRow, int capturedCol);
    

    Board* m_board=nullptr;


    friend class Board;
};

#endif // MOVEVALIDATOR_H
