// Linux/CMake only -- this executable is never built by the MSVC/.sln workflow.
#include "Constants.h"
#include "allocator/RedisInstanceDirectory.h"
#include "gateway/GatewayServer.h"
#include "server/ConnectionRegistry.h"
#include "server/RedisPubSubChannel.h"
#include "server/ServerConfig.h"
#include "server/ShardChannelNames.h"

#include <atomic>
#include <chrono>
#include <csignal>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <mutex>
#include <optional>
#include <stdexcept>
#include <string>
#include <thread>
#include <unordered_map>
#include <utility>

#pragma warning(push, 0)
#include <websocketpp/config/asio_no_tls.hpp>
#include <websocketpp/server.hpp>
#pragma warning(pop)

namespace {

std::atomic<bool> shutdown_requested{ false };

void signal_handler(int) {
    shutdown_requested = true;
}

std::optional<std::string> read_env(const char* name) {
    const char* value = std::getenv(name);
    if (value == nullptr) {
        return std::nullopt;
    }
    return std::string(value);
}

std::pair<std::string, int> parse_redis_url(const std::string& redis_url) {
    const size_t colon = redis_url.find(':');
    if (colon == std::string::npos) {
        throw std::runtime_error("REDIS_URL must be host:port, got: " + redis_url);
    }
    return { redis_url.substr(0, colon), std::stoi(redis_url.substr(colon + 1)) };
}

// Owns one RedisPubSubChannel + background thread per Shard instance the Gateway has
// ever routed a connection to, created lazily on first use. A Gateway talks to a small,
// slowly-changing set of instances, so channels are kept for the process's lifetime
// rather than torn down between uses.
class RedisChannelPool {
public:
    using ReplyHandler =
        std::function<void(const std::string& instance_id, ConnectionId connection_id, const std::string& line)>;

    RedisChannelPool(std::string host, int port) : host_(std::move(host)), port_(port) {
    }

    ~RedisChannelPool() {
        stop_all();
    }

    RedisChannelPool(const RedisChannelPool&) = delete;
    RedisChannelPool& operator=(const RedisChannelPool&) = delete;

    void set_reply_handler(ReplyHandler handler) {
        reply_handler_ = std::move(handler);
    }

    void forward(const std::string& instance_id, ConnectionId connection_id, const std::string& line) {
        ensure_channel(instance_id).publish(connection_id, line);
    }

    // Stops and joins every channel's background thread. Must be called (and finish)
    // while the GatewayServer this pool's reply handler references is still alive --
    // the pool's threads call into it, so they must be fully stopped before it isn't.
    void stop_all() {
        std::lock_guard<std::mutex> lock(mutex_);
        for (auto& [instance_id, entry] : channels_) {
            entry.channel->stop();
        }
        for (auto& [instance_id, entry] : channels_) {
            if (entry.thread.joinable()) {
                entry.thread.join();
            }
        }
        channels_.clear();
    }

private:
    struct ChannelEntry {
        std::unique_ptr<RedisPubSubChannel> channel;
        std::thread thread;
    };

    RedisPubSubChannel& ensure_channel(const std::string& instance_id) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = channels_.find(instance_id);
        if (it != channels_.end()) {
            return *it->second.channel;
        }

        auto channel = std::make_unique<RedisPubSubChannel>(
            host_, port_, shard_channel_names::reply(instance_id), shard_channel_names::cmd(instance_id));
        RedisPubSubChannel* raw = channel.get();
        std::thread thread([this, raw, instance_id] {
            raw->run([this, instance_id](ConnectionId connection_id, const std::string& line) {
                if (reply_handler_) {
                    reply_handler_(instance_id, connection_id, line);
                }
            });
        });

        ChannelEntry& entry = channels_[instance_id];
        entry.channel = std::move(channel);
        entry.thread = std::move(thread);
        return *entry.channel;
    }

    std::string host_;
    int port_;
    ReplyHandler reply_handler_;
    std::mutex mutex_;
    std::unordered_map<std::string, ChannelEntry> channels_;
};

int run() {
    const std::optional<std::string> redis_url = read_env("REDIS_URL");
    if (!redis_url) {
        throw std::runtime_error("REDIS_URL is required for the Gateway (host:port)");
    }
    const auto [redis_host, redis_port] = parse_redis_url(*redis_url);

    RedisInstanceDirectory instances(redis_host, redis_port);
    RedisChannelPool pool(redis_host, redis_port);

    using WsServer = websocketpp::server<websocketpp::config::asio>;
    WsServer ws_server;
    ConnectionRegistry connections;

    GatewayServer gateway(
        instances,
        [&pool](const std::string& instance_id, ConnectionId id, const std::string& line) {
            pool.forward(instance_id, id, line);
        },
        [&ws_server, &connections](ConnectionId id, const std::string& line) {
            std::optional<websocketpp::connection_hdl> hdl = connections.hdl_for(id);
            if (hdl) {
                websocketpp::lib::error_code ec;
                ws_server.send(*hdl, line, websocketpp::frame::opcode::text, ec);
            }
        });

    pool.set_reply_handler([&gateway](const std::string& instance_id, ConnectionId id, const std::string& line) {
        gateway.handle_shard_reply(instance_id, id, line);
    });

    ws_server.init_asio();
    ws_server.set_access_channels(websocketpp::log::alevel::none);
    ws_server.clear_access_channels(websocketpp::log::alevel::all);
    ws_server.set_error_channels(websocketpp::log::elevel::none);

    ws_server.set_open_handler([&connections](websocketpp::connection_hdl hdl) { connections.open(hdl); });
    ws_server.set_close_handler([&connections, &gateway](websocketpp::connection_hdl hdl) {
        std::optional<ConnectionId> id = connections.close(hdl);
        if (id) {
            gateway.handle_client_disconnect(*id);
        }
    });
    ws_server.set_message_handler(
        [&connections, &gateway](websocketpp::connection_hdl hdl, WsServer::message_ptr msg) {
            std::optional<ConnectionId> id = connections.id_for(hdl);
            if (id) {
                gateway.handle_client_line(*id, msg->get_payload());
            }
        });

    const uint16_t port = ServerConfig::resolve_port(read_env("KFC_PORT"), constants::kServerPort);
    ws_server.listen(port);
    ws_server.start_accept();

    std::thread io_thread([&ws_server] { ws_server.run(); });

    std::cout << "Gateway listening on port " << port << "...\n";

    while (!shutdown_requested) {
        std::this_thread::sleep_for(std::chrono::milliseconds(constants::kShutdownPollMs));
    }

    std::cout << "Shutting down...\n";
    ws_server.get_io_service().post([&ws_server]() {
        websocketpp::lib::error_code ec;
        ws_server.stop_listening(ec);
        ws_server.stop();
    });
    if (io_thread.joinable()) {
        io_thread.join();
    }
    // Explicit, before returning: pool's threads call gateway.handle_shard_reply, so
    // they must stop while `gateway` is still in scope, not rely on destruction order.
    pool.stop_all();

    return 0;
}

}

int main() {
    std::signal(SIGINT, signal_handler);
    std::signal(SIGTERM, signal_handler);

    try {
        return run();
    } catch (const std::exception& e) {
        std::cerr << "Fatal startup error: " << e.what() << "\n";
        return 1;
    }
}
