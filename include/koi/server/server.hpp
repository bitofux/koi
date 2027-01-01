/*
 * PROJECT : KOI
 * FILE    : server.hpp
 * AUTHOR  : bitofux
 * DATE    : 2026-12-28
 * BRIEF   : 服务端对外接口
 */

#ifndef KOI_SERVER_SERVER_HPP
#define KOI_SERVER_SERVER_HPP

#include <cstdint>

#include <koi/common/protocol.hpp>
#include <koi/db/db.hpp>

namespace koi::server {

// 启动 TCP 服务端：创建监听 socket，绑定 0.0.0.0:port，循环 accept 客户端连接。
// port 为监听端口（1~65535）；db 是业务代码使用的数据库连接。
// 返回值：正常运行不会返回；启动失败返回非 0。
int run_server(std::uint16_t port, koi::db::Db& db);

// 处理一条请求帧，返回要发回给客户端的响应帧。
// 响应的 cmd 和 seq 总是与请求相同；status 表示处理结果，
// 未知命令返回 kStatusUnknownCommand、payload 为空。
koi::common::Frame handle_frame(const koi::common::Frame& req, koi::db::Db& db);

} // namespace koi::server

#endif // KOI_SERVER_SERVER_HPP
