#ifndef STRUCT_HPP
#define STRUCT_HPP

#include "piece.h"

struct PieceHandler {
    int row;
    int col;
    bool isKing;
    Piece::player player;    
    PieceHandler() : row(-1), col(-1), isKing(false), player(Piece::p1) {}
    PieceHandler(int r, int c, bool king, Piece::player p) 
        : row(r), col(c), isKing(king), player(p) {}
    
    bool isValid() const { return row >= 0 && col >= 0; }
    Piece::player playerOf() const { return player; }

};

struct Move {
    int fromRow;
    int fromCol;
    int toRow;
    int toCol;
    
    Move() : fromRow(-1), fromCol(-1), toRow(-1), toCol(-1) {}
    Move(int fr, int fc, int tr, int tc) 
        : fromRow(fr), fromCol(fc), toRow(tr), toCol(tc) {}    
    bool isValid() const { return fromRow >= 0 && toRow >= 0; }
};







#endif // STRUCT_HPP