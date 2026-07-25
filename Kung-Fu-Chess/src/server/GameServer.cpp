#include "server/GameServer.h"

#include <cassert>
#include <chrono>
#include <exception>
#include <vector>

#include <nlohmann/json.hpp>

#include "auth/AuthCommand.h"
#include "auth/AuthCommandProcessor.h"
#include "auth/AuthReply.h"
#include "Constants.h"
#include "protocol/GameSnapshotJson.h"
#include "lobby/LobbyCommand.h"
#include "lobby/LobbyReply.h"

GameServer::GameServer(std::string accounts_db_path, BoardFactory board_factory, long long move_ms_per_cell)
    : board_factory_(std::move(board_factory)), move_ms_per_cell_(move_ms_per_cell), accounts_(accounts_db_path),
      rooms_(static_cast<size_t>(constants::kTickThreadCount), board_factory_, move_ms_per_cell_) {
}

GameServer::~GameServer() {
    stop();
}

void GameServer::tick(int milliseconds) {
    for (size_t p = 0; p < rooms_.partition_count(); ++p) {
        for (const RoomRegistry::Entry& entry : rooms_.rooms_in_partition(p)) {
            entry.room->tick(milliseconds);
        }
    }
}

void GameServer::apply_command(const std::string& room_id, const std::string& line, Color acting_color) {
    GameRoom& room = rooms_.get_or_create(room_id);
    room.apply_command(line, acting_color);
}

std::optional<GameSnapshot> GameServer::snapshot(const std::string& room_id) const {
    GameRoom* room = rooms_.find(room_id);
    if (!room) {
        return std::nullopt;
    }
    return room->snapshot();
}

void GameServer::handle_play(websocketpp::connection_hdl hdl, int account_id) {
    std::lock_guard<std::mutex> lock(matchmaking_mutex_);
    matchmaking_.enqueue(account_id);
    std::optional<Match> match = matchmaking_.poll(account_id);
    if (!match) {
        waiting_account_id_ = account_id;
        send_to(hdl, LobbyReply::searching().to_line());
        return;
    }

    GameRoom& room = rooms_.get_or_create(match->room_code);
    connections_.set_room_id(hdl, match->room_code);
    room.add_member(connections_.find(hdl)->id, match->color, account_id);
    send_to(hdl, LobbyReply::matched(match->room_code, match->color).to_line());

    const int other_account_id = *waiting_account_id_;
    waiting_account_id_.reset();
    std::optional<Match> other_match = matchmaking_.poll(other_account_id);
    if (!other_match) {
        return;
    }
    std::optional<websocketpp::connection_hdl> other_hdl = connections_.hdl_for_account(other_account_id);
    if (other_hdl) {
        connections_.set_room_id(*other_hdl, other_match->room_code);
        room.add_member(connections_.find(*other_hdl)->id, other_match->color, other_account_id);
        send_to(*other_hdl, LobbyReply::matched(other_match->room_code, other_match->color).to_line());
    }
}

void GameServer::handle_watch(websocketpp::connection_hdl hdl, int account_id, const std::string& room_code) {
    GameRoom* room = rooms_.find(room_code);
    if (!room) {
        send_to(hdl, LobbyReply::watch_fail("room_not_found").to_line());
        return;
    }

    connections_.set_room_id(hdl, room_code);
    room->add_member(connections_.find(hdl)->id, std::nullopt, account_id);

    SeatOccupancy occupancy = room->seat_occupancy();
    send_to(hdl, LobbyReply::watch_joined(room_code, occupancy.white_occupied, occupancy.black_occupied).to_line());
}

void GameServer::start(uint16_t port) {
    if (running_.exchange(true)) {
        return;
    }

    configure_ws_server();
    install_handlers();

    ws_server_.listen(port);
    ws_server_.start_accept();
    started_ = true;

    websocketpp::lib::asio::error_code ec;
    auto endpoint = ws_server_.get_local_endpoint(ec);
    assert(!ec && "GameServer::start: get_local_endpoint failed after listen()");
    port_ = ec ? port : endpoint.port();

    io_thread_ = std::thread([this] { ws_server_.run(); });
    tick_threads_.reserve(static_cast<size_t>(constants::kTickThreadCount));
    for (size_t i = 0; i < static_cast<size_t>(constants::kTickThreadCount); ++i) {
        tick_threads_.emplace_back(&GameServer::run_partition_tick_loop, this, i);
    }
    matchmaking_thread_ = std::thread(&GameServer::run_matchmaking_loop, this);
}

void GameServer::configure_ws_server() {
    ws_server_.init_asio();
    ws_server_.set_access_channels(websocketpp::log::alevel::none);
    ws_server_.clear_access_channels(websocketpp::log::alevel::all);
    ws_server_.set_error_channels(websocketpp::log::elevel::none);
}

void GameServer::install_handlers() {
    ws_server_.set_open_handler([this](websocketpp::connection_hdl hdl) { on_open(hdl); });
    ws_server_.set_close_handler([this](websocketpp::connection_hdl hdl) { on_close(hdl); });
    ws_server_.set_message_handler([this](websocketpp::connection_hdl hdl, WsServer::message_ptr msg) {
        on_message(hdl, msg);
    });
}

void GameServer::on_open(websocketpp::connection_hdl hdl) {
    connections_.open(hdl);
}

void GameServer::on_close(websocketpp::connection_hdl hdl) {
    std::optional<ConnectionRegistry::ClosedConnection> closed = connections_.close(hdl);
    if (closed && closed->room_id) {
        GameRoom* room = rooms_.find(*closed->room_id);
        if (room) {
            room->remove_member(closed->id);
        }
    }
}

void GameServer::on_message(websocketpp::connection_hdl hdl, WsServer::message_ptr msg) {
    std::optional<ConnectionRegistry::Connection> conn = connections_.find(hdl);
    if (!conn) {
        return;
    }
    const std::string& line = msg->get_payload();

    if (try_handle_auth(hdl, conn->session.account_id.has_value(), line)) {
        return;
    }
    if (conn->session.account_id.has_value() && !conn->session.room_id.has_value() &&
        try_handle_lobby(hdl, *conn->session.account_id, line)) {
        return;
    }
    if (!conn->session.account_id.has_value() || !conn->session.room_id.has_value()) {
        return;
    }
    rooms_.get_or_create(*conn->session.room_id).apply_command(conn->id, line);
}

bool GameServer::try_handle_auth(websocketpp::connection_hdl hdl, bool already_logged_in, const std::string& line) {
    std::optional<AuthCommand> auth_command = AuthCommand::from_line(line);
    if (!auth_command) {
        return false;
    }
    if (already_logged_in) {
        send_to(hdl, AuthReply::fail("already_logged_in").to_line());
        return true;
    }
    AuthReply reply = AuthCommandProcessor::apply(accounts_, *auth_command);
    send_to(hdl, reply.to_line());
    if (reply.kind() == AuthReply::Kind::ok) {
        connections_.set_account_id(hdl, *reply.account_id());
    }
    return true;
}

bool GameServer::try_handle_lobby(websocketpp::connection_hdl hdl, int account_id, const std::string& line) {
    std::optional<LobbyCommand> lobby_command = LobbyCommand::from_line(line);
    if (!lobby_command) {
        return false;
    }
    switch (lobby_command->kind()) {
        case LobbyCommand::Kind::play:
            handle_play(hdl, account_id);
            break;
        case LobbyCommand::Kind::watch:
            handle_watch(hdl, account_id, *lobby_command->room_code());
            break;
    }
    return true;
}

uint16_t GameServer::port() const {
    return port_;
}

void GameServer::stop() {
    running_ = false;

    if (started_) {
        ws_server_.get_io_service().post([this]() {
            websocketpp::lib::error_code ec;
            ws_server_.stop_listening(ec);
            ws_server_.stop();
        });
        started_ = false;
    }

    for (std::thread& thread : tick_threads_) {
        if (thread.joinable()) {
            thread.join();
        }
    }
    if (matchmaking_thread_.joinable()) {
        matchmaking_thread_.join();
    }
    if (io_thread_.joinable()) {
        io_thread_.join();
    }
}

void GameServer::run_partition_tick_loop(size_t partition_index) {
    auto next_deadline = std::chrono::steady_clock::now();
    while (running_) {
        std::vector<RoomRegistry::Entry> entries = rooms_.rooms_in_partition(partition_index);
        try {
            for (const RoomRegistry::Entry& entry : entries) {
                entry.room->tick(constants::kServerTickMs);
            }
        } catch (const std::exception&) {
            running_ = false;
            break;
        }

        for (const RoomRegistry::Entry& entry : entries) {
            GameSnapshot snap = entry.room->snapshot();
            nlohmann::json json = snap;
            broadcast(entry.room_id, json.dump());
        }

        next_deadline += std::chrono::milliseconds(constants::kServerTickMs);
        std::this_thread::sleep_until(next_deadline);
    }
}

void GameServer::run_matchmaking_loop() {
    auto next_deadline = std::chrono::steady_clock::now();
    while (running_) {
        {
            std::lock_guard<std::mutex> lock(matchmaking_mutex_);
            matchmaking_.tick(constants::kServerTickMs);
            if (waiting_account_id_) {
                std::optional<long long> waiting_ms = matchmaking_.waiting_ms(*waiting_account_id_);
                if (waiting_ms && *waiting_ms >= constants::kMatchmakingTimeoutSeconds * 1000LL) {
                    matchmaking_.cancel(*waiting_account_id_);
                    std::optional<websocketpp::connection_hdl> waiting_hdl = connections_.hdl_for_account(*waiting_account_id_);
                    if (waiting_hdl) {
                        send_to(*waiting_hdl, LobbyReply::timeout().to_line());
                    }
                    waiting_account_id_.reset();
                }
            }
        }

        next_deadline += std::chrono::milliseconds(constants::kServerTickMs);
        std::this_thread::sleep_until(next_deadline);
    }
}

void GameServer::broadcast(const std::string& room_id, const std::string& payload) {
    GameRoom* room = rooms_.find(room_id);
    if (!room) {
        return;
    }
    std::vector<websocketpp::connection_hdl> targets;
    for (const Member& member : room->members()) {
        std::optional<websocketpp::connection_hdl> hdl = connections_.hdl_for(member.id);
        if (hdl) {
            targets.push_back(*hdl);
        }
    }
    for (const auto& hdl : targets) {
        send_to(hdl, payload);
    }
}

void GameServer::send_to(websocketpp::connection_hdl hdl, const std::string& payload) {
    websocketpp::lib::error_code ec;
    ws_server_.send(hdl, payload, websocketpp::frame::opcode::text, ec);
}
