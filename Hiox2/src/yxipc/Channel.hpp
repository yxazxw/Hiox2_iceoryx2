#ifndef YXIPC_CHANNEL_HPP
#define YXIPC_CHANNEL_HPP

// ===========================================================================
// yxipc::Channel —— iceoryx2 publish-subscribe 门面（M1 教学版 → M1.5 工厂化）
//
//   发布端  ChannelPublisher<T>::create(name, svc_opts, port_opts) -> Expected<ChannelPublisher, Error>
//           publish(payload) -> Expected<uint64_t, SendError>   发出即返回；Ok = 送达订阅者数
//   订阅端  ChannelSubscriber<T>::create(name, svc_opts, port_opts) -> Expected<ChannelSubscriber, Error>
//           receive() -> Expected<Optional<T>, ReceiveError>     非阻塞收一条（异步层）
//           receive_and_wait(timeout)                            同三态（同步 = 异步 + 轮询）
//
// 设计决策（学习路径 已验证资产）：
//   1) Options 直通 + 服务级/端口级分体：创建定格，双侧传同一组值（实验1 双向验证：
//      谁先启动谁冻结；容量键向下兼容、开关键必须相等）
//   2) 服务名收 const char*；Node 由 Runtime 单例接管（signal Disabled，2026-11-10）
//   3) 两层错误策略（2026-11-11 定稿）：构造层 ::create() → yxipc::Error（人话，含
//      天书翻译：CorruptedState 多为容量/开关校验的降级映射）；传输层 publish/receive
//      → 透传 iox2 枚举（三态分离，无 .value() 炸点——Channel.hpp:121/195 旧炸点已除）
//   4) 全库唯一保留 .value() 的地方 = Runtime::node()（环境级失败，文档化决策）
//   5) 坑位：create()/open_or_create() 是右值限定（&&）——应用完 Options 必须 std::move
// ===========================================================================

#include "yxipc/Endpoint.hpp"
#include "yxipc/Error.hpp"
#include "yxipc/Runtime.hpp"

#include <chrono>
#include <cstdint>
#include <string>
#include <thread>
#include <utility>

namespace yxipc {

namespace bb = ::iox2::bb;

// ---------------------------------------------------------------------------
// 服务级选项：创建时定格。双方传同一组值（实验1 铁律：谁先启动谁冻结）。
// **逐键穿透**（源码证实 2026-12-10）：每个留空的键独立走 config 文件
// [defaults.publish-subscribe]（再无则内置默认 history=0/buffer=2/overflow=true）。
// ⚠ 混合场景：双侧要么全空（都信 config），要么同一组显式值——半显式半留空
// = 各定格各的，后到方容量校验必失败（先到者 config 默认值 ≠ 后到者显式值）
// ---------------------------------------------------------------------------
struct ChannelServiceOptions {
    bb::Optional<uint64_t> max_publishers;
    bb::Optional<uint64_t> max_subscribers;
    bb::Optional<uint64_t> history_size;               // 迟到订阅者能补收的历史条数
    bb::Optional<uint64_t> subscriber_max_buffer_size; // 订阅缓冲容量上限（过载第一道闸）
    bb::Optional<bool>     enable_safe_overflow;       // true=满丢最旧(默认)；false=发送端等空位
};

// ---------------------------------------------------------------------------
// 端口级选项：本进程私有。双方各设各的，永不冲突
// ---------------------------------------------------------------------------
struct PublisherPortOptions {
    bb::Optional<uint64_t> max_loaned_samples;         // 本端口可同时持有的样本槽
    // M2 变长数据预留：initial_max_slice_len / allocation_strategy（仅 Slice 载荷需要）
};

struct SubscriberPortOptions {
    bb::Optional<uint64_t> buffer_size;                // 本端口缓冲（受服务级上限封顶）
};

namespace detail {

// setter 名与 service_builder_publish_subscribe.hpp 一一对应。
// ⚠ pubsub builder 的 setter 同为 IOX2_BUILDER_OPTIONAL 宏生成（&& 限定，资产 12 勘误）：
//   必须 std::move 调——lvalue 调 && 方法 GCC 以 -fpermissive 警告放行、Clang 硬错误
//   （2026-12-09 收尾坑 2：discards qualifiers 警告的根因）
template <typename Builder>
auto apply_service(Builder& builder, const ChannelServiceOptions& o) -> void {
    if (o.max_publishers.has_value())        { std::move(builder).max_publishers(*o.max_publishers); }
    if (o.max_subscribers.has_value())       { std::move(builder).max_subscribers(*o.max_subscribers); }
    if (o.history_size.has_value())          { std::move(builder).history_size(*o.history_size); }
    if (o.subscriber_max_buffer_size.has_value()) {
        std::move(builder).subscriber_max_buffer_size(*o.subscriber_max_buffer_size);
    }
    if (o.enable_safe_overflow.has_value())  { std::move(builder).enable_safe_overflow(*o.enable_safe_overflow); }
}

template <typename Builder>
auto apply_publisher_port(Builder& builder, const PublisherPortOptions& o) -> void {
    if (o.max_loaned_samples.has_value())    { std::move(builder).max_loaned_samples(*o.max_loaned_samples); }
}

template <typename Builder>
auto apply_subscriber_port(Builder& builder, const SubscriberPortOptions& o) -> void {
    if (o.buffer_size.has_value())           { std::move(builder).buffer_size(*o.buffer_size); }
}

// ---- 人话错误映射（资产 6/7/9 的直接产物）----
inline auto to_error(const iox2::PublishSubscribeOpenOrCreateError& e, const char* name) -> Error {
    using E = iox2::PublishSubscribeOpenOrCreateError;
    switch (e) {
    case E::OpenDoesNotSupportRequestedMinHistorySize:
    case E::OpenDoesNotSupportRequestedMinBufferSize:
    case E::OpenDoesNotSupportRequestedAmountOfPublishers:
    case E::OpenDoesNotSupportRequestedAmountOfSubscribers:
        return Error{Error::Kind::ServiceOpenCapacity,
            std::string("服务 '") + name + "' 已存在且 QoS 被先到者定格：本进程显式要求的容量"
            "大于现值（容量键向下兼容：existing >= required 才放行）。"
            "处置：与先到方统一 Options，或减小要求值"};
    case E::OpenIncompatibleOverflowBehavior:
        return Error{Error::Kind::ServiceOpenSwitch,
            std::string("服务 '") + name + "' 的 enable_safe_overflow 与本进程显式值不一致"
            "（开关键必须两侧相等）。处置：双侧统一后重试；rm -rf /tmp/iceoryx2/services/*"
            " 可清掉旧定格"};
    case E::OpenIncompatibleTypes:
    case E::OpenIncompatibleMessagingPattern:
    case E::OpenIncompatibleAttributes:
        return Error{Error::Kind::ServiceOpenIncompatible,
            std::string("服务 '") + name + "' 已存在但类型/模式/属性不匹配（同名被别的载荷类型"
            "或消息模式占用？）"};
    case E::OpenServiceInCorruptedState:
    case E::CreateServiceInCorruptedState:
    case E::CreateSubscriberBufferMustBeLargerThanHistorySize:
        return Error{Error::Kind::ServiceOpenOther,
            std::string("服务 '") + name + "' 报 CorruptedState/BufferSize-History 类错误：多为"
            "底层错误降级映射（资产9），不一定是真损坏。处置：IOX2_LOG_LEVEL=debug 看真实原因；"
            "先清 /tmp/iceoryx2/services/* 排除尸体"};
    default:
        return Error{Error::Kind::ServiceOpenOther,
            std::string("服务 '") + name + "' open/create 失败（枚举 "
            + std::to_string(static_cast<int>(e)) + "）"};
    }
}

inline auto to_error(const iox2::SubscriberCreateError& e) -> Error {
    using E = iox2::SubscriberCreateError;
    switch (e) {
    case E::BufferSizeExceedsMaxSupportedBufferSizeOfService:
        return Error{Error::Kind::ServiceOpenBufferSize,
            "端口 buffer_size 超过服务级 subscriber_max_buffer_size 上限（创建定格）。"
            "处置：双侧统一调大服务级上限（先建方定格）"};
    case E::HistoryRequestExceedsBufferSizeOfSubscriber:
        return Error{Error::Kind::ServiceOpenBufferSize,
            "请求的历史补收量超过本端口 buffer_size（历史要装得进缓冲）"};
    case E::HistoryRequestExceedsHistorySizeOfService:
        return Error{Error::Kind::ServiceOpenBufferSize,
            "请求的历史补收量超过服务级 history_size"};
    default:
        return Error{Error::Kind::PortCreateFailed,
            "Subscriber 端口创建失败（枚举 " + std::to_string(static_cast<int>(e)) + "）"};
    }
}

inline auto to_error(const iox2::PublisherCreateError& e) -> Error {
    switch (e) {
    case iox2::PublisherCreateError::ExceedsMaxSupportedPublishers:
        return Error{Error::Kind::PortCreateFailed,
            "Publisher 数量超过服务级 max_publishers 上限"};
    default:
        return Error{Error::Kind::PortCreateFailed,
            "Publisher 端口创建失败（枚举 " + std::to_string(static_cast<int>(e)) + "）"};
    }
}

} // namespace detail

// ===========================================================================
// 发布端
// ===========================================================================
template <typename T>
class ChannelPublisher final : protected Endpoint {
  public:
    // 唯一构造入口：错误以 yxipc::Error 人话上抛（无 .value() 炸点）。
    // QoS 入口纪律：默认 Options 全部留空 = 逐键穿透 config 文件（QoS 真源）。
    // 收口审计开关 YXIPC_DISABLE_QOS_OVERRIDE（见 README"QoS 三道防线"）：
    //   定义时显式 QoS 入口编译期消失，create(name) 单参形态常驻——
    //   多进程 QoS 已评审对齐的项目才允许开启显式入口
#ifdef YXIPC_DISABLE_QOS_OVERRIDE
    static auto create(const char* name) // 收口审计：显式 QoS 入口消失
#else
    static auto create(const char* name,
                       const ChannelServiceOptions& svc_opts = {},
                       const PublisherPortOptions& port_opts = {})
#endif
        -> bb::Expected<ChannelPublisher, Error> {
#ifdef YXIPC_DISABLE_QOS_OVERRIDE
        const ChannelServiceOptions svc_opts{}; // 收口态：恒空 = 全走 config 文件
        const PublisherPortOptions port_opts{};
#endif
        auto s = build_service(name, svc_opts);
        if (!s.has_value()) {
            return bb::Unexpected<Error>{s.error()};
        }
        auto p = build_publisher(s.value(), port_opts);
        if (!p.has_value()) {
            return bb::Unexpected<Error>{p.error()};
        }
        return ChannelPublisher{std::move(s).value(), std::move(p).value()};
    }

    // 发出即返回；Ok = 送达的订阅者数（0 = 没人在线，消息按 history 规则留存），
    // Err = 发送失败（透传三态）
    auto publish(const T& payload) -> bb::Expected<uint64_t, iox2::SendError> {
        auto r = m_publisher.send_copy(payload);
        if (!r.has_value()) {
            return bb::Unexpected<iox2::SendError>{r.error()};
        }
        return static_cast<uint64_t>(r.value());
    }

  private:
    explicit ChannelPublisher(iox2::PortFactoryPublishSubscribe<Service, T, void>&& s,
                              iox2::Publisher<Service, T, void>&& p)
        : m_service{std::move(s)}
        , m_publisher{std::move(p)} {
    }

    static auto build_service(const char* name, const ChannelServiceOptions& svc_opts)
        -> bb::Expected<iox2::PortFactoryPublishSubscribe<Service, T, void>, Error> {
        auto sn = service_name(name);
        if (!sn.has_value()) {
            return bb::Unexpected<Error>{sn.error()};
        }
        auto builder = node().service_builder(sn.value()).template publish_subscribe<T>();
        detail::apply_service(builder, svc_opts);
        auto r = std::move(builder).open_or_create(); // 右值限定（坑位5）
        if (!r.has_value()) {
            return bb::Unexpected<Error>{detail::to_error(r.error(), name)};
        }
        return std::move(r).value();
    }

    static auto build_publisher(iox2::PortFactoryPublishSubscribe<Service, T, void>& service,
                                const PublisherPortOptions& port_opts)
        -> bb::Expected<iox2::Publisher<Service, T, void>, Error> {
        auto builder = service.publisher_builder();
        detail::apply_publisher_port(builder, port_opts);
        auto r = std::move(builder).create(); // 右值限定（坑位5）
        if (!r.has_value()) {
            return bb::Unexpected<Error>{detail::to_error(r.error())};
        }
        return std::move(r).value();
    }

    iox2::PortFactoryPublishSubscribe<Service, T, void> m_service;
    iox2::Publisher<Service, T, void> m_publisher;
};

// ===========================================================================
// 订阅端
// ===========================================================================
template <typename T>
class ChannelSubscriber final : protected Endpoint {
  public:
    // 同 ChannelPublisher：收口审计开关控制显式 QoS 入口（QoS 纪律见 pub 侧注释）
#ifdef YXIPC_DISABLE_QOS_OVERRIDE
    static auto create(const char* name) // 收口审计：显式 QoS 入口消失
#else
    static auto create(const char* name,
                       const ChannelServiceOptions& svc_opts = {},
                       const SubscriberPortOptions& port_opts = {})
#endif
        -> bb::Expected<ChannelSubscriber, Error> {
#ifdef YXIPC_DISABLE_QOS_OVERRIDE
        const ChannelServiceOptions svc_opts{}; // 收口态：恒空 = 全走 config 文件
        const SubscriberPortOptions port_opts{};
#endif
        auto s = build_service(name, svc_opts);
        if (!s.has_value()) {
            return bb::Unexpected<Error>{s.error()};
        }
        auto p = build_subscriber(s.value(), port_opts);
        if (!p.has_value()) {
            return bb::Unexpected<Error>{p.error()};
        }
        return ChannelSubscriber{std::move(s).value(), std::move(p).value()};
    }

    // ---- 异步层：三态分离 ----
    //   Ok(Some) = 有数据 | Ok(None) = 暂无数据 | Err = 真错误（立即上抛，不轮询）
    // 返回类型与底层 Subscriber::receive() 同构（Sample 换成拷出的 T）
    auto receive() -> bb::Expected<bb::Optional<T>, iox2::ReceiveError> {
        auto sample = m_subscriber.receive();
        if (!sample.has_value()) {
            return bb::Unexpected<iox2::ReceiveError>{sample.error()};
        }
        auto& opt = sample.value();
        if (opt.has_value()) {
            return bb::Optional<T>{opt->payload()}; // 拷出载荷
        }
        return bb::Optional<T>{};
    }

    // ---- 同步层：三态语义不变，真错误不再烧满超时（同步 = 异步 + 轮询，1ms 步进）----
    auto receive_and_wait(std::chrono::milliseconds timeout)
        -> bb::Expected<bb::Optional<T>, iox2::ReceiveError> {
        const auto deadline = std::chrono::steady_clock::now() + timeout;
        while (std::chrono::steady_clock::now() < deadline) {
            auto r = receive();
            // 真错误立即上抛；有数据原样返回（r 本身就是目标类型，无需重新包装）
            if (!r.has_value() || r.value().has_value()) {
                return r;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        return bb::Optional<T>{}; // 纯超时：空 Optional，不是错误
    }

  private:
    explicit ChannelSubscriber(iox2::PortFactoryPublishSubscribe<Service, T, void>&& s,
                               iox2::Subscriber<Service, T, void>&& p)
        : m_service{std::move(s)}
        , m_subscriber{std::move(p)} {
    }

    static auto build_service(const char* name, const ChannelServiceOptions& svc_opts)
        -> bb::Expected<iox2::PortFactoryPublishSubscribe<Service, T, void>, Error> {
        auto sn = service_name(name);
        if (!sn.has_value()) {
            return bb::Unexpected<Error>{sn.error()};
        }
        auto builder = node().service_builder(sn.value()).template publish_subscribe<T>();
        detail::apply_service(builder, svc_opts);
        auto r = std::move(builder).open_or_create();
        if (!r.has_value()) {
            return bb::Unexpected<Error>{detail::to_error(r.error(), name)};
        }
        return std::move(r).value();
    }

    static auto build_subscriber(iox2::PortFactoryPublishSubscribe<Service, T, void>& service,
                                 const SubscriberPortOptions& port_opts)
        -> bb::Expected<iox2::Subscriber<Service, T, void>, Error> {
        auto builder = service.subscriber_builder();
        detail::apply_subscriber_port(builder, port_opts);
        auto r = std::move(builder).create();
        if (!r.has_value()) {
            return bb::Unexpected<Error>{detail::to_error(r.error())};
        }
        return std::move(r).value();
    }

    iox2::PortFactoryPublishSubscribe<Service, T, void> m_service;
    iox2::Subscriber<Service, T, void> m_subscriber;
};

} // namespace yxipc

#endif
