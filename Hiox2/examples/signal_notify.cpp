#include "yxipc/Signal.hpp"

#include "demo_types.hpp" // DemoEvent：demo 共用信号枚举

#include <chrono>
#include <iostream>
#include <thread>

auto main() -> int {
    auto notifier = yxipc::SignalNotifier::create("yxipc/demo/signal");
    if (!notifier.has_value()) {
        std::cout << notifier.error().what << std::endl; // 人话错误（M1.5 纪律）
        return 1;
    }
    int i = 1;
    int cnt = 1;
    for (; i <= 100; ++i) {
        auto r = notifier->notify(static_cast<yxipc::EventId>(cnt%4));
        cnt++; if(cnt >= 4) cnt = 1;
        if (!r.has_value()) {
            std::cout << "notify failed" << std::endl;
            break;
        }
        // std::cout << "notified " << r.value() << " listener(s)" << std::endl; // 广播计数
        // std::this_thread::sleep_for(std::chrono::milliseconds(500));
    }
    std::cout << "notified " << i << " times" << std::endl;
    (void)notifier->notify(static_cast<yxipc::EventId>(DemoEvent::Quit)); // 收尾信号（收端可能已退，best-effort）
    std::this_thread::sleep_for(std::chrono::milliseconds(1000));
    return 0;
}
