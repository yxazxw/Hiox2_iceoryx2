#include "yxipc/Channel.hpp"

#include "demo_types.hpp" // demo 共用载荷（examples 统一定义）

#include <chrono>
#include <cstdint>
#include <iostream>
#include <thread>

auto main() -> int {
    yxipc::ChannelServiceOptions svc_opts;
    svc_opts.history_size = 2;
    // 服务级 buffer 上限必须建时就给够（创建者定格）：不设则默认 2，
    // 后到的 sub 要 port buffer=10 会直接被拒（BufferSizeExceedsMaxSupportedBufferSizeOfService）
    svc_opts.subscriber_max_buffer_size = 2;
    svc_opts.enable_safe_overflow = false;

    // M1.5 工厂化：node 由 Runtime 单例接管（signal Disabled）；错误以 yxipc::Error 人话上抛
    auto channel = yxipc::ChannelPublisher<DemoData>::create("yxipc/demo/channel", svc_opts);
    if (!channel.has_value()) {
        std::cout << channel.error().what << std::endl;
        return 1;
    }
    std::this_thread::sleep_for(std::chrono::seconds(5));

    for (auto i = 1; i <= 10; ++i) {
        auto receivers = channel->publish(DemoData{i, i * 1.5});
        if (!receivers.has_value()) {
            std::cout << "publish failed" << std::endl;
            break;
        }
        std::cout << "published " << i << " -> " << receivers.value() << " subscriber(s)" << std::endl;
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
    // 实验1 关键：历史交付是 publisher 主动推的——只有 send（或显式 update_connections()）
    // 才会重扫订阅者列表；停发后晚到的 sub 永远收不到历史。这里用心跳保持"活"的 publisher。
    for (auto i = 11; i <= 30; ++i) {
        auto receivers = channel->publish(DemoData{i, i * 1.0});
        if (!receivers.has_value()) {
            std::cout << "publish failed" << std::endl;
            break;
        }
        std::cout << "heartbeat " << i << " -> " << receivers.value() << " subscriber(s)" << std::endl;
        std::this_thread::sleep_for(std::chrono::seconds(2));
    }
    return 0;
}
