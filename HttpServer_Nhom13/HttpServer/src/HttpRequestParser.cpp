#include "HttpRequestParser.h"

#include <algorithm>
#include <cctype>
#include <vector>

#include "Utils.h"

namespace {
bool fail(ParseError& e, int status, const std::string& msg) {
    e.status = status;
    e.message = msg;
    e.silent = false;
    return false;
}
bool failSilent(ParseError& e, const std::string& msg) {
    e.status = 0;
    e.message = msg;
    e.silent = true;
    return false;
}
bool isTokenChar(unsigned char c) {
    if (std::isalnum(c)) return true;
    return std::string("!#$%&'*+-.^_`|~").find(static_cast<char>(c)) != std::string::npos;
}
}  // namespace

bool HttpRequestParser::parse(SocketHandle s, HttpRequest& req, ParseError& err) const {
    std::string buf;
    char tmp[4096];
    size_t headerEnd = std::string::npos;

    // 2. Tích lũy byte đến ranh giới header (CRLF CRLF).
    while ((headerEnd = buf.find("\r\n\r\n")) == std::string::npos) {
        if (buf.size() > limits_.maxHeaderBytes)
            return fail(err, 431, "Header vượt giới hạn");
        long n = net::recvSome(s, tmp, sizeof tmp);
        if (n <= 0) return failSilent(err, "Client ngắt kết nối hoặc hết thời gian chờ khi đọc header");
        buf.append(tmp, static_cast<size_t>(n));
    }
    if (headerEnd > limits_.maxHeaderBytes) return fail(err, 431, "Header vượt giới hạn");

    std::string head = buf.substr(0, headerEnd);
    std::string rest = buf.substr(headerEnd + 4);

    // 3. Xác thực request line / header.
    size_t eol = head.find("\r\n");
    std::string requestLine = head.substr(0, eol);
    std::string headerBlock = (eol == std::string::npos) ? "" : head.substr(eol + 2);

    if (!parseRequestLine(requestLine, req, err)) return false;
    if (!parseHeaders(headerBlock, req, err)) return false;

    if (req.header("transfer-encoding"))
        return fail(err, 501, "Transfer-Encoding không được hỗ trợ");
    if ((req.method == "POST" || req.method == "PUT") && !req.header("content-length"))
        return fail(err, 411, "Thiếu Content-Length");

    return readBody(s, req, rest, err);
}

bool HttpRequestParser::parseRequestLine(const std::string& line, HttpRequest& req,
                                         ParseError& err) const {
    size_t a = line.find(' ');
    size_t b = (a == std::string::npos) ? std::string::npos : line.find(' ', a + 1);
    if (a == std::string::npos || b == std::string::npos || line.find(' ', b + 1) != std::string::npos)
        return fail(err, 400, "Request line sai cú pháp");

    req.method = line.substr(0, a);
    req.target = line.substr(a + 1, b - a - 1);
    req.version = line.substr(b + 1);

    if (req.method.empty()) return fail(err, 400, "Thiếu method");
    for (unsigned char c : req.method)
        if (!isTokenChar(c)) return fail(err, 400, "Method không hợp lệ");
    if (req.target.empty() || req.target[0] != '/')
        return fail(err, 400, "Target phải bắt đầu bằng '/'");
    for (unsigned char c : req.target)
        if (c <= 0x20 || c == 0x7f) return fail(err, 400, "Target chứa ký tự không hợp lệ");
    if (req.version.compare(0, 5, "HTTP/") != 0) return fail(err, 400, "Phiên bản HTTP sai cú pháp");
    if (req.version != "HTTP/1.1" && req.version != "HTTP/1.0")
        return fail(err, 505, "Chỉ hỗ trợ HTTP/1.0 và HTTP/1.1");
    return true;
}

bool HttpRequestParser::parseHeaders(const std::string& block, HttpRequest& req,
                                     ParseError& err) const {
    size_t pos = 0;
    while (pos < block.size()) {
        size_t e = block.find("\r\n", pos);
        std::string line = block.substr(pos, e == std::string::npos ? std::string::npos : e - pos);
        pos = (e == std::string::npos) ? block.size() : e + 2;
        if (line.empty()) continue;
        if (line[0] == ' ' || line[0] == '\t') return fail(err, 400, "Header dạng obs-fold không được hỗ trợ");
        size_t colon = line.find(':');
        if (colon == std::string::npos || colon == 0) return fail(err, 400, "Header sai cú pháp");
        std::string name = line.substr(0, colon);
        for (unsigned char c : name)
            if (!isTokenChar(c)) return fail(err, 400, "Tên header không hợp lệ");
        std::string value = util::trim(line.substr(colon + 1));
        name = util::toLower(name);
        auto it = req.headers.find(name);
        if (it != req.headers.end() && name == "content-length" && it->second != value)
            return fail(err, 400, "Content-Length mâu thuẫn");
        req.headers[name] = value;
    }
    return true;
}

bool HttpRequestParser::readBody(SocketHandle s, HttpRequest& req, std::string buffered,
                                 ParseError& err) const {
    const std::string* cl = req.header("content-length");
    if (!cl) {
        req.body.clear();
        return true;
    }
    long long len = 0;
    if (!util::parseNonNegInt(*cl, len)) return fail(err, 400, "Content-Length không hợp lệ");
    if (static_cast<unsigned long long>(len) > limits_.maxBodyBytes)
        return fail(err, 413, "Body vượt giới hạn");

    size_t need = static_cast<size_t>(len);
    if (buffered.size() > need) buffered.resize(need);
    req.body = std::move(buffered);
    char tmp[8192];
    while (req.body.size() < need) {
        size_t want = std::min(sizeof tmp, need - req.body.size());
        long n = net::recvSome(s, tmp, want);
        if (n <= 0) return failSilent(err, "Body thiếu hoặc client ngắt kết nối");
        req.body.append(tmp, static_cast<size_t>(n));
    }
    return true;
}
