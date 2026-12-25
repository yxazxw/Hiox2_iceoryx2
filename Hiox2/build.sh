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
Usage: $0 [nad|a53|bcm|ubuntu|server|remote|imx9] [incr] [test]

Build modes:
  (无参数) – 从 build.conf 读取配置
  nad      – NAD 交叉编译
  a53      – A53 交叉编译
  bcm      – BCM 交叉编译
  ubuntu   – 本地 Ubuntu 构建
  server   – 后台服务器编译（需 root）
  remote   – 后台集成交叉编译（与 a53 共享 SDK）
  imx9     – i.MX9 交叉编译

Flags（顺序任意，可组合）:
  incr     – 增量编译：保留构建目录，重新 configure（拾取 CMakeLists 变化）
             + make——日常迭代推荐；换 SDK/工具链后请先跑一次全量
  test     – 打开 GDBUS_TEST_COMPILE
  (默认全量：rm -rf 构建目录从零构建——验证从零可构建/配置变更后用)

Examples:
  $0                  # 从 build.conf 读取配置（全量）
  $0 ubuntu           # 本地全量构建
  $0 ubuntu incr      # 本地增量构建（日常迭代）
  $0 a53 incr test    # 交叉编译 + 增量 + 测试开关
  $0 remote           # 后台集成编译

产物：<build_dir>/<target>（ubuntu = build_ubuntu_linux/，交叉 = build_<mode>/）。
单入口注意：全库 target（壳子 + yxipc demo/自测）都编在同一个构建目录里，
跑产物认准上面的目录——不存在第二个产物目录。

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

# 构建（单入口，全量/增量二态）：
#   INCREMENTAL=ON 且目录已有缓存 → 校验缓存模式一致 → 保留目录重新 configure
#   （幂等，拾取 CMakeLists 的 target 变化）+ 增量 make；
#   否则（全量 / 首次）→ rm -rf 从零重建。
# 每条路径末尾都 make install（当前 install 规则未启用，no-op，保留流程对齐）。
# ⚠ EXPECTED_CACHE_MODE 由各模式分支在调用前设置（校验缓存归属，防"编错目录"
# 类混淆与 remote/SDK 配置污染——2026-12-15 单入口收敛的根除点）。
EXPECTED_CACHE_MODE=""
build() {
  local build_dir="$1"
  shift

  if [[ "$INCREMENTAL" == "ON" && -f "$build_dir/CMakeCache.txt" ]]; then
    if ! grep -q "CROSS_COMPILE_MODE:STRING=${EXPECTED_CACHE_MODE}" \
         "$build_dir/CMakeCache.txt" 2>/dev/null; then
      log_error "$build_dir 缓存的构建模式与本次($EXPECTED_CACHE_MODE)不一致"
      log_error "（可能被其它模式/SDK 配置污染）——请先跑一次全量（不带 incr）重建"
      exit 1
    fi
    cd "$build_dir"
    log_info "增量编译：保留 $build_dir，重新 configure（拾取 CMakeLists 变化）..."
    cmake "$@" ..
    local jobs
    jobs=$(get_job_count)
    log_info "开始增量编译，使用 $jobs 个并行任务..."
    make -j"$jobs"
    run_install_if_present
    return
  fi

  if [[ "$INCREMENTAL" == "ON" ]]; then
    log_info "$build_dir 无缓存，本次按全量初始化（下次 incr 起生效）"
  fi
  if [[ -d $build_dir ]]; then
    log_warn "$build_dir 已存在，将删除（全量模式）"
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

  run_install_if_present
}

# install 阶段：CMakeLists 的安装块当前整块注释（无 install 目标）——探测后跳过，
# 不让"No rule to make target 'install'"刷屏（阶段 4 打包启用 install 规则后自动恢复）
run_install_if_present() {
  if grep -q "^install:" Makefile 2>/dev/null; then
    log_info "执行 make install..."
    make install
  else
    log_info "install 规则未启用（CMakeLists 安装块注释中），跳过 make install"
  fi
}

#############################
#        主流程             #
#############################
# 参数解析：非 flag 的第一个参数 = 构建模式；incr/test = flag（顺序任意，可组合）。
# 只给 flag 不给模式（如 $0 incr）→ flags 生效 + 模式仍走 build.conf
MODE=""
TEST_FLAG="OFF"
INCREMENTAL="OFF"
if [[ $# -eq 0 ]]; then
  # 无参数模式：从配置文件读取
  log_info ">>> 配置文件模式"
  load_build_conf
else
  for arg in "$@"; do
    case "$arg" in
      incr) INCREMENTAL="ON" ;;
      test) TEST_FLAG="ON" ;;
      *)
        if [[ -z "$MODE" ]]; then
          MODE="$arg"
        else
          log_error "多余的参数: $arg（模式只能有一个，flags 只支持 incr/test）"
          usage
          exit 1
        fi
        ;;
    esac
  done

  if [[ -z "$MODE" ]]; then
    log_info ">>> 配置文件模式（flags: incr=$INCREMENTAL test=$TEST_FLAG）"
    load_build_conf
  else
    # 检查配置文件是否存在且目标平台不一致
    if [[ -f "$BUILD_CONF" ]]; then
      # 临时获取配置文件中的 BUILD_TARGET 用于比较
      conf_target=$(grep -E "^export BUILD_TARGET=" "$BUILD_CONF" 2>/dev/null | sed 's/^export BUILD_TARGET=//' | tr -d '"' | tr -d "'")
      if [[ -n "$conf_target" && "$conf_target" != "$MODE" ]]; then
        log_warn "配置文件 ($BUILD_CONF) 中 BUILD_TARGET='$conf_target' 与命令行参数 '$MODE' 不一致"
        log_warn "将使用命令行参数 '$MODE'，请手动输入 SDK 路径"
      fi
    fi

    # 命令行模式：默认交互式输入；环境变量显式传 SDK_PATH 时保留（CI/脚本调用：
    # SDK_PATH=/path ./build.sh imx9 跳过交互）。命令行模式不 load_build_conf，
    # 此处 SDK_PATH 非空必来自环境，不会被配置文件残留污染
    if [[ -z "${SDK_PATH:-}" ]]; then
      SDK_PATH=""
      TOOLCHAIN_SCRIPT=""
    fi
  fi
fi
# 配置文件模式（load_build_conf 已校验 BUILD_TARGET 非空合法）统一收口到 MODE
if [[ -z "$MODE" ]]; then
  MODE="$BUILD_TARGET"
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
      # 命令行模式：交互式输入（⚠ 主流程顶层非函数上下文，禁用 local）
      default_hint=""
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
    env_script=""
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
    EXPECTED_CACHE_MODE="$MODE" # 增量缓存校验：交叉模式缓存键 = 模式名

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
    set -e # 与交叉分支对称：编译/install 失败立即退出，不被 set +e 吞掉

    BUILD_DIR="build_ubuntu_linux"
    if [[ $TEST_FLAG == "ON" ]]; then
      BUILD_DIR="${BUILD_DIR}_bustest"
    fi
    EXPECTED_CACHE_MODE="ubuntu"

    CMAKE_ARGS=(-DCROSS_COMPILE_MODE=ubuntu)
    if [[ $TEST_FLAG == "ON" ]]; then
      CMAKE_ARGS+=(-DGDBUS_TEST_COMPILE=ON)
    fi

    build "$BUILD_DIR" "${CMAKE_ARGS[@]}"
    ;;

  server)
    log_info ">>> 安装到系统路径（/usr/lib, /usr/include）"
    log_warn "此模式需要 root 权限，将执行 sudo make install"
    set -e # 与交叉分支对称：编译/install 失败立即退出，不被 set +e 吞掉

    BUILD_DIR="build_server"
    if [[ $TEST_FLAG == "ON" ]]; then
      BUILD_DIR="${BUILD_DIR}_bustest"
    fi
    EXPECTED_CACHE_MODE="remote" # server 不传 CROSS_COMPILE_MODE，缓存里是 CMake 默认 remote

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

log_info ">>> 构建结束！产物：${BUILD_DIR}/<target>"
cat >&2 <<EOF

跑法速查（双进程 demo 需两个终端，先起服务端/转发端）：
  channel:     ./${BUILD_DIR}/channel_pub  ↔  ./${BUILD_DIR}/channel_sub
  rpc:         ./${BUILD_DIR}/rpc_server   ↔  ./${BUILD_DIR}/rpc_client
  signal:      ./${BUILD_DIR}/signal_listen ↔ ./${BUILD_DIR}/signal_notify
  blackboard:  ./${BUILD_DIR}/blackboard_creator ↔ ./${BUILD_DIR}/blackboard_opener
  转发:         ./${BUILD_DIR}/hub_fwd_hub  ↔  ./${BUILD_DIR}/hub_fwd_source
               （hub 先起 = 全额转发；source 先起 = 启动前几帧丢失，预期行为）
  自测:        ./${BUILD_DIR}/tlv_selftest（35 例）/ ./${BUILD_DIR}/hub_smoke（四路径）
               ./${BUILD_DIR}/blackboard_takeover_smoke（写端接续验收）
               ./${BUILD_DIR}/blackboard_health_smoke（写端心跳三态验收，~4s）
  发现(单进程): ./${BUILD_DIR}/discovery_list（造 3 服务→list/find 演示）
  基准:         ./${BUILD_DIR}/bench_blackboard_kkey [键数=512]
EOF
