#include "ThirdParty/doctest.h"

#include "protocol/TokenUtils.h"

TEST_SUITE("TokenUtils::tokenize") {

TEST_CASE("an empty string produces no tokens") {
    CHECK(TokenUtils::tokenize("").empty());
}

TEST_CASE("a whitespace-only string produces no tokens") {
    CHECK(TokenUtils::tokenize("   ").empty());
}

TEST_CASE("a single word produces one token") {
    std::vector<std::string> tokens = TokenUtils::tokenize("deselect");
    REQUIRE(tokens.size() == 1);
    CHECK(tokens[0] == "deselect");
}

TEST_CASE("multiple space-separated words produce one token each, in order") {
    std::vector<std::string> tokens = TokenUtils::tokenize("click 3 4");
    REQUIRE(tokens.size() == 3);
    CHECK(tokens[0] == "click");
    CHECK(tokens[1] == "3");
    CHECK(tokens[2] == "4");
}

TEST_CASE("leading, trailing, and repeated whitespace is collapsed away") {
    std::vector<std::string> tokens = TokenUtils::tokenize("  click   3  ");
    REQUIRE(tokens.size() == 2);
    CHECK(tokens[0] == "click");
    CHECK(tokens[1] == "3");
}

}

TEST_SUITE("TokenUtils::token_from_cell") {

TEST_CASE("nullopt produces the empty-cell marker") {
    CHECK(TokenUtils::token_from_cell(std::nullopt) == ".");
}

TEST_CASE("a white piece produces \"w\" followed by its letter") {
    CHECK(TokenUtils::token_from_cell(Cell{ Color::w, PieceType::K }) == "wK");
}

TEST_CASE("a black piece produces \"b\" followed by its letter") {
    CHECK(TokenUtils::token_from_cell(Cell{ Color::b, PieceType::P }) == "bP");
}

TEST_CASE("a second piece type is not confused with the first") {
    CHECK(TokenUtils::token_from_cell(Cell{ Color::w, PieceType::N }) == "wN");
}

}
