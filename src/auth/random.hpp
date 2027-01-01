/*
 * PROJECT : KOI
 * FILE    : random.hpp
 * AUTHOR  : bitofux
 * DATE    : 2027-01-01
 * BRIEF   : auth 模块内部使用的随机字节生成
 */

#ifndef KOI_AUTH_RANDOM_HPP
#define KOI_AUTH_RANDOM_HPP

#include <cerrno>
#include <cstddef>
#include <sys/random.h>
#include <sys/types.h>

namespace koi::auth {

// 用内核随机数填满 buf 的 size 字节；失败返回 false
inline bool fill_random(unsigned char* buf, std::size_t size) {
    std::size_t filled = 0;
    while (filled < size) {
        const ssize_t n = ::getrandom(buf + filled, size - filled, 0);
        if (n < 0) {
            // 被信号打断时重试
            if (errno == EINTR) {
                continue;
            }
            return false;
        }
        filled += static_cast<std::size_t>(n);
    }
    return true;
}

} // namespace koi::auth

#endif // KOI_AUTH_RANDOM_HPP
