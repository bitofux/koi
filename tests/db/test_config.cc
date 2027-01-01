/*
 * PROJECT : KOI
 * FILE    : test_config.cc
 * AUTHOR  : bitofux
 * DATE    : 2027-01-01
 * BRIEF   : 数据库配置解析测试（不需要 MySQL）
 */

#include <koi/db/db.hpp>

#include <cstdio>
#include <fstream>
#include <string>

#include "support/check.hpp"

using namespace koi::db;

namespace {

// 测试用的临时配置文件名，生成在 CTest 的运行目录
const char* kPath = "test_koi.conf";

// 把 text 写成配置文件再解析
bool load(const std::string& text, DbConfig& config, std::string& error) {
    std::ofstream(kPath) << text;
    return load_db_config(kPath, config, error);
}

} // namespace

int main() {
    DbConfig config;
    std::string error;

    // 正常文件：注释、空行、首尾空格、值里带 = 和 #、CRLF 换行
    CHECK(load("# 注释\n\n db_host = localhost \r\ndb_user=koi\ndb_password=a=b#c\ndb_name=koi\n",
        config, error));
    CHECK(config.host == "localhost");
    CHECK(config.user == "koi");
    CHECK(config.password == "a=b#c");
    CHECK(config.name == "koi");

    // 缺键（上一次读到的值不能留下来冒充）
    CHECK(!load("db_host=localhost\ndb_user=koi\ndb_name=koi\n", config, error));

    // 拼错的键
    CHECK(!load("db_hots=localhost\n", config, error));

    // 没有 = 的行：错误信息不能带出该行内容
    CHECK(!load("secret123\n", config, error));
    CHECK(error.find("secret123") == std::string::npos);

    // 文件不存在
    std::remove(kPath);
    CHECK(!load_db_config(kPath, config, error));
    return 0;
}
