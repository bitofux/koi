/*
 * PROJECT : KOI
 * FILE    : io.hpp
 * AUTHOR  : bitofux
 * DATE    : 2027-01-01
 * BRIEF   : 在阻塞 socket 上收发一条完整帧
 */

#ifndef KOI_COMMON_IO_HPP
#define KOI_COMMON_IO_HPP

#include <string>

#include <koi/common/protocol.hpp>

namespace koi::common {

// recv_frame 的结果
enum class RecvStatus {
    kOk,       // 收到一条完整帧
    kClosed,   // 对端关闭了连接（可能还剩半帧没收完）
    kError,    // recv 出错，原因在 errno
    kBadFrame, // magic 错或长度超限，这条连接的字节流已不可信
};

// 把 frame 编码后全部发到 fd。
// 返回 true：整帧已交给内核；返回 false：发送出错，原因在 errno，调用者应关闭连接。
bool send_frame(int fd, const Frame& frame);

// 从 fd 收一条完整帧，阻塞到收齐、对端关闭或出错为止。
// buf 是这条连接专用的接收缓冲：一次可能多收到下一帧的字节，会留在 buf 里，
// 所以同一条连接的每次调用必须传同一个 buf。
// 只有返回 kOk 时 out 才有效。
RecvStatus recv_frame(int fd, std::string& buf, Frame& out);

} // namespace koi::common

#endif // KOI_COMMON_IO_HPP
