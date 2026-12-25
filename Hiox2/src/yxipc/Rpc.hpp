#ifndef YXIPC_RPC_HPP
#define YXIPC_RPC_HPP

// ===========================================================================
// yxipc::Rpc —— iceoryx2 request-response 门面（M1.5 正式版：线程版 send_and_wait）
//  ************ 注意点 ***********
//  单向通信 = send()，句柄别急着丢；
//  勿用 send_and_wait(0)——必然超时自动 cancel → server 止损静默跳过。 
//
//
//   服务端  RpcServer<Req,Rep>::create(name, svc_opts) -> Expected<RpcServer, Error>
//           receive() -> Expected<Optional<Call>, ReceiveError>   非阻塞三态
//           Call::reply(resp) -> Expected<void, ReplyFailure>     可多次调用（流式）；
//                                                                 内置 reply 时刻存活检查
//           Call 析构（RAII）= 告知客户端"答完了"
//   客户端  RpcClient<Req,Rep>::create(name, svc_opts) -> Expected<RpcClient, Error>
//           send(req) -> Expected<PendingCall, RequestSendError>  异步层（句柄析构≠取消）
//           PendingCall::receive()/has_response()/is_connected()  异步层查询（线程安全）
//           PendingCall::cancel()                                 显式取消（服务端收到断开）
//           send_and_wait(req, timeout) -> Expected<Optional<Rep>, RequestSendError>
//               同步层三态：Ok(Some)=首条响应 / Ok(None)=纯超时→【自动 cancel 放弃请求】
//               （2026-11-12 语义修订：超时后调用方手里没有句柄，迟到响应已不可达，
//               继续在途只留资源占用；自动取消还给 server 断开标记可提前止损，
//               重试模式下防 server 重复处理旧请求）/ Err=真错误
//           
//
// 线程模型（学习路径 资产5 落地；2026-11-11 曾改线程池、2026-11-12 退回专属线程
// ——岗位适配原则：线程池=短任务队列，长活专属循环必须专属线程；池会让超限 client
// 静默饿死，故障点远离原因）：每 client 一条专属接收线程（std::thread），独占所有
// PendingResponse（端口句柄非线程安全，用户线程永不触碰）；1ms 轮询，把响应推进每
// 请求一个的 PendingSlot（mutex + deque + cv）；client 析构 = 停标志 + join（线程活
// 得比所有句柄长），client 数无门面级上限。句柄自主管理语义：send() 返回的 PendingCall
// 析构【不】自动取消（保护流式/多请求在途），只有显式 cancel() 才摘除；
// "对时间不敏感/要多请求在途/要流式" → 用 send()；"一问一答限时" → send_and_wait。
//
// ┌─ 锁纪律（防死锁，2026-11-11 审计后固化，改动本文件前必读）─────────────┐
// │ 两把锁：core->mx（覆盖 actives/stop）与 slot->mx（覆盖 responses/closed）  │
// │ ① 全文件唯一加锁顺序：core->mx → slot->mx（先粗后细），【禁止】反序。      │
// │   凡先拿 slot->mx 的路径（receive/has_response/wait_first/is_connected）   │
// │   绝不再碰 core->mx——这是"用户拿单把锁"与"线程按序拿两把"无环的根基；    │
// │ ② join 前【必须】先解锁 core->mx（shutdown() 已如此）：接收线程要抢          │
// │   core->mx 才能走到 stop 检查，持锁 join = 自死锁；                        │
// │ ③ notify 一律在持锁外调用（slot.cv.notify_all 写在 lk2 作用域之外）。      │
// │ ④ 接收循环持 core->mx 期间会调 pending->receive()（非阻塞 FFI，µs 级）：    │
// │   用户 send()/cancel() 在 core->mx 上短暂等待可接受，但【禁止】在这里加     │
// │   任何新的阻塞调用。                                                        │
// └────────────────────────────────────────────────────────────────────────┘
//
// 演进路线（M2 后）：轮询线程可升级为 pubsub+event 配对（notes_event_based_*），
// 接口形状不变。
// ===========================================================================

#include "yxipc/Endpoint.hpp"
#include "yxipc/Signal.hpp"
#include "yxipc/Error.hpp"
#include "yxipc/Runtime.hpp"

#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <utility>
#include <vector>

namespace yxipc {

namespace bb = ::iox2::bb;

template <typename Req, typename Rep>
class RpcClient; // 前置声明（PendingCall 的友元）

// ---------------------------------------------------------------------------
// 服务级选项（req/resp）：创建定格，双侧同一组值（先启动者定格）。
// **逐键穿透**：留空的键独立走 config 文件 [defaults.request-response]。
// ⚠ 混合场景禁用：双侧要么全空要么同一组显式值（详见 Channel.hpp 服务级选项注释）
// ---------------------------------------------------------------------------
struct RpcServiceOptions {
    bb::Optional<uint64_t> max_clients;
    bb::Optional<uint64_t> max_servers;
    bb::Optional<uint64_t> max_response_buffer_size; // 服务端→客户端响应缓冲"格数"
};

namespace detail {

template <typename Builder>
auto apply_rpc_service(Builder& builder, const RpcServiceOptions& o) -> void {
    // setter && 限定（同资产 12）：必须 std::move 调（2026-12-09 坑 2 收尾）
    if (o.max_clients.has_value()) { std::move(builder).max_clients(*o.max_clients); }
    if (o.max_servers.has_value()) { std::move(builder).max_servers(*o.max_servers); }
    if (o.max_response_buffer_size.has_value()) {
        std::move(builder).max_response_buffer_size(*o.max_response_buffer_size);
    }
}

// req/resp open 错误 → 人话（资产 6/7/9）
inline auto to_error(const iox2::RequestResponseOpenOrCreateError& e, const char* name) -> Error {
    using E = iox2::RequestResponseOpenOrCreateError;
    switch (e) {
    case E::OpenDoesNotSupportRequestedResponseBufferSize:
    case E::OpenDoesNotSupportRequestedAmountOfClients:
    case E::OpenDoesNotSupportRequestedAmountOfServers:
        return Error{Error::Kind::ServiceOpenCapacity,
            std::string("服务 '") + name + "' 已存在且 QoS 被先到者定格：本进程显式要求的容量"
            "大于现值。处置：与先到方统一 Options（先建方定格）"};
    case E::OpenIncompatibleOverflowBehaviorForRequests:
    case E::OpenIncompatibleOverflowBehaviorForResponses:
        return Error{Error::Kind::ServiceOpenSwitch,
            std::string("服务 '") + name + "' 的过载开关与本进程显式值不一致（开关键必须相等）"};
    case E::OpenIncompatibleRequestOrResponseType:
        return Error{Error::Kind::ServiceOpenIncompatible,
            std::string("服务 '") + name + "' 已存在但请求/响应类型不匹配（同名被别的类型占用？）"};
    case E::OpenServiceInCorruptedState:
        return Error{Error::Kind::ServiceOpenOther,
            std::string("服务 '") + name + "' 报 CorruptedState：多为底层错误降级映射（资产9），"
            "IOX2_LOG_LEVEL=debug 看真实原因；先清 /tmp/iceoryx2/services/* 排除尸体"};
    default:
        return Error{Error::Kind::ServiceOpenOther,
            std::string("服务 '") + name + "' open/create 失败（枚举 "
            + std::to_string(static_cast<int>(e)) + "）"};
    }
}

// 服务级 open_or_create（RpcServer/RpcClient 共用骨架——Endpoint 收公共骨架的落地）
template <typename Req, typename Rep>
auto build_rpc_service(const char* name, const RpcServiceOptions& svc_opts)
    -> bb::Expected<iox2::PortFactoryRequestResponse<Service, Req, void, Rep, void>, Error> {
    auto sn = Endpoint::service_name(name);
    if (!sn.has_value()) {
        return bb::Unexpected<Error>{sn.error()};
    }
    auto builder = Endpoint::node().service_builder(sn.value())
                       .template request_response<Req, Rep>();
    apply_rpc_service(builder, svc_opts);
    auto r = std::move(builder).open_or_create(); // 右值限定，必须 move
    if (!r.has_value()) {
        return bb::Unexpected<Error>{to_error(r.error(), name)};
    }
    return std::move(r).value();
}

} // namespace detail

// ---------------------------------------------------------------------------
// 每个在途请求一个结果槽：接收线程生产，用户线程消费
// ---------------------------------------------------------------------------
template <typename Rep>
struct PendingSlot {
    std::mutex mx;
    std::deque<Rep> responses;
    bool closed{false}; // 关闭：不会再有响应（服务端已答完 / 断开 / 已取消）——wait_first 借此提前退出
    std::condition_variable cv;
};

// ---------------------------------------------------------------------------
// 客户端内部共享核：接收线程与用户线程的唯一交汇点（全部经 mutex）
//   * client 仅用户线程触碰（send）；PendingResponse 仅接收线程触碰（资产5）
// ---------------------------------------------------------------------------
template <typename Req, typename Rep>
struct RpcClientCore {
    using PendingResponse = iox2::PendingResponse<Service, Req, void, Rep, void>;

    // 一条在途请求的登记项（core->actives 的元素）
    // 生命周期：
    //   send() 时创建 → 接收线程 1ms 轮询 pending 收响应进 slot →
    //   终局三选一：
    //     a) server 答完（Call/ActiveRequest 析构）→ is_connected()=false → closed=true，
    //        wait_first 立即返回 Ok(None)（不烧满超时）；
    //     b) 用户显式 PendingCall::cancel() → pending.reset()（server 收到断开标记）；
    //     c) server 永不 reply 也不丢 Call（把 ActiveRequest 攥在手里）→ is_connected()
    //        一直 true → 本条目永久滞留：wait_first 每次烧满超时（超时后 send_and_wait
    //        会自动 cancel 收拾；send() 句柄路径需用户自己 cancel()）、底层
    //        PendingResponse 与 server 侧 ActiveRequest 各占一份资源。其余收拾手段 =
    //        client 析构 / server 进程退出（转入 a）。滞留上限 = client 生命周期；
    //        数量受服务级 max_active_requests_per_client 约束，超限 send 报错而非静默堆积。
    //   清理规则：finished 且 slot.use_count()==1（用户句柄已放手）→ 接收线程 erase 本条目。
    struct Active {
        std::shared_ptr<PendingSlot<Rep>> slot;      // 用户侧结果槽（句柄共享持有）
        bb::Optional<PendingResponse> pending;       // 底层句柄，仅接收线程触碰（资产5）
        bool finished{false}; // 条目终局（活跃条目已结束）：底层 pending 已释放/断开，只待清理
    };

    explicit RpcClientCore(iox2::Client<Service, Req, void, Rep, void>&& c)
        : client{std::move(c)} {
    }

    iox2::Client<Service, Req, void, Rep, void> client;

    std::mutex mx;
    std::vector<Active> actives;
    bool stop{false};
    std::thread worker; // 专属接收线程；shutdown() 时 join

    auto shutdown() -> void {
        // 锁纪律②：解锁 core->mx 之后再 join——接收线程要抢 core->mx 才能退出
        std::unique_lock<std::mutex> lk(mx);
        if (stop) {
            return; // 幂等：move 链上多次析构安全
        }
        stop = true;
        lk.unlock();
        if (worker.joinable()) {
            worker.join(); // 线程 1ms 内看到 stop 并退出
        }
    }
};

// ---------------------------------------------------------------------------
// 接收线程主循环：1ms 轮询，把响应推槽、把"答完"关槽
// ---------------------------------------------------------------------------
template <typename Req, typename Rep>
auto rpc_receiver_loop(std::shared_ptr<RpcClientCore<Req, Rep>> core) -> void {
    for (;;) {
        {
            std::lock_guard<std::mutex> lk(core->mx);
            if (core->stop) {
                return;
            }
        }
        {
            std::lock_guard<std::mutex> lk(core->mx);
            for (auto& a : core->actives) {
                if (a.finished || !a.pending.has_value()) {
                    continue;
                }
                auto r = a.pending->receive(); // 非阻塞；错误=真错误，按关闭处理
                // 三态拆解：① Expected 层（receive 出错？）→ ② Optional 层（有响应？）
                if (r.has_value() && r.value().has_value()) {
                    auto& slot = *a.slot;
                    {
                        std::lock_guard<std::mutex> lk2(slot.mx);
                        slot.responses.push_back(r.value()->payload());
                    }
                    slot.cv.notify_all();
                }
                // 终局判定：Expected 层 Err（真错误）或 server 答完/断开 → 关槽，
                // wait_first 立即醒（不烧满超时）
                if (!r.has_value() || !a.pending->is_connected()) {
                    a.finished = true;
                    auto& slot = *a.slot;
                    {
                        std::lock_guard<std::mutex> lk2(slot.mx);
                        slot.closed = true;
                    }
                    slot.cv.notify_all();
                }
            }
            // 清理：已答完且用户句柄已放手（use_count==1）→ 释放底层 pending
            core->actives.erase(
                std::remove_if(core->actives.begin(), core->actives.end(),
                    [](auto& a) { return a.finished && a.slot.use_count() == 1; }),
                core->actives.end());
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
}

// ---------------------------------------------------------------------------
// reply 失败类型（传输层，Call::reply 专用）
//   RequestAbandoned = 弃单：reply 前置检查发现这条请求的 PendingResponse 已在
//                client 侧出作用域/被 cancel（is_connected()=false，官方语义即
//                请求级：ActiveRequest doc "until the PendingResponse goes out of
//                scope on the Client side"）——本次不发送。⚠ best-effort：查完之后
//                client 才撤的窗口期堵不住——长任务请自行轮询 is_connected()
//                （见 rpc_server demo 的中止演示）
//   SendFailed  = 底层发送失败（透传 iox2 SendError 原因）
//   命名注：粒度是"这条请求"不是"client 进程"——client 活得好好的也会弃单（超时
//   即放弃）；client 端口消亡时所有在途请求一起 abandoned，server 动作相同，不分 Kind
// ---------------------------------------------------------------------------
struct ReplyFailure {
    enum class Kind : uint8_t { RequestAbandoned, SendFailed };
    Kind kind;
    iox2::SendError send_error{}; // 仅 Kind::SendFailed 时有效
};

// ---------------------------------------------------------------------------
// 服务端侧：一次"进行中的请求"（RAII：析构 = 告知客户端"答完了"）
// ---------------------------------------------------------------------------
template <typename Req, typename Rep>
class Call {
  public:
    Call() = default;
    explicit Call(iox2::ActiveRequest<Service, Req, void, Rep, void>&& active_request)
        : m_active_request{std::move(active_request)} {
    }
    Call(const Call&) = delete;
    Call(Call&&) = default;
    Call& operator=(const Call&) = delete;
    Call& operator=(Call&&) = default;

    // 请求载荷（零拷贝：直接读共享内存）
    auto payload() const -> const Req& {
        return m_active_request->payload();
    }

    // false = client 已放弃（cancel/断开）——长时间处理应轮询它提前止损，
    // 否则 reply 照常"成功"但响应到 client 侧会被丢弃（2026-11-12 实证）
    auto is_connected() const -> bool {
        return m_active_request->is_connected();
    }

    // 回一条响应；可多次调用 = 流式。
    // 内置 reply 时刻的前置检查（best-effort）：请求已被弃单 → RequestAbandoned，
    // 不发送（处理期间的撤单窗口堵不住，长任务请自行轮询 is_connected()）
    auto reply(const Rep& response) const -> bb::Expected<void, ReplyFailure> {
        if (!m_active_request->is_connected()) {
            return bb::Unexpected<ReplyFailure>{
                ReplyFailure{ReplyFailure::Kind::RequestAbandoned, {}}};
        }
        auto r = m_active_request->send_copy(response);
        if (!r.has_value()) {
            return bb::Unexpected<ReplyFailure>{
                ReplyFailure{ReplyFailure::Kind::SendFailed, r.error()}};
        }
        return {};
    }

  private:
    bb::Optional<iox2::ActiveRequest<Service, Req, void, Rep, void>> m_active_request;
};

// ---------------------------------------------------------------------------
// 客户端侧：一次"在途请求"的句柄（线程安全；句柄可拷贝共享同一结果槽）
// ---------------------------------------------------------------------------
template <typename Req, typename Rep>
class PendingCall {
  public:
    PendingCall() = default;
    PendingCall(const PendingCall&) = default;
    PendingCall& operator=(const PendingCall&) = default;
    PendingCall(PendingCall&&) = default;
    PendingCall& operator=(PendingCall&&) = default;

    // 显式取消：立即释放底层 PendingResponse（服务端收到断开标记）。
    // 句柄析构【不】自动取消（句柄丢失 ≠ 放弃请求，保护流式/多请求在途；
    // send_and_wait 的超时路径在内部显式走到这里 = "超时即放弃"）
    auto cancel() -> void {
        auto core = m_core.lock();
        if (core == nullptr || m_slot == nullptr) {
            return; // client 已销毁：请求已随线程收尾
        }
        std::lock_guard<std::mutex> lk(core->mx);
        for (auto& a : core->actives) {
            if (a.slot == m_slot && !a.finished) {
                a.pending.reset(); // = 释放底层句柄
                a.finished = true;
                auto& slot = *a.slot;
                {
                    std::lock_guard<std::mutex> lk2(slot.mx);
                    slot.closed = true;
                }
                slot.cv.notify_all();
            }
        }
    }

    // 槽里是否已有未取走的响应（原语义：线程安全版）
    auto has_response() -> bool {
        if (m_slot == nullptr) {
            return false;
        }
        std::lock_guard<std::mutex> lk(m_slot->mx);
        return !m_slot->responses.empty();
    }

    // 非阻塞取一条响应（仅 Optional 层：槽内队列，此处无 Expected 参与）；空 → 空 Optional
    auto receive() -> bb::Optional<Rep> {
        if (m_slot == nullptr) {
            return bb::NULLOPT;
        }
        std::lock_guard<std::mutex> lk(m_slot->mx);
        if (m_slot->responses.empty()) {
            return bb::NULLOPT;
        }
        auto front = std::move(m_slot->responses.front());
        m_slot->responses.pop_front();
        return front;
    }

    // 阻塞等首条响应（同步层原语，供 send_and_wait 使用）；纯超时/答完无响应 → 空
    auto wait_first(std::chrono::milliseconds timeout) -> bb::Optional<Rep> {
        if (m_slot == nullptr) {
            return bb::NULLOPT;
        }
        const auto deadline = std::chrono::steady_clock::now() + timeout;
        std::unique_lock<std::mutex> lk(m_slot->mx);
        // 谓词 = 三态收敛条件：①有响应进槽 ②槽已关闭（终局）；都不满足则睡到 deadline
        const bool have = m_slot->cv.wait_until(lk, deadline, [this] {
            return !m_slot->responses.empty() || m_slot->closed;
        });
        if (!have) {
            return bb::NULLOPT; // ③纯超时：Ok(None)，不是错误
        }
        auto first = std::move(m_slot->responses.front());
        m_slot->responses.pop_front();
        return first;
    }

    // false = 服务端已答完/断开，或本请求已被取消
    auto is_connected() const -> bool {
        if (m_slot == nullptr) {
            return false;
        }
        std::lock_guard<std::mutex> lk(m_slot->mx);
        return !m_slot->closed;
    }

    auto slot_useCount() -> size_t
    {
        return m_slot.use_count();
    }

  private:
    friend class RpcClient<Req, Rep>;
    PendingCall(std::shared_ptr<PendingSlot<Rep>> slot,
                std::weak_ptr<RpcClientCore<Req, Rep>> core)
        : m_slot{std::move(slot)}
        , m_core{std::move(core)} {
    }

    std::shared_ptr<PendingSlot<Rep>> m_slot;
    std::weak_ptr<RpcClientCore<Req, Rep>> m_core;
};

// ---------------------------------------------------------------------------
// 服务端
// ---------------------------------------------------------------------------
template <typename Req, typename Rep>
class RpcServer final : protected Endpoint {
  public:
    // QoS 入口纪律：留空 = 逐键穿透 config 文件；收口审计开关
    // YXIPC_DISABLE_QOS_OVERRIDE 定义时显式 QoS 入口编译期消失（详见 Channel.hpp pub 侧注释）
#ifdef YXIPC_DISABLE_QOS_OVERRIDE
    static auto create(const char* name) // 收口审计：显式 QoS 入口消失
#else
    static auto create(const char* name, const RpcServiceOptions& svc_opts = {})
#endif
        -> bb::Expected<RpcServer, Error> {
#ifdef YXIPC_DISABLE_QOS_OVERRIDE
        const RpcServiceOptions svc_opts{}; // 收口态：恒空 = 全走 config 文件
#endif
        auto s = detail::build_rpc_service<Req, Rep>(name, svc_opts);
        if (!s.has_value()) {
            return bb::Unexpected<Error>{s.error()};
        }
        auto sv = s.value().server_builder().create();
        if (!sv.has_value()) {
            return bb::Unexpected<Error>{Error{Error::Kind::PortCreateFailed,
                "Server 端口创建失败"}};
        }
        return RpcServer{std::move(s).value(), std::move(sv).value()};
    }

    // 非阻塞三态：Ok(Some) = 取走一个请求 | Ok(None) = 暂无 | Err = 真错误
    auto receive() -> bb::Expected<bb::Optional<Call<Req, Rep>>, iox2::ReceiveError> {
        auto r = m_server.receive();
        if (!r.has_value()) { // ① Expected 层：真错误 → Err 上抛
            return bb::Unexpected<iox2::ReceiveError>{r.error()};
        }
        auto& opt = r.value();
        if (opt.has_value()) { // ② Optional 层：有请求 → 取走（Ok(Some)）
            return bb::Optional<Call<Req, Rep>>{Call<Req, Rep>{std::move(*opt)}};
        }
        return bb::Optional<Call<Req, Rep>>{}; // ②空 → Ok(None)：暂无请求，不是错误
    }

  private:
    explicit RpcServer(iox2::PortFactoryRequestResponse<Service, Req, void, Rep, void>&& s,
                       iox2::Server<Service, Req, void, Rep, void>&& sv)
        : m_service{std::move(s)}
        , m_server{std::move(sv)} {
    }

    iox2::PortFactoryRequestResponse<Service, Req, void, Rep, void> m_service;
    iox2::Server<Service, Req, void, Rep, void> m_server;
};

// ---------------------------------------------------------------------------
// 客户端（每实例一条常驻接收线程；move-only）
// ---------------------------------------------------------------------------
template <typename Req, typename Rep>
class RpcClient final : protected Endpoint {
  public:
    // 同 RpcServer：收口审计开关控制显式 QoS 入口
#ifdef YXIPC_DISABLE_QOS_OVERRIDE
    static auto create(const char* name) // 收口审计：显式 QoS 入口消失
#else
    static auto create(const char* name, const RpcServiceOptions& svc_opts = {})
#endif
        -> bb::Expected<RpcClient, Error> {
#ifdef YXIPC_DISABLE_QOS_OVERRIDE
        const RpcServiceOptions svc_opts{}; // 收口态：恒空 = 全走 config 文件
#endif
        auto s = detail::build_rpc_service<Req, Rep>(name, svc_opts);
        if (!s.has_value()) {
            return bb::Unexpected<Error>{s.error()};
        }
        auto c = s.value().client_builder().create();
        if (!c.has_value()) {
            return bb::Unexpected<Error>{Error{Error::Kind::PortCreateFailed,
                "Client 端口创建失败"}};
        }
        auto core = std::make_shared<RpcClientCore<Req, Rep>>(std::move(c).value());
        // 专属接收线程（岗位适配：长活循环不用线程池——见头注释线程模型段）
        core->worker = std::thread{rpc_receiver_loop<Req, Rep>, core};
        // 配对通知（12-03 定稿：RPC 请求到达 = 低频延迟敏感源，配对 event 即醒）。
        // best-effort：open_or_create 失败静默——对端 server 不配对时只是无门铃
        //（server 侧节拍兜底照样收得到，只是延迟回到节拍级）
        auto doorbell = SignalNotifier::create(name);
        return RpcClient{std::move(core),
                         doorbell.has_value() ? std::move(doorbell).value()
                                              : std::optional<SignalNotifier>{}};
    }

    ~RpcClient() {
        if (m_core != nullptr) {
            m_core->shutdown(); // 幂等：停线程 + join（线程活得比所有句柄长）
        }
    }
    RpcClient(const RpcClient&) = delete;
    RpcClient& operator=(const RpcClient&) = delete;
    RpcClient(RpcClient&&) = default;
    RpcClient& operator=(RpcClient&&) = default;

    // ---------------- 异步层 ----------------
    // 发出即返回；可同时存在任意多个在途请求（受服务 QoS 限制）。
    // 句柄析构【不】取消（超时≠取消）；显式放弃请用 PendingCall::cancel()
    auto send(const Req& request)
        -> bb::Expected<PendingCall<Req, Rep>, iox2::RequestSendError> {
        auto r = m_core->client.send_copy(request);
        if (!r.has_value()) { // 仅 Expected 层：发送失败 → Err（send 无数据有无概念，无 Optional 层）
            return bb::Unexpected<iox2::RequestSendError>{r.error()};
        }
        if (m_doorbell.has_value()) { // 配对门铃：server 即醒收请求（失败静默——节拍兜底）
            (void)m_doorbell->notify(0);
        }
        auto slot = std::make_shared<PendingSlot<Rep>>();
        {
            std::lock_guard<std::mutex> lk(m_core->mx);
            m_core->actives.push_back(typename RpcClientCore<Req, Rep>::Active{
                slot, bb::Optional<typename RpcClientCore<Req, Rep>::PendingResponse>{
                          std::move(r).value()},
                false});
        }
        return PendingCall<Req, Rep>{slot, m_core};
    }

    // ---------------- 同步层（线程版，M1.5 核心）----------------
    // 阻塞直到首条响应或超时；三态：Ok(Some)=响应 / Ok(None)=纯超时→自动 cancel
    // （超时即放弃：迟到响应不可达，释放资源并给 server 断开标记）/ Err=真错误
    // 成功路径不取消：剩余流式响应继续被收集到 server 答完为止（一次性语义的需求
    // 出现时再讨论"成功也取消"）
    auto send_and_wait(const Req& request, std::chrono::milliseconds timeout = std::chrono::milliseconds{100})
        -> bb::Expected<bb::Optional<Rep>, iox2::RequestSendError> {
        auto call = send(request);
        if (!call.has_value()) {
            return bb::Unexpected<iox2::RequestSendError>{call.error()};
        }
        auto first = call.value().wait_first(timeout);
        if (!first.has_value()) {
            // Optional 层为空（Expected 层已过）= 纯超时 → 超时即放弃（2026-11-12 语义修订）
            call.value().cancel();
        }
        return first; // Optional<Rep> 隐式入 Expected（①同型通道）
    }

  private:
    explicit RpcClient(std::shared_ptr<RpcClientCore<Req, Rep>>&& core,
                       std::optional<SignalNotifier>&& doorbell)
        : m_core{std::move(core)}
        , m_doorbell{std::move(doorbell)} {
    }

    std::shared_ptr<RpcClientCore<Req, Rep>> m_core;
    std::optional<SignalNotifier> m_doorbell; // 同名 event 服务的 notify 端（可空=降级）
};

} // namespace yxipc

#endif
