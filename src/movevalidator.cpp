#include "movevalidator.h"
#include "board.h"
#include "piece.h"
#include <cmath>

MoveValidator::MoveValidator(Board* board, QObject *parent)
    : QObject(parent), m_board(board) {
}

MoveValidator::~MoveValidator() {
}

// Returns all valid moves (simple or captures) for a piece
QVector<QPoint> MoveValidator::getPossibleMoves(Piece* piece) {
    QVector<QPoint> moves;
    if (!piece) return moves;

    QPoint currentPos = m_board->getPiecePosition(piece);
    int fromRow = currentPos.x();
    int fromCol = currentPos.y();

    if (!isValidPosition(fromRow, fromCol)) return moves;

    // 1. Check for Captures (High Priority in Checkers)
    QVector<QPoint> captures = getPossibleCaptures(piece);
    if (!captures.isEmpty()) {
        return captures; 
    }
    
    // 2. Check for Simple Moves (no captures available)
    if (piece->isKing()) {
        // Kings can move multiple squares diagonally
        QVector<QPoint> directions = {QPoint(-1, -1), QPoint(-1, 1), QPoint(1, -1), QPoint(1, 1)};
        for (const QPoint& dir : directions) {
            int step = 1;
            while (true) {
                int toRow = fromRow + dir.x() * step;
                int toCol = fromCol + dir.y() * step;
                if (!isValidPosition(toRow, toCol)) break;
                if (isEmptySquare(toRow, toCol)) {
                    moves.append(QPoint(toRow, toCol));
                } else {
                    break; // Hit a piece, stop in this direction
                }
                step++;
            }
        }
        return moves;
    } else {
        // Regular pieces move one square diagonally forward
        QVector<QPoint> directions;
        directions << (piece->Player() == Piece::p1 ? QPoint(1, -1) : QPoint(-1, -1));
        directions << (piece->Player() == Piece::p1 ? QPoint(1, 1) : QPoint(-1, 1));

        for (const QPoint& dir : directions) {
            int toRow = fromRow + dir.x();
            int toCol = fromCol + dir.y();
            if (isValidPosition(toRow, toCol) && isEmptySquare(toRow, toCol)) {
                moves.append(QPoint(toRow, toCol));
            }
        }
        return moves;
    } 
}

QVector<QPoint> MoveValidator::getPossibleCaptures(Piece* piece) {
    QVector<QPoint> captures;
    QPoint currentPos = m_board->getPiecePosition(piece);
    int fromRow = currentPos.x();
    int fromCol = currentPos.y();

    // All 4 diagonal directions for capture checking
    QVector<QPoint> directions = {QPoint(-1, -1), QPoint(-1, 1), QPoint(1, -1), QPoint(1, 1)};

    if (piece->isKing()) {
        // Kings can capture over multiple squares and land anywhere beyond the captured piece
        for (const QPoint& dir : directions) {
            int step = 1;
            bool foundOpponent = false;
            int opponentRow = -1;
            int opponentCol = -1;
            
            // Scan along the diagonal to find an opponent piece
            while (true) {
                int scanRow = fromRow + dir.x() * step;
                int scanCol = fromCol + dir.y() * step;
                
                if (!isValidPosition(scanRow, scanCol)) break;
                
                if (!isEmptySquare(scanRow, scanCol)) {
                    if (!foundOpponent && isOpponentPiece(piece, scanRow, scanCol)) {
                        // Found the first opponent piece
                        foundOpponent = true;
                        opponentRow = scanRow;
                        opponentCol = scanCol;
                    } else {
                        // Hit another piece (either second opponent or friendly piece)
                        break;
                    }
                }
                step++;
            }
            
            // If we found exactly one opponent, check all valid landing squares beyond it
            if (foundOpponent) {
                // Calculate where the opponent is relative to our starting position
                int opponentDistance = std::max(std::abs(opponentRow - fromRow), 
                                               std::abs(opponentCol - fromCol));
                
                // Check all squares beyond the opponent
                for (int landStep = opponentDistance + 1; landStep <= 10; ++landStep) {
                    int landRow = fromRow + dir.x() * landStep;
                    int landCol = fromCol + dir.y() * landStep;
                    
                    if (!isValidPosition(landRow, landCol)) break;
                    
                    if (isEmptySquare(landRow, landCol)) {
                        captures.append(QPoint(landRow, landCol));
                    } else {
                        // Hit another piece, can't land here or beyond
                        break;
                    }
                }
            }
        }
    } else {
        // Regular pieces: standard 2-square jump capture
        for (const QPoint& dir : directions) {
            int midRow = fromRow + dir.x();
            int midCol = fromCol + dir.y();
            int toRow = fromRow + dir.x() * 2;
            int toCol = fromCol + dir.y() * 2;

            if (isValidCaptureMove(piece, fromRow, fromCol, toRow, toCol, midRow, midCol)) {
                captures.append(QPoint(toRow, toCol));
            }
        }
    }

    return captures;
}

bool MoveValidator::isValidCaptureMove(Piece* piece, int fromRow, int fromCol, 
                                       int toRow, int toCol, int midRow, int midCol) {
    if (!isValidPosition(toRow, toCol) || !isEmptySquare(toRow, toCol)) return false;
    if (!isOpponentPiece(piece, midRow, midCol)) return false;
    
    // Ensure it's a 2-step diagonal
    return (std::abs(toRow - fromRow) == 2 && std::abs(toCol - fromCol) == 2);
}

// --- Helper Functions ---
bool MoveValidator::isValidPosition(int row, int col) const {
    return (row >= 0 && row < m_board->getRows() && col >= 0 && col < m_board->getCols());
}

bool MoveValidator::isDarkSquare(int row, int col) const {
    return ((row + col) % 2 == 1);
}

bool MoveValidator::isEmptySquare(int row, int col) const {
    return (m_board->pieceAt(row, col) == nullptr);
}

bool MoveValidator::isOpponentPiece(Piece* piece, int row, int col) const {
    Piece* target = m_board->pieceAt(row, col);
    return (target != nullptr && target->Player() != piece->Player());
}

QVector<QPair<Piece*,QPoint>> MoveValidator::getPossibleMoves(Piece::player player) {
    QVector<QPair<Piece*,QPoint>> allMoves;
    for (int row = 0; row < m_board->getRows(); ++row) {
        for (int col = 0; col < m_board->getCols(); ++col) {
            Piece* piece = m_board->pieceAt(row, col);
            if (piece && piece->Player() == player) {
                QVector<QPoint> moves = getPossibleMoves(piece);
                for (const QPoint& move : moves) {
                    allMoves.append(qMakePair(piece, move));
                }
            }
        }
    }
    return allMoves;
}

bool MoveValidator::hasAvailableCaptures(Piece::player player) const
{
    if (!m_board) return false;
    
    for (int row = 0; row < m_board->getRows(); ++row) {
        for (int col = 0; col < m_board->getCols(); ++col) {
            Piece* piece = m_board->pieceAt(row, col);
            if (piece && piece->Player() == player) {
                if (hasAvailableCaptures(piece)) {
                    return true;
                }
            }
        }
    }
    return false;
}

bool MoveValidator::hasAvailableCaptures(Piece* piece) const
{
    if (!piece) return false;
    
    // We need to temporarily cast away const to call getPossibleCaptures
    // This is safe because getPossibleCaptures doesn't modify the validator
    MoveValidator* nonConstThis = const_cast<MoveValidator*>(this);
    QVector<QPoint> captures = nonConstThis->getPossibleCaptures(piece);
    
    return !captures.isEmpty();
}


QVector<Piece*> MoveValidator::getPiecesWithCaptures(Piece::player player) const
{
    QVector<Piece*> piecesWithCaptures;
    
    if (!m_board) return piecesWithCaptures;
    
    for (int row = 0; row < m_board->getRows(); ++row) {
        for (int col = 0; col < m_board->getCols(); ++col) {
            Piece* piece = m_board->pieceAt(row, col);
            if (piece && piece->Player() == player) {
                if (hasAvailableCaptures(piece)) {
                    piecesWithCaptures.append(piece);
                }
            }
        }
    }
    
    return piecesWithCaptures;
}