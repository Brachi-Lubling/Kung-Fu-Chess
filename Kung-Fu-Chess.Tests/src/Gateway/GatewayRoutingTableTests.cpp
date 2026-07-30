#include "ThirdParty/doctest.h"

#include "gateway/GatewayRoutingTable.h"

TEST_SUITE("GatewayRoutingTable") {

TEST_CASE("a connection with no route yet resolves to nullopt") {
    GatewayRoutingTable routes;

    CHECK(routes.instance_for(1) == std::nullopt);
}

TEST_CASE("route_to assigns an instance that instance_for then reports") {
    GatewayRoutingTable routes;

    routes.route_to(1, "local");

    CHECK(routes.instance_for(1) == "local");
}

TEST_CASE("route_to can reassign an already-routed connection to a different instance") {
    GatewayRoutingTable routes;
    routes.route_to(1, "local");

    routes.route_to(1, "shard-2");

    CHECK(routes.instance_for(1) == "shard-2");
}

TEST_CASE("routes for different connections are independent") {
    GatewayRoutingTable routes;

    routes.route_to(1, "local");
    routes.route_to(2, "shard-2");

    CHECK(routes.instance_for(1) == "local");
    CHECK(routes.instance_for(2) == "shard-2");
}

TEST_CASE("close removes the route") {
    GatewayRoutingTable routes;
    routes.route_to(1, "local");

    routes.close(1);

    CHECK(routes.instance_for(1) == std::nullopt);
}

TEST_CASE("closing an unrouted connection is a safe no-op") {
    GatewayRoutingTable routes;

    routes.close(1);

    CHECK(routes.instance_for(1) == std::nullopt);
}

}
