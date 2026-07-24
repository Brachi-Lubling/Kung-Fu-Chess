#include "ThirdParty/doctest.h"

#include <set>
#include <string>

#include "lobby/RoomCodeGenerator.h"

namespace {

// Must match the alphabet used by RoomCodeGenerator::generate() exactly.
constexpr char kAlphabet[] = "23456789ABCDEFGHJKMNPQRSTUVWXYZ";

bool is_alphabet_char(char c) {
    for (const char* p = kAlphabet; *p != '\0'; ++p) {
        if (*p == c) {
            return true;
        }
    }

    return false;
}

} // namespace

TEST_SUITE("RoomCodeGenerator::generate") {

TEST_CASE("a generated code is exactly 6 characters long") {
    CHECK(RoomCodeGenerator::generate().size() == 6);
}

TEST_CASE("every character of a generated code belongs to the room-code alphabet") {
    const std::string code = RoomCodeGenerator::generate();

    for (const char c : code) {
        CHECK(is_alphabet_char(c));
    }
}

TEST_CASE("1000 consecutive calls produce 1000 distinct codes") {
    std::set<std::string> codes;
    for (int i = 0; i < 1000; ++i) {
        codes.insert(RoomCodeGenerator::generate());
    }

    CHECK(codes.size() == 1000);
}

}
