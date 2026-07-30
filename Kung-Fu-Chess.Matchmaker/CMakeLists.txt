# Linux/CMake only, mirrors Kung-Fu-Chess.Auth's shape. Links kfc_core, not kfc_wire alone
# -- InMemoryMatchmaker wraps MatchmakingQueue, which lives in kfc_core alongside
# LobbyCoordinator. kfc_matchmaker never constructs a GameEngine/GameRoom/AccountStore
# either, same accepted-cost note as kfc_auth's CMakeLists.txt.
add_executable(kfc_matchmaker src/main.cpp)
target_link_libraries(kfc_matchmaker PRIVATE kfc_core)
