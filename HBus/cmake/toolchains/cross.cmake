# cmake/toolchains/cross.cmake
# 统一交叉编译 toolchain 文件
#
# 用法:
#   cmake -DCMAKE_TOOLCHAIN_FILE=cmake/toolchains/cross.cmake \
#         -DCROSS_COMPILE_MODE=<platform> -DSDK_PATH=/path/to/sdk ..
#
# 此文件在 project() 之前执行，满足 NAD 等平台需提前设置编译器的要求。

cmake_minimum_required(VERSION 3.14)

# ---- 确保关键变量在 try_compile 期间也可用 ----
# try_compile 创建独立 CMake 进程，不会继承 -DCROSS_COMPILE_MODE= / -DSDK_PATH=
# 因此将它们导出为环境变量，使子进程可以继承
if(NOT DEFINED CROSS_COMPILE_MODE AND NOT DEFINED ENV{CROSS_COMPILE_MODE})
    message(FATAL_ERROR "CROSS_COMPILE_MODE not set. Pass -DCROSS_COMPILE_MODE=<platform>")
endif()
if(NOT DEFINED CROSS_COMPILE_MODE)
    set(CROSS_COMPILE_MODE $ENV{CROSS_COMPILE_MODE})
endif()

if(NOT DEFINED SDK_PATH AND NOT DEFINED ENV{SDK_PATH})
    message(FATAL_ERROR "SDK_PATH not set. Pass -DSDK_PATH=/path/to/sdk")
endif()
if(NOT DEFINED SDK_PATH)
    set(SDK_PATH $ENV{SDK_PATH})
endif()

# 导出到环境变量，供 try_compile 子进程使用
set(ENV{CROSS_COMPILE_MODE} ${CROSS_COMPILE_MODE})
set(ENV{SDK_PATH} ${SDK_PATH})

# ---- 加载平台数据 ----
include(${CMAKE_CURRENT_LIST_DIR}/../platforms.cmake)
register_platform(${CROSS_COMPILE_MODE})

# ---- 系统信息 ----
set(CMAKE_SYSTEM_NAME Linux)
set(CMAKE_SYSTEM_PROCESSOR ${PLATFORM_ARCH})

# ---- Sysroot ----
set(CMAKE_SYSROOT ${SDK_PATH}/${PLATFORM_SYSROOT_REL})
set(SYSROOT_DIR ${CMAKE_SYSROOT})

# ---- 编译器 (在 project() 之前设置) ----
# 优先使用环境变量 CC/CXX（由 build.sh source environment-setup-* 脚本设置）
# 未设置时使用 platforms.cmake 中的默认配置
if(NOT DEFINED ENV{CC} OR "$ENV{CC}" STREQUAL "")
    set(CMAKE_C_COMPILER   ${SDK_PATH}/${PLATFORM_TOOLCHAIN_BIN_REL}/${PLATFORM_TOOLCHAIN_PREFIX}-gcc)
else()
    separate_arguments(_CC_ARGS UNIX_COMMAND "$ENV{CC}")
    list(GET _CC_ARGS 0 CMAKE_C_COMPILER)
    message(STATUS "Using CC from environment: ${CMAKE_C_COMPILER}")
endif()

if(NOT DEFINED ENV{CXX} OR "$ENV{CXX}" STREQUAL "")
    set(CMAKE_CXX_COMPILER ${SDK_PATH}/${PLATFORM_TOOLCHAIN_BIN_REL}/${PLATFORM_TOOLCHAIN_PREFIX}-g++)
else()
    separate_arguments(_CXX_ARGS UNIX_COMMAND "$ENV{CXX}")
    list(GET _CXX_ARGS 0 CMAKE_CXX_COMPILER)
    message(STATUS "Using CXX from environment: ${CMAKE_CXX_COMPILER}")
endif()

# ---- STAGING_DIR (NAD 等平台需要) ----
if(PLATFORM_NEEDS_STAGING_DIR)
    set(STAGING_DIR ${CMAKE_SYSROOT})
    set(ENV{STAGING_DIR} ${STAGING_DIR})
    set(PLATFORM_NEEDS_STAGING_DIR TRUE CACHE INTERNAL "Platform needs STAGING_DIR env var")
endif()

# 标记 CROSS_COMPILE_MODE 已由 toolchain 定义，避免 Platform.cmake 重复 add_compile_definitions
set(CROSS_COMPILE_MODE_DEFINED TRUE CACHE INTERNAL "")

# ---- 编译选项 ----
# 优先使用环境变量 CFLAGS/CXXFLAGS（由 build.sh source environment-setup-* 脚本设置）
# 未设置时使用 platforms.cmake 中的默认配置
if(DEFINED ENV{CFLAGS} AND NOT "$ENV{CFLAGS}" STREQUAL "")
    set(CMAKE_C_FLAGS "$ENV{CFLAGS} -fPIC -g" CACHE STRING "" FORCE)
else()
    set(CMAKE_C_FLAGS "${PLATFORM_EXTRA_C_FLAGS} -fPIC -g" CACHE STRING "" FORCE)
endif()

if(DEFINED ENV{CXXFLAGS} AND NOT "$ENV{CXXFLAGS}" STREQUAL "")
    set(CMAKE_CXX_FLAGS "$ENV{CXXFLAGS} -fPIC -g -pthread -std=c++17 -fpermissive -Wno-error=format-security" CACHE STRING "" FORCE)
else()
    set(CMAKE_CXX_FLAGS "${PLATFORM_EXTRA_C_FLAGS} -fPIC -g -pthread -std=c++17 -fpermissive -Wno-error=format-security" CACHE STRING "" FORCE)
endif()

# ---- 预定义宏 ----
add_compile_definitions(CROSS_COMPILE_MODE=${PLATFORM_MODE_INT})
add_compile_definitions(HSBUS_DBUS_SOCKET="${PLATFORM_DBUS_SOCKET}")

# ---- 头文件 & 库路径 ----
include_directories(
    ${CMAKE_SYSROOT}/usr/include/
    ${CMAKE_SYSROOT}/usr/include/glib-2.0/
    ${CMAKE_SYSROOT}/usr/include/gio-unix-2.0/
    ${CMAKE_SYSROOT}/usr/lib/glib-2.0/include/
)
link_directories(${CMAKE_SYSROOT}/usr/lib)

message(STATUS "Cross Toolchain configured for ${CROSS_COMPILE_MODE}:")
message(STATUS "  SDK Path:   ${SDK_PATH}")
message(STATUS "  Sysroot:    ${CMAKE_SYSROOT}")
message(STATUS "  C compiler: ${CMAKE_C_COMPILER}")
