# Linux/CMake only, mirrors Kung-Fu-Chess.Server's shape. Links kfc_core (not just
# kfc_wire) -- it owns the one real AccountStore backend (Sqlite/Postgres) left in the
# whole system and reuses AuthCommandProcessor via AccountRequestDispatcher, both living
# in kfc_core's account/matchmaking layer. kfc_core has zero dependency on kfc_rules (the
# chess rules engine), so kfc_auth stays rules-free -- see Kung-Fu-Chess/CMakeLists.txt's
# kfc_wire/kfc_rules/kfc_core split notes.
add_executable(kfc_auth src/main.cpp)
target_link_libraries(kfc_auth PRIVATE kfc_core)
