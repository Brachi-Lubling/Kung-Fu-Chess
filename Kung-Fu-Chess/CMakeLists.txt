# Core engine lib, Linux build. Mirrors Kung-Fu-Chess.vcxproj's source list, minus the
# two BCrypt*.cpp files -- those are Windows-only helpers for PasswordHasher/
# RoomCodeGenerator's CNG branch and have no Linux counterpart (PasswordHasher.cpp and
# RoomCodeGenerator.cpp self-select their OpenSSL implementation via #ifdef _WIN32).
#
# Links against system dev packages (apt: libssl-dev, libpq-dev, libhiredis-dev), not
# vcpkg -- this build only ever runs inside the Docker image, where apt is the fast,
# already-available path and vcpkg-from-source would mean compiling OpenSSL/libpq from
# scratch for no benefit. The Windows dev build keeps using vcpkg via MSBuild, untouched.
find_package(OpenSSL REQUIRED)
find_package(PostgreSQL REQUIRED)
find_package(PkgConfig REQUIRED)
pkg_check_modules(HIREDIS REQUIRED hiredis)

set(THIRD_PARTY_DIR ${CMAKE_CURRENT_SOURCE_DIR}/../third_party)

add_library(kfc_core STATIC
    src/board/Board.cpp
    src/protocol/Parser.cpp
    src/protocol/TokenUtils.cpp
    src/lobby/RoomCodeGenerator.cpp
    src/engine/GameEngine.cpp
    src/pieces/Piece.cpp
    src/pieces/King.cpp
    src/pieces/Queen.cpp
    src/pieces/Rook.cpp
    src/pieces/Bishop.cpp
    src/pieces/Knight.cpp
    src/pieces/Pawn.cpp
    src/pieces/PieceFactory.cpp
    src/board/RuleEngine.cpp
    src/engine/RealTimeArbiter.cpp
    src/engine/Controller.cpp
    src/protocol/GameSnapshotJson.cpp
    src/protocol/ClientCommand.cpp
    src/server/GameServer.cpp
    src/server/GameRoom.cpp
    src/server/RoomRegistry.cpp
    src/server/ConnectionRegistry.cpp
    src/server/SessionStore.cpp
    src/server/ServerConfig.cpp
    src/lobby/MatchmakingQueue.cpp
    src/rating/EloRating.cpp
    src/rating/GameRatingUpdater.cpp
    src/allocator/GameAllocator.cpp
    src/allocator/InMemoryInstanceDirectory.cpp
    src/allocator/RedisInstanceDirectory.cpp
    src/lobby/InMemoryMatchHandoffStore.cpp
    src/lobby/RedisMatchHandoffStore.cpp
    src/lobby/LobbyCoordinator.cpp
    src/protocol/Command.cpp
    src/auth/AuthCommand.cpp
    src/lobby/LobbyCommand.cpp
    src/auth/AuthReply.cpp
    src/lobby/LobbyReply.cpp
    src/auth/AuthCommandProcessor.cpp
    src/auth/PasswordHasher.cpp
    src/auth/InMemoryAccountStore.cpp
    src/auth/SqliteAccountStore.cpp
    src/auth/PostgresAccountStore.cpp
    ${THIRD_PARTY_DIR}/sqlite/sqlite3.c
)

target_include_directories(kfc_core PUBLIC
    include
    ${THIRD_PARTY_DIR}/asio/include
    ${THIRD_PARTY_DIR}/websocketpp
    ${THIRD_PARTY_DIR}/json
    ${THIRD_PARTY_DIR}/sqlite
    ${HIREDIS_INCLUDE_DIRS}
)

target_compile_definitions(kfc_core PUBLIC
    ASIO_STANDALONE
    _WEBSOCKETPP_CPP11_STL_
)

find_package(Threads REQUIRED)

target_link_libraries(kfc_core PUBLIC
    Threads::Threads
    OpenSSL::SSL
    OpenSSL::Crypto
    PostgreSQL::PostgreSQL
    ${HIREDIS_LIBRARIES}
)
