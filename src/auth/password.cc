/*
 * PROJECT : KOI
 * FILE    : password.cc
 * AUTHOR  : bitofux
 * DATE    : 2027-01-01
 * BRIEF   : 密码哈希与验证（argon2id）
 */

#include <koi/auth/password.hpp>

#include <argon2.h>
#include <cerrno>
#include <cstdint>
#include <sys/random.h>
#include <sys/types.h>

namespace koi::auth {

namespace {

// argon2id 参数：取 OWASP 推荐的最低一档（19 MiB 内存、2 轮、1 线程）
constexpr std::uint32_t kIterations = 2;       // 计算轮数 t
constexpr std::uint32_t kMemoryKiB = 19 * 1024; // 占用内存 m，单位 KiB
constexpr std::uint32_t kParallelism = 1;      // 并行度 p
constexpr std::size_t kSaltBytes = 16;         // 盐的字节数
constexpr std::size_t kHashBytes = 32;         // 哈希结果的字节数
constexpr std::size_t kEncodedBytes = 128;     // PHC 字符串缓冲大小，与库里列宽一致

// 用内核随机数填满 buf 的 size 字节；失败返回 false
bool fill_random(unsigned char* buf, std::size_t size) {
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

} // namespace

// 1. 生成随机盐
// 2. 计算 argon2id 并编码成 PHC 字符串
bool hash_password(const std::string& password, std::string& hash) {
    // 1. 每次都用新盐，相同密码得到的字符串也不同
    unsigned char salt[kSaltBytes];
    if (!fill_random(salt, sizeof(salt))) {
        return false;
    }

    // 2. encoded 末尾带 '\0'
    char encoded[kEncodedBytes];
    const int rc = argon2id_hash_encoded(kIterations, kMemoryKiB, kParallelism, password.data(),
        password.size(), salt, sizeof(salt), kHashBytes, encoded, sizeof(encoded));
    if (rc != ARGON2_OK) {
        return false;
    }
    hash = encoded;
    return true;
}

// argon2 库按 hash 里记录的参数重新计算，并用固定时间比较结果
bool verify_password(const std::string& password, const std::string& hash) {
    return argon2id_verify(hash.c_str(), password.data(), password.size()) == ARGON2_OK;
}

} // namespace koi::auth
