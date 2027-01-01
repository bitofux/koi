/*
 * PROJECT : KOI
 * FILE    : test_credentials.cc
 * AUTHOR  : bitofux
 * DATE    : 2027-01-01
 * BRIEF   : 账号密码解析与校验测试（不需要 MySQL）
 */

#include <koi/auth/auth.hpp>
#include <koi/auth/session.hpp>
#include <koi/common/protocol.hpp>

#include <string>

#include "support/check.hpp"

using namespace koi::auth;

namespace {

// 拼出请求 payload "用户名\0密码"
std::string join(const std::string& name, const std::string& password) {
    return name + '\0' + password;
}

// 只关心能否通过校验时用
bool ok(const std::string& payload) {
    std::string name;
    std::string password;
    return parse_credentials(payload, name, password);
}

} // namespace

int main() {
    std::string name;
    std::string password;
    CHECK(parse_credentials(join("Tom_1", "p@ss word"), name, password));
    CHECK(name == "Tom_1");
    CHECK(password == "p@ss word");

    // 长度边界
    CHECK(ok(join("abc", "123456")));
    CHECK(ok(join(std::string(32, 'a'), std::string(64, 'p'))));
    CHECK(!ok(join("ab", "123456")));
    CHECK(!ok(join(std::string(33, 'a'), "123456")));
    CHECK(!ok(join("abc", "12345")));
    CHECK(!ok(join("abc", std::string(65, 'p'))));

    // 非法字符、缺分隔符、密码里多一个 '\0'
    CHECK(!ok(join("a b", "123456")));
    CHECK(!ok(join("a';--", "123456")));
    CHECK(!ok("abc123456"));
    CHECK(!ok(""));
    CHECK(!ok(join("abc", std::string("123\000456", 7))));

    // 不合法的请求不会碰数据库，所以未连接的 Db 也能测
    koi::db::Db db;
    CHECK(register_user(db, "bad") == koi::common::kStatusBadRequest);
    std::string token;
    CHECK(login_user(db, "bad", token) == koi::common::kStatusBadRequest);
    CHECK(token.empty());

    // 长度不够一个 token 直接拒绝，同样不碰数据库
    User user;
    CHECK(authenticate(db, "", user) == koi::common::kStatusUnauthorized);
    CHECK(authenticate(db, std::string(31, 'x'), user) == koi::common::kStatusUnauthorized);
    CHECK(user.id == 0);
    CHECK(logout(db, "") == koi::common::kStatusUnauthorized);
    return 0;
}
