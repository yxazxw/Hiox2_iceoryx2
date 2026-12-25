cmake_minimum_required(VERSION 3.14)


#############################
#    交叉编译模式设置       #
#############################
# 交叉编译模式（默认 remote）
# 编译器和 sysroot 由 toolchain 文件 (cmake/toolchains/cross.cmake) 设置
set(CROSS_COMPILE_MODE "remote" CACHE STRING "Build mode: ubuntu, a53, nad, bcm, remote, server")
project(hiox2 VERSION 3.04 LANGUAGES C CXX)

#############################
#    公共配置               #
#############################
# 导出编译命令清单 → 构建目录 compile_commands.json，供 VSCode/clangd 建立索引
# （跳转/补全精确解析的前提；本地开发认 build_ubuntu_linux/ 那份，见 .vscode 配置）
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# 测试编译选项
option(GDBUS_TEST_COMPILE "Enable GDBUS_TEST_COMPILE" OFF)
if(GDBUS_TEST_COMPILE)
    add_compile_definitions(GDBUS_TEST=1)
    message(STATUS "GDBUS_TEST enabled")
endif()

# QoS 收口审计开关（yxipc 门面，M4 阶段 2 件 A）：
#   默认不定义 = 显式 QoS 入口可用（调试期自由，Options 注释与 open 运行时校验兜底）
#   定义 YXIPC_DISABLE_QOS_OVERRIDE = 全部显式 QoS 入口编译期消失，QoS 唯一来源 =
#   config/iceoryx2.toml——多进程 QoS 评审对齐后，收口期用一行 -D 做全库审计
#   （编译器揪出所有显式改 QoS 的调用点），审计完删掉即恢复
# option(YXIPC_QOS_LOCKDOWN "Lock yxipc QoS to config file" OFF)
# if(YXIPC_QOS_LOCKDOWN)
#     add_compile_definitions(YXIPC_DISABLE_QOS_OVERRIDE=1)
#     message(STATUS "yxipc QoS lockdown enabled (audit mode)")
# endif()

#############################
#    平台配置               #
#############################
# 检查是否使用外部 toolchain 文件（SDK 自动检测）
if(DEFINED CMAKE_TOOLCHAIN_FILE)
    message(STATUS "Using external toolchain file: ${CMAKE_TOOLCHAIN_FILE}")
    # 外部 toolchain 已设置编译器和 sysroot，但仍需设置头文件路径
endif()

# 始终引入平台配置模块（设置头文件路径）
include(cmake/Platform.cmake)

# 配置当前平台
configure_platform(${CROSS_COMPILE_MODE})

#############################
#    构建信息输出           #
#############################
message(STATUS "")
message(STATUS "=== Build Configuration ===")
message(STATUS "==================CMAKE==================")
message(STATUS "  Project version:    ${PROJECT_VERSION}")
message(STATUS "  Build mode:         ${CROSS_COMPILE_MODE}")
message(STATUS "  CMAKE_SYSROOT:      ${CMAKE_SYSROOT}")
message(STATUS "  C compiler:         ${CMAKE_C_COMPILER}")
message(STATUS "  C++ compiler:       ${CMAKE_CXX_COMPILER}")
message(STATUS "  C++ flags:          ${CMAKE_CXX_FLAGS}")

message(STATUS "  CMAKE_PREFIX_PATH:        ${CMAKE_PREFIX_PATH}")
message(STATUS "  CMAKE_INSTALL_PREFIX:     ${CMAKE_INSTALL_PREFIX}")
message(STATUS "  CMAKE_CURRENT_SOURCE_DIR: ${CMAKE_CURRENT_SOURCE_DIR}")
message(STATUS "===========================")
message(STATUS "")

#############################
#   STAGING_DIR 环境脚本    #
#############################
# 为需要 STAGING_DIR 的平台生成编译器包装脚本
if(PLATFORM_NEEDS_STAGING_DIR AND DEFINED STAGING_DIR)
    # 生成环境设置脚本
    file(WRITE ${CMAKE_BINARY_DIR}/staging_env.sh
"#!/bin/bash
# 编译环境变量设置脚本
# 使用方法: source staging_env.sh && make

export STAGING_DIR=\"${STAGING_DIR}\"
echo \"STAGING_DIR 已设置: \$STAGING_DIR\"
")

    # 创建编译器包装脚本（自动设置 STAGING_DIR）
    file(WRITE ${CMAKE_BINARY_DIR}/staging-gcc-wrapper
"#!/bin/bash
export STAGING_DIR=\"${STAGING_DIR}\"
exec \"${CMAKE_C_COMPILER}\" \"\$@\"
")
    file(WRITE ${CMAKE_BINARY_DIR}/staging-g++-wrapper
"#!/bin/bash
export STAGING_DIR=\"${STAGING_DIR}\"
exec \"${CMAKE_CXX_COMPILER}\" \"\$@\"
")

    execute_process(COMMAND chmod 755
        ${CMAKE_BINARY_DIR}/staging-gcc-wrapper
        ${CMAKE_BINARY_DIR}/staging-g++-wrapper)

    # 替换编译器为包装脚本
    set(CMAKE_C_COMPILER ${CMAKE_BINARY_DIR}/staging-gcc-wrapper CACHE FILEPATH "C compiler wrapper" FORCE)
    set(CMAKE_CXX_COMPILER ${CMAKE_BINARY_DIR}/staging-g++-wrapper CACHE FILEPATH "C++ compiler wrapper" FORCE)

    message(STATUS "编译器包装脚本已生成（自动设置 STAGING_DIR）")
endif()

#############################
#    源文件和库             #
#############################
# 项目头文件路径
include_directories(
    ${CMAKE_SOURCE_DIR}/inc
    ${CMAKE_SOURCE_DIR}/src/Utility
    ${CMAKE_SOURCE_DIR}/src/Utility/Log
    ${CMAKE_SOURCE_DIR}/src/Utility/Global
    ${CMAKE_SOURCE_DIR}/src/Utility/CJSON
    ${CMAKE_SOURCE_DIR}/src/Utility/nanopb
)

# 库搜索路径
if(DEFINED SYSROOT_DIR AND NOT SYSROOT_DIR STREQUAL "")
    link_directories(${SYSROOT_DIR}/usr/lib)
endif()

# 源文件收集
file(GLOB_RECURSE ALL_SOURCE_FILES
    "${CMAKE_SOURCE_DIR}/src/*.cpp"
    "${CMAKE_SOURCE_DIR}/src/*.c"
    "${CMAKE_SOURCE_DIR}/src/Utility/*.c"
    "${CMAKE_SOURCE_DIR}/src/Utility/*.cpp"
)
# yxipc 库代码/基准程序不进壳子目标 hiox2_test（自带 main 或将按 target 单列，
# 见学习路径 2026-12-01 定稿"库落 .cpp 时应单独立库 target"）
list(FILTER ALL_SOURCE_FILES EXCLUDE REGEX "src/yxipc/")

# 创建动态库
#add_library(hiox2 SHARED ${ALL_SOURCE_FILES})

# 创建执行文件
add_executable(hiox2_test main.cpp ${ALL_SOURCE_FILES})

message(STATUS "hiox2 configure done!")

#############################
#    iceoryx2-cxx 集成垫片  #
#############################
# M1 临时方案：直接引用 iceoryx2 构建树产物（不做整树 install，省磁盘）。
# 生产环境应改为：cmake --install iceoryx2构建树 --prefix <路径>，然后 find_package(iceoryx2-cxx)
# 0.11.0 升级（2026-12-24）：修复 #2214 门铃竞态（0.10.1）/ #2144 kill-服务报废窗口 /
# UserTrigger 官方化（FD 接口位素材）；适配 breaking = WaitSetBuilder 须经 Node 创建
set(IOX2_ROOT "/home/yx/Desktop/Tools/iceoryx2/iceoryx2-0.11.0" CACHE PATH "iceoryx2 root")
# 产物树按平台分目录（native 与交叉产物架构不同，不能混链）：
#   ubuntu/server（native x86_64） = target/ff/cc/build
#   imx9（aarch64 交叉）           = target/ff/cc-imx9/build（构建方法见
#                                    cmake/toolchains/imx9-iox2.cmake 头注释）
# Rust 产物子目录也不同：native 走 rust/native/，交叉走 rust/<triplet>/
if(CROSS_COMPILE_MODE STREQUAL "imx9")
    set(IOX2_BUILD "${IOX2_ROOT}/target/ff/cc-imx9/build")
    set(IOX2_RUST_OUT "rust/aarch64-unknown-linux-gnu/release")
else()
    set(IOX2_BUILD "${IOX2_ROOT}/target/ff/cc/build")
    set(IOX2_RUST_OUT "rust/native/release")
endif()

add_library(iox2_cxx INTERFACE)
# 两类生成表达式缺一不可（多平台安装的关键，2026-12-23 启用安装规则后固化）：
#   BUILD_INTERFACE  = 源码树/构建树绝对路径（Hiox2 自己编 demo/bench 用）
#   INSTALL_INTERFACE = 安装树内相对 prefix 的路径（使用方 find_package(yxipc) 用）
# 裸绝对路径会被原样写进安装的 Targets.cmake——安装树拷到别的机器/sysroot 即断。
target_include_directories(iox2_cxx INTERFACE
    $<BUILD_INTERFACE:${CMAKE_SOURCE_DIR}/src>       # 让 #include "yxipc/..." 生效（M4 起库代码住 src/yxipc/）
    $<BUILD_INTERFACE:${IOX2_ROOT}/iceoryx2-cxx/include>
    $<BUILD_INTERFACE:${IOX2_ROOT}/iceoryx2-bb/cxx/include>
    $<BUILD_INTERFACE:${IOX2_ROOT}/iceoryx2-bb/cxx/variation/optional-iox2-include>
    $<BUILD_INTERFACE:${IOX2_ROOT}/iceoryx2-bb/cxx/variation/expected-iox2-include>
    $<BUILD_INTERFACE:${IOX2_BUILD}/generated/iceoryx2-cxx/include>      # 生成的特性开关头文件
    $<BUILD_INTERFACE:${IOX2_BUILD}/${IOX2_RUST_OUT}/iceoryx2-ffi-c-cbindgen/include>  # cbindgen 生成的 C 绑定头
    $<INSTALL_INTERFACE:include>                     # 安装树：yxipc/ 与 iox2/ 全部平铺在 include/ 下
)
# 链接集 = C++ 绑定静态库 + Rust FFI 静态库 + 系统库（Linux，照抄 iceoryx2-c/CMakeLists.txt）
# 两个 .a 随安装树装到 lib/（见文件尾部安装规则）。⚠ 链接项必须用 $<INSTALL_PREFIX>
# 拼路径：CMake 导出时对 INSTALL_INTERFACE 的 include 路径自动加 _IMPORT_PREFIX，
# 但对裸相对路径的链接项不做处理（使用方会被 -l 化成 "-llib/xxx.a" 链接失败）；
# $<INSTALL_PREFIX> 在使用方加载 Targets.cmake 时展开为该包实际安装根 = 可移植。
target_link_libraries(iox2_cxx INTERFACE
    $<BUILD_INTERFACE:${IOX2_BUILD}/iceoryx2-cxx/libiceoryx2_cxx.a>
    $<BUILD_INTERFACE:${IOX2_BUILD}/${IOX2_RUST_OUT}/libiceoryx2_ffi_c.a>
    $<INSTALL_INTERFACE:$<INSTALL_PREFIX>/lib/libiceoryx2_cxx.a>
    $<INSTALL_INTERFACE:$<INSTALL_PREFIX>/lib/libiceoryx2_ffi_c.a>
    m pthread dl rt
)
# 缺产物早报人话（比链接期 "file format not recognized" 好排查）
if(NOT EXISTS "${IOX2_BUILD}/iceoryx2-cxx/libiceoryx2_cxx.a")
    message(FATAL_ERROR
        "iceoryx2 产物缺失: ${IOX2_BUILD}/iceoryx2-cxx/libiceoryx2_cxx.a\n"
        "当前平台 ${CROSS_COMPILE_MODE} 需要对应架构的 iceoryx2 构建产物；\n"
        "imx9 交叉构建方法见 cmake/toolchains/imx9-iox2.cmake 头注释。")
endif()

#############################
#    yxipc M1: Channel<T>   #
#############################
add_executable(channel_pub examples/channel_pub.cpp)
target_link_libraries(channel_pub iox2_cxx)
target_compile_features(channel_pub PRIVATE cxx_std_17)

add_executable(channel_sub examples/channel_sub.cpp)
target_link_libraries(channel_sub iox2_cxx)
target_compile_features(channel_sub PRIVATE cxx_std_17)

#############################
#    yxipc M1.5: Rpc        #
#############################
add_executable(rpc_server examples/rpc_server.cpp)
target_link_libraries(rpc_server iox2_cxx)
target_compile_features(rpc_server PRIVATE cxx_std_17)

add_executable(rpc_client examples/rpc_client.cpp)
target_link_libraries(rpc_client iox2_cxx)
target_compile_features(rpc_client PRIVATE cxx_std_17)

#############################
#    yxipc M2: Signal       #
#############################
add_executable(signal_notify examples/signal_notify.cpp)
target_link_libraries(signal_notify iox2_cxx)
target_compile_features(signal_notify PRIVATE cxx_std_17)

add_executable(signal_listen examples/signal_listen.cpp)
target_link_libraries(signal_listen iox2_cxx)
target_compile_features(signal_listen PRIVATE cxx_std_17)

#############################
#    yxipc M3: Blackboard   #
#############################
add_executable(blackboard_creator examples/blackboard_creator.cpp)
target_link_libraries(blackboard_creator iox2_cxx)
target_compile_features(blackboard_creator PRIVATE cxx_std_17)

add_executable(blackboard_opener examples/blackboard_opener.cpp)
target_link_libraries(blackboard_opener iox2_cxx)
target_compile_features(blackboard_opener PRIVATE cxx_std_17)

#############################
#    yxipc M4 阶段 0: K 键基准  #
#############################
# K 键（报文级键）黑板基准实验：数据决定黑板进 M4 的姿势。
# 分层约定（yx 拍板 2026-12-02）：实验/基准/自测住 src/yxipc/bench/，
# 只有未来封装的库代码住 src/yxipc/ 顶层
add_executable(bench_blackboard_kkey src/yxipc/bench/bench_blackboard_kkey.cpp)
target_link_libraries(bench_blackboard_kkey iox2_cxx)
target_compile_features(bench_blackboard_kkey PRIVATE cxx_std_17)
# 基准必须开优化：-O0 下二分查找/位提取全变形，延迟数据失真
target_compile_options(bench_blackboard_kkey PRIVATE -O2)

#############################
#  yxipc M4 阶段 2 件C: 写端接续  #
#############################
# 黑板写端接续（take_over）验收：优雅重启接续 + kill -9 边界文档化
add_executable(blackboard_takeover_smoke src/yxipc/bench/blackboard_takeover_smoke.cpp)
target_link_libraries(blackboard_takeover_smoke iox2_cxx)
target_compile_features(blackboard_takeover_smoke PRIVATE cxx_std_17)

#############################
#  yxipc M4 尾款件1: 高频流健康监控 #
#############################
# 写端心跳（时戳键）三态验收：活无告警 / 停刷触发 / 恢复日志
add_executable(blackboard_health_smoke src/yxipc/bench/blackboard_health_smoke.cpp)
target_link_libraries(blackboard_health_smoke iox2_cxx)
target_compile_features(blackboard_health_smoke PRIVATE cxx_std_17)

#############################
#    yxipc M4 阶段 1 件①: Tlv #
#############################
# TLV 读写工具单元冒烟（纯内存，无 iox2 依赖）
add_executable(tlv_selftest src/yxipc/bench/tlv_selftest.cpp)
target_link_libraries(tlv_selftest iox2_cxx)
target_compile_features(tlv_selftest PRIVATE cxx_std_17)

#############################
#  yxipc M4 阶段 1 件⑥: 转发 demo #
#############################
# 双进程转发器（数据面重入主用例）：每进程一个独立 cpp，方便清晰地看
add_executable(hub_fwd_source examples/hub_fwd_source.cpp)
target_link_libraries(hub_fwd_source iox2_cxx)
target_compile_features(hub_fwd_source PRIVATE cxx_std_17)

add_executable(hub_fwd_hub examples/hub_fwd_hub.cpp)
target_link_libraries(hub_fwd_hub iox2_cxx)
target_compile_features(hub_fwd_hub PRIVATE cxx_std_17)

#############################
#    yxipc M4 阶段 1 件②: Hub  #
#############################
# 聚合运行时冒烟：循环启停 + deadline miss 健康线（单进程无对端）
add_executable(hub_smoke src/yxipc/bench/hub_smoke.cpp)
target_link_libraries(hub_smoke iox2_cxx)
target_compile_features(hub_smoke PRIVATE cxx_std_17)

#############################
#  yxipc M4 阶段 2 件B: Discovery #
#############################
# 服务发现 demo（单进程）：list 全量/过滤 + find 命中/未命中
add_executable(discovery_list examples/discovery_list.cpp)
target_link_libraries(discovery_list iox2_cxx)
target_compile_features(discovery_list PRIVATE cxx_std_17)

#############################
#    安装路径配置           #
#############################
# 根据构建模式设置安装前缀（HBus 同款四分支设计，2026-12-23 随安装规则启用）：
# 用户 -DCMAKE_INSTALL_PREFIX 显式指定时优先用户值
if(CMAKE_INSTALL_PREFIX_INITIALIZED_TO_DEFAULT)
    # 用户未指定安装路径，按平台自动选择
    if(CROSS_COMPILE_MODE STREQUAL "remote")
        # Remote 模式：后台集成编译，安装到系统路径
        set(CMAKE_INSTALL_PREFIX "/usr" CACHE PATH "Install prefix" FORCE)
        message(STATUS "Install mode: Remote (system paths)")
    elseif(CROSS_COMPILE_MODE STREQUAL "server")
        # Server 模式：服务器编译，安装到系统路径
        set(CMAKE_INSTALL_PREFIX "/usr" CACHE PATH "Install prefix" FORCE)
        message(STATUS "Install mode: Server (system paths)")
    elseif(CROSS_COMPILE_MODE STREQUAL "ubuntu")
        # Ubuntu 本地开发：安装到 build 目录下的 install 子目录（不污染系统）
        set(CMAKE_INSTALL_PREFIX "${CMAKE_BINARY_DIR}/install" CACHE PATH "Install prefix" FORCE)
        message(STATUS "Install mode: Ubuntu (local build directory)")
    else()
        # SDK 交叉编译模式 (a53, nad, bcm, imx9)：直接装进 sysroot，
        # 目标板使用方编译时从 sysroot 找到头与库
        if(DEFINED SYSROOT_DIR AND NOT SYSROOT_DIR STREQUAL "")
            set(CMAKE_INSTALL_PREFIX "${SYSROOT_DIR}/usr" CACHE PATH "Install prefix" FORCE)
            message(STATUS "Install mode: SDK (sysroot at ${SYSROOT_DIR}/usr)")
        else()
            # 无 sysroot：安装到 build 目录（本地测试用）
            set(CMAKE_INSTALL_PREFIX "${CMAKE_BINARY_DIR}/install" CACHE PATH "Install prefix" FORCE)
            message(STATUS "Install mode: SDK (local build directory)")
        endif()
    endif()
else()
    # 用户已指定安装路径，保留用户设置
    message(STATUS "Install mode: User specified (${CMAKE_INSTALL_PREFIX})")
endif()

#############################
#    安装规则（多平台统一） #
#############################
# yxipc = header-only 门面，安装树自包含三件：门面头 + iceoryx2 依赖 + CMake package。
# 安装前缀按平台自动切换（本文件上方 Install Configuration 四分支）：
#   ubuntu → build 目录 install/；imx9 等交叉 → SDK sysroot/usr；remote/server → /usr；
#   用户 -DCMAKE_INSTALL_PREFIX 显式指定时优先用户值。
# build.sh 尾部 make install 自动走本节（run_install_if_present 探测 install 目标）；
# 使用方接入：find_package(yxipc REQUIRED) + target_link_libraries(app yxipc::iox2_cxx)
# （包名暂定 yxipc，阶段 4 打包时随交付名 oryx2ipc 一并迁移）。

# 1) yxipc 门面头（库本体）→ include/yxipc/*.hpp；bench/ 是实验与自测，不装
install(DIRECTORY src/yxipc/
    DESTINATION include/yxipc
    FILES_MATCHING PATTERN "*.hpp"
    PATTERN bench EXCLUDE
)

# 2) iceoryx2 依赖头：六个来源平铺进同一 include/iox2/（文件路径互不重叠，已核对）——
#    cxx 绑定头 + bb 头 + 生成的特性开关 + cbindgen C 头 + optional/expected 变体
install(DIRECTORY
    ${IOX2_ROOT}/iceoryx2-cxx/include/iox2
    ${IOX2_ROOT}/iceoryx2-bb/cxx/include/iox2
    ${IOX2_BUILD}/generated/iceoryx2-cxx/include/iox2
    ${IOX2_BUILD}/${IOX2_RUST_OUT}/iceoryx2-ffi-c-cbindgen/include/iox2
    ${IOX2_ROOT}/iceoryx2-bb/cxx/variation/optional-iox2-include/iox2
    ${IOX2_ROOT}/iceoryx2-bb/cxx/variation/expected-iox2-include/iox2
    DESTINATION include
)

# 3) iceoryx2 静态库 → lib/（iox2_cxx 的 INSTALL_INTERFACE 引用的就是这两个相对路径）
install(FILES
    ${IOX2_BUILD}/iceoryx2-cxx/libiceoryx2_cxx.a
    ${IOX2_BUILD}/${IOX2_RUST_OUT}/libiceoryx2_ffi_c.a
    DESTINATION lib
)

# 4) CMake package：find_package(yxipc) → 导出 target yxipc::iox2_cxx
install(TARGETS iox2_cxx EXPORT yxipcTargets)
install(EXPORT yxipcTargets
    FILE yxipcTargets.cmake
    NAMESPACE yxipc::
    DESTINATION lib/cmake/yxipc
)
include(CMakePackageConfigHelpers)
write_basic_package_version_file(
    "${CMAKE_CURRENT_BINARY_DIR}/yxipcConfigVersion.cmake"
    VERSION ${PROJECT_VERSION}
    COMPATIBILITY SameMajorVersion
)
file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/yxipcConfig.cmake" "
include(\"\${CMAKE_CURRENT_LIST_DIR}/yxipcTargets.cmake\")
")
install(FILES
    "${CMAKE_CURRENT_BINARY_DIR}/yxipcConfig.cmake"
    "${CMAKE_CURRENT_BINARY_DIR}/yxipcConfigVersion.cmake"
    DESTINATION lib/cmake/yxipc
)
