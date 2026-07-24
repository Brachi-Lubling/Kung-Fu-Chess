#pragma once

#include "pieces/Piece.h"
#include "board/Types.h"

class PieceFactory {
public:
    static const Piece& get_piece(PieceType type);
};
