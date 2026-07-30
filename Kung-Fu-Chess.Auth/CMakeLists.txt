# Linux/CMake only, mirrors Kung-Fu-Chess.Server's shape. Links kfc_core (not just
# kfc_wire) -- it owns the one real AccountStore backend (Sqlite/Postgres) left in the
# whole system and reuses AuthCommandProcessor via AccountRequestDispatcher, both already
# living in kfc_core alongside GameEngine. kfc_auth never constructs a GameEngine/GameRoom,
# but kfc_core doesn't yet have a narrower library split out for just accounts/rating (see
# Kung-Fu-Chess/CMakeLists.txt's kfc_wire/kfc_core split notes) -- a follow-up, not blocking.
add_executable(kfc_auth src/main.cpp)
target_link_libraries(kfc_auth PRIVATE kfc_core)
