/*
 * PROJECT : KOI
 * FILE    : test_password.cc
 * AUTHOR  : bitofux
 * DATE    : 2027-01-01
 * BRIEF   : 密码哈希与验证测试
 */

#include <koi/auth/password.hpp>

#include <string>

#include "support/check.hpp"

using namespace koi::auth;

int main() {
    const std::string password = "correct horse";

    // 结果是带参数的 argon2id 字符串，放得进 VARCHAR(128)，且不含明文
    std::string first;
    CHECK(hash_password(password, first));
    CHECK(first.rfind("$argon2id$v=19$m=19456,t=2,p=1$", 0) == 0);
    CHECK(first.size() < 128);
    CHECK(first.find(password) == std::string::npos);

    // 盐随机：同一密码两次结果不同，但都能验证通过
    std::string second;
    CHECK(hash_password(password, second));
    CHECK(first != second);
    CHECK(verify_password(password, first));
    CHECK(verify_password(password, second));

    // 密码不对、哈希格式不对都验证失败
    CHECK(!verify_password("correct horsf", first));
    CHECK(!verify_password("", first));
    CHECK(!verify_password(password, "not a hash"));
    CHECK(!verify_password(password, ""));
    return 0;
}
