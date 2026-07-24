#pragma once

#include "Piece.h"
#include "Types.h"

class PieceFactory {
public:
    static const Piece& get_piece(PieceType type);
};
