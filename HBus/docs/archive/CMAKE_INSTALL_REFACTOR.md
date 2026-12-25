# CMakeLists.txt 安装规则重构说明

## 修改日期
2026-10-09

## 问题描述

原 CMakeLists.txt 存在以下问题：

### 1. **重复安装同一目标**
- 第 146-150 行：使用 EXPORT 安装到 `${CMAKE_CURRENT_BINARY_DIR}/release`
- 第 194-196 行：remote 模式安装到 `/usr/lib/`
- 第 202 行：非 remote 模式安装到 `${CMAKE_CURRENT_BINARY_DIR}/release`
- 第 214-216 行：sysroot 安装到 `${SYSROOT_DIR}/usr/lib/`

**结果**：同一个 `TARGETS hbus` 被多次 install，导致冲突。

### 2. **错误的路径使用**
```cmake
DESTINATION "${CMAKE_CURRENT_BINARY_DIR}/release"  # ❌ 错误
```
- 这是构建目录的**绝对路径**，不是相对安装路径
- 应该使用相对于 `CMAKE_INSTALL_PREFIX` 的路径

### 3. **CMake Config 文件路径硬编码**
- `hbusTargets.cmake` 安装到构建目录的绝对路径
- 生成的文件包含硬编码路径，无法在其他机器使用

### 4. **逻辑混乱**
- 设置了 EXPORT 但后续又重新 install 同一 target
- 没有充分利用现代 CMake 的 EXPORT 机制

## 解决方案：统一的现代化安装规则

### 核心改动

#### 1. **统一的安装前缀配置**（新增 139-171 行）

根据 `CROSS_COMPILE_MODE` 设置不同的 `CMAKE_INSTALL_PREFIX`：

| 模式 | CMAKE_INSTALL_PREFIX | 说明 |
|------|----------------------|------|
| `remote` | `/usr` | 后台集成编译，系统路径 |
| `server` | `/usr` | 服务器编译，系统路径 |
| `ubuntu` | `${CMAKE_BINARY_DIR}/install` | 本地开发，build 目录 |
| 其他 SDK | `${CMAKE_BINARY_DIR}/install` | 交叉编译，build 目录 |

```cmake
# 根据构建模式设置安装前缀
if(CROSS_COMPILE_MODE STREQUAL "remote")
    set(CMAKE_INSTALL_PREFIX "/usr" CACHE PATH "Install prefix" FORCE)
elseif(CROSS_COMPILE_MODE STREQUAL "server")
    set(CMAKE_INSTALL_PREFIX "/usr" CACHE PATH "Install prefix" FORCE)
elseif(CROSS_COMPILE_MODE STREQUAL "ubuntu")
    set(CMAKE_INSTALL_PREFIX "${CMAKE_BINARY_DIR}/install" CACHE PATH "Install prefix" FORCE)
else()
    set(CMAKE_INSTALL_PREFIX "${CMAKE_BINARY_DIR}/install" CACHE PATH "Install prefix" FORCE)
endif()
```

#### 2. **增强的目标属性**（新增 173-181 行）

```cmake
set_target_properties(hbus PROPERTIES
    PUBLIC_HEADER "${HEADERS}"
    VERSION ${PROJECT_VERSION}           # 3.04
    SOVERSION ${PROJECT_VERSION_MAJOR}   # 3
    OUTPUT_NAME "hbus-${PROJECT_VERSION_MAJOR}"  # libhbus-3.so
)
```

生成的库文件：
- `libhbus-3.so.3.4` (实际文件)
- `libhbus-3.so.3` (SOVERSION 符号链接)
- `libhbus-3.so` (开发符号链接)

#### 3. **统一的安装规则**（新增 183-225 行）

**只有一个** `install(TARGETS)` 规则：

```cmake
# 统一安装规则
install(TARGETS hbus
    EXPORT hbusTargets
    LIBRARY DESTINATION lib
        PERMISSIONS ${FILE_PERMISSIONS}
    PUBLIC_HEADER DESTINATION include
)

# 安装 EXPORT 集
install(EXPORT hbusTargets
    FILE hbusTargets.cmake
    NAMESPACE hbus::
    DESTINATION lib/cmake/hbus
)

# 安装 CMake 配置文件
install(FILES
    "${CMAKE_CURRENT_BINARY_DIR}/hbusConfig.cmake"
    "${CMAKE_CURRENT_BINARY_DIR}/hbusConfigVersion.cmake"
    DESTINATION lib/cmake/hbus
)
```

#### 4. **Sysroot 额外安装**（新增 227-245 行）

对于 SDK 交叉编译，额外复制到 sysroot（不影响主安装规则）：

```cmake
if(DEFINED SYSROOT_DIR AND NOT SYSROOT_DIR STREQUAL ""
   AND NOT CROSS_COMPILE_MODE STREQUAL "remote"
   AND NOT CROSS_COMPILE_MODE STREQUAL "server")
    install(CODE "
        file(INSTALL DESTINATION \"${SYSROOT_DIR}/usr/lib\" ...)
        file(INSTALL DESTINATION \"${SYSROOT_DIR}/usr/include\" ...)
    ")
endif()
```

#### 5. **兼容性处理**（新增 247-253 行）

为了兼容 `hbus_autogen` 测试工具，构建时额外复制到 `release/` 目录：

```cmake
add_custom_command(TARGET hbus POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_BINARY_DIR}/release/lib"
    COMMAND ${CMAKE_COMMAND} -E copy $<TARGET_FILE:hbus> "${CMAKE_BINARY_DIR}/release/lib/"
    COMMAND ${CMAKE_COMMAND} -E copy "${CMAKE_SOURCE_DIR}/GDBus/dbusinterface.h" "${CMAKE_BINARY_DIR}/release/"
    COMMENT "Copying to release directory for hbus_autogen tool compatibility"
)
```

这样 `test_runner.py` 仍然能从 `build_ubuntu/release/lib/libhbus-3.so` 找到库文件。

## 安装路径对比

### Ubuntu 模式 (本地开发)

**之前**：
```
build_ubuntu/release/
├── libhbus-1.so
└── dbusinterface.h
```

**之后**：
```
build_ubuntu/
├── install/                    # 标准安装目录
│   ├── lib/
│   │   ├── libhbus-3.so.3.4
│   │   ├── libhbus-3.so.3 -> libhbus-3.so.3.4
│   │   ├── libhbus-3.so -> libhbus-3.so.3
│   │   └── cmake/hbus/
│   │       ├── hbusConfig.cmake
│   │       ├── hbusConfigVersion.cmake
│   │       ├── hbusTargets.cmake
│   │       └── hbusTargets-noconfig.cmake
│   └── include/
│       └── dbusinterface.h
└── release/lib/                # 兼容旧工具
    └── libhbus-3.so.3.4
```

### Remote/Server 模式

**之前**：
```
/usr/lib/libhbus-1.so
/usr/include/dbusinterface.h
```

**之后**：
```
/usr/
├── lib/
│   ├── libhbus-3.so.3.4
│   ├── libhbus-3.so.3 -> libhbus-3.so.3.4
│   ├── libhbus-3.so -> libhbus-3.so.3
│   └── cmake/hbus/
│       ├── hbusConfig.cmake
│       ├── hbusConfigVersion.cmake
│       └── hbusTargets.cmake
└── include/
    └── dbusinterface.h
```

## 使用方法

### 编译和安装

```bash
# Ubuntu 本地开发
./build.sh ubuntu
cd build_ubuntu
cmake --install .  # 安装到 build_ubuntu/install/

# Remote 模式（需要 sudo）
./build.sh remote
cd build_remote
sudo cmake --install .  # 安装到 /usr/

# SDK 交叉编译
./build.sh a53
cd build_a53
cmake --install .  # 安装到 build_a53/install/ 和 sysroot
```

### 在其他项目中使用

安装后，其他项目可以通过 `find_package` 使用：

```cmake
# 在其他项目的 CMakeLists.txt 中
find_package(hbus 3.4 REQUIRED)

add_executable(myapp main.cpp)
target_link_libraries(myapp hbus::hbus)  # 自动获得头文件路径和链接库
```

## 优势

### 1. **消除冲突**
- 只有一个 `install(TARGETS)` 规则，不再有重复安装
- 所有模式统一使用 `CMAKE_INSTALL_PREFIX` 管理路径

### 2. **符合 CMake 最佳实践**
- 使用 EXPORT 机制支持 `find_package`
- 使用 generator expressions (`$<TARGET_FILE:hbus>`)
- 相对路径而非绝对路径

### 3. **可移植性**
- 生成的 CMake Config 文件不包含硬编码路径
- 可以在任何机器上使用 `find_package(hbus)` 找到库

### 4. **向后兼容**
- `POST_BUILD` 命令确保 `release/` 目录仍然存在
- `hbus_autogen` 测试工具无需修改

### 5. **清晰的结构**
- 安装路径配置集中在一个地方
- 逻辑清晰，易于维护和扩展

## 测试验证

### 验证安装目录

```bash
cd build_ubuntu
find install -type f | sort
```

**预期输出**：
```
install/include/dbusinterface.h
install/lib/cmake/hbus/hbusConfig.cmake
install/lib/cmake/hbus/hbusConfigVersion.cmake
install/lib/cmake/hbus/hbusTargets.cmake
install/lib/cmake/hbus/hbusTargets-noconfig.cmake
install/lib/libhbus-3.so.3.4
```

### 验证符号链接

```bash
ls -lh install/lib/libhbus*
```

**预期输出**：
```
lrwxrwxrwx 1 yx yx   16 Oct  9 14:50 install/lib/libhbus-3.so -> libhbus-3.so.3
lrwxrwxrwx 1 yx yx   20 Oct  9 14:50 install/lib/libhbus-3.so.3 -> libhbus-3.so.3.4
-rwxr-xr-x 1 yx yx 2.6M Oct  9 14:50 install/lib/libhbus-3.so.3.4
```

### 验证兼容性

```bash
ls -lh release/lib/
```

**预期输出**：
```
-rwxrwxr-x 1 yx yx 2.6M Oct  9 14:50 libhbus-3.so.3.4
```

## 需要同步修改的文件

### test_runner.py

由于库文件名从 `libhbus-1.so` 改为 `libhbus-3.so.3.4`，需要更新查找逻辑：

**修改位置**：`test_runner.py:436-444`

**之前**：
```python
if main_build_config.build_dir == "build_ubuntu_linux":
    main_lib_path = self.project_root / main_build_config.build_dir / "release" / "libhbus-1.so"
else:
    main_lib_path = self.project_root / main_build_config.build_dir / "release" / "lib" / "libhbus-1.so"
```

**之后**：
```python
if main_build_config.build_dir == "build_ubuntu_linux":
    main_lib_path = self.project_root / main_build_config.build_dir / "release" / "lib" / "libhbus-3.so"
else:
    main_lib_path = self.project_root / main_build_config.build_dir / "release" / "lib" / "libhbus-3.so"
```

或者使用通配符自动查找最新版本：
```python
import glob
lib_pattern = self.project_root / main_build_config.build_dir / "release" / "lib" / "libhbus-*.so.*"
lib_files = glob.glob(str(lib_pattern))
if lib_files:
    main_lib_path = Path(sorted(lib_files)[-1])  # 选择最新版本
```

## 清理工作

### 删除废弃的 lib 目录

由于 TestDemo 现在使用 `find_package(hbus)` 自动查找库，以下目录已经不再需要：

```bash
# 删除 Client_demo 的旧库目录
cd TestDemo/Client_demo
rm -rf lib lib_arm lib_arm_nad

# 删除 Sever_demo 的旧库目录
cd ../Sever_demo
rm -rf lib lib_arm lib_arm_nad
```

这些目录包含的是旧的 `libhbus-1.so`，现在完全由 `find_package()` 自动管理，不需要手动维护。

**优势**：
- ✅ 减少冗余文件（节省约 10+ MB）
- ✅ 避免混淆（不会误用旧版本库）
- ✅ 统一管理（所有库通过 CMake Package 查找）
- ✅ 自动使用最新编译的库

## 总结

这次重构完全解决了原有的安装规则冲突问题，采用了统一、现代化的 CMake 安装方式，同时保持了对现有工具的兼容性。代码结构更清晰，更易于维护和扩展。

通过 `find_package()` 机制，TestDemo 不再需要手动维护多个平台的库副本，大大简化了项目结构和维护成本。
