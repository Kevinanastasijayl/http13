cmake_minimum_required(VERSION 3.10)
project(HttpServer CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Threads REQUIRED)

add_executable(HttpServer
    src/main.cpp
    src/ServerCLI.cpp
    src/HttpServer.cpp
    src/TcpServerSocket.cpp
    src/WorkerPool.cpp
    src/HttpRequestParser.cpp
    src/RequestRouter.cpp
    src/FileStore.cpp)

target_link_libraries(HttpServer PRIVATE Threads::Threads)
if(WIN32)
    target_link_libraries(HttpServer PRIVATE ws2_32)
endif()
if(MSVC)
    target_compile_options(HttpServer PRIVATE /W4 /utf-8)
else()
    target_compile_options(HttpServer PRIVATE -Wall -Wextra)
endif()
