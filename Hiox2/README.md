# Hiox2 —— yxipc 门面库载体项目

基于 [iceoryx2](https://github.com/eclipse-iceoryx/iceoryx2) 官方 C++ 绑定（`iox2`）封装的
项目级进程间通信（IPC）库 **yxipc**：收敛 API、统一错误为中文人话、QoS 单点管理，
面向车载中间件 interCore 及其交互进程（替换 GDBus 总线 HBus）。

```
你的业务代码
   ↓
yxipc（本项目封装的门面层）      ← 收敛 API / 人话错误 / 统一运行时
   ↓
iox2（iceoryx2-cxx 官方绑定）    ← 只用不写；底层 ffi/c → Rust 核心 → 共享内存
```

## 目录结构

```
Hiox2/
├── src/yxipc/            # 库本体（header-only，交付物雏形）
│   ├── Channel.hpp       #   pub-sub 门面：高频流（ChannelPublisher/ChannelSubscriber）
│   ├── Rpc.hpp           #   请求-响应门面：一问一答（RpcClient/RpcServer/Call）
│   ├── Signal.hpp        #   事件门铃门面：广播通知（SignalNotifier/SignalListener）
│   ├── Blackboard.hpp    #   黑板门面：键值状态平面（写端重启自动接续 take_over）
│   ├── Discovery.hpp     #   服务发现门面：list/find，不 open 即可枚举系统内服务
│   ├── Hub.hpp           #   ★ 聚合运行时：单线程循环 + 节拍排水 + 回调内分发
│   ├── Tlv.hpp           #   TLV 参考布局读写（4KB 容器内 tag+len+data 串装）
│   ├── Payload.hpp       #   全系统载荷类型：Payload4K = 4KB 定长容器（硬上限）
│   ├── Endpoint.hpp / Error.hpp / Runtime.hpp   # 公共骨架 / 人话错误 / Node 单例
│   └── bench/            #   实验与自测（测量仪器 + 验收断言，非库代码非 demo）
├── examples/             # demo（给使用方看的用法教材，双进程/单进程可运行）
├── build.sh              # ★ 唯一构建入口（全量/incr 增量 × ubuntu/imx9 等多平台）
├── CMakeLists.txt        # 全部 target 定义
└── cmake/                # 平台配置与交叉编译工具链
```

**三层性质区分**（改代码前先想清楚往哪放）：

| 位置 | 性质 | 例 |
|---|---|---|
| `src/yxipc/` 顶层 | **库本体**——只有封装代码 | Hub.hpp、Tlv.hpp |
| `src/yxipc/bench/` | **实验与自测**——测量仪器/验收断言 | bench_blackboard_kkey、hub_smoke |
| `examples/` | **demo**——用法教材，业务进程照着抄 | hub_fwd_hub/source |

## 编译方法

**单一入口 `build.sh`**（全量/incr 增量 × 多平台，2026-12-15 单入口收敛——
此前 build_examples.sh 双入口曾造成"编了 A 目录跑 B 目录产物"的混淆，已退役）：

```bash
./build.sh ubuntu        # 本地全量：清空 build_ubuntu_linux/ 从零构建（验从零可构建）
./build.sh ubuntu incr   # 本地增量：保留目录重新 configure + make（日常迭代推荐）
./build.sh imx9          # i.MX9 交叉编译全量（SDK 路径交互提示，或环境变量传入，见下）
./build.sh imx9 incr     # i.MX9 交叉编译增量（上板复测迭代）
./build.sh ubuntu incr test   # flags 顺序任意，可组合
# 非交互调用（CI/脚本）：环境变量显式传 SDK 路径即跳过交互
SDK_PATH=/home/yx/SDK/imx9 ./build.sh imx9
```

- **产物统一**：`build_ubuntu_linux/<target>`（交叉 = `build_imx9/<target>`）——
  壳子 hiox2_test 与 yxipc 全部 demo/自测同编同目录，跑产物认准这里；
- incr 的**污染保护**：目录缓存的构建模式与本次不一致（如被 remote/SDK 配置污染）
  会报错提示先跑一次全量；换 SDK/工具链后同理；
- incr 的 reconfigure 幂等：CMakeLists 新增 target 后直接 incr 即可拾取，无需手动清目录；
- 编完 build.sh 会在尾部打印跑法速查（双进程 demo 两终端跑法 + 自测清单）。

> ⚠ 交叉编译的前置：iceoryx2 需有对应架构的产物。imx9 的 iceoryx2 aarch64
> 产物构建方法见 `cmake/toolchains/imx9-iox2.cmake` 头注释（一次性构建，
> 已建于 `iceoryx2-0.10.0/target/ff/cc-imx9/`，CMakeLists 缺产物时报人话）。

## 安装与使用方接入（多平台切换，2026-12-23 启用）

build.sh 每次构建尾部自动执行 make install，**安装前缀按平台自动切换**
（用户 `-DCMAKE_INSTALL_PREFIX` 显式指定时优先用户值）：

| 平台 | 安装位置 | 语义 |
|---|---|---|
| ubuntu | `build_ubuntu_linux/install/` | 本地开发，不污染系统 |
| imx9 等交叉 | `<SDK sysroot>/usr` | 目标板使用方编译时从 sysroot 直接取 |
| remote / server | `/usr` | 系统路径 |

安装树自包含三件（拷走即用，不依赖源码树）：
`include/yxipc/`（门面头，bench 不装）+ `include/iox2/`（全部依赖头）+
`lib/`（两个 iceoryx2 静态库）+ `lib/cmake/yxipc/`（CMake package 三件套）。

**使用方接入**（唯一形态，干净环境三行）：

```cmake
find_package(yxipc REQUIRED)
add_executable(app main.cpp)
target_link_libraries(app yxipc::iox2_cxx)
```

```bash
cmake -S . -B build -DCMAKE_PREFIX_PATH=<安装目录>   # 如 build_ubuntu_linux/install
```

⚠ 使用方只写业务头（`#include "yxipc/Signal.hpp"` 等）；错误处理注意两层：
create 类失败 = `yxipc::Error`（`.what` 人话）；传输类失败 = iox2 枚举（无
`.what`，按枚举分支）。

**手动 cmake**（调试用）：

```bash
cmake -DCROSS_COMPILE_MODE=ubuntu -S . -B build_manual && make -C build_manual -j
```

> ⚠ 构建依赖本机已构建好的 iceoryx2 产物（`CMakeLists.txt` 中 `IOX2_ROOT` 指向
> iceoryx2-0.10.0 构建树：libiceoryx2_cxx.a / libiceoryx2_ffi_c.a + 生成头）。

## 输出物说明

| 产物 | 性质 | 验证方式 |
|---|---|---|
| channel_pub / channel_sub | pub-sub 双进程 demo（约 10 行用法样板） | 两终端对跑，sub 收 pub 的帧 |
| rpc_server / rpc_client | 请求-响应 demo（三态：答/超时/异步） | server 先起 |
| signal_notify / signal_listen | 事件门铃 demo（广播/超时/超限） | listen 先起 |
| blackboard_creator / blackboard_opener | 黑板键值 demo（写覆盖/读不消费/晚到直达） | creator 先起并保活 |
| hub_fwd_hub / hub_fwd_source | ★ 聚合运行时双进程转发 demo（数据面重入 + TLV） | hub 先起 = 全额转发 |
| discovery_list | 服务发现 demo（单进程：造 3 服务→list 全量/过滤→find 命中/未命中） | 单终端直接跑 |
| tlv_selftest | TLV 单元自测（35 例断言） | 运行打印 all PASS |
| hub_smoke | Hub 四路径自测（数据/门铃/健康线/RPC） | 运行打印 HUB SMOKE PASS |
| bench_blackboard_kkey | K 键黑板基准（建板/set/位提取/并发） | 参数：键数，默认 512 |
| blackboard_takeover_smoke | 黑板写端接续验收（优雅重启接续 + kill -9 边界文档化） | 运行打印 PASS |
| blackboard_health_smoke | 写端心跳三态验收（活无告警 / 停刷触发 / 恢复日志，~4s） | 运行打印 PASS |
| hiox2_test | 壳子宿主程序（interCore 骨架，与库无关） | — |

## 快速上手：跑第一个转发 demo（件⑥）

```bash
./build.sh ubuntu incr
./build_ubuntu_linux/hub_fwd_hub      # 终端 1：聚合运行时（跑 12s 自动退出）
./build_ubuntu_linux/hub_fwd_source   # 终端 2：源进程（发 TLV 帧 + 收转发回流）
```

预期：源发 20 帧 → Hub 逐帧解析 TLV、追加 `mark=hub-fwd` 转发 → 源收回流。
hub 先起 = 20/20 全额；source 先起 = 启动前几帧丢失（0 订阅者 publish 成功语义，见"常见坑"）。

## 库 API 速览

四门面（通信原语层，各留形状）：

```cpp
auto pub  = ChannelPublisher<Payload4K>::create("yxipc/demo/stream");  // 流
auto srv  = yxipc::RpcServer<Req, Resp>::create("yxipc/demo/rpc");     // 调用
auto noti = yxipc::SignalNotifier::create("yxipc/demo/event");         // 门铃
auto wr   = yxipc::BlackboardWriter<K, V>::create("yxipc/demo/board", entries); // 状态
```

聚合运行时（调度与生命周期层，统一）：

```cpp
yxipc::Hub<yxipc::Payload4K>::Callbacks callbacks;
callbacks.on_sub_data = [](const yxipc::Payload4K& p) { /* 高频流（节拍批量交付）*/ };
callbacks.on_signal   = [](uint64_t id, uint64_t count) { /* 低频门铃即醒 */ };
callbacks.on_lifecycle = [](const char* src) { /* 生命周期通知（见下方三触发者） */ };
callbacks.on_runtime_error = [](const yxipc::Error& e) { /* 异常/库内错误兜底 */ };

auto hub = yxipc::Hub<yxipc::Payload4K>::create(std::move(callbacks)).value();
hub.add_data_source("yxipc/can/stream");              // 高频流：节拍排水，不配通知
hub.add_signal_source("yxipc/can/event", 1000);       // 门铃：即醒 + 1s 健康线
hub.add_health_source<CanKey, CanKv>("yxipc/can/board",
    {CanKey{0x100}, CanKey{0x200}}, 500);             // 高频流健康线（详见下节）
hub.add_rpc_server<Req, Resp>("yxipc/can/rpc",        // RPC：返回值即 reply
    [](const yxipc::RpcRequestView<Req, Resp>& req) { return handle(req); });
hub.run(10);   // 10ms 节拍，阻塞；hub.stop() 异步停止（最长延迟 = 一个节拍）
```

回调纪律（重要）：单线程循环独占全部句柄；**数据面重入放行**（on_sub_data 里可
publish，转发器主用例）、**控制面禁止**（回调内调 add_*/run 会触发 debug_assert）；
handler 异常被库捕获转 on_runtime_error 后继续；handler 阻塞 = 运行时停摆。

## 通信数据类型约束

所有跨进程载荷类型必须满足：

1. **trivially copyable + 自包含**——无堆指针/虚函数/引用（共享内存按位拷贝语义）；
2. **自定义类型显式定义 `IOX2_TYPE_NAME`**（静态成员）——它是共享内存里类型匹配的
   依据，显式钉名跨编译器稳定；标准类型（如 Payload4K）走编译器 ABI 名兜底，
   同编译器跨进程可用，跨编译器有隐患；
3. 双侧布局一致（同架构 POD 自然成立）；
4. 分岗位：高频流/黑板用 `Payload4K`（4KB 硬上限，类型定格）；RPC 的 Req/Resp 按
   调用语义定型（可小可大，也可 Payload4K）。

容器内多值用 TLV 参考布局（`yxipc/Tlv.hpp`）：2B tag（小端）+ 2B len（小端）+
≤2048 数据段，一容器串多条；tag 空间分段集中 enum 管理（0x0000=padding/终止）。

## 高频流健康监控（写端心跳，Hub::add_health_source）

黑板 K 键高频流（几百 can_id 的状态平面）没有通知机制——"读者自理"。库把"写端
还活着吗"做成一行声明：

```cpp
hub.add_health_source<CanKey, CanKv>("yxipc/can/board", {CanKey{0x100}, CanKey{0x200}}, 500);
```

语义（键级声明 / 板级告警，可恢复）：

| 事件 | 行为 |
|---|---|
| 任一声明键时戳年龄 > timeout_ms | `on_lifecycle` **一次**（板级边沿触发不刷屏，消息含超龄键数） |
| 全部声明键回到阈值内 | 库侧日志一条"写端心跳恢复"（不走回调） |
| 每键首次读到时戳 | 只记不判（排除"写端尚未开刷"窗口的启动误报；此后逐拍正常判龄） |

**写端约定**（不满足则监控失真，编译期/注释双重把关）：

1. 值类型须含 `uint64_t stamp_ns` 成员（static_assert 把关）；
2. 写端**每轮扫写刷 `yxipc::monotonic_now_ns()`，总线安静也刷**——"写端活"的
   信号是时戳前进，不是值变化（写端刷写形状详见 `bench_blackboard_kkey.cpp`
   头注释【写端刷写形状】）；
3. `timeout_ms` 必须 > 写端刷写周期（建议 ≥3×）；
4. 时钟可比性由 `monotonic_now_ns()` 单点保证：steady_clock（CLOCK_MONOTONIC）
   系统级、跨进程可比、不受改时/NTP/STR 唤醒影响。**写端读端谁自造时戳来源
   （clock/gettimeofday/递增计数器）谁破坏可比性**，必误报漏报。

附着语义：健康监控是**读端**（opener）——板必须已存在（写端先建板），不存在
即报错；库绝不替写端建板（建出的空板无写端永远告警，且键集合被读端定格）。

验收自测：`./build_ubuntu_linux/blackboard_health_smoke`（三态闭环 ~4s：活无告警 /
停刷触发恰一次 / 恢复日志）。

## 自定义 FD 接口位（预留，当前不暴露）

waitset 原生支持 attach 任意 POSIX 文件描述符——未来需要把非 iceoryx2 事件源
（netlink / inotify / 设备节点 / 自建 socketpair 桥）并入同一循环时，在 run()
循环里加一类 `FdSlot` 岗位即可（形状同 SignalSlot：attach_notification + 分发表
+ 排水回调），循环骨架零改动。当前场景没有这类源，接口不暴露——预留点已由
分发表结构天然留好（2026-12-14 拍板：纯文档位，零代码）。

## QoS 三道防线（Options 与 config 文件的关系）

QoS 真源 = `config/iceoryx2.toml`（`[defaults.publish-subscribe]` 等段）。**Options 留空的键逐键穿透** config 文件（再无则 iceoryx2 内置默认，如 history=0/buffer=2/overflow=true）。三道防线：

1. **注释**：四门面 Options 结构体均注明"双侧同一组值 + 逐键穿透 + 混合场景禁用"（半显式半留空 = 各定格各的，后到方容量校验必失败）；
2. **运行时**：open 侧人话错误当场拦截不对齐（容量键向下兼容校验 / 开关键必须相等）；
3. **收口审计宏** `YXIPC_DISABLE_QOS_OVERRIDE`（默认不定义）：项目收口期一行 `-D` 全库审计——所有显式 QoS 入口编译期消失，编译器揪出全部显式调用点，审计完删掉即恢复。CMakeLists 有注释好的 option 块，按需启用。

## 常见坑速查

| 现象 | 原因与处置 |
|---|---|
| 黑板 create 撞已存在 | **已自动接续（take_over）**：open 兜底附着沿用现值，initial_entries 值被忽略；日志"以接续模式附着"即正常 |
| 黑板写端被 kill -9 后写不进 | shm 数据区 producer 槽（无 owner 元数据的原子布尔）不会被死节点清扫释放 → 借句柄必失败（有专项人话告警）。恢复 = 全部使用者下线重建；**优雅退出（RAII/SIGTERM+handler）则接续完美**（见 blackboard_takeover_smoke） |
| 第二个黑板写端起不来 | 黑板天生单写端（max_writers=1 硬编码）：框架层拒绝双写端，错误含排查指引——这是保护不是缺陷 |
| publish 成功但对方没收到 | 0 订阅者时 send 立即返回成功（资产 8）——先确认订阅端已启动 |
| 双进程先起谁？ | 启动顺序即创建权：先到者定格服务 QoS，**服务级 Options 必须双侧同一组值**（详见"QoS 三道防线"） |
| 看不到底层真实错误 | `IOX2_LOG_LEVEL=debug`（或 trace）；yxipc 错误已是人话，含处置建议 |
| 全量构建报 remote/SDK 错 | 本地构建必须 `-DCROSS_COMPILE_MODE=ubuntu`（build.sh ubuntu 已带） |
| 回调里 add_*/run 报重入 | 设计如此：控制面只能在 run 前调用（数据面 publish/subscribe 放行） |

## 当前状态与路线

- ✅ M1 Channel / M1.5 Rpc / M2 Signal / M3 Blackboard（四门面，双进程 demo 全过）
- ✅ M4 阶段 0：K 键黑板基准（建板 ~10µs/键、set 56ns、全板扫写占 10ms 周期 0.7%）
- ✅ M4 阶段 1：Tlv + Hub 聚合运行时 + 转发 demo（本 README 所述全部能力）
- ✅ M4 阶段 2：Discovery 门面（list/find）+ 黑板写端接续（take_over）+ QoS 三道防线（收口审计宏）
- ✅ M4 尾款：高频流健康监控（add_health_source 写端心跳三态验收全过）+ 自定义 FD 接口位（纯文档预留）
- ✅ imx9 交叉编译链路（2026-12-23）：iceoryx2 aarch64 产物（`target/ff/cc-imx9/`）+
  Hiox2 `./build.sh imx9` 全 target 通过（产物 build_imx9/，ARM aarch64 ELF，
  incr 同样可用）；上板复测待跑
- ✅ 多平台安装切换（2026-12-23，参照 HBus 设计）：install 规则启用 + 前缀按平台
  自动切换（ubuntu→本地 install/ / imx9→sysroot/usr / remote·server→/usr）+
  安装树自包含 + find_package(yxipc)；ubuntu 本地与 imx9 交叉消费者双双跑通
- ✅ iceoryx2 基线升级 0.11.0（2026-12-24）：#2214 门铃竞态修复（WaitSet 唤醒
  静默死亡 bug，RPC 门铃主用例）+ UserTrigger 官方化（FD 接口位素材）+ C++ 绑定
  泄漏修复一批；唯一适配 = WaitSetBuilder 须经 Node 创建；全量回归全绿
- ⬜ 阶段 4 工程化：打包 `liboryx2ipc.so` + umbrella 头 `oryx2.hpp` + 使用方手册

设计定稿与实验数据全记录：`../yx_notes/`（学习路径.md 主账本 + 速查_易忘点.md + 笔记_*.md）。
