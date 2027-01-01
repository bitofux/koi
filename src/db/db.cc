/*
 * PROJECT : KOI
 * FILE    : db.cc
 * AUTHOR  : bitofux
 * DATE    : 2027-01-01
 * BRIEF   : 数据库配置读取与 MySQL 连接
 */

#include <koi/db/db.hpp>

#include <fstream>

namespace koi::db {

namespace {

// 去掉首尾的空格、制表符和回车（兼容 Windows 换行）
std::string trim(const std::string& text) {
    const char* blanks = " \t\r";
    const std::size_t begin = text.find_first_not_of(blanks);
    if (begin == std::string::npos) {
        return "";
    }
    const std::size_t end = text.find_last_not_of(blanks);
    return text.substr(begin, end - begin + 1);
}

} // namespace

// 1. 逐行读取，跳过空行和注释
// 2. 按第一个 = 分成键和值，填到对应字段
// 3. 检查四个字段都有值
bool load_db_config(const std::string& path, DbConfig& config, std::string& error) {
    std::ifstream file(path);
    if (!file) {
        error = "cannot open " + path;
        return false;
    }

    // 清掉调用者传入的旧值，缺键时才能被第 3 步发现
    config = DbConfig{};

    std::string line;
    int number = 0; // 当前行号，用于报错
    while (std::getline(file, line)) {
        // 1. 只有行首的 # 是注释，密码里可以含 #
        ++number;
        line = trim(line);
        if (line.empty() || line[0] == '#') {
            continue;
        }

        // 2. 值里可以再出现 =，所以只按第一个切
        const std::size_t equal = line.find('=');
        if (equal == std::string::npos) {
            // 不回显整行内容，写错的行里可能是密码
            error = path + " line " + std::to_string(number) + ": missing '='";
            return false;
        }
        const std::string key = trim(line.substr(0, equal));
        const std::string value = trim(line.substr(equal + 1));

        if (key == "db_host") {
            config.host = value;
        } else if (key == "db_user") {
            config.user = value;
        } else if (key == "db_password") {
            config.password = value;
        } else if (key == "db_name") {
            config.name = value;
        } else {
            // 拼错的键直接报错，避免悄悄用空值
            error = path + " line " + std::to_string(number) + ": unknown key " + key;
            return false;
        }
    }

    // 3. 四个键缺一不可
    if (config.host.empty() || config.user.empty() || config.password.empty() ||
        config.name.empty()) {
        error = path + ": db_host, db_user, db_password, db_name are all required";
        return false;
    }
    return true;
}

Db::~Db() {
    close();
}

void Db::close() {
    if (conn_ != nullptr) {
        mysql_close(conn_);
        conn_ = nullptr;
    }
}

// 1. 分配连接对象
// 2. 设置超时和字符集（必须在连接之前）
// 3. 建立连接
bool Db::connect(const DbConfig& config, std::string& error) {
    close();
    config_ = config;

    // 1. 分配
    conn_ = mysql_init(nullptr);
    if (conn_ == nullptr) {
        error = "mysql_init: out of memory";
        return false;
    }

    // 2. 连接和读写超时 5 秒，数据库没响应时不会一直卡住
    const unsigned int timeout_seconds = 5;
    mysql_options(conn_, MYSQL_OPT_CONNECT_TIMEOUT, &timeout_seconds);
    mysql_options(conn_, MYSQL_OPT_READ_TIMEOUT, &timeout_seconds);
    mysql_options(conn_, MYSQL_OPT_WRITE_TIMEOUT, &timeout_seconds);
    mysql_options(conn_, MYSQL_SET_CHARSET_NAME, "utf8mb4");

    // 3. 端口 0 表示默认端口；host 为 localhost 时走本机 unix socket
    if (mysql_real_connect(conn_, config.host.c_str(), config.user.c_str(),
            config.password.c_str(), config.name.c_str(), 0, nullptr, 0) == nullptr) {
        error = mysql_error(conn_);
        close();
        return false;
    }
    return true;
}

// mysql_ping 失败说明连接已不可用，重新建立
bool Db::ensure_connected(std::string& error) {
    if (conn_ != nullptr && mysql_ping(conn_) == 0) {
        return true;
    }
    // connect 会改写 config_，先复制一份
    const DbConfig config = config_;
    return connect(config, error);
}

} // namespace koi::db
