# HBus 统一交叉编译 Toolchain

## 概述

`cross.cmake` 是 HBus 的唯一交叉编译 toolchain 文件，支持所有平台（a53、nad、bcm、remote、imx9）。

它替代了旧的 4 个独立 toolchain 文件（`a53.cmake`、`bcm.cmake`、`nad.cmake`、`remote.cmake`）。

## 用法

```bash
cmake -DCMAKE_TOOLCHAIN_FILE=cmake/toolchains/cross.cmake \
      -DCROSS_COMPILE_MODE=<platform> -DSDK_PATH=/path/to/sdk ..
```

`build.sh` 已集成此调用，通常不需要手动执行。

## 工作原理

### 执行时机

CMake 看到 `CMAKE_TOOLCHAIN_FILE` 变量后，在 `project()` 之前自动加载此文件。这保证了编译器在 CMake 探测编译器特性之前就设置完毕。

### 数据流

```
build.sh 传入参数:
  -DCMAKE_TOOLCHAIN_FILE=cmake/toolchains/cross.cmake
  -DCROSS_COMPILE_MODE=imx9
  -DSDK_PATH=/home/yx/SDK/imx9

cross.cmake 内部:
  1. 将 CROSS_COMPILE_MODE 和 SDK_PATH 导出为环境变量（供 try_compile 子进程使用）
  2. include(../platforms.cmake) → register_platform(imx9) → 填充 PLATFORM_* 变量
  3. 优先使用环境变量 CC/CXX（由 build.sh source environment-setup-* 设置）
     未设置时使用 platforms.cmake 中的默认路径
  4. 设置 CMAKE_SYSROOT、编译器、编译选项
  5. add_compile_definitions(CROSS_COMPILE_MODE=${PLATFORM_MODE_INT})
  6. add_compile_definitions(HSBUS_DBUS_SOCKET="${PLATFORM_DBUS_SOCKET}")
```

### 平台特定处理

| 特性 | 机制 |
|------|------|
| STAGING_DIR (NAD) | `PLATFORM_NEEDS_STAGING_DIR` → 自动设置 `STAGING_DIR` 环境变量 |
| Extra C flags | `PLATFORM_EXTRA_C_FLAGS` → 注入 CMAKE_C_FLAGS 和 CMAKE_CXX_FLAGS |
| Extra include dirs | `PLATFORM_EXTRA_INCLUDE_DIRS` → 在 Platform.cmake 的 `configure_platform()` 中处理 |
| D-Bus socket | `PLATFORM_DBUS_SOCKET` → `add_compile_definitions(HSBUS_DBUS_SOCKET=...)` |

## 新增平台

参见 `cmake/platforms.cmake` — 所有平台配置集中在此文件中。

以 `imx9` 为例：

```cmake
elseif(PLATFORM STREQUAL "imx9")
    set(PLATFORM_MODE_INT 4 PARENT_SCOPE)
    set(PLATFORM_ARCH "aarch64" PARENT_SCOPE)
    set(PLATFORM_IS_CROSS 1 PARENT_SCOPE)
    set(PLATFORM_SYSROOT_REL "sysroots/armv8a-poky-linux" PARENT_SCOPE)
    set(PLATFORM_TOOLCHAIN_PREFIX "aarch64-poky-linux" PARENT_SCOPE)
    set(PLATFORM_TOOLCHAIN_BIN_REL "sysroots/x86_64-pokysdk-linux/usr/bin/aarch64-poky-linux" PARENT_SCOPE)
    set(PLATFORM_DBUS_SOCKET "unix:path=/var/run/dbus/session_bus_socket" PARENT_SCOPE)
```

新增平台**不需要**修改 `cross.cmake` 和 `Platform.cmake`。
