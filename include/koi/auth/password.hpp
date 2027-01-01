/*
 * PROJECT : KOI
 * FILE    : password.hpp
 * AUTHOR  : bitofux
 * DATE    : 2027-01-01
 * BRIEF   : 密码哈希与验证（argon2id）
 */

#ifndef KOI_AUTH_PASSWORD_HPP
#define KOI_AUTH_PASSWORD_HPP

#include <string>

namespace koi::auth {

// 用随机盐对 password 做 argon2id 哈希，结果写到 hash。
// hash 是 PHC 字符串（$argon2id$v=19$m=...,t=...,p=...$盐$哈希），可直接存库，长度小于 128。
// 返回 false：取随机数或哈希计算失败，hash 内容不变。
bool hash_password(const std::string& password, std::string& hash);

// 判断 password 是否对应 hash_password 生成的 hash。
// 盐和参数从 hash 里解析；密码不对或 hash 格式不对都返回 false。
bool verify_password(const std::string& password, const std::string& hash);

} // namespace koi::auth

#endif // KOI_AUTH_PASSWORD_HPP
