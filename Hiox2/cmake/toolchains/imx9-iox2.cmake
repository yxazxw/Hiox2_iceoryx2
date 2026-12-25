# cmake/toolchains/imx9-iox2.cmake
# 供 iceoryx2 源码树交叉构建 aarch64 产物用的 toolchain 文件（imx9 SDK）。
# 完整构建流程（2026-12-23 实测通过，产物被 Hiox2 imx9 平台引用）：
#
#   source /home/yx/SDK/imx9/environment-setup-armv8a-poky-linux
#   rustup target add aarch64-unknown-linux-gnu          # 首次一次
#   export CARGO_TARGET_AARCH64_UNKNOWN_LINUX_GNU_LINKER=aarch64-poky-linux-gcc
#   export CARGO_TARGET_AARCH64_UNKNOWN_LINUX_GNU_RUSTFLAGS="-C link-arg=--sysroot=$SDKTARGETSYSROOT"
#   cmake -S <iceoryx2根> -B <iceoryx2根>/target/ff/cc-imx9/build \
#         -DCMAKE_TOOLCHAIN_FILE=<Hiox2根>/cmake/toolchains/imx9-iox2.cmake \
#         -DRUST_TARGET_TRIPLET=aarch64-unknown-linux-gnu -DBUILD_CXX=ON
#   cmake --build <iceoryx2根>/target/ff/cc-imx9/build --parallel <N>
#
# 产物（Hiox2 按 CROSS_COMPILE_MODE=imx9 引用）：
#   <build>/iceoryx2-cxx/libiceoryx2_cxx.a
#   <build>/rust/aarch64-unknown-linux-gnu/release/libiceoryx2_ffi_c.a
#   <build>/rust/aarch64-unknown-linux-gnu/release/iceoryx2-ffi-c-cbindgen/include/
#   <build>/generated/iceoryx2-cxx/include/
#
# 【两个踩过的坑，改动前必读】
# 1. poky SDK 的交叉 gcc 默认 sysroot 是占位符（-print-sysroot 输出 /not/exist），
#    链接必找不到 crti.o/crtn.o——必须显式传 --sysroot。但不能写成
#    CARGO_TARGET_..._LINKER="gcc --sysroot=..."（带参数）：rustc 会把整串当
#    单个可执行文件路径报 not found。正解 = linker 纯路径 + sysroot 走
#    RUSTFLAGS 的 -C link-arg（见上）。
# 2. 为什么不用 SDK 环境的 CC/CXX 环境变量喂 cmake：Yocto 脚本 export 的是带
#    参数的多词字符串，cmake 对 ENV{CXX} 只取整体当可执行文件路径——本文件
#    显式指纯路径编译器，架构/优化参数由下方 CMAKE_(C|CXX)_FLAGS 补齐。
# 3. RUST_TARGET_TRIPLET 必须传：iceoryx2 顶层 CMakeLists 靠它决定走
#    cargo --target=<triplet>（产物落 rust/<triplet>/，feature flags 与
#    native 默认一致：STD=ON/LOGGER_CONSOLE=ON/FLATBUFFERS=OFF）。

set(CMAKE_SYSTEM_NAME Linux)
set(CMAKE_SYSTEM_PROCESSOR aarch64)

set(CMAKE_C_COMPILER   aarch64-poky-linux-gcc)
set(CMAKE_CXX_COMPILER aarch64-poky-linux-g++)
set(CMAKE_AR           aarch64-poky-linux-ar)
set(CMAKE_RANLIB       aarch64-poky-linux-ranlib)
set(CMAKE_STRIP        aarch64-poky-linux-strip)

# SDKTARGETSYSROOT 由 source environment-setup-armv8a-poky-linux 提供
if(DEFINED ENV{SDKTARGETSYSROOT})
    set(CMAKE_SYSROOT $ENV{SDKTARGETSYSROOT})
else()
    message(FATAL_ERROR
        "SDKTARGETSYSROOT 未设置——请先 source imx9 SDK 环境脚本：\n"
        "  source /home/yx/SDK/imx9/environment-setup-armv8a-poky-linux")
endif()

# 与 SDK 环境脚本中的 CXX 标志保持一致（-fstack-protector-strong 由 SDK 默认带）
set(CMAKE_C_FLAGS   "-march=armv8-a+crc+crypto -mbranch-protection=standard -O2 -D_FORTIFY_SOURCE=2" CACHE STRING "" FORCE)
set(CMAKE_CXX_FLAGS "-march=armv8-a+crc+crypto -mbranch-protection=standard -O2 -D_FORTIFY_SOURCE=2" CACHE STRING "" FORCE)

# 交叉环境下阻止 cmake 链接测试程序（只编静态探测即可）
set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)
