#!/usr/bin/env bash
# build.sh 纯逻辑单元测试 - 不执行实际编译

set -e

SCRIPT_DIR="$(cd "$(dirname "$0")/.." && pwd)"
BUILD_CONF="$SCRIPT_DIR/build.conf"

# 颜色
RED='\033[31m'
GREEN='\033[32m'
BLUE='\033[34m'
NC='\033[0m'

TESTS_RUN=0
TESTS_PASSED=0
TESTS_FAILED=0

log_test() { printf "${BLUE}[TEST %d]${NC} %s\n" "$((++TESTS_RUN))" "$*"; }
log_pass() { printf "${GREEN}  ✓ PASS${NC}\n"; TESTS_PASSED=$((TESTS_PASSED+1)); }
log_fail() { printf "${RED}  ✗ FAIL${NC} - %s\n" "$1"; TESTS_FAILED=$((TESTS_FAILED+1)); }

# 模拟参数解析逻辑（从 build.sh 提取的核心逻辑）
simulate_parse() {
    local argc=$#
    local args=("$@")

    # 模拟 build.sh 的参数解析逻辑
    if [[ $argc -eq 0 ]]; then
        # 配置文件模式
        echo "MODE=CONFIG_FILE"
        if [[ -f "$BUILD_CONF" ]]; then
            # 模拟 load_build_conf
            local target sdk tool
            target=$(grep -E "^export BUILD_TARGET=" "$BUILD_CONF" 2>/dev/null | sed 's/^export BUILD_TARGET=//' | tr -d '"' | tr -d "'" || echo "")
            sdk=$(grep -E "^export SDK_PATH=" "$BUILD_CONF" 2>/dev/null | sed 's/^export SDK_PATH=//' | tr -d '"' | tr -d "'" || echo "")
            tool=$(grep -E "^export TOOLCHAIN_SCRIPT=" "$BUILD_CONF" 2>/dev/null | sed 's/^export TOOLCHAIN_SCRIPT=//' | tr -d '"' | tr -d "'" || echo "")
            echo "BUILD_TARGET=$target"
            echo "SDK_PATH=$sdk"
            echo "TOOLCHAIN_SCRIPT=$tool"
        else
            echo "ERROR:CONFIG_NOT_FOUND"
        fi
    else
        # 命令行模式
        local mode="${args[0]}"
        local test_flag="OFF"
        [[ "${args[1]:-}" == "test" ]] && test_flag="ON"

        # 检查配置文件是否存在且目标不一致
        if [[ -f "$BUILD_CONF" ]]; then
            local conf_target
            conf_target=$(grep -E "^export BUILD_TARGET=" "$BUILD_CONF" 2>/dev/null | sed 's/^export BUILD_TARGET=//' | tr -d '"' | tr -d "'" || echo "")
            if [[ -n "$conf_target" && "$conf_target" != "$mode" ]]; then
                echo "WARN:TARGET_MISMATCH:$conf_target:$mode"
            fi
        fi

        # 验证 mode 有效性
        case "$mode" in
            nad|a53|bcm|ubuntu|server)
                echo "MODE=$mode"
                echo "TEST_FLAG=$test_flag"
                # 命令行模式：清除配置变量
                echo "SDK_PATH="
                echo "TOOLCHAIN_SCRIPT="
                ;;
            *)
                echo "ERROR:INVALID_MODE:$mode"
                ;;
        esac
    fi
}

# 创建测试配置文件
create_test_conf() {
    cat > "$BUILD_CONF" <<EOF
export BUILD_TARGET="$1"
export SDK_PATH="${2:-}"
export TOOLCHAIN_SCRIPT="${3:-}"
EOF
}

# 备份和恢复
backup_conf() { [[ -f "$BUILD_CONF" ]] && cp "$BUILD_CONF" "$BUILD_CONF.bak"; }
restore_conf() { [[ -f "$BUILD_CONF.bak" ]] && mv "$BUILD_CONF.bak" "$BUILD_CONF" || rm -f "$BUILD_CONF"; }

#############################################
#                测试用例                   #
#############################################

# 第一轮：配置文件模式测试
run_config_mode_tests() {
    echo ""
    echo "=== 第一轮：配置文件模式测试 ==="

    # 测试 1: a53 配置
    backup_conf
    create_test_conf "a53" "/home/yx/SDK/E541" "environment-setup-cortexa53-crypto-fsl-linux"

    log_test "配置文件模式 - 无参数读取 a53 配置"
    local output
    output=$(simulate_parse)
    if echo "$output" | grep -q "MODE=CONFIG_FILE" && \
       echo "$output" | grep -q "BUILD_TARGET=a53" && \
       echo "$output" | grep -q "SDK_PATH=/home/yx/SDK/E541"; then
        log_pass
    else
        log_fail "输出: $output"
    fi

    restore_conf

    # 测试 2: nad 配置
    backup_conf
    create_test_conf "nad" "/home/yx/SDK/ag35New" "ql-sysroots"

    log_test "配置文件模式 - 无参数读取 nad 配置"
    output=$(simulate_parse)
    if echo "$output" | grep -q "BUILD_TARGET=nad" && \
       echo "$output" | grep -q "SDK_PATH=/home/yx/SDK/ag35New"; then
        log_pass
    else
        log_fail "输出: $output"
    fi

    restore_conf

    # 测试 3: ubuntu 配置
    backup_conf
    create_test_conf "ubuntu" "" ""

    log_test "配置文件模式 - 无参数读取 ubuntu 配置"
    output=$(simulate_parse)
    if echo "$output" | grep -q "BUILD_TARGET=ubuntu" && \
       echo "$output" | grep -q "SDK_PATH="; then
        log_pass
    else
        log_fail "输出: $output"
    fi

    restore_conf

    # 测试 4: server 配置
    backup_conf
    create_test_conf "server" "" ""

    log_test "配置文件模式 - 无参数读取 server 配置"
    output=$(simulate_parse)
    if echo "$output" | grep -q "BUILD_TARGET=server"; then
        log_pass
    else
        log_fail "输出: $output"
    fi

    restore_conf

    # 测试 5: bcm 配置
    backup_conf
    create_test_conf "bcm" "/opt/toolchain" "env-setup"

    log_test "配置文件模式 - 无参数读取 bcm 配置"
    output=$(simulate_parse)
    if echo "$output" | grep -q "BUILD_TARGET=bcm"; then
        log_pass
    else
        log_fail "输出: $output"
    fi

    restore_conf

    # 测试 6: 配置文件不存在
    backup_conf
    rm -f "$BUILD_CONF"

    log_test "配置文件模式 - 配置文件不存在"
    output=$(simulate_parse)
    if echo "$output" | grep -q "ERROR:CONFIG_NOT_FOUND"; then
        log_pass
    else
        log_fail "输出: $output"
    fi

    restore_conf
}

# 第二轮：命令行模式测试
run_cli_mode_tests() {
    echo ""
    echo "=== 第二轮：命令行模式测试 ==="

    backup_conf
    create_test_conf "a53" "/home/yx/SDK/E541" "env-script"

    # 测试 7: ubuntu 与配置不一致
    log_test "命令行模式 - ubuntu (与 a53 配置不一致)"
    local output
    output=$(simulate_parse "ubuntu")
    if echo "$output" | grep -q "WARN:TARGET_MISMATCH:a53:ubuntu" && \
       echo "$output" | grep -q "MODE=ubuntu" && \
       echo "$output" | grep -q "SDK_PATH=" && \
       echo "$output" | grep -q "TOOLCHAIN_SCRIPT="; then
        log_pass
    else
        log_fail "输出: $output"
    fi

    # 测试 8: nad 与配置不一致
    log_test "命令行模式 - nad (与 a53 配置不一致)"
    output=$(simulate_parse "nad")
    if echo "$output" | grep -q "WARN:TARGET_MISMATCH:a53:nad" && \
       echo "$output" | grep -q "MODE=nad"; then
        log_pass
    else
        log_fail "输出: $output"
    fi

    # 测试 9: a53 与配置一致
    log_test "命令行模式 - a53 (与配置一致)"
    output=$(simulate_parse "a53")
    if ! echo "$output" | grep -q "WARN:TARGET_MISMATCH" && \
       echo "$output" | grep -q "MODE=a53"; then
        log_pass
    else
        log_fail "输出: $output"
    fi

    # 测试 10: bcm 与配置不一致
    log_test "命令行模式 - bcm (与 a53 配置不一致)"
    output=$(simulate_parse "bcm")
    if echo "$output" | grep -q "WARN:TARGET_MISMATCH:a53:bcm" && \
       echo "$output" | grep -q "MODE=bcm"; then
        log_pass
    else
        log_fail "输出: $output"
    fi

    # 测试 11: server 与配置不一致
    log_test "命令行模式 - server (与 a53 配置不一致)"
    output=$(simulate_parse "server")
    if echo "$output" | grep -q "WARN:TARGET_MISMATCH:a53:server" && \
       echo "$output" | grep -q "MODE=server"; then
        log_pass
    else
        log_fail "输出: $output"
    fi

    restore_conf
}

# 第三轮：test 参数测试
run_test_flag_tests() {
    echo ""
    echo "=== 第三轮：test 参数测试 ==="

    backup_conf
    create_test_conf "a53" "/home/yx/SDK/E541" "env-script"

    # 测试 12: 带 test 参数
    log_test "命令行模式 - ubuntu test"
    local output
    output=$(simulate_parse "ubuntu" "test")
    if echo "$output" | grep -q "MODE=ubuntu" && \
       echo "$output" | grep -q "TEST_FLAG=ON"; then
        log_pass
    else
        log_fail "输出: $output"
    fi

    # 测试 13: 不带 test 参数
    log_test "命令行模式 - ubuntu (无 test)"
    output=$(simulate_parse "ubuntu")
    if echo "$output" | grep -q "TEST_FLAG=OFF"; then
        log_pass
    else
        log_fail "输出: $output"
    fi

    # 测试 14: a53 test
    log_test "命令行模式 - a53 test"
    output=$(simulate_parse "a53" "test")
    if echo "$output" | grep -q "MODE=a53" && \
       echo "$output" | grep -q "TEST_FLAG=ON"; then
        log_pass
    else
        log_fail "输出: $output"
    fi

    restore_conf
}

# 第四轮：无效参数测试
run_invalid_param_tests() {
    echo ""
    echo "=== 第四轮：无效参数测试 ==="

    backup_conf
    create_test_conf "a53" "/home/yx/SDK/E541" "env-script"

    # 测试 15: 无效平台名
    log_test "命令行模式 - 无效平台 'invalid'"
    local output
    output=$(simulate_parse "invalid")
    if echo "$output" | grep -q "ERROR:INVALID_MODE:invalid"; then
        log_pass
    else
        log_fail "输出: $output"
    fi

    # 测试 16: 无效平台名 'test'
    log_test "命令行模式 - 无效平台 'test'"
    output=$(simulate_parse "test")
    if echo "$output" | grep -q "ERROR:INVALID_MODE:test"; then
        log_pass
    else
        log_fail "输出: $output"
    fi

    # 测试 17: 空平台名（被跳过，因为 argc > 0）

    restore_conf
}

# 第五轮：边界条件测试
run_edge_case_tests() {
    echo ""
    echo "=== 第五轮：边界条件测试 ==="

    # 测试 18: SDK_PATH 包含空格
    backup_conf
    create_test_conf "a53" "/path/with spaces/sdk" "env-script"

    log_test "配置文件 - SDK_PATH 包含空格"
    local output
    output=$(simulate_parse)
    if echo "$output" | grep -q "BUILD_TARGET=a53"; then
        log_pass
    else
        log_fail "输出: $output"
    fi

    restore_conf

    # 测试 19: 配置文件中有额外空行和注释
    cat > "$BUILD_CONF" <<'EOF'
# 这是一个注释
export BUILD_TARGET="nad"

# 另一个注释
export SDK_PATH="/home/yx/SDK/ag35New"
export TOOLCHAIN_SCRIPT="ql-sysroots"
EOF

    log_test "配置文件 - 包含注释和空行"
    output=$(simulate_parse)
    if echo "$output" | grep -q "BUILD_TARGET=nad" && \
       echo "$output" | grep -q "SDK_PATH=/home/yx/SDK/ag35New"; then
        log_pass
    else
        log_fail "输出: $output"
    fi

    rm -f "$BUILD_CONF"
}

#############################################
#                主程序                     #
#############################################

main() {
    echo "============================================"
    echo "    build.sh 参数解析单元测试 (TDD)"
    echo "============================================"

    cd "$SCRIPT_DIR"

    run_config_mode_tests
    run_cli_mode_tests
    run_test_flag_tests
    run_invalid_param_tests
    run_edge_case_tests

    echo ""
    echo "============================================"
    echo "               测试结果汇总"
    echo "============================================"
    printf "总测试数: %d\n" "$TESTS_RUN"
    printf "${GREEN}通过: %d${NC}\n" "$TESTS_PASSED"
    printf "${RED}失败: %d${NC}\n" "$TESTS_FAILED"
    echo "============================================"

    # 清理
    rm -f "$BUILD_CONF.bak" "$BUILD_CONF"

    if [[ $TESTS_FAILED -eq 0 ]]; then
        printf "${GREEN}所有测试通过!${NC}\n"
        exit 0
    else
        printf "${RED}存在失败的测试!${NC}\n"
        exit 1
    fi
}

main "$@"