/*
 * PROJECT : KOI
 * FILE    : session.cc
 * AUTHOR  : bitofux
 * DATE    : 2027-01-01
 * BRIEF   : 登录会话：token 的生成、存储与鉴权
 */

#include <koi/auth/session.hpp>

#include <iostream>

#include <openssl/sha.h>

#include <koi/common/protocol.hpp>

#include "random.hpp"

namespace koi::auth {

namespace {

// 执行一条带参数、不返回行的语句；失败时打印原因并返回 false
bool execute(MYSQL* conn, const std::string& sql, MYSQL_BIND* params) {
    MYSQL_STMT* stmt = mysql_stmt_init(conn);
    if (stmt == nullptr) {
        std::cerr << "mysql_stmt_init failed" << std::endl;
        return false;
    }
    const bool ok = mysql_stmt_prepare(stmt, sql.data(), sql.size()) == 0 &&
        !mysql_stmt_bind_param(stmt, params) && mysql_stmt_execute(stmt) == 0;
    if (!ok) {
        std::cerr << "session statement failed: " << mysql_stmt_error(stmt) << std::endl;
    }
    mysql_stmt_close(stmt);
    return ok;
}

// 计算 token 的 SHA-256。库里只存这个值
std::string hash_token(const std::string& token) {
    unsigned char digest[SHA256_DIGEST_LENGTH];
    SHA256(reinterpret_cast<const unsigned char*>(token.data()), token.size(), digest);
    return std::string(reinterpret_cast<const char*>(digest), sizeof(digest));
}

} // namespace

// 1. 生成随机 token
// 2. 删掉该用户已过期的会话
// 3. 写入 token 的哈希
bool create_session(koi::db::Db& db, std::uint64_t user_id, std::string& token) {
    // 1. token 是纯随机数，本身不含任何用户信息
    unsigned char random[koi::common::kTokenSize];
    if (!fill_random(random, sizeof(random))) {
        std::cerr << "generate token failed" << std::endl;
        return false;
    }
    const std::string fresh(reinterpret_cast<const char*>(random), sizeof(random));

    // 2. 登录时顺手清理，表不会一直增长
    MYSQL_BIND user = {};
    user.buffer_type = MYSQL_TYPE_LONGLONG;
    user.buffer = &user_id;
    user.is_unsigned = true;
    if (!execute(db.handle(), "DELETE FROM sessions WHERE user_id = ? AND expires_at <= NOW()",
            &user)) {
        return false;
    }

    // 3. 过期时间用数据库时钟算，和鉴权时的比较用同一个时钟
    const std::string digest = hash_token(fresh);
    MYSQL_BIND params[2] = {};
    params[0].buffer_type = MYSQL_TYPE_BLOB;
    params[0].buffer = const_cast<char*>(digest.data());
    params[0].buffer_length = digest.size();
    params[1] = user;
    if (!execute(db.handle(),
            "INSERT INTO sessions (token_hash, user_id, expires_at) "
            "VALUES (?, ?, NOW() + INTERVAL 1 DAY)",
            params)) {
        return false;
    }
    token = fresh;
    return true;
}

// 1. 取出 token
// 2. 按哈希查未过期的会话，连带查出用户名
std::uint16_t authenticate(koi::db::Db& db, const std::string& payload, User& user) {
    // 1. 长度不够说明根本没带 token，不用查库
    if (payload.size() < koi::common::kTokenSize) {
        return koi::common::kStatusUnauthorized;
    }
    const std::string digest = hash_token(payload.substr(0, koi::common::kTokenSize));

    // 2. 断线重连后查询
    std::string error;
    if (!db.ensure_connected(error)) {
        std::cerr << "mysql reconnect failed: " << error << std::endl;
        return koi::common::kStatusServerError;
    }
    const std::string sql = "SELECT u.id, u.username FROM sessions s "
                            "JOIN users u ON u.id = s.user_id "
                            "WHERE s.token_hash = ? AND s.expires_at > NOW()";
    MYSQL_STMT* stmt = mysql_stmt_init(db.handle());
    if (stmt == nullptr) {
        std::cerr << "mysql_stmt_init failed" << std::endl;
        return koi::common::kStatusServerError;
    }

    MYSQL_BIND param = {};
    param.buffer_type = MYSQL_TYPE_BLOB;
    param.buffer = const_cast<char*>(digest.data());
    param.buffer_length = digest.size();

    // 结果两列：用户编号、用户名（列宽 32）
    unsigned long long id = 0;
    char name[32];
    unsigned long name_length = 0;
    MYSQL_BIND results[2] = {};
    results[0].buffer_type = MYSQL_TYPE_LONGLONG;
    results[0].buffer = &id;
    results[0].is_unsigned = true;
    results[1].buffer_type = MYSQL_TYPE_STRING;
    results[1].buffer = name;
    results[1].buffer_length = sizeof(name);
    results[1].length = &name_length;

    std::uint16_t status = koi::common::kStatusServerError;
    if (mysql_stmt_prepare(stmt, sql.data(), sql.size()) == 0 &&
        !mysql_stmt_bind_param(stmt, &param) && mysql_stmt_execute(stmt) == 0 &&
        !mysql_stmt_bind_result(stmt, results)) {
        const int fetched = mysql_stmt_fetch(stmt);
        if (fetched == 0) {
            user.id = id;
            user.name.assign(name, name_length);
            status = koi::common::kStatusOk;
        } else if (fetched == MYSQL_NO_DATA) {
            status = koi::common::kStatusUnauthorized;
        }
    }
    if (status == koi::common::kStatusServerError) {
        std::cerr << "query session failed: " << mysql_stmt_error(stmt) << std::endl;
    }
    mysql_stmt_close(stmt);
    return status;
}

// 1. 先鉴权：无效或过期的 token 直接拒绝
// 2. 按哈希删掉这一条会话
std::uint16_t logout(koi::db::Db& db, const std::string& payload) {
    // 1. authenticate 同时保证了数据库连接可用
    User user;
    const std::uint16_t status = authenticate(db, payload, user);
    if (status != koi::common::kStatusOk) {
        return status;
    }

    // 2. 主键删除
    const std::string digest = hash_token(payload.substr(0, koi::common::kTokenSize));
    MYSQL_BIND param = {};
    param.buffer_type = MYSQL_TYPE_BLOB;
    param.buffer = const_cast<char*>(digest.data());
    param.buffer_length = digest.size();
    return execute(db.handle(), "DELETE FROM sessions WHERE token_hash = ?", &param)
        ? koi::common::kStatusOk
        : koi::common::kStatusServerError;
}

} // namespace koi::auth
