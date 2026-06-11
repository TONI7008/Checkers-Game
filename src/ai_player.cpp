#include "ai_player.h"
#include "board.h"
#include <QDebug>
#include <algorithm>
#include <cmath>
#include <iostream>


// ============================================================================
// AIPlayerHelper Implementation
// ============================================================================

AIPlayerHelper::AIPlayerHelper(AIPlayer* aiPlayer, QObject* parent)
    : QThread(parent)
    , m_aiPlayer(aiPlayer)
    , m_stopRequested(false)
{

}

void AIPlayerHelper::stop()
{
    m_stopRequested = true;
}

void AIPlayerHelper::run()
{
    if (!m_aiPlayer) return;
    // Get current board state from AI player
    AIPlayer::BoardState currentState = m_aiPlayer->createBoardState();
    // Find best move using minimax

    Move bestMove = m_aiPlayer->findBestMove(currentState);

    if (!m_stopRequested && bestMove.isValid()) {
        emit moveReady(bestMove);
    }
}

// ============================================================================
// AIPlayer Implementation
// ============================================================================

AIPlayer::AIPlayer(Board* board, Piece::player aiPlayer, int depth, QObject* parent)
    : QObject(parent)
    , m_board(board)
    , m_helper(nullptr)
    , m_turnCheckTimer(new QTimer(this))
    , m_aiPlayer(aiPlayer)
    , m_opponentPlayer(aiPlayer == Piece::p1 ? Piece::p2 : Piece::p1)
    , m_maxDepth(depth)
    , m_rows(board->getRows())
    , m_cols(board->getCols())
    , m_turn(false)
    , m_stopRequested(false)

{
    // Connect timer to check turn periodically
    connect(m_turnCheckTimer, &QTimer::timeout, this, &AIPlayer::checkTurn);

    m_turnCheckTimer->start(100); // Check every 100ms

}

AIPlayer::~AIPlayer(){
    stop();
}

void AIPlayer::setDifficulty(int depth){

    m_maxDepth = qBound(1, depth, 10);

}

void AIPlayer::stop(){
    m_stopRequested = true;
    m_turnCheckTimer->stop();

    if (m_helper) {
        m_helper->stop();
        m_helper->wait();

        delete m_helper;

        m_helper = nullptr;
    }
}

void AIPlayer::setTurn(bool turn)
{
    m_turn = turn;
}

void AIPlayer::Wait(int ms)
{
    QEventLoop loop;
    QTimer::singleShot(ms, &loop, &QEventLoop::quit);
    loop.exec();
}

void AIPlayer::checkTurn()
{
    if (!m_turn || m_stopRequested) return;

    // If already computing, don't start another
    if (m_helper && m_helper->isRunning()) return;
    // Start thinking

    emit thinkingStarted();

    // Clean up old helper if exists
    if (m_helper) {
        delete m_helper;
    }
    // Create new helper thread
    m_helper = new AIPlayerHelper(this,nullptr);

    connect(m_helper, &AIPlayerHelper::moveReady, this, &AIPlayer::onMoveReady);
    connect(m_helper, &AIPlayerHelper::finished, this, &AIPlayer::thinkingFinished);

    m_helper->start(QThread::HighPriority);
}

void AIPlayer::onMoveReady(Move move){

    if (m_stopRequested || !move.isValid()) return;

    m_turn = false; // Turn consumed

    emit moveCalculated(move.fromRow, move.fromCol, move.toRow, move.toCol);
}

AIPlayer::BoardState AIPlayer::createBoardState()
{
    BoardState state(m_rows, QVector<PieceHandler>(m_cols));

    for (int row = 0; row < m_rows; ++row) {
        for (int col = 0; col < m_cols; ++col) {
            Piece* piece = m_board->pieceAt(row, col);
            if (piece) {
                state[row][col] = PieceHandler(row, col, piece->isKing(), piece->Player());

            } else {
                state[row][col] = PieceHandler();

            }
        }
    }

    return state;
}

AIPlayer::BoardState AIPlayer::cloneBoardState(const BoardState& original)
{
    return original; // QVector deep copy

}

Move AIPlayer::findBestMove(const BoardState& currentState)
{
    int bestScore = std::numeric_limits<int>::min();
    Move bestMove;
    QVector<Move> allMoves = getAllPossibleMoves(currentState, m_aiPlayer);

    if (allMoves.isEmpty()) {
        qDebug() << "AI: No legal moves available";
        return bestMove;
    }
    
    // Evaluate each possible move
    for (const Move& move : allMoves) {
        if (m_stopRequested) break;

        BoardState testBoard = cloneBoardState(currentState);
        simulateMove(testBoard, move);
        
        int score = minimax(testBoard, m_maxDepth - 1, false, 
                          std::numeric_limits<int>::min(), 
                          std::numeric_limits<int>::max());
        
        if (score > bestScore) {
            bestScore = score;
            bestMove = move;
        }
    }
    
    qDebug() << "AI: Best move score:" << bestScore 
             << "from (" << bestMove.fromRow << "," << bestMove.fromCol << ")"
             << "to (" << bestMove.toRow << "," << bestMove.toCol << ")";
    
    return bestMove;
}

int AIPlayer::minimax(const BoardState& board, int depth, bool maximizingPlayer, int alpha, int beta)
{
    if (depth == 0) {
        return evaluateBoard(board);
    }
    
    Piece::player currentPlayer = maximizingPlayer ? m_aiPlayer : m_opponentPlayer;
    QVector<Move> moves = getAllPossibleMoves(board, currentPlayer);

    // Terminal state: no moves available
    if (moves.isEmpty()) {
        return maximizingPlayer ? std::numeric_limits<int>::min() + 1000 : 
                                 std::numeric_limits<int>::max() - 1000;
    }

    if (maximizingPlayer) {
        int maxEval = std::numeric_limits<int>::min();

        for (const Move& move : moves) {

            BoardState testBoard = cloneBoardState(board);
            simulateMove(testBoard, move);

            int eval = minimax(testBoard, depth - 1, false, alpha, beta);
            maxEval = std::max(maxEval, eval);
            alpha = std::max(alpha, eval);
            if (beta <= alpha) break; // Alpha-beta pruning
        }
        return maxEval;

    } else {
        int minEval = std::numeric_limits<int>::max();
        
        for (const Move& move : moves) {
            if (m_stopRequested) break;
            BoardState testBoard = cloneBoardState(board);
            simulateMove(testBoard, move);

            int eval = minimax(testBoard, depth - 1, true, alpha, beta);
            minEval = std::min(minEval, eval);
            beta = std::min(beta, eval);

            if (beta <= alpha) break; // Alpha-beta pruning
        }
        return minEval;
    }
}


void AIPlayer::simulateMove(BoardState& board, const Move& move)
{
    PieceHandler piece = board[move.fromRow][move.fromCol];
    int fromRow = move.fromRow;
    int fromCol = move.fromCol;
    int toRow = move.toRow;
    int toCol = move.toCol;
    
    // Determine if this is a capture
    QVector<Move> capturesForPiece = getPossibleCapturesForPiece(board, piece);
    bool isCapture = false;
    
    for (const Move& captureMove : capturesForPiece) {
        if (captureMove.toRow == toRow && captureMove.toCol == toCol) {
            isCapture = true;
            break;
        }
    }
    
    if (isCapture) {
        // Find and remove the captured piece along the path
        int rowDir = (toRow > fromRow) ? 1 : -1;
        int colDir = (toCol > fromCol) ? 1 : -1;
        int distance = std::abs(toRow - fromRow);
        
        // Scan along the diagonal path to find the opponent piece
        for (int step = 1; step < distance; ++step) {
            int checkRow = fromRow + rowDir * step;
            int checkCol = fromCol + colDir * step;
            
            if (board[checkRow][checkCol].isValid() && 
                board[checkRow][checkCol].player != piece.player) {
                // Remove captured piece
                board[checkRow][checkCol] = PieceHandler();
                break; // Only one piece should be captured per move
            }
        }
    }
    
    // Execute Movement
    board[fromRow][fromCol] = PieceHandler();
    piece.row = toRow;
    piece.col = toCol;
    
    // King Promotion
    if (!piece.isKing) {
        if ((piece.player == Piece::p1 && toRow == m_rows - 1) ||
            (piece.player == Piece::p2 && toRow == 0)) {
            piece.isKing = true;
        }
    }
    
    board[toRow][toCol] = piece;
    
    // Handle chain captures - if this was a capture, check for more
    if (isCapture) {
        // Update piece position for next capture check
        PieceHandler movedPiece = board[toRow][toCol];
        QVector<Move> multiCaptures = getPossibleCapturesForPiece(board, movedPiece);
        
        if (!multiCaptures.isEmpty()) {
            // Forced chain capture - automatically take the first available capture
            // Note: In a real game, player chooses, but for simulation we take first
            simulateMove(board, multiCaptures.first());
            return;
        }
    }
    
    // No chain capture available - move is complete
    // (No player switching in simulation - handled by minimax alternating players)
}

int AIPlayer::evaluateBoard(const BoardState& board){
    int score = 0;
    // 1. Material evaluation
    int aiPieces = countPieces(board, m_aiPlayer, false);
    int aiKings = countPieces(board, m_aiPlayer, true);
    int oppPieces = countPieces(board, m_opponentPlayer, false);
    int oppKings = countPieces(board, m_opponentPlayer, true);

    score += (aiPieces - oppPieces) * PIECE_VALUE;
    score += (aiKings - oppKings) * KING_VALUE;

    // 2. Positional evaluation
    score += evaluatePosition(board, m_aiPlayer);
    score -= evaluatePosition(board, m_opponentPlayer);

    // 3. Mobility evaluation

    score += evaluateMobility(board, m_aiPlayer);
    score -= evaluateMobility(board, m_opponentPlayer);

    return score;

}


QVector<Move> AIPlayer::getAllPossibleMoves(const BoardState& board, Piece::player player)
{
    QVector<Move> allMoves;
    QVector<Move> allCaptures;
    
    // First, collect all captures
    for (int row = 0; row < m_rows; ++row) {
        for (int col = 0; col < m_cols; ++col) {
            const PieceHandler& piece = board[row][col];
            if (piece.isValid() && piece.player == player) {
                QVector<Move> captures = getPossibleCapturesForPiece(board, piece);
                allCaptures.append(captures);
            }
        }
    }
    
    // If captures exist, only return captures (forced capture rule)
    if (!allCaptures.isEmpty()) {
        return allCaptures;
    }
    
   // Otherwise, return all simple moves
    for (int row = 0; row < m_rows; ++row) {
        for (int col = 0; col < m_cols; ++col) {
            const PieceHandler& piece = board[row][col];
            if (piece.isValid() && piece.player == player) {
                QVector<Move> moves = getPossibleMovesForPiece(board, piece);
                allMoves.append(moves);
            }
        }
    }
    
    return allMoves;
}

QVector<Move> AIPlayer::getPossibleMovesForPiece(const BoardState& board, const PieceHandler& piece)
{
    QVector<Move> moves;

    if (piece.isKing) {
        // Kings can move multiple squares in all 4 diagonal directions
        QVector<QPair<int,int>> directions = {{-1,-1}, {-1,1}, {1,-1}, {1,1}};

        for (const auto& dir : directions) {
            int step = 1;
            while (true) {
                int toRow = piece.row + dir.first * step;
                int toCol = piece.col + dir.second * step;

                if (!isValidPosition(toRow, toCol)) break;
                if (!isEmptySquare(board, toRow, toCol)) break;
                
                moves.append(Move(piece.row, piece.col, toRow, toCol));
                step++;
            }
        }
    } else {
        // Regular pieces move one square diagonally forward
        int direction = (piece.player == Piece::p1) ? 1 : -1;
        QVector<int> colOffsets = {-1, 1};

        for (int colOffset : colOffsets) {
            int toRow = piece.row + direction;
            int toCol = piece.col + colOffset;

            if (isValidPosition(toRow, toCol) && isEmptySquare(board, toRow, toCol)) {
                moves.append(Move(piece.row, piece.col, toRow, toCol));
            }
        }
    }
    
    return moves;
}

QVector<Move> AIPlayer::getPossibleCapturesForPiece(const BoardState& board, const PieceHandler& piece)
{
    QVector<Move> captures;
    QVector<QPair<int,int>> directions = {{-1,-1}, {-1,1}, {1,-1}, {1,1}};

    if (piece.isKing) {
        // Kings can capture over multiple squares
        for (const auto& dir : directions) {
            int step = 1;
            bool foundOpponent = false;
            int opponentRow = -1, opponentCol = -1;
            
            // Scan for opponent piece
            while (true) {
                int scanRow = piece.row + dir.first * step;
                int scanCol = piece.col + dir.second * step;

                if (!isValidPosition(scanRow, scanCol)) break;
                
                if (!isEmptySquare(board, scanRow, scanCol)) {
                    if (!foundOpponent && isOpponent(board, scanRow, scanCol, piece.player)) {
                        foundOpponent = true;
                        opponentRow = scanRow;
                        opponentCol = scanCol;
                    } else {
                        break;

                    }
                }
                step++;
            }
            
            // If found opponent, check landing squares beyond
            if (foundOpponent) {
                int oppDist = std::max(std::abs(opponentRow - piece.row), 
                                      std::abs(opponentCol - piece.col));

                for (int landStep = oppDist + 1; landStep <= m_rows; ++landStep) {
                    int landRow = piece.row + dir.first * landStep;
                    int landCol = piece.col + dir.second * landStep;

                    if (!isValidPosition(landRow, landCol)) break;
                    if (isEmptySquare(board, landRow, landCol)) {
                        captures.append(Move(piece.row, piece.col, landRow, landCol));

                    } else {
                        break;
                    }
                }
            }
        }
    } else {
        // Regular pieces: standard 2-square jump
        for (const auto& dir : directions) {
            int midRow = piece.row + dir.first;
            int midCol = piece.col + dir.second;
            int toRow = piece.row + dir.first * 2;
            int toCol = piece.col + dir.second * 2;
            if (isValidPosition(toRow, toCol) && 
                isEmptySquare(board, toRow, toCol) &&
                isOpponent(board, midRow, midCol, piece.player)) {
                captures.append(Move(piece.row, piece.col, toRow, toCol));
            }
        }
    }
    return captures;
}

bool AIPlayer::isValidPosition(int row, int col) const
{
    return row >= 0 && row < m_rows && col >= 0 && col < m_cols;
}

bool AIPlayer::isEmptySquare(const BoardState& board, int row, int col) const
{
    return !board[row][col].isValid();
}

bool AIPlayer::isOpponent(const BoardState& board, int row, int col, Piece::player player) const
{
    const PieceHandler& piece = board[row][col];
    return piece.isValid() && piece.player != player;
}


int AIPlayer::countPieces(const BoardState& board, Piece::player player, bool kingsOnly)
{
    int count = 0;
    for (int row = 0; row < m_rows; ++row) {

        for (int col = 0; col < m_cols; ++col) {

            const PieceHandler& piece = board[row][col];

            if (piece.isValid() && piece.player == player) {
                if (!kingsOnly || piece.isKing) {
                    count++;
                }

            }
        }
    }
    return count;
}


int AIPlayer::evaluatePosition(const BoardState& board, Piece::player player)
{
    int positionScore = 0;
    for (int row = 0; row < m_rows; ++row) {
        for (int col = 0; col < m_cols; ++col) {
            const PieceHandler& piece = board[row][col];
            if (piece.isValid() && piece.player == player) {
                // Advancement bonus
                int advancementBonus = (player == Piece::p1) ? row : (m_rows - 1 - row);
                positionScore += advancementBonus * POSITION_BONUS;
                
                // Edge penalty
                if (col == 0 || col == m_cols - 1) {
                    positionScore += EDGE_PENALTY;
                }
                
                // Center bonus
                int centerDistance = std::abs(col - m_cols / 2);
                if (centerDistance <= 1) {
                    positionScore += CENTER_BONUS;
                }
            }
        }
    }

    return positionScore;
}

int AIPlayer::evaluateMobility(const BoardState& board, Piece::player player){
    QVector<Move> moves = getAllPossibleMoves(board, player);
    return moves.size() * MOBILITY_BONUS;

}