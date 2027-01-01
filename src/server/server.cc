/*
 * PROJECT : KOI
 * FILE    : server.cc
 * AUTHOR  : bitofux
 * DATE    : 2026-12-28
 * BRIEF   : 服务端 TCP 监听与连接处理
 */

#include <koi/server/server.hpp>

#include <koi/auth/auth.hpp>
#include <koi/auth/session.hpp>
#include <koi/common/io.hpp>

#include <arpa/inet.h>
#include <cerrno>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <netinet/in.h>
#include <string>
#include <sys/socket.h>
#include <unistd.h>

namespace koi::server {

namespace {

// 打印 accept 到的对端地址（ip:port），只用于 M1 阶段观察连接
void print_peer(const sockaddr_in& peer) {
    char ip[INET_ADDRSTRLEN] = {0};
    if (::inet_ntop(AF_INET, &peer.sin_addr, ip, sizeof(ip)) == nullptr) {
        std::strcpy(ip, "?");
    }
    std::cout << "client connected: " << ip << ":" << ntohs(peer.sin_port) << std::endl;
}

// 处理一个客户端连接：循环收帧、处理、回响应。
// 直到对端关闭、收发出错或收到坏帧才返回；fd 由调用者关闭。
void handle_client(int fd, koi::db::Db& db) {
    // 这条连接的接收缓冲，跨多次 recv_frame 保留多收到的字节
    std::string buf;

    while (true) {
        // 1. 收一条完整请求帧
        koi::common::Frame req;
        const koi::common::RecvStatus received = koi::common::recv_frame(fd, buf, req);
        if (received == koi::common::RecvStatus::kClosed) {
            std::cout << "client disconnected" << std::endl;
            return;
        }
        if (received == koi::common::RecvStatus::kError) {
            std::cerr << "recv failed: " << std::strerror(errno) << std::endl;
            return;
        }
        if (received == koi::common::RecvStatus::kBadFrame) {
            std::cerr << "bad frame, closing connection" << std::endl;
            return;
        }
        std::cout << "frame received: cmd=" << req.cmd << " status=" << req.status
                  << " seq=" << req.seq << " len=" << req.payload.size() << std::endl;

        // 2. 生成响应；未知命令也有响应，连接继续使用
        const koi::common::Frame resp = handle_frame(req, db);

        // 3. 发回响应
        if (!koi::common::send_frame(fd, resp)) {
            std::cerr << "send failed: " << std::strerror(errno) << std::endl;
            return;
        }
    }
}

} // namespace

// 1. 响应先回显请求的 cmd 和 seq
// 2. 按 cmd 分支填写 status 和 payload
koi::common::Frame handle_frame(const koi::common::Frame& req, koi::db::Db& db) {
    // 1. 客户端靠 cmd 和 seq 把响应对到请求上
    koi::common::Frame resp;
    resp.cmd = req.cmd;
    resp.seq = req.seq;

    // 2. 按命令号分发
    if (req.cmd == koi::common::kCmdPing) {
        resp.status = koi::common::kStatusOk;
        resp.payload = "pong";
    } else if (req.cmd == koi::common::kCmdRegister) {
        resp.status = koi::auth::register_user(db, req.payload);
    } else if (req.cmd == koi::common::kCmdLogin) {
        resp.status = koi::auth::login_user(db, req.payload, resp.payload);
    } else if (req.cmd == koi::common::kCmdWhoami) {
        // 需要登录的命令：先鉴权，通过后才处理
        koi::auth::User user;
        resp.status = koi::auth::authenticate(db, req.payload, user);
        if (resp.status == koi::common::kStatusOk) {
            resp.payload = user.name;
        }
    } else if (req.cmd == koi::common::kCmdLogout) {
        resp.status = koi::auth::logout(db, req.payload);
    } else {
        resp.status = koi::common::kStatusUnknownCommand;
    }
    return resp;
}

// 1. 创建 IPv4 TCP socket
// 2. 设置 SO_REUSEADDR，允许服务端重启时复用刚关闭的端口
// 3. bind 到 0.0.0.0:port
// 4. listen 开始监听
// 5. 循环 accept 连接；每个连接交给 handle_client 收帧，处理完关闭再等下一个
int run_server(std::uint16_t port, koi::db::Db& db) {
    // 1. 创建监听 socket
    const int listen_fd = ::socket(AF_INET, SOCK_STREAM, 0);
    if (listen_fd < 0) {
        std::cerr << "socket failed: " << std::strerror(errno) << std::endl;
        return 1;
    }

    // 2. 允许重启时复用处于 TIME_WAIT 的地址
    const int reuse = 1;
    if (::setsockopt(listen_fd, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse)) < 0) {
        std::cerr << "setsockopt failed: " << std::strerror(errno) << std::endl;
        ::close(listen_fd);
        return 1;
    }

    // 3. 绑定本机所有网卡的 port 端口
    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    addr.sin_port = htons(port);
    if (::bind(listen_fd, reinterpret_cast<const sockaddr*>(&addr), sizeof(addr)) < 0) {
        std::cerr << "bind failed: " << std::strerror(errno) << std::endl;
        ::close(listen_fd);
        return 1;
    }

    // 4. 开始监听，连接队列长度使用系统默认上限
    if (::listen(listen_fd, SOMAXCONN) < 0) {
        std::cerr << "listen failed: " << std::strerror(errno) << std::endl;
        ::close(listen_fd);
        return 1;
    }
    std::cout << "koi_server listening on 0.0.0.0:" << port << std::endl;

    // 5. 循环接受连接，一次只服务一个客户端
    while (true) {
        sockaddr_in peer{};
        socklen_t peer_len = sizeof(peer);
        const int conn_fd =
            ::accept(listen_fd, reinterpret_cast<sockaddr*>(&peer), &peer_len);
        if (conn_fd < 0) {
            // 被信号打断时重试，其他错误记录后退出
            if (errno == EINTR) {
                continue;
            }
            std::cerr << "accept failed: " << std::strerror(errno) << std::endl;
            ::close(listen_fd);
            return 1;
        }

        print_peer(peer);
        handle_client(conn_fd, db);
        ::close(conn_fd);
    }
}

} // namespace koi::server
