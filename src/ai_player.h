#ifndef AI_PLAYER_H
#define AI_PLAYER_H

#include <QObject>
#include <QThread>
#include <QVector>
#include <QPair>
#include <QPoint>
#include <QEventLoop>
#include <QTimer>
#include <limits>
#include "struct.hpp"

class Board; // Forward declaration


// Forward declaration

class AIPlayer;
// Helper thread that does the actual computation
class AIPlayerHelper : public QThread

{

    Q_OBJECT    
public:
    explicit AIPlayerHelper(AIPlayer* aiPlayer, QObject* parent = nullptr);
    void stop();    
signals:

    void moveReady(Move move);
    
protected:
    void run() override;
    
private:
    AIPlayer* m_aiPlayer;
    bool m_stopRequested;
};

// Main AI Player class (QObject, lives in GUI thread)
class AIPlayer : public QObject

{
    Q_OBJECT
    
public:

    explicit AIPlayer(Board* board, Piece::player aiPlayer, int depth = 4, QObject* parent = nullptr);

    ~AIPlayer();

    void setDifficulty(int depth);
    void stop();
    void setTurn(bool turn);
    Piece::player getPlayer() const { return m_aiPlayer; }

    // Board state representation
    using BoardState = QVector<QVector<PieceHandler>>;

signals:
    void moveCalculated(int fromRow, int fromCol, int toRow, int toCol);
    void thinkingStarted();
    void thinkingFinished();

private slots:
    void onMoveReady(Move move);
    void checkTurn();

private:
    // Main AI functions (called by helper thread)
    Move findBestMove(const BoardState& currentState);
    int minimax(const BoardState& board, int depth, bool maximizingPlayer, int alpha, int beta);
    // Board state management
    BoardState createBoardState();
    BoardState cloneBoardState(const BoardState& original);
    void simulateMove(BoardState& board, const Move& move);
    QVector<Move> getAllPossibleMoves(const BoardState& board, Piece::player player);

    // Move generation helpers
    QVector<Move> getPossibleMovesForPiece(const BoardState& board, const PieceHandler& piece);
    QVector<Move> getPossibleCapturesForPiece(const BoardState& board, const PieceHandler& piece);
    bool isValidPosition(int row, int col) const;
    bool isEmptySquare(const BoardState& board, int row, int col) const;
    bool isOpponent(const BoardState& board, int row, int col, Piece::player player) const;

    // Evaluation functions
    int evaluateBoard(const BoardState& board);
    int countPieces(const BoardState& board, Piece::player player, bool kingsOnly = false);
    int evaluatePosition(const BoardState& board, Piece::player player);
    int evaluateMobility(const BoardState& board, Piece::player player);

    // Utility
    void Wait(int ms);

    // Member variables
    Board* m_board;
    AIPlayerHelper* m_helper;
    QTimer* m_turnCheckTimer;

    Piece::player m_aiPlayer;
    Piece::player m_opponentPlayer;
    int m_maxDepth;
    int m_rows;
    int m_cols;
    bool m_turn;
    bool m_stopRequested;
    // Evaluation weights

    static constexpr int PIECE_VALUE = 100;
    static constexpr int KING_VALUE = 300;
    static constexpr int POSITION_BONUS = 5;
    static constexpr int MOBILITY_BONUS = 3;
    static constexpr int EDGE_PENALTY = -10;
    static constexpr int CENTER_BONUS = 10;

    friend class AIPlayerHelper;
};

#endif // AI_PLAYER_H