#include "board.h"
#include <QDebug>
#include <QPainterPath>
#include <algorithm>
#include <iostream>

#include "struct.hpp"

Board::Board(ratio r, QWidget *parent)
    : QWidget(parent)
    , m_ratio(r)
    , m_squareSize(50)
    , m_lightColor(QColor(236, 222, 199))
    , m_darkColor(QColor(110, 76, 48))
    , m_selectedPiece(nullptr)
{

    m_validator=new MoveValidator(this);
    updateRatio();
    
    // Configuration du widget
    setMinimumSize(m_cols * 50, m_rows * 50);
    
    // Calculer la taille initiale des cases
    calculateSquareSize();

    setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Expanding);
    
}

Board::Board(QWidget *parent)
    : Board(r10x10, parent)
{
}

Board::~Board()
{
    clearBoard();
    delete m_validator;
}


void Board::updateRatio()
{
    const QColor p1Color = m_invertedColors ? QColor(Qt::black) : QColor(Qt::white);
    const QColor p2Color = m_invertedColors ? QColor(Qt::white) : QColor(Qt::black);

    switch (m_ratio) {
    case r8x8:
        // Initialiser la grille

        m_rows=m_cols=8;
        m_board.resize(m_rows);
        for (int i = 0; i < m_rows; ++i) {
            m_board[i].resize(m_cols, nullptr);
        }

        for (int col = 0; col < 8; col += 2) {
            addPiece(Piece::player::p1,p1Color, 0, col + 1); // Rangée 1
            addPiece(Piece::player::p1,p1Color, 1, col);     // Rangée 2
            addPiece(Piece::player::p1,p1Color, 2, col + 1); // Rangée 3
        }

        // Ajouter des pièces pour le joueur 2 (noir)
        for (int col = 0; col < 8; col += 2) {
            addPiece(Piece::player::p2,p2Color, 5, col + 1); // Rangée 6
            addPiece(Piece::player::p2,p2Color, 6, col);     // Rangée 7
            addPiece(Piece::player::p2,p2Color, 7, col + 1); // Rangée 8
        }
        break;
    case r10x10:
        // Initialiser la grille
        m_rows=m_cols=10;
        m_board.resize(m_rows);
        for (int i = 0; i < m_rows; ++i) {
            m_board[i].resize(m_cols, nullptr);
        }

        for (int col = 0; col < 10; col += 2) {
            addPiece(Piece::player::p1,p1Color, 0, col + 1); // Rangée 1
            addPiece(Piece::player::p1,p1Color, 1, col);     // Rangée 2
            addPiece(Piece::player::p1,p1Color, 2, col + 1); // Rangée 3
            addPiece(Piece::player::p1,p1Color, 3, col); // Rangée 4
        }

        // Ajouter des pièces pour le joueur 2 (noir)
        for (int col = 0; col < 10; col += 2) {
            addPiece(Piece::player::p2,p2Color, 6, col + 1); // Rangée 6
            addPiece(Piece::player::p2,p2Color, 7, col);     // Rangée 7
            addPiece(Piece::player::p2,p2Color, 8, col + 1); // Rangée 8
            addPiece(Piece::player::p2,p2Color, 9, col); // Rangée 9
        }
        break;
    default:
        break;
    }
}

void Board::setSquareSize(int size)
{
    m_squareSize = size;
    updatePiecePositions();
    update();
}

void Board::setColors(const QColor& light, const QColor& dark)
{
    m_lightColor = light;
    m_darkColor = dark;
    update();
}

QPoint Board::boardToPixel(int row, int col) const
{
    int x = offsetX + col * m_squareSize + m_squareSize / 2;
    int y = offsetY + row * m_squareSize + m_squareSize / 2;
    return QPoint(x, y);
}

QPoint Board::pixelToBoard(const QPoint& pixelPos) const
{
    int x = pixelPos.x() - offsetX;
    int y = pixelPos.y() - offsetY;
    int col = x / m_squareSize;
    int row = y / m_squareSize;
    return QPoint(row, col);
}

Move Board::lastMove()
{
    return lastMoves.last();
}

void Board::paintEvent(QPaintEvent* event)
{
    Q_UNUSED(event);
    
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    
    // Dessiner le plateau
    drawBoard(painter);
}

void Board::drawBoard(QPainter& painter)
{
    drawSquares(painter);
}

void Board::drawSquares(QPainter& painter)
{
    calculateSquareSize();

    const QRectF boardRect(offsetX, offsetY,
                           m_squareSize * m_cols, m_squareSize * m_rows);
    const qreal cornerRadius = qMax(8.0, m_squareSize * 0.22);

    painter.save();

    // Coins arrondis subtils sur le bord du plateau
    QPainterPath boardPath;
    boardPath.addRoundedRect(boardRect, cornerRadius, cornerRadius);
    painter.setClipPath(boardPath);

    for (int row = 0; row < m_rows; ++row) {
        for (int col = 0; col < m_cols; ++col) {

            int x = offsetX + col * m_squareSize;
            int y = offsetY + row * m_squareSize;
            QRect squareRect(x, y, m_squareSize, m_squareSize);

            // 1️⃣ Base color (always set)
            bool isLight = ((row + col) % 2 == 0);
            painter.fillRect(squareRect, isLight ? m_lightColor : m_darkColor);

            // 2️⃣ Highlight last move (soft overlay)
            if (!lastMoves.isEmpty()) {
                const Move& lastMove = lastMoves.last();

                if ((lastMove.fromRow == row && lastMove.fromCol == col) ||
                    (lastMove.toRow   == row && lastMove.toCol   == col)) {

                    painter.fillRect(squareRect, QColor(100, 180, 255, 70));
                }
            }
        }
    }

    painter.restore();

    // Liseré extérieur discret
    painter.setPen(QPen(QColor(0, 0, 0, 90), 2));
    painter.setBrush(Qt::NoBrush);
    painter.drawRoundedRect(boardRect.adjusted(1, 1, -1, -1), cornerRadius, cornerRadius);
}


void Board::resizeEvent(QResizeEvent* event)
{
    QWidget::resizeEvent(event);

    calculateSquareSize();
    updatePiecePositions(false);
    update();
}

void Board::calculateSquareSize()
{
    int width = this->width();
    int height = this->height();
    
    int widthSquare = width / m_cols;
    int heightSquare = height / m_rows;
    
    m_squareSize = std::min(widthSquare, heightSquare);
    int boardSize = m_squareSize * m_cols;

    offsetX = (width  - boardSize) / 2;
    offsetY = (height - boardSize) / 2;

}

void Board::updatePiecePositions(bool animate)
{
    // Avant le premier affichage, la géométrie du plateau n'est pas encore connue :
    // une animation viserait des positions invalides et les pièces resteraient
    // hors écran jusqu'au prochain resize. On place directement.
    if (!isVisible()) animate = false;

    for (int row = 0; row < m_rows; ++row) {
        for (int col = 0; col < m_cols; ++col) {
            Piece* piece = m_board[row][col];
            if (piece) {
                QRect finalGeometry(offsetX + col * m_squareSize + 4, 
                                    offsetY + row * m_squareSize + 4,
                                    m_squareSize - 8,
                                    m_squareSize - 8);
                
                // Skip if already at target position
                if (piece->geometry() == finalGeometry) {
                    continue;
                }
                if(animate==false){
                    piece->setGeometry(finalGeometry);
                    continue;
                }
                // Create a new animation for this specific piece
                QPropertyAnimation* animation = new QPropertyAnimation(piece, "geometry", this);
                animation->setEasingCurve(m_moveEasingCurve);
                animation->setDuration(m_moveAnimationDuration);
                animation->setStartValue(piece->geometry());
                animation->setEndValue(finalGeometry);
                
                // Auto-delete animation when finished
                connect(animation, &QPropertyAnimation::finished, 
                        animation, &QPropertyAnimation::deleteLater);
                
                animation->start(QAbstractAnimation::DeleteWhenStopped);
            }
        }
    }
}

Piece* Board::addPiece(Piece::player p,QColor color, int row, int col)
{
    if (row >= 0 && row < m_rows && col >= 0 && col < m_cols) {
        // Créer une nouvelle pièce
        Piece* piece = new Piece(color,p,this);
        
        // Connecter le signal de la pièce
        connect(piece, &Piece::pieceClicked, this, [this, piece]() {
            // Désélectionner toutes les autres pièces
            Piece::deselectAllPieces();
            
            // Sélectionner cette pièce
            piece->setSelected(true);
            m_selectedPiece = piece;
            
            // Trouver la position de la pièce
            QPoint pos = getPiecePosition(piece);
            if (pos.x() >= 0) {
                emit pieceSelected(piece, pos.x(), pos.y());
            }
        });
        
        // Ajouter à la grille
        if (m_board[row][col]) {
            delete m_board[row][col];
        }
        m_board[row][col] = piece;
        
        // Positionner la pièce
        updatePiecePositions();
        piece->show();
        
        return piece;
    }
    return nullptr;
}

void Board::removePiece(int row, int col)
{
    if (row >= 0 && row < m_rows && col >= 0 && col < m_cols) {
        delete m_board[row][col];
        m_board[row][col] = nullptr;
    }
}

void Board::removePiece(Piece* piece)
{
    for (int row = 0; row < m_rows; ++row) {
        for (int col = 0; col < m_cols; ++col) {
            if (m_board[row][col] == piece) {
                removePiece(row, col);
                return;
            }
        }
    }
}

Piece* Board::pieceAt(int row, int col) const
{
    if (row >= 0 && row < m_rows && col >= 0 && col < m_cols) {
        return m_board[row][col];
    }
    return nullptr;
}

QSize Board::getBoardSize() const
{
    return QSize(m_cols * m_squareSize, m_rows * m_squareSize);
}


Board::ratio Board::getRatio() const
{
    return m_ratio;
}

void Board::clearSelection()
{
    Piece::deselectAllPieces();
    m_selectedPiece = nullptr;
}

Piece* Board::getSelectedPiece() const
{
    return m_selectedPiece;
}

QPoint Board::getPiecePosition(Piece* piece) const
{
    for (int row = 0; row < m_rows; ++row) {
        for (int col = 0; col < m_cols; ++col) {
            if (m_board[row][col] == piece) {
                return QPoint(row, col);
            }
        }
    }
    return QPoint(-1, -1); // Non trouvé
}


void Board::movePiece(Piece* piece, int toRow, int toCol,bool silent,bool animate)
{
    if (!piece) return;
    
    QPoint fromPos = getPiecePosition(piece);
    int fromRow = fromPos.x();
    int fromCol = fromPos.y();
    
    // 0. Check forced capture rule
    if (m_validator->hasAvailableCaptures(piece->Player())) {
        // Captures are available - only capture moves are legal
        QVector<QPoint> piecesCaptures = m_validator->getPossibleCaptures(piece);
        
        if (piecesCaptures.isEmpty()) {
            // This piece cannot capture, but another piece can
            //qDebug() << "Forced Capture: This piece cannot capture. Choose a piece that can capture.";
            
            // Highlight all pieces that can capture
            Piece::unhighlightAllPieces();
            QVector<Piece*> capturePieces = m_validator->getPiecesWithCaptures(piece->Player());
            for (Piece* p : std::as_const(capturePieces)) {
                p->setHighlighted(true);
            }
            return;
        }
        
        if (!piecesCaptures.contains(QPoint(toRow, toCol))) {
            // This piece can capture, but not to this location
            //qDebug() << "Forced Capture: You must make a capture move.";
            return;
        }
    }
    
    // 1. Validate if the move is actually in the list of legal moves
    QVector<QPoint> legalMoves = m_validator->getPossibleMoves(piece);
    if (!legalMoves.contains(QPoint(toRow, toCol))) {
        //qDebug() << "Invalid Move Attempted";
        return;
    }
    
    // 2. Determine if this is a capture by checking if captures were available
    //    If the validator returned moves and captures exist, those moves ARE captures
    QVector<QPoint> allCaptures = m_validator->getPossibleCaptures(piece);
    bool isCapture = !allCaptures.isEmpty() && allCaptures.contains(QPoint(toRow, toCol));
    
    Piece* capturedPiece = nullptr;
    
    if (isCapture) {
        // Find and remove the captured piece along the path
        int rowDir = (toRow > fromRow) ? 1 : -1;
        int colDir = (toCol > fromCol) ? 1 : -1;
        int distance = std::abs(toRow - fromRow);
        
        // Scan along the diagonal path to find the opponent piece
        for (int step = 1; step < distance; ++step) {
            int checkRow = fromRow + rowDir * step;
            int checkCol = fromCol + colDir * step;
            Piece* pieceOnPath = pieceAt(checkRow, checkCol);
            
            if (pieceOnPath && pieceOnPath->Player() != piece->Player()) {
                // Found the captured piece
                capturedPiece = pieceOnPath;
                m_board[checkRow][checkCol] = nullptr;
                capturedPiece->hide();
                capturedPiece->deleteLater();
                emit pieceCaptured(capturedPiece);
                break; // Only one piece should be captured per move
            }
        }
    }
    
    // Clear all highlights since move is being executed
    Piece::unhighlightAllPieces();
    
    // 3. Execute Movement
    m_board[fromRow][fromCol] = nullptr;
    m_board[toRow][toCol] = piece;
    m_dirty = true;
    
    // 4. King Promotion
    if (!piece->isKing()) {
        if ((piece->Player() == Piece::p1 && toRow == m_rows - 1) || 
            (piece->Player() == Piece::p2 && toRow == 0)) {
            piece->setKing(true);
        }
    }
    
    updatePiecePositions(animate);
    update();
    //repaint();

    piece->setSelected(false);
    m_selectedPiece = nullptr;
    
    if (firstMove) {
        m_currentPlayer = piece->Player();
        firstMove=false;
    }
    
    emit pieceMoved(piece, fromRow, fromCol, toRow, toCol, isCapture);
    lastMoves.append(Move(fromRow,fromCol,toRow,toCol));

    
    // 5. Handle Turn Sequence
    if (isCapture) {
        // Check for chain captures
        QVector<QPoint> multiCaptures = m_validator->getPossibleCaptures(piece);
        if (!multiCaptures.isEmpty()) {
            piece->setSelected(true);
            m_selectedPiece = piece;
            
            // Highlight this piece since it must continue capturing
            piece->setHighlighted(true);
            emit playerChanged(m_currentPlayer); // Notify same player continues turn
            return; 
        }
    }
    
    switchPlayer(silent);
    
    // After switching player, check if the new player has forced captures
    if (m_validator->hasAvailableCaptures(m_currentPlayer)) {
        //qDebug() << "New turn: Forced captures available. Only pieces that can capture may move.";
        
        // Highlight all pieces that must capture
        QVector<Piece*> capturePieces = m_validator->getPiecesWithCaptures(m_currentPlayer);
        for (Piece* p : std::as_const(capturePieces)) {
            p->setHighlighted(true);
        }
    }
}

void Board::switchPlayer(bool silent)
{
    if (m_currentPlayer == Piece::p1) {
        m_currentPlayer = Piece::p2;
    } else {
        m_currentPlayer = Piece::p1;
    }
    if(!silent) emit playerChanged(m_currentPlayer);
}

// Modification de mousePressEvent pour gérer les captures multiples
void Board::mousePressEvent(QMouseEvent* event)
{
    if (event->button() == Qt::LeftButton) {
        QPoint boardPos = pixelToBoard(event->pos());
        int row = boardPos.x();
        int col = boardPos.y();

       handleClick(row, col);
    }
}

Piece::player Board::winner() const
{
    return m_winner;
}

QVector<Piece*> Board::getPlayerPieces(Piece::player player) const
{
    QVector<Piece*> pieces;

    for (int row = 0; row < m_rows; ++row) {
        for (int col = 0; col < m_cols; ++col) {
            Piece* piece = m_board[row][col];
            if (piece && piece->Player() == player) {
                pieces.append(piece);
            }
        }
    }

    return pieces;
}

void Board::clearBoard()
{
    clearSelection();
    Piece::unhighlightAllPieces();
    lastMoves.clear();

    firstMove=true;
    m_currentPlayer=Piece::player::None;
    m_winner=Piece::player::None;

    // Plateau intact et couleurs inchangées : inutile de tout reconstruire,
    // on évite le rafraîchissement visible à chaque changement de mode.
    if (!m_dirty && m_populatedInverted == m_invertedColors) {
        update();
        return;
    }

    for (int row = 0; row < m_rows; ++row) {
        for (int col = 0; col < m_cols; ++col) {
            delete m_board[row][col];
            m_board[row][col] = nullptr;
        }
    }

    update();
    updateRatio();
    m_dirty = false;
    m_populatedInverted = m_invertedColors;
}

// Fixe explicitement qui commence : sans cela, le premier coup joué
// déterminerait l'attribution des camps (logique firstMove), ce qui
// fausse l'ordre des tours quand un camp précis doit ouvrir la partie.
void Board::startGame(Piece::player first)
{
    m_currentPlayer = first;
    firstMove = false;
}

void Board::setGamePlayMode(gamePlayMode mode)
{
    m_gamePlayMode = mode;
}

bool Board::addPiece(Piece* piece, int row, int col)
{
    if (row >= 0 && row < m_rows && col >= 0 && col < m_cols) {
        // Supprimer la pièce existante s'il y en a une
        if (m_board[row][col]) {
            delete m_board[row][col];
        }
        m_board[row][col] = piece;

        // Positionner la pièce
        updatePiecePositions();
        piece->show();
        return true;
    }
    return false;
}

bool Board::isGameOver(){

    QVector<Piece*> p1Pieces = getPlayerPieces(Piece::p1);
    QVector<Piece*> p2Pieces = getPlayerPieces(Piece::p2);

    if (p1Pieces.isEmpty()) {
        m_winner=Piece::p2;
        return true; // Un joueur n'a plus de pièces
    }else if (p2Pieces.isEmpty()) {
        m_winner=Piece::p1;
        return true; // Un joueur n'a plus de pièces

    }

    // Vérifier si un joueur n'a plus de mouvements légaux
    bool p1HasMoves = false;
    for (Piece* piece : std::as_const(p1Pieces)) {
        if (!m_validator->getPossibleMoves(piece).isEmpty() ||
            !m_validator->getPossibleCaptures(piece).isEmpty()) {
            p1HasMoves = true;
            break;
        }
    }

    bool p2HasMoves = false;
    for (Piece* piece : std::as_const(p2Pieces)) {
        if (!m_validator->getPossibleMoves(piece).isEmpty() ||
            !m_validator->getPossibleCaptures(piece).isEmpty()) {
            p2HasMoves = true;
            break;
        }
    }

    if(!p1HasMoves){
        m_winner=Piece::p2;
    }else if(!p2HasMoves){
        m_winner=Piece::p1;
    }

    return !p1HasMoves || !p2HasMoves;
}

void Board::handleClick(int row, int col)
{
     if (row >= 0 && row < m_rows && col >= 0 && col < m_cols) {
            // Si une pièce est déjà sélectionnée, essayer de la déplacer
            if (m_selectedPiece) {
                // Vérifier si la pièce sélectionnée appartient au joueur courant
                if (!firstMove && m_selectedPiece->Player() != m_currentPlayer) {
                    m_selectedPiece->setSelected(false);
                    m_selectedPiece = nullptr;
                    return;
                }


                movePiece(m_selectedPiece, row, col);
               
            } else {
                // Sinon, vérifier si on a cliqué sur une pièce du joueur courant
                Piece* piece = pieceAt(row, col);
                if (piece && piece->Player() == m_currentPlayer) {
                    // Désélectionner toutes les autres pièces
                    Piece::deselectAllPieces();

                    // Sélectionner cette pièce
                    piece->setSelected(true);
                    m_selectedPiece = piece;

                    emit pieceSelected(piece, row, col);
                }
            }
        }

}
