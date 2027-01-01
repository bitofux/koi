cmake_minimum_required(VERSION 3.20)
project(koi LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Debug)
endif()
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

add_library(koi_common STATIC
  src/common/frame.cc
  src/common/io.cc
)
target_include_directories(koi_common PUBLIC include)
target_compile_options(koi_common PRIVATE -Wall -Wextra -Wpedantic)

# 数据库模块：依赖 libmysqlclient（libmysqlclient-dev）
find_package(PkgConfig REQUIRED)
pkg_check_modules(MYSQL REQUIRED IMPORTED_TARGET mysqlclient)
add_library(koi_db STATIC
  src/db/db.cc
)
target_include_directories(koi_db PUBLIC include)
target_link_libraries(koi_db PUBLIC PkgConfig::MYSQL)
target_compile_options(koi_db PRIVATE -Wall -Wextra -Wpedantic)

# 认证模块：依赖 libargon2（libargon2-dev）和 OpenSSL 的 libcrypto（libssl-dev，用于 SHA-256）
pkg_check_modules(CRYPTO REQUIRED IMPORTED_TARGET libcrypto)
pkg_check_modules(ARGON2 REQUIRED IMPORTED_TARGET libargon2)
add_library(koi_auth STATIC
  src/auth/auth.cc
  src/auth/password.cc
  src/auth/session.cc
)
target_include_directories(koi_auth PUBLIC include)
target_link_libraries(koi_auth PUBLIC koi_common koi_db PRIVATE PkgConfig::ARGON2 PkgConfig::CRYPTO)
target_compile_options(koi_auth PRIVATE -Wall -Wextra -Wpedantic)

add_executable(koi_server
  src/server/server.cc
  src/server/main.cc
)
target_link_libraries(koi_server PRIVATE koi_common koi_db koi_auth)
target_compile_options(koi_server PRIVATE -Wall -Wextra -Wpedantic)

# 命令行客户端（客户端目录不提交到 git；源码存在时才构建）
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/src/client_cli/main.cc")
  add_executable(client_cli
    src/client_cli/main.cc
  )
  target_link_libraries(client_cli PRIVATE koi_common)
  target_compile_options(client_cli PRIVATE -Wall -Wextra -Wpedantic)
endif()

enable_testing()

# 一个测试 = tests/<模块>/test_<名>.cc，CTest 名字为 <模块>.<名>
function(koi_add_test module name)
  set(target test_${module}_${name})
  add_executable(${target} tests/${module}/test_${name}.cc)
  target_link_libraries(${target} PRIVATE koi_common)
  target_include_directories(${target} PRIVATE tests)
  add_test(NAME ${module}.${name} COMMAND ${target})
endfunction()

koi_add_test(common frame)
koi_add_test(common io)

# 服务端测试需要同时编译 server.cc，因此单独定义目标
add_executable(test_server_ping
  tests/server/test_ping.cc
  src/server/server.cc
)
target_link_libraries(test_server_ping PRIVATE koi_common koi_auth)
target_include_directories(test_server_ping PRIVATE tests)
target_compile_options(test_server_ping PRIVATE -Wall -Wextra -Wpedantic)
add_test(NAME server.ping COMMAND test_server_ping)

# 配置解析测试，不需要 MySQL 在运行
add_executable(test_db_config tests/db/test_config.cc)
target_link_libraries(test_db_config PRIVATE koi_db)
target_include_directories(test_db_config PRIVATE tests)
target_compile_options(test_db_config PRIVATE -Wall -Wextra -Wpedantic)
add_test(NAME db.config COMMAND test_db_config)

add_executable(test_auth_password tests/auth/test_password.cc)
target_link_libraries(test_auth_password PRIVATE koi_auth)
target_include_directories(test_auth_password PRIVATE tests)
target_compile_options(test_auth_password PRIVATE -Wall -Wextra -Wpedantic)
add_test(NAME auth.password COMMAND test_auth_password)

add_executable(test_auth_credentials tests/auth/test_credentials.cc)
target_link_libraries(test_auth_credentials PRIVATE koi_auth)
target_include_directories(test_auth_credentials PRIVATE tests)
target_compile_options(test_auth_credentials PRIVATE -Wall -Wextra -Wpedantic)
add_test(NAME auth.credentials COMMAND test_auth_credentials)

# Qt 客户端（需要 Qt6 Widgets；没有 Qt6 时可 -DKOI_BUILD_CLIENT=OFF 跳过）
option(KOI_BUILD_CLIENT "Build the Qt client" ON)
if(KOI_BUILD_CLIENT AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/client/CMakeLists.txt")
  add_subdirectory(client)
endif()
