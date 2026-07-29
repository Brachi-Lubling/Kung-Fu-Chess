#include "ThirdParty/doctest.h"

#include <libpq-fe.h>

// Suite name deliberately breaks the "Class::method" convention: there is no
// class yet, this only proves the libpq vcpkg dependency compiles and links.
TEST_SUITE("libpq link smoke test") {

TEST_CASE("PQlibVersion reports a positive libpq version") {
    CHECK(PQlibVersion() > 0);
}

} // TEST_SUITE
