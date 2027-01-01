/*
 * PROJECT : KOI
 * FILE    : protocol.hpp
 * AUTHOR  : bitofux
 * DATE    : 2026-12-22
 * BRIEF   : 协议
 */

#ifndef PROTOCOL_HPP
#define PROTOCOL_HPP

#include <cstddef>
#include <cstdint>
#include <string>

namespace koi::common {

// 协议标识，每条帧开头都必须是这4个字节
inline constexpr std::uint8_t kMagic[4] = {'K', 'O', 'I', '\0'};

// magic的字节数
inline constexpr std::size_t kMagicSize = 4;

// 数据帧头部的固定长度
inline constexpr std::size_t kHeaderSize = 16;

// 单个数据帧payload的最大长度，在解码时长度超过它就直接报错
inline constexpr std::uint32_t kPayloadMax = 16u * 1024 * 1024;

// 会话 token 的字节数。登录响应的 payload 就是它
inline constexpr std::size_t kTokenSize = 32;

// 命令号：ping，服务端响应pong
inline constexpr std::uint16_t kCmdPing = 1;

// 命令号：注册，payload 为 "用户名\0密码"
inline constexpr std::uint16_t kCmdRegister = 2;

// 命令号：登录，payload 同注册
inline constexpr std::uint16_t kCmdLogin = 3;

// 命令号：查询当前登录的是谁。需要登录：payload 以 token 开头
inline constexpr std::uint16_t kCmdWhoami = 4;

// 命令号：登出，让这个 token 失效。需要登录
inline constexpr std::uint16_t kCmdLogout = 5;

// 响应状态：处理成功
inline constexpr std::uint16_t kStatusOk = 0;

// 响应状态：服务端不认识请求里的命令号
inline constexpr std::uint16_t kStatusUnknownCommand = 1;

// 响应状态：请求的 payload 格式或内容不符合规则
inline constexpr std::uint16_t kStatusBadRequest = 2;

// 响应状态：注册时用户名已被占用
inline constexpr std::uint16_t kStatusUserExists = 3;

// 响应状态：登录失败（用户不存在和密码错误用同一个值）
inline constexpr std::uint16_t kStatusAuthFailed = 4;

// 响应状态：服务端内部出错（数据库等）
inline constexpr std::uint16_t kStatusServerError = 5;

// 数据帧在内存中的格式
struct Frame {
    std::uint16_t cmd = 0;   // 命令号
    std::uint16_t status = 0; // 请求填 0；响应填处理结果（kStatus*）
    std::uint32_t seq = 0;   // 序列号
    std::string payload;     // 负载数据(可为空)
};
// 响应状态：需要登录的命令没带有效 token（缺失、错误或已过期）
inline constexpr std::uint16_t kStatusUnauthorized = 6;
} // namespace koi::common

#endif // PROTOCOL_HPP
