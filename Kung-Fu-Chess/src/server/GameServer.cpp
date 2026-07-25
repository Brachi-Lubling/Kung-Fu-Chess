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
    : board_factory_(std::move(board_factory)), move_ms_per_cell_(move_ms_per_cell), accounts_(accounts_db_path) {
}

GameServer::~GameServer() {
    stop();
}

void GameServer::tick(int milliseconds) {
    std::lock_guard<std::mutex> lock(mutex_);
    for (auto& [room_id, room] : rooms_) {
        room->tick(milliseconds);
    }
}

void GameServer::apply_command(const std::string& room_id, const std::string& line, Color acting_color) {
    std::lock_guard<std::mutex> lock(mutex_);
    GameRoom& room = get_or_create_room(room_id);
    room.apply_command(line, acting_color);
}

std::optional<GameSnapshot> GameServer::snapshot(const std::string& room_id) const {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = rooms_.find(room_id);
    if (it == rooms_.end()) {
        return std::nullopt;
    }
    return it->second->snapshot();
}

GameRoom& GameServer::get_or_create_room(const std::string& room_id) {
    auto it = rooms_.find(room_id);
    if (it == rooms_.end()) {
        it = rooms_.emplace(room_id, std::make_unique<GameRoom>(board_factory_(), move_ms_per_cell_)).first;
    }
    return *it->second;
}

GameServer::ConnectionMap::iterator GameServer::find_connection_by_account(int account_id) {
    for (auto it = connection_info_.begin(); it != connection_info_.end(); ++it) {
        if (it->second.account_id == account_id) {
            return it;
        }
    }
    return connection_info_.end();
}

void GameServer::handle_play(websocketpp::connection_hdl hdl, ConnectionInfo& info) {
    const int account_id = *info.account_id;
    matchmaking_.enqueue(account_id);
    std::optional<Match> match = matchmaking_.poll(account_id);
    if (!match) {
        waiting_account_id_ = account_id;
        send_to(hdl, LobbyReply::searching().to_line());
        return;
    }

    GameRoom& room = get_or_create_room(match->room_code);
    info.room_id = match->room_code;
    info.color = match->color;
    room.add_member(hdl_to_id_.at(hdl), match->color, account_id);
    send_to(hdl, LobbyReply::matched(match->room_code, match->color).to_line());

    const int other_account_id = *waiting_account_id_;
    waiting_account_id_.reset();
    std::optional<Match> other_match = matchmaking_.poll(other_account_id);
    if (!other_match) {
        return;
    }
    auto other_it = find_connection_by_account(other_account_id);
    if (other_it != connection_info_.end()) {
        other_it->second.room_id = other_match->room_code;
        other_it->second.color = other_match->color;
        room.add_member(hdl_to_id_.at(other_it->first), other_match->color, *other_it->second.account_id);
        send_to(other_it->first, LobbyReply::matched(other_match->room_code, other_match->color).to_line());
    }
}

void GameServer::handle_watch(websocketpp::connection_hdl hdl, ConnectionInfo& info, const std::string& room_code) {
    auto room_it = rooms_.find(room_code);
    if (room_it == rooms_.end()) {
        send_to(hdl, LobbyReply::watch_fail("room_not_found").to_line());
        return;
    }

    info.room_id = room_code;
    room_it->second->add_member(hdl_to_id_.at(hdl), std::nullopt, *info.account_id);

    bool white_occupied = false;
    bool black_occupied = false;
    for (const auto& entry : connection_info_) {
        const ConnectionInfo& other_info = entry.second;
        if (other_info.room_id != room_code) {
            continue;
        }
        if (other_info.color == Color::w) {
            white_occupied = true;
        } else if (other_info.color == Color::b) {
            black_occupied = true;
        }
    }
    send_to(hdl, LobbyReply::watch_joined(room_code, white_occupied, black_occupied).to_line());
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
    tick_thread_ = std::thread(&GameServer::run_tick_loop, this);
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
    std::lock_guard<std::mutex> lock(mutex_);
    connection_info_[hdl] = ConnectionInfo{ std::nullopt, std::nullopt, std::nullopt };
    const ConnectionId id = next_connection_id_++;
    hdl_to_id_[hdl] = id;
    id_to_hdl_[id] = hdl;
}

void GameServer::on_close(websocketpp::connection_hdl hdl) {
    std::lock_guard<std::mutex> lock(mutex_);
    auto info_it = connection_info_.find(hdl);
    std::optional<std::string> room_id = info_it != connection_info_.end() ? info_it->second.room_id : std::nullopt;

    auto id_it = hdl_to_id_.find(hdl);
    if (room_id && id_it != hdl_to_id_.end()) {
        auto room_it = rooms_.find(*room_id);
        if (room_it != rooms_.end()) {
            room_it->second->remove_member(id_it->second);
        }
    }

    connection_info_.erase(hdl);
    if (id_it != hdl_to_id_.end()) {
        id_to_hdl_.erase(id_it->second);
        hdl_to_id_.erase(id_it);
    }
}

void GameServer::on_message(websocketpp::connection_hdl hdl, WsServer::message_ptr msg) {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = connection_info_.find(hdl);
    if (it == connection_info_.end()) {
        return;
    }
    ConnectionInfo& info = it->second;
    const std::string& line = msg->get_payload();

    if (try_handle_auth(hdl, info, line)) {
        return;
    }
    if (info.account_id.has_value() && !info.room_id.has_value() && try_handle_lobby(hdl, info, line)) {
        return;
    }
    if (!info.account_id.has_value() || !info.room_id.has_value()) {
        return;
    }
    get_or_create_room(*info.room_id).apply_command(line, info.color);
}

bool GameServer::try_handle_auth(websocketpp::connection_hdl hdl, ConnectionInfo& info, const std::string& line) {
    std::optional<AuthCommand> auth_command = AuthCommand::from_line(line);
    if (!auth_command) {
        return false;
    }
    if (info.account_id.has_value()) {
        send_to(hdl, AuthReply::fail("already_logged_in").to_line());
        return true;
    }
    AuthReply reply = AuthCommandProcessor::apply(accounts_, *auth_command);
    send_to(hdl, reply.to_line());
    if (reply.kind() == AuthReply::Kind::ok) {
        info.account_id = reply.account_id();
    }
    return true;
}

bool GameServer::try_handle_lobby(websocketpp::connection_hdl hdl, ConnectionInfo& info, const std::string& line) {
    std::optional<LobbyCommand> lobby_command = LobbyCommand::from_line(line);
    if (!lobby_command) {
        return false;
    }
    switch (lobby_command->kind()) {
        case LobbyCommand::Kind::play:
            handle_play(hdl, info);
            break;
        case LobbyCommand::Kind::watch:
            handle_watch(hdl, info, *lobby_command->room_code());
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

    if (tick_thread_.joinable()) {
        tick_thread_.join();
    }
    if (io_thread_.joinable()) {
        io_thread_.join();
    }
}

void GameServer::run_tick_loop() {
    auto next_deadline = std::chrono::steady_clock::now();
    while (running_) {
        try {
            tick(constants::kServerTickMs);
        } catch (const std::exception&) {
            running_ = false;
            break;
        }

        {
            std::lock_guard<std::mutex> lock(mutex_);
            matchmaking_.tick(constants::kServerTickMs);
            if (waiting_account_id_) {
                std::optional<long long> waiting_ms = matchmaking_.waiting_ms(*waiting_account_id_);
                if (waiting_ms && *waiting_ms >= constants::kMatchmakingTimeoutSeconds * 1000LL) {
                    matchmaking_.cancel(*waiting_account_id_);
                    auto waiting_it = find_connection_by_account(*waiting_account_id_);
                    if (waiting_it != connection_info_.end()) {
                        send_to(waiting_it->first, LobbyReply::timeout().to_line());
                    }
                    waiting_account_id_.reset();
                }
            }
        }

        std::vector<std::string> room_ids;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            room_ids.reserve(rooms_.size());
            for (const auto& [room_id, room] : rooms_) {
                room_ids.push_back(room_id);
            }
        }
        for (const std::string& room_id : room_ids) {
            std::optional<GameSnapshot> snap = snapshot(room_id);
            if (snap) {
                nlohmann::json json = *snap;
                broadcast(room_id, json.dump());
            }
        }

        next_deadline += std::chrono::milliseconds(constants::kServerTickMs);
        std::this_thread::sleep_until(next_deadline);
    }
}

void GameServer::broadcast(const std::string& room_id, const std::string& payload) {
    std::vector<websocketpp::connection_hdl> targets;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        auto room_it = rooms_.find(room_id);
        if (room_it == rooms_.end()) {
            return;
        }
        for (const Member& member : room_it->second->members()) {
            auto hdl_it = id_to_hdl_.find(member.id);
            if (hdl_it != id_to_hdl_.end()) {
                targets.push_back(hdl_it->second);
            }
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
