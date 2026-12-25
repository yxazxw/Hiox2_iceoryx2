# hbus_autogen 工具库名更新

## 修改日期
2026-10-09

## 背景

主项目 HBus 的库名从 `libhbus-1.so` 统一修改为 `libhbus.so`（带版本号 `libhbus.so.3.4`），需要同步更新 `hbus_autogen` 工具中的查找逻辑。

## 修改内容

### 1. test_runner.py（测试运行器）

**文件路径**：`HBus_autoGen_tool/src/core/test_runner.py`

**修改位置**：第 430-462 行

#### 之前的逻辑

```python
# 根据版本判断路径
if main_build_config.build_dir == "build_ubuntu_linux":
    main_lib_path = self.project_root / main_build_config.build_dir / "release" / "libhbus-1.so"
else:
    main_lib_path = self.project_root / main_build_config.build_dir / "release" / "lib" / "libhbus-1.so"

# 复制到 TestDemo
demo_lib_path = demo_lib_dir / "libhbus-1.so"
shutil.copy2(actual_lib, demo_lib_path)
```

#### 修改后的逻辑

```python
# 统一从 release/lib/ 目录查找
main_lib_path = self.project_root / main_build_config.build_dir / "release" / "lib" / "libhbus.so"

# 使用 glob 查找实际的 .so.x.y 文件
lib_pattern = str(self.project_root / main_build_config.build_dir / "release" / "lib" / "libhbus*.so.*")
lib_files = glob.glob(lib_pattern)
if lib_files:
    actual_lib = Path(sorted(lib_files)[-1])  # 选择版本号最高的文件

# 复制实际文件（如 libhbus.so.3.4）
demo_lib_path = demo_lib_dir / actual_lib.name
shutil.copy2(actual_lib, demo_lib_path)

# 创建符号链接 libhbus.so -> libhbus.so.3.4
demo_symlink = demo_lib_dir / "libhbus.so"
demo_symlink.symlink_to(actual_lib.name)
```

### 2. main_window.py（主窗口）

**文件路径**：`HBus_autoGen_tool/src/ui/main_window.py`

**修改位置**：第 485-528 行

#### 修改内容

同样的逻辑改动：
- 统一从 `release/lib/` 目录查找
- 使用 `glob.glob()` 查找 `libhbus*.so.*` 实际文件
- 复制实际文件并创建符号链接

## 关键改进

### 1. 统一路径查找

**之前**：根据版本分支判断路径
- Original: `release/libhbus-1.so`
- BMC: `release/lib/libhbus-1.so`

**现在**：统一路径
- 所有版本: `release/lib/libhbus.so.x.y`

### 2. 自动版本检测

```python
lib_pattern = str(path / "libhbus*.so.*")
lib_files = glob.glob(lib_pattern)
if lib_files:
    actual_lib = Path(sorted(lib_files)[-1])  # 自动选择最新版本
```

**优势**：
- ✅ 自动适配版本号变化（3.4 → 3.5 不需要修改代码）
- ✅ 通过排序选择最高版本

### 3. 符号链接管理

```python
# 创建符号链接 libhbus.so -> libhbus.so.3.4
symlink_path = demo_lib_dir / "libhbus.so"
if symlink_path.exists() or symlink_path.is_symlink():
    symlink_path.unlink()
symlink_path.symlink_to(actual_lib.name)
```

**作用**：
- 兼容使用 `libhbus.so` 链接的代码
- 符合 Linux 共享库的标准命名规范

## 库文件命名规范

### 标准 Linux 共享库命名

```
libhbus.so.3.4      # 实际文件（完整版本号）
libhbus.so.3   →    # SOVERSION 符号链接（主版本号）
libhbus.so     →    # 开发符号链接（无版本号）
```

### 主项目生成的文件

**CMakeLists.txt 配置**：
```cmake
set_target_properties(hbus PROPERTIES
    VERSION 3.04           # 完整版本号
    SOVERSION 3            # 主版本号
    OUTPUT_NAME "hbus"     # 库名（不带 -1 后缀）
)
```

**安装后的结果**：
```
build_ubuntu_linux/release/lib/
├── libhbus.so.3.4         # 实际文件
├── libhbus.so.3 -> libhbus.so.3.4
└── libhbus.so -> libhbus.so.3
```

### TestDemo 复制的文件

```
TestDemo/Sever_demo/lib/
├── libhbus.so.3.4         # 复制的实际文件
└── libhbus.so -> libhbus.so.3.4   # hbus_autogen 创建的符号链接
```

## 向后兼容性

### 旧的 CMakeLists.txt（使用硬编码库名）

```cmake
target_link_libraries(Sever_demo pthread hbus-1 dl resolv)
```

**问题**：会查找 `libhbus-1.so`，但现在库名是 `libhbus.so`

**解决方案**：已在 TestDemo 的 CMakeLists.txt 中修改为：
```cmake
target_link_libraries(Sever_demo pthread hbus::hbus dl resolv)
```

### 新的 CMakeLists.txt（使用 find_package）

```cmake
find_package(hbus 3.4 REQUIRED)
target_link_libraries(Sever_demo hbus::hbus)
```

**优势**：
- 自动查找正确的库文件（无论名字是什么）
- 自动包含头文件路径
- 不受库名变化影响

## 测试验证

### 1. 检查库文件是否存在

```bash
ls -lh build_ubuntu_linux/release/lib/libhbus*
```

**预期输出**：
```
lrwxrwxrwx 1 yx yx   16 Oct  9 libhbus.so -> libhbus.so.3
lrwxrwxrwx 1 yx yx   20 Oct  9 libhbus.so.3 -> libhbus.so.3.4
-rwxr-xr-x 1 yx yx 2.6M Oct  9 libhbus.so.3.4
```

### 2. 测试 hbus_autogen 工具

```bash
cd HBus
./hbus_autogen  # 运行 GUI 工具

# 在工具中：
# 1. 点击 "Build" 编译主项目
# 2. 点击 "Test" 测试某个节点
```

**预期日志**：
```
[Build] Synced libhbus.so.3.4 to Sever_demo/lib/
[Build] Synced libhbus.so.3.4 to Client_demo/lib/
[Build] Recompiling Sever_demo...
[Build] Sever_demo compiled successfully.
```

### 3. 检查 TestDemo 的库文件

```bash
ls -lh TestDemo/Sever_demo/lib/
```

**预期输出**：
```
-rwxr-xr-x 1 yx yx 2.6M Oct  9 libhbus.so.3.4
lrwxrwxrwx 1 yx yx   18 Oct  9 libhbus.so -> libhbus.so.3.4
```

## 迁移检查清单

- [x] 修改 `test_runner.py` 的库查找逻辑
- [x] 修改 `main_window.py` 的库复制逻辑
- [x] 使用 `glob.glob()` 自动查找版本号
- [x] 创建符号链接 `libhbus.so`
- [x] 验证所有 `hbus-1` 引用已删除
- [ ] 测试 hbus_autogen GUI 工具
- [ ] 测试完整的 Build → Test 流程

## 注意事项

### 1. TestDemo 现在使用 find_package - lib 目录已废弃

虽然 `hbus_autogen` 仍然复制库文件到 `TestDemo/*/lib/` 目录，但 TestDemo 的 CMakeLists.txt 已经改用 `find_package(hbus)`，**不再依赖这些复制的文件**。

**重要变化**：
- ✅ TestDemo 现在通过 `find_package(hbus)` 自动查找库
- ✅ 使用 `hbus::hbus` IMPORTED target 链接
- ✅ 不再需要 `lib/`、`lib_arm/`、`lib_arm_nad/` 目录
- ⚠️ `hbus_autogen` 的复制逻辑保留仅为向后兼容

**可以安全删除的目录**：
```bash
cd TestDemo/Client_demo
rm -rf lib lib_arm lib_arm_nad

cd ../Sever_demo
rm -rf lib lib_arm lib_arm_nad
```

**删除原因**：
- 这些目录包含旧的 `libhbus-1.so`（已过时）
- CMakeLists.txt 不再引用这些目录
- 节省约 10+ MB 磁盘空间
- 避免误用旧版本库

**未来计划**：
考虑在 `hbus_autogen` 的 `test_runner.py` 中完全移除库复制逻辑（第 431-462 行），因为 TestDemo 已经不需要了。

### 2. 符号链接在 Windows 上的兼容性

如果在 Windows 上运行，符号链接创建可能失败。可以考虑：
- 捕获异常并忽略
- 或者直接复制文件而不创建符号链接

### 3. 版本号管理

当主项目版本号从 3.04 升级到 3.05 或 4.00 时：
- ✅ `glob.glob()` 会自动找到新版本
- ✅ 不需要修改 `hbus_autogen` 代码
- ✅ 符号链接会正确指向新版本

## 总结

这次修改将 `hbus_autogen` 工具中的库名从 `libhbus-1.so` 更新为 `libhbus.so`（带版本号），并改进了库文件查找逻辑：

1. ✅ 统一路径：所有版本都从 `release/lib/` 查找
2. ✅ 自动版本检测：使用 `glob.glob()` 自动适配版本号变化
3. ✅ 符号链接管理：创建标准的 Linux 共享库符号链接
4. ✅ 向后兼容：保留复制逻辑，但 TestDemo 已改用 `find_package`

工具现在能够正确处理新的库命名规范，并且更加健壮和易于维护。
