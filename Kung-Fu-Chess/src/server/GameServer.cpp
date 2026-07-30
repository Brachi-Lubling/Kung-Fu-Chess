#include "server/GameServer.h"

#include <algorithm>
#include <cassert>
#include <chrono>
#include <exception>
#include <iostream>
#include <vector>

#include <nlohmann/json.hpp>

#include "auth/AuthCommand.h"
#include "auth/AuthCommandProcessor.h"
#include "auth/AuthReply.h"
#include "Constants.h"
#include "protocol/GameSnapshotJson.h"
#include "rating/GameRatingUpdater.h"

namespace {

void sleep_until_next_tick(std::chrono::steady_clock::time_point& deadline) {
    deadline = std::max(deadline + std::chrono::milliseconds(constants::kServerTickMs),
                         std::chrono::steady_clock::now());
    std::this_thread::sleep_until(deadline);
}

}

GameServer::GameServer(AccountStore& accounts, InstanceDirectory& instances, MatchHandoffStore& handoffs,
                        Matchmaker& matchmaker, BoardFactory board_factory, long long move_ms_per_cell,
                        RoomTicker room_ticker, SnapshotPublisher publisher, std::string instance_id,
                        std::string host, uint16_t port, ReplySender reply_sender)
    : board_factory_(std::move(board_factory)), move_ms_per_cell_(move_ms_per_cell),
      room_ticker_(std::move(room_ticker)), publisher_(std::move(publisher)), reply_sender_(std::move(reply_sender)),
      accounts_(accounts), rooms_(static_cast<size_t>(constants::kTickThreadCount), board_factory_, move_ms_per_cell_),
      lobby_(
          rooms_, sessions_, accounts_, instances, handoffs, matchmaker,
          [this](ConnectionId id, const std::string& line) { send_to_id(id, line); },
          nullptr, std::move(instance_id), std::move(host), port) {
    if (!publisher_) {
        publisher_ = [this](const std::string&, const GameRoom& room, const std::string& payload) {
            broadcast(room, payload);
        };
    }
    if (!reply_sender_) {
        reply_sender_ = [this](ConnectionId id, const std::string& payload) {
            std::optional<websocketpp::connection_hdl> hdl = connections_.hdl_for(id);
            if (hdl) {
                send_to(*hdl, payload);
            }
        };
    }
}

GameServer::~GameServer() {
    stop();
}

void GameServer::tick(int milliseconds) {
    for (size_t p = 0; p < rooms_.partition_count(); ++p) {
        for (const RoomRegistry::Entry& entry : rooms_.rooms_in_partition(p)) {
            entry.room->tick(milliseconds);
            GameRatingUpdater::apply(*entry.room, accounts_);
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

void GameServer::start_ticking() {
    if (running_.exchange(true)) {
        return;
    }
    launch_worker_threads();
}

void GameServer::launch_worker_threads() {
    tick_threads_.reserve(static_cast<size_t>(constants::kTickThreadCount));
    for (size_t i = 0; i < static_cast<size_t>(constants::kTickThreadCount); ++i) {
        tick_threads_.emplace_back(&GameServer::run_partition_tick_loop, this, i);
    }
    matchmaking_thread_ = std::thread(&GameServer::run_matchmaking_loop, this);
}

void GameServer::start(uint16_t port) {
    if (running_.exchange(true)) {
        return;
    }

    try {
        configure_ws_server();
        install_handlers();

        ws_server_.listen(port);
        started_ = true;
        ws_server_.start_accept();

        websocketpp::lib::asio::error_code ec;
        auto endpoint = ws_server_.get_local_endpoint(ec);
        assert(!ec && "GameServer::start: get_local_endpoint failed after listen()");
        port_ = ec ? port : endpoint.port();

        io_thread_ = std::thread([this] { ws_server_.run(); });
        launch_worker_threads();
    } catch (...) {
        running_ = false;
        if (started_ && !io_thread_.joinable()) {
            websocketpp::lib::error_code stop_ec;
            ws_server_.stop_listening(stop_ec);
            ws_server_.stop();
        }
        throw;
    }
}

void GameServer::configure_ws_server() {
    if (!asio_initialized_) {
        ws_server_.init_asio();
        asio_initialized_ = true;
    }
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
    sessions_.open(connections_.open(hdl));
}

void GameServer::on_close(websocketpp::connection_hdl hdl) {
    std::optional<ConnectionId> id = connections_.close(hdl);
    if (!id) {
        return;
    }
    handle_disconnect(*id);
}

void GameServer::handle_disconnect(ConnectionId id) {
    std::optional<Session> closed = sessions_.close(id);
    if (closed && closed->room_id) {
        GameRoom* room = rooms_.find(*closed->room_id);
        if (room) {
            room->disconnect_member(id);
        }
    }
}

void GameServer::on_message(websocketpp::connection_hdl hdl, WsServer::message_ptr msg) {
    std::optional<ConnectionId> id = connections_.id_for(hdl);
    if (!id) {
        return;
    }
    handle_line(*id, msg->get_payload());
}

void GameServer::handle_line(ConnectionId id, const std::string& line) {
    if (line == constants::kDisconnectSentinel) {
        handle_disconnect(id);
        return;
    }

    std::optional<Session> session = sessions_.find(id);
    if (!session) {
        // The real socket path opens a session eagerly (see on_open) before any line
        // can arrive; a Shard fed over Redis has no such notification, so the first
        // line ever seen for a connection id implicitly opens it here instead.
        sessions_.open(id);
        session = sessions_.find(id);
    }

    if (try_handle_auth(id, session->account_id.has_value(), line)) {
        return;
    }
    if (session->account_id.has_value() && !session->room_id.has_value() &&
        lobby_.try_handle(id, *session->account_id, line)) {
        return;
    }
    if (!session->account_id.has_value() || !session->room_id.has_value()) {
        return;
    }
    rooms_.get_or_create(*session->room_id).apply_command(id, line);
}

bool GameServer::try_handle_auth(ConnectionId id, bool already_logged_in, const std::string& line) {
    std::optional<AuthCommand> auth_command = AuthCommand::from_line(line);
    if (!auth_command) {
        return false;
    }
    if (already_logged_in) {
        send_to_id(id, AuthReply::fail(AuthReply::Reason::already_logged_in).to_line());
        return true;
    }
    AuthReply reply = AuthCommandProcessor::apply(accounts_, *auth_command);
    send_to_id(id, reply.to_line());
    if (reply.kind() == AuthReply::Kind::ok) {
        sessions_.set_account_id(id, *reply.account_id());
    }
    return true;
}

void GameServer::send_to_id(ConnectionId id, const std::string& payload) {
    reply_sender_(id, payload);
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
        for (const RoomRegistry::Entry& entry : entries) {
            tick_and_publish_room(entry);
        }

        sleep_until_next_tick(next_deadline);
    }
}

void GameServer::tick_and_publish_room(const RoomRegistry::Entry& entry) {
    try {
        room_ticker_(entry.room_id, *entry.room, constants::kServerTickMs);
        GameRatingUpdater::apply(*entry.room, accounts_);
        GameSnapshot snap = entry.room->snapshot();
        nlohmann::json json = snap;
        publisher_(entry.room_id, *entry.room, json.dump());
    } catch (const std::exception& e) {
        std::cerr << "GameServer: tick threw in room '" << entry.room_id << "': " << e.what() << '\n';
    } catch (...) {
        std::cerr << "GameServer: tick threw unknown exception in room '" << entry.room_id << "'" << '\n';
    }
}

void GameServer::run_matchmaking_loop() {
    auto next_deadline = std::chrono::steady_clock::now();
    while (running_) {
        lobby_.tick(constants::kServerTickMs);

        sleep_until_next_tick(next_deadline);
    }
}

void GameServer::broadcast(const GameRoom& room, const std::string& payload) {
    std::vector<websocketpp::connection_hdl> targets;
    for (const Member& member : room.members()) {
        std::optional<websocketpp::connection_hdl> hdl = connections_.hdl_for(member.id);
        if (hdl) {
            targets.push_back(*hdl);
        }
    }
    for (const auto& hdl : targets) {
        if (has_unsent_payload(hdl)) {
            continue;
        }
        send_to(hdl, payload);
    }
}

bool GameServer::has_unsent_payload(websocketpp::connection_hdl hdl) {
    websocketpp::lib::error_code ec;
    WsServer::connection_ptr connection = ws_server_.get_con_from_hdl(hdl, ec);
    return !ec && connection && connection->get_buffered_amount() > 0;
}

void GameServer::send_to(websocketpp::connection_hdl hdl, const std::string& payload) {
    websocketpp::lib::error_code ec;
    ws_server_.send(hdl, payload, websocketpp::frame::opcode::text, ec);
}
