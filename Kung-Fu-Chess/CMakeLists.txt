# Linux/CMake build only -- the Windows dev workflow stays on Kung-Fu-Chess.sln/MSBuild,
# untouched. Split into three static libraries so a future Gateway process can link the
# wire-protocol/allocation layer without pulling in the game engine at all, and so
# Auth/Matchmaker can link the account/matchmaking layer without pulling in the chess
# rules engine at all:
#
# - kfc_wire: wire DTOs (Command/LobbyCommand/AuthCommand/LobbyReply/AuthReply),
#   ConnectionRegistry (hdl<->ConnectionId), instance allocation/discovery
#   (GameAllocator, InstanceDirectory), env-var config parsing (ServerConfig), and the
#   Gateway's own routing core (GatewayRoutingTable, GatewayServer). Zero GameEngine/
#   GameRoom/AccountStore dependency -- verified by reading every #include in this file
#   list. This is what kfc_gateway links; kfc_server never needs it in isolation.
# - kfc_rules: the chess rules engine -- board/pieces/engine, plus everything that
#   transitively needs them (GameServer, GameRoom, RoomRegistry, LobbyCoordinator,
#   GameRatingUpdater, the protocol Parser/ClientCommand pair). Layers on top of
#   kfc_core (GameServer needs AuthCommandProcessor, GameRatingUpdater needs EloRating),
#   the same tier
#   relationship as kfc_core layering on kfc_wire -- verified by reading every
#   #include in this file list, the same way kfc_wire is verified separable from
#   kfc_core. This is what kfc_server links; kfc_auth/kfc_matchmaker never need it.
# - kfc_core: account/matchmaking layer (AccountStore backends, AuthCommandProcessor,
#   MatchHandoffStore backends, RoomCodeGenerator, MatchmakingQueue, matchmaker/*,
#   SessionStore, EloRating, GameSnapshotJson). Publicly links kfc_wire, since this
#   layer still uses the wire DTOs and InstanceDirectory directly.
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
    src/auth/AccountQuery.cpp
    src/auth/AccountQueryReply.cpp
    src/matchmaker/MatchmakingQuery.cpp
    src/matchmaker/MatchmakingQueryReply.cpp
    src/protocol/ShardEnvelope.cpp
    src/protocol/RequestEnvelope.cpp
    src/gateway/GatewayRoutingTable.cpp
    src/gateway/GatewayServer.cpp
    src/wire/ConnectionRegistry.cpp
    src/wire/RedisPubSubChannel.cpp
    src/wire/RedisRequestClient.cpp
    src/wire/RedisRequestServer.cpp
    src/allocator/GameAllocator.cpp
    src/allocator/InMemoryInstanceDirectory.cpp
    src/allocator/RedisInstanceDirectory.cpp
    src/wire/ServerConfig.cpp
)

target_include_directories(kfc_wire PUBLIC
    include
    ${THIRD_PARTY_DIR}/asio/include
    ${THIRD_PARTY_DIR}/websocketpp
    ${HIREDIS_INCLUDE_DIRS}
)

# ASIO_STANDALONE/_WEBSOCKETPP_CPP11_STL_ are needed here (not just kfc_core): the
# Gateway (kfc_gateway, linking kfc_wire only) runs a full websocketpp::server<asio> to
# accept client sockets, the same real transport GameServer uses.
target_compile_definitions(kfc_wire PUBLIC
    ASIO_STANDALONE
    _WEBSOCKETPP_CPP11_STL_
)

target_link_libraries(kfc_wire PUBLIC
    Threads::Threads
    ${HIREDIS_LIBRARIES}
)

add_library(kfc_rules STATIC
    src/board/Board.cpp
    src/board/RuleEngine.cpp
    src/pieces/Piece.cpp
    src/pieces/King.cpp
    src/pieces/Queen.cpp
    src/pieces/Rook.cpp
    src/pieces/Bishop.cpp
    src/pieces/Knight.cpp
    src/pieces/Pawn.cpp
    src/pieces/PieceFactory.cpp
    src/engine/GameEngine.cpp
    src/engine/RealTimeArbiter.cpp
    src/engine/Controller.cpp
    src/protocol/Parser.cpp
    src/protocol/ClientCommand.cpp
    src/server/GameServer.cpp
    src/server/GameRoom.cpp
    src/server/RoomRegistry.cpp
    src/lobby/LobbyCoordinator.cpp
    src/rating/GameRatingUpdater.cpp
)

target_include_directories(kfc_rules PUBLIC
    include
    ${THIRD_PARTY_DIR}/json
)

target_link_libraries(kfc_rules PUBLIC
    kfc_core
)

# Links against system dev packages (apt: libssl-dev, libpq-dev, libhiredis-dev), not
# vcpkg -- this build only ever runs inside the Docker image, where apt is the fast,
# already-available path and vcpkg-from-source would mean compiling OpenSSL/libpq from
# scratch for no benefit. The Windows dev build keeps using vcpkg via MSBuild, untouched.
add_library(kfc_core STATIC
    src/lobby/RoomCodeGenerator.cpp
    src/protocol/GameSnapshotJson.cpp
    src/server/SessionStore.cpp
    src/lobby/MatchmakingQueue.cpp
    src/matchmaker/InMemoryMatchmaker.cpp
    src/matchmaker/MatchmakingRequestDispatcher.cpp
    src/matchmaker/RemoteMatchmaker.cpp
    src/rating/EloRating.cpp
    src/lobby/InMemoryMatchHandoffStore.cpp
    src/lobby/RedisMatchHandoffStore.cpp
    src/auth/AuthCommandProcessor.cpp
    src/auth/AccountRequestDispatcher.cpp
    src/auth/PasswordHasher.cpp
    src/auth/InMemoryAccountStore.cpp
    src/auth/SqliteAccountStore.cpp
    src/auth/PostgresAccountStore.cpp
    src/auth/RemoteAccountStore.cpp
    ${THIRD_PARTY_DIR}/sqlite/sqlite3.c
)

# asio/websocketpp include dirs and ASIO_STANDALONE/_WEBSOCKETPP_CPP11_STL_ come
# transitively from the PUBLIC link to kfc_wire below -- no need to repeat them here.
target_include_directories(kfc_core PUBLIC
    include
    ${THIRD_PARTY_DIR}/json
    ${THIRD_PARTY_DIR}/sqlite
)

target_link_libraries(kfc_core PUBLIC
    kfc_wire
    OpenSSL::SSL
    OpenSSL::Crypto
    PostgreSQL::PostgreSQL
)
