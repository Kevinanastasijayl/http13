#pragma once
// Tầng Ứng dụng: HttpServer quản lý vòng đời (UC-S01..S05) và điều phối phiên (UC-S06).
#include <atomic>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "FileStore.h"
#include "HttpRequestParser.h"
#include "RequestRouter.h"
#include "ServerConfig.h"
#include "TcpServerSocket.h"
#include "WorkerPool.h"

enum class ServerState { Stopped, Starting, Running, Stopping };
const char* toString(ServerState s);

struct StatusInfo {
    ServerState state;
    ServerConfig config;      // cấu hình đang chờ (sẽ áp dụng ở lần start sau)
    ServerConfig active;      // cấu hình đang chạy (hợp lệ khi Running)
    bool configPending;       // config khác active khi đang Running
    std::uint64_t totalSessions;
    size_t activeWorkers, queued;
};

class HttpServer {
public:
    HttpServer() = default;
    ~HttpServer();

    bool start(std::string& msg);     // UC-S01
    bool stop(std::string& msg);      // UC-S02
    bool restart(std::string& msg);   // UC-S03
    StatusInfo status() const;        // UC-S04
    bool configure(const std::vector<std::pair<std::string, std::string>>& kv, std::string& err);

    ServerState state() const { return state_.load(); }

private:
    bool startLocked(std::string& msg);
    bool stopLocked(std::string& msg);
    void acceptLoop();                       // UC-S05
    void handleSession(const Session& s);    // UC-S06

    std::mutex lifecycleMutex_;
    mutable std::mutex cfgMutex_;
    std::atomic<ServerState> state_{ServerState::Stopped};
    ServerConfig config_, active_;

    std::unique_ptr<TcpServerSocket> listener_;
    std::unique_ptr<FileStore> store_;
    std::unique_ptr<RequestRouter> router_;
    std::unique_ptr<HttpRequestParser> parser_;
    std::unique_ptr<WorkerPool> pool_;
    std::thread acceptThread_;
    std::atomic<bool> acceptRunning_{false};
    std::atomic<std::uint64_t> sessionCounter_{0};
};
