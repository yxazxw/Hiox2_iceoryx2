# CLAUDE.md

本文件为 Claude Code (claude.ai/code) 在此代码库中工作提供指导。

## 编译命令

### 配置文件模式（推荐）

```bash
# 1. 复制示例配置文件
cp build.conf.example build.conf

# 2. 编辑配置文件，设置目标平台和 SDK 路径
vim build.conf

# 3. 运行编译（无需参数）
./build.sh
```

配置文件 `build.conf` 包含关键变量：
- `BUILD_TARGET`: 目标平台 (nad/a53/bcm/ubuntu/server/remote/imx9)
- `SDK_PATH`: SDK 根目录路径（交叉编译需要，ubuntu/server 忽略）
- `TOOLCHAIN_SCRIPT`: （已弃用）统一 toolchain `cross.cmake` 不再需要此变量

### 命令行模式

```bash
# 本地 Ubuntu 构建（开发/测试）
./build.sh ubuntu

# Ubuntu 构建，启用测试编译（启用 GDBUS_TEST 宏）
./build.sh ubuntu test

# NXP S32G A53 核心交叉编译（ARMv8-A）
./build.sh a53

# NAD 平台交叉编译（ARMv7-A）
./build.sh nad

# Broadcom 平台交叉编译（AArch64）
./build.sh bcm

# 后台集成交叉编译（与 a53 共享 E541 SDK）
./build.sh remote

# i.MX9 交叉编译（ARMv8-A + crypto）
./build.sh imx9

# 安装到系统路径（/usr/lib, /usr/include）
./build.sh server
```

**编译输出**: `libhbus-1.so` 共享库 + `dbusinterface.h` 公共头文件
**构建产物**: `build_<platform>/release/` 目录

对于交叉编译目标，构建脚本会交互式提示 SDK 路径。可以接受默认值或提供自定义路径。

## 代码架构

### 高层结构

HBus 是基于 GDBus 的 IPC 通信库，专为汽车嵌入式系统设计。它在 GLib 的 GDBus 之上提供统一的 C++ 适配层，抽象了 D-Bus 通信的复杂性。

**当前版本**: 3.03（在 `gdbusPlantform.h` 中定义为 `MY_MACRO_GDBUS_VERSION`）

**架构层次**:
```
应用层（用户代码）
    ↓
适配层（GDBusInterface_adapter 类 - dbusinterface.h）
    ↓
平台抽象层（AbstractGDBusInterface + 22 个节点类 - gdbusPlantform.h）
    ↓
GLib/GIO 层（glib-2.0, gio-2.0）
    ↓
D-Bus 系统总线
```

### 核心组件

**1. 公共 API** (`GDBus/dbusinterface.h`, `GDBus/dbusinterface.cpp`)
- `GDBusInterface_adapter` - 提供统一客户端/服务器接口的主类
- 单个类可同时作为客户端和服务器运行
- 所有通信通过基于字符串的序列化进行
- 使用 pimpl 惯式，`void* gdbusImpl` 指向具体节点实现

**2. 平台层** (`GDBus/Generate_gcode/gdbusPlantform.h`)
- `AbstractGDBusInterface` 基类，包含纯虚方法
- 22 个自动生成的节点类（每个服务节点一个），每个都是单例
- 通过 `str2Gvariant()` 和 `gvariant2str()` 实现 C++ 字符串与 GVariant 的类型转换
- 使用 `gdbus-codegen` 从 XML 定义生成

**3. 服务节点**（22 个预定义的汽车 ECU/服务）
- AUTOCORE, TELEMATICS, INTERCORE, HSM, LTE, GNSS, UPDATE, WIFI
- ENGINEERSERVER, DATASERVICE, LOGSERVICE, AUTOTEST, GB32960
- ADTransfer, Power, Diag, DOIPSERVICE, OTASERVICE, IPC, Camera, Hsbmcctl
- 另有 `TestObject` (hsaetest) 用于测试

每个节点类都使用 `std::call_once` 和 `getIns()` 静态方法遵循单例模式。

### 通信模式

**方法调用（客户端 -> 服务器）**:
```cpp
// 客户端
bool success;
std::string result = client.sync_call_ret_method("请求数据", &success);
client.sync_call_method("单向调用", &success);

// 服务器回调 - 无返回值的方法重载
server.register_method_cb([](std::string data) {
    // 处理请求，无返回值
});

// 服务器回调 - 有返回值的方法重载
server.register_method_cb([](std::string data) -> std::string {
    return "响应";
});
```

**信号广播（服务器 -> 多个客户端）**:
```cpp
// 服务器端
server.emit_signal("广播消息");

// 客户端回调
client.register_signal_cb([](std::string data) {
    // 处理信号
});
```

### 事件循环模型

每个 `GDBusInterface_adapter` 实例运行自己的 GLib 主事件循环：
- `server_init()` / `client_init()` - 初始化并向 D-Bus 注册
- `server_loop()` / `client_loop()` - 阻塞事件循环（通常在专用线程中运行）
- `server_check()` / `client_check()` - 检查事件循环是否正在运行
- `server_quit()` / `client_quit()` - 停止事件循环

**典型使用模式**:
```cpp
GDBusInterface_adapter server(HSAE_GDBUS_NODE_IPC);
server.register_method_cb([](std::string data) { /* 处理 */ });
server.server_init();

std::thread t([&]() { server.server_loop(); });
t.detach();
```

### 单例模式使用

所有节点类使用 `std::call_once` 进行线程安全的单例初始化：
```cpp
// 在 dbusinterface.cpp 构造函数中
nodeNameMap = {
    {HSAE_GDBUS_NODE_IPC, []() { return (void*)GDBusInterface_IPC::getIns(); }},
    // ... 其他节点
};
```

**重要提示**: 每个节点在每个进程中是单例的。不能在单个进程中创建同一节点类型的多个实例。

## 交叉编译

### 平台注册表（唯一数据源）

所有平台配置集中于 `cmake/platforms.cmake` — **新增平台只需修改这一个文件**。

`CROSS_COMPILE_MODE` 整数值分配：
- 模式 0 (ubuntu): 本地 x86_64 构建
- 模式 1 (a53/remote): ARMv8-A 交叉编译，共享 E541 SDK sysroot
- 模式 2 (nad): ARMv7-A 交叉编译，需要 STAGING_DIR
- 模式 3 (bcm): AArch64 交叉编译
- 模式 4 (imx9): i.MX9 ARMv8-A 交叉编译

### 统一 Toolchain

交叉编译使用统一的 `cmake/toolchains/cross.cmake`（替代了旧的 4 个独立 toolchain 文件）：
```bash
cmake -DCMAKE_TOOLCHAIN_FILE=cmake/toolchains/cross.cmake \
      -DCROSS_COMPILE_MODE=<platform> -DSDK_PATH=/path/to/sdk ..
```

`cross.cmake` 负责：
- 在 `project()` 之前设置编译器（满足 NAD 平台要求）
- 根据 `CROSS_COMPILE_MODE` 从 `platforms.cmake` 自动加载 sysroot/编译器前缀/extra flags
- NAD 平台的 `STAGING_DIR` 自动处理
- 通过 `add_compile_definitions` 传入 `CROSS_COMPILE_MODE` 和 `HSBUS_DBUS_SOCKET` 宏

### D-Bus 套接字路径

每个平台的 socket 路径在 `cmake/platforms.cmake` 的 `PLATFORM_DBUS_SOCKET` 字段定义，通过 CMake `add_compile_definitions(HSBUS_DBUS_SOCKET="...")` 传入代码，消除了 `dbusinterface.h` 中的硬编码 `#if(CROSS_COMPILE_MODE==1)` 分叉：
- a53/remote: `unix:path=/var/run/dbus/user_bus_socket`
- nad/bcm: `unix:path=/var/run/dbus/session_bus_socket`

### 新增目标平台

以新增 `imx9` 平台为例，需改 **3 个文件、4 处**。不需要新建任何文件。

#### 1. `cmake/platforms.cmake` — 核心（加 1 个 `elseif` 分支）

在 `register_platform()` 函数的 `else()` 之前插入：

```cmake
    elseif(PLATFORM STREQUAL "imx9")
        set(PLATFORM_MODE_INT 4 PARENT_SCOPE)                  # 新唯一整数值
        set(PLATFORM_ARCH "aarch64" PARENT_SCOPE)              # 目标架构
        set(PLATFORM_IS_CROSS 1 PARENT_SCOPE)                  # 是否交叉编译
        set(PLATFORM_SYSROOT_REL "sysroots/armv8a-poky-linux" PARENT_SCOPE)
        set(PLATFORM_TOOLCHAIN_PREFIX "aarch64-poky-linux" PARENT_SCOPE)
        set(PLATFORM_TOOLCHAIN_BIN_REL "sysroots/x86_64-pokysdk-linux/usr/bin/aarch64-poky-linux" PARENT_SCOPE)
        set(PLATFORM_DBUS_SOCKET "unix:path=/var/run/dbus/session_bus_socket" PARENT_SCOPE)
        # 可选字段:
        # set(PLATFORM_EXTRA_C_FLAGS "..." PARENT_SCOPE)       # 额外 C 编译选项
        # set(PLATFORM_NEEDS_STAGING_DIR 1 PARENT_SCOPE)       # 是否需要 STAGING_DIR
        # set(PLATFORM_EXTRA_INCLUDE_DIRS "..." PARENT_SCOPE)  # 额外头文件路径
```

**必填字段**：`PLATFORM_MODE_INT`、`PLATFORM_ARCH`、`PLATFORM_IS_CROSS`、`PLATFORM_SYSROOT_REL`、`PLATFORM_TOOLCHAIN_PREFIX`、`PLATFORM_TOOLCHAIN_BIN_REL`、`PLATFORM_DBUS_SOCKET`

**可选字段**：`PLATFORM_EXTRA_C_FLAGS`（ARMv7-A NEON 等特殊架构选项）、`PLATFORM_NEEDS_STAGING_DIR`（NAD 等需要 STAGING_DIR 的平台）、`PLATFORM_EXTRA_INCLUDE_DIRS`（remote 等需要额外 libc 头文件路径的平台）

#### 2. `build.sh` — 追加 4 处新平台名

| 位置 | 行号 | 改动 |
|---|---|---|
| `usage()` 的 Build modes 列表 | ~38 行 | 加 `  imx9     – i.MX9 交叉编译` |
| `load_build_conf()` 的 `case` 验证 | ~78 行 | 列表中加入 `|imx9` |
| 主流程 `case "$MODE" in` 的交叉编译列表 | ~196 行 | 列表中加入 `|imx9` |
| 交互式 `default_hint` case | ~206 行 | 加 `imx9) default_hint="/home/yx/SDK/imx9" ;;` |

#### 3. `build.conf.example` — 文档（加注释和示例）

在平台列表、SDK 路径注释和配置示例中加上 `imx9` 的说明。

#### 需改文件汇总

| 文件 | 改动 | 约行数 |
|---|---|---|
| `cmake/platforms.cmake` | 加 1 个 `elseif` 分支 | ~10 行 |
| `build.sh` | 追加 4 处平台名 | ~4 行 |
| `build.conf.example` | 注释和示例 | ~3 行 |

**不需要**新建 toolchain 文件，不需要改 `dbusinterface.h`、`CMakeLists.txt`、`Platform.cmake`。

#### `platforms.cmake` 与 `Platform.cmake` 的关系

两者都需要，但角色不同：

| 文件 | 角色 | 内容 |
|---|---|---|
| `platforms.cmake` | **数据层** | `register_platform()` 函数，只设置变量，不做任何配置操作 |
| `Platform.cmake` | **逻辑层** | `configure_platform()` 宏，调用 `register_platform()` 获取数据后，执行实际的 `include_directories()`、`set(CMAKE_CXX_FLAGS)`、`add_compile_definitions()` |

调用关系：
```
CMakeLists.txt  →  include(Platform.cmake)  →  configure_platform(MODE)
                        ↓
                  include(platforms.cmake)  →  register_platform(MODE)  →  返回 PLATFORM_* 变量
                        ↓
                  应用配置: include_directories()、set(CXX_FLAGS)、add_compile_definitions()

cross.cmake     →  include(platforms.cmake)  →  register_platform(MODE)    (独立引用，不经过 Platform.cmake)
```

`cross.cmake` 在 `project()` 之前执行，此时 `Platform.cmake` 还没加载，所以它独立 include `platforms.cmake` 读取数据。分开后新增平台只需改 `platforms.cmake` 一个数据文件，两个消费者自动生效。

## 添加新服务节点

要添加新服务节点（例如 "NEWSERVICE"）：

1. `GDBus/Generate_gcode/org.gtk.HSAEGDBus.NEWSERVICE.xml` 创建 XML 定义
   - 遵循现有模式：`TBOXMethod`（无返回值），`TBOXMethodRet`（有返回值），`TBOXSig`（信号）

2. 运行代码生成：
   ```bash
   cd GDBus/Generate_gcode
   ./autogen.sh
   ```

3. 在 `dbusinterface.h` 中添加节点 #define：
   ```cpp
   #define HSAE_GDBUS_NODE_NEWSERVICE "NEWSERVICE"
   ```

4. 在 `dbusinterface.cpp` 构造函数中添加节点名映射：
   ```cpp
   {HSAE_GDBUS_NODE_NEWSERVICE, []() { return (void*)GDBusInterface_NEWSERVICE::getIns(); }}
   ```

5. 重新构建

如果手动编辑 `gdbusPlantform.h`（v3.03 之前）的关键字符串替换：
- `GDBusInterface_Autocore` → `GDBusInterface_NEWSERVICE`
- `OrgGtkHSAEAUTOCORE` → `OrgGtkHSAENEWSERVICE`
- `_hsaeautocore_` → `_hsaenewservice_`

## 自动生成工具

HBus 提供了一个 GUI 工具用于管理 D-Bus 服务节点：

```bash
# 运行打包后的可执行文件
./hbus_autogen

# 或运行开发版本
cd HBus_autoGen_tool && python3 src/main.py
```

**功能**：
- 创建/删除服务节点
- 自动生成 XML 定义和 C++ 代码
- 编译和测试节点

工具基于 PyQt5，支持自动检测项目路径，可以管理所有 22 个预定义节点。

## 内存管理

**关键**: 内存泄漏修复（commit f39ce29）解决了 `ret_method_sync_call()` 中的泄漏问题。

**问题**: `g_variant_ref(gin)` 将引用计数增加到 2，但只调用了一次 `g_variant_unref()`。

**修复**: 在所有 22 个节点实现中移除了 `g_variant_ref()` 调用。

**编辑 `gdbusPlantform.h` 时注意**：
- 不要在 `gvariant2str()` 之前添加 `g_variant_ref()`
- 确保每个 `g_variant_new()` 都有对应的 `g_variant_unref()`
- 从 D-Bus 调用返回的 GVariant 引用计数初始为 1
- 对于 `str2Gvariant()`: 返回一个引用计数的 variant，必须 unref

## 类型系统

所有数据都序列化为 D-Bus 类型 `(ay)`（包含字节数组的结构体）。平台层处理：
- `str2Gvariant(string)` - 将 C++ 字符串转换为 GVariant `(ay)`
- `gvariant2str(GVariant*)` - 将 GVariant `(ay)` 转换为 C++ 字符串

`GDBusInterface_adapter` 的用户只处理 `std::string` - 类型转换在内部处理。

## 日志配置

由 `gdbusPlantform.h` 中的 `MY_MACRO_LOCAL_PRINT` 控制两种日志模式：
- `MY_MACRO_LOCAL_PRINT_SYS_LOG` (0): 通过 `hslogPrint_cb` 回调使用项目 syslog
- `MY_MACRO_LOCAL_PRINT_PURE_LOG` (1): 使用 `g_print()` 输出到标准输出
- `MY_MACRO_LOCAL_PRINT_NO_LOG` (2): 禁用日志

`register_hsaelogIf_cb()` 方法允许自定义日志处理。

## 版本配置

版本由 `MY_MACRO_GDBUS_VERSION` 宏控制（整数 = 版本 * 100）：
- 301 = v3.01
- 303 = v3.03（当前）

用于功能门控（例如，`async_call_method` 仅在 `MY_MACRO_GDBUS_VERSION > 300` 时可用）。

## 测试应用

`TestDemo/` 目录包含示例应用程序：
- `Sever_demo/`: 服务器端示例，独立 CMake 项目
- `Client_demo/`: 客户端示例，独立 CMake 项目

每个演示都有自己的 `build.sh` 和 `main.cpp`，展示了 HBus 的实际使用方式。

根目录的 `main.cpp` 包含基于 fork 的测试（父进程=服务器，子进程=客户端）。大部分代码在 `#if 0` 块中 - 测试框架似乎处于活跃开发状态。

通过 `./build.sh ubuntu test` 启用测试编译，设置 `GDBUS_TEST_COMPILE=ON`，定义 `GDBUS_TEST` 宏。

## 依赖

- **GLib 2.0+**: 核心数据结构，主事件循环
- **GIO 2.0+**: D-Bus 实现
- **gobject-2.0**: 对象系统
- **pthread**: 线程支持
- **OpenSSL**: MD5/加密函数（通过 Utility 模块）

## 工具模块

`Utility/` 目录提供支持功能：
- `Log/`: 日志框架，工厂模式（tty/syslog 输出）
- `CJSON/`: JSON 解析库
- `LogUtilE541.h/cpp`: 主日志实用程序，模块级分组
- `Utility.h/cpp`: CRC16, FCS, 十六进制转换，MD5, COBS 编码，IP 验证
- `HSignal.h`: 信号处理
- `threadpool.hpp`: 线程池实现

## 文档参考

- `HBUS_PROJECT_ANALYSIS.md` - 综合的英文文档
- `HBUS_PROJECT_ANALYSIS_CN.md` - 中文版本
- `GDBUS_TBOXMETHOD_RET_ISSUES.md` - 内存泄漏分析和修复详情
