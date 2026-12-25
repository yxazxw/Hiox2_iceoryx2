cmake_minimum_required(VERSION 3.14)
project(Client_demo)

# ===== 构建选项 =====
set(CROSS_COMPILE_MODE "ubuntu" CACHE STRING "Set the cross compile mode (ubuntu, a53, nad, remote, imx9)")

option(USE_VALGRIND_BUILD "Enable Valgrind-friendly build flags (adds -O0 -fno-omit-frame-pointer)" OFF)
if(USE_VALGRIND_BUILD)
    message(STATUS "Valgrind-friendly build enabled: adding -O0 -fno-omit-frame-pointer to compiler flags")
    set(VALGRIND_EXTRA_FLAGS " -O0 -fno-omit-frame-pointer")
else()
    set(VALGRIND_EXTRA_FLAGS "")
endif()

option(GDBUS_TEST_COMPILE "Enable GDBUS_TEST_COMPILE" OFF)
if(GDBUS_TEST_COMPILE)
    add_definitions(-DGDBUS_TEST=1)
    message(STATUS "GDBUS_TEST enabled")
endif()

# ===== 智能查找 hbus 库 =====
# 根据构建模式自动设置 hbus_DIR
if(CROSS_COMPILE_MODE STREQUAL "ubuntu")
    # Ubuntu 本地开发：使用相对路径查找主项目的安装目录
    # 注意：支持两种构建目录名（build_ubuntu_linux 和 build_ubuntu）
    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/../../build_ubuntu_linux/install/lib/cmake/hbus")
        set(hbus_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../../build_ubuntu_linux/install/lib/cmake/hbus"
            CACHE PATH "Path to hbusConfig.cmake")
    elseif(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/../../build_ubuntu/install/lib/cmake/hbus")
        set(hbus_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../../build_ubuntu/install/lib/cmake/hbus"
            CACHE PATH "Path to hbusConfig.cmake")
    else()
        message(FATAL_ERROR "hbus not found. Please build and install HBus first:\n"
                "  cd ../../ && ./build.sh ubuntu")
    endif()
    message(STATUS "Looking for hbus in local build: ${hbus_DIR}")

elseif(CROSS_COMPILE_MODE STREQUAL "a53" OR CROSS_COMPILE_MODE STREQUAL "remote")
    # A53/Remote：从 sysroot 查找
    if(NOT DEFINED SYSROOT_DIR OR SYSROOT_DIR STREQUAL "")
        set(SYSROOT_DIR "/home/yx/SDK/E541/sysroots/cortexa53-crypto-fsl-linux")
        message(STATUS "SYSROOT_DIR not set, using default: ${SYSROOT_DIR}")
    else()
        message(STATUS "SYSROOT_DIR is set to: ${SYSROOT_DIR}")
    endif()
    set(hbus_DIR "${SYSROOT_DIR}/usr/lib/cmake/hbus" CACHE PATH "Path to hbusConfig.cmake")
    message(STATUS "Looking for hbus in sysroot: ${hbus_DIR}")

elseif(CROSS_COMPILE_MODE STREQUAL "nad")
    if(NOT DEFINED SYSROOT_DIR OR SYSROOT_DIR STREQUAL "")
        set(SYSROOT_DIR "/home/yx/SDK/ag35/sourceSDK/ql-ol-extsdk-ag35cetdar01a05m4g_ocpu/ql-sysroots")
        message(STATUS "SYSROOT_DIR not set, using default: ${SYSROOT_DIR}")
    else()
        message(STATUS "SYSROOT_DIR is set to: ${SYSROOT_DIR}")
    endif()
    set(hbus_DIR "${SYSROOT_DIR}/usr/lib/cmake/hbus" CACHE PATH "Path to hbusConfig.cmake")
    message(STATUS "Looking for hbus in NAD sysroot: ${hbus_DIR}")

elseif(CROSS_COMPILE_MODE STREQUAL "imx9")
    if(NOT DEFINED SYSROOT_DIR OR SYSROOT_DIR STREQUAL "")
        set(SYSROOT_DIR "/home/yx/SDK/imx9/sysroots/armv8a-poky-linux")
        message(STATUS "SYSROOT_DIR not set, using default: ${SYSROOT_DIR}")
    else()
        message(STATUS "SYSROOT_DIR is set to: ${SYSROOT_DIR}")
    endif()
    set(hbus_DIR "${SYSROOT_DIR}/usr/lib/cmake/hbus" CACHE PATH "Path to hbusConfig.cmake")
    message(STATUS "Looking for hbus in imx9 sysroot: ${hbus_DIR}")

else()
    message(STATUS "Looking for hbus in system paths")
endif()

# 查找 hbus 包
find_package(hbus 3.4 CONFIG REQUIRED)
message(STATUS "Found hbus at: ${hbus_DIR}")

# ===== 平台特定配置 =====
set(CMAKE_SYSROOT ${SYSROOT_DIR})

############### ubuntu ##################
if(CROSS_COMPILE_MODE STREQUAL "ubuntu")
    message(STATUS "Ubuntu build mode")
    set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -fPIC -g -pthread -std=c++17 -fpermissive -Wno-error=format-security${VALGRIND_EXTRA_FLAGS}")

    # GLib 依赖（Ubuntu 系统路径）
    include_directories(/usr/include/)
    include_directories(/usr/include/glib-2.0/)
    include_directories(/usr/include/glib-2.0/glib/)
    include_directories(/usr/lib/x86_64-linux-gnu/glib-2.0/include/)
    include_directories(/usr/include/gio-unix-2.0/)
    include_directories(/usr/include/openssl/)

    link_directories("/usr/lib/x86_64-linux-gnu")

############### A53 ##################
elseif(CROSS_COMPILE_MODE STREQUAL "a53")
    message(STATUS "A53 cross compilation mode")
    set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -fPIC -g -pthread -std=c++17 -fpermissive -Wno-error=format-security${VALGRIND_EXTRA_FLAGS}")

    # GLib 从 sysroot
    include_directories(${SYSROOT_DIR}/usr/include/)
    include_directories(${SYSROOT_DIR}/usr/include/glib-2.0/)
    include_directories(${SYSROOT_DIR}/usr/include/gio-unix-2.0/)
    include_directories(${SYSROOT_DIR}/usr/lib/glib-2.0/include/)

    link_directories(${SYSROOT_DIR}/usr/lib)

    add_definitions(-DCROSS_COMPILE_MODE=1)
    add_definitions(-DHSBUS_DBUS_SOCKET="unix:path=/var/run/dbus/user_bus_socket")

############### NAD ##################
elseif(CROSS_COMPILE_MODE STREQUAL "nad")
    message(STATUS "NAD cross compilation mode")

    # NAD toolchain 设置
    set(CMAKE_SYSTEM_NAME Linux)
    set(CMAKE_SYSTEM_PROCESSOR arm)

    set(QL_TOOLCHAIN_DIR /home/yx/SDK/ag35New/ql-ag35-1806e-gcc-13.3.0-glibc-v1-toolchain/bin/)
    set(CMAKE_C_COMPILER ${QL_TOOLCHAIN_DIR}/arm-openwrt-linux-gnueabi-gcc)
    set(CMAKE_CXX_COMPILER ${QL_TOOLCHAIN_DIR}/arm-openwrt-linux-gnueabi-g++)

    set(CMAKE_C_FLAGS "-march=armv7-a -marm -mfpu=neon -mfloat-abi=hard ${VALGRIND_EXTRA_FLAGS}")
    set(CMAKE_CXX_FLAGS "-march=armv7-a -marm -mfpu=neon -mfloat-abi=hard -fPIC -g -pthread -std=c++17 -fpermissive -Wno-error=format-security${VALGRIND_EXTRA_FLAGS}")

    include_directories(${SYSROOT_DIR}/usr/include/)
    include_directories(${SYSROOT_DIR}/usr/include/glib-2.0/)
    include_directories(${SYSROOT_DIR}/usr/include/gio-unix-2.0/)
    include_directories(${SYSROOT_DIR}/usr/lib/glib-2.0/include/)

    link_directories(${SYSROOT_DIR}/lib)
    link_directories(${SYSROOT_DIR}/usr/lib)

    add_definitions(-DCROSS_COMPILE_MODE=2)
    add_definitions(-DHSBUS_DBUS_SOCKET="unix:path=/var/run/dbus/session_bus_socket")

############## remote #################
elseif(CROSS_COMPILE_MODE STREQUAL "remote")
    message(STATUS "Remote cross compilation mode")
    set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -fPIC -g -pthread -std=c++17 -fpermissive -Wno-error=format-security${VALGRIND_EXTRA_FLAGS}")

    include_directories(${SYSROOT_DIR}/usr/include/)
    include_directories(${SYSROOT_DIR}/usr/include/glib-2.0/)
    include_directories(${SYSROOT_DIR}/usr/include/gio-unix-2.0/)
    include_directories(${SYSROOT_DIR}/usr/lib/glib-2.0/include/)

    link_directories(${SYSROOT_DIR}/usr/lib)

    add_definitions(-DCROSS_COMPILE_MODE=1)
    add_definitions(-DHSBUS_DBUS_SOCKET="unix:path=/var/run/dbus/user_bus_socket")

############## imx9 #################
elseif(CROSS_COMPILE_MODE STREQUAL "imx9")
    message(STATUS "IMX9 cross compilation mode")
    set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -fPIC -g -pthread -std=c++17 -fpermissive -Wno-error=format-security${VALGRIND_EXTRA_FLAGS}")

    include_directories(${SYSROOT_DIR}/usr/include/)
    include_directories(${SYSROOT_DIR}/usr/include/glib-2.0/)
    include_directories(${SYSROOT_DIR}/usr/include/gio-unix-2.0/)
    include_directories(${SYSROOT_DIR}/usr/lib/glib-2.0/include/)

    link_directories(${SYSROOT_DIR}/usr/lib)

    add_definitions(-DCROSS_COMPILE_MODE=4)
    add_definitions(-DHSBUS_DBUS_SOCKET="unix:path=/var/run/dbus/session_bus_socket")

else()
    message(STATUS "No specific cross compilation mode")
endif()

# ===== 构建信息 =====
message(STATUS "")
message(STATUS "=== Build Configuration ===")
message(STATUS "  Build mode:         ${CROSS_COMPILE_MODE}")
message(STATUS "  CMAKE_SYSROOT:      ${CMAKE_SYSROOT}")
message(STATUS "  C compiler:         ${CMAKE_C_COMPILER}")
message(STATUS "  C++ compiler:       ${CMAKE_CXX_COMPILER}")
message(STATUS "  C++ flags:          ${CMAKE_CXX_FLAGS}")
message(STATUS "  hbus location:      ${hbus_DIR}")
message(STATUS "===========================")
message(STATUS "")

# ===== 源文件和可执行文件 =====
include_directories(./inc)

file(GLOB SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/src/*")
aux_source_directory("${CMAKE_CURRENT_SOURCE_DIR}/src/" SRC_SERVER_LIST)

add_executable(Client_demo main.cpp ${SRC_SERVER_LIST})

# ===== 链接库（使用 find_package 找到的 hbus::hbus）=====
target_link_libraries(Client_demo
    pthread
    hbus::hbus         # IMPORTED target，自动包含头文件和库路径
    dl
    resolv
    glib-2.0
    gio-2.0
    gobject-2.0
)

message(STATUS "Client_demo configured successfully!")


