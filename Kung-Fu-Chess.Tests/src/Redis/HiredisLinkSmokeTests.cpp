#include "ThirdParty/doctest.h"

#include <string>

#include <hiredis/hiredis.h>

// Suite name deliberately breaks the "Class::method" convention: there is no
// class yet, this only proves the hiredis vcpkg dependency compiles and links.
TEST_SUITE("hiredis link smoke test") {

TEST_CASE("redisFormatCommand builds a PING command with no network I/O") {
    char* command = nullptr;
    int length = redisFormatCommand(&command, "PING");

    REQUIRE(length > 0);
    REQUIRE(command != nullptr);
    CHECK(std::string(command, static_cast<size_t>(length)).find("PING") != std::string::npos);

    free(command);
}

} // TEST_SUITE
