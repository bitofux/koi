/*
 * PROJECT : KOI
 * FILE    : frame.hpp
 * AUTHOR  : bitofux
 * DATE    : 2026-12-22
 * BRIEF   : 帧编解码
 */

#ifndef FRAME_HPP
#define FRAME_HPP

#include <string>

#include <koi/common/protocol.hpp>

namespace koi::common {

// decode_one 的结果
enum class DecodeStatus {
    kOk,       // 取出一条完整帧，out 有效，buf 中已删掉这一帧的字节
    kNeedMore, // 字节还不够一条完整帧，buf 原样保留，等下次再喂
    kBadMagic, // magic 不是 "KOI\0"，字节流已不可信
    kTooLarge, // 帧头里的 len 超过 kPayloadSize，字节流已不可信
};

// 把一条消息编码成线上字节（16 字节头 + payload）
std::string encode(const Frame& frame);

// 从 buf 开头尝试解出一条完整帧。
// 成功：填好 out，并从 buf 删掉这一帧的字节（buf 后面可能是下一帧）。
// 字节不够：返回 kNeedMore，不修改 out，buf 不变。
// 数据非法（kBadMagic/kTooLarge）：buf 不变，由调用者决定关连接。
DecodeStatus decode_one(std::string& buf, Frame& out);

} // namespace koi::common

#endif // FRAME_HPP
