#include "ThirdParty/doctest.h"

#include "auth/PasswordHasher.h"

TEST_SUITE("PasswordHasher") {

TEST_CASE("hashing the same password with two different salts gives two different outputs") {
    const std::string salt1 = PasswordHasher::generate_salt();
    const std::string salt2 = PasswordHasher::generate_salt();
    REQUIRE(salt1 != salt2);

    CHECK(PasswordHasher::hash("secret", salt1) != PasswordHasher::hash("secret", salt2));
}

TEST_CASE("verify accepts the correct password against its own hash") {
    const std::string salt = PasswordHasher::generate_salt();
    const std::string hash = PasswordHasher::hash("secret", salt);

    CHECK(PasswordHasher::verify("secret", salt, hash));
}

TEST_CASE("verify rejects a wrong password") {
    const std::string salt = PasswordHasher::generate_salt();
    const std::string hash = PasswordHasher::hash("secret", salt);

    CHECK_FALSE(PasswordHasher::verify("wrong", salt, hash));
}

TEST_CASE("an empty password still hashes and verifies consistently") {
    const std::string salt = PasswordHasher::generate_salt();
    const std::string hash = PasswordHasher::hash("", salt);

    CHECK(PasswordHasher::verify("", salt, hash));
    CHECK_FALSE(PasswordHasher::verify("x", salt, hash));
}

TEST_CASE("generate_salt returns distinct values on successive calls") {
    CHECK(PasswordHasher::generate_salt() != PasswordHasher::generate_salt());
}

}
