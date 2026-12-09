#pragma once
// Tầng Mạng & Socket: hàng đợi socket phiên và tập worker xử lý đồng thời.
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <functional>
#include <mutex>
#include <set>
#include <string>
#include <thread>
#include <vector>

#include "TcpServerSocket.h"

struct Session {
    SocketHandle socket = kInvalidSocket;
    std::uint64_t id = 0;
    std::string peer;
};

class WorkerPool {
public:
    using Handler = std::function<void(const Session&)>;

    WorkerPool(size_t workers, size_t queueLimit, Handler handler);
    ~WorkerPool();

    void start();
    // false nếu hàng đợi đầy hoặc pool đang dừng; khi đó người gọi tự đóng socket.
    bool enqueue(const Session& s);
    // Dừng nhận việc, chờ worker xong trong timeoutMs, sau đó ép đóng phần còn lại và join.
    void shutdown(int timeoutMs);
    void join();

    size_t queuedCount() const;
    size_t activeCount() const;

private:
    void runWorker();

    size_t workers_, queueLimit_;
    Handler handler_;
    std::vector<std::thread> threads_;
    mutable std::mutex m_;
    std::condition_variable cv_, doneCv_;
    std::deque<Session> queue_;
    std::set<SocketHandle> active_;
    bool stopping_ = false;
};
