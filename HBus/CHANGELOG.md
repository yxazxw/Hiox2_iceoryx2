# HBus 项目变更历史

本文档记录 HBus 项目的主要变更和重构历史。

## [2.1.0] - 2026-10-10

### CLI 测试功能完整修复

#### 修复的问题
1. **TestDemo 路径错误** - 移除不存在的 `release/` 子目录
2. **Client 线程同步问题** - 修复统计数据输出时的线程同步
3. **管道阻塞问题** ⭐ - 使用非阻塞 I/O 防止进程阻塞
4. **启动顺序错误** ⭐⭐⭐ - Client 必须先于 Server 启动以订阅信号
5. **测试判断标准不统一** - GUI/CLI 统一验证逻辑
6. **文件查找大小写敏感** - info 命令支持大小写不敏感查找

#### 技术改进
- 使用 `select.select()` 实时读取进程输出
- Client 先启动并等待 3 秒确保订阅完成
- Server 后启动，避免信号丢失
- 统一测试成功标准：`server_passed && client_passed && signal_match && method_match`

#### Python 3.8 兼容性
- 类型注解改用 `typing.Tuple/List/Dict` 兼容 Python 3.8
- PyQt5 成为可选依赖，CLI 模式无需 PyQt5
- Dummy QObject 类支持 `parent` 参数

**测试结果**：所有节点测试通过 ✓

---

## [2.0.0] - 2026-10-09

### 项目现代化重构

#### CMake 安装规则重构

**目标**：规范化库的安装和查找机制

**主要改进**：
- 添加 `install(TARGETS)` 规则，支持 `find_package(hbus)`
- 生成 `hbusConfig.cmake` 和 `hbusConfigVersion.cmake`
- 规范化头文件安装结构
- 支持 `HBUS_INSTALL_PREFIX` 自定义安装路径

**影响**：
- HBus 可作为独立库被其他项目使用
- TestDemo 改用 `find_package(hbus)` 而非硬编码路径
- 更好的跨平台支持

#### hbus_autogen 工具库名更新

**问题**：原库名 `hbus_autogen` 与工具可执行文件同名，导致冲突

**解决方案**：
```cmake
# 旧名称
add_library(hbus_autogen ...)

# 新名称
add_library(hbus_dbus_autogen ...)
set_target_properties(hbus_dbus_autogen PROPERTIES OUTPUT_NAME "hbus_autogen")
```

**结果**：
- 库文件：`libhbus_autogen.so`（保持不变）
- CMake target：`hbus_dbus_autogen`（避免冲突）
- 工具可执行文件：`hbus_autogen`（保持不变）

#### TestDemo find_package 迁移

**改进前**：
```cmake
include_directories(${CMAKE_SOURCE_DIR}/../GDBus)
link_directories(${CMAKE_BINARY_DIR}/../GDBus)
```

**改进后**：
```cmake
find_package(hbus REQUIRED)
target_link_libraries(Sever_demo PRIVATE hbus::hbus_dbus_autogen)
```

**优势**：
- 自动处理头文件路径和库链接
- 支持已安装的 HBus 库
- 更清晰的依赖关系

---

## [1.5.0] - 2026-10-08

### CLI 功能实现

**新增功能**：
- 命令行模式：`list`, `add`, `delete`, `test`, `info`
- 与 GUI 功能对等
- 支持静默模式 (`-q`) 和项目根目录指定

**实现细节**：
- 统一的 `CLICommands` 类处理所有 CLI 操作
- 复用 `BuildRunner` 和 `TestRunner` 核心逻辑
- 完整的参数验证和错误处理

**文档**：
- CLI_README.md - 功能说明
- CLI_USAGE.md - 使用指南
- CLI_DESIGN.md - 设计文档

---

## [1.0.0] - 2026-10-05

### 初始版本

**核心功能**：
- GDBus 封装和代码生成
- 节点管理工具（GUI）
- 基础的构建系统
- TestDemo 示例

**主要组件**：
- `GDBus/` - D-Bus 核心库
- `HBus_autoGen_tool/` - PyQt5 节点管理工具
- `TestDemo/` - Server/Client 示例
- `build.sh` - 构建脚本

---

## 技术债务和已知问题

### 已解决
- ✅ CMake 安装规则不规范 → 已规范化
- ✅ 库名冲突问题 → 已重命名
- ✅ CLI 测试管道阻塞 → 已修复
- ✅ CLI 测试启动顺序错误 → 已修复
- ✅ Python 3.8 兼容性 → 已支持

### 待改进
- [ ] 添加单元测试覆盖
- [ ] 改进错误处理和日志
- [ ] 支持更多平台（Android/QNX 完整测试）
- [ ] 性能优化和内存泄漏检查

---

## 贡献者

感谢所有为 HBus 项目做出贡献的开发者。

---

## 版本号说明

版本号格式：`MAJOR.MINOR.PATCH`

- **MAJOR**：不兼容的 API 变更
- **MINOR**：向后兼容的功能新增
- **PATCH**：向后兼容的问题修复
