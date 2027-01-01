/*
 * PROJECT : KOI
 * FILE    : auth.hpp
 * AUTHOR  : bitofux
 * DATE    : 2027-01-01
 * BRIEF   : 账号业务：解析账号密码、注册、登录
 */

#ifndef KOI_AUTH_AUTH_HPP
#define KOI_AUTH_AUTH_HPP

#include <cstdint>
#include <string>

#include <koi/db/db.hpp>

namespace koi::auth {

// 从请求 payload "用户名\0密码" 里取出两个字段并按规则校验：
// 用户名 3～32 个字母、数字或下划线；密码 6～64 字节且不含 '\0'。
// 返回 false 表示格式或规则不符，此时 username、password 不变。
bool parse_credentials(const std::string& payload, std::string& username, std::string& password);

// 处理注册请求，返回要填进响应的 status：
//   kStatusOk          注册成功
//   kStatusBadRequest  payload 不符合规则
//   kStatusUserExists  用户名已被占用
//   kStatusServerError 哈希或数据库出错（原因打印在服务端）
std::uint16_t register_user(koi::db::Db& db, const std::string& payload);

// 处理登录请求，返回要填进响应的 status：
//   kStatusOk          账号和密码正确，token 是新会话的 kTokenSize 字节
//   kStatusBadRequest  payload 不符合规则
//   kStatusAuthFailed  用户不存在或密码错误（故意不区分）
//   kStatusServerError 数据库或哈希出错（原因打印在服务端）
// 返回其他值时 token 不变。
std::uint16_t login_user(koi::db::Db& db, const std::string& payload, std::string& token);

} // namespace koi::auth

#endif // KOI_AUTH_AUTH_HPP
