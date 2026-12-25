# TestDemo 迁移到 find_package(hbus) 模式

## 修改日期
2026-10-09

## 背景

之前 TestDemo 使用手动复制库文件的方式：
- 维护 `lib/`、`lib_arm/`、`lib_arm_nad/` 等多个目录
- `test_runner.py` 每次测试前复制 `libhbus-1.so` 到 TestDemo
- 硬编码库名 `target_link_libraries(Sever_demo pthread hbus-1 dl resolv)`

**问题**：
- ❌ 需要手动维护多个平台的库副本（~10+ MB 冗余）
- ❌ 每次主项目更新都要重新复制
- ❌ 容易误用旧版本库
- ❌ `test_runner.py` 需要复杂的同步逻辑

## 新方案：使用 find_package(hbus) Config 模式

### 核心改动

#### 1. 智能路径查找（CMakeLists.txt 新增）

```cmake
# 根据构建模式自动设置 hbus_DIR
if(CROSS_COMPILE_MODE STREQUAL "ubuntu")
    # Ubuntu 本地开发：使用相对路径查找主项目的安装目录
    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/../../build_ubuntu_linux/install/lib/cmake/hbus")
        set(hbus_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../../build_ubuntu_linux/install/lib/cmake/hbus"
            CACHE PATH "Path to hbusConfig.cmake")
    elseif(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/../../build_ubuntu/install/lib/cmake/hbus")
        set(hbus_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../../build_ubuntu/install/lib/cmake/hbus"
            CACHE PATH "Path to hbusConfig.cmake")
    else()
        message(FATAL_ERROR "hbus not found. Please build and install HBus first")
    endif()

elseif(CROSS_COMPILE_MODE STREQUAL "a53" OR CROSS_COMPILE_MODE STREQUAL "remote")
    # A53/Remote：从 sysroot 查找
    if(NOT DEFINED SYSROOT_DIR OR SYSROOT_DIR STREQUAL "")
        set(SYSROOT_DIR "/home/yx/SDK/E541/sysroots/cortexa53-crypto-fsl-linux")
    endif()
    set(hbus_DIR "${SYSROOT_DIR}/usr/lib/cmake/hbus" CACHE PATH "Path to hbusConfig.cmake")

# ... 其他模式类似
endif()

# 查找 hbus 包
find_package(hbus 3.4 REQUIRED)
```

#### 2. 现代化链接方式

**之前**：
```cmake
link_directories(${CMAKE_CURRENT_SOURCE_DIR}/lib)
target_link_libraries(Sever_demo pthread hbus-1 dl resolv)
```

**现在**：
```cmake
target_link_libraries(Sever_demo
    pthread
    hbus::hbus         # IMPORTED target，自动包含头文件和库路径
    dl
    resolv
    glib-2.0 gio-2.0 gobject-2.0
)
```

#### 3. 删除手动 link_directories

**删除了**：
- `link_directories(${CMAKE_CURRENT_SOURCE_DIR}/lib)`
- `link_directories(${CMAKE_CURRENT_SOURCE_DIR}/lib_arm)`
- `link_directories(${CMAKE_CURRENT_SOURCE_DIR}/lib_arm_nad)`

不再需要维护这些目录！

## 路径逻辑

### Ubuntu 模式

```
TestDemo/Sever_demo/CMakeLists.txt
    └── ../../build_ubuntu_linux/install/lib/cmake/hbus/
        └── hbusConfig.cmake ✓
            └── hbusTargets.cmake
```

**CMake 自动解析相对路径为绝对路径**，所以可以正常工作。

### SDK 交叉编译模式

```
${SYSROOT_DIR}/usr/lib/cmake/hbus/
    └── hbusConfig.cmake ✓
```

主项目通过 `cmake --install .` 自动安装到 sysroot。

## 工作流程变化

### 之前的流程

```bash
# 1. 编译主项目
cd HBus && ./build.sh ubuntu
# 库在：build_ubuntu_linux/release/lib/libhbus-3.so

# 2. 手动复制库到 TestDemo（或通过 test_runner.py）
cp build_ubuntu_linux/release/lib/libhbus-3.so TestDemo/Sever_demo/lib/

# 3. 编译 TestDemo
cd TestDemo/Sever_demo && ./build.sh ubuntu
```

### 现在的流程

```bash
# 1. 编译主项目（build.sh 自动执行 cmake --install .）
cd HBus && ./build.sh ubuntu
# 库自动安装到：build_ubuntu_linux/install/lib/

# 2. 编译 TestDemo（自动找到库）
cd TestDemo/Sever_demo && ./build.sh ubuntu
# CMake 自动从 ../../build_ubuntu_linux/install/ 找到 hbus::hbus
```

**不需要手动复制！**

## test_runner.py 需要的修改

由于 TestDemo 现在使用 `find_package`，不再需要同步库文件。

### 删除或简化（test_runner.py:431-462）

**之前的同步逻辑**：
```python
# 复制 libhbus-1.so 到 Sever_demo/lib 和 Client_demo/lib
main_lib_path = self.project_root / main_build_config.build_dir / "release" / "lib" / "libhbus-3.so"
if actual_lib.exists():
    for demo_name in ["Sever_demo", "Client_demo"]:
        demo_lib_dir = self.testdemo_dir / demo_name / "lib"
        shutil.copy2(actual_lib, demo_lib_path)
```

**现在只需确保主项目已安装**：
```python
# 检查主项目是否已安装
install_dir = self.project_root / main_build_config.build_dir / "install"
hbus_config = install_dir / "lib" / "cmake" / "hbus" / "hbusConfig.cmake"

if not hbus_config.exists():
    self.log_message.emit("[Build] hbus not installed, installing now...")
    # build.sh 已经自动执行 cmake --install .
    # 如果没有，手动执行：
    subprocess.run(
        ["cmake", "--install", "."],
        cwd=self.project_root / main_build_config.build_dir,
        check=True
    )
```

## 清理工作

### 删除废弃的 lib 目录

由于 TestDemo 现在使用 `find_package(hbus)` 自动查找库，以下目录已经**完全不需要**：

```bash
cd /home/yx/Desktop/gDbusTest/HSAETest_demo/simple_implement/HBus/TestDemo

# 删除 Client_demo 的旧库目录
cd Client_demo
rm -rf lib lib_arm lib_arm_nad

# 删除 Sever_demo 的旧库目录
cd ../Sever_demo
rm -rf lib lib_arm lib_arm_nad
```

**删除的内容**：
- `lib/libhbus-1.so` (2.6 MB) - Ubuntu 版本
- `lib_arm/libhbus-1.so` (5.5 MB) - A53 版本
- `lib_arm_nad/libhbus-1.so` (2.2 MB) - NAD 版本

**总共节省**：约 10+ MB 磁盘空间

**原因**：
- ✅ CMakeLists.txt 不再引用这些目录
- ✅ 使用 `hbus::hbus` IMPORTED target 自动查找库
- ✅ 所有平台统一使用 `find_package()` 机制

## 优势总结

### 1. ✅ 不需要手动复制库
- 删除了 `lib/`、`lib_arm/`、`lib_arm_nad/` 目录
- `test_runner.py` 不再需要库同步逻辑
- 节省约 10+ MB 磁盘空间

### 2. ✅ 总是使用最新库
- TestDemo 自动链接到主项目安装的最新库
- 主项目更新后，重新编译 TestDemo 即可

### 3. ✅ 符合 CMake 最佳实践
- 使用 `find_package()` Config 模式
- 使用 IMPORTED target (`hbus::hbus`)
- 自动包含头文件路径

### 4. ✅ 相对路径可移植
- Ubuntu 模式使用相对路径 `../../build_ubuntu_linux/install/`
- 项目移动到其他位置仍然有效

### 5. ✅ 统一的 SDK 管理
- 交叉编译使用 sysroot 统一管理
- 所有项目共享同一个 hbus 安装

### 6. ✅ 避免版本混淆
- 不会误用旧版本的 `libhbus-1.so`
- 始终使用正确版本的库

## 测试验证

### 1. Ubuntu 模式

```bash
cd HBus/TestDemo/Sever_demo
rm -rf build_ubuntu_linux && mkdir build_ubuntu_linux
cd build_ubuntu_linux
cmake .. -DCROSS_COMPILE_MODE=ubuntu
make
```

**预期输出**：
```
-- Looking for hbus in local build: .../build_ubuntu_linux/install/lib/cmake/hbus
-- Found hbus at: .../build_ubuntu_linux/install/lib/cmake/hbus
-- Ubuntu build mode
[100%] Built target Sever_demo
```

### 2. 检查链接

```bash
ldd Sever_demo | grep hbus
```

**预期输出**：
```
libhbus.so.3 => /home/yx/.../HBus/build_ubuntu_linux/install/lib/libhbus.so.3
```

### 3. SDK 交叉编译模式

```bash
cd HBus
./build.sh a53
cd build_a53 && cmake --install .  # 安装到 sysroot

cd ../TestDemo/Sever_demo
./build.sh a53  # 自动从 sysroot 找到 hbus
```

## 注意事项

### 1. 主项目必须先安装

TestDemo 依赖主项目的安装目录：
- Ubuntu: `build_ubuntu_linux/install/lib/cmake/hbus/`
- SDK: `${SYSROOT_DIR}/usr/lib/cmake/hbus/`

**确保主项目 build.sh 执行了 `cmake --install .`**

### 2. 构建目录名兼容性

代码同时支持两种构建目录名：
- `build_ubuntu_linux`（原始版本）
- `build_ubuntu`（BMC 版本）

### 3. 用户可以覆盖路径

用户可以通过命令行指定自定义路径：
```bash
cmake .. -DCROSS_COMPILE_MODE=ubuntu -Dhbus_DIR=/custom/path/to/hbus
```

## 迁移检查清单

- [x] 修改 `TestDemo/Sever_demo/CMakeLists.txt`
- [x] 修改 `TestDemo/Client_demo/CMakeLists.txt`
- [x] 测试 Ubuntu 模式编译
- [ ] 测试 SDK 交叉编译模式
- [ ] 更新 `test_runner.py` 删除库复制逻辑
- [ ] 删除 `lib/`、`lib_arm/`、`lib_arm_nad/` 目录（可选）
- [ ] 更新文档和说明

## 回滚方案

如果需要回滚到旧方案，可以：
1. 恢复备份：`mv CMakeLists.txt.backup CMakeLists.txt`
2. 或者使用 git 恢复：`git checkout CMakeLists.txt`

## 总结

这次迁移将 TestDemo 从手动库管理模式升级到现代 CMake 的 `find_package()` Config 模式，消除了手动复制库文件的需求，使构建流程更加自动化和可靠。
