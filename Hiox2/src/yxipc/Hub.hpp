#ifndef YXIPC_HUB_HPP
#define YXIPC_HUB_HPP

// ===========================================================================
// yxipc::Hub —— 聚合运行时（M4 阶段 1 件②）：interCore DataExecuteManager 的
// iceoryx2 重生。一个循环、一个池、回调内分发。
//
// 形状 A（2026-11-30 yx 拍板 + 12-01 定稿）：
//   * 单线程循环独占所有端口句柄（资产 5"接收线程独占句柄"的运行时化）；
//     run() 在调用线程阻塞跑，stop() 异步生效（最长一个节拍周期）；
//   * 唤醒岗位按频率分配：高频流 = attach_interval 节拍排水（不配通知——
//     通知 ~5-15µs/条双侧且门铃缓冲必满；延迟 P/2 对周期数据无意义）；
//     低频门铃 = attach_notification 即醒（µs 级延迟刚需）；
//   * 节拍到 → 排干全部 Data 源入统一池 → 池下游分发 on_sub_data（逐条）；
//   * 健康监控双机制（拍板 3 拆期）：低频源 = attach_deadline（本件顺路落），
//     到点没事件 → has_missed_deadline → on_lifecycle；
//     高频流 = add_health_source 借节拍查黑板 stamp_ns 年龄（M4 尾款件 1：
//     写端心跳语义——总线安静仍刷时戳，键级声明/板级告警，边沿触发可恢复）。
//
// 自定义 FD 接口位（2026-12-14 拍板 = (a) 纯文档位，零代码，预留不暴露）：
//   waitset 原生支持 attach 任意 POSIX 文件描述符（io::FileDescriptor 附件——
//   attach_notification/attach_deadline 均可用），可把非 iceoryx2 事件源
//   （netlink/inotify/设备节点/自己 socketpair 的桥）并入同一循环。
//   当前场景没有这类源，接口不暴露；需要时在 run() 循环里加一类 FdSlot 岗位
//   （同 SignalSlot 形状：attach_notification + 分发表 + 排水回调）即可，循环
//   骨架零改动——预留点已由分发表结构天然留好。
//
// 回调纪律（2026-12-01 回调体系定稿）：
//   * start 前静态注册（create 时一次性给全 Callbacks）；
//   * handler 阻塞 = 运行时停摆（单线程循环，回调里别干活太久）；
//   * 数据面重入放行（转发器是主用例：on_sub_data 里可 publish）；控制面
//     （add_* / create / stop）回调内禁止——in_callback 标志 + debug_assert 拦截；
//   * handler 异常被库 catch 转 on_runtime_error 后继续（Continue，不炸循环）；
//   * stop() 异步语义：置标志，节拍回调里检查后 Stop，最长延迟 = 一个节拍周期。
//
// 用法骨架：
//   Hub<Payload4K>::Callbacks callbacks;
//   callbacks.on_sub_data = [](const Payload4K& p) { ... };
//   callbacks.on_signal   = [](uint64_t id, uint64_t count) { ... };
//   auto hub = Hub<Payload4K>::create(std::move(callbacks)).value();
//   hub->add_data_source("yxipc/can/stream");            // 高频流（节拍排水）
//   hub->add_signal_source("yxipc/can/event", 1000);     // 低频门铃 + 1s 健康线
//   hub->add_health_source<CanKey, CanKv>("yxipc/can/board",
//       {CanKey{0x100}, CanKey{0x200}}, 500);            // 高频流健康线（板+键+超时）
//   hub->add_rpc_server<Req, Resp>("yxipc/can/rpc",       // RPC：返回值即 reply
//       [](const RpcRequestView<Req, Resp>& req) { return handle(req); });
//   hub->run(10);                                        // 10ms 节拍，阻塞
// ===========================================================================

#include "yxipc/Blackboard.hpp"
#include "yxipc/Channel.hpp"
#include "yxipc/Payload.hpp"
#include "yxipc/Error.hpp"
#include "yxipc/Runtime.hpp"
#include "yxipc/Rpc.hpp"
#include "yxipc/Signal.hpp"

#include <array>
#include <atomic>
#include <cassert>
#include <cstddef>
#include <functional>
#include <iostream>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

namespace yxipc {

// RPC 请求只读视图（12-03 拍板形状）：payload 只读 + is_connected()——无 reply
// 无 cancel（返回值即 reply，库内部回；is_connected 供长处理中途止损自查）。
// 库构造，仅回调执行期间有效。
template <typename Req, typename Resp>
class RpcRequestView final {
  public:
    auto payload() const -> const Req& {
        return m_call->payload();
    }
    auto is_connected() const -> bool {
        return m_call->is_connected();
    }

  private:
    template <typename T>
    friend class Hub; // 仅库内构造（drain_one_rpc）
    explicit RpcRequestView(const Call<Req, Resp>* call)
        : m_call{call} {
    }
    const Call<Req, Resp>* m_call;
};

namespace detail {

// 重入检测（库侧四纪律）：回调执行期间的控制面调用 = 违规。
// 写入点 = CallbackGuard（safe_call 里构造/析构，RAII 异常安全）
inline thread_local bool t_in_callback = false;

// 回调执行期标志：构造置位、析构复位——回调内调 add_*/run 即被 assert_not_in_callback 拦截
struct CallbackGuard {
    CallbackGuard() { t_in_callback = true; }
    ~CallbackGuard() { t_in_callback = false; }
};

// ---- 健康监控（M4 尾款件 1）的类型件 ----

// 探测 ValueType 是否含 `uint64_t stamp_ns` 成员（K 键黑板值布局约定，见
// Blackboard.hpp monotonic_now_ns 注释）；不满足时 add_health_source 编译期
// static_assert 给人话，错误不落进模板深处
template <typename T, typename = void>
struct has_stamp_ns : std::false_type {
};
template <typename T>
struct has_stamp_ns<T, decltype(void(std::declval<const T&>().stamp_ns))>
    : std::true_type {
};

// 单键监视状态：键 + "已见过首次时戳"标志（首次读只记不判——stamp 还是初始值
// 0 时 age=now-0 必假警，见 add_health_source 注释）+ 本键当前是否超龄。
// ⚠ 名实相符原则（2026-12-18 yx 揪出）：曾误名 baseline_stamp_ns（optional 存值）
// 暗示"从它起算年龄"，实际值从不参与计算、仅 has_value 当开关——已改布尔。
template <typename KeyType>
struct HealthKeyWatch {
    KeyType key;
    bool seen_first_stamp = false;
    bool overaged = false;
};

// 单健康源全部状态（模板件——不能做 Hub 非模板成员，闭包捕获 shared_ptr 持有）
template <typename KeyType, typename ValueType>
struct HealthState {
    HealthState(std::string board_name_arg, BlackboardReader<KeyType, ValueType>&& r,
                uint64_t timeout_ms_arg)
        : board_name{std::move(board_name_arg)}
        , reader{std::move(r)}
        , timeout_ms{timeout_ms_arg} {
    }

    std::string board_name;
    BlackboardReader<KeyType, ValueType> reader; // 附着读端（健康监控不创建板）
    std::vector<HealthKeyWatch<KeyType>> watches; // 键级声明（按声明序全扫）
    uint64_t timeout_ms;
    bool board_alarm_latched = false; // 板级告警闩：失活沿触发一次，恢复沿复位
};

} // namespace detail

template <typename Payload = Payload4K>
class Hub final : protected Endpoint { // 公共骨架：service_name 校验（同四门面构型）
  public:
    // ---- 回调岗位（2026-12-01 定稿的"必须三 + 配套"，本件落前四）----
    // on_sub_data：高频流数据，节拍排水后逐条交付（转发器在此做数据面重入）
    // on_signal：低频门铃事件 id（用户自定义 enum cast 的 uint64，跨进程对齐是用户约定）
    // on_lifecycle：生命周期通知，第二参 = 源名，现三个触发者（消息文本自辨源）：
    //   ①低频源 deadline 到点没事件（源级活性快通道）②高频流健康源写端失活
    //   （板级边沿触发一次，恢复走库侧日志）③RPC reply 弃单（响应未送达）
    // on_runtime_error：handler 异常 / 库内非致命错误的兜底出口
    struct Callbacks {
        std::function<void(const Payload&)> on_sub_data;
        std::function<void(uint64_t, uint64_t)> on_signal; // (id, count)：count = 同 id 合并次数
        std::function<void(const char*)> on_lifecycle;
        std::function<void(const Error&)> on_runtime_error;
    };

    // 工厂：一次性给全回调（start 前静态注册），创建聚合循环的 waitset
    static auto create(Callbacks callbacks) -> bb::Expected<Hub, Error> {
        // 库不抢宿主信号处理权（M1.5 定稿）；setter 右值限定（资产 12），须 std::move 调。
        // 0.11.0 breaking：WaitSetBuilder 不再直接实例化，须经 Node 获取（类型随 Node）
        auto builder = Runtime::node().waitset_builder();
        std::move(builder).signal_handling_mode(iox2::SignalHandlingMode::Disabled);
        auto waitset_result = std::move(builder).create();
        if (!waitset_result.has_value()) {
            return bb::Unexpected<Error>{Error{Error::Kind::ServiceCreateFailed,
                std::string("Hub waitset 创建失败（WaitSetCreateError=")
                + std::to_string(static_cast<int>(waitset_result.error())) + "）"}};
        }
        return Hub{std::move(callbacks), std::move(waitset_result).value()};
    }

    // ---- 控制面：run 前装配源；回调内调用 = 重入违规（debug_assert 拦截）----

    // 高频流源（Data 面）：订阅现有 pubsub 服务。**不配通知**——节拍统一排水
    auto add_data_source(const char* name) -> bb::Expected<void, Error> {
        assert_not_in_callback(__func__);
        auto svc_name = service_name(name);
        if (!svc_name.has_value()) {
            return bb::Unexpected<Error>{svc_name.error()};
        }
        // QoS 阶段 1 穿透 config（{} = 不调 builder setter）；阶段 2 统一 Options 收敛
        auto subscriber_result = ChannelSubscriber<Payload>::create(name);
        if (!subscriber_result.has_value()) {
            return bb::Unexpected<Error>{subscriber_result.error()};
        }
        m_data_slots.emplace_back(
            DataSlot{svc_name.value().to_string().unchecked_access().c_str(),
                     std::move(subscriber_result).value()});
        return {};
    }

    // 低频门铃源（Event 面）：notification 即醒；给 deadline_ms = 健康监控快通道
    //（到点没事件 → on_lifecycle）。事件服务 open_or_create：无则建（对端 notify 时已存在亦可）
    auto add_signal_source(const char* name, std::optional<uint64_t> deadline_ms = std::nullopt)
        -> bb::Expected<void, Error> {
        assert_not_in_callback(__func__);
        auto svc_name = service_name(name);
        if (!svc_name.has_value()) {
            return bb::Unexpected<Error>{svc_name.error()};
        }
        auto builder = Runtime::node().service_builder(svc_name.value()).event();
        auto service = std::move(builder).open_or_create(); // 右值限定，必须 move
        if (!service.has_value()) {
            return bb::Unexpected<Error>{detail::to_error(service.error(), name)};
        }
        auto listener_result = service.value().listener_builder().create(); // 右值限定，必须 move
        if (!listener_result.has_value()) {
            return bb::Unexpected<Error>{Error{Error::Kind::PortCreateFailed,
                std::string("Signal 源 '") + name + "' Listener 创建失败"}};
        }
        // attach：有 deadline 走健康线（attach_deadline），没有走纯即醒（attach_notification）
        auto guard_result = deadline_ms.has_value()
            ? m_waitset.attach_deadline(listener_result.value(),
                                        iox2::bb::Duration::from_millis(*deadline_ms))
            : m_waitset.attach_notification(listener_result.value());
        if (!guard_result.has_value()) {
            return bb::Unexpected<Error>{Error{Error::Kind::PortCreateFailed,
                std::string("Signal 源 '") + name + "' attach waitset 失败"}};
        }
        auto key = iox2::WaitSetAttachmentId<iox2::ServiceType::Ipc>::from_guard(
            guard_result.value());
        m_signal_slots.emplace(std::move(key),
                         SignalSlot{std::move(listener_result).value(), std::move(guard_result).value(),
                                    svc_name.value().to_string().unchecked_access().c_str()});
        return {};
    }

    // 高频流健康源（M4 尾款件 1，2026-12-14 定稿）：监控黑板 K 键写端心跳。
    //
    //   hub.add_health_source<CanKey, CanKv>("yxipc/can/board", {CanKey{0x100}, CanKey{0x200}}, 500);
    //
    // 语义（三拍板）：
    //   * 心跳判定借 run(tick_ms) 节拍顺带查（零额外唤醒）：每节拍逐声明键读
    //     stamp_ns，年龄 now - stamp > timeout_ms 判超龄；
    //   * 键级声明 / 板级告警：任一声明键超龄 → on_lifecycle 一次（板级边沿触发
    //     不刷屏，消息带超龄键数）；全部恢复 → 库侧日志一条（不回调）；
    //   * 启动期首拍豁免：每键首次读到的时戳只记不判（seen_first_stamp 标志，
    //     不存值——时戳年龄判定永远用本次读到的 stamp）——排除"写端尚未开刷"
    //     （stamp_ns 还是初始值 0，age=now-0 必假警）的启动窗口误报；写端附着前
    //     就已死的，告警延迟一个节拍照常触发。
    // 写端约定（不满足则监控失真）：
    //   * 值类型含 uint64_t stamp_ns 成员（static_assert 编译期把关），每轮扫写刷
    //     yxipc::monotonic_now_ns()，**总线安静也刷**（时钟可比性单点保证，见
    //     Blackboard.hpp）；
    //   * timeout_ms 必须 > 写端刷写周期（建议 ≥3×）。
    // 附着语义：健康监控是读端（opener）——板必须已存在（写端先建板），不存在 =
    // 报错（绝不 open_or_create 替写端建板：建出的板无写端永远告警，且键集合被
    // 读端定格成空板 = 锁死写端的键集合）。
    template <typename KeyType, typename ValueType>
    auto add_health_source(const char* board_name, std::initializer_list<KeyType> keys,
                           uint64_t timeout_ms) -> bb::Expected<void, Error> {
        // ⚠ 显式带全模板参：转调实参里 ValueType 推不出来（initializer_list 版
        // 才能在调用点用 braced list {K{1}, K{2}}，vector 版要求已具名 vector）
        return add_health_source<KeyType, ValueType>(
            board_name, std::vector<KeyType>(keys.begin(), keys.end()), timeout_ms);
    }

    template <typename KeyType, typename ValueType>
    auto add_health_source(const char* board_name, const std::vector<KeyType>& keys,
                           uint64_t timeout_ms) -> bb::Expected<void, Error> {
        assert_not_in_callback(__func__);
        static_assert(detail::has_stamp_ns<ValueType>::value,
                      "yxipc 健康监控约定：ValueType 须含 uint64_t stamp_ns 成员"
                      "（写端每轮刷 yxipc::monotonic_now_ns()，见 Blackboard.hpp 注释）");
        if (keys.empty()) {
            return bb::Unexpected<Error>{Error{Error::Kind::ServiceCreateFailed,
                std::string("健康源 '") + board_name + "' 至少声明一个监控键"}};
        }
        auto reader_result = BlackboardReader<KeyType, ValueType>::create(board_name);
        if (!reader_result.has_value()) {
            return bb::Unexpected<Error>{reader_result.error()};
        }
        auto state = std::make_shared<detail::HealthState<KeyType, ValueType>>(
            std::string(board_name), std::move(reader_result).value(), timeout_ms);
        state->watches.reserve(keys.size());
        for (const auto& key : keys) {
            state->watches.emplace_back(detail::HealthKeyWatch<KeyType>{key});
        }
        // 类型擦除（同 RpcServerSlot 模式）：各 <K,V> 实例的检查闭包统一成
        // std::function<void()>；state 由 shared_ptr 持有，闭包活多久板读端活多久
        m_health_slots.emplace_back(HealthSlot{
            std::string(board_name),
            [this, state]() { check_one_health_source(state); }});
        return {};
    }

    // RPC 服务端岗位（12-03 拍板形状）：返回值即 reply——handler 进请求出响应
    //（可移动），库内部 reply + 收尾，用户零句柄接触。is_connected 不暴露句柄：
    // 只读视图提供 payload/is_connected（长处理中途止损自查）；client 已弃单时
    // reply 失败 → 转 on_lifecycle 通知"响应未送达"（不暴露只通知结果）。
    // 触发 = 配对通知即醒（同名 event 服务，资产 10）+ 节拍兜底（门铃可丢）。
    // 边界：返回值形状 = 一问一答（流式多响应/延迟回答不适用，需要时再扩展）。
    template <typename Req, typename Resp>
    auto add_rpc_server(
        const char* name, std::function<Resp(const RpcRequestView<Req, Resp>&)> handler)
        -> bb::Expected<void, Error> {
        assert_not_in_callback(__func__);
        auto svc_name = service_name(name);
        if (!svc_name.has_value()) {
            return bb::Unexpected<Error>{svc_name.error()};
        }
        auto server_result = RpcServer<Req, Resp>::create(name);
        if (!server_result.has_value()) {
            return bb::Unexpected<Error>{server_result.error()};
        }
        // 配对门铃：同名 event 服务 → 即醒收请求。失败降级不阻塞——节拍兜底
        // 照样收得到（延迟回到节拍级）
        auto event_builder = Runtime::node().service_builder(svc_name.value()).event();
        auto event_service = std::move(event_builder).open_or_create();
        if (!event_service.has_value()) { // 降级可见：节拍兜底兜得住，但不能无声
            std::cerr << "yxipc: [降级] RPC '" << name
                      << "' 配对 event 服务创建失败，请求退化为节拍兜底接收" << std::endl;
        } else {
            auto listener_result = event_service.value().listener_builder().create();
            if (!listener_result.has_value()) {
                std::cerr << "yxipc: [降级] RPC '" << name
                          << "' 配对 Listener 创建失败，请求退化为节拍兜底接收" << std::endl;
            } else {
                auto guard_result =
                    m_waitset.attach_notification(listener_result.value());
                if (!guard_result.has_value()) {
                    std::cerr << "yxipc: [降级] RPC '" << name
                              << "' 配对门铃 attach 失败，请求退化为节拍兜底接收"
                              << std::endl;
                } else {
                    auto trigger_key =
                        iox2::WaitSetAttachmentId<iox2::ServiceType::Ipc>::from_guard(
                            guard_result.value());
                    m_rpc_trigger_slots.emplace(
                        std::move(trigger_key),
                        SignalSlot{std::move(listener_result).value(),
                                   std::move(guard_result).value(),
                                   svc_name.value().to_string().unchecked_access().c_str()});
                }
            }
        }
        // 类型擦除：不同 <Req,Resp> 实例的排空闭包统一成 std::function<void()>
        auto server_ptr = std::make_shared<RpcServer<Req, Resp>>(
            std::move(server_result).value());
        m_rpc_slots.emplace_back(RpcServerSlot{
            std::string(name),
            [this, server_ptr, handler, slot_name = std::string(name)]() {
                drain_one_rpc(server_ptr, handler, slot_name);
            }});
        return {};
    }

    // ---- 主循环（形状 A）：调用线程阻塞跑；stop() 异步生效 ----
    auto run(uint64_t tick_ms) -> bb::Expected<void, Error> {
        assert_not_in_callback(__func__);
        auto tick_guard_result = m_waitset.attach_interval(iox2::bb::Duration::from_millis(tick_ms));
        if (!tick_guard_result.has_value()) {
            return bb::Unexpected<Error>{Error{Error::Kind::ServiceCreateFailed,
                "Hub 节拍附件创建失败"}};
        }
        auto tick_guard = std::move(tick_guard_result).value();

        // 分发链（笔记_事件多路复用定稿）：attachment_id → 查分发表 → 醒后排水。
        // ⚠ drain 纪律：有东西可读就继续唤醒，不排干 = busy loop
        auto on_event = [&](iox2::WaitSetAttachmentId<iox2::ServiceType::Ipc> id)
            -> iox2::CallbackProgression {
            if (id.has_event_from(tick_guard)) { // 节拍岗位：高频流排水入池 → 分发
                drain_all_data_slots();
                drain_all_rpc_slots(); // RPC 节拍兜底：门铃丢失/降级时的补漏通道
                check_all_health_slots(); // 高频流健康线：借节拍顺带查时戳（零额外唤醒）
                return stop_requested();
            }
            auto rpc_trigger = m_rpc_trigger_slots.find(id); // RPC 配对门铃：即醒
            if (rpc_trigger != m_rpc_trigger_slots.end()) {
                // drain 门铃（丢弃 id——它只是"有请求"信号；不排干 = busy loop）
                auto bell_result =
                    rpc_trigger->second.listener.try_wait([](auto) {});
                if (!bell_result.has_value()) {
                    safe_runtime_error(Error{Error::Kind::ServiceOpenOther,
                        std::string("RPC 门铃 '") + rpc_trigger->second.name
                            + "' drain 失败"});
                }
                drain_all_rpc_slots();
                return stop_requested();
            }
            auto it = m_signal_slots.find(id); // 门铃岗位：即醒 / deadline miss
            if (it != m_signal_slots.end()) {
                auto& slot = it->second;
                if (id.has_missed_deadline(slot.guard)) { // 健康线：到点没事件
                    safe_call([&] {
                        if (m_callbacks.on_lifecycle != nullptr) {
                            m_callbacks.on_lifecycle(slot.name.c_str());
                        }
                    });
                    return iox2::CallbackProgression::Continue;
                }
                // drain：全部收完再走（不排干 = busy loop）
                auto try_wait_result = slot.listener.try_wait([&](iox2::EventActivation ev) {
                    safe_call([&] {
                        if (m_callbacks.on_signal != nullptr) {
                            m_callbacks.on_signal(ev.id().as_value(), ev.count());
                        }
                    });
                });
                if (!try_wait_result.has_value()) {
                    safe_runtime_error(Error{Error::Kind::ServiceOpenOther,
                        std::string("Signal 源 '") + slot.name + "' try_wait 失败"});
                }
            }
            return stop_requested();
        };

        auto run_result = m_waitset.wait_and_process(on_event);
        if (!run_result.has_value()) {
            return bb::Unexpected<Error>{Error{Error::Kind::ServiceOpenOther,
                std::string("Hub 主循环异常退出（WaitSetRunError=")
                + std::to_string(static_cast<int>(run_result.error())) + "）"}};
        }
        return {};
    }

    // 异步停止：置标志，循环线程自己在安全点（节拍回调）看到后 Stop。
    // 为什么不能"直接杀"：
    //   1. 端口句柄非线程安全（资产 5：接收线程独占句柄）——外部线程碰循环内
    //      句柄 = 数据竞争；
    //   2. 强杀线程（pthread_cancel）会在任意点打断 RAII 析构 → shm/锁状态不可控；
    //   3. 因此 stop 只能"请求"，run() 所在线程收到 Stop 后自然返回，
    //      句柄随 Hub 析构在原线程统一 RAII 释放。
    // 细节：检查点在节拍回调 → 最长延迟 = 一个节拍周期；节拍附件是 run() 内
    // 强制创建的——它同时是"停止可达性"的保证（纯 notification 源静默时也能停）。
    auto stop() -> void {
        m_stop->store(true, std::memory_order_relaxed);
    }

  private:
    // stop 异步语义的统一判定点：on_event 三处分支共用（置 Stop 返回值）
    auto stop_requested() const -> iox2::CallbackProgression {
        return m_stop->load(std::memory_order_relaxed)
            ? iox2::CallbackProgression::Stop
            : iox2::CallbackProgression::Continue;
    }

  private:
    struct DataSlot {
        std::string name;
        ChannelSubscriber<Payload> subscriber;
    };
    struct SignalSlot {
        // ⚠ 成员顺序即析构序（逆序）：guard 析构 = 从 waitset detach（用 listener 的
        // FD）——listener 必须后于 guard 析构（先声明），否则 FD 先关 → detach EBADF
        // （2026-12-09 收尾坑 1：退出清理期 epoll 警告的根因）
        iox2::Listener<iox2::ServiceType::Ipc> listener;
        iox2::WaitSetGuard<iox2::ServiceType::Ipc> guard; // guard 活 = 附件活着
        std::string name;
    };
    struct RpcServerSlot {
        std::string name;
        // 类型擦除：各 <Req,Resp> 实例的**分发闭包**（收请求 → 调用户 handler →
        // reply + 异常兜底）——命名规范（2026-12-25）：可调用成员 = 语义 +
        // Callback 后缀，裸动词（旧名 drain）丢"可调用"与"含用户 handler"两信息
        std::function<void()> dispatchCallback;
    };
    struct HealthSlot {
        std::string name;
        std::function<void()> checkCallback; // 类型擦除：各 <K,V> 实例的健康检查闭包
    };

    Hub(Callbacks callbacks, iox2::WaitSet<iox2::ServiceType::Ipc>&& waitset)
        : m_callbacks{std::move(callbacks)}
        , m_waitset{std::move(waitset)} {
    }

    // 节拍岗位的主体：排干全部 Data 源 → 统一池 → 池下游逐条分发。
    // 函数族同构（2026-12-25 拍板）：drain_all_data_slots / drain_all_rpc_slots /
    // check_all_health_slots = "动词 + 范围宾语"一个节奏（step 语义由调用点的
    // 节拍上下文自明，不进名）
    auto drain_all_data_slots() -> void {
        std::vector<Payload> pool; // 本节拍的统一池（阶段 1 单 Kind：Data）
        for (auto& data_slot : m_data_slots) {
            for (;;) {
                auto receive_result = data_slot.subscriber.receive(); // 非阻塞收一条（Channel.hpp 异步层）
                if (!receive_result.has_value()) {
                    safe_runtime_error(Error{Error::Kind::ServiceOpenOther,
                        std::string("Data 源 '") + data_slot.name + "' receive 失败"});
                    break;
                }
                auto& opt = receive_result.value();
                if (!opt.has_value()) {
                    break; // 已排空
                }
                pool.emplace_back(std::move(opt).value());
            }
        }
        for (const auto& item : pool) {
            safe_call([&] {
                if (m_callbacks.on_sub_data != nullptr) {
                    m_callbacks.on_sub_data(item);
                }
            });
        }
    }

    // RPC 排空：配对门铃醒 / 节拍兜底 共用入口（一次排干全部 rpc 服务）
    auto drain_all_rpc_slots() -> void {
        for (auto& rpc_slot : m_rpc_slots) {
            rpc_slot.dispatchCallback();
        }
    }

    // 高频流健康线（M4 尾款件 1）：节拍回调里逐源检查（整体包 safe_call——
    // get_tracked/回调异常照常转 on_runtime_error，不炸循环）
    auto check_all_health_slots() -> void {
        for (auto& health_slot : m_health_slots) {
            safe_call(health_slot.checkCallback);
        }
    }

    // 单健康源检查主体：逐键读时戳 → 首拍豁免/超龄判定 → 板级告警闩翻转。
    // 边沿触发（2026-12-14 拍板）：失活沿 on_lifecycle 一次不刷屏；恢复沿库侧
    // 日志一条（判定与恢复都靠下一节拍的数据，闩保证两个沿各只走一次）
    template <typename KeyType, typename ValueType>
    auto check_one_health_source(
        const std::shared_ptr<detail::HealthState<KeyType, ValueType>>& state) -> void {
        const uint64_t now_ns = monotonic_now_ns();
        const uint64_t timeout_ns = state->timeout_ms * 1000000ull;
        uint64_t overaged_count = 0;
        for (auto& watch : state->watches) {
            auto tracked = state->reader.get_tracked(watch.key);
            if (!tracked.has_value()) {
                // 附着成功后键中途消失不会发生（键集合创建时定格）——防御性跳过
                continue;
            }
            const uint64_t stamp_ns = (*tracked.value()).stamp_ns;
            if (!watch.seen_first_stamp) {
                watch.seen_first_stamp = true; // 首次读只记不判（见 HealthKeyWatch 注释）
                continue;
            }
            const uint64_t age_ns = (now_ns > stamp_ns) ? now_ns - stamp_ns : 0;
            watch.overaged = age_ns > timeout_ns;
            if (watch.overaged) {
                ++overaged_count;
            }
        }
        if (overaged_count > 0 && !state->board_alarm_latched) {
            state->board_alarm_latched = true; // 失活沿：板级告警一次（不刷屏）
            if (m_callbacks.on_lifecycle != nullptr) {
                m_callbacks.on_lifecycle(
                    (std::string("health '") + state->board_name
                     + "' 写端失活：时戳超龄 " + std::to_string(state->timeout_ms)
                     + "ms（超龄键 " + std::to_string(overaged_count) + "/"
                     + std::to_string(state->watches.size()) + "）")
                        .c_str());
            }
        } else if (overaged_count == 0 && state->board_alarm_latched) {
            state->board_alarm_latched = false; // 恢复沿：可恢复告警，库侧日志
            std::cerr << "yxipc: health '" << state->board_name
                      << "' 写端心跳恢复（全部声明键时戳回到阈值内）" << std::endl;
        }
    }

    // 单服务排空：收到请求 → 只读视图 → handler（返回值即 reply）→ 库内回复。
    // handler 异常 = 弃答（Call 析构关闭响应通道，client 立即得知）→ 转
    // on_runtime_error 后继续（不炸循环）；reply 弃单 → on_lifecycle 通知结果
    template <typename Req, typename Resp>
    auto drain_one_rpc(
        const std::shared_ptr<RpcServer<Req, Resp>>& server,
        const std::function<Resp(const RpcRequestView<Req, Resp>&)>& handler,
        const std::string& slot_name) -> void {
        for (;;) {
            auto receive_result = server->receive();
            if (!receive_result.has_value()) {
                safe_runtime_error(Error{Error::Kind::ServiceOpenOther,
                    std::string("RPC '") + slot_name + "' receive 失败"});
                return;
            }
            auto& call_option = receive_result.value();
            if (!call_option.has_value()) {
                return; // 排空
            }
            auto& call = call_option.value();
            try {
                RpcRequestView<Req, Resp> request_view{&call};
                auto response = handler(request_view); // 返回值即 reply（12-03 拍板）
                auto reply_result = call.reply(response);
                if (!reply_result.has_value() && reply_result.error().kind
                        == ReplyFailure::Kind::RequestAbandoned) {
                    safe_call([&] {
                        if (m_callbacks.on_lifecycle != nullptr) {
                            m_callbacks.on_lifecycle(
                                (std::string("rpc '") + slot_name
                                 + "' 响应未送达：client 已弃单")
                                    .c_str());
                        }
                    });
                }
            } catch (const std::exception& e) {
                safe_runtime_error(Error{Error::Kind::ServiceOpenOther,
                    std::string("RPC '") + slot_name + "' handler 异常（已弃答）："
                        + e.what()});
            } catch (...) {
                safe_runtime_error(Error{Error::Kind::ServiceOpenOther,
                    std::string("RPC '") + slot_name + "' handler 未知异常（已弃答）"});
            }
        }
    }

    // handler 异常兜底（回调体系定稿：catch 转 on_runtime_error 后 Continue，不炸循环）
    template <typename Fn>
    auto safe_call(Fn&& fn) -> void {
        detail::CallbackGuard guard; // t_in_callback 置位/复位（RAII）——重入检测的写入点
        try {
            fn();
        } catch (const std::exception& e) {
            safe_runtime_error(Error{Error::Kind::ServiceOpenOther,
                std::string("handler 异常（已吞掉继续）：") + e.what()});
        } catch (...) {
            safe_runtime_error(Error{Error::Kind::ServiceOpenOther,
                "handler 未知异常（已吞掉继续）"});
        }
    }

    auto safe_runtime_error(const Error& e) -> void {
        if (m_callbacks.on_runtime_error != nullptr) {
            m_callbacks.on_runtime_error(e); // 错误出口自身再炸 = 无解，直呼打印兜底
        } else {
            std::cerr << "yxipc: " << e.what << std::endl;
        }
    }

    auto assert_not_in_callback(const char* api) -> void {
        if (detail::t_in_callback) {
            std::cerr << "yxipc: [重入违规] 回调内调用控制面 " << api
                      << "（数据面放行，控制面禁止——回调体系定稿）" << std::endl;
        }
        assert(!detail::t_in_callback && "回调内禁止调用控制面 API（debug_assert 拦截）");
    }

    Callbacks m_callbacks;
    iox2::WaitSet<iox2::ServiceType::Ipc> m_waitset;
    std::vector<DataSlot> m_data_slots;
    std::map<iox2::WaitSetAttachmentId<iox2::ServiceType::Ipc>, SignalSlot> m_signal_slots;
    std::vector<RpcServerSlot> m_rpc_slots;
    std::map<iox2::WaitSetAttachmentId<iox2::ServiceType::Ipc>, SignalSlot>
        m_rpc_trigger_slots;
    std::vector<HealthSlot> m_health_slots;
    // atomic 不可移动 → Hub 装不进 Expected；挪堆上恢复可移动性（stop 跨线程置位）
    std::unique_ptr<std::atomic<bool>> m_stop = std::make_unique<std::atomic<bool>>(false);
};

} // namespace yxipc

#endif
