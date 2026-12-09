#pragma once
// Tiện ích dùng chung: xử lý chuỗi, mã hóa URL, JSON, log.
#include <cctype>
#include <cstdio>
#include <chrono>
#include <ctime>
#include <iostream>
#include <map>
#include <mutex>
#include <string>

namespace util {

inline std::string trim(const std::string& s) {
    size_t b = 0, e = s.size();
    while (b < e && (s[b] == ' ' || s[b] == '\t')) ++b;
    while (e > b && (s[e - 1] == ' ' || s[e - 1] == '\t')) --e;
    return s.substr(b, e - b);
}

inline std::string toLower(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

inline int hexVal(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

// Giải mã percent-encoding. Trả false nếu gặp %XX sai.
inline bool urlDecode(const std::string& in, std::string& out, bool plusAsSpace) {
    out.clear();
    out.reserve(in.size());
    for (size_t i = 0; i < in.size(); ++i) {
        char c = in[i];
        if (c == '%') {
            if (i + 2 >= in.size()) return false;
            int h = hexVal(in[i + 1]), l = hexVal(in[i + 2]);
            if (h < 0 || l < 0) return false;
            out.push_back(static_cast<char>(h * 16 + l));
            i += 2;
        } else if (c == '+' && plusAsSpace) {
            out.push_back(' ');
        } else {
            out.push_back(c);
        }
    }
    return true;
}

// Phân tích application/x-www-form-urlencoded.
inline std::map<std::string, std::string> parseForm(const std::string& body, bool& ok) {
    std::map<std::string, std::string> result;
    ok = true;
    size_t pos = 0;
    while (pos <= body.size()) {
        size_t amp = body.find('&', pos);
        std::string pair = body.substr(pos, amp == std::string::npos ? std::string::npos : amp - pos);
        if (!pair.empty()) {
            size_t eq = pair.find('=');
            std::string k = pair.substr(0, eq);
            std::string v = (eq == std::string::npos) ? "" : pair.substr(eq + 1);
            std::string dk, dv;
            if (!urlDecode(k, dk, true) || !urlDecode(v, dv, true)) {
                ok = false;
                return result;
            }
            result[dk] = dv;
        }
        if (amp == std::string::npos) break;
        pos = amp + 1;
    }
    return result;
}

inline std::string jsonEscape(const std::string& s) {
    std::string o;
    for (unsigned char c : s) {
        switch (c) {
            case '"': o += "\\\""; break;
            case '\\': o += "\\\\"; break;
            case '\n': o += "\\n"; break;
            case '\r': o += "\\r"; break;
            case '\t': o += "\\t"; break;
            default:
                if (c < 0x20) {
                    char buf[8];
                    std::snprintf(buf, sizeof buf, "\\u%04x", c);
                    o += buf;
                } else {
                    o.push_back(static_cast<char>(c));
                }
        }
    }
    return o;
}

// Chỉ chấp nhận chuỗi toàn chữ số (tối đa 18 chữ số).
inline bool parseNonNegInt(const std::string& s, long long& out) {
    if (s.empty() || s.size() > 18) return false;
    long long v = 0;
    for (char c : s) {
        if (c < '0' || c > '9') return false;
        v = v * 10 + (c - '0');
    }
    out = v;
    return true;
}

inline void log(const std::string& msg) {
    static std::mutex m;
    std::lock_guard<std::mutex> lk(m);
    std::time_t t = std::time(nullptr);
    std::tm tmv{};
#ifdef _WIN32
    localtime_s(&tmv, &t);
#else
    localtime_r(&t, &tmv);
#endif
    char buf[32];
    std::strftime(buf, sizeof buf, "%H:%M:%S", &tmv);
    std::cout << "[" << buf << "] " << msg << std::endl;
}

}  // namespace util
