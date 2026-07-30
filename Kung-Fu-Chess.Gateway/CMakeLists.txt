# Linux/CMake only, mirrors Kung-Fu-Chess.Server's shape exactly. Links kfc_wire, not
# kfc_core -- the Gateway never constructs a GameEngine/GameRoom/AccountStore, so it
# doesn't need to link the library that contains them at all.
add_executable(kfc_gateway src/main.cpp)
target_link_libraries(kfc_gateway PRIVATE kfc_wire)
