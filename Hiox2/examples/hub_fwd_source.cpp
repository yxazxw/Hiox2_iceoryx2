// ===========================================================================
// hub_fwd_source —— 双进程转发 demo 之【源进程】（M4 阶段 1 件⑥）
//
//   进程 A（本文件）：①上游发 TLV 编码帧（4KB 容器，TlvWriter 塞 2 条记录 +
//      padding 收尾）②下游收 Hub 转发出来的帧并打印——一个进程既能当源又能当
//      下游消费者，双进程即可闭环展示"发 → Hub 解析转发 → 收到转发结果"
//
//   进程 B（hub_fwd_hub.cpp）：Hub 聚合运行时——订阅上游 → on_sub_data 里
//      TlvView 解析 → 重组转发到下游（数据面重入 = 回调里 publish，转发器主用例）
//
//   启动：本进程先起（下游订阅先就位），B 后起；任意序也能跑（全 open_or_create），
//   只是 A 后起会漏收最早的转发（资产 6：交付由 publisher send 时推给已连接者）
//
//   运行：./hub_fwd_source   （发 20 帧，每 200ms 一帧，再等 3s 收转发尾巴）
// ===========================================================================

#include "yxipc/Channel.hpp"
#include "yxipc/Payload.hpp"
#include "yxipc/Tlv.hpp"

#include "demo_types.hpp" // FwdTag：TLV tag 跨进程约定（集中 enum 管理）

#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <iostream>
#include <thread>

namespace {
using yxipc::ChannelPublisher;
using yxipc::ChannelSubscriber;
using yxipc::Payload4K;
using yxipc::TlvWriter;

constexpr const char* UPSTREAM = "yxipc/fwd/upstream";   // A → Hub
constexpr const char* DOWNSTREAM = "yxipc/fwd/downstream"; // Hub → A（转发回流）
constexpr int FRAME_COUNT = 20;   // 发 20 帧
constexpr int FRAME_PERIOD_MS = 200;
} // namespace

auto main() -> int {
    // 下游订阅先就位（本进程先起的理由），上游 publisher 随后
    auto sub_result = ChannelSubscriber<Payload4K>::create(DOWNSTREAM);
    if (!sub_result.has_value()) {
        std::cout << sub_result.error().what << std::endl;
        return 1;
    }
    auto pub_result = ChannelPublisher<Payload4K>::create(UPSTREAM);
    if (!pub_result.has_value()) {
        std::cout << pub_result.error().what << std::endl;
        return 1;
    }
    auto& publisher = pub_result.value();
    auto& subscriber = sub_result.value();

    // 下游接收线程：打印 Hub 转发回来的帧（解析出 Mark 记录即转发实证）
    std::atomic<bool> rx_run{true};
    int rx_count = 0;
    std::thread rx([&] {
        while (rx_run.load()) {
            auto receive_result = subscriber.receive(); // 三态：Err / Ok(空) / Ok(帧)
            if (!receive_result.has_value()) {
                std::this_thread::sleep_for(std::chrono::milliseconds(50));
                continue;
            }
            auto& frame_optional = receive_result.value();
            if (!frame_optional.has_value()) {
                std::this_thread::sleep_for(std::chrono::milliseconds(50));
                continue;
            }
            const auto& frame = frame_optional.value();
            yxipc::TlvView view{frame.data(), frame.size()};
            uint32_t count = 0;
            char text[32] = {0};
            char mark[32] = {0};
            bool well_formed = view.for_each([&](uint16_t tag, const std::byte* data,
                                                  uint16_t len) {
                auto copy = [&](char* dst) {
                    auto n = len < 31 ? len : 31;
                    std::memcpy(dst, data, n);
                };
                if (tag == static_cast<uint16_t>(FwdTag::Count) && len == 4) {
                    std::memcpy(&count, data, 4);
                } else if (tag == static_cast<uint16_t>(FwdTag::Text)) {
                    copy(text);
                } else if (tag == static_cast<uint16_t>(FwdTag::Mark)) {
                    copy(mark);
                }
            });
            if (!well_formed) {
                std::cout << "[下游] 拒读：布局损坏（越界即错）" << std::endl;
                continue;
            }
            ++rx_count;
            std::cout << "[下游] 收到转发 #" << rx_count << "：count=" << count
                      << " text=" << text << " mark=" << mark << std::endl;
        }
    });

    // 主线程：上游发 20 帧 TLV 编码（TlvWriter 塞 2 条记录 + padding 收尾）
    for (int i = 1; i <= FRAME_COUNT; ++i) {
        Payload4K payload{};
        TlvWriter writer{payload};
        const uint32_t count = static_cast<uint32_t>(i);
        char text[32];
        std::snprintf(text, sizeof(text), "frame-%d", i);
        writer.append(static_cast<uint16_t>(FwdTag::Count), &count, sizeof(count));
        writer.append(static_cast<uint16_t>(FwdTag::Text), text,
                      static_cast<uint16_t>(std::strlen(text)));
        writer.append(yxipc::TAG_PADDING, nullptr, 0); // 显式收尾（剩余空间 = padding）

        auto publish_result = publisher.publish(payload);
        std::cout << "[源] 发送帧 " << i << "/"
                  << FRAME_COUNT << "（count=" << count << " text=" << text << "）"
                  << (publish_result.has_value() ? "" : " ← publish 失败") << std::endl;
        std::this_thread::sleep_for(std::chrono::milliseconds(FRAME_PERIOD_MS));
    }

    // 等 Hub 的转发回流尾巴，汇总退出
    std::this_thread::sleep_for(std::chrono::seconds(3));
    rx_run.store(false);
    rx.join();
    std::cout << "[源] 结束：发出 " << FRAME_COUNT << " 帧，收到转发 " << rx_count
              << " 帧" << std::endl;
    return 0;
}
