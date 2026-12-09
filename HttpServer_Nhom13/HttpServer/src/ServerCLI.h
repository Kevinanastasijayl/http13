#pragma once
// Tầng Ứng dụng: giao diện dòng lệnh cho Quản trị viên.
#include <string>
#include <vector>

#include "HttpServer.h"

class ServerCLI {
public:
    explicit ServerCLI(HttpServer& server) : server_(server) {}
    int run();  // vòng lặp đọc lệnh; trả về mã thoát

    struct Command {
        std::string name;
        std::vector<std::string> args;
    };
    static Command parseCommand(const std::string& line);

private:
    void printHelp() const;
    void cmdStart(const std::vector<std::string>& args);
    void cmdStop();
    void cmdRestart(const std::vector<std::string>& args);
    void cmdStatus();
    void cmdConfig(const std::vector<std::string>& args);
    // Phân tích "key=value" thành cặp; false nếu sai cú pháp.
    static bool parseKv(const std::vector<std::string>& args, size_t from,
                        std::vector<std::pair<std::string, std::string>>& out, std::string& err);

    HttpServer& server_;
};
