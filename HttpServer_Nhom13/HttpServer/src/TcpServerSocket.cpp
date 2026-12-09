#include "TcpServerSocket.h"

#include <cerrno>
#include <cstring>

#ifndef _WIN32
#include <arpa/inet.h>
#include <netdb.h>
#include <netinet/in.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>
#endif

namespace net {

bool initialize() {
#ifdef _WIN32
    static const bool ok = [] {
        WSADATA d;
        return WSAStartup(MAKEWORD(2, 2), &d) == 0;
    }();
    return ok;
#else
    return true;
#endif
}

std::string lastError() {
#ifdef _WIN32
    return "WSA error " + std::to_string(WSAGetLastError());
#else
    return std::strerror(errno);
#endif
}

void closeSocket(SocketHandle s) {
    if (s == kInvalidSocket) return;
#ifdef _WIN32
    ::closesocket(s);
#else
    ::close(s);
#endif
}

void shutdownSocket(SocketHandle s) {
    if (s == kInvalidSocket) return;
#ifdef _WIN32
    ::shutdown(s, SD_BOTH);
#else
    ::shutdown(s, SHUT_RDWR);
#endif
}

void setTimeouts(SocketHandle s, int ms) {
#ifdef _WIN32
    DWORD t = static_cast<DWORD>(ms);
    setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, reinterpret_cast<const char*>(&t), sizeof t);
    setsockopt(s, SOL_SOCKET, SO_SNDTIMEO, reinterpret_cast<const char*>(&t), sizeof t);
#else
    timeval tv{};
    tv.tv_sec = ms / 1000;
    tv.tv_usec = (ms % 1000) * 1000;
    setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof tv);
    setsockopt(s, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof tv);
#endif
}

long recvSome(SocketHandle s, char* buf, size_t n) {
#ifdef _WIN32
    return ::recv(s, buf, static_cast<int>(n), 0);
#else
    for (;;) {
        ssize_t r = ::recv(s, buf, n, 0);
        if (r < 0 && errno == EINTR) continue;
        return static_cast<long>(r);
    }
#endif
}

bool sendAll(SocketHandle s, const char* data, size_t n) {
    size_t sent = 0;
    while (sent < n) {
#ifdef _WIN32
        int r = ::send(s, data + sent, static_cast<int>(n - sent), 0);
        if (r <= 0) return false;
#else
#ifdef MSG_NOSIGNAL
        const int flags = MSG_NOSIGNAL;
#else
        const int flags = 0;
#endif
        ssize_t r = ::send(s, data + sent, n - sent, flags);
        if (r < 0 && errno == EINTR) continue;
        if (r <= 0) return false;
#endif
        sent += static_cast<size_t>(r);
    }
    return true;
}

}  // namespace net

bool TcpServerSocket::bind(const std::string& host, int port, std::string& err) {
    if (!net::initialize()) {
        err = "Không khởi tạo được thư viện socket";
        return false;
    }
    addrinfo hints{};
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_flags = AI_PASSIVE;
    addrinfo* res = nullptr;
    if (getaddrinfo(host.c_str(), std::to_string(port).c_str(), &hints, &res) != 0 || !res) {
        err = "Địa chỉ không hợp lệ: " + host;
        return false;
    }
    fd_ = ::socket(res->ai_family, res->ai_socktype, res->ai_protocol);
    if (fd_ == kInvalidSocket) {
        err = "Không tạo được socket: " + net::lastError();
        freeaddrinfo(res);
        return false;
    }
#ifndef _WIN32
    int yes = 1;
    setsockopt(fd_, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof yes);
#endif
    if (::bind(fd_, res->ai_addr, static_cast<int>(res->ai_addrlen)) != 0) {
        err = "Bind " + host + ":" + std::to_string(port) + " thất bại: " + net::lastError();
        freeaddrinfo(res);
        close();
        return false;
    }
    freeaddrinfo(res);
    return true;
}

bool TcpServerSocket::listen(int backlog, std::string& err) {
    if (fd_ == kInvalidSocket || ::listen(fd_, backlog) != 0) {
        err = "Listen thất bại: " + net::lastError();
        close();
        return false;
    }
    return true;
}

SocketHandle TcpServerSocket::accept(int timeoutMs, bool& timedOut, std::string* peer) {
    timedOut = false;
    if (fd_ == kInvalidSocket) return kInvalidSocket;
    fd_set rf;
    FD_ZERO(&rf);
    FD_SET(fd_, &rf);
    timeval tv{};
    tv.tv_sec = timeoutMs / 1000;
    tv.tv_usec = (timeoutMs % 1000) * 1000;
    int r = ::select(static_cast<int>(fd_) + 1, &rf, nullptr, nullptr, &tv);
    if (r == 0) {
        timedOut = true;
        return kInvalidSocket;
    }
    if (r < 0) return kInvalidSocket;
    sockaddr_in addr{};
    socklen_t len = sizeof addr;
    SocketHandle c = ::accept(fd_, reinterpret_cast<sockaddr*>(&addr), &len);
    if (c == kInvalidSocket) return kInvalidSocket;
    if (peer) {
        char ip[INET_ADDRSTRLEN] = {0};
        inet_ntop(AF_INET, &addr.sin_addr, ip, sizeof ip);
        *peer = std::string(ip) + ":" + std::to_string(ntohs(addr.sin_port));
    }
    return c;
}

void TcpServerSocket::close() {
    if (fd_ != kInvalidSocket) {
        net::closeSocket(fd_);
        fd_ = kInvalidSocket;
    }
}
