# Linux/CMake only, mirrors Kung-Fu-Chess.Auth's shape. Links kfc_core, not kfc_wire alone
# -- InMemoryMatchmaker wraps MatchmakingQueue, which lives in kfc_core's
# account/matchmaking layer. kfc_core has zero dependency on kfc_rules (the chess rules
# engine), so kfc_matchmaker stays rules-free -- see Kung-Fu-Chess/CMakeLists.txt's
# kfc_wire/kfc_rules/kfc_core split notes.
add_executable(kfc_matchmaker src/main.cpp)
target_link_libraries(kfc_matchmaker PRIVATE kfc_core)
