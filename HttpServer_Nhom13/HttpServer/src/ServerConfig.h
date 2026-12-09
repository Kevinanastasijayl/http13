#pragma once
// Cấu hình Server (UC-S04). Cập nhật theo kiểu tất cả-hoặc-không.
#include <string>
#include <utility>
#include <vector>

#include "Utils.h"

struct ServerConfig {
    std::string host = "0.0.0.0";
    int port = 8080;
    int workers = 4;
    int queueLimit = 64;
    size_t maxHeaderBytes = 16 * 1024;
    size_t maxBodyBytes = 10 * 1024 * 1024;
    std::string rootDir = "./www";
    int recvTimeoutMs = 5000;
    int stopTimeoutMs = 3000;

    static std::string keys() {
        return "host, port, workers, queue, max_header, max_body, root, recv_timeout_ms, stop_timeout_ms";
    }

    bool set(const std::string& key, const std::string& value, std::string& err) {
        auto num = [&](long long lo, long long hi, long long& out) {
            long long v;
            if (!util::parseNonNegInt(value, v)) { err = key + " phải là số nguyên không âm"; return false; }
            if (v < lo || v > hi) {
                err = key + " ngoài miền [" + std::to_string(lo) + ", " + std::to_string(hi) + "]";
                return false;
            }
            out = v;
            return true;
        };
        long long v = 0;
        if (key == "host") {
            if (value.empty()) { err = "host rỗng"; return false; }
            host = value;
        } else if (key == "port") {
            if (!num(1, 65535, v)) return false;
            port = static_cast<int>(v);
        } else if (key == "workers") {
            if (!num(1, 256, v)) return false;
            workers = static_cast<int>(v);
        } else if (key == "queue") {
            if (!num(1, 10000, v)) return false;
            queueLimit = static_cast<int>(v);
        } else if (key == "max_header") {
            if (!num(512, 1 << 20, v)) return false;
            maxHeaderBytes = static_cast<size_t>(v);
        } else if (key == "max_body") {
            if (!num(1, 1LL << 30, v)) return false;
            maxBodyBytes = static_cast<size_t>(v);
        } else if (key == "root") {
            if (value.empty()) { err = "root rỗng"; return false; }
            rootDir = value;
        } else if (key == "recv_timeout_ms") {
            if (!num(100, 600000, v)) return false;
            recvTimeoutMs = static_cast<int>(v);
        } else if (key == "stop_timeout_ms") {
            if (!num(0, 600000, v)) return false;
            stopTimeoutMs = static_cast<int>(v);
        } else {
            err = "Tham số không biết: " + key + " (hợp lệ: " + keys() + ")";
            return false;
        }
        return true;
    }
};
