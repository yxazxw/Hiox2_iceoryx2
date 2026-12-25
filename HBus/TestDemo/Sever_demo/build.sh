#!/usr/bin/env bash
# 严苛模式（Bash 3.x 兼容）
set -eo pipefail

readonly SCRIPT_NAME=$(basename "$0")

readonly RED='\033[31m'
readonly GREEN='\033[32m'
readonly YELLOW='\033[33m'
readonly NC='\033[0m'

log_info()  { printf "${GREEN}[INFO]${NC} %s\n" "$*" >&2; }
log_warn()  { printf "${YELLOW}[WARN]${NC} %s\n" "$*" >&2; }
log_error() { printf "${RED}[ERROR]${NC} %s\n" "$*" >&2; }

usage() {
cat <<EOF
Usage: $0 <nad|a53|bcm|imx9|ubuntu|server> [test] [--valgrind|-v]

Examples:
  $0 nad
  $0 ubuntu test --valgrind

Tips:
  - 也可以通过环境变量 USE_VALGRIND=1 打开 Valgrind 友好编译。
  - 设置 INSTALL_PREFIX=/path/to/dir 可覆盖默认安装路径。
EOF
}

ask_and_confirm() {
  local msg="$1" default="$2" input confirm
  read -rp "$msg" input >&2
  if [[ -z $input ]]; then
    input="$default"
    log_info "输入为空，使用默认路径：$default"
  else
    log_info "您输入的目录是: $input"
  fi
  echo >&2
  read -rp "确认完整路径:$input , 输入 'y' 继续: " -n 1 confirm >&2
  echo >&2
  confirm=$(echo "$confirm" | tr '[:upper:]' '[:lower:]')
  [[ $confirm == "y" ]] || { log_error "输入不是 'y'，脚本退出。"; exit 1; }
  echo "$input"
}

get_job_count() {
  if command -v nproc &>/dev/null; then
    nproc
  elif command -v sysctl &>/dev/null; then
    sysctl -n hw.ncpu 2>/dev/null || echo 4
  else
    echo 4
  fi
}

build() {
  local build_dir="$1"; shift
  if [[ -d $build_dir ]]; then
    log_warn "$build_dir 已存在，将删除"
    rm -rf "$build_dir"
  fi
  mkdir -p "$build_dir"
  pushd "$build_dir" >/dev/null

  local cmake_args=("$@")
  if [[ -n ${INSTALL_PREFIX:-} ]]; then
    cmake_args+=("-DCMAKE_INSTALL_PREFIX=${INSTALL_PREFIX}")
    log_info "安装前缀：${INSTALL_PREFIX}"
  fi

  log_info "cmake 配置：${cmake_args[*]}"
  cmake "${cmake_args[@]}" ..
  local jobs
  jobs=$(get_job_count)
  log_info "开始编译，使用 $jobs 个并行任务..."
  make -j"$jobs"
  log_info "执行 make install..."
  make install

  popd >/dev/null
}

if [[ $# -eq 0 ]]; then
  usage
  exit 1
fi

MODE="$1"
shift
TEST_FLAG="OFF"
VALGRIND_FLAG="OFF"

while [[ $# -gt 0 ]]; do
  case "$1" in
    test)
      TEST_FLAG="ON"
      ;;
    -v|--valgrind)
      VALGRIND_FLAG="ON"
      ;;
    *)
      log_error "Invalid option: $1"
      usage
      exit 1
      ;;
  esac
  shift
done

if [[ ${USE_VALGRIND:-} == "1" ]]; then
  VALGRIND_FLAG="ON"
fi

# 兼容旧行为：在交叉编译时询问路径
set +e
case "$MODE" in
  nad|a53|bcm|imx9)
    log_info ">>> 交叉编译模式：${MODE^^}"
    # 默认路径（可按需修改）
    declare -A DEFAULT_SDK=( [nad]="/home/yx/SDK/ag35New" [a53]="/home/yx/SDK/E541" [imx9]="/home/yx/SDK/imx9" )
    declare -A TOOLCHAIN=( [nad]="ql-ol-extsdk-quectel_ag35-xxt_r01a02_sdk/ql-sysroots" [a53]="environment-setup-cortexa53-crypto-fsl-linux" [bcm]="environment-setup-aarch64-none-linux-gnu" [imx9]="environment-setup-armv8a-poky-linux" )

    SDK_DIR=$(ask_and_confirm "请输入 工具链所在目录: " "${DEFAULT_SDK[$MODE]}")

    if [[ $MODE == "nad" ]]; then
      export STAGING_DIR="$SDK_DIR/${TOOLCHAIN[$MODE]}"
      SYSROOT="$STAGING_DIR"
    else
      source "$SDK_DIR/${TOOLCHAIN[$MODE]}"
      if [[ $? -ne 0 ]]; then
        log_error "无法 source 工具链脚本: $SDK_DIR/${TOOLCHAIN[$MODE]}"
        exit 1
      fi
      # 从 environment-setup 脚本中提取 SDKTARGETSYSROOT
      # 各平台 sysroot 路径不同，不能硬编码
      if [[ -n "${SDKTARGETSYSROOT:-}" ]]; then
        SYSROOT="$SDKTARGETSYSROOT"
      elif [[ $MODE == "bcm" ]]; then
        SYSROOT="$SDK_DIR/aarch64-none-linux-gnu"
      else
        SYSROOT="$SDK_DIR/sysroots/cortexa53-crypto-fsl-linux"
      fi
    fi

    BUILD_DIR="build_${MODE}"
    if [[ $TEST_FLAG == "ON" ]]; then
      BUILD_DIR="${BUILD_DIR}_bustest"
    fi
    if [[ $VALGRIND_FLAG == "ON" ]]; then
      BUILD_DIR="${BUILD_DIR}_valgrind"
    fi

    CMAKE_ARGS=(-DCROSS_COMPILE_MODE="$MODE" -DSYSROOT_DIR="$SYSROOT")
    if [[ $TEST_FLAG == "ON" ]]; then
      CMAKE_ARGS+=(-DGDBUS_TEST_COMPILE=ON)
    fi
    if [[ $VALGRIND_FLAG == "ON" ]]; then
      log_info "启用 Valgrind 友好编译"
      CMAKE_ARGS+=(-DUSE_VALGRIND_BUILD=ON)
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
    if [[ $VALGRIND_FLAG == "ON" ]]; then
      BUILD_DIR="${BUILD_DIR}_valgrind"
    fi
    CMAKE_ARGS=(-DCROSS_COMPILE_MODE=ubuntu)
    if [[ $TEST_FLAG == "ON" ]]; then
      CMAKE_ARGS+=(-DGDBUS_TEST_COMPILE=ON)
    fi
    if [[ $VALGRIND_FLAG == "ON" ]]; then
      log_info "启用 Valgrind 友好编译"
      CMAKE_ARGS+=(-DUSE_VALGRIND_BUILD=ON)
    fi
    build "$BUILD_DIR" "${CMAKE_ARGS[@]}"
    ;;

  server)
    log_info ">>> 安装到系统路径（/usr）"
    log_warn "此模式需要 root 权限，将执行 sudo make install"
    BUILD_DIR="build_server"
    if [[ $TEST_FLAG == "ON" ]]; then
      BUILD_DIR="${BUILD_DIR}_bustest"
    fi
    if [[ $VALGRIND_FLAG == "ON" ]]; then
      BUILD_DIR="${BUILD_DIR}_valgrind"
    fi
    CMAKE_ARGS=(-DCMAKE_INSTALL_PREFIX=/usr)
    if [[ $TEST_FLAG == "ON" ]]; then
      CMAKE_ARGS+=(-DGDBUS_TEST_COMPILE=ON)
    fi
    if [[ $VALGRIND_FLAG == "ON" ]]; then
      log_info "启用 Valgrind 友好编译"
      CMAKE_ARGS+=(-DUSE_VALGRIND_BUILD=ON)
    fi
    build "$BUILD_DIR" "${CMAKE_ARGS[@]}"
    ;;

  *)
    log_error "Invalid option: $MODE"
    usage
    exit 1
    ;;
esac

log_info ">>> 构建完成！"



