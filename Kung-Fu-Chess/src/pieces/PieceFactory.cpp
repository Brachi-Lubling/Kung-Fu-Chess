#include "pieces/PieceFactory.h"

#include <unordered_map>

#include "pieces/Bishop.h"
#include "pieces/King.h"
#include "pieces/Knight.h"
#include "pieces/Pawn.h"
#include "pieces/Queen.h"
#include "pieces/Rook.h"

const Piece& PieceFactory::get_piece(PieceType type) {
    static King king;
    static Queen queen;
    static Rook rook;
    static Bishop bishop;
    static Knight knight;
    static Pawn pawn;

    static const std::unordered_map<PieceType, const Piece*> kPieces{
        { PieceType::K, &king }, { PieceType::Q, &queen }, { PieceType::R, &rook },
        { PieceType::B, &bishop }, { PieceType::N, &knight }, { PieceType::P, &pawn },
    };

    return *kPieces.at(type);
}
