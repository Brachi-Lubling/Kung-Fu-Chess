# Linux/CMake build only -- the Windows dev workflow stays on Kung-Fu-Chess.sln/MSBuild,
# untouched. Split into two static libraries so a future Gateway process can link the
# wire-protocol/allocation layer without pulling in the game engine at all:
#
# - kfc_wire: wire DTOs (Command/LobbyCommand/AuthCommand/LobbyReply/AuthReply),
#   ConnectionRegistry (hdl<->ConnectionId), and instance allocation/discovery
#   (GameAllocator, InstanceDirectory). Zero GameEngine/GameRoom/AccountStore
#   dependency -- verified by reading every #include in this file list.
# - kfc_core: everything else (engine, pieces, board rules, GameServer,
#   LobbyCoordinator, RoomRegistry, SessionStore, AccountStore backends,
#   MatchHandoffStore backends, rating). Publicly links kfc_wire, since GameServer/
#   LobbyCoordinator still use the wire DTOs and InstanceDirectory directly.
find_package(PkgConfig REQUIRED)
pkg_check_modules(HIREDIS REQUIRED hiredis)
find_package(OpenSSL REQUIRED)
find_package(PostgreSQL REQUIRED)
find_package(Threads REQUIRED)

set(THIRD_PARTY_DIR ${CMAKE_CURRENT_SOURCE_DIR}/../third_party)

add_library(kfc_wire STATIC
    src/protocol/TokenUtils.cpp
    src/protocol/Command.cpp
    src/auth/AuthCommand.cpp
    src/lobby/LobbyCommand.cpp
    src/auth/AuthReply.cpp
    src/lobby/LobbyReply.cpp
    src/protocol/ShardEnvelope.cpp
    src/gateway/GatewayRoutingTable.cpp
    src/gateway/GatewayServer.cpp
    src/server/ConnectionRegistry.cpp
    src/allocator/GameAllocator.cpp
    src/allocator/InMemoryInstanceDirectory.cpp
    src/allocator/RedisInstanceDirectory.cpp
)

target_include_directories(kfc_wire PUBLIC
    include
    ${THIRD_PARTY_DIR}/websocketpp
    ${HIREDIS_INCLUDE_DIRS}
)

# _WEBSOCKETPP_CPP11_STL_ is needed here too: ConnectionRegistry.h includes
# websocketpp/common/connection_hdl.hpp, which picks std:: smart pointers only when
# this is defined (falls back to Boost otherwise, which isn't vendored in this repo).
target_compile_definitions(kfc_wire PUBLIC
    _WEBSOCKETPP_CPP11_STL_
)

target_link_libraries(kfc_wire PUBLIC
    Threads::Threads
    ${HIREDIS_LIBRARIES}
)

# Links against system dev packages (apt: libssl-dev, libpq-dev, libhiredis-dev), not
# vcpkg -- this build only ever runs inside the Docker image, where apt is the fast,
# already-available path and vcpkg-from-source would mean compiling OpenSSL/libpq from
# scratch for no benefit. The Windows dev build keeps using vcpkg via MSBuild, untouched.
add_library(kfc_core STATIC
    src/board/Board.cpp
    src/protocol/Parser.cpp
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
    src/server/RedisPubSubChannel.cpp
    src/server/SessionStore.cpp
    src/server/ServerConfig.cpp
    src/lobby/MatchmakingQueue.cpp
    src/rating/EloRating.cpp
    src/rating/GameRatingUpdater.cpp
    src/lobby/InMemoryMatchHandoffStore.cpp
    src/lobby/RedisMatchHandoffStore.cpp
    src/lobby/LobbyCoordinator.cpp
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
)

target_compile_definitions(kfc_core PUBLIC
    ASIO_STANDALONE
    _WEBSOCKETPP_CPP11_STL_
)

target_link_libraries(kfc_core PUBLIC
    kfc_wire
    OpenSSL::SSL
    OpenSSL::Crypto
    PostgreSQL::PostgreSQL
)
