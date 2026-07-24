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
    // A command is an intentional action that should bring a room into
    // existence (mirroring the future WS-open-creates-a-room behavior),
    // unlike snapshot()'s read-only "no such room" semantics below.
    GameRoom& room = get_or_create_room(room_id);
    room.apply_command(line, acting_color);
}

std::optional<GameSnapshot> GameServer::snapshot(const std::string& room_id) const {
    std::lock_guard<std::mutex> lock(mutex_);
    // A read-only query never fabricates a room, unlike apply_command above.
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
        // Still (or newly) the sole waiter; enqueue() above either created that slot or
        // just refreshed its wait-clock.
        waiting_account_id_ = account_id;
        send_to(hdl, LobbyReply::searching().to_line());
        return;
    }

    // This connection was the 2nd arrival: enqueue() above paired it with whoever was
    // already waiting. Pre-create the room so it's ready the instant either side's next
    // message references it.
    get_or_create_room(match->room_code);
    info.room_id = match->room_code;
    info.color = match->color;
    send_to(hdl, LobbyReply::matched(match->room_code, match->color).to_line());

    // The previously-waiting connection just got paired too; find it and deliver its own
    // matched reply.
    const int other_account_id = *waiting_account_id_;
    waiting_account_id_.reset();
    std::optional<Match> other_match = matchmaking_.poll(other_account_id);
    if (!other_match) {
        return; // shouldn't happen: enqueue() above paired the two waiters atomically
    }
    auto other_it = find_connection_by_account(other_account_id);
    if (other_it != connection_info_.end()) {
        other_it->second.room_id = other_match->room_code;
        other_it->second.color = other_match->color;
        send_to(other_it->first, LobbyReply::matched(other_match->room_code, other_match->color).to_line());
    }
}

void GameServer::handle_watch(websocketpp::connection_hdl hdl, ConnectionInfo& info, const std::string& room_code) {
    auto room_it = rooms_.find(room_code);
    if (room_it == rooms_.end()) {
        send_to(hdl, LobbyReply::watch_fail("room_not_found").to_line());
        return;
    }

    // A spectator: room assigned, color left std::nullopt.
    info.room_id = room_code;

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

    ws_server_.init_asio();
    ws_server_.set_access_channels(websocketpp::log::alevel::none);
    ws_server_.clear_access_channels(websocketpp::log::alevel::all);
    ws_server_.set_error_channels(websocketpp::log::elevel::none);

    ws_server_.set_open_handler([this](websocketpp::connection_hdl hdl) {
        std::lock_guard<std::mutex> lock(mutex_);
        // Every connection is tracked from the moment it opens, but starts out
        // roomless; a lobby command (see the message handler below) is what
        // assigns room_id/color, once this connection has also logged in.
        connection_info_[hdl] = ConnectionInfo{ std::nullopt, std::nullopt, std::nullopt };
    });
    ws_server_.set_close_handler([this](websocketpp::connection_hdl hdl) {
        std::lock_guard<std::mutex> lock(mutex_);
        connection_info_.erase(hdl);
    });
    ws_server_.set_message_handler([this](websocketpp::connection_hdl hdl, WsServer::message_ptr msg) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = connection_info_.find(hdl);
        if (it == connection_info_.end()) {
            // Shouldn't normally happen (open fires before any message); same
            // "drop silently" policy as any other unrouted/malformed input.
            return;
        }
        ConnectionInfo& info = it->second;

        std::optional<AuthCommand> auth_command = AuthCommand::from_line(msg->get_payload());
        if (auth_command) {
            if (info.account_id.has_value()) {
                send_to(hdl, AuthReply::fail("already_logged_in").to_line());
                return;
            }
            AuthReply reply = AuthCommandProcessor::apply(accounts_, *auth_command);
            send_to(hdl, reply.to_line());
            if (reply.kind() == AuthReply::Kind::ok) {
                info.account_id = reply.account_id();
            }
            return;
        }

        if (info.account_id.has_value() && !info.room_id.has_value()) {
            std::optional<LobbyCommand> lobby_command = LobbyCommand::from_line(msg->get_payload());
            if (lobby_command) {
                switch (lobby_command->kind()) {
                    case LobbyCommand::Kind::play:
                        handle_play(hdl, info);
                        break;
                    case LobbyCommand::Kind::watch:
                        handle_watch(hdl, info, *lobby_command->room_code());
                        break;
                }
                return;
            }
        }

        if (!info.account_id.has_value() || !info.room_id.has_value()) {
            // Not logged in yet, or logged in but hasn't chosen play/watch yet (e.g. a
            // stray game command); same "ignore unauthorized input" policy used
            // everywhere else.
            return;
        }
        get_or_create_room(*info.room_id).apply_command(msg->get_payload(), info.color);
    });

    ws_server_.listen(port);
    ws_server_.start_accept();
    started_ = true;

    websocketpp::lib::asio::error_code ec;
    auto endpoint = ws_server_.get_local_endpoint(ec);
    // Should never fail right after a successful listen(); an assert is more
    // honest here than silently handing back the OS-assign sentinel (0) as
    // if it were the real bound port.
    assert(!ec && "GameServer::start: get_local_endpoint failed after listen()");
    port_ = ec ? port : endpoint.port();

    io_thread_ = std::thread([this] { ws_server_.run(); });
    tick_thread_ = std::thread(&GameServer::run_tick_loop, this);
}

uint16_t GameServer::port() const {
    return port_;
}

void GameServer::stop() {
    running_ = false;

    if (started_) {
        // stop_listening()/stop() mutate transport state (the acceptor, the
        // io_service itself) that io_thread_ concurrently touches via its
        // perpetually-outstanding async_accept; calling them directly from
        // this (foreign) thread would race that. Posting onto ws_server_'s
        // own io_service runs them serialized with everything else already
        // scheduled there instead. ws_server_.stop() makes run() return, so
        // io_thread_ exits on its own once this handler completes.
        //
        // This is an abrupt teardown, not a graceful WS close handshake:
        // stop() halts the io_service before any close frame we might queue
        // here could actually be written, so connected clients just see the
        // TCP connection drop. Nothing in this codebase distinguishes that
        // from a clean close yet, so there's no handshake-draining logic.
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
    // sleep_until against an absolute deadline (rather than repeated
    // sleep_for(constants::kServerTickMs)) avoids compounding drift from the OS timer's
    // coarse resolution, keeping the virtual clock from lagging behind wall-clock time
    // over many iterations.
    auto next_deadline = std::chrono::steady_clock::now();
    while (running_) {
        try {
            tick(constants::kServerTickMs);
        } catch (const std::exception&) {
            // Stop rather than retry into the same failure every tick;
            // pre-thread, an exception from tick() would have reached the caller.
            running_ = false;
            break;
        }

        // Advances matchmaking_'s wait-clock and, if the sole waiter has been waiting
        // past the timeout, cancels it and notifies its connection -- a short, self-
        // contained lock scope (like the one below), not held across the blocking
        // sends further down.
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

        // Snapshot which rooms currently exist first (without holding
        // mutex_ across snapshot()/broadcast(), which each take it
        // themselves) so a room created mid-tick just waits for the next
        // iteration rather than racing this one.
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
    std::lock_guard<std::mutex> lock(mutex_);
    for (const auto& [hdl, info] : connection_info_) {
        if (info.room_id != room_id) {
            continue;
        }
        send_to(hdl, payload);
    }
}

void GameServer::send_to(websocketpp::connection_hdl hdl, const std::string& payload) {
    websocketpp::lib::error_code ec;
    ws_server_.send(hdl, payload, websocketpp::frame::opcode::text, ec);
}
