/*
 * PROJECT : KOI
 * FILE    : auth.cc
 * AUTHOR  : bitofux
 * DATE    : 2027-01-01
 * BRIEF   : 账号业务：解析账号密码、注册、登录
 */

#include <koi/auth/auth.hpp>

#include <iostream>

#include <mysqld_error.h>

#include <koi/auth/password.hpp>
#include <koi/auth/session.hpp>
#include <koi/common/protocol.hpp>

namespace koi::auth {

namespace {

// 用户名和密码的长度范围（字节）
constexpr std::size_t kUsernameMin = 3;
constexpr std::size_t kUsernameMax = 32; // 与 users.username 列宽一致
constexpr std::size_t kPasswordMin = 6;
constexpr std::size_t kPasswordMax = 64; // 限制哈希输入长度

// 用户名允许的字符
constexpr const char* kUsernameChars =
    "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_";

// 插入一个用户，返回对应的响应 status
std::uint16_t insert_user(MYSQL* conn, const std::string& username, const std::string& hash) {
    // 1. 预处理语句：SQL 和数据分开发送，用户输入不会被当成 SQL
    const std::string sql = "INSERT INTO users (username, password_hash) VALUES (?, ?)";
    MYSQL_STMT* stmt = mysql_stmt_init(conn);
    if (stmt == nullptr) {
        std::cerr << "mysql_stmt_init failed" << std::endl;
        return koi::common::kStatusServerError;
    }

    // 2. 绑定两个 ? 参数；libmysqlclient 只读取缓冲，const_cast 是接口要求
    MYSQL_BIND params[2] = {};
    params[0].buffer_type = MYSQL_TYPE_STRING;
    params[0].buffer = const_cast<char*>(username.data());
    params[0].buffer_length = username.size();
    params[1].buffer_type = MYSQL_TYPE_STRING;
    params[1].buffer = const_cast<char*>(hash.data());
    params[1].buffer_length = hash.size();

    // 3. 执行；三步任何一步失败都走同一段错误处理
    std::uint16_t status = koi::common::kStatusOk;
    if (mysql_stmt_prepare(stmt, sql.data(), sql.size()) != 0 ||
        mysql_stmt_bind_param(stmt, params) || mysql_stmt_execute(stmt) != 0) {
        // 唯一键冲突说明重名；靠数据库判断，没有“先查后插”的竞争
        if (mysql_stmt_errno(stmt) == ER_DUP_ENTRY) {
            status = koi::common::kStatusUserExists;
        } else {
            std::cerr << "insert user failed: " << mysql_stmt_error(stmt) << std::endl;
            status = koi::common::kStatusServerError;
        }
    }
    mysql_stmt_close(stmt);
    return status;
}

// 按用户名取用户编号和密码哈希。
// 返回 false：数据库出错（原因已打印）；
// 返回 true：查询成功，hash 为空表示没有这个用户。
bool find_user(MYSQL* conn, const std::string& username, std::uint64_t& id, std::string& hash) {
    // 1. 预处理语句
    const std::string sql = "SELECT id, password_hash FROM users WHERE username = ?";
    MYSQL_STMT* stmt = mysql_stmt_init(conn);
    if (stmt == nullptr) {
        std::cerr << "mysql_stmt_init failed" << std::endl;
        return false;
    }

    // 2. 参数：用户名
    MYSQL_BIND param = {};
    param.buffer_type = MYSQL_TYPE_STRING;
    param.buffer = const_cast<char*>(username.data());
    param.buffer_length = username.size();

    // 3. 结果两列：id，以及按列宽 128 分配缓冲的哈希（length 由库填实际长度）
    unsigned long long user_id = 0;
    char column[128];
    unsigned long length = 0;
    MYSQL_BIND results[2] = {};
    results[0].buffer_type = MYSQL_TYPE_LONGLONG;
    results[0].buffer = &user_id;
    results[0].is_unsigned = true;
    results[1].buffer_type = MYSQL_TYPE_STRING;
    results[1].buffer = column;
    results[1].buffer_length = sizeof(column);
    results[1].length = &length;

    // 4. 执行并取第一行；用户名唯一，最多一行
    hash.clear();
    bool ok = false;
    if (mysql_stmt_prepare(stmt, sql.data(), sql.size()) == 0 &&
        !mysql_stmt_bind_param(stmt, &param) && mysql_stmt_execute(stmt) == 0 &&
        !mysql_stmt_bind_result(stmt, results)) {
        const int fetched = mysql_stmt_fetch(stmt);
        if (fetched == 0) {
            id = user_id;
            hash.assign(column, length);
            ok = true;
        } else if (fetched == MYSQL_NO_DATA) {
            ok = true;
        }
    }
    if (!ok) {
        std::cerr << "query user failed: " << mysql_stmt_error(stmt) << std::endl;
    }
    mysql_stmt_close(stmt);
    return ok;
}

// 用户不存在时拿来验证的假哈希，第一次调用时生成。
// 让两种失败都做一次 argon2 计算，避免从响应快慢看出用户名是否存在。
const std::string& dummy_hash() {
    static const std::string hash = [] {
        std::string value;
        hash_password("koi-dummy-password", value);
        return value;
    }();
    return hash;
}

} // namespace

// 1. 按第一个 '\0' 切成两段
// 2. 分别校验
bool parse_credentials(const std::string& payload, std::string& username, std::string& password) {
    // 1. 没有分隔符就是格式错误
    const std::size_t split = payload.find('\0');
    if (split == std::string::npos) {
        return false;
    }
    const std::string name = payload.substr(0, split);
    const std::string secret = payload.substr(split + 1);

    // 2. 长度、用户名字符集、密码里不能再有 '\0'
    if (name.size() < kUsernameMin || name.size() > kUsernameMax ||
        name.find_first_not_of(kUsernameChars) != std::string::npos) {
        return false;
    }
    if (secret.size() < kPasswordMin || secret.size() > kPasswordMax ||
        secret.find('\0') != std::string::npos) {
        return false;
    }
    username = name;
    password = secret;
    return true;
}

// 1. 解析校验
// 2. 哈希密码
// 3. 确认数据库连接可用
// 4. 插入
std::uint16_t register_user(koi::db::Db& db, const std::string& payload) {
    // 1. 不合法的输入不做哈希、不碰数据库
    std::string username;
    std::string password;
    if (!parse_credentials(payload, username, password)) {
        return koi::common::kStatusBadRequest;
    }

    // 2. 从这里往后只用哈希，不再用明文
    std::string hash;
    if (!hash_password(password, hash)) {
        std::cerr << "hash password failed" << std::endl;
        return koi::common::kStatusServerError;
    }

    // 3. 空闲太久会被 MySQL 断开，用之前检查并重连
    std::string error;
    if (!db.ensure_connected(error)) {
        std::cerr << "mysql reconnect failed: " << error << std::endl;
        return koi::common::kStatusServerError;
    }

    // 4. 写库
    return insert_user(db.handle(), username, hash);
}

// 1. 解析校验
// 2. 确认数据库连接可用
// 3. 取这个用户的编号和哈希
// 4. 验证密码
// 5. 发 token
std::uint16_t login_user(koi::db::Db& db, const std::string& payload, std::string& token) {
    // 1. 规则和注册一致
    std::string username;
    std::string password;
    if (!parse_credentials(payload, username, password)) {
        return koi::common::kStatusBadRequest;
    }

    // 2. 断线重连
    std::string error;
    if (!db.ensure_connected(error)) {
        std::cerr << "mysql reconnect failed: " << error << std::endl;
        return koi::common::kStatusServerError;
    }

    // 3. 查库
    std::uint64_t user_id = 0;
    std::string hash;
    if (!find_user(db.handle(), username, user_id, hash)) {
        return koi::common::kStatusServerError;
    }

    // 4. 用户不存在时也验证一次假哈希，结果一律算失败
    const bool exists = !hash.empty();
    const bool matched = verify_password(password, exists ? hash : dummy_hash());
    if (!exists || !matched) {
        return koi::common::kStatusAuthFailed;
    }

    // 5. 验证通过才建会话
    return create_session(db, user_id, token) ? koi::common::kStatusOk
                                              : koi::common::kStatusServerError;
}

} // namespace koi::auth
