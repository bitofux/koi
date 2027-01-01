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
    // PING 和未知命令不访问数据库，用未连接的 Db 即可
    koi::db::Db db;

    // PING 请求应生成回显 seq、payload 为 "pong" 的响应帧
    Frame req;
    req.cmd = kCmdPing;
    req.status = 0;
    req.seq = 123;
    req.payload = "ignored";

    const Frame resp = handle_frame(req, db);
    CHECK(resp.cmd == kCmdPing);
    CHECK(resp.status == kStatusOk);
    CHECK(resp.seq == 123);
    CHECK(resp.payload == "pong");

    // 未知命令也有响应：回显 cmd 和 seq，status 报错，payload 为空
    Frame unknown;
    unknown.cmd = 99;
    unknown.seq = 7;
    unknown.payload = "ignored";

    const Frame error = handle_frame(unknown, db);
    CHECK(error.cmd == 99);
    CHECK(error.seq == 7);
    CHECK(error.status == kStatusUnknownCommand);
    CHECK(error.payload.empty());
    return 0;
}
