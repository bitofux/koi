/*
 * PROJECT : KOI
 * FILE    : db.hpp
 * AUTHOR  : bitofux
 * DATE    : 2027-01-01
 * BRIEF   : 数据库配置读取与 MySQL 连接
 */

#ifndef KOI_DB_DB_HPP
#define KOI_DB_DB_HPP

#include <string>

#include <mysql.h>

namespace koi::db {

// 连接 MySQL 需要的参数，对应配置文件里的同名键
struct DbConfig {
    std::string host;     // db_host
    std::string user;     // db_user
    std::string password; // db_password
    std::string name;     // db_name（库名）
};

// 读 key=value 格式的配置文件到 config。
// 空行和以 # 开头的行忽略；四个键必须都有且值非空，出现其他键算错误。
// 返回 true 表示成功；返回 false 时 error 是原因（不会包含密码），config 内容不可用。
bool load_db_config(const std::string& path, DbConfig& config, std::string& error);

// 一条 MySQL 连接，析构时关闭。不可复制。
class Db {
public:
    Db() = default;
    ~Db();
    Db(const Db&) = delete;
    Db& operator=(const Db&) = delete;

    // 按 config 建立连接，已有连接会先关闭。
    // 返回 false 时 error 是 MySQL 给出的原因。
    bool connect(const DbConfig& config, std::string& error);

    // 用之前调用：连接还活着直接返回 true，断了就用上次的配置重连。
    // 返回 false 时 error 是原因。
    bool ensure_connected(std::string& error);

    // 底层连接句柄，给执行 SQL 的代码用；没连接成功时为 nullptr
    MYSQL* handle() const {
        return conn_;
    }

private:
    // 关闭当前连接（没有连接时什么都不做）
    void close();

    MYSQL* conn_ = nullptr; // libmysqlclient 的连接对象
    DbConfig config_;       // 最近一次 connect 用的参数，重连时使用
};

} // namespace koi::db

#endif // KOI_DB_DB_HPP
