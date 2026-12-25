#include "yxipc/Channel.hpp"

#include "demo_types.hpp" // demo 共用载荷（examples 统一定义）

#include <chrono>
#include <cstdint>
#include <iostream>

auto main() -> int {
    // 实验1 关键①：补收量 = min(服务 history_size, 本端口 buffer_size)——
    //   服务 history=10 但 buffer 不给大就只补得到 2 条
    // 实验1 关键②：服务级 Options 必须双侧传同一组值——sub 先启动时是它创建服务，
    //   svc_opts={} 会把 history_size=0 / buffer上限=2 的默认值定格，双方谁后到谁校验失败
    yxipc::ChannelServiceOptions svc_opts;
    svc_opts.history_size = 2;
    svc_opts.subscriber_max_buffer_size = 2;
    svc_opts.enable_safe_overflow = false;
    yxipc::SubscriberPortOptions port_opts;
    // port_opts.buffer_size = 2;

    // M1.5 工厂化：node 由 Runtime 单例接管；错误以 yxipc::Error 人话上抛
    auto channel = yxipc::ChannelSubscriber<DemoData>::create("yxipc/demo/channel", svc_opts, port_opts);
    if (!channel.has_value()) {
        std::cout << channel.error().what << std::endl;
        return 1;
    }

    std::this_thread::sleep_for(std::chrono::seconds(10));
    for (auto i = 0; i < 30; ++i) {
        auto data = channel->receive_and_wait(std::chrono::seconds(1));
        if (!data.has_value()) {
            std::cout << "receive failed (error)" << std::endl;
            break;
        }
        if (!data->has_value()) {
            std::cout << "timeout !" << std::endl;
            continue;
        }
        std::cout << "received id=" << data.value()->id << " value=" << data.value()->value << std::endl;
    }
    return 0;
}
