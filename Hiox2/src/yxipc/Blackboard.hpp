#ifndef YXIPC_BLACKBOARD_HPP
#define YXIPC_BLACKBOARD_HPP

// ===========================================================================
// yxipc::Blackboard —— iceoryx2 blackboard 门面（M3：状态平面）
//
//   写端  BlackboardWriter<K, V>::create(name, initial_entries, svc_opts)
//             -> Expected<BlackboardWriter, Error>      创建黑板 + 写入初始键值
//         BlackboardWriter<K, V>::create_with_placeholder_keys(name, keys, svc_opts)
//             -> Expected<BlackboardWriter, Error>      占位键版（键位预留，演进解法）
//         set(key, value) -> Expected<void, Error>      覆盖式写最新值
//   读端  BlackboardReader<K, V>::create(name, svc_opts) -> Expected<BlackboardReader, Error>
//         get(key) -> Expected<V, Error>                读当前值（读不消费，值常驻）
//         get_tracked(key) -> Expected<BlackboardValue<V>, Error>   带凭据版
//         is_up_to_date(key, cached) -> Expected<bool, Error>       廉价变更检测
//
// 语义定位（2026-11-13 定稿，资产 11/13）：
//   * 黑板 = **状态平面**：键→当前值，常驻共享内存；读不消费、写覆盖——与事件池
//     （pubsub 流/req-resp 会话）互补，不互通。晚到的读者 get() 直接拿到最新值，
//     无需 history/catch-up（对比 pubsub 晚到者的补收机制——这是"状态"与"流"的本质分界）
//   * **键集合创建时定格**：条目只能由创建者的 initial_entries 注册，写端 set 只能
//     更新已注册键，不能后加键（EntryDoesNotExist）；写端重启接续暂不支持（见下）
//   * **每键仅一个写句柄**（HandleAlreadyExists）：写端创建时**预借用全部席位**
//     （键集合定格 → 席位从出生常驻），set 热路径 = 纯二分查找，零席位操作
//   * **无通知、读者自理**（资产 11）：变更检测 = 值内容自判（值里带计数器/时间戳/
//     有效位）或 get_tracked + is_up_to_date 凭据对（代龄数字比对）
//   * **写端接续（take_over，M4 阶段 2 件 C）**：create 撞 AlreadyExists（服务已由
//     先前实例定格）→ 自动 open 兜底附着、沿用黑板现值接着写——写端重启"接着写"
//     是唯一正确语义（生产风险点修复：原来重启必撞 AlreadyExists 需手工清残留）。
//     接续路径上 initial_entries 仅用于对齐键集合（值被忽略）；观测到在册写端 >1
//     （旧实例未退净）时 WARN + observed_writer_count() 供上层自查
//   * KeyType 约束：trivially copyable + operator== + **operator<**（二分查找需要，
//     2026-11-18 查找结构升级）+ IOX2_TYPE_NAME（自定义键范式）
//   * **写端心跳约定（M4 尾款）**：K 键值类型含 `uint64_t stamp_ns` 成员，写端每轮
//     扫写刷 monotonic_now_ns()（总线安静也刷）；Hub::add_health_source 按节拍查
//     该时戳年龄判写端失活/恢复——时钟可比性由 monotonic_now_ns 单点保证（见下）
//   * 查找结构（2026-11-18 升级）：**有序 vector + 二分**——键集合定格 = 建后只读，
//     是二分的最佳场景（缓存友好，常见比 hash 更快）；键模型 K（报文级键，资产 14）
//     下键数 = 报文数（几百），二分 ≈ 10 次比较，噪音级
// ===========================================================================

#include "yxipc/Endpoint.hpp"
#include "yxipc/Error.hpp"
#include "yxipc/Runtime.hpp"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <iostream>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace yxipc {

namespace bb = ::iox2::bb;

// ---------------------------------------------------------------------------
// 单调钟纳秒时戳（K 键黑板的"写端心跳"时钟约定，M4 尾款健康监控的地基）：
//   * 写端每轮扫写统一刷 value.stamp_ns = monotonic_now_ns()——**总线安静也刷**
//     （"写端活"的信号 = 时戳前进，不是值变化；写端形状详见
//     bench/bench_blackboard_kkey.cpp 头注释【写端刷写形状】）；
//   * 读端（含 Hub::add_health_source）用同一函数取 now 算年龄 now - stamp_ns；
//   * 时钟可比性：steady_clock = CLOCK_MONOTONIC，Linux 上系统级（自 boot 起算），
//     **跨进程可比**、不受改时/NTP 跳变影响；suspend 期间停走（写端读端一起停，
//     差值不跳 → STR 唤醒不会误报）。跨 reboot 不可比（黑板是共享内存，同机同
//     开机周期，无此场景）。
//   ⚠ 谁自己发明时戳来源（clock()/gettimeofday/递增计数器），谁破坏可比性——
//     健康监控必误报/漏报，写端读端一律走本函数。
// ---------------------------------------------------------------------------
inline auto monotonic_now_ns() -> uint64_t {
    return static_cast<uint64_t>(
        std::chrono::steady_clock::now().time_since_epoch().count());
}

// ---------------------------------------------------------------------------
// 服务级选项（blackboard）：创建定格；opener 侧同键为"至少须支持"的容量校验。
// **逐键穿透**：留空的键独立走 config 文件 [defaults.blackboard]。
// ⚠ 混合场景禁用：双侧要么全空要么同一组显式值（详见 Channel.hpp 服务级选项注释）
// ---------------------------------------------------------------------------
struct BlackboardServiceOptions {
    bb::Optional<uint64_t> max_readers;
    bb::Optional<uint64_t> max_nodes;
};

namespace detail {

// ⚠ 同 Signal.hpp 坑位：IOX2_BUILDER_OPTIONAL 生成的 setter 右值限定（&&），须 std::move 调
template <typename Builder>
auto apply_blackboard_options(Builder& builder, const BlackboardServiceOptions& o) -> void {
    if (o.max_readers.has_value()) { std::move(builder).max_readers(*o.max_readers); }
    if (o.max_nodes.has_value())   { std::move(builder).max_nodes(*o.max_nodes); }
}

inline auto to_error(const iox2::BlackboardCreateError& e, const char* name) -> Error {
    using E = iox2::BlackboardCreateError;
    switch (e) {
    case E::AlreadyExists:
        // Kind::ServiceExists = 门面内部控制流信号（create 捕获后走 open 兜底）；
        // 若外泄到调用方 = open 兜底也失败了，文案按兜底失败语境写
        return Error{Error::Kind::ServiceExists,
            std::string("黑板 '") + name + "' 已存在，且 open 兜底附着也失败。"
            "处置：确认服务类型/键类型与先到者一致（IOX2_TYPE_NAME 同名同布局）；"
            "持续失败则 rm -rf /tmp/iceoryx2/services/* 清残留"};
    case E::NoEntriesProvided:
        return Error{Error::Kind::ServiceCreateFailed,
            std::string("黑板 '") + name + "' 至少需要一条初始键值（键集合创建时定格）"};
    case E::ServiceInCorruptedState:
        return Error{Error::Kind::ServiceOpenOther,
            std::string("黑板 '") + name + "' 报 CorruptedState：多为底层错误降级映射（资产9），"
            "IOX2_LOG_LEVEL=debug 看真实原因；先清 /tmp/iceoryx2/services/* 排除尸体"};
    default:
        return Error{Error::Kind::ServiceCreateFailed,
            std::string("黑板 '") + name + "' 创建失败（枚举 "
            + std::to_string(static_cast<int>(e)) + "）"};
    }
}

inline auto to_error(const iox2::BlackboardOpenError& e, const char* name) -> Error {
    using E = iox2::BlackboardOpenError;
    switch (e) {
    case E::DoesNotExist:
        return Error{Error::Kind::ServiceOpenOther,
            std::string("黑板 '") + name + "' 不存在：先由创建者侧 BlackboardWriter::create"};
    case E::DoesNotSupportRequestedAmountOfReaders:
    case E::DoesNotSupportRequestedAmountOfNodes:
        return Error{Error::Kind::ServiceOpenCapacity,
            std::string("黑板 '") + name + "' 的容量被先到者定格：本进程显式要求大于现值"};
    case E::IncompatibleKeys:
        return Error{Error::Kind::ServiceOpenIncompatible,
            std::string("黑板 '") + name + "' 的键类型与本进程不同（Key 类型同名冲突）"};
    case E::ServiceInCorruptedState:
        return Error{Error::Kind::ServiceOpenOther,
            std::string("黑板 '") + name + "' 报 CorruptedState：多为底层错误降级映射（资产9）"};
    default:
        return Error{Error::Kind::ServiceOpenOther,
            std::string("黑板 '") + name + "' open 失败（枚举 "
            + std::to_string(static_cast<int>(e)) + "）"};
    }
}

// ---------------------------------------------------------------------------
// 键槽缓存：有序 vector + 二分查找
//   * unique_ptr 包裹 = 槽体钉死不动（unique_ptr 可移动），find_or_lease 返回的
//     句柄指针不因后续插入失效；代价一次间接解引用，噪音级
//   * 二分比较用 operator< 两次表达相等（不要求 operator==）
// ---------------------------------------------------------------------------
template <typename KeyType, typename Handle>
struct KeySlot {
    KeyType key;
    Handle handle;
    // C++17 聚合不能用括号构造（make_unique 走 new T(args)），显式给出构造函数
    KeySlot(const KeyType& k, Handle&& h)
        : key{k}
        , handle{std::move(h)} {
    }
};

template <typename KeyType, typename Handle>
auto sorted_slot_find(std::vector<std::unique_ptr<KeySlot<KeyType, Handle>>>& slots,
                      const KeyType& key) -> KeySlot<KeyType, Handle>* {
    auto it = std::lower_bound(slots.begin(), slots.end(), key,
        [](const std::unique_ptr<KeySlot<KeyType, Handle>>& slot, const KeyType& k) {
            return slot->key < k;
        });
    if (it != slots.end() && !(key < (*it)->key)) {
        return it->get();
    }
    return nullptr;
}

template <typename KeyType, typename Handle>
auto sorted_slot_lease(std::vector<std::unique_ptr<KeySlot<KeyType, Handle>>>& slots,
                       const KeyType& key, Handle&& handle) -> KeySlot<KeyType, Handle>* {
    auto it = std::lower_bound(slots.begin(), slots.end(), key,
        [](const std::unique_ptr<KeySlot<KeyType, Handle>>& slot, const KeyType& k) {
            return slot->key < k;
        });
    return slots.emplace(it, std::make_unique<KeySlot<KeyType, Handle>>(
                                  key, std::move(handle)))
        ->get();
}

} // namespace detail

// ===========================================================================
// 写端（创建者）
// ===========================================================================
template <typename KeyType, typename ValueType>
class BlackboardWriter final : protected Endpoint {
  public:
    // 创建黑板并注册初始键值（键集合从此定格；至少一条，否则拒绝）。
    // 两跳工厂（M4 阶段 2 件 C）：第一跳 creator 撞 AlreadyExists（服务已被先前
    // 实例定格）→ 第二跳 opener 兜底附着、沿用现值接着写（写端重启 take_over）。
    // 接续路径上 initial_entries 仅用于对齐键集合（值被忽略）——同一份代码重启
    // 自然一致；键集合真的变了 = 上层设计变更，lease 阶段人话告警。
    // QoS 入口纪律：initial_entries 非 QoS，收口审计模式下保留；svc_opts 留空 =
    // 逐键穿透 config 文件；收口审计开关 YXIPC_DISABLE_QOS_OVERRIDE 定义时
    // svc_opts 入口编译期消失（详见 Channel.hpp pub 侧注释）
#ifdef YXIPC_DISABLE_QOS_OVERRIDE
    static auto create(const char* name,
                       const std::vector<std::pair<KeyType, ValueType>>& initial_entries)
#else
    static auto create(const char* name,
                       const std::vector<std::pair<KeyType, ValueType>>& initial_entries,
                       const BlackboardServiceOptions& svc_opts = {})
#endif
        -> bb::Expected<BlackboardWriter, Error> {
#ifdef YXIPC_DISABLE_QOS_OVERRIDE
        const BlackboardServiceOptions svc_opts{}; // 收口态：恒空 = 全走 config 文件
#endif
        if (initial_entries.empty()) {
            return bb::Unexpected<Error>{Error{Error::Kind::ServiceCreateFailed,
                std::string("黑板 '") + name + "' 至少需要一条初始键值（键集合创建时定格）"}};
        }
        auto sn = service_name(name);
        if (!sn.has_value()) {
            return bb::Unexpected<Error>{sn.error()};
        }

        // 第一跳：creator（键集合在此定格；新服务走这里）
        auto creator = node().service_builder(sn.value()).template blackboard_creator<KeyType>();
        detail::apply_blackboard_options(creator, svc_opts);
        for (const auto& entry : initial_entries) {
            // ⚠ add 右值限定（&&）：原地注册 + 返回自引用（返回值可丢弃）
            std::move(creator).template add<ValueType>(entry.first, entry.second);
        }
        auto first_hop = std::move(creator).create();
        if (first_hop.has_value()) {
            return assemble(std::move(first_hop).value(), name, keys_of(initial_entries),
                            false /*首跳成功=全新创建，无残留可清*/);
        }

        // 第二跳：open 兜底（take_over）。触发条件 = 服务已存在（先前实例定格过）；
        // 其它创建错误与兜底无关，直接传播
        if (first_hop.error() != iox2::BlackboardCreateError::AlreadyExists) {
            return bb::Unexpected<Error>{detail::to_error(first_hop.error(), name)};
        }
        auto opener = node().service_builder(sn.value()).template blackboard_opener<KeyType>();
        detail::apply_blackboard_options(opener, svc_opts); // open 侧 = "至少须支持"容量校验
        auto second_hop = std::move(opener).open();
        if (!second_hop.has_value()) {
            return bb::Unexpected<Error>{Error{Error::Kind::ServiceCreateFailed,
                std::string("黑板 '") + name + "' 已存在但接续附着失败："
                + detail::to_error(second_hop.error(), name).what}};
        }
        std::cerr << "yxipc: 黑板 '" << name
                  << "' 已由先前实例创建，写端以接续模式附着（initial_entries 的值被忽略，沿用现值）"
                  << std::endl;
        return assemble(std::move(second_hop).value(), name, keys_of(initial_entries),
                        true /*take_over：接续附着，先清死节点残留*/);
    }

    // 占位键版创建（2026-11-18 补齐 add_with_default 出口）：键先注册、值取默认构造，
    // 为未来演进预留键位。今天不写 ≠ 明天不写——键集合定格的演进解法。
    // 同样两跳：撞已存在 → open 接续（与 create 的 take_over 语义一致）
#ifdef YXIPC_DISABLE_QOS_OVERRIDE
    static auto create_with_placeholder_keys(const char* name, const std::vector<KeyType>& keys)
#else
    static auto create_with_placeholder_keys(const char* name,
                                             const std::vector<KeyType>& keys,
                                             const BlackboardServiceOptions& svc_opts = {})
#endif
        -> bb::Expected<BlackboardWriter, Error> {
#ifdef YXIPC_DISABLE_QOS_OVERRIDE
        const BlackboardServiceOptions svc_opts{}; // 收口态：恒空 = 全走 config 文件
#endif
        if (keys.empty()) {
            return bb::Unexpected<Error>{Error{Error::Kind::ServiceCreateFailed,
                std::string("黑板 '") + name + "' 至少需要一个占位键（键集合创建时定格）"}};
        }
        auto sn = service_name(name);
        if (!sn.has_value()) {
            return bb::Unexpected<Error>{sn.error()};
        }

        auto creator = node().service_builder(sn.value()).template blackboard_creator<KeyType>();
        detail::apply_blackboard_options(creator, svc_opts);
        for (const auto& key : keys) {
            std::move(creator).template add_with_default<ValueType>(key); // 值 = ValueType{}
        }
        auto first_hop = std::move(creator).create();
        if (first_hop.has_value()) {
            return assemble(std::move(first_hop).value(), name, keys,
                            false /*首跳成功=全新创建，无残留可清*/);
        }

        if (first_hop.error() != iox2::BlackboardCreateError::AlreadyExists) {
            return bb::Unexpected<Error>{detail::to_error(first_hop.error(), name)};
        }
        auto opener = node().service_builder(sn.value()).template blackboard_opener<KeyType>();
        detail::apply_blackboard_options(opener, svc_opts);
        auto second_hop = std::move(opener).open();
        if (!second_hop.has_value()) {
            return bb::Unexpected<Error>{Error{Error::Kind::ServiceCreateFailed,
                std::string("黑板 '") + name + "' 已存在但接续附着失败："
                + detail::to_error(second_hop.error(), name).what}};
        }
        std::cerr << "yxipc: 黑板 '" << name
                  << "' 已由先前实例创建，写端以接续模式附着（占位键表仅用于对齐，沿用现值）"
                  << std::endl;
        return assemble(std::move(second_hop).value(), name, keys,
                        true /*take_over：接续附着，先清死节点残留*/);
    }

    // 覆盖式写最新值（写不消费的对偶：读也不消费——两面都只看"当前值"）。
    // 键未注册 → 错误（键集合创建时定格，不能后加）
    auto set(const KeyType& key, const ValueType& value) -> bb::Expected<void, Error> {
        auto* slot = detail::sorted_slot_find(m_slots, key);
        if (slot == nullptr) {
            return bb::Unexpected<Error>{Error{Error::Kind::PortCreateFailed,
                std::string("键未注册：黑板条目集合创建时定格，无法后加键。"
                            "处置：创建时用 create_with_placeholder_keys 预留该键，"
                            "或加入 initial_entries 重建")}};
        }
        slot->handle.update_with_copy(value); // void：句柄在手，写入不可能失败
        return {};
    }

    // 创建时刻的在册写端数（含本进程自己）。>= 2 = 本进程之外还有写端
    // （写端重启场景旧实例未退净）——entry 锁保证写不损坏，但两写端轮流刷会
    // 造成值跳变，应排查旧实例。只在创建时观测一次，后续不变
    auto observed_writer_count() const -> uint64_t {
        return m_observed_writer_count;
    }

  private:
    explicit BlackboardWriter(iox2::PortFactoryBlackboard<Service, KeyType>&& s,
                              iox2::Writer<Service, KeyType>&& w,
                              uint64_t observed_writer_count,
                              const std::vector<KeyType>& keys)
        : m_service{std::move(s)}
        , m_writer{std::move(w)}
        , m_observed_writer_count{observed_writer_count} {
        // 预借用全部写席位：键集合定格 → 席位从出生常驻，set 热路径 = 纯二分查找
        m_slots.reserve(keys.size());
        for (const auto& key : keys) {
            lease(key);
        }
    }

    // entries 键序列提取（assemble 的 lease 入参；值不参与——接续路径上值被忽略）
    static auto keys_of(const std::vector<std::pair<KeyType, ValueType>>& entries)
        -> std::vector<KeyType> {
        std::vector<KeyType> keys;
        keys.reserve(entries.size());
        for (const auto& entry : entries) {
            keys.push_back(entry.first);
        }
        return keys;
    }

    // 两跳共用的装配尾段：拿 writer 端口 + 预借用全部键席位 + 双写端观测
    // （键集合定格 → 席位从出生常驻，set 热路径 = 纯二分查找）。
    // is_take_over=true（open 兜底路径）：先清扫死节点残留——实测（12-10）旧写端
    // kill -9 后 writer 席位会被 on-open 清扫释放，但**键级写句柄残留**不清，
    // 借句柄必撞 HandleAlreadyExists；显式清扫一次把它带走
    static auto assemble(iox2::PortFactoryBlackboard<Service, KeyType>&& s,
                         const char* name,
                         const std::vector<KeyType>& keys,
                         const bool is_take_over)
        -> bb::Expected<BlackboardWriter, Error> {
        if (is_take_over) {
            s.try_cleanup_dead_nodes(); // 清旧实例残留（writer 席位/键句柄）；无死节点时无害
        }
        auto w = s.writer_builder().create(); // 右值限定，必须 move
        if (!w.has_value()) {
            const bool writer_in_use =
                (w.error() == iox2::WriterCreateError::ExceedsMaxSupportedWriters);
            return bb::Unexpected<Error>{Error{Error::Kind::PortCreateFailed,
                writer_in_use
                    ? std::string("黑板 '") + name
                        + "' 拿不到写端口：已有一个写端在册（黑板天生单写端，max_writers=1 "
                          "硬编码）。写端重启场景请等旧实例退净重试；误启双实例则排查运维"
                    : std::string("黑板 '") + name + "' Writer 端口创建失败（枚举 "
                        + std::to_string(static_cast<int>(w.error())) + "）"}};
        }
        // 双写端观测：黑板天生单写端（max_writers=1 硬编码），能走到这里本值恒为 1；
        // 保留观测位，iceoryx2 未来放开多写端时此处即"旧实例未退净"的告警触发点
        const uint64_t observed_writers = s.dynamic_config().number_of_writers();
        // 直接构造返回值（lease 循环在 ctor 内完成——类内函数体的具名局部对象
        // 触发 incomplete type，返回临时对象则无此问题）
        return BlackboardWriter{std::move(s), std::move(w).value(), observed_writers, keys};
    }

    // 借一个键的写句柄并按序入槽（create 预借用路径；运行期正常不会走到失败分支）
    auto lease(const KeyType& key) -> void {
        auto r = m_writer.template entry<ValueType>(key);
        if (!r.has_value()) {
            // 借不到的两态人话：键不存在（接续路径键集合不一致）vs 句柄被占
            // （另一写端在册——observed_writer_count 已 WARN，这里补现象级提示）
            const char* reason = (r.error() == iox2::EntryHandleMutError::EntryDoesNotExist)
                ? "预借用写句柄失败：键不在现板键集合中（接续附着时创建参数与现有键集合不一致）"
                : "预借用写句柄失败：该键的写句柄已被占用（另一写端实例在册，疑似旧实例未退出）";
            std::cerr << "yxipc: " << reason << std::endl;
            return;
        }
        detail::sorted_slot_lease(m_slots, key, std::move(r).value());
    }

    iox2::PortFactoryBlackboard<Service, KeyType> m_service;
    iox2::Writer<Service, KeyType> m_writer;
    uint64_t m_observed_writer_count = 1;
    std::vector<std::unique_ptr<detail::KeySlot<KeyType,
    iox2::EntryHandleMut<Service, KeyType, ValueType>>>> m_slots;
};

// ===========================================================================
// 读端（打开者）——读不消费，值常驻；晚到读者 get() 直达最新值（无需补收机制）
// ===========================================================================
template <typename KeyType, typename ValueType>
class BlackboardReader final : protected Endpoint {
  public:
    // 同 BlackboardWriter：收口审计开关控制显式 QoS 入口
#ifdef YXIPC_DISABLE_QOS_OVERRIDE
    static auto create(const char* name) // 收口审计：显式 QoS 入口消失
#else
    static auto create(const char* name, const BlackboardServiceOptions& svc_opts = {})
#endif
        -> bb::Expected<BlackboardReader, Error> {
#ifdef YXIPC_DISABLE_QOS_OVERRIDE
        const BlackboardServiceOptions svc_opts{}; // 收口态：恒空 = 全走 config 文件
#endif
        auto sn = service_name(name);
        if (!sn.has_value()) {
            return bb::Unexpected<Error>{sn.error()};
        }
        auto builder = node().service_builder(sn.value()).template blackboard_opener<KeyType>();
        detail::apply_blackboard_options(builder, svc_opts);
        auto r = std::move(builder).open(); // 右值限定，必须 move
        if (!r.has_value()) {
            return bb::Unexpected<Error>{detail::to_error(r.error(), name)};
        }
        auto s = std::move(r).value();
        auto rd = s.reader_builder().create(); // 右值限定，必须 move
        if (!rd.has_value()) {
            return bb::Unexpected<Error>{Error{Error::Kind::PortCreateFailed,
                "Reader 端口创建失败"}};
        }
        return BlackboardReader{std::move(s), std::move(rd).value()};
    }

    // 读当前值（返回副本；读不消费——下次读还是最新值）。键未注册 → 错误。
    // 变更检测（资产 11 读者自理）：值里带计数器/时间戳/有效位，比对即知有没有变
    auto get(const KeyType& key) -> bb::Expected<ValueType, Error> {
        auto* handle = find_or_lease(key); // 未租借键在此懒租借（按序入槽）
        if (handle == nullptr) {
            return lease_error();
        }
        auto wrapped = handle->get();
        // operator* 返回 V& 左值引用——直接 return 会让 Expected(U&&) 推导出 U=V&，
        // 关掉隐式通道①（判卷同款机制），故显式构造出值副本
        return ValueType{*wrapped};
    }

    // ---- 追踪版读 + 廉价变更检测（2026-11-18 补齐代龄计数器出口）----
    // 读当前值，返回"带凭据的包裹"：*wrapped 取值；wrapped 本身是 is_up_to_date 的凭据
    // （内含代龄计数器：每写一次 +1 的 entry 版本号）
    auto get_tracked(const KeyType& key)
        -> bb::Expected<iox2::BlackboardValue<ValueType>, Error> {
        auto* handle = find_or_lease(key); // 未租借键在此懒租借（按序入槽）
        if (handle == nullptr) {
            return lease_error();
        }
        return handle->get();
    }

    // 廉价变更检测：cached 来自上次 get_tracked；true = 没变（纯代龄数字比对，
    // 无 operator==、无拷值）。false = 有更新的写入 → get_tracked 刷新凭据。
    // 注：底层取向"宁可误报、绝不漏报"（读写竞态窗口里代龄可能偏旧，源码注释实证）
    auto is_up_to_date(const KeyType& key, iox2::BlackboardValue<ValueType>& cached)
        -> bb::Expected<bool, Error> {
        auto* handle = find_or_lease(key); // 未租借键在此懒租借（按序入槽）
        if (handle == nullptr) {
            return lease_error();
        }
        return handle->is_up_to_date(cached);
    }

  private:
    explicit BlackboardReader(iox2::PortFactoryBlackboard<Service, KeyType>&& s,
                              iox2::Reader<Service, KeyType>&& r)
        : m_service{std::move(s)}
        , m_reader{std::move(r)} {
    }

    // 读端键按需租借（无法预知调用方会查哪些键）：首次 get/get_tracked 时按序入槽
    auto lease_error() -> bb::Unexpected<Error> {
        return bb::Unexpected<Error>{Error{Error::Kind::PortCreateFailed,
            std::string("键未注册：黑板条目集合创建时定格。"
                        "处置：确认创建者侧 initial_entries 包含该键")}};
    }

    auto find_or_lease(const KeyType& key)
        -> iox2::EntryHandle<Service, KeyType, ValueType>* {
        if (auto* slot = detail::sorted_slot_find(m_slots, key)) {
            return &slot->handle;
        }
        auto r = m_reader.template entry<ValueType>(key);
        if (!r.has_value()) {
            return nullptr;
        }
        return &detail::sorted_slot_lease(m_slots, key, std::move(r).value())->handle;
    }

    iox2::PortFactoryBlackboard<Service, KeyType> m_service;
    iox2::Reader<Service, KeyType> m_reader;
    std::vector<std::unique_ptr<detail::KeySlot<KeyType,
        iox2::EntryHandle<Service, KeyType, ValueType>>>> m_slots;
};

} // namespace yxipc

#endif
