#include <csignal>
#include <iostream>

#include "HttpServer.h"
#include "ServerCLI.h"

#ifdef _WIN32
#include <windows.h>
#endif

// Dùng: HttpServer [--start] [key=value ...]
int main(int argc, char** argv) {
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
#else
    std::signal(SIGPIPE, SIG_IGN);
#endif
    HttpServer server;

    bool autoStart = false;
    std::vector<std::pair<std::string, std::string>> kv;
    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        if (a == "--start") { autoStart = true; continue; }
        size_t eq = a.find('=');
        if (eq == std::string::npos || eq == 0) {
            std::cerr << "Tham số sai: " << a << "\nDùng: HttpServer [--start] [key=value ...]\n";
            return 1;
        }
        kv.emplace_back(a.substr(0, eq), a.substr(eq + 1));
    }
    std::string msg;
    if (!kv.empty() && !server.configure(kv, msg)) {
        std::cerr << "Lỗi cấu hình: " << msg << "\n";
        return 1;
    }
    if (autoStart && !server.start(msg)) std::cerr << msg << "\n";

    ServerCLI cli(server);
    return cli.run();
}
