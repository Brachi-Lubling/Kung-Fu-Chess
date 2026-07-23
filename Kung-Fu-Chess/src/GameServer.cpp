#include "GameServer.h"

#include <cassert>
#include <chrono>
#include <exception>
#include <vector>

#include <nlohmann/json.hpp>

#include "AuthCommand.h"
#include "AuthCommandProcessor.h"
#include "AuthReply.h"
#include "GameSnapshotJson.h"
#include "RoomIdUtils.h"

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

void GameServer::start(uint16_t port) {
    if (running_.exchange(true)) {
        return;
    }

    ws_server_.init_asio();
    ws_server_.set_access_channels(websocketpp::log::alevel::none);
    ws_server_.clear_access_channels(websocketpp::log::alevel::all);
    ws_server_.set_error_channels(websocketpp::log::elevel::none);

    ws_server_.set_open_handler([this](websocketpp::connection_hdl hdl) {
        std::optional<std::string> room_id = RoomIdUtils::from_resource(ws_server_.get_con_from_hdl(hdl)->get_resource());
        if (!room_id) {
            // No room to route to; leave the connection open but untracked,
            // same "malformed input is silently ignored" policy as elsewhere.
            return;
        }
        std::lock_guard<std::mutex> lock(mutex_);
        // Still creates the room up front (so it exists to tick/broadcast to
        // even before anyone logs in), but no longer claims a seat in it;
        // that now happens on successful login (see the message handler
        // below), so color/account_id both start unset.
        get_or_create_room(*room_id);
        connection_info_[hdl] = ConnectionInfo{ *room_id, std::nullopt, std::nullopt };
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

        std::optional<AuthCommand> auth_command = AuthCommand::from_line(msg->get_payload());
        if (auth_command) {
            if (it->second.account_id.has_value()) {
                send_to(hdl, AuthReply::fail("already_logged_in").to_line());
                return;
            }
            AuthReply reply = AuthCommandProcessor::apply(accounts_, *auth_command);
            send_to(hdl, reply.to_line());
            if (reply.kind() == AuthReply::Kind::ok) {
                it->second.account_id = reply.account_id();
                it->second.color = get_or_create_room(it->second.room_id).claim_seat();
            }
            return;
        }

        if (!it->second.account_id.has_value()) {
            // Not logged in yet; same "ignore unauthorized input" policy used
            // everywhere else.
            return;
        }
        get_or_create_room(it->second.room_id).apply_command(msg->get_payload(), it->second.color);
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
    // sleep_until against an absolute deadline (rather than repeated sleep_for(kTickMs))
    // avoids compounding drift from the OS timer's coarse resolution, keeping the
    // virtual clock from lagging behind wall-clock time over many iterations.
    auto next_deadline = std::chrono::steady_clock::now();
    while (running_) {
        try {
            tick(kTickMs);
        } catch (const std::exception&) {
            // Stop rather than retry into the same failure every kTickMs;
            // pre-thread, an exception from tick() would have reached the caller.
            running_ = false;
            break;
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

        next_deadline += std::chrono::milliseconds(kTickMs);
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
