# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## 项目概述

**interCore** 是 NXP S32G 车载处理器的中间件，负责以下通信：
- A53 核 (Application Processor - Linux)
- M7 核 (Real-time Processor - MCU)
- 通过 GDBus (D-Bus) 连接的各车载服务

## 构建命令

### Ubuntu 本地构建
```bash
mkdir -p build && cd build
cmake ..
make -j4
```
链接库：`glib-2.0 gio-2.0 gobject-2.0 ssl crypto data_operation confMMap`

### ARM 交叉编译 (目标板构建)
```bash
./build.sh
# 输入 SDK 路径: /home/yx/SDK/E541
```
- 使用 Yocto SDK 环境 (`environment-setup-cortexa53-crypto-fsl-linux`)
- 构建目录为 `build_arm/`
- 构建完成后自动 strip 二进制，并将源码 tar.gz 追加到二进制末尾（用于版本追溯）
- 链接库：`glib-2.0 gio-2.0 gobject-2.0 data_operation dl confMMap`（无 OpenSSL）

## 运行

### 前置条件
运行前需加载 IPCF 内核模块（`launch_intercore.sh` 会自动执行）：
```bash
insmod ipc-shm-dev.ko
insmod ipc-shm-sample.ko
```

### 手动运行
```bash
/oemapp/bin/intercore [OPTIONS]
```

### 命令行参数
| 选项 | 说明 |
|------|------|
| `-y on\|off` | 全部调试打印开关（非常消耗资源） |
| `-d on\|off` | GDBus 收发数据打印 |
| `-m on\|off` | MCU (M→A) 全通道数据打印 |
| `-b on\|off` | BCM 车控数据打印 |
| `-u on\|off` | 升级 (A→M) 数据打印 |
| `-c on\|off` | CAN/LIN 报文数据打印 |
| `-s on\|off` | DoIP 和 OTA SDU 数据打印 |
| `-p NUMBER` | 综合日志掩码（位或运算） |

### 日志掩码 (LogMask)
通过环境变量 `INTERCORE_LOG_LEVEL` 或 `-p` 选项设置：

| 掩码 | 十进制值 | 说明 |
|------|---------|------|
| LOG_DOIP | 1 | DoIP 数据 |
| LOG_PIN2_UPGRADE | 2 | Pin2 升级通道 |
| LOG_PIN3_CAN_LIN | 4 | Pin3 CAN/LIN 通道 |
| LOG_PIN4_SOA_AC_M | 8 | Pin4 SOA/AC/Main 通道 |
| LOG_PIN8_DIAG_OTA_SDU | 16 | Pin8 DIAG/OTA/SDU 通道 |
| LOG_PIN2_RAW | 32 | Pin2 原始数据 |
| LOG_PIN3_RAW | 64 | Pin3 原始数据 |
| LOG_PIN4_RAW | 128 | Pin4 原始数据 |
| LOG_PIN8_RAW | 256 | Pin8 原始数据 |
| LOG_CAN_FILE | 512 | CAN 文件打印 |
| LOG_CAN_FILE_RAW | 1024 | CAN 文件原始刷新数据 |
| LOG_PB_DATA_DEBUG | 2048 | PB 解析调试打印 |

日志级别由 `INTERCORE_LOG_LEVEL` 控制 (0=DEBUG, 1=INFO, 2=WARN, 3=ERROR)，日志输出由 `INTERCORE_LOG_MODE` 控制 (0=TTY, 1=syslog)。

### Systemd 服务
```bash
systemctl start intercore
# 服务配置: After=dbus-session.service, Restart=always
# 启动参数: -y off -p 256 -s on（即开启 Pin8 RAW 和 SDU 打印）
```

## 架构

### 目录结构

```
src/
├── Execution_Unit/      # 服务处理器（观察者模式）
├── Communication_Unit/  # GDBus 客户端/服务端 + M7-A53 IPCF 通信
│   └── GDBus/
│       └── Generate_gcode/  # GDBus XML 定义（自动生成 dbusinterface.hpp）
├── Data_Unit/          # 数据持久化 + 全局状态
├── Codec_Unit/         # Protocol Buffer (nanopb) 序列化
│   └── nanopb/         # nanopb 库及各通道编解码
└── Utility/            # 通用工具（日志、线程池、信号槽、环形缓冲）
inc/                    # 外部头文件 (json.hpp, CrashCatcher.h)
lib/                    # Ubuntu 构建依赖库
lib_arm/                # ARM 构建依赖库
config/                 # systemd 服务文件、启动脚本
```

### 核心组件

1. **DataExecuteManager** (`dataExecuteManager.h`) - 中央调度器（单例），实现观察者模式：
   - 从 GDBus 接收消息，分发到对应的 `AbstractService` 实现
   - 从 M7 IPCF 接收数据，通知注册的观察者处理
   - 管理线程安全的消息队列：`thread_safe_deque`（GDBus）和 `ThreadSafeRingBuffer`（IPCF）

2. **AbstractService** (`AbstractService.h`) - 服务处理器接口：
   - `handleServiceData()` - 处理 GDBus 请求（无返回/有返回）
   - `handleProcData()` - 处理 M7 上行数据
   - 通过 `m_service2IpcTable` 映射 GDBus 方法名到 IPC 协议类型

3. **commM7_*_IF** - M7-A53 IPCF 通道接口（继承 `Ibase_comm`）：
   - **Pin2** (`commM7_Upgrade_IF`) - 固件升级通道
   - **Pin3** (`commM7_CanData_IF`) - CAN/LIN 数据通道，环缓冲 112 帧
   - **Pin4** (`commM7_CarControl_IF`) - BCM/SOA/AC 车控通道，环缓冲 16 帧
   - **Pin8** (`commM7_Diag_IF`) - 诊断/OTA/SDU 通道，环缓冲 8 帧

4. **ParseM7Interface** (`dataParseMcu.h`) - nanopb 编解码核心：
   - `packDataCenter()` - 将 GDBus 数据打包为 nanopb 格式发送到 M7
   - `unpack_PbStream2Veclist/TLVString/pair` - 解析 M7 上行的 nanopb 数据
   - 支持 TLV 编码格式

5. **Global_Data** (`global_data.h`) - 全局状态（单例）：
   - 电源模式、MCU 唤醒/睡眠状态、看门狗计数器
   - CAN 消息聚合 (`ST_CanMessageCollection`)
   - `saveCanSig` 信号用于 CAN 帧持久化

6. **DataPersistenceManager** - CAN 数据文件持久化管理

### 通信流向

```
外部服务 ──GDBus──→ DataExecuteManager ──→ AbstractService.handleServiceData()
                                              ↓ ParseM7Interface.packDataCenter()
                                        commM7_*_IF.write() ──IPCF──→ M7 Core

M7 Core ──IPCF──→ commM7_*_IF.read() ──→ ThreadSafeRingBuffer
                  ↓ ParseM7Interface.parseData()
          DataExecuteManager.notifySpecificPinObserver()
                  ↓ AbstractService.handleProcData()
              对应业务处理 / GDBus signal 上报
```

### 线程模型 (main.cpp)

| 线程 | 入口 | 职责 |
|------|------|------|
| hsaeDBusServerLoop | `task2DBusServer` | GDBus 服务端消息处理循环 |
| hsaeDBusClientLoop | `task2DBusClient` | GDBus 客户端消息处理循环 |
| upgradeLoop | `task2M7Upgrade` | Pin2 升级通道 IPCF 读写 |
| pin3_CanDataReadLoop | `task2M7Uploadpin3Data` | Pin3 CAN/LIN 数据读写 |
| pin4_BcmReadLoop | `task2M7Uploadpin4Data` | Pin4 BCM 车控数据读写 |
| pin8_DiagReadLoop | `task2M7Uploadpin8Data` | Pin8 诊断数据读写 |
| sendBcmCarControlLoop | `Handle_CarControlService::sendBcmCarControl` | BCM 车控发送 |
| canSaveLoop | `DataPersistenceManager::task2CanDataSave` | CAN 数据文件保存 |
| checkSTRLoop | `handleSTR` | STR (Suspend-to-RAM) 处理 |
| 主线程 | `keepIpcfAlive` 循环 | IPCF 心跳 + SIGTERM 处理 |

### 设计模式

- **观察者模式**: `DataExecuteManager` 实现 `AbstractObserver`，各 `AbstractService` 作为观察者注册
- **信号/槽**: `HSignal<T>` 模板类，用于跨组件回调绑定（如 CAN 保存信号）
- **单例模式**: `DataExecuteManager`、`Global_Data`、`ParseM7Interface`、`Utility` 均使用 `getIns()` 单例
- **A53→M7 发送宏**: `A53_M7_TX_RETURN` / `A53_M7_TX_VOID` 封装 nanopb 打包 + IPCF 写入

### Protocol Buffer 定义

| Proto 文件 | 通道 | 用途 |
|-----------|------|------|
| `ipcl_a53.proto` | Pin2 | 升级数据 |
| `ipcf1.proto` | Pin3 | CAN/LIN 数据 |
| `ipcf2.proto` | Pin4 | BCM 车控 |
| `m2a_ipc_diag.proto` | Pin8 | 诊断/OTA/SDU |

## 代码风格

- `.clang-format` 基于 Google 风格，4 空格缩进，无 Tab
- C++17 标准
- 编译选项含 `-Werror=return-type`（所有函数必须返回值）
- 日志使用宏：`HS_LOG_DEBUG/INFO/WARNING/ERROR`，带掩码的调试使用 `HS_LOG_DEBUG_MASK(mask, ...)`

## 注意事项

1. **无单元测试** - 测试依赖实际硬件和调试日志
2. **GDBus 代码自动生成** - `dbusinterface.hpp` (~305KB) 由 `Generate_gcode/` 中的 XML 定义生成，不要手动修改
3. **GDBus 消息格式** - 消息通过 `DataOperation::SerializeMsg2()` 序列化，包含 msgId、groupId、receiverGroupId 头部
4. **看门狗机制** - `Global_Data::wdg` 数组监控各 IPCF 通道和解析线程的超时（`WdgChan` 枚举定义通道）
5. **电源管理** - 处理 STR (Suspend-to-RAM)，协调 A53/M7 核心休眠唤醒，通过共享内存地址 `0x240060xx` 同步状态
6. **IPCF 内核模块** - 目标板运行前需加载 `ipc-shm-dev.ko` 和 `ipc-shm-sample.ko`

## yxipc 命名规范（2026-12-25 yx 拍板，新代码强制）

完整规范：`~/Desktop/Tools/C++命名规范与SOLID设计原则.txt`（通用表 + 第五节项目落地条款）。核心条款：

- **casing**：yxipc 全库函数维持蛇形（历史一致性），通用规范的"函数小驼峰"在本项目豁免；新项目按通用规范；
- **可调用对象成员** = 语义 + `Callback` 后缀（如 `dispatchCallback` / `checkCallback`）——Callback 后缀是"可调用成员"的唯一标志，禁裸动词当成员名（反例已改：`RpcServerSlot::drain`/`HealthSlot::check`）；
- **回调三层对照**：注册点具名（`rpc_handler`，禁匿名裸 lambda 注册）→ Callbacks 结构 `on_` 前缀成员（on_sub_data/on_signal/on_lifecycle）→ 类型擦除槽位 `*Callback` 后缀成员；
- **一名一义红线**：同一个词不得在函数名/变量名/动作描述三种身份间混用（svc、drain 两案例）；
- **函数族形状一致性**：同族函数同构"动词 + 范围宾语"一个节奏（`drain_all_data_slots` / `drain_all_rpc_slots` / `check_all_health_slots`）；泛词（step 等）语义由调用点上下文自明不进名，同一概念在函数/结构/成员名中一个叫法；
- **局部 lambda**：≤3 行一次性内联豁免，超过提为具名局部（cb/handler）或具名函数；
- 集合成员复数+类型语义进名、禁自造缩写、`svc_opts`/`port_opts` 先例——沿用 2026-12-03 规范。
