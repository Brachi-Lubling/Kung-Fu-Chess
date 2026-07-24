#include "ThirdParty/doctest.h"

#include <sstream>
#include <string>
#include <vector>

#include "board/Board.h"
#include "protocol/Parser.h"

namespace {

std::vector<std::string> split_lines(const std::string& text) {
    std::vector<std::string> lines;
    std::istringstream iss(text);
    std::string line;
    while (std::getline(iss, line)) {
        lines.push_back(line);
    }
    return lines;
}

} // namespace

TEST_SUITE("Parser::standard_starting_board") {

TEST_CASE("the board is 8x8") {
    Board board = Parser::standard_starting_board();
    CHECK(board.get_width() == 8);
    CHECK(board.get_height() == 8);
}

TEST_CASE("the white back rank is R N B Q K B N R, all white") {
    Board board = Parser::standard_starting_board();
    const PieceType expected[8]{ PieceType::R, PieceType::N, PieceType::B, PieceType::Q,
                                  PieceType::K, PieceType::B, PieceType::N, PieceType::R };
    for (int x = 0; x < 8; ++x) {
        CAPTURE(x);
        REQUIRE(board.get_at(x, 7).has_value());
        CHECK(board.get_at(x, 7)->color == Color::w);
        CHECK(board.get_at(x, 7)->type == expected[x]);
    }
}

TEST_CASE("the black back rank is R N B Q K B N R, all black") {
    Board board = Parser::standard_starting_board();
    const PieceType expected[8]{ PieceType::R, PieceType::N, PieceType::B, PieceType::Q,
                                  PieceType::K, PieceType::B, PieceType::N, PieceType::R };
    for (int x = 0; x < 8; ++x) {
        CAPTURE(x);
        REQUIRE(board.get_at(x, 0).has_value());
        CHECK(board.get_at(x, 0)->color == Color::b);
        CHECK(board.get_at(x, 0)->type == expected[x]);
    }
}

TEST_CASE("the white pawn row is all white pawns") {
    Board board = Parser::standard_starting_board();
    for (int x = 0; x < 8; ++x) {
        CAPTURE(x);
        REQUIRE(board.get_at(x, 6).has_value());
        CHECK(board.get_at(x, 6)->color == Color::w);
        CHECK(board.get_at(x, 6)->type == PieceType::P);
    }
}

TEST_CASE("the black pawn row is all black pawns") {
    Board board = Parser::standard_starting_board();
    for (int x = 0; x < 8; ++x) {
        CAPTURE(x);
        REQUIRE(board.get_at(x, 1).has_value());
        CHECK(board.get_at(x, 1)->color == Color::b);
        CHECK(board.get_at(x, 1)->type == PieceType::P);
    }
}

TEST_CASE("the middle rows are entirely empty") {
    Board board = Parser::standard_starting_board();
    for (int y = 2; y <= 5; ++y) {
        CAPTURE(y);
        CHECK_FALSE(board.get_at(0, y).has_value());
        CHECK_FALSE(board.get_at(7, y).has_value());
    }
}

TEST_CASE("stringifying then reparsing reproduces an equal board") {
    Board original = Parser::standard_starting_board();
    Board round_tripped = Parser::parse_board(split_lines(Parser::board_to_string(original)));

    CHECK(round_tripped.get_width() == original.get_width());
    CHECK(round_tripped.get_height() == original.get_height());

    for (int y = 0; y < original.get_height(); ++y) {
        for (int x = 0; x < original.get_width(); ++x) {
            CAPTURE(x);
            CAPTURE(y);
            auto expected = original.get_at(x, y);
            auto actual = round_tripped.get_at(x, y);
            REQUIRE(expected.has_value() == actual.has_value());
            if (expected.has_value()) {
                CHECK(expected->color == actual->color);
                CHECK(expected->type == actual->type);
            }
        }
    }
}

}
