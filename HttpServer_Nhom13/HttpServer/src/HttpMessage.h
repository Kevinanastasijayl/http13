#pragma once
// Tầng Bản tin HTTP: HttpRequest, HttpResponse và Serializer.
#include <map>
#include <string>

struct HttpRequest {
    std::string method;
    std::string target;
    std::string version;
    std::map<std::string, std::string> headers;  // tên header viết thường
    std::string body;

    std::string path() const {  // target bỏ phần query
        return target.substr(0, target.find('?'));
    }
    const std::string* header(const std::string& lowerName) const {
        auto it = headers.find(lowerName);
        return it == headers.end() ? nullptr : &it->second;
    }
};

struct HttpResponse {
    int status = 200;
    std::map<std::string, std::string> headers;
    std::string body;

    static const char* reasonPhrase(int code) {
        switch (code) {
            case 200: return "OK";
            case 201: return "Created";
            case 400: return "Bad Request";
            case 403: return "Forbidden";
            case 404: return "Not Found";
            case 405: return "Method Not Allowed";
            case 408: return "Request Timeout";
            case 409: return "Conflict";
            case 411: return "Length Required";
            case 413: return "Payload Too Large";
            case 415: return "Unsupported Media Type";
            case 431: return "Request Header Fields Too Large";
            case 500: return "Internal Server Error";
            case 501: return "Not Implemented";
            case 503: return "Service Unavailable";
            case 505: return "HTTP Version Not Supported";
            default: return "Unknown";
        }
    }

    static HttpResponse make(int status, const std::string& contentType, const std::string& body) {
        HttpResponse r;
        r.status = status;
        r.headers["Content-Type"] = contentType;
        r.body = body;
        return r;
    }
    static HttpResponse text(int status, const std::string& msg) {
        return make(status, "text/plain; charset=utf-8", msg + "\n");
    }
    static HttpResponse json(int status, const std::string& body) {
        return make(status, "application/json; charset=utf-8", body + "\n");
    }

    // Serializer: chỉ đóng gói, không quyết định status nghiệp vụ.
    std::string serialize() const {
        std::string out = "HTTP/1.1 " + std::to_string(status) + " " + reasonPhrase(status) + "\r\n";
        for (const auto& h : headers) out += h.first + ": " + h.second + "\r\n";
        out += "Content-Length: " + std::to_string(body.size()) + "\r\n";
        out += "Connection: close\r\n";
        out += "Server: HttpServer-Nhom13\r\n\r\n";
        out += body;
        return out;
    }
};
