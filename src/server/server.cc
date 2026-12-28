/*
 * PROJECT : KOI
 * FILE    : server.cc
 * AUTHOR  : bitofux
 * DATE    : 2026-12-28
 * BRIEF   : 服务端 TCP 监听与连接处理
 */

#include <koi/server/server.hpp>

#include <koi/common/frame.hpp>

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

// 把 data 的全部字节通过 fd 发出。
// send 可能只发一部分，循环发送直到全部发完；返回 false 表示连接已不可用。
bool send_all(int fd, const std::string& data) {
    std::size_t sent = 0;
    while (sent < data.size()) {
        const ssize_t n = ::send(fd, data.data() + sent, data.size() - sent, MSG_NOSIGNAL);
        if (n < 0) {
            // 被信号打断时重试，其他错误结束发送
            if (errno == EINTR) {
                continue;
            }
            std::cerr << "send failed: " << std::strerror(errno) << std::endl;
            return false;
        }
        if (n == 0) {
            return false;
        }
        sent += static_cast<std::size_t>(n);
    }
    return true;
}

// 处理一个客户端连接：循环 recv，把字节追加到接收缓冲，再用 decode_one 取帧。
// 直到对端关闭、recv 出错或收到坏帧才返回；fd 由调用者关闭。
void handle_client(int fd) {
    // 接收缓冲：保存尚未组成完整帧的字节（可能包含半帧或粘在一起的多帧）
    std::string buf;
    // 每次 recv 的临时缓冲
    char chunk[4096];

    while (true) {
        const ssize_t n = ::recv(fd, chunk, sizeof(chunk), 0);
        if (n < 0) {
            // 被信号打断时重试，其他错误结束这个连接
            if (errno == EINTR) {
                continue;
            }
            std::cerr << "recv failed: " << std::strerror(errno) << std::endl;
            return;
        }
        if (n == 0) {
            // 对端关闭了连接
            std::cout << "client disconnected" << std::endl;
            return;
        }

        // 把本次收到的字节追加到缓冲末尾
        buf.append(chunk, static_cast<std::size_t>(n));

        // 一次 recv 可能含多帧，循环把能解出的帧都取出来
        while (true) {
            koi::common::Frame frame;
            const koi::common::DecodeStatus status = koi::common::decode_one(buf, frame);
            if (status == koi::common::DecodeStatus::kNeedMore) {
                // 还不够一帧，回到外层继续 recv
                break;
            }
            if (status == koi::common::DecodeStatus::kBadMagic ||
                status == koi::common::DecodeStatus::kTooLarge) {
                // 字节流已不可信，直接结束这个连接
                std::cerr << "bad frame, closing connection" << std::endl;
                return;
            }

            // status == kOk：取出一条完整帧，打印后交给 handle_frame 生成响应
            std::cout << "frame received: cmd=" << frame.cmd << " flags=" << frame.flags
                      << " seq=" << frame.seq << " len=" << frame.payload.size() << std::endl;

            koi::common::Frame resp;
            if (!handle_frame(frame, resp)) {
                // M1 对未知命令直接关闭连接，M2 再统一返回错误响应
                std::cerr << "unknown command: " << frame.cmd << std::endl;
                return;
            }

            // 把响应帧编码成字节并全部发回
            const std::string bytes = koi::common::encode(resp);
            if (!send_all(fd, bytes)) {
                return;
            }
        }
    }
}

} // namespace

// 处理一条请求帧：目前只支持 PING，响应帧回显 seq，payload 固定为 "pong"
bool handle_frame(const koi::common::Frame& req, koi::common::Frame& resp) {
    if (req.cmd != koi::common::kCmdPing) {
        return false;
    }
    resp.cmd = koi::common::kCmdPing; // 响应命令号与请求相同
    resp.flags = 0;                   // 目前没有标志位
    resp.seq = req.seq;               // 回显请求序号，便于客户端配对
    resp.payload = "pong";            // 固定响应内容
    return true;
}

// 1. 创建 IPv4 TCP socket
// 2. 设置 SO_REUSEADDR，允许服务端重启时复用刚关闭的端口
// 3. bind 到 0.0.0.0:port
// 4. listen 开始监听
// 5. 循环 accept 连接；每个连接交给 handle_client 收帧，处理完关闭再等下一个
int run_server(std::uint16_t port) {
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

    // 5. 循环接受连接；当前小步只验证监听和连接建立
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
        handle_client(conn_fd);
        ::close(conn_fd);
    }
}

} // namespace koi::server
