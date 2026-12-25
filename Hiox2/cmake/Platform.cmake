# Platform.cmake - 平台配置提取
# 减少重复代码，统一管理平台特定配置
#
# 注意：使用宏（macro）而不是函数（function），
#       因为需要直接修改父作用域中的变量（如 CMAKE_CXX_FLAGS）

#############################
#    公共编译选项           #
#############################
set(COMMON_CXX_FLAGS "-fPIC -g -pthread -std=c++17 -fpermissive -Wno-error=format-security")

#############################
#    公共头文件路径         #
#############################
macro(add_platform_include_dirs SYSROOT)
    include_directories(
        ${SYSROOT}/usr/include/
        ${SYSROOT}/usr/include/glib-2.0/
        ${SYSROOT}/usr/include/gio-unix-2.0/
        ${SYSROOT}/usr/lib/glib-2.0/include/
    )
endmacro()

#############################
#    Ubuntu 平台配置        #
#############################
macro(setup_ubuntu_platform)
    message(STATUS "Ubuntu 平台配置")

    set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} ${COMMON_CXX_FLAGS}")

    include_directories(
        /usr/include/
        /usr/include/glib-2.0/
        /usr/include/glib-2.0/glib/
        /usr/lib/x86_64-linux-gnu/glib-2.0/include/
        /usr/include/gio-unix-2.0/
        /usr/include/openssl/
    )

    # Ubuntu 使用系统库路径
    link_directories(/usr/lib/x86_64-linux-gnu)
endmacro()

#############################
#    平台配置入口宏         #
#############################
macro(configure_platform MODE)
    include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/platforms.cmake)
    register_platform(${MODE})

    if(${MODE} STREQUAL "ubuntu")
        setup_ubuntu_platform()
    else()
        # 交叉编译平台: 由 toolchain 文件(cross.cmake)设置编译器/sysroot/宏
        # 或由 build.sh 传入 SYSROOT_DIR。这里只补充头文件路径。
        if(NOT DEFINED SYSROOT_DIR OR SYSROOT_DIR STREQUAL "")
            message(FATAL_ERROR "SYSROOT_DIR must be set for ${MODE} mode.\n"
                "Use: cmake -DCMAKE_TOOLCHAIN_FILE=cmake/toolchains/cross.cmake "
                "-DCROSS_COMPILE_MODE=${MODE} -DSDK_PATH=/path/to/sdk ..")
        endif()

        message(STATUS "${MODE} 平台配置, SYSROOT: ${SYSROOT_DIR}")

        # 仅在未使用 toolchain 文件时追加公共编译选项
        # （cross.cmake 已设置完整 CXX_FLAGS，避免重复）
        if(NOT DEFINED CMAKE_TOOLCHAIN_FILE)
            set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} ${COMMON_CXX_FLAGS}")
        endif()

        # CROSS_COMPILE_MODE 宏可能已由 toolchain 定义，这里做 fallback
        if(NOT DEFINED CROSS_COMPILE_MODE_DEFINED)
            add_compile_definitions(CROSS_COMPILE_MODE=${PLATFORM_MODE_INT})
            add_compile_definitions(HSBUS_DBUS_SOCKET="${PLATFORM_DBUS_SOCKET}")
        endif()

        add_platform_include_dirs(${SYSROOT_DIR})

        # Remote 模式额外 libc 头文件路径
        if(${MODE} STREQUAL "remote")
            include_directories(
                ${SYSROOT_DIR}/libc/usr/include/glib-2.0
                ${SYSROOT_DIR}/libc/usr/lib/glib-2.0/include
            )
        endif()
    endif()
endmacro()
