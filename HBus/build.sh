#!/usr/bin/env bash
# 严苛模式（Bash 3.x 兼容）
set -eo pipefail

# 自动节点增加脚本区分工具
# NONE:原始版本  BMC:适配BMC编译脚本
AUTO_GEN_TOOL_VER=NONE

# 配置文件路径
BUILD_CONF="build.conf"

#############################
#        常量表             #
#############################

# 彩色输出（Bash 3.x 兼容）
readonly RED='\033[31m'
readonly GREEN='\033[32m'
readonly YELLOW='\033[33m'
readonly NC='\033[0m'

log_info()  { printf "${GREEN}[INFO]${NC} %s\n" "$*" >&2; }
log_warn()  { printf "${YELLOW}[WARN]${NC} %s\n" "$*" >&2; }
log_error() { printf "${RED}[ERROR]${NC} %s\n" "$*" >&2; }


#############################
#        工具函数           #
#############################
usage() {
cat <<EOF
Usage: $0 [nad|a53|bcm|ubuntu|server|remote] [test]

Build modes:
  (无参数) – 从 build.conf 读取配置
  nad      – NAD 交叉编译
  a53      – A53 交叉编译
  bcm      – BCM 交叉编译
  ubuntu   – 本地 Ubuntu 构建
  server   – 后台服务器编译（需 root）
  remote   – 后台集成交叉编译（与 a53 共享 SDK）
  imx9     – i.MX9 交叉编译

Optional:
  test     – 打开 GDBUS_TEST_COMPILE

Examples:
  $0              # 从 build.conf 读取配置
  $0 nad          # 命令行模式
  $0 ubuntu test  # 本地构建 + 测试
  $0 remote       # 后台集成编译

Configuration file:
  复制 build.conf.example 为 build.conf 并修改配置
EOF
}

# 从配置文件加载构建配置
load_build_conf() {
  if [[ ! -f "$BUILD_CONF" ]]; then
    log_error "配置文件 $BUILD_CONF 不存在"
    log_info "请复制 build.conf.example 为 build.conf 并修改配置"
    exit 1
  fi

  log_info "从 $BUILD_CONF 加载配置..."

  # source 配置文件
  source "$BUILD_CONF"

  # 验证必要变量
  if [[ -z "${BUILD_TARGET:-}" ]]; then
    log_error "BUILD_TARGET 未在 $BUILD_CONF 中设置"
    exit 1
  fi

  # 验证 BUILD_TARGET 有效性
  case "$BUILD_TARGET" in
    nad|a53|bcm|ubuntu|server|remote|imx9)
      ;;
    *)
      log_error "无效的 BUILD_TARGET: $BUILD_TARGET (应为 nad/a53/bcm/ubuntu/server/remote/imx9)"
      exit 1
      ;;
  esac

  log_info "目标平台: $BUILD_TARGET"
  log_info "SDK 路径: ${SDK_PATH:-"(未设置)"}"
  log_info "工具链脚本: ${TOOLCHAIN_SCRIPT:-"(未设置)"}"
}

# 统一交互：提示 → 回显 → 确认
ask_and_confirm() {
  local prompt_msg="$1" default_path="$2" input

  # 检查默认值是否为空
  if [[ -z "$default_path" ]]; then
    log_warn "没有默认路径，请输入 SDK 路径"
  fi

  read -rp "$prompt_msg" input >&2  # 提示语也重定向到 stderr

  if [[ -z $input ]]; then
    if [[ -z "$default_path" ]]; then
      log_error "路径不能为空"
      exit 1
    fi
    input="$default_path"
    log_info "输入为空，使用默认路径：$default_path"
  else
    log_info "您输入的目录是: $input"
  fi

  echo >&2
  local confirm
  read -rp "确认完整路径:$input , 输入 'y' 继续: " -n 1 confirm >&2
  echo >&2
  confirm=$(echo "$confirm" | tr '[:upper:]' '[:lower:]')
  [[ $confirm == "y" ]] || { log_error "输入不是 'y'，脚本退出。"; exit 1; }

  echo "$input"  # 只有这行输出到 stdout，作为函数返回值
}

# 获取 CPU 核心数（兼容 macOS/Linux）
get_job_count() {
  if command -v nproc &>/dev/null; then
    nproc
  elif command -v sysctl &>/dev/null; then
    sysctl -n hw.ncpu 2>/dev/null || echo "4"
  else
    echo "4"
  fi
}

# 一次完成"清理旧目录 → 创建新目录 → cmake → make"
build() {
  local build_dir="$1"
  shift

  if [[ -d $build_dir ]]; then
    log_warn "$build_dir 已存在，将删除"
    rm -rf "$build_dir"
  fi

  mkdir -p "$build_dir"
  cd "$build_dir"

  log_info "cmake 配置：$*"
  cmake "$@"  ..

  local jobs
  jobs=$(get_job_count)
  log_info "开始编译，使用 $jobs 个并行任务..."
  make -j"$jobs"

  log_info "执行 make install..."
  make install
}

#############################
#        主流程             #
#############################
# 参数检查
if [[ $# -eq 0 ]]; then
  # 无参数模式：从配置文件读取
  log_info ">>> 配置文件模式"
  load_build_conf
  MODE="$BUILD_TARGET"
  TEST_FLAG="OFF"
else
  # 命令行模式
  MODE="$1"
  TEST_FLAG="OFF"
  if [[ ${2:-} == "test" ]]; then
    TEST_FLAG="ON"
  fi

  # 检查配置文件是否存在且目标平台不一致
  if [[ -f "$BUILD_CONF" ]]; then
    # 临时获取配置文件中的 BUILD_TARGET 用于比较
    conf_target=$(grep -E "^export BUILD_TARGET=" "$BUILD_CONF" 2>/dev/null | sed 's/^export BUILD_TARGET=//' | tr -d '"' | tr -d "'")
    if [[ -n "$conf_target" && "$conf_target" != "$MODE" ]]; then
      log_warn "配置文件 ($BUILD_CONF) 中 BUILD_TARGET='$conf_target' 与命令行参数 '$MODE' 不一致"
      log_warn "将使用命令行参数 '$MODE'，请手动输入 SDK 路径"
    fi
  fi

  # 命令行模式：清除配置文件变量，强制使用交互式输入
  SDK_PATH=""
  TOOLCHAIN_SCRIPT=""
fi

# 防止在 source 工具链脚本时因 set -e 退出
set +e

case "$MODE" in
  nad|a53|bcm|remote|imx9)
    log_info ">>> 交叉编译模式：${MODE^^}"

    # 获取 SDK 路径
    if [[ -n "${SDK_PATH:-}" ]]; then
      SDK_DIR="$SDK_PATH"
      log_info "使用配置文件中的 SDK 路径: $SDK_DIR"
    else
      # 命令行模式：交互式输入
      local default_hint=""
      case "$MODE" in
        nad) default_hint="/home/yx/SDK/ag35New" ;;
        a53|remote) default_hint="/home/yx/SDK/E541" ;;
        bcm) default_hint="/opt/arm-gnu-toolchain-13.2.Rel1-x86_64-aarch64-none-linux-gnu" ;;
        imx9) default_hint="/home/yx/SDK/imx9" ;;
      esac
      SDK_DIR=$(ask_and_confirm "请输入 ${MODE^^} SDK 根目录: " "$default_hint")
    fi

    # 如果存在 SDK 的 environment-setup 脚本，source 它
    # 它会设置 CC/CXX/SYSROOT 等环境变量，自动适配不同 SDK 版本
    local env_script=""
    env_script=$(find "$SDK_DIR/" -maxdepth 1 -name "environment-setup-*" 2>/dev/null | head -1)
    if [[ -n "$env_script" && -f "$env_script" ]]; then
      log_info "source SDK 环境脚本: $env_script"
      source "$env_script"
    else
      log_info "未找到 environment-setup-* 脚本，使用 platforms.cmake 配置的默认参数"
    fi

    # NAD 平台额外需要 STAGING_DIR
    if [[ "$MODE" == "nad" ]]; then
      if [[ -z "${STAGING_DIR:-}" ]]; then
        export STAGING_DIR="$SDK_DIR/ql-ol-extsdk-quectel_ag35-xxt_r01a02_sdk/ql-sysroots"
      fi
      log_info "STAGING_DIR: $STAGING_DIR"
    fi

    BUILD_DIR="build_${MODE}"
    if [[ $TEST_FLAG == "ON" ]]; then
      BUILD_DIR="${BUILD_DIR}_bustest"
    fi

    CMAKE_ARGS=(
      -DCMAKE_TOOLCHAIN_FILE=cmake/toolchains/cross.cmake
      -DCROSS_COMPILE_MODE="$MODE"
      -DSDK_PATH="$SDK_DIR"
    )
    if [[ $TEST_FLAG == "ON" ]]; then
      CMAKE_ARGS+=(-DGDBUS_TEST_COMPILE=ON)
    fi

    set -e
    build "$BUILD_DIR" "${CMAKE_ARGS[@]}"
    ;;

  ubuntu)
    log_info ">>> 本地 Ubuntu 构建"

    BUILD_DIR="build_ubuntu_linux"
    if [[ $TEST_FLAG == "ON" ]]; then
      BUILD_DIR="${BUILD_DIR}_bustest"
    fi

    CMAKE_ARGS=(-DCROSS_COMPILE_MODE=ubuntu)
    if [[ $TEST_FLAG == "ON" ]]; then
      CMAKE_ARGS+=(-DGDBUS_TEST_COMPILE=ON)
    fi

    build "$BUILD_DIR" "${CMAKE_ARGS[@]}"
    ;;

  server)
    log_info ">>> 安装到系统路径（/usr/lib, /usr/include）"
    log_warn "此模式需要 root 权限，将执行 sudo make install"

    BUILD_DIR="build_server"
    if [[ $TEST_FLAG == "ON" ]]; then
      BUILD_DIR="${BUILD_DIR}_bustest"
    fi

    CMAKE_ARGS=(-DCMAKE_INSTALL_PREFIX=/usr)
    if [[ $TEST_FLAG == "ON" ]]; then
      CMAKE_ARGS+=(-DGDBUS_TEST_COMPILE=ON)
    fi

    build "$BUILD_DIR" "${CMAKE_ARGS[@]}"
    ;;

  *)
    log_error "Invalid option: $MODE"
    usage
    exit 1
    ;;
esac

log_info ">>> 构建结束！"
