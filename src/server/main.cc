/*
 * PROJECT : KOI
 * FILE    : main.cc
 * AUTHOR  : bitofux
 * DATE    : 2026-12-28
 * BRIEF   : 服务端入口
 */

#include <koi/db/db.hpp>
#include <koi/server/server.hpp>

#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <string>

namespace {

// 没有指定配置文件时使用的路径（相对于启动时所在目录）
constexpr const char* kDefaultConfig = "conf/koi.conf";

// 解析命令行里的端口参数：没给则使用默认端口 9000，给了必须是 1~65535
bool parse_port(int argc, char* argv[], std::uint16_t& port) {
    port = 9000;
    if (argc <= 1) {
        return true;
    }
    if (argc > 3) {
        return false;
    }

    char* end = nullptr;
    const unsigned long value = std::strtoul(argv[1], &end, 10);
    if (argv[1][0] == '\0' || *end != '\0' || value == 0 || value > 65535) {
        return false;
    }
    port = static_cast<std::uint16_t>(value);
    return true;
}

} // namespace

// 1. 解析参数
// 2. 读数据库配置并连接，任何一步失败都退出
// 3. 启动服务端
int main(int argc, char* argv[]) {
    // 1. koi_server [port] [config]
    std::uint16_t port = 0;
    if (!parse_port(argc, argv, port)) {
        std::cerr << "usage: koi_server [port] [config]" << std::endl;
        return 1;
    }
    const std::string config_path = argc > 2 ? argv[2] : kDefaultConfig;

    // 2. 启动时就连库，配置或账号有问题立刻暴露
    koi::db::DbConfig config;
    std::string error;
    if (!koi::db::load_db_config(config_path, config, error)) {
        std::cerr << "config error: " << error << std::endl;
        return 1;
    }
    koi::db::Db db;
    if (!db.connect(config, error)) {
        std::cerr << "mysql connect failed: " << error << std::endl;
        return 1;
    }
    std::cout << "mysql connected: " << config.user << "@" << config.host << "/" << config.name
              << std::endl;

    // 3. 进入 accept 循环
    return koi::server::run_server(port, db);
}
