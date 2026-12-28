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

// 命令号：ping，服务端响应pong
inline constexpr std::uint16_t kCmdPing = 1;

// 数据帧在内存中的格式
struct Frame {
    std::uint16_t cmd = 0;   // 命令号
    std::uint16_t flags = 0; // 标志位
    std::uint32_t seq = 0;   // 序列号
    std::string payload;     // 负载数据(可为空)
};
} // namespace koi::common

#endif // PROTOCOL_HPP
