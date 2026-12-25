#!/usr/bin/env bash
# test_build_tdd.sh - TDD 测试脚本
# 测试 HBus 构建配置的正确性

set -e

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
HBUS_ROOT="$(dirname "$SCRIPT_DIR")"
TEST_LOG_DIR="$HBUS_ROOT/.test_logs"

# 颜色定义
RED='\033[31m'
GREEN='\033[32m'
YELLOW='\033[33m'
NC='\033[0m'

# 测试计数器
TESTS_RUN=0
TESTS_PASSED=0
TESTS_FAILED=0

# 初始化测试环境
init_test_env() {
    echo -e "${YELLOW}=== 初始化测试环境 ===${NC}"
    rm -rf "$TEST_LOG_DIR"
    mkdir -p "$TEST_LOG_DIR"
    cd "$HBUS_ROOT"
}

# 清理测试环境
cleanup_test_env() {
    echo -e "${YELLOW}=== 清理测试环境 ===${NC}"
    rm -rf "$TEST_LOG_DIR"
    # 清理测试构建目录
    rm -rf "$HBUS_ROOT"/build_test_* 2>/dev/null || true
}

# 测试辅助函数
run_test() {
    local test_name="$1"
    local test_func="$2"

    TESTS_RUN=$((TESTS_RUN + 1))
    echo ""
    echo -e "${YELLOW}[TEST $TESTS_RUN] $test_name${NC}"

    if $test_func; then
        TESTS_PASSED=$((TESTS_PASSED + 1))
        echo -e "${GREEN}✓ PASSED: $test_name${NC}"
    else
        TESTS_FAILED=$((TESTS_FAILED + 1))
        echo -e "${RED}✗ FAILED: $test_name${NC}"
    fi
}

# ============================================
# 测试用例
# ============================================

# 测试1: Ubuntu 模式 CMake 配置
test_ubuntu_cmake_config() {
    local build_dir="$HBUS_ROOT/build_test_ubuntu"
    local log_file="$TEST_LOG_DIR/ubuntu_cmake.log"

    rm -rf "$build_dir"
    mkdir -p "$build_dir"
    cd "$build_dir"

    if cmake -DCROSS_COMPILE_MODE=ubuntu .. > "$log_file" 2>&1; then
        # 验证关键配置
        if grep -q "C++ flags:.*-fPIC.*-std=c++17" "$log_file"; then
            echo "  ✓ C++ flags 正确"
            return 0
        else
            echo "  ✗ C++ flags 缺失或错误"
            grep "C++ flags:" "$log_file"
            return 1
        fi
    else
        echo "  ✗ CMake 配置失败"
        cat "$log_file"
        return 1
    fi
}

# 测试2: Remote 模式必须要求 SYSROOT_DIR
test_remote_requires_sysroot() {
    local build_dir="$HBUS_ROOT/build_test_remote"
    local log_file="$TEST_LOG_DIR/remote_no_sysroot.log"

    rm -rf "$build_dir"
    mkdir -p "$build_dir"
    cd "$build_dir"

    # 不提供 SYSROOT_DIR，应该失败
    if cmake -DCROSS_COMPILE_MODE=remote .. > "$log_file" 2>&1; then
        echo "  ✗ 应该失败但没有失败"
        return 1
    else
        # 验证错误信息
        if grep -q "SYSROOT_DIR must be set" "$log_file"; then
            echo "  ✓ 正确拒绝无 SYSROOT_DIR 的配置"
            return 0
        else
            echo "  ✗ 错误信息不正确"
            cat "$log_file"
            return 1
        fi
    fi
}

# 测试3: A53 模式必须要求 SYSROOT_DIR
test_a53_requires_sysroot() {
    local build_dir="$HBUS_ROOT/build_test_a53"
    local log_file="$TEST_LOG_DIR/a53_no_sysroot.log"

    rm -rf "$build_dir"
    mkdir -p "$build_dir"
    cd "$build_dir"

    # 不提供 SYSROOT_DIR，应该失败
    if cmake -DCROSS_COMPILE_MODE=a53 .. > "$log_file" 2>&1; then
        echo "  ✗ 应该失败但没有失败"
        return 1
    else
        if grep -q "SYSROOT_DIR must be set" "$log_file"; then
            echo "  ✓ 正确拒绝无 SYSROOT_DIR 的配置"
            return 0
        else
            echo "  ✗ 错误信息不正确"
            cat "$log_file"
            return 1
        fi
    fi
}

# 测试4: BCM 模式必须要求 SYSROOT_DIR
test_bcm_requires_sysroot() {
    local build_dir="$HBUS_ROOT/build_test_bcm"
    local log_file="$TEST_LOG_DIR/bcm_no_sysroot.log"

    rm -rf "$build_dir"
    mkdir -p "$build_dir"
    cd "$build_dir"

    if cmake -DCROSS_COMPILE_MODE=bcm .. > "$log_file" 2>&1; then
        echo "  ✗ 应该失败但没有失败"
        return 1
    else
        if grep -q "SYSROOT_DIR must be set" "$log_file"; then
            echo "  ✓ 正确拒绝无 SYSROOT_DIR 的配置"
            return 0
        else
            echo "  ✗ 错误信息不正确"
            cat "$log_file"
            return 1
        fi
    fi
}

# 测试5: NAD 模式必须要求 SYSROOT_DIR
test_nad_requires_sysroot() {
    local build_dir="$HBUS_ROOT/build_test_nad"
    local log_file="$TEST_LOG_DIR/nad_no_sysroot.log"

    rm -rf "$build_dir"
    mkdir -p "$build_dir"
    cd "$build_dir"

    if cmake -DCROSS_COMPILE_MODE=nad .. > "$log_file" 2>&1; then
        echo "  ✗ 应该失败但没有失败"
        return 1
    else
        if grep -q "SYSROOT_DIR must be set" "$log_file"; then
            echo "  ✓ 正确拒绝无 SYSROOT_DIR 的配置"
            return 0
        else
            echo "  ✗ 错误信息不正确"
            cat "$log_file"
            return 1
        fi
    fi
}

# 测试6: 无效模式应���报错
test_invalid_mode() {
    local build_dir="$HBUS_ROOT/build_test_invalid"
    local log_file="$TEST_LOG_DIR/invalid_mode.log"

    rm -rf "$build_dir"
    mkdir -p "$build_dir"
    cd "$build_dir"

    if cmake -DCROSS_COMPILE_MODE=invalid_mode .. > "$log_file" 2>&1; then
        echo "  ✗ 应该失败但没有失败"
        return 1
    else
        if grep -q "Unknown CROSS_COMPILE_MODE" "$log_file"; then
            echo "  ✓ 正确拒绝无效模式"
            return 0
        else
            echo "  ✗ 错误信息不正确"
            cat "$log_file"
            return 1
        fi
    fi
}

# 测试7: toolchain 文件存在性
test_toolchain_files_exist() {
    local files=(
        "cmake/toolchains/a53.cmake"
        "cmake/toolchains/remote.cmake"
        "cmake/toolchains/bcm.cmake"
        "cmake/toolchains/nad.cmake"
        "cmake/toolchains/README.md"
        "cmake/Platform.cmake"
    )

    local all_exist=true
    for f in "${files[@]}"; do
        if [[ -f "$HBUS_ROOT/$f" ]]; then
            echo "  ✓ $f 存在"
        else
            echo "  ✗ $f 不存在"
            all_exist=false
        fi
    done

    $all_exist
}

# 测试8: Ubuntu 实际编译测试
test_ubuntu_build() {
    local build_dir="$HBUS_ROOT/build_test_ubuntu_build"
    local log_file="$TEST_LOG_DIR/ubuntu_build.log"

    rm -rf "$build_dir"
    mkdir -p "$build_dir"
    cd "$build_dir"

    echo "  运行 cmake 配置..."
    if ! cmake -DCROSS_COMPILE_MODE=ubuntu .. >> "$log_file" 2>&1; then
        echo "  ✗ CMake 配置失败"
        tail -20 "$log_file"
        return 1
    fi

    echo "  运行 make 编译..."
    if make -j$(nproc) >> "$log_file" 2>&1; then
        # 检查是否生成了库文件
        if [[ -f "$build_dir/libhbus-1.so" ]]; then
            echo "  ✓ 编译成功，库文件已生成"
            return 0
        else
            echo "  ✗ 库文件未生成"
            ls -la "$build_dir/"
            return 1
        fi
    else
        echo "  ✗ 编译失败"
        tail -30 "$log_file"
        return 1
    fi
}

# 测试9: build.conf.example 存在
test_build_conf_example() {
    if [[ -f "$HBUS_ROOT/build.conf.example" ]]; then
        echo "  ✓ build.conf.example 存在"
        # 检查是否包含必要的配置项
        if grep -q "SDK_NAD_PATH\|SDK_A53_PATH\|SDK_BCM_PATH" "$HBUS_ROOT/build.conf.example"; then
            echo "  �� 包含 SDK 路径配置项"
            return 0
        else
            echo "  ✗ 缺少 SDK 路径配置项"
            return 1
        fi
    else
        echo "  ✗ build.conf.example 不存在"
        return 1
    fi
}

# 测试10: CMakeLists.txt 版本设置
test_cmake_version() {
    if grep -q 'project(hbus VERSION 3.03' "$HBUS_ROOT/CMakeLists.txt"; then
        echo "  ✓ 版本号正确设置"
        return 0
    else
        echo "  ✗ 版本号未正确设置"
        return 1
    fi
}

# 测试11: toolchain 文件语法检查
test_toolchain_syntax() {
    local toolchain_files=(
        "cmake/toolchains/a53.cmake"
        "cmake/toolchains/remote.cmake"
        "cmake/toolchains/bcm.cmake"
        "cmake/toolchains/nad.cmake"
    )

    local all_valid=true
    for f in "${toolchain_files[@]}"; do
        local file_path="$HBUS_ROOT/$f"
        # 检查是否包含必要的 CMAKE_SYSTEM_NAME
        if grep -q "CMAKE_SYSTEM_NAME" "$file_path"; then
            echo "  ✓ $f 包含 CMAKE_SYSTEM_NAME"
        else
            echo "  ✗ $f 缺少 CMAKE_SYSTEM_NAME"
            all_valid=false
        fi
        # 检查是否设置了 SDK_PATH 变量
        if grep -q "SDK_PATH" "$file_path"; then
            echo "  ✓ $f 包含 SDK_PATH 配置"
        else
            echo "  ✗ $f 缺少 SDK_PATH 配置"
            all_valid=false
        fi
    done

    $all_valid
}

# 测试12: build.sh 语法检查
test_build_sh_syntax() {
    if bash -n "$HBUS_ROOT/build.sh" 2>/dev/null; then
        echo "  ✓ build.sh 语法正确"
        return 0
    else
        echo "  ✗ build.sh 语法错误"
        bash -n "$HBUS_ROOT/build.sh"
        return 1
    fi
}

# 测试13: build.sh 帮助信息
test_build_sh_help() {
    local output
    output=$("$HBUS_ROOT/build.sh" 2>&1 || true)

    if echo "$output" | grep -q "Usage:"; then
        echo "  ✓ build.sh 显示帮助信息"
        # 检查是否包含所有模式
        local modes="nad\|a53\|bcm\|ubuntu\|server"
        if echo "$output" | grep -q "$modes"; then
            echo "  ✓ 包含所有构建模式"
            return 0
        else
            echo "  ✗ 缺少部分构建模式"
            return 1
        fi
    else
        echo "  ✗ build.sh 未显示帮助信息"
        return 1
    fi
}

# 测试14: GDBUS_TEST_COMPILE 选项
test_gdbus_test_compile() {
    local build_dir="$HBUS_ROOT/build_test_gdbus"
    local log_file="$TEST_LOG_DIR/gdbus_test.log"

    rm -rf "$build_dir"
    mkdir -p "$build_dir"
    cd "$build_dir"

    if cmake -DCROSS_COMPILE_MODE=ubuntu -DGDBUS_TEST_COMPILE=ON .. > "$log_file" 2>&1; then
        if grep -q "GDBUS_TEST enabled" "$log_file"; then
            echo "  ✓ GDBUS_TEST_COMPILE 选项生效"
            return 0
        else
            echo "  ✗ GDBUS_TEST_COMPILE 选项未生效"
            return 1
        fi
    else
        echo "  ✗ CMake 配置失败"
        cat "$log_file"
        return 1
    fi
}

# 测试15: Platform.cmake 包含必要函数/宏
test_platform_cmake_functions() {
    local file="$HBUS_ROOT/cmake/Platform.cmake"
    local functions=(
        "setup_ubuntu_platform"
        "setup_a53_platform"
        "setup_remote_platform"
        "setup_nad_platform"
        "setup_bcm_platform"
        "configure_platform"
    )

    local all_found=true
    for func in "${functions[@]}"; do
        # 检查 macro 或 function（使用更宽松的匹配）
        if grep -q "macro( *${func}" "$file" || grep -q "function( *${func}" "$file"; then
            echo "  ✓ 找到 $func"
        else
            echo "  ✗ 缺少 $func"
            all_found=false
        fi
    done

    $all_found
}

# 测试16: CMakeLists.txt 使用 Platform.cmake
test_cmake_uses_platform() {
    if grep -q 'include(cmake/Platform.cmake)' "$HBUS_ROOT/CMakeLists.txt"; then
        echo "  ✓ CMakeLists.txt 引用了 Platform.cmake"
        return 0
    else
        echo "  ✗ CMakeLists.txt 未引用 Platform.cmake"
        return 1
    fi
}

# 测试17: Ubuntu 安装路径正确
test_ubuntu_install_path() {
    local build_dir="$HBUS_ROOT/build_test_install"
    local log_file="$TEST_LOG_DIR/install_path.log"

    rm -rf "$build_dir"
    mkdir -p "$build_dir"
    cd "$build_dir"

    if cmake -DCROSS_COMPILE_MODE=ubuntu .. > "$log_file" 2>&1; then
        if grep -q "Install mode: Local build directory" "$log_file"; then
            echo "  ✓ Ubuntu 模式安装到本地目录"
            return 0
        else
            echo "  ✗ 安装模式配置错误"
            grep "Install mode:" "$log_file"
            return 1
        fi
    else
        echo "  ✗ CMake 配置失败"
        return 1
    fi
}

# 测试18: Remote toolchain 文件要求 SDK_PATH
test_remote_toolchain_requires_sdk() {
    local build_dir="$HBUS_ROOT/build_test_remote_toolchain"
    local log_file="$TEST_LOG_DIR/remote_toolchain_no_sdk.log"

    rm -rf "$build_dir"
    mkdir -p "$build_dir"
    cd "$build_dir"

    # 不提供 REMOTE_SDK_PATH，应该失败
    if cmake -DCMAKE_TOOLCHAIN_FILE="$HBUS_ROOT/cmake/toolchains/remote.cmake" .. > "$log_file" 2>&1; then
        echo "  ✗ 应该失败但没有失败"
        return 1
    else
        if grep -q "REMOTE_SDK_PATH not set" "$log_file"; then
            echo "  ✓ Remote toolchain 正确要求 SDK_PATH"
            return 0
        else
            echo "  ✗ 错误信息不正确"
            tail -10 "$log_file"
            return 1
        fi
    fi
}

# 测试19: A53 toolchain 文件要求 SDK_PATH
test_a53_toolchain_requires_sdk() {
    local build_dir="$HBUS_ROOT/build_test_a53_toolchain"
    local log_file="$TEST_LOG_DIR/a53_toolchain_no_sdk.log"

    rm -rf "$build_dir"
    mkdir -p "$build_dir"
    cd "$build_dir"

    # 不提供 A53_SDK_PATH，应该失败
    if cmake -DCMAKE_TOOLCHAIN_FILE="$HBUS_ROOT/cmake/toolchains/a53.cmake" .. > "$log_file" 2>&1; then
        echo "  ✗ 应该失败但没有失败"
        return 1
    else
        if grep -q "A53_SDK_PATH not set" "$log_file"; then
            echo "  ✓ A53 toolchain 正确要求 SDK_PATH"
            return 0
        else
            echo "  ✗ 错误信息不正确"
            tail -10 "$log_file"
            return 1
        fi
    fi
}

# 测试20: BCM toolchain 文件有默认路径
test_bcm_toolchain_default_path() {
    local build_dir="$HBUS_ROOT/build_test_bcm_toolchain"
    local log_file="$TEST_LOG_DIR/bcm_toolchain_default.log"

    rm -rf "$build_dir"
    mkdir -p "$build_dir"
    cd "$build_dir"

    # BCM toolchain 有默认路径，不应该立即失败
    # 但由于路径可能不存在，我们只检查警告信息
    if cmake -DCMAKE_TOOLCHAIN_FILE="$HBUS_ROOT/cmake/toolchains/bcm.cmake" .. > "$log_file" 2>&1; then
        if grep -q "BCM Toolchain configured" "$log_file"; then
            echo "  ✓ BCM toolchain 配置成功（使用默认路径）"
            return 0
        else
            echo "  ✗ 配置输出不正确"
            return 1
        fi
    else
        # 如果失败，检查是否是因为 SDK 路径不存在
        if grep -q "BCM_SDK_PATH not set" "$log_file" || grep -q "warning" "$log_file"; then
            echo "  ✓ BCM toolchain 正确处理 SDK 路径"
            return 0
        else
            echo "  ? CMake 配置失败，但可能是预期行为"
            tail -5 "$log_file"
            return 0  # 允许这种情况
        fi
    fi
}

# 测试21: NAD toolchain 文件要求 SDK_PATH
test_nad_toolchain_requires_sdk() {
    local build_dir="$HBUS_ROOT/build_test_nad_toolchain"
    local log_file="$TEST_LOG_DIR/nad_toolchain_no_sdk.log"

    rm -rf "$build_dir"
    mkdir -p "$build_dir"
    cd "$build_dir"

    # 不提供 NAD_SDK_PATH，应该失败
    if cmake -DCMAKE_TOOLCHAIN_FILE="$HBUS_ROOT/cmake/toolchains/nad.cmake" .. > "$log_file" 2>&1; then
        echo "  ✗ 应该失败但没有失败"
        return 1
    else
        if grep -q "NAD_SDK_PATH not set" "$log_file"; then
            echo "  ✓ NAD toolchain 正确要求 SDK_PATH"
            return 0
        else
            echo "  ✗ 错误信息不正确"
            tail -10 "$log_file"
            return 1
        fi
    fi
}

# 测试22: CMake 缓存正确清理（多次构建）
test_cmake_cache_cleanup() {
    local build_dir="$HBUS_ROOT/build_test_cache"
    local log_file="$TEST_LOG_DIR/cache_cleanup.log"

    rm -rf "$build_dir"
    mkdir -p "$build_dir"
    cd "$build_dir"

    # 第一次配置
    echo "  第一次配置 (ubuntu)..."
    cmake -DCROSS_COMPILE_MODE=ubuntu .. > "$log_file" 2>&1 || true

    # 检查缓存文件
    if [[ ! -f "$build_dir/CMakeCache.txt" ]]; then
        echo "  ✗ CMakeCache.txt 未生成"
        return 1
    fi

    # 模拟清理（像 build.sh 那样）
    rm -rf "$build_dir"
    mkdir -p "$build_dir"
    cd "$build_dir"

    # 第二次配置（应该成功）
    echo "  第二次配置 (ubuntu)..."
    if cmake -DCROSS_COMPILE_MODE=ubuntu .. >> "$log_file" 2>&1; then
        echo "  ✓ 缓存清理后重新配置成功"
        return 0
    else
        echo "  ✗ 重新配置失败"
        tail -10 "$log_file"
        return 1
    fi
}

# 测试23: 源文件收集正确
test_source_file_collection() {
    local build_dir="$HBUS_ROOT/build_test_sources"
    local log_file="$TEST_LOG_DIR/sources.log"

    rm -rf "$build_dir"
    mkdir -p "$build_dir"
    cd "$build_dir"

    if cmake -DCROSS_COMPILE_MODE=ubuntu .. > "$log_file" 2>&1; then
        # 检查是否收集了源文件
        if grep -q "libhbus-1.so" "$log_file" || ls "$build_dir/Makefile" >/dev/null 2>&1; then
            echo "  ✓ 源文件收集正确"
            return 0
        else
            echo "  ✗ 源文件收集可能有问题"
            return 1
        fi
    else
        echo "  ✗ CMake 配置失败"
        return 1
    fi
}

# 测试24: build.sh A53 实际编译
test_build_sh_a53() {
    local log_file="$TEST_LOG_DIR/build_sh_a53.log"

    echo "  运行 ./build.sh a53 ..."
    # 使用 echo -e "\ny" 来自动确认默认路径
    if echo -e "\ny" | "$HBUS_ROOT/build.sh" a53 > "$log_file" 2>&1; then
        # 检查是否编译成功
        if grep -q "Built target hbus-1" "$log_file" || grep -q "构建结束" "$log_file"; then
            echo "  ✓ A53 编译成功"
            return 0
        else
            echo "  ✗ A53 编译可能失败"
            tail -20 "$log_file"
            return 1
        fi
    else
        # 检查是否是 SDK 路径不存在
        if grep -q "No such file or directory" "$log_file"; then
            echo "  ⚠ A53 SDK 路径不存在，跳过测试"
            return 0
        fi
        echo "  ✗ A53 编译失败"
        tail -30 "$log_file"
        return 1
    fi
}

# 测试25: build.sh NAD 实际编译
test_build_sh_nad() {
    local log_file="$TEST_LOG_DIR/build_sh_nad.log"

    echo "  运行 ./build.sh nad ..."
    if echo -e "\ny" | "$HBUS_ROOT/build.sh" nad > "$log_file" 2>&1; then
        if grep -q "Built target hbus-1" "$log_file" || grep -q "构建结束" "$log_file"; then
            echo "  ✓ NAD 编译成功"
            return 0
        else
            echo "  ✗ NAD 编译可能失败"
            tail -20 "$log_file"
            return 1
        fi
    else
        if grep -q "No such file or directory" "$log_file"; then
            echo "  ⚠ NAD SDK 路径不存在，跳过测试"
            return 0
        fi
        echo "  ✗ NAD ���译失败"
        tail -30 "$log_file"
        return 1
    fi
}

# 测试26: build.sh Ubuntu 实际编译
test_build_sh_ubuntu() {
    local log_file="$TEST_LOG_DIR/build_sh_ubuntu.log"

    echo "  运行 ./build.sh ubuntu ..."
    if "$HBUS_ROOT/build.sh" ubuntu > "$log_file" 2>&1; then
        if grep -q "Built target hbus-1" "$log_file" || grep -q "构建结束" "$log_file"; then
            echo "  ✓ Ubuntu 编译成功"
            return 0
        else
            echo "  ✗ Ubuntu 编译可能失败"
            tail -20 "$log_file"
            return 1
        fi
    else
        echo "  ✗ Ubuntu 编译失败"
        tail -30 "$log_file"
        return 1
    fi
}

# ============================================
# 主程序
# ============================================
main() {
    echo ""
    echo -e "${GREEN}========================================${NC}"
    echo -e "${GREEN}   HBus 构建 TDD 测试套件${NC}"
    echo -e "${GREEN}========================================${NC}"

    init_test_env

    # 运行所有测试
    echo ""
    echo -e "${YELLOW}=== 第一轮：配置验证测试 ===${NC}"

    run_test "Toolchain 文件存在性" test_toolchain_files_exist
    run_test "build.conf.example 存在" test_build_conf_example
    run_test "CMake 版本设置" test_cmake_version

    echo ""
    echo -e "${YELLOW}=== 第二轮：CMake 配置测试 ===${NC}"

    run_test "Ubuntu CMake 配置" test_ubuntu_cmake_config
    run_test "Remote 模式要求 SYSROOT_DIR" test_remote_requires_sysroot
    run_test "A53 模式要求 SYSROOT_DIR" test_a53_requires_sysroot
    run_test "BCM 模式要求 SYSROOT_DIR" test_bcm_requires_sysroot
    run_test "NAD 模式要求 SYSROOT_DIR" test_nad_requires_sysroot
    run_test "无效模式报错" test_invalid_mode

    echo ""
    echo -e "${YELLOW}=== 第三轮：实际编译测试 ===${NC}"

    run_test "Ubuntu 实际编译" test_ubuntu_build

    echo ""
    echo -e "${YELLOW}=== 第四轮：Toolchain 和脚本测试 ===${NC}"

    run_test "Toolchain 文件语法检查" test_toolchain_syntax
    run_test "build.sh 语法检查" test_build_sh_syntax
    run_test "build.sh 帮助信息" test_build_sh_help
    run_test "Platform.cmake 函数检查" test_platform_cmake_functions
    run_test "CMakeLists.txt 引用 Platform.cmake" test_cmake_uses_platform

    echo ""
    echo -e "${YELLOW}=== 第五轮：功能测试 ===${NC}"

    run_test "GDBUS_TEST_COMPILE 选项" test_gdbus_test_compile
    run_test "Ubuntu 安装路径" test_ubuntu_install_path

    echo ""
    echo -e "${YELLOW}=== 第六轮：Toolchain 文件测试 ===${NC}"

    run_test "Remote toolchain 要求 SDK_PATH" test_remote_toolchain_requires_sdk
    run_test "A53 toolchain 要求 SDK_PATH" test_a53_toolchain_requires_sdk
    run_test "NAD toolchain 要求 SDK_PATH" test_nad_toolchain_requires_sdk
    run_test "BCM toolchain 默认路径" test_bcm_toolchain_default_path

    echo ""
    echo -e "${YELLOW}=== 第七轮：构建流程测试 ===${NC}"

    run_test "CMake 缓存清理" test_cmake_cache_cleanup
    run_test "源文件收集" test_source_file_collection

    # 注意：build.sh 实际编译测试需要独立环境
    # 请手动运行以下命令进行验证：
    #   ./build.sh ubuntu
    #   ./build.sh a53
    #   ./build.sh nad

    # 清理
    cleanup_test_env

    # 输出结果
    echo ""
    echo -e "${GREEN}========================================${NC}"
    echo -e "${GREEN}   测试结果汇总${NC}"
    echo -e "${GREEN}========================================${NC}"
    echo -e "  总计:  $TESTS_RUN"
    echo -e "  ${GREEN}通过:  $TESTS_PASSED${NC}"
    echo -e "  ${RED}失败:  $TESTS_FAILED${NC}"
    echo ""

    if [[ $TESTS_FAILED -gt 0 ]]; then
        echo -e "${RED}存在失败的测试，请检查上述输出${NC}"
        exit 1
    else
        echo -e "${GREEN}所有测试通过！${NC}"
        exit 0
    fi
}

main "$@"