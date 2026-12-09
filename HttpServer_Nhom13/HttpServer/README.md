# HTTP Server - Nhóm 13 (Giai đoạn 2)

C++17, giao diện dòng lệnh, đa luồng, non-persistent (1 request / 1 kết nối). Không có SMTP.

## Build
    cmake -S . -B build && cmake --build build
    # hoặc: g++ -std=c++17 -pthread -o HttpServer src/*.cpp      (Windows/MinGW thêm -lws2_32)

## Chạy
    ./build/HttpServer [--start] [key=value ...]
    server> start port=8080 root=./www workers=4
    server> status | config <key> <value> | restart | stop | exit
Tham số: host, port, workers, queue, max_header, max_body, root, recv_timeout_ms, stop_timeout_ms

## Thử nghiệm
    curl -i -X POST http://localhost:8080/api/submit -d 'name=An&email=an@x.vn&age=20'
    curl -i -X PUT  http://localhost:8080/docs/a.txt --data-binary 'noi dung'
    curl -i http://localhost:8080/          # 405, Allow: POST, PUT

## Ánh xạ báo cáo -> mã nguồn
| Báo cáo | File |
|---|---|
| ServerCLI (UC-S01..S04) | ServerCLI.* |
| HttpServer (state, start/stop/restart, acceptLoop = UC-S05, handleSession = UC-S06) | HttpServer.* |
| TcpServerSocket | TcpServerSocket.* |
| WorkerPool | WorkerPool.* |
| HttpRequest / HttpResponse / Serializer | HttpMessage.h |
| HttpRequestParser | HttpRequestParser.* |
| RequestRouter, PostHandler (UC-S06.1), PutHandler (UC-S06.2), 405 (UC-S06.3) | RequestRouter.* |
| FileStore (resolveSafePath, saveAtomic) | FileStore.* |

Tuyến POST (/api/submit), trường (name, email, age) và mã trạng thái là đề xuất theo báo cáo mục 1.3; đổi trong RequestRouter.cpp nếu nhóm thống nhất khác với Client.
