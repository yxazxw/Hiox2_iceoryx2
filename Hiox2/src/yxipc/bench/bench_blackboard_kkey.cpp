// ===========================================================================
// bench_blackboard_kkey —— M4 阶段 0：K 键（报文级键）黑板基准实验
//
// 用数据回答"黑板以什么姿势进 M4"的四个问题（学习路径 2026-12-01 定稿）：
//   Q1 建板耗时：几百 can_id 一次注册（键集合定格 + 写端预借用全部席位）
//      + 读端打开与懒租借全板的启动税
//   Q2 set 延迟：单键/随机键 set 分布；全板扫写单轮耗时（对照 10ms CAN 周期预算）
//   Q3 位提取开销：纯提取 ns/信号；全板读+提取（ConfMMap extractValue 同款语义）；
//      is_up_to_date 全板变更检测扫（黑板"读者自理"的代税）
//   Q4 多读者并发：1 写线程按 10ms 周期全板扫写 + R∈{1,2,4} 读线程全速轮询，
//      看 entry 读写锁争用下扫写/轮询的退化
//
// 键值布局 = K 模型定稿形状：键 = can_id（稀疏散布）；值 = 原始 payload ≤64B
// + 写入时戳（M4 尾款"节拍查时戳"健康监控的时戳键，一并验证布局可行）
//
// 用法：bench_blackboard_kkey [键数=512]   （必须 -O2 编译，CMake 已设）
// ===========================================================================

#include "yxipc/Blackboard.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <memory>
#include <optional>
#include <sstream>
#include <string>
#include <thread>
#include <utility>
#include <vector>

namespace {

using yxipc::BlackboardReader;
using yxipc::BlackboardWriter;

using Clock = std::chrono::steady_clock; // 不用 clock_t：与 <ctime> 的 clock_t 撞名

// ---- 键/值布局（K 模型定稿形状）----
struct CanIdKey {
    static constexpr const char* IOX2_TYPE_NAME = "CanIdKey";
    uint32_t id;
    auto operator==(const CanIdKey& rhs) const -> bool {
        return id == rhs.id;
    }
    auto operator<(const CanIdKey& rhs) const -> bool {
        return id < rhs.id;
    }
};

// 值 = 原始 payload（CANFD ≤64B；经典 CAN 用前 8B）+ 写入时戳（健康监控时戳键）
struct CanKv {
    static constexpr const char* IOX2_TYPE_NAME = "CanKv";
    std::array<std::byte, 64> data;
    uint64_t stamp_ns;
};

constexpr const char* SERVICE_NAME = "yxipc/bench/kkey";
constexpr uint32_t SIGNAL_COUNT = 8;
// 每帧 8 信号布局（填满经典 CAN 8B：6×8bit + 12bit + 4bit = 64bit）
constexpr uint32_t SIGNAL_START[SIGNAL_COUNT] = {0, 8, 16, 24, 32, 40, 48, 60};
constexpr uint32_t SIGNAL_LEN[SIGNAL_COUNT] = {8, 8, 8, 8, 8, 8, 12, 4};

// ---- 位提取（ConfMMap extractValue 同款语义：起始位 + 位长，小端整字节取样）----
/*
【内存布局示意图】
				   p[1] (高地址)
		+----+----+----+----+----+----+----+----+
		15   14   13   12   11   10   9    8
		+----+----+----+----+----+----+----+----+
		bit7 bit6 bit5 bit4 bit3 bit2 bit1 bit0
		+----+----+----+----+----+----+----+----+
                   p[0] (低地址)                       
        +----+----+----+----+----+----+----+----+   
全局位:   7    6    5    4    3    2    1    0      
        +----+----+----+----+----+----+----+----+   
字节位:  bit7 bit6 bit5 bit4 bit3 bit2 bit1 bit0    
        +----+----+----+----+----+----+----+----+   

*/
// 参数：data = payload 首地址；start_bit = 起始全局位号（LSB0 小端，跨字节连续编号，
// 见上图）；bit_len = 位长（≤64）。返回 = 提取出的无符号原始值（物理值换算归业务侧）
inline auto extract_signal(const std::byte* data, uint32_t start_bit, uint32_t bit_len)
    -> uint64_t {
    const auto* p = reinterpret_cast<const uint8_t*>(data);
    const uint32_t first = start_bit / 8;
    const uint32_t last = (start_bit + bit_len - 1) / 8;
    uint64_t raw = 0;
    for (uint32_t i = first; i <= last; ++i) {
        raw |= static_cast<uint64_t>(p[i]) << (8u * (i - first));
    }
    raw >>= start_bit % 8;
    if (bit_len < 64) {
        raw &= (1ull << bit_len) - 1;
    }
    return raw;
}

// ---- LCG 随机键序（真实总线 can_id 跳变形态）----
// seed = 调用方持有的随机状态（引用传入、原地迭代）；返回 31 位伪随机数
inline auto next_rand(uint64_t& seed) -> uint64_t {
    seed = seed * 6364136223846793005ull + 1442695040888963407ull;
    return seed >> 33;
}

// a→b 两时刻的纳秒差（steady_clock：单调钟，不受系统改时/NTP 影响，测耗时专用）
auto ns_between(Clock::time_point a, Clock::time_point b) -> uint64_t {
    return static_cast<uint64_t>(
        std::chrono::duration_cast<std::chrono::nanoseconds>(b - a).count());
}

// 纳秒值 → 自适应单位字符串：<1µs 显示 "xxxns"，<1ms 显示 "xx.xxus"，否则 "x.xxms"
auto fmt_ns(uint64_t v) -> std::string {
    std::ostringstream os;
    if (v >= 1000000) {
        os << std::fixed << std::setprecision(2) << v / 1e6 << "ms";
    } else if (v >= 1000) {
        os << std::fixed << std::setprecision(2) << v / 1e3 << "us";
    } else {
        os << v << "ns";
    }
    return os.str();
}

// 打印一行统计摘要。tag = 测量项名称；xs = 每次操作的耗时样本（纳秒），先排序再取分位。
// 输出字段（例：n=3 p50=7.33ms p90=7.33ms p99=7.33ms max=8.16ms mean=6.87ms）：
//   n        = 样本数（该测量项总共测了多少次）
//   p50      = 中位数——一半样本比它快，看"典型速度"用它
//   p90/p99  = 90%/99% 分位——最慢的 10%/1% 样本的门槛，看"尾部抖动"用它
//   max      = 最坏一次（偶发调度切入/页错误等离群点，单看它容易被吓到）
//   mean     = 算术平均值（受离群点拖累，参考值）
// 上例解读：共测 3 次，典型耗时 7.33ms，最坏一次 8.16ms，平均 6.87ms
auto print_stats(const char* tag, const std::vector<uint64_t>& xs) -> void {
    auto tmp = xs;
    std::sort(tmp.begin(), tmp.end());
    const size_t n = tmp.size();
    if (n == 0) {
        std::cout << "  " << std::left << std::setw(46) << tag << " 无样本" << std::endl;
        return;
    }
    long double sum = 0;
    for (auto v : tmp) {
        sum += static_cast<long double>(v);
    }
    auto pick = [&](double q) -> uint64_t {
        return tmp[static_cast<size_t>(q * static_cast<double>(n - 1))];
    };
    std::cout << "  " << std::left << std::setw(46) << tag << " n=" << n
              << " p50=" << fmt_ns(pick(0.50)) << " p90=" << fmt_ns(pick(0.90))
              << " p99=" << fmt_ns(pick(0.99)) << " max=" << fmt_ns(tmp.back())
              << " mean=" << fmt_ns(static_cast<uint64_t>(sum / n)) << std::endl;
}

// 打印分节标题（Q1/Q1b/Q2/Q3/Q4 四问分隔行）
auto banner(const char* s) -> void {
    std::cout << "\n---- " << s << " ----" << std::endl;
}

// ===========================================================================
// 【写端刷写形状 · 使用技巧固化】（2026-12-02 与 yx 讨论定稿）
//
// 本 bench 的写线程（write_one_round + Q4 写线程）演示的是"周期全板扫写"形状, 推荐此方法。
// 生产落地的完整决策链：
//
// 1. 锁责任分两层，别混看：
//    * 黑板（共享内存）侧：库自带每键 entry 读写锁（Q4 并发数据实测的就是它），
//      多读者跨进程随便来——用户永远不用加锁；
//    * 写端进程内本地当前值表侧：只有"收帧线程与 flush 线程拆开共享"才需要同步。
//
// 2. 写端默认形状 = 单线程，天然无锁（岗位适配原则同源：能同线程不拆线程）：
//        loop {
//            帧 = can_read(带超时/忙轮询)              // 循环必须带节拍！
//            if (帧到) local_table[can_id] = payload   // 本地表（线程私有）
//            if (now - last_flush >= 10ms) 全板扫写黑板(local_table) // 68µs@1024键
//        }
//    ⚠ 循环若阻塞在读上无限等：总线一安静循环停摆 → tick 不动 → 黑板时戳停走
//      → 读者查时戳分不清"总线安静"和"写端死"，健康监控失效。
//
// 3. 真要拆两线程，按值大小选同步手段（不加锁 = 撕裂读：半新半旧 payload，
//    位提取信号自相矛盾，C++ 层面就是 UB）：
//    * 经典 CAN 8B payload → 每键 std::atomic<uint64_t>：8B 对齐 = 硬件单原子字，
//      收帧一条 store / flush 一条 load，免锁免撕裂（首选）；
//    * CANFD 64B 超出原子字 → 才轮到 mutex（RT 线程配优先级继承）/
//      seqlock（写者翻序号、读者校验重试）/ 双缓冲（原子翻指针读快照）。
//
// 4. 为什么默认"周期扫写"而不是"帧到即写"：
//    * 周期扫写 = 时戳持续前进（总线安静时时戳也在走）→ 读者查时戳能干净区分
//      "总线安静"vs"写端死"；一轮预算占用 0.7%（Q2 数据），代价可忽略；
//    * 帧到即写省掉本地表（无表无锁），但时戳只在帧来时前进，
//      需写端另配独立心跳兜底"写端活"检测；
//    * 读者是节拍轮询形态，写端写得再细也要等下个节拍——精细化收益被吃掉。
// ===========================================================================

// 全板扫写一轮（Q2 基线与 Q4 写线程共用同一形状：payload 埋键号 + 时戳推进）。
// 参数：board = 写端句柄；nkeys = 本轮要写的键数；key_at = 下标→键值映射；
//       stamp = 本轮统一写入的时戳（一轮一个，模拟"周期快照"语义）。
// 模板直传 key_at：避免 std::function 的间接调用税混进测量。返回失败 set 数（正常恒 0）
template <typename KeyFn>
auto write_one_round(BlackboardWriter<CanIdKey, CanKv>& board, uint32_t nkeys,
                     KeyFn&& key_at, uint64_t stamp) -> uint32_t {
    CanKv kv{};
    kv.stamp_ns = stamp;
    uint32_t errs = 0;
    for (uint32_t i = 0; i < nkeys; ++i) {
        kv.data[0] = static_cast<std::byte>(i & 0xFFu);
        kv.data[1] = static_cast<std::byte>((stamp >> 8) & 0xFFu);
        if (!board.set(key_at(i), kv).has_value()) {
            ++errs;
        }
    }
    return errs;
}

} // namespace

auto main(int argc, char** argv) -> int {
    uint32_t nkeys = 512;
    if (argc > 1) {
        nkeys = static_cast<uint32_t>(std::stoi(argv[1])); // argv[1] = 键数，缺省 512
    }
    auto key_at = [&](uint32_t i) { return CanIdKey{0x100u + i * 2u}; }; // 稀疏 can_id

    std::cout << "==== K 键黑板基准（M4 阶段 0）键数=" << nkeys << " 值=" << sizeof(CanKv)
              << "B(payload 64B+时戳 8B) 每帧信号=" << SIGNAL_COUNT << " ====" << std::endl;
    // 统计行图例：n=样本数；p50=中位数（典型速度）；p90/p99=分位（尾部抖动）；
    // max=最坏一次；mean=均值。单位自适应 ns/µs/ms
    std::cout << "（统计行：n=样本数 p50=中位数→典型速度 p90/p99=分位→尾部抖动 "
                 "max=最坏 mean=均值；单位自适应 ns/us/ms）" << std::endl;

    // ================================================== Q1 建板耗时
    banner("Q1 建板耗时（键集合定格 + 写端预借用全部席位）");
    std::vector<std::pair<CanIdKey, CanKv>> entries;
    entries.reserve(nkeys);
    CanKv zero{};
    for (uint32_t i = 0; i < nkeys; ++i) {
        entries.emplace_back(key_at(i), zero);
    }
    std::vector<uint64_t> create_times;
    for (int trial = 0; trial < 3; ++trial) {
        auto a = Clock::now();
        auto tmp = BlackboardWriter<CanIdKey, CanKv>::create("yxipc/bench/kkey_w", entries);
        auto b = Clock::now();
        if (!tmp.has_value()) {
            std::cout << tmp.error().what << std::endl;
            return 1;
        }
        create_times.push_back(ns_between(a, b));
    } // 丢弃板析构 = 服务即时清理，不留尸体（同名不能重创建，必须先扔才能再测）
    // 标签里键数动态拼（此前硬编码 "512"，跑 1024 键时标签失真）
    const auto create_tag =
        "建板试跑 x3（临时板量完即弃）=" + std::to_string(nkeys) + " 键注册+预借用";
    print_stats(create_tag.c_str(), create_times);

    // 第 4 次建板 = 正式板：不丢弃，Q1b~Q4 全部实验跑在它上面，进程退出时才清理
    auto a0 = Clock::now();
    auto board_res = BlackboardWriter<CanIdKey, CanKv>::create(SERVICE_NAME, entries);
    auto a1 = Clock::now();
    if (!board_res.has_value()) {
        std::cout << board_res.error().what << std::endl;
        return 1;
    }
    auto& board = board_res.value();
    std::cout << "  正式板创建 " << fmt_ns(ns_between(a0, a1)) << "，摊每键 "
              << fmt_ns(ns_between(a0, a1) / nkeys) << std::endl;

    // ================================================== Q1b 读端启动税
    banner("Q1b 读端打开 + 懒租借全板（读侧启动税）");
    auto rd0_res = BlackboardReader<CanIdKey, CanKv>::create(SERVICE_NAME);
    if (!rd0_res.has_value()) {
        std::cout << rd0_res.error().what << std::endl;
        return 1;
    }
    auto& rd0 = rd0_res.value();
    auto b0 = Clock::now();
    uint64_t sink = 0;
    uint32_t read_errs = 0; // 全程读/写失败计数（正常恒 0，防优化 + 自检）
    for (uint32_t i = 0; i < nkeys; ++i) {
        auto got = rd0.get_tracked(key_at(i)); // 冷扫 = 逐键懒租借（跨 shm 借席位）
        if (got.has_value()) {
            sink += (*got.value()).stamp_ns;
        }
    }
    auto b1 = Clock::now();
    std::cout << "  冷启动首扫（含全板懒租借）" << fmt_ns(ns_between(b0, b1))
              << "，摊每键 " << fmt_ns(ns_between(b0, b1) / nkeys) << std::endl;
    std::vector<uint64_t> warm_sweeps;
    for (int r = 0; r < 50; ++r) {
        auto c0 = Clock::now();
        for (uint32_t i = 0; i < nkeys; ++i) {
            auto got = rd0.get_tracked(key_at(i));
            if (got.has_value()) {
                sink += (*got.value()).stamp_ns;
            }
        }
        warm_sweeps.push_back(ns_between(c0, Clock::now()));
    }
    print_stats("热扫基线（get_tracked x50 轮）", warm_sweeps);

    // ================================================== Q2 set 延迟
    banner("Q2 set 延迟（含时钟开销 ~50ns 基底）");
    CanKv kv{};
    std::vector<uint64_t> set_times;
    set_times.reserve(100000);
    const CanIdKey hot_key = key_at(0);
    for (int j = 0; j < 100000; ++j) {
        kv.stamp_ns = static_cast<uint64_t>(j);
        auto d0 = Clock::now();
        if (!board.set(hot_key, kv).has_value()) {
            ++read_errs;
        }
        set_times.push_back(ns_between(d0, Clock::now()));
    }
    print_stats("单键顺序 set x100k（热缓存）", set_times);

    std::vector<uint64_t> rand_times;
    rand_times.reserve(100000);
    uint64_t seed = 0x9E3779B97F4A7C15ull;
    for (int j = 0; j < 100000; ++j) {
        const auto key = key_at(static_cast<uint32_t>(next_rand(seed) % nkeys));
        kv.stamp_ns = static_cast<uint64_t>(j);
        auto d0 = Clock::now();
        if (!board.set(key, kv).has_value()) {
            ++read_errs;
        }
        rand_times.push_back(ns_between(d0, Clock::now()));
    }
    print_stats("随机键 set x100k（真实总线跳变形态）", rand_times);

    std::vector<uint64_t> solo_sweeps;
    for (int r = 0; r < 200; ++r) {
        auto stamp = static_cast<uint64_t>(1000 + r);
        auto d0 = Clock::now();
        write_one_round(board, nkeys, key_at, stamp);
        solo_sweeps.push_back(ns_between(d0, Clock::now()));
    }
    print_stats("全板扫写 x200 轮（无读者）", solo_sweeps);
    std::cout << "  → 单轮摊每键 " << fmt_ns(solo_sweeps.back() / nkeys)
              << " 量级（对照 10ms 周期预算）" << std::endl;

    // ================================================== Q3 位提取开销
    banner("Q3 位提取开销（ConfMMap extractValue 同款语义）");
    std::array<std::byte, 64> payload{};
    for (uint32_t i = 0; i < payload.size(); ++i) {
        payload[i] = static_cast<std::byte>(i * 17u + 3u);
    }
    const int micro_frames = 200000;
    auto e0 = Clock::now();
    for (int f = 0; f < micro_frames; ++f) {
        for (uint32_t s = 0; s < SIGNAL_COUNT; ++s) {
            sink += extract_signal(payload.data(), SIGNAL_START[s], SIGNAL_LEN[s]);
        }
    }
    auto e1 = Clock::now();
    std::cout << "  纯位提取 " << fmt_ns(ns_between(e0, e1) / (micro_frames * SIGNAL_COUNT))
              << "/信号（" << micro_frames << " 帧 x" << SIGNAL_COUNT << " 信号）" << std::endl;

    std::vector<uint64_t> read_sweeps;
    for (int r = 0; r < 50; ++r) {
        auto f0 = Clock::now();
        for (uint32_t i = 0; i < nkeys; ++i) {
            auto got = rd0.get_tracked(key_at(i));
            if (!got.has_value()) {
                ++read_errs;
                continue;
            }
            const CanKv& cur = *got.value();
            for (uint32_t s = 0; s < SIGNAL_COUNT; ++s) {
                sink += extract_signal(cur.data.data(), SIGNAL_START[s], SIGNAL_LEN[s]);
            }
        }
        read_sweeps.push_back(ns_between(f0, Clock::now()));
    }
    print_stats("全板读+位提取 x50 轮（含值拷贝 72B）", read_sweeps);
    std::cout << "  → 单轮摊每键 " << fmt_ns(read_sweeps.back() / nkeys) << "（读+提取）"
              << std::endl;

    // is_up_to_date 全板变更检测扫（黑板"读者自理"的代税：纯代龄比对，无拷值）
    std::vector<std::optional<iox2::BlackboardValue<CanKv>>> cache(nkeys);
    for (uint32_t i = 0; i < nkeys; ++i) {
        auto got = rd0.get_tracked(key_at(i));
        if (!got.has_value()) {
            ++read_errs;
            continue;
        }
        cache[i].emplace(std::move(got).value());
    }
    std::vector<uint64_t> check_sweeps;
    uint64_t changed = 0;
    for (int r = 0; r < 50; ++r) {
        auto g0 = Clock::now();
        for (uint32_t i = 0; i < nkeys; ++i) {
            auto up = rd0.is_up_to_date(key_at(i), *cache[i]);
            if (up.has_value() && !up.value()) {
                ++changed;
            }
        }
        check_sweeps.push_back(ns_between(g0, Clock::now()));
    }
    print_stats("is_up_to_date 变更检测扫 x50 轮", check_sweeps);

    // ================================================== Q4 多读者并发
    banner("Q4 多读者并发（写线程 10ms 周期全板扫写；读线程全速轮询，2s/组）");
    std::vector<std::unique_ptr<BlackboardReader<CanIdKey, CanKv>>> readers;
    readers.push_back(std::make_unique<BlackboardReader<CanIdKey, CanKv>>(
        std::move(rd0_res).value()));
    for (int k = 1; k < 4; ++k) {
        auto r = BlackboardReader<CanIdKey, CanKv>::create(SERVICE_NAME);
        if (!r.has_value()) {
            std::cout << r.error().what << std::endl;
            return 1;
        }
        readers.push_back(
            std::make_unique<BlackboardReader<CanIdKey, CanKv>>(std::move(r).value()));
    }
    for (auto& rd : readers) { // 预热懒租借（启动税已在 Q1b 测过，不混进争用数据）
        for (uint32_t i = 0; i < nkeys; ++i) {
            (void)rd->get_tracked(key_at(i));
        }
    }

    for (int R : {1, 2, 4}) {
        std::atomic<bool> stop{false};
        std::vector<uint64_t> w_times;
        std::vector<std::vector<uint64_t>> r_times(static_cast<size_t>(R));
        std::vector<uint64_t> r_sinks(static_cast<size_t>(R), 0);

        std::thread wt([&] {
            auto next = Clock::now();
            uint64_t stamp = 1;
            while (!stop.load(std::memory_order_relaxed)) {
                auto d0 = Clock::now();
                write_one_round(board, nkeys, key_at, ++stamp);
                w_times.push_back(ns_between(d0, Clock::now()));
                next += std::chrono::milliseconds(10);
                std::this_thread::sleep_until(next);
                if (Clock::now() > next + std::chrono::milliseconds(10)) {
                    next = Clock::now(); // 落拍重同步（防雪崩式追赶）
                }
            }
        });
        std::vector<std::thread> rts;
        for (int k = 0; k < R; ++k) {
            rts.emplace_back([&, k] {
                auto* rd = readers[static_cast<size_t>(k)].get();
                uint64_t local = 0;
                while (!stop.load(std::memory_order_relaxed)) {
                    auto d0 = Clock::now();
                    for (uint32_t i = 0; i < nkeys; ++i) {
                        auto got = rd->get_tracked(key_at(i));
                        if (!got.has_value()) {
                            continue;
                        }
                        const CanKv& cur = *got.value();
                        for (uint32_t s = 0; s < SIGNAL_COUNT; ++s) {
                            local += extract_signal(cur.data.data(), SIGNAL_START[s],
                                                    SIGNAL_LEN[s]);
                        }
                        // std::this_thread::sleep_for(std::chrono::microseconds(1)); // 模拟位提取开销，防雪崩式追赶
                    }
                    r_times[static_cast<size_t>(k)].push_back(ns_between(d0, Clock::now()));
                }
                r_sinks[static_cast<size_t>(k)] = local;
            });
        }
        std::this_thread::sleep_for(std::chrono::seconds(2));
        stop.store(true);
        wt.join();
        for (auto& t : rts) {
            t.join();
        }

        std::vector<uint64_t> merged;
        for (auto& v : r_times) {
            merged.insert(merged.end(), v.begin(), v.end());
        }
        std::ostringstream head;
        head << "R=" << R;
        const auto wtag = head.str() + " 写线程单轮扫写";
        const auto rtag = head.str() + " 读线程单轮全板读+提取";
        print_stats(wtag.c_str(), w_times);
        print_stats(rtag.c_str(), merged);
        sink += r_sinks[0] + (R > 1 ? r_sinks[1] : 0) + (R > 2 ? r_sinks[2] : 0);
    }

    std::cout << "\n（防优化 sink=" << sink << " 读错误=" << read_errs << "）" << std::endl;
    std::cout << "board 留存 2s 供 shm 检查后清理" << std::endl;
    std::this_thread::sleep_for(std::chrono::seconds(2));
    return 0;
}
