/*
 * PROJECT : KOI
 * FILE    : io.cc
 * AUTHOR  : bitofux
 * DATE    : 2027-01-01
 * BRIEF   : 在阻塞 socket 上收发一条完整帧
 */

#include <koi/common/io.hpp>

#include <cerrno>
#include <sys/socket.h>
#include <sys/types.h>

#include <koi/common/frame.hpp>

namespace koi::common {

// 1. 把帧编码成字节
// 2. 循环 send，直到全部字节发完
bool send_frame(int fd, const Frame& frame) {
    // 1. 帧头 + payload
    const std::string data = encode(frame);

    // 2. send 可能只发出一部分，从已发位置继续
    std::size_t sent = 0;
    while (sent < data.size()) {
        // MSG_NOSIGNAL：对端已关闭时返回错误，而不是用 SIGPIPE 杀掉进程
        const ssize_t n = ::send(fd, data.data() + sent, data.size() - sent, MSG_NOSIGNAL);
        if (n < 0) {
            // 被信号打断时重试
            if (errno == EINTR) {
                continue;
            }
            return false;
        }
        sent += static_cast<std::size_t>(n);
    }
    return true;
}

// 1. 先看 buf 里是否已经有一条完整帧
// 2. 不够就 recv 一段追加到 buf，回到第 1 步
RecvStatus recv_frame(int fd, std::string& buf, Frame& out) {
    // 单次 recv 的临时缓冲
    char chunk[4096];

    while (true) {
        // 1. 必须先解码再 recv：上次多收的下一帧可能已经完整躺在 buf 里
        const DecodeStatus status = decode_one(buf, out);
        if (status == DecodeStatus::kOk) {
            return RecvStatus::kOk;
        }
        if (status != DecodeStatus::kNeedMore) {
            return RecvStatus::kBadFrame;
        }

        // 2. 字节不够，继续收
        const ssize_t n = ::recv(fd, chunk, sizeof(chunk), 0);
        if (n < 0) {
            if (errno == EINTR) {
                continue;
            }
            return RecvStatus::kError;
        }
        if (n == 0) {
            return RecvStatus::kClosed;
        }
        buf.append(chunk, static_cast<std::size_t>(n));
    }
}

} // namespace koi::common
