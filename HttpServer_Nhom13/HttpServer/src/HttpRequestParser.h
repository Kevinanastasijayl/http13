#pragma once
// Tầng Bản tin HTTP: đọc byte từ socket và dựng HttpRequest.
// Parser trả HttpRequest hoặc lỗi parse, không gọi nghiệp vụ.
#include <string>

#include "HttpMessage.h"
#include "TcpServerSocket.h"

struct ParserLimits {
    size_t maxHeaderBytes = 16 * 1024;
    size_t maxBodyBytes = 10 * 1024 * 1024;
};

struct ParseError {
    int status = 0;        // mã HTTP để trả về
    std::string message;
    bool silent = false;   // true: client ngắt/timeout, không gửi response
};

class HttpRequestParser {
public:
    explicit HttpRequestParser(ParserLimits limits) : limits_(limits) {}

    // Đọc đủ một request (request line + header + body) từ socket.
    bool parse(SocketHandle s, HttpRequest& req, ParseError& err) const;

    bool parseRequestLine(const std::string& line, HttpRequest& req, ParseError& err) const;
    bool parseHeaders(const std::string& block, HttpRequest& req, ParseError& err) const;
    // `buffered` là phần body đã nhận cùng gói với header.
    bool readBody(SocketHandle s, HttpRequest& req, std::string buffered, ParseError& err) const;

private:
    ParserLimits limits_;
};
