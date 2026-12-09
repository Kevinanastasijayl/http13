#include "HttpServer.h"

#include <chrono>

#include "Utils.h"

const char* toString(ServerState s) {
    switch (s) {
        case ServerState::Stopped: return "STOPPED";
        case ServerState::Starting: return "STARTING";
        case ServerState::Running: return "RUNNING";
        case ServerState::Stopping: return "STOPPING";
    }
    return "?";
}

HttpServer::~HttpServer() {
    std::string m;
    std::lock_guard<std::mutex> lk(lifecycleMutex_);
    stopLocked(m);
}

// ------------------------------------------------------------ vòng đời
bool HttpServer::start(std::string& msg) {
    std::lock_guard<std::mutex> lk(lifecycleMutex_);
    return startLocked(msg);
}

bool HttpServer::stop(std::string& msg) {
    std::lock_guard<std::mutex> lk(lifecycleMutex_);
    return stopLocked(msg);
}

bool HttpServer::restart(std::string& msg) {
    std::unique_lock<std::mutex> lk(lifecycleMutex_, std::try_to_lock);
    if (!lk.owns_lock()) {  // 2a: một thao tác vòng đời khác đang chạy
        msg = "Một thao tác start/stop/restart khác đang chạy";
        return false;
    }
    if (state_ == ServerState::Running) {
        std::string m;
        stopLocked(m);
        if (state_ != ServerState::Stopped) {  // 3a: không chồng listener mới lên listener cũ
            msg = "Stop thất bại: " + m;
            return false;
        }
    }
    return startLocked(msg);
}

bool HttpServer::startLocked(std::string& msg) {
    if (state_ == ServerState::Running || state_ == ServerState::Starting) {  // 1a
        msg = "Server đã RUNNING; không tạo listener thứ hai";
        return false;
    }
    state_ = ServerState::Starting;
    {
        std::lock_guard<std::mutex> lk(cfgMutex_);
        active_ = config_;
    }
    const ServerConfig cfg = active_;

    auto abort = [&](const std::string& why) {
        listener_.reset();
        pool_.reset();
        router_.reset();
        store_.reset();
        parser_.reset();
        state_ = ServerState::Stopped;
        msg = why;
        util::log("Start thất bại: " + why);
        return false;
    };

    // 3. Tạo socket, bind, listen, khởi động worker.
    store_ = std::make_unique<FileStore>(cfg.rootDir);
    std::string err;
    if (!store_->init(err)) return abort(err);
    router_ = std::make_unique<RequestRouter>(*store_);
    ParserLimits lim;
    lim.maxHeaderBytes = cfg.maxHeaderBytes;
    lim.maxBodyBytes = cfg.maxBodyBytes;
    parser_ = std::make_unique<HttpRequestParser>(lim);

    listener_ = std::make_unique<TcpServerSocket>();
    if (!listener_->bind(cfg.host, cfg.port, err)) return abort(err);
    if (!listener_->listen(128, err)) return abort(err);

    pool_ = std::make_unique<WorkerPool>(static_cast<size_t>(cfg.workers),
                                         static_cast<size_t>(cfg.queueLimit),
                                         [this](const Session& s) { handleSession(s); });
    pool_->start();
    acceptRunning_ = true;
    acceptThread_ = std::thread([this] { acceptLoop(); });

    // 4. Chuyển RUNNING và in endpoint.
    state_ = ServerState::Running;
    msg = "Server RUNNING tại http://" + cfg.host + ":" + std::to_string(cfg.port) +
          " (root: " + store_->root().string() + ")";
    util::log(msg);
    return true;
}

bool HttpServer::stopLocked(std::string& msg) {
    if (state_ == ServerState::Stopped) {  // 2a
        msg = "Server không chạy";
        return false;
    }
    state_ = ServerState::Stopping;
    acceptRunning_ = false;                        // 3. dừng accept; select timeout sẽ đánh thức vòng lặp
    if (acceptThread_.joinable()) acceptThread_.join();
    if (listener_) listener_->close();             // 3a: lỗi đóng không chặn bước dọn dẹp
    if (pool_) pool_->shutdown(active_.stopTimeoutMs);  // 4. chờ worker theo timeout, ép đóng, join
    pool_.reset();
    listener_.reset();
    router_.reset();
    store_.reset();
    parser_.reset();
    state_ = ServerState::Stopped;
    msg = "Server đã STOPPED";
    util::log(msg);
    return true;
}

// ------------------------------------------------------- cấu hình / trạng thái
bool HttpServer::configure(const std::vector<std::pair<std::string, std::string>>& kv,
                           std::string& err) {
    std::lock_guard<std::mutex> lk(cfgMutex_);
    ServerConfig copy = config_;  // 4a: cập nhật trên bản sao, thành công hết mới ghi
    for (const auto& p : kv)
        if (!copy.set(p.first, p.second, err)) return false;
    config_ = copy;
    return true;
}

StatusInfo HttpServer::status() const {
    StatusInfo s;
    s.state = state_.load();
    {
        std::lock_guard<std::mutex> lk(cfgMutex_);
        s.config = config_;
        s.active = active_;
    }
    bool live = (s.state == ServerState::Running);
    s.configPending = live && (s.config.host != s.active.host || s.config.port != s.active.port ||
                               s.config.workers != s.active.workers ||
                               s.config.queueLimit != s.active.queueLimit ||
                               s.config.maxHeaderBytes != s.active.maxHeaderBytes ||
                               s.config.maxBodyBytes != s.active.maxBodyBytes ||
                               s.config.rootDir != s.active.rootDir ||
                               s.config.recvTimeoutMs != s.active.recvTimeoutMs ||
                               s.config.stopTimeoutMs != s.active.stopTimeoutMs);
    s.totalSessions = sessionCounter_.load();
    s.activeWorkers = (live && pool_) ? pool_->activeCount() : 0;
    s.queued = (live && pool_) ? pool_->queuedCount() : 0;
    return s;
}

// ----------------------------------------------------------- UC-S05: accept
void HttpServer::acceptLoop() {
    while (acceptRunning_) {
        bool timedOut = false;
        std::string peer;
        SocketHandle c = listener_->accept(200, timedOut, &peer);
        if (c == kInvalidSocket) {
            if (!timedOut && acceptRunning_) {  // 2b: lỗi accept tạm thời
                util::log("Lỗi accept tạm thời: " + net::lastError());
                std::this_thread::sleep_for(std::chrono::milliseconds(50));
            }
            continue;
        }
        if (!acceptRunning_) {  // 2a
            net::closeSocket(c);
            break;
        }
        Session s;
        s.socket = c;
        s.id = ++sessionCounter_;
        s.peer = peer;
        if (!pool_->enqueue(s)) {  // 3a: quá tải
            util::log("Hàng đợi đầy, từ chối session #" + std::to_string(s.id) + " từ " + peer);
            net::setTimeouts(c, 500);
            std::string r = HttpResponse::text(503, "Server quá tải").serialize();
            net::sendAll(c, r.data(), r.size());
            net::closeSocket(c);
        }
    }
}

// ---------------------------------------------------------- UC-S06: xử lý
void HttpServer::handleSession(const Session& s) {
    net::setTimeouts(s.socket, active_.recvTimeoutMs);

    HttpRequest req;
    ParseError perr;
    HttpResponse resp;
    if (!parser_->parse(s.socket, req, perr)) {
        if (perr.silent) {  // 3b: hủy request, không gọi handler
            util::log("#" + std::to_string(s.id) + " " + s.peer + " hủy: " + perr.message);
            return;
        }
        resp = HttpResponse::text(perr.status, perr.message);  // 3a
        util::log("#" + std::to_string(s.id) + " " + s.peer + " lỗi parse " +
                  std::to_string(perr.status) + ": " + perr.message);
    } else {
        try {
            resp = router_->dispatch(req);  // 4-5
        } catch (const std::exception& e) {
            util::log(std::string("Handler lỗi: ") + e.what());
            resp = HttpResponse::text(500, "Lỗi nội bộ");
        }
        util::log("#" + std::to_string(s.id) + " " + s.peer + " " + req.method + " " + req.target +
                  " -> " + std::to_string(resp.status));
    }
    std::string wire = resp.serialize();
    net::sendAll(s.socket, wire.data(), wire.size());
    // 6. Socket được WorkerPool đóng sau handler (đúng một request / kết nối).
}
