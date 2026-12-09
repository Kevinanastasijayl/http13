#include "ServerCLI.h"

#include <iostream>
#include <sstream>

ServerCLI::Command ServerCLI::parseCommand(const std::string& line) {
    std::istringstream iss(line);
    Command c;
    iss >> c.name;
    for (std::string a; iss >> a;) c.args.push_back(a);
    for (char& ch : c.name) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    return c;
}

void ServerCLI::printHelp() const {
    std::cout << "Lệnh:\n"
                 "  start [key=value ...]   Khởi động Server (tùy chọn kèm cấu hình)\n"
                 "  stop                    Dừng Server\n"
                 "  restart [key=value ...] Dừng rồi khởi động lại theo cấu hình đích\n"
                 "  status                  Xem trạng thái và cấu hình\n"
                 "  config <key> <value>    Đặt tham số (áp dụng ở lần start/restart kế tiếp)\n"
                 "  help                    Hiện hướng dẫn\n"
                 "  exit | quit             Dừng Server (nếu đang chạy) và thoát\n"
                 "Tham số: " << ServerConfig::keys() << "\n";
}

bool ServerCLI::parseKv(const std::vector<std::string>& args, size_t from,
                        std::vector<std::pair<std::string, std::string>>& out, std::string& err) {
    for (size_t i = from; i < args.size(); ++i) {
        size_t eq = args[i].find('=');
        if (eq == std::string::npos || eq == 0) {
            err = "Sai cú pháp '" + args[i] + "', cần key=value";
            return false;
        }
        out.emplace_back(args[i].substr(0, eq), args[i].substr(eq + 1));
    }
    return true;
}

void ServerCLI::cmdStart(const std::vector<std::string>& args) {
    std::vector<std::pair<std::string, std::string>> kv;
    std::string msg;
    if (!parseKv(args, 0, kv, msg)) {  // 2a
        std::cout << msg << "\nCú pháp: start [key=value ...]\n";
        return;
    }
    if (!kv.empty() && !server_.configure(kv, msg)) {
        std::cout << "Lỗi cấu hình: " << msg << " (Server vẫn STOPPED)\n";
        return;
    }
    if (!server_.start(msg)) std::cout << msg << "\n";
}

void ServerCLI::cmdStop() {
    std::string msg;
    server_.stop(msg);
    std::cout << msg << "\n";
}

void ServerCLI::cmdRestart(const std::vector<std::string>& args) {
    std::vector<std::pair<std::string, std::string>> kv;
    std::string msg;
    if (!parseKv(args, 0, kv, msg)) {
        std::cout << msg << "\n";
        return;
    }
    if (!kv.empty() && !server_.configure(kv, msg)) {
        std::cout << "Lỗi cấu hình: " << msg << "\n";
        return;
    }
    if (server_.restart(msg)) std::cout << "Restart thành công\n";
    else std::cout << "Restart thất bại: " << msg << " (trạng thái: " << toString(server_.state()) << ")\n";
}

void ServerCLI::cmdStatus() {
    StatusInfo s = server_.status();
    const ServerConfig& c = (s.state == ServerState::Running) ? s.active : s.config;
    std::cout << "Trạng thái : " << toString(s.state) << "\n"
              << "Endpoint   : http://" << c.host << ":" << c.port << "\n"
              << "Workers    : " << c.workers << " (đang bận: " << s.activeWorkers
              << ", hàng đợi: " << s.queued << "/" << c.queueLimit << ")\n"
              << "Root       : " << c.rootDir << "\n"
              << "Giới hạn   : header " << c.maxHeaderBytes << " B, body " << c.maxBodyBytes << " B\n"
              << "Timeout    : recv " << c.recvTimeoutMs << " ms, stop " << c.stopTimeoutMs << " ms\n"
              << "Tổng session đã nhận: " << s.totalSessions << "\n";
    if (s.configPending) std::cout << "Có cấu hình mới chưa áp dụng, cần restart.\n";
}

void ServerCLI::cmdConfig(const std::vector<std::string>& args) {
    if (args.size() != 2) {
        std::cout << "Cú pháp: config <key> <value>\n";
        return;
    }
    std::string err;
    if (!server_.configure({{args[0], args[1]}}, err)) {  // 2a/4a: giữ nguyên cấu hình cũ
        std::cout << "Lỗi: " << err << "\n";
        return;
    }
    std::cout << "Đã cập nhật " << args[0] << " = " << args[1];
    if (server_.state() == ServerState::Running) std::cout << " (cần restart để áp dụng)";
    std::cout << "\n";
}

int ServerCLI::run() {
    std::cout << "HTTP Server - Nhóm 13. Gõ 'help' để xem lệnh.\n";
    std::string line;
    while (true) {
        std::cout << "server> " << std::flush;
        if (!std::getline(std::cin, line)) break;  // EOF
        Command c = parseCommand(line);
        if (c.name.empty()) continue;
        if (c.name == "start") cmdStart(c.args);
        else if (c.name == "stop") cmdStop();
        else if (c.name == "restart") cmdRestart(c.args);
        else if (c.name == "status") cmdStatus();
        else if (c.name == "config") cmdConfig(c.args);
        else if (c.name == "help") printHelp();
        else if (c.name == "exit" || c.name == "quit") break;
        else std::cout << "Lệnh không biết: " << c.name << ". Gõ 'help'.\n";
    }
    std::string m;
    server_.stop(m);
    return 0;
}
