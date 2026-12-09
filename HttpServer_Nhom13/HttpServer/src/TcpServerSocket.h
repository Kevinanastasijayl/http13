#pragma once
// Tầng Mạng & Socket: adapter khái niệm cho socket TCP.
// Hiện thực bằng BSD socket / Winsock; có thể thay bằng thư viện socket của giảng viên
// mà không phải sửa logic HTTP phía trên.
#include <cstddef>
#include <string>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
using SocketHandle = SOCKET;
constexpr SocketHandle kInvalidSocket = INVALID_SOCKET;
#else
using SocketHandle = int;
constexpr SocketHandle kInvalidSocket = -1;
#endif

namespace net {
bool initialize();                                   // WSAStartup (Windows), no-op ở nơi khác
void closeSocket(SocketHandle s);
void shutdownSocket(SocketHandle s);                 // đánh thức recv/send đang bị chặn
void setTimeouts(SocketHandle s, int ms);            // SO_RCVTIMEO / SO_SNDTIMEO
long recvSome(SocketHandle s, char* buf, size_t n);  // >0 dữ liệu, 0 đóng, <0 lỗi/timeout
bool sendAll(SocketHandle s, const char* data, size_t n);
std::string lastError();
}  // namespace net

class TcpServerSocket {
public:
    TcpServerSocket() = default;
    ~TcpServerSocket() { close(); }
    TcpServerSocket(const TcpServerSocket&) = delete;
    TcpServerSocket& operator=(const TcpServerSocket&) = delete;

    bool bind(const std::string& host, int port, std::string& err);
    bool listen(int backlog, std::string& err);
    // Chờ kết nối tối đa timeoutMs. Trả kInvalidSocket nếu hết giờ (timedOut=true) hoặc lỗi.
    SocketHandle accept(int timeoutMs, bool& timedOut, std::string* peer = nullptr);
    void close();
    bool isOpen() const { return fd_ != kInvalidSocket; }

private:
    SocketHandle fd_ = kInvalidSocket;
};
