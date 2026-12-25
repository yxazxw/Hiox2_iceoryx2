#ifndef YXIPC_SIGNAL_HPP
#define YXIPC_SIGNAL_HPP

// ===========================================================================
// yxipc::Signal —— iceoryx2 event 门面（M2）
//
//   通知端  SignalNotifier::create(name, svc_opts) -> Expected<SignalNotifier, Error>
//           notify(EventId) -> Expected<uint64_t, NotifierNotifyError>
//               发出即返回；Ok = 收到通知的 listener 数（广播计数，0 = 没人在线）
//   监听端  SignalListener::create(name, svc_opts) -> Expected<SignalListener, Error>
//           try_wait() -> Expected<vector<EventId>, ListenerWaitError>
//               异步层：非阻塞取空（drain），返回本批全部 EventId
//           wait_for(timeout) -> Expected<vector<EventId>, ListenerWaitError>
//               同步层三态：Ok(非空)=等到 | Ok(空)=纯超时（不是错误）| Err=真错误
//           file_descriptor()                          M4 挂 waitset 的钥匙（预留）
//
// EventId：uint64 别名。用户自定义 enum 再 cast（官方 pubsub_event.hpp 范式）——
//   库不认识用户的枚举，正如 Channel 不认识用户的 POD；**id 跨进程对齐是用户约定**
//   （类比 IOX2_TYPE_NAME）。
//
// 语义注记（2026-11-13 定稿，见 学习路径 资产 10/11 + M4 设计输入）：
//   * event = 广播门铃：一条 notify 唤醒全部 listener（每 listener 一条 unix socket）；
//     通知可丢可合并（门铃哑了数据不丢——数据在别处）。EventActivation::count()
//     会告诉你"这个 id 在两次取空之间响了几下"（合并计数，本门面暂不暴露，需要时加）。
//   * 唤醒岗位按频率分配：本门面服务**低频信号/罕见事件**；高频数据流请用 Channel
//     的节拍排水，勿每条 notify（通知=中断风暴，~5-15µs/条双侧）。
//   * deadline 健康监控（attach_deadline）推迟到 M4 聚合层统一做。
// ===========================================================================

#include "yxipc/Endpoint.hpp"
#include "yxipc/Error.hpp"
#include "yxipc/Runtime.hpp"

#include <chrono>
#include <cstdint>
#include <string>
#include <vector>

namespace yxipc {

namespace bb = ::iox2::bb;

using EventId = std::uint64_t;

// ---------------------------------------------------------------------------
// 服务级选项（event）：创建定格，双侧同一组值（先启动者定格）。
// **逐键穿透**：留空的键独立走 config 文件 [defaults.event]。
// ⚠ 混合场景禁用：双侧要么全空要么同一组显式值（详见 Channel.hpp 服务级选项注释）
// ---------------------------------------------------------------------------
struct SignalServiceOptions {
    bb::Optional<uint64_t> max_notifiers;
    bb::Optional<uint64_t> max_listeners;
    bb::Optional<uint64_t> event_id_max_value; // EventId 上限（内置默认 255），超限 notify 报错
};

namespace detail {

// setter 名与 service_builder_event.hpp 一一对应。
// ⚠ 坑位：event builder 的 setter 由 IOX2_BUILDER_OPTIONAL 宏生成，**右值限定（&&）**——
// lvalue 调用直接编译错（discards qualifiers）；std::move(builder) 调用即可，setter
// 原地改写 *this 并返回自引用供链式（返回值可丢弃，成员已写入）
template <typename Builder>
auto apply_signal_service(Builder& builder, const SignalServiceOptions& o) -> void {
    if (o.max_notifiers.has_value())      { std::move(builder).max_notifiers(*o.max_notifiers); }
    if (o.max_listeners.has_value())      { std::move(builder).max_listeners(*o.max_listeners); }
    if (o.event_id_max_value.has_value()) { std::move(builder).event_id_max_value(*o.event_id_max_value); }
}

// event open 错误 → 人话（资产 6/7/9 同款纪律）
inline auto to_error(const iox2::EventOpenOrCreateError& e, const char* name) -> Error {
    using E = iox2::EventOpenOrCreateError;
    switch (e) {
    case E::OpenDoesNotSupportRequestedAmountOfNotifiers:
    case E::OpenDoesNotSupportRequestedAmountOfListeners:
    case E::OpenDoesNotSupportRequestedMaxEventId:
    case E::OpenDoesNotSupportRequestedAmountOfNodes:
        return Error{Error::Kind::ServiceOpenCapacity,
            std::string("信号服务 '") + name + "' 已存在且 QoS 被先到者定格：本进程显式要求的"
            "容量大于现值。处置：与先到方统一 Options（先建方定格）"};
    case E::OpenIncompatibleDeadline:
    case E::OpenIncompatibleNotifierCreatedEvent:
    case E::OpenIncompatibleNotifierDroppedEvent:
    case E::OpenIncompatibleNotifierDeadEvent:
        return Error{Error::Kind::ServiceOpenSwitch,
            std::string("信号服务 '") + name + "' 的 deadline/内建事件 id 配置与本进程显式值"
            "不一致（开关键必须两侧相等）"};
    case E::OpenIncompatibleMessagingPattern:
    case E::OpenIncompatibleAttributes:
        return Error{Error::Kind::ServiceOpenIncompatible,
            std::string("信号服务 '") + name + "' 已存在但模式/属性不匹配（同名被别的模式占用？"
            "——同名不同模式本应共存，见资产 10）"};
    case E::OpenServiceInCorruptedState:
        return Error{Error::Kind::ServiceOpenOther,
            std::string("信号服务 '") + name + "' 报 CorruptedState：多为底层错误降级映射（资产9），"
            "IOX2_LOG_LEVEL=debug 看真实原因；先清 /tmp/iceoryx2/services/* 排除尸体"};
    default:
        return Error{Error::Kind::ServiceOpenOther,
            std::string("信号服务 '") + name + "' open/create 失败（枚举 "
            + std::to_string(static_cast<int>(e)) + "）"};
    }
}

// 服务级 open_or_create（SignalNotifier/SignalListener 共用骨架）
inline auto build_signal_service(const char* name, const SignalServiceOptions& svc_opts)
    -> bb::Expected<iox2::PortFactoryEvent<Service>, Error> {
    auto sn = Endpoint::service_name(name);
    if (!sn.has_value()) {
        return bb::Unexpected<Error>{sn.error()};
    }
    auto builder = Endpoint::node().service_builder(sn.value()).event();
    apply_signal_service(builder, svc_opts);
    auto r = std::move(builder).open_or_create(); // 右值限定，必须 move
    if (!r.has_value()) {
        return bb::Unexpected<Error>{to_error(r.error(), name)};
    }
    return std::move(r).value();
}

} // namespace detail

// ===========================================================================
// 通知端
// ===========================================================================
class SignalNotifier final : protected Endpoint {
  public:
    // QoS 入口纪律：留空 = 逐键穿透 config 文件；收口审计开关
    // YXIPC_DISABLE_QOS_OVERRIDE 定义时显式 QoS 入口编译期消失（详见 Channel.hpp pub 侧注释）
#ifdef YXIPC_DISABLE_QOS_OVERRIDE
    static auto create(const char* name) // 收口审计：显式 QoS 入口消失
#else
    static auto create(const char* name, const SignalServiceOptions& svc_opts = {})
#endif
        -> bb::Expected<SignalNotifier, Error> {
#ifdef YXIPC_DISABLE_QOS_OVERRIDE
        const SignalServiceOptions svc_opts{}; // 收口态：恒空 = 全走 config 文件
#endif
        auto s = detail::build_signal_service(name, svc_opts);
        if (!s.has_value()) {
            return bb::Unexpected<Error>{s.error()};
        }
        auto n = s.value().notifier_builder().create();
        if (!n.has_value()) {
            return bb::Unexpected<Error>{Error{Error::Kind::PortCreateFailed,
                "Notifier 端口创建失败"}};
        }
        return SignalNotifier{std::move(s).value(), std::move(n).value()};
    }

    // 发出即返回；Ok = 收到通知的 listener 数（广播计数，0 = 没人在线）；Err 透传。
    // 通知可丢可合并（门铃哑了数据不丢——数据在别处），id 超过服务级上限报 EventIdOutOfBounds
    auto notify(EventId id) -> bb::Expected<std::uint64_t, iox2::NotifierNotifyError> {
        auto r = m_notifier.notify_with_custom_event_id(iox2::EventId(id));
        if (!r.has_value()) {
            return bb::Unexpected<iox2::NotifierNotifyError>{r.error()};
        }
        return static_cast<std::uint64_t>(r.value());
    }

  private:
    explicit SignalNotifier(iox2::PortFactoryEvent<Service>&& s,
                            iox2::Notifier<Service>&& n)
        : m_service{std::move(s)}
        , m_notifier{std::move(n)} {
    }

    iox2::PortFactoryEvent<Service> m_service;
    iox2::Notifier<Service> m_notifier;
};

// ===========================================================================
// 监听端
// ===========================================================================
class SignalListener final : protected Endpoint {
  public:
    // 同 SignalNotifier：收口审计开关控制显式 QoS 入口
#ifdef YXIPC_DISABLE_QOS_OVERRIDE
    static auto create(const char* name) // 收口审计：显式 QoS 入口消失
#else
    static auto create(const char* name, const SignalServiceOptions& svc_opts = {})
#endif
        -> bb::Expected<SignalListener, Error> {
#ifdef YXIPC_DISABLE_QOS_OVERRIDE
        const SignalServiceOptions svc_opts{}; // 收口态：恒空 = 全走 config 文件
#endif
        auto s = detail::build_signal_service(name, svc_opts);
        if (!s.has_value()) {
            return bb::Unexpected<Error>{s.error()};
        }
        auto l = s.value().listener_builder().create();
        if (!l.has_value()) {
            return bb::Unexpected<Error>{Error{Error::Kind::PortCreateFailed,
                "Listener 端口创建失败"}};
        }
        return SignalListener{std::move(s).value(), std::move(l).value()};
    }

    // ---- 异步层：非阻塞取空（drain）。返回本批全部 EventId（同 id 多次触发合并为一条，
    //      count() 计数本门面暂不暴露）；空 vector = 暂无信号，不是错误
    auto try_wait() -> bb::Expected<std::vector<EventId>, iox2::ListenerWaitError> {
        std::vector<EventId> out;
        auto r = m_listener.try_wait([&out](iox2::EventActivation ev) -> void {
            out.push_back(ev.id().as_value());
        });
        if (!r.has_value()) {
            return bb::Unexpected<iox2::ListenerWaitError>{r.error()};
        }
        return out;
    }

    // ---- 同步层：限时阻塞三态。Ok(非空)=等到 | Ok(空)=纯超时（不是错误）| Err=真错误
    auto wait_for(std::chrono::milliseconds timeout)
        -> bb::Expected<std::vector<EventId>, iox2::ListenerWaitError> {
        std::vector<EventId> out;
        auto r = m_listener.timed_wait(
            [&out](iox2::EventActivation ev) -> void { out.push_back(ev.id().as_value()); },
            iox2::bb::Duration::from_millis(static_cast<uint64_t>(timeout.count())));
        if (!r.has_value()) {
            return bb::Unexpected<iox2::ListenerWaitError>{r.error()};
        }
        return out;
    }

    // M4 预留：把本端挂进 waitset 的钥匙（FileDescriptorBased 实现留到聚合层）
    auto file_descriptor() const -> iox2::FileDescriptorView {
        return m_listener.file_descriptor();
    }

  private:
    explicit SignalListener(iox2::PortFactoryEvent<Service>&& s,
                            iox2::Listener<Service>&& l)
        : m_service{std::move(s)}
        , m_listener{std::move(l)} {
    }

    iox2::PortFactoryEvent<Service> m_service;
    iox2::Listener<Service> m_listener;
};

} // namespace yxipc

#endif
