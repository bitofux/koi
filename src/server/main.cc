/*
 * PROJECT : KOI
 * FILE    : main.cc
 * AUTHOR  : bitofux
 * DATE    : 2026-12-28
 * BRIEF   : 服务端入口
 */

#include <koi/server/server.hpp>

#include <cstdint>
#include <cstdlib>
#include <iostream>

namespace {

// 解析命令行里的端口参数：没给则使用默认端口 9000，给了必须是 1~65535
bool parse_port(int argc, char* argv[], std::uint16_t& port) {
    port = 9000;
    if (argc <= 1) {
        return true;
    }
    if (argc > 2) {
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

int main(int argc, char* argv[]) {
    std::uint16_t port = 0;
    if (!parse_port(argc, argv, port)) {
        std::cerr << "usage: koi_server [port]" << std::endl;
        return 1;
    }
    return koi::server::run_server(port);
}
