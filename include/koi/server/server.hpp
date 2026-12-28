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

namespace koi::server {

// 启动 TCP 服务端：创建监听 socket，绑定 0.0.0.0:port，循环 accept 客户端连接。
// port 为监听端口（1~65535）。
// 返回值：正常运行不会返回；启动失败返回非 0。
int run_server(std::uint16_t port);

// 处理一条已解出的请求帧，生成对应响应帧。
// 返回 true：req 是已知命令，resp 已填好；返回 false：未知命令，resp 不修改。
bool handle_frame(const koi::common::Frame& req, koi::common::Frame& resp);

} // namespace koi::server

#endif // KOI_SERVER_SERVER_HPP
