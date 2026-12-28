/*
 * PROJECT : KOI
 * FILE    : test_ping.cc
 * AUTHOR  : bitofux
 * DATE    : 2026-12-28
 * BRIEF   : PING 请求处理单元测试
 */

#include <koi/common/protocol.hpp>
#include <koi/server/server.hpp>

#include "support/check.hpp"

using namespace koi::common;
using namespace koi::server;

int main() {
    // PING 请求应生成回显 seq、payload 为 "pong" 的响应帧
    Frame req;
    req.cmd = kCmdPing;
    req.flags = 0;
    req.seq = 123;
    req.payload = "ignored";

    Frame resp;
    CHECK(handle_frame(req, resp));
    CHECK(resp.cmd == kCmdPing);
    CHECK(resp.flags == 0);
    CHECK(resp.seq == 123);
    CHECK(resp.payload == "pong");

    // 未知命令返回 false，且不修改响应帧
    Frame unknown;
    unknown.cmd = 99;
    unknown.seq = 1;

    Frame out;
    out.cmd = 777;
    CHECK(!handle_frame(unknown, out));
    CHECK(out.cmd == 777);
    return 0;
}
