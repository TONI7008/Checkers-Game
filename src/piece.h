#ifndef PIECE_H
#define PIECE_H

#include <QPushButton>
#include <QColor>
#include <QVector>
#include <QPixmap>
#include <QSvgRenderer>

class Piece : public QPushButton
{
    Q_OBJECT
    
public:
    enum player { p1, p2,None };
    
    explicit Piece(QColor color, player p, QWidget *parent = nullptr);
    ~Piece();
    
    bool isKing() const;
    void setKing(bool king);
    
    QColor getColor() const;
    
    bool isSelected() const;
    void setSelected(bool selected);
    
    bool isHighlighted() const;
    void setHighlighted(bool highlighted);
    
    player Player() const;
    void setPlayer(player p);
    
    static QVector<Piece*> getAllPieces();
    static void deselectAllPieces();
    static void unhighlightAllPieces();
    
signals:
    void pieceClicked(Piece* piece);
    
protected:
    void mousePressEvent(QMouseEvent *event) override;
    void paintEvent(QPaintEvent *event) override;
    
private:
    bool m_king;
    QColor m_color;
    bool m_selected;
    bool m_highlighted;
    player m_Player;

    QSvgRenderer m_crownSvg;
    
    static QVector<Piece*> m_allPieces;
};

#endif // PIECE_H