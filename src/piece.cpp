#include "piece.h"
#include <QPainter>
#include <QPen>
#include <QBrush>
#include <QDebug>
#include <QMouseEvent>
#include <QPainterPath>

QVector<Piece*> Piece::m_allPieces;

Piece::Piece(QColor color, player p, QWidget *parent)
    : QPushButton(parent)
    , m_king(false)
    , m_color(color)
    , m_selected(false)
    , m_highlighted(false)
    , m_Player(p)
{
    // Configuration du bouton
    m_crownSvg.load(QStringLiteral(":/Images/crown.svg"));
    setFlat(true);
    setFocusPolicy(Qt::NoFocus);
    
    // Taille minimale pour être visible
    setMinimumSize(40, 40);
    
    // Ajouter cette pièce à la liste statique
    m_allPieces.append(this);
    
    // Suppression du style par défaut du bouton
    setStyleSheet("QPushButton { border: none; background: transparent; }");
}

Piece::~Piece()
{
    // Retirer cette pièce de la liste statique
    m_allPieces.removeAll(this);
}

bool Piece::isKing() const
{
    return m_king;
}

void Piece::setKing(bool king)
{
    if (m_king != king) {
        m_king = king;
        update(); // Redessiner pour afficher la couronne
    }
}

QColor Piece::getColor() const
{
    return m_color;
}

bool Piece::isSelected() const
{
    return m_selected;
}

void Piece::setSelected(bool selected)
{
    if (m_selected != selected) {
        m_selected = selected;
        update(); // Redessiner pour afficher la sélection
    }
}

bool Piece::isHighlighted() const
{
    return m_highlighted;
}

void Piece::setHighlighted(bool highlighted)
{
    if (m_highlighted != highlighted) {
        m_highlighted = highlighted;
        update(); // Redessiner pour afficher le surlignage
    }
}

QVector<Piece*> Piece::getAllPieces()
{
    return m_allPieces;
}

void Piece::deselectAllPieces()
{
    for (Piece* piece : std::as_const(m_allPieces)) {
        if (piece->isSelected()) {
            piece->setSelected(false);
        }
    }
}

void Piece::unhighlightAllPieces()
{
    for (Piece* piece : std::as_const(m_allPieces)) {
        if (piece->isHighlighted()) {
            piece->setHighlighted(false);
        }
    }
}

void Piece::mousePressEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton) {
        // Désélectionner toutes les pièces
        deselectAllPieces();
        
        // Sélectionner cette pièce
        setSelected(true);
        emit pieceClicked(this);
    }
    
    // Ne pas appeler le parent pour éviter le comportement par défaut du QPushButton
    // QPushButton::mousePressEvent(event);
}

void Piece::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event);

    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);

    const int w = width();
    const int h = height();
    const int size = qMin(w, h);
    const qreal radius = size / 2.0 - 4;
    const QPointF center(w / 2.0, h / 2.0);

    /* ===============================
     * 1. Circular path (core geometry)
     * =============================== */
    QPainterPath circlePath;
    circlePath.addEllipse(center, radius, radius);

    /* ===============================
     * 2. Draw piece body
     * Soft shadow + radial gradient for a modern look
     * =============================== */
    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor(0, 0, 0, 70));
    painter.drawEllipse(center + QPointF(0, 1.5), radius, radius);

    const bool darkPiece = m_color.value() < 100;
    const QColor lightTone = darkPiece ? QColor(90, 90, 95) : m_color.lighter(108);
    const QColor darkTone  = darkPiece ? QColor(18, 18, 22) : m_color.darker(118);

    QRadialGradient bodyGradient(center - QPointF(radius * 0.35, radius * 0.35), radius * 1.9);
    bodyGradient.setColorAt(0.0, lightTone);
    bodyGradient.setColorAt(1.0, darkTone);

    painter.setPen(QPen(QColor(0, 0, 0, 120), 1.2));
    painter.setBrush(bodyGradient);
    painter.drawPath(circlePath);

    // Anneau intérieur subtil (effet pion empilé)
    painter.setBrush(Qt::NoBrush);
    painter.setPen(QPen(darkPiece ? QColor(255, 255, 255, 30) : QColor(0, 0, 0, 38), 1));
    painter.drawEllipse(center, radius * 0.74, radius * 0.74);

    /* ===============================
     * 3. Draw state border
     * Highlight overrides selection
     * =============================== */
    if (m_highlighted) {
        painter.setPen(QPen(QColor(100, 180, 255, 220), 2.5));
        painter.drawEllipse(center, radius + 2, radius + 2);
    }
    else if (m_selected) {
        painter.setPen(QPen(QColor(120, 220, 140, 230), 2.5));
        painter.drawEllipse(center, radius + 2, radius + 2);
    }

    /* ===============================
     * 4. Clip and draw crown
     * =============================== */
    if (m_king && m_crownSvg.isValid()) {

        painter.save();
        painter.setClipPath(circlePath);

        const int crownSize = radius;

        QRectF targetRect(
            center.x() - crownSize / 2,
            center.y() - crownSize / 2,
            crownSize,
            crownSize
        );

        m_crownSvg.render(&painter, targetRect);

        painter.restore();
    }

}


Piece::player Piece::Player() const
{
    return m_Player;
}

void Piece::setPlayer(player p)
{
    m_Player = p;
}