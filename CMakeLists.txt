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

add_executable(koi_server
  src/server/server.cc
  src/server/main.cc
)
target_link_libraries(koi_server PRIVATE koi_common)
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
target_link_libraries(test_server_ping PRIVATE koi_common)
target_include_directories(test_server_ping PRIVATE tests)
target_compile_options(test_server_ping PRIVATE -Wall -Wextra -Wpedantic)
add_test(NAME server.ping COMMAND test_server_ping)

# Qt 客户端（需要 Qt6 Widgets；没有 Qt6 时可 -DKOI_BUILD_CLIENT=OFF 跳过）
option(KOI_BUILD_CLIENT "Build the Qt client" ON)
if(KOI_BUILD_CLIENT AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/client/CMakeLists.txt")
  add_subdirectory(client)
endif()
