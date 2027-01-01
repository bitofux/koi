/*
 * PROJECT : KOI
 * FILE    : test_io.cc
 * AUTHOR  : bitofux
 * DATE    : 2027-01-01
 * BRIEF   : send_frame / recv_frame 测试
 */

#include <koi/common/frame.hpp>
#include <koi/common/io.hpp>

#include <string>
#include <sys/socket.h>
#include <thread>
#include <unistd.h>

#include "support/check.hpp"

using namespace koi::common;

namespace {

// 一对互相连通的本机 socket，析构时关闭
struct SocketPair {
    int fd[2] = {-1, -1}; // fd[0] 用来发，fd[1] 用来收

    SocketPair() {
        CHECK(::socketpair(AF_UNIX, SOCK_STREAM, 0, fd) == 0);
    }

    ~SocketPair() {
        ::close(fd[0]);
        ::close(fd[1]);
    }
};

// 连发两帧：第二帧要能从 buf 里接着取出来
void test_two_frames() {
    SocketPair pair;
    Frame a;
    a.cmd = kCmdPing;
    a.seq = 1;
    a.payload = "first";
    Frame b = a;
    b.seq = 2;
    b.payload = "second";
    CHECK(send_frame(pair.fd[0], a));
    CHECK(send_frame(pair.fd[0], b));

    std::string buf;
    Frame out;
    CHECK(recv_frame(pair.fd[1], buf, out) == RecvStatus::kOk);
    CHECK(out.payload == "first");
    CHECK(recv_frame(pair.fd[1], buf, out) == RecvStatus::kOk);
    CHECK(out.seq == 2);
    CHECK(out.payload == "second");
}

// 大帧：超过 socket 缓冲区，收发都要循环多次
void test_large_frame() {
    SocketPair pair;
    Frame in;
    in.cmd = kCmdPing;
    in.payload.assign(4 * 1024 * 1024, 'x');

    // 发和收必须同时进行，否则缓冲区满了 send 会一直阻塞
    std::thread sender([&] { CHECK(send_frame(pair.fd[0], in)); });

    std::string buf;
    Frame out;
    CHECK(recv_frame(pair.fd[1], buf, out) == RecvStatus::kOk);
    sender.join();
    CHECK(out.payload == in.payload);
}

// 半帧之后对端关闭 -> kClosed
void test_closed() {
    SocketPair pair;
    const std::string half = encode(Frame{}).substr(0, 10);
    CHECK(::send(pair.fd[0], half.data(), half.size(), 0) == 10);
    CHECK(::shutdown(pair.fd[0], SHUT_WR) == 0);

    std::string buf;
    Frame out;
    CHECK(recv_frame(pair.fd[1], buf, out) == RecvStatus::kClosed);
}

// 垃圾数据 -> kBadFrame
void test_bad_frame() {
    SocketPair pair;
    const std::string junk(kHeaderSize, 'z');
    CHECK(::send(pair.fd[0], junk.data(), junk.size(), 0) == static_cast<ssize_t>(junk.size()));

    std::string buf;
    Frame out;
    CHECK(recv_frame(pair.fd[1], buf, out) == RecvStatus::kBadFrame);
}

// 对端已经关闭时发送返回 false，进程不被 SIGPIPE 杀掉
void test_send_to_closed_peer() {
    SocketPair pair;
    CHECK(::shutdown(pair.fd[1], SHUT_RD) == 0);
    CHECK(!send_frame(pair.fd[0], Frame{}));
}

} // namespace

int main() {
    test_two_frames();
    test_large_frame();
    test_closed();
    test_bad_frame();
    test_send_to_closed_peer();
    return 0;
}
