// ===========================================================================
// blackboard_health_smoke —— 高频流健康监控验收（M4 尾款件 1）
//
// 验收什么：Hub::add_health_source 的三态闭环（2026-12-14 定稿语义）——
//   阶段 1  写端活（10ms 周期刷 stamp_ns）  → 无告警
//   阶段 2  写端停刷 1s                     → on_lifecycle 恰一次（边沿不刷屏）
//   阶段 3  写端恢复刷                      → 库侧恢复日志 + 告警不再增加
//
// 写端心跳约定示范：每轮刷 yxipc::monotonic_now_ns()——**总线安静也刷**，
// "写端活"的信号 = 时戳前进，不是值变化；timeout=300ms ≫ 刷写周期 10ms。
//
// 单进程闭环：Hub::run 在后台线程（stop 异步生效），主线程扮演写端——端口
// 句柄谁创建谁独占（资产 5），写端留在主线程零同步。
//
// 已知边界：上一次运行若 kill -9 退出会留下 producer 槽残留（机制详见
// blackboard_takeover_smoke.cpp 头注释），本程序写端 set 会失败 → 时戳停走
// → 阶段 1 误报。处置：rm -rf /tmp/iceoryx2/services/* 后重跑。
// ===========================================================================

#include "yxipc/Hub.hpp"

#include <array>
#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <thread>

namespace {

using Clock = std::chrono::steady_clock;

constexpr const char* SERVICE_NAME = "yxipc/bench/health";

// ---- 键/值布局（K 模型 + 写端心跳约定：值含 stamp_ns）----
struct HealthKey {
    static constexpr const char* IOX2_TYPE_NAME = "HealthKey";
    uint32_t id;
    auto operator==(const HealthKey& rhs) const -> bool {
        return id == rhs.id;
    }
    auto operator<(const HealthKey& rhs) const -> bool {
        return id < rhs.id;
    }
};

struct HealthKv {
    static constexpr const char* IOX2_TYPE_NAME = "HealthKv";
    std::array<std::byte, 8> data;
    uint64_t stamp_ns;
};

using BoardWriter = yxipc::BlackboardWriter<HealthKey, HealthKv>;

auto expect_true(const bool ok, const char* what) -> bool {
    std::cout << (ok ? "PASS: " : "FAIL: ") << what << std::endl;
    return ok;
}

// 写端全板刷写一轮（写端心跳形状示范：值可不变，时戳必须前进）
auto write_one_round(BoardWriter& board, HealthKv& kv) -> bool {
    bool all_ok = true;
    kv.stamp_ns = yxipc::monotonic_now_ns(); // ← 写端心跳：每轮统一刷新时戳
    if (!board.set(HealthKey{0x100}, kv).has_value()) {
        all_ok = false;
    }
    if (!board.set(HealthKey{0x200}, kv).has_value()) {
        all_ok = false;
    }
    return all_ok;
}

// 主线程周期刷写持续 ms 毫秒（10ms 节拍）；返回全程无 set 失败
auto write_loop(BoardWriter& board, uint32_t ms) -> bool {
    HealthKv kv{};
    kv.data[0] = std::byte{0xA5};
    bool all_ok = true;
    const auto phase_end = Clock::now() + std::chrono::milliseconds(ms);
    auto next = Clock::now();
    while (Clock::now() < phase_end) {
        if (!write_one_round(board, kv)) {
            all_ok = false;
        }
        next += std::chrono::milliseconds(10);
        std::this_thread::sleep_until(next);
        if (Clock::now() > next + std::chrono::milliseconds(10)) {
            next = Clock::now(); // 落拍重同步（防雪崩式追赶，bench 同款）
        }
    }
    return all_ok;
}

} // namespace

auto main() -> int {
    bool all_pass = true;

    // ---- 装配：写端建板 → Hub 附着健康源 → 后台线程起循环 ----
    HealthKv zero{};
    auto board_res = BoardWriter::create(SERVICE_NAME,
                                         {{HealthKey{0x100}, zero}, {HealthKey{0x200}, zero}});
    if (!board_res.has_value()) {
        std::cout << "FAIL: 建板：" << board_res.error().what << std::endl;
        std::cout << "（若 set/借句柄残留报错：rm -rf /tmp/iceoryx2/services/* 后重跑）"
                  << std::endl;
        return 1;
    }
    auto& board = board_res.value();

    std::atomic<int> alarm_count{0};
    yxipc::Hub<>::Callbacks callbacks;
    callbacks.on_lifecycle = [&](const char* message) {
        ++alarm_count;
        std::cout << "  [on_lifecycle] " << message << std::endl;
    };
    auto hub_res = yxipc::Hub<>::create(std::move(callbacks));
    if (!hub_res.has_value()) {
        std::cout << "FAIL: Hub 创建：" << hub_res.error().what << std::endl;
        return 1;
    }
    auto& hub = hub_res.value();

    // 声明 2 键，timeout=300ms（须 ≫ 写端周期 10ms）；板已建，附着应当成功
    const auto attach_result =
        hub.add_health_source<HealthKey, HealthKv>(SERVICE_NAME,
                                                    {HealthKey{0x100}, HealthKey{0x200}},
                                                    300);
    if (!attach_result.has_value()) {
        std::cout << "FAIL: 健康源附着：" << attach_result.error().what << std::endl;
        return 1;
    }
    // 板不存在 = 健康源附着必须报错（绝不替写端建板——附着语义）
    const auto attach_missing =
        hub.add_health_source<HealthKey, HealthKv>("yxipc/bench/health_missing",
                                                    {HealthKey{0x100}}, 300);
    all_pass &= expect_true(!attach_missing.has_value(),
                            "板不存在时附着报错（健康监控是读端不建板）");

    auto hub_running = true;
    std::thread hub_thread([&] {
        auto run_result = hub.run(50); // 50ms 节拍：判定间隔 = 节拍级
        hub_running = run_result.has_value();
    });

    // ---- 阶段 1：写端活（活刷 1.5s）→ 无告警 ----
    const bool phase1_write_ok = write_loop(board, 1500);
    all_pass &= expect_true(phase1_write_ok, "阶段 1 写端全程 set 成功");
    all_pass &= expect_true(alarm_count.load() == 0, "阶段 1 写端活 → 无告警");

    // ---- 阶段 2：写端停刷 1s（主线程不写 = 写端"死"）→ 告警恰一次 ----
    std::cout << "  [写端停刷 1s，等待超龄告警...]" << std::endl;
    std::this_thread::sleep_for(std::chrono::seconds(1));
    all_pass &= expect_true(alarm_count.load() == 1,
                            "阶段 2 停刷 → on_lifecycle 恰一次（边沿触发不刷屏）");

    // ---- 阶段 3：写端恢复刷 0.8s → 恢复日志（cerr 人工看）+ 告警不再增加 ----
    std::cout << "  [写端恢复刷 0.8s，观察库侧恢复日志...]" << std::endl;
    const bool phase3_write_ok = write_loop(board, 800);
    all_pass &= expect_true(phase3_write_ok, "阶段 3 写端恢复 set 成功");
    all_pass &= expect_true(alarm_count.load() == 1, "阶段 3 恢复 → 告警不再增加");

    // ---- 收尾：stop 异步生效，循环线程自然退出（句柄原线程 RAII）----
    hub.stop();
    hub_thread.join();
    all_pass &= expect_true(hub_running, "Hub 主循环正常退出（无 run 错误）");

    std::cout << (all_pass ? "BLACKBOARD HEALTH SMOKE PASS" : "BLACKBOARD HEALTH SMOKE FAIL")
              << std::endl;
    return all_pass ? 0 : 1;
}
