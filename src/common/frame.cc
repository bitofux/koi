/*
 * PROJECT : KOI
 * FILE    : frame.cc
 * AUTHOR  : bitofux
 * DATE    : 2026-12-22
 * BRIEF   : 帧编解码实现
 */

#include <koi/common/frame.hpp>

#include <cstdint>

namespace koi::common {

namespace {

// 把 16 位整数按大端写进 out（高字节在前）
void put16(std::string& out, std::uint16_t v) {
    out.push_back(static_cast<char>((v >> 8) & 0xff));
    out.push_back(static_cast<char>(v & 0xff));
}

// 把 32 位整数按大端写进 out（高字节在前）
void put32(std::string& out, std::uint32_t v) {
    out.push_back(static_cast<char>((v >> 24) & 0xff));
    out.push_back(static_cast<char>((v >> 16) & 0xff));
    out.push_back(static_cast<char>((v >> 8) & 0xff));
    out.push_back(static_cast<char>(v & 0xff));
}

// 从 p 读 16 位大端整数（调用者保证 p 后有 2 字节）
std::uint16_t get16(const char* p) {
    auto b0 = static_cast<std::uint8_t>(p[0]);
    auto b1 = static_cast<std::uint8_t>(p[1]);
    return static_cast<std::uint16_t>((b0 << 8) | b1);
}

// 从 p 读 32 位大端整数（调用者保证 p 后有 4 字节）
std::uint32_t get32(const char* p) {
    auto b0 = static_cast<std::uint32_t>(static_cast<std::uint8_t>(p[0]));
    auto b1 = static_cast<std::uint32_t>(static_cast<std::uint8_t>(p[1]));
    auto b2 = static_cast<std::uint32_t>(static_cast<std::uint8_t>(p[2]));
    auto b3 = static_cast<std::uint32_t>(static_cast<std::uint8_t>(p[3]));
    return (b0 << 24) | (b1 << 16) | (b2 << 8) | b3;
}

// 检查 buf 开头的 magic 是否等于 kMagic
bool magic_ok(const std::string& buf) {
    for (std::size_t i = 0; i < kMagicSize; ++i) {
        if (static_cast<std::uint8_t>(buf[i]) != kMagic[i]) {
            return false;
        }
    }
    return true;
}

} // namespace

// 1. 拼 16 字节头：magic | cmd | status | seq | len
// 2. 拼 payload
std::string encode(const Frame& frame) {
    std::string out;
    out.reserve(kHeaderSize + frame.payload.size());

    // magic "KOI\0"
    out.append(reinterpret_cast<const char*>(kMagic), kMagicSize);
    put16(out, frame.cmd);
    put16(out, frame.status);
    put32(out, frame.seq);
    put32(out, static_cast<std::uint32_t>(frame.payload.size()));
    out.append(frame.payload);

    return out;
}

// 1. 头没收满 -> 继续等
// 2. magic 不对 / len 太大 -> 报错
// 3. 整帧没收满 -> 继续等
// 4. 收满 -> 读出字段和 payload，从 buf 删掉这一帧
DecodeStatus decode_one(std::string& buf, Frame& out) {
    if (buf.size() < kHeaderSize) {
        return DecodeStatus::kNeedMore;
    }
    if (!magic_ok(buf)) {
        return DecodeStatus::kBadMagic;
    }

    const std::uint32_t len = get32(buf.data() + 12);
    if (len > kPayloadMax) {
        return DecodeStatus::kTooLarge;
    }
    if (buf.size() < kHeaderSize + len) {
        return DecodeStatus::kNeedMore;
    }

    out.cmd = get16(buf.data() + 4);
    out.status = get16(buf.data() + 6);
    out.seq = get32(buf.data() + 8);
    out.payload = buf.substr(kHeaderSize, len);
    buf.erase(0, kHeaderSize + len);
    return DecodeStatus::kOk;
}

} // namespace koi::common
