cmake_minimum_required(VERSION 3.14)

#############################
#    交叉编译模式设置       #
#############################
# 交叉编译模式（默认 remote）
# 编译器和 sysroot 由 toolchain 文件 (cmake/toolchains/cross.cmake) 设置
set(CROSS_COMPILE_MODE "remote" CACHE STRING "Build mode: ubuntu, a53, nad, bcm, remote, server")

project(hbus VERSION 3.04 LANGUAGES C CXX)

#############################
#    公共配置               #
#############################
# 测试编译选项
option(GDBUS_TEST_COMPILE "Enable GDBUS_TEST_COMPILE" OFF)
if(GDBUS_TEST_COMPILE)
    add_compile_definitions(GDBUS_TEST=1)
    message(STATUS "GDBUS_TEST enabled")
endif()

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
message(STATUS "  Project version:    ${PROJECT_VERSION}")
message(STATUS "  Build mode:         ${CROSS_COMPILE_MODE}")
message(STATUS "  CMAKE_SYSROOT:      ${CMAKE_SYSROOT}")
message(STATUS "  C compiler:         ${CMAKE_C_COMPILER}")
message(STATUS "  C++ compiler:       ${CMAKE_CXX_COMPILER}")
message(STATUS "  C++ flags:          ${CMAKE_CXX_FLAGS}")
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
    ${CMAKE_SOURCE_DIR}/GDBus
    ${CMAKE_SOURCE_DIR}/GDBus/Generate_gcode
)

# 库搜索路径
if(DEFINED SYSROOT_DIR AND NOT SYSROOT_DIR STREQUAL "")
    link_directories(${SYSROOT_DIR}/usr/lib)
endif()

# 源文件收集
file(GLOB ALL_SOURCE_FILES
    "${CMAKE_SOURCE_DIR}/GDBus/*.cpp"
    "${CMAKE_SOURCE_DIR}/GDBus/Generate_gcode/*.c"
)

# 收集 cpp 文件（排除测试文件）
file(GLOB GDBUS_CPP_FILES "${CMAKE_SOURCE_DIR}/GDBus/Generate_gcode/*.cpp")
list(FILTER GDBUS_CPP_FILES EXCLUDE REGEX ".*test.*")
list(APPEND ALL_SOURCE_FILES ${GDBUS_CPP_FILES})

# 创建动态库
add_library(hbus SHARED ${ALL_SOURCE_FILES})

# 链接依赖
target_link_libraries(hbus glib-2.0 gio-2.0 gobject-2.0)

# 绑定头文件路径到目标上（现代 CMake 方式）
target_include_directories(hbus PUBLIC
    $<BUILD_INTERFACE:${CMAKE_SOURCE_DIR}/inc>
    $<BUILD_INTERFACE:${CMAKE_SOURCE_DIR}/GDBus>
    $<BUILD_INTERFACE:${CMAKE_SOURCE_DIR}/GDBus/Generate_gcode>
    $<INSTALL_INTERFACE:include>  # 告诉使用者，安装后的头文件在 include 目录
)

# 需要对外发布的头文件
set(HEADERS
    ${PROJECT_SOURCE_DIR}/GDBus/dbusinterface.h
)

#############################
#    安装路径配置           #
#############################
# 根据构建模式设置安装前缀
# 如果用户已通过 -DCMAKE_INSTALL_PREFIX 指定，则优先使用用户设置
if(CMAKE_INSTALL_PREFIX_INITIALIZED_TO_DEFAULT)
    # 用户未指定安装路径，使用默认规则
    if(CROSS_COMPILE_MODE STREQUAL "remote")
        # Remote 模式：后台集成编译，安装到系统路径
        set(CMAKE_INSTALL_PREFIX "/usr" CACHE PATH "Install prefix" FORCE)
        message(STATUS "Install mode: Remote (system paths)")

    elseif(CROSS_COMPILE_MODE STREQUAL "server")
        # Server 模式：服务器编译，安装到系统路径
        set(CMAKE_INSTALL_PREFIX "/usr" CACHE PATH "Install prefix" FORCE)
        message(STATUS "Install mode: Server (system paths)")

    elseif(CROSS_COMPILE_MODE STREQUAL "ubuntu")
        # Ubuntu 本地开发：安装到 build 目录下的 install 子目录
        set(CMAKE_INSTALL_PREFIX "${CMAKE_BINARY_DIR}/install" CACHE PATH "Install prefix" FORCE)
        message(STATUS "Install mode: Ubuntu (local build directory)")

    else()
        # SDK 交叉编译模式 (a53, nad, bcm, imx9)
        if(DEFINED SYSROOT_DIR AND NOT SYSROOT_DIR STREQUAL "")
            # 有 sysroot：直接安装到 sysroot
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

message(STATUS "")
message(STATUS "=== Install Configuration ===")
message(STATUS "  Install prefix:     ${CMAKE_INSTALL_PREFIX}")
message(STATUS "  Library dest:       ${CMAKE_INSTALL_PREFIX}/lib")
message(STATUS "  Include dest:       ${CMAKE_INSTALL_PREFIX}/include")
message(STATUS "  CMake config dest:  ${CMAKE_INSTALL_PREFIX}/lib/cmake/hbus")
message(STATUS "==============================")
message(STATUS "")

#############################
#    目标属性设置           #
#############################
set_target_properties(hbus PROPERTIES
    PUBLIC_HEADER "${HEADERS}"
    VERSION ${PROJECT_VERSION}
    SOVERSION ${PROJECT_VERSION_MAJOR}
)

#############################
#    安装规则（统一）       #
#############################
set(FILE_PERMISSIONS
    OWNER_READ OWNER_WRITE OWNER_EXECUTE
    GROUP_READ GROUP_EXECUTE
    WORLD_READ WORLD_EXECUTE
)

# 统一的安装规则：一条命令安装库 + 头文件，归入 EXPORT 导出集
install(TARGETS hbus
    EXPORT hbusTargets
    LIBRARY DESTINATION lib
    PERMISSIONS ${FILE_PERMISSIONS}
    PUBLIC_HEADER DESTINATION include
)

# 安装导出集（供 find_package 使用）
install(EXPORT hbusTargets
    FILE hbusTargets.cmake
    NAMESPACE hbus::
    DESTINATION lib/cmake/hbus
)

# 生成版本文件
include(CMakePackageConfigHelpers)
write_basic_package_version_file(
    "${CMAKE_CURRENT_BINARY_DIR}/hbusConfigVersion.cmake"
    VERSION ${PROJECT_VERSION}
    COMPATIBILITY SameMajorVersion
)

# 生成 Config 入口文件
file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/hbusConfig.cmake" "
include(\"\${CMAKE_CURRENT_LIST_DIR}/hbusTargets.cmake\")
")

# 安装 CMake 配置文件
install(FILES
    "${CMAKE_CURRENT_BINARY_DIR}/hbusConfig.cmake"
    "${CMAKE_CURRENT_BINARY_DIR}/hbusConfigVersion.cmake"
    DESTINATION lib/cmake/hbus
)

# 为了兼容 hbus_autogen 测试工具，额外复制到 release 目录
add_custom_command(TARGET hbus POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_BINARY_DIR}/release/"
    COMMAND ${CMAKE_COMMAND} -E copy $<TARGET_FILE:hbus> "${CMAKE_BINARY_DIR}/release/"
    COMMAND ${CMAKE_COMMAND} -E copy "${CMAKE_SOURCE_DIR}/GDBus/dbusinterface.h" "${CMAKE_BINARY_DIR}/release/"
    COMMENT "Copying to release directory for hbus_autogen tool compatibility"
)

message(STATUS "hbus configure done!")
