/*
 * PROJECT : KOI
 * FILE    : session.hpp
 * AUTHOR  : bitofux
 * DATE    : 2027-01-01
 * BRIEF   : 登录会话：token 的生成、存储与鉴权
 */

#ifndef KOI_AUTH_SESSION_HPP
#define KOI_AUTH_SESSION_HPP

#include <cstdint>
#include <string>

#include <koi/db/db.hpp>

namespace koi::auth {

// 为 user_id 新建一个会话：生成随机 token，把它的 SHA-256 和过期时间（1 天后）写库，
// 同时删掉这个用户已过期的会话。调用前数据库连接必须可用。
// 返回 true：token 是 kTokenSize 字节的原文，只交给客户端，服务端不保存。
// 返回 false：取随机数或写库失败（原因已打印），token 不变。
bool create_session(koi::db::Db& db, std::uint64_t user_id, std::string& token);

// 已通过鉴权的用户
struct User {
    std::uint64_t id = 0; // users.id，后续目录和文件按它归属
    std::string name;     // 用户名
};

// 所有需要登录的命令先调用它。payload 的前 kTokenSize 字节是 token。
// 返回值直接作为响应 status：
//   kStatusOk           通过，user 已填好
//   kStatusUnauthorized token 缺失、不存在或已过期
//   kStatusServerError  数据库出错（原因已打印）
// 返回非 kStatusOk 时 user 不变。命令参数在 payload.substr(kTokenSize)。
std::uint16_t authenticate(koi::db::Db& db, const std::string& payload, User& user);

// 登出：删掉 payload 开头那个 token 对应的会话，同一用户的其他会话不受影响。
// 返回值直接作为响应 status，含义同 authenticate。
std::uint16_t logout(koi::db::Db& db, const std::string& payload);

} // namespace koi::auth

#endif // KOI_AUTH_SESSION_HPP
