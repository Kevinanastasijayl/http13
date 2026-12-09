#include "WorkerPool.h"

#include <chrono>

#include "Utils.h"

WorkerPool::WorkerPool(size_t workers, size_t queueLimit, Handler handler)
    : workers_(workers), queueLimit_(queueLimit), handler_(std::move(handler)) {}

WorkerPool::~WorkerPool() { shutdown(0); }

void WorkerPool::start() {
    for (size_t i = 0; i < workers_; ++i) threads_.emplace_back([this] { runWorker(); });
}

bool WorkerPool::enqueue(const Session& s) {
    {
        std::lock_guard<std::mutex> lk(m_);
        if (stopping_ || queue_.size() >= queueLimit_) return false;
        queue_.push_back(s);
    }
    cv_.notify_one();
    return true;
}

void WorkerPool::runWorker() {
    for (;;) {
        Session s;
        {
            std::unique_lock<std::mutex> lk(m_);
            cv_.wait(lk, [this] { return stopping_ || !queue_.empty(); });
            if (queue_.empty()) return;  // đang dừng và hết việc
            s = queue_.front();
            queue_.pop_front();
            active_.insert(s.socket);
        }
        try {
            handler_(s);
        } catch (const std::exception& e) {
            util::log(std::string("Worker lỗi: ") + e.what());
        } catch (...) {
            util::log("Worker lỗi không xác định");
        }
        {
            std::lock_guard<std::mutex> lk(m_);
            active_.erase(s.socket);
        }
        net::closeSocket(s.socket);  // mỗi kết nối chỉ xử lý một request rồi đóng
        doneCv_.notify_all();
    }
}

void WorkerPool::shutdown(int timeoutMs) {
    {
        std::unique_lock<std::mutex> lk(m_);
        if (threads_.empty()) {
            stopping_ = true;
            return;
        }
        stopping_ = true;
        cv_.notify_all();
        bool done = doneCv_.wait_for(lk, std::chrono::milliseconds(timeoutMs > 0 ? timeoutMs : 0),
                                     [this] { return queue_.empty() && active_.empty(); });
        if (!done) {
            util::log("Worker không hoàn tất trong timeout, đóng socket còn lại");
            for (const Session& s : queue_) net::closeSocket(s.socket);
            queue_.clear();
            for (SocketHandle h : active_) net::shutdownSocket(h);  // worker sẽ tự close
        }
    }
    cv_.notify_all();
    join();
}

void WorkerPool::join() {
    for (std::thread& t : threads_)
        if (t.joinable()) t.join();
    threads_.clear();
}

size_t WorkerPool::queuedCount() const {
    std::lock_guard<std::mutex> lk(m_);
    return queue_.size();
}

size_t WorkerPool::activeCount() const {
    std::lock_guard<std::mutex> lk(m_);
    return active_.size();
}
