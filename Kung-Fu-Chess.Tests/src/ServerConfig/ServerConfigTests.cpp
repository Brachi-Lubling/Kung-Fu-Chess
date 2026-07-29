#include "ThirdParty/doctest.h"

#include "server/ServerConfig.h"

TEST_SUITE("ServerConfig::resolve_port") {

TEST_CASE("an unset value falls back to the default") {
    CHECK(ServerConfig::resolve_port(std::nullopt, 9002) == 9002);
}

TEST_CASE("an empty string falls back to the default") {
    CHECK(ServerConfig::resolve_port(std::string(""), 9002) == 9002);
}

TEST_CASE("a valid numeric string is used as the port") {
    CHECK(ServerConfig::resolve_port(std::string("9101"), 9002) == 9101);
}

TEST_CASE("the maximum valid port is accepted") {
    CHECK(ServerConfig::resolve_port(std::string("65535"), 9002) == 65535);
}

TEST_CASE("non-numeric text throws") {
    CHECK_THROWS(ServerConfig::resolve_port(std::string("abc"), 9002));
}

TEST_CASE("zero is not a valid port and throws") {
    CHECK_THROWS(ServerConfig::resolve_port(std::string("0"), 9002));
}

TEST_CASE("a value above the valid port range throws") {
    CHECK_THROWS(ServerConfig::resolve_port(std::string("70000"), 9002));
}

}

TEST_SUITE("ServerConfig::resolve_instance_id") {

TEST_CASE("an unset value falls back to the default") {
    CHECK(ServerConfig::resolve_instance_id(std::nullopt, "local") == "local");
}

TEST_CASE("an empty string falls back to the default") {
    CHECK(ServerConfig::resolve_instance_id(std::string(""), "local") == "local");
}

TEST_CASE("an explicit value is passed through verbatim") {
    CHECK(ServerConfig::resolve_instance_id(std::string("shard-2"), "local") == "shard-2");
}

}

TEST_SUITE("ServerConfig::resolve_host") {

TEST_CASE("an unset value falls back to the default") {
    CHECK(ServerConfig::resolve_host(std::nullopt, "localhost") == "localhost");
}

TEST_CASE("an empty string falls back to the default") {
    CHECK(ServerConfig::resolve_host(std::string(""), "localhost") == "localhost");
}

TEST_CASE("an explicit value is passed through verbatim") {
    CHECK(ServerConfig::resolve_host(std::string("shard2.internal"), "localhost") == "shard2.internal");
}

}
