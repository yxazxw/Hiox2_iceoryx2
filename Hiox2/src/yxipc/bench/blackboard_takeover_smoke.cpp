// ===========================================================================
// blackboard_takeover_smoke —— 黑板写端接续（take_over）验收（M4 阶段 2 件 C）
//
// 验收什么：BlackboardWriter::create 两跳工厂的**优雅重启接续**——
//   1) writer A 创建服务、reader 附着（2 使用者）
//   2) writer A RAII 析构（优雅 release producer 槽），reader 保活服务
//   3) writer B create 撞 AlreadyExists → open 兜底附着 → 借键句柄 → set
//   4) reader 读回对账（接续写入正确落到共享内存）
//
// 已知边界（2026-12-10 实测，机制级根因）：
//   * 写端被 kill -9 / 未装 handler 的裸终止杀死时，shm 数据区每键 producer 槽
//     （UnrestrictedAtomic 的 has_producer 原子布尔，无 owner 元数据）不会被释放，
//     node 级清扫（try_cleanup_dead_nodes）管不到数据区 → 新写端借句柄必撞
//     HandleAlreadyExists（门面有专项人话告警）。恢复路径 = 全部使用者下线后
//     重建服务（creator 见孤儿文件会静默重建，实测）。
//   * 黑板天生单写端：max_writers=1 硬编码（static_config/blackboard.rs:56），
//     双写端撕裂风险被框架层根除；第二个 writer 端口必撞 ExceedsMaxSupportedWriters
//     （门面有专项人话告警）。
//   * 接续路径上 initial_entries 的值被忽略（沿用黑板现值）；键表仅用于对齐。
// ===========================================================================

#include "yxipc/Blackboard.hpp"

#include "../../examples/demo_types.hpp"

#include <iostream>
#include <optional>

namespace {

using BoardReader = yxipc::BlackboardReader<DemoKey, int32_t>;
using BoardWriter = yxipc::BlackboardWriter<DemoKey, int32_t>;

auto expect_true(const bool ok, const char* what) -> bool {
    std::cout << (ok ? "PASS: " : "FAIL: ") << what << std::endl;
    return ok;
}

} // namespace

auto main() -> int {
    bool all_pass = true;

    // ---- 阶段 1：writer A 创建服务 + reader 附着（服务 2 个使用者）----
    std::optional<BoardReader> reader; // 外层保活：writer A 析构后服务不能死
    {
        auto writer_a = BoardWriter::create("yxipc/demo/takeover",
                                            {{DemoKey{1}, 100}, {DemoKey{2}, 200}});
        if (!writer_a.has_value()) {
            std::cout << "FAIL: writer A 创建：" << writer_a.error().what << std::endl;
            return 1;
        }
        all_pass &= expect_true(writer_a->observed_writer_count() == 1,
                                "writer A observed_writer_count == 1（天生单写端）");

        auto reader_res = BoardReader::create("yxipc/demo/takeover");
        if (!reader_res.has_value()) {
            std::cout << "FAIL: reader 附着：" << reader_res.error().what << std::endl;
            return 1;
        }
        reader.emplace(std::move(reader_res).value());
        std::cout << "PASS: reader 附着（服务 2 使用者）" << std::endl;

        (void)writer_a->set(DemoKey{1}, 111);
    } // writer A 优雅析构（release producer 槽）；reader 在外层保活服务

    // ---- 阶段 2：writer B 接续（撞 AlreadyExists → open 兜底 → 借句柄 → 写）----
    {
        auto writer_b = BoardWriter::create("yxipc/demo/takeover", {{DemoKey{1}, 0}});
        if (!writer_b.has_value()) {
            std::cout << "FAIL: writer B 接续：" << writer_b.error().what << std::endl;
            return 1;
        }
        const auto write_result = writer_b->set(DemoKey{1}, 222);
        all_pass &= expect_true(write_result.has_value(), "writer B 接续写 set(1)=222");

        const auto read_result = reader->get(DemoKey{1});
        all_pass &= expect_true(read_result.has_value() && read_result.value() == 222,
                                "reader 读回 222（接续写入对账一致）");
    }

    std::cout << (all_pass ? "BLACKBOARD TAKEOVER SMOKE PASS" : "BLACKBOARD TAKEOVER SMOKE FAIL")
              << std::endl;
    return all_pass ? 0 : 1;
}
