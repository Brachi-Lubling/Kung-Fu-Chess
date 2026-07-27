#include "ThirdParty/doctest.h"

#include "GraphicsComponent.h"

#include <stdexcept>

TEST_SUITE("GraphicsComponent::frame_path_at") {

TEST_CASE("an elapsed time of zero is the first frame") {
    GraphicsComponent component({ "a.png", "b.png", "c.png" }, 100);
    CHECK(component.frame_path_at(0) == "a.png");
}

TEST_CASE("a frame holds until its duration has fully elapsed") {
    GraphicsComponent component({ "a.png", "b.png", "c.png" }, 100);
    CHECK(component.frame_path_at(99) == "a.png");
}

TEST_CASE("the next frame starts exactly at the frame duration") {
    GraphicsComponent component({ "a.png", "b.png", "c.png" }, 100);
    CHECK(component.frame_path_at(100) == "b.png");
}

TEST_CASE("the animation wraps around after the last frame") {
    GraphicsComponent component({ "a.png", "b.png", "c.png" }, 100);
    CHECK(component.frame_path_at(300) == "a.png");
    CHECK(component.frame_path_at(400) == "b.png");
}

TEST_CASE("a single-frame animation stays on that frame forever") {
    GraphicsComponent component({ "only.png" }, 100);
    CHECK(component.frame_path_at(0) == "only.png");
    CHECK(component.frame_path_at(1'000'000) == "only.png");
}

TEST_CASE("asking twice for the same elapsed time gives the same frame") {
    GraphicsComponent component({ "a.png", "b.png" }, 100);
    CHECK(component.frame_path_at(150) == component.frame_path_at(150));
}

}

TEST_SUITE("GraphicsComponent") {

TEST_CASE("a component with no frames is rejected") {
    CHECK_THROWS_AS(GraphicsComponent({}, 100), std::invalid_argument);
}

TEST_CASE("a frame duration that is not positive is rejected") {
    CHECK_THROWS_AS(GraphicsComponent({ "a.png" }, 0), std::invalid_argument);
    CHECK_THROWS_AS(GraphicsComponent({ "a.png" }, -1), std::invalid_argument);
}

}
