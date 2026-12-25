// ===========================================================================
// hub_fwd_hub —— 双进程转发 demo 之【Hub 转发进程】（M4 阶段 1 件⑥）
//
//   interCore DataExecuteManager 转发器形态的最小还原：
//     Hub 聚合运行时订阅上游流 → 节拍排水 → on_sub_data 回调里 TlvView 解析
//     → 重组 TLV（追加 Mark 转发标记）→ publish 到下游流。
//   on_sub_data 里调 publish = 数据面重入（回调体系定稿放行，转发器主用例）；
//   转发出口 publisher 是用户侧对象（Hub 只管接收聚合，不拥有输出端口）。
//
//   配对进程：hub_fwd_source.cpp（源 + 下游消费者）。启动顺序建议源先起。
//
//   运行：./hub_fwd_hub   （跑 12s 自动 stop 退出，节拍 20ms）
// ===========================================================================

#include "yxipc/Channel.hpp"
#include "yxipc/Hub.hpp"
#include "yxipc/Payload.hpp"
#include "yxipc/Tlv.hpp"

#include "demo_types.hpp" // FwdTag：TLV tag 跨进程约定

#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <thread>

namespace {
using yxipc::ChannelPublisher;
using yxipc::Hub;
using yxipc::Payload4K;
using yxipc::TlvView;
using yxipc::TlvWriter;

constexpr const char* UPSTREAM = "yxipc/fwd/upstream";
constexpr const char* DOWNSTREAM = "yxipc/fwd/downstream";
constexpr uint64_t TICK_MS = 20;        // 节拍周期（排水频率）
constexpr int RUN_SECONDS = 12;         // Hub 运行时长
} // namespace

auto main() -> int {
    // 转发出口：用户侧对象，回调里直接用（单线程循环独占，无锁）
    auto forward_publisher_result = ChannelPublisher<Payload4K>::create(DOWNSTREAM);
    if (!forward_publisher_result.has_value()) {
        std::cout << forward_publisher_result.error().what << std::endl;
        return 1;
    }
    auto& forward_publisher = forward_publisher_result.value();

    // 回调：解析上游 TLV → 重组转发。forwarded 计数由循环线程独占（无锁）
    uint64_t forwarded_count = 0;
    uint64_t rejected_count = 0;
    Hub<Payload4K>::Callbacks callbacks;
    callbacks.on_sub_data = [&](const Payload4K& frame) {
        // ① 解析：越界即错（for_each false = 布局损坏，拒读整包）
        TlvView view{frame.data(), frame.size()};
        uint32_t count = 0;
        char text[32] = {0};
        bool well_formed = view.for_each([&](uint16_t tag, const std::byte* data,
                                              uint16_t len) {
            if (tag == static_cast<uint16_t>(FwdTag::Count) && len == 4) {
                std::memcpy(&count, data, 4);
            } else if (tag == static_cast<uint16_t>(FwdTag::Text)) {
                auto n = len < 31 ? len : 31;
                std::memcpy(text, data, n);
            }
        });
        if (!well_formed) {
            ++rejected_count;
            std::cout << "[Hub] 拒读：布局损坏（第 " << rejected_count << " 包）"
                      << std::endl;
            return;
        }

        // ② 重组转发：原记录 + Mark 加工标记（TlvWriter 容量检查兜底）
        Payload4K forwarded{};
        TlvWriter writer{forwarded};
        const char* mark = "hub-fwd";
        writer.append(static_cast<uint16_t>(FwdTag::Count), &count, sizeof(count));
        writer.append(static_cast<uint16_t>(FwdTag::Text), text,
                      static_cast<uint16_t>(std::strlen(text)));
        writer.append(static_cast<uint16_t>(FwdTag::Mark), mark,
                      static_cast<uint16_t>(std::strlen(mark)));
        writer.append(yxipc::TAG_PADDING, nullptr, 0);
        auto publish_result = forward_publisher.publish(forwarded);
        ++forwarded_count;
        std::cout << "[Hub] 帧已转发 #" << forwarded_count << "：count=" << count
                  << " text=" << text << " → 加工 mark=" << mark
                  << (publish_result.has_value() ? "" : " ← publish 失败") << std::endl;
    };
    callbacks.on_lifecycle = [](const char* source) {
        std::cout << "[Hub] on_lifecycle: '" << source << "' 到点没事件" << std::endl;
    };
    callbacks.on_runtime_error = [](const yxipc::Error& e) {
        std::cout << "[Hub] on_runtime_error: " << e.what << std::endl;
    };

    // 装配 + 跑（单线程循环独占所有句柄；stop 异步生效）
    auto hub_result = Hub<Payload4K>::create(std::move(callbacks));
    if (!hub_result.has_value()) {
        std::cout << hub_result.error().what << std::endl;
        return 1;
    }
    auto& hub = hub_result.value();
    auto add_result = hub.add_data_source(UPSTREAM);
    if (!add_result.has_value()) {
        std::cout << add_result.error().what << std::endl;
        return 1;
    }

    std::thread stopper([&] { // 12s 后异步停止（最长延迟 = 一个节拍）
        std::this_thread::sleep_for(std::chrono::seconds(RUN_SECONDS));
        hub.stop();
    });
    std::cout << "[Hub] 运行 " << RUN_SECONDS << "s（节拍 " << TICK_MS
              << "ms，订阅 " << UPSTREAM << "，转发至 " << DOWNSTREAM << "）" << std::endl;
    auto run_result = hub.run(TICK_MS);
    stopper.join();

    if (!run_result.has_value()) {
        std::cout << run_result.error().what << std::endl;
        return 1;
    }
    std::cout << "[Hub] 结束：转发 " << forwarded_count << " 帧，拒读 "
              << rejected_count << " 包" << std::endl;
    return 0;
}
