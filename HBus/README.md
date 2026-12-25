# HBus - D-Bus 服务框架

HBus 是一个基于 GDBus 的 D-Bus 服务框架，用于构建进程间通信（IPC）应用。

## 项目结构

```
HBus/
├── GDBus/                  # GDBus 核心库和生成的代码
├── Utility/                # 工具类和辅助函数
├── TestDemo/               # 测试示例（Server/Client）
├── HBus_autoGen_tool/      # 节点管理工具（GUI + CLI）
├── cmake/                  # CMake 工具链和配置
└── build.sh                # 构建脚本
```

## 快速开始

### 1. 构建项目

```bash
# 配置构建选项（可选）
vim build.conf

# 执行构建
./build.sh
```

### 2. 使用节点管理工具

```bash
# 查看所有节点
./hbus_autogen list

# 查看节点详情
./hbus_autogen info HSM

# 测试节点
./hbus_autogen test HSM

# 启动 GUI（需要 PyQt5）
./hbus_autogen
```

详细使用说明请参考：[hbus_autogen节点管理工具使用说明.md](./hbus_autogen节点管理工具使用说明.md)

### 3. 运行测试示例

```bash
# 启动 Server
./build_ubuntu_linux/Sever_demo HSM

# 启动 Client（另一个终端）
./build_ubuntu_linux/Client_demo HSM
```

## 核心功能

### D-Bus 节点管理
- **自动代码生成**：从 XML 定义生成 D-Bus 接口代码
- **节点注册管理**：统一管理所有服务节点
- **测试工具**：自动化测试 Server/Client 通信

### 构建系统
- **CMake 构建**：现代化 CMake 配置
- **find_package 支持**：可作为库被其他项目使用
- **多平台支持**：Linux Ubuntu/Android/QNX

## 环境要求

### 运行环境
- Linux 系统（Ubuntu 20.04+）
- GLib 2.0 / GIO 2.0
- D-Bus 服务

### 开发环境
- CMake 3.10+
- GCC/G++ 或 Clang
- pkg-config

### 节点管理工具（可选）
- **GUI 模式**：需要 Python 3.8+ 和 PyQt5
- **CLI 模式**：仅需要 Python 3.8+

## 文档

- **[CLAUDE.md](./CLAUDE.md)** - Claude AI 工作指南
- **[CHANGELOG.md](./CHANGELOG.md)** - 项目变更历史
- **[hbus_autogen节点管理工具使用说明.md](./hbus_autogen节点管理工具使用说明.md)** - 工具用户手册（中文）
- **[HBus_autoGen_tool/](./HBus_autoGen_tool/)** - 工具详细文档

## 主要特性

### 1. 声明式节点定义
通过 XML 文件定义 D-Bus 接口，自动生成实现代码：

```xml
<node>
  <interface name="org.gtk.HSAEGDBus.HSM">
    <method name="HSMMethod">
      <arg type="s" name="input" direction="in"/>
      <arg type="s" name="output" direction="out"/>
    </method>
    <signal name="HSMSig">
      <arg type="s" name="data"/>
    </signal>
  </interface>
</node>
```

### 2. 统一的节点管理
- 添加/删除节点
- 查看节点状态
- 自动代码生成和注册

### 3. 完整的测试框架
- 自动启动 Server/Client
- 实时捕获输出
- 验证信号和方法调用统计

## 许可证

[在此添加许可证信息]

## 贡献

欢迎提交 Issue 和 Pull Request。

## 联系方式

[在此添加联系方式]
