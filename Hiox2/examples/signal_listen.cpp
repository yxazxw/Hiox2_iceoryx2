#include "yxipc/Signal.hpp"

#include "demo_types.hpp" // DemoEvent：demo 共用信号枚举

#include <chrono>
#include <iostream>

auto main() -> int {
    auto listener = yxipc::SignalListener::create("yxipc/demo/signal");
    if (!listener.has_value()) {
        std::cout << listener.error().what << std::endl; // 人话错误（M1.5 纪律）
        return 1;
    }

    for (;;) {
        auto events = listener->wait_for(std::chrono::seconds(2));
        if (!events.has_value()) { // ① Expected 层：真错误
            std::cout << "listen failed (error)" << std::endl;
            break;
        }
        if (events->empty()) { // ② Optional 层为空 = 纯超时
            std::cout << "timeout, no signal in 2s" << std::endl;
            continue;
        }
        std::cout << "got " << events->size() << " signal(s)" << std::endl;
        for (auto id : *events) { // ② 非空：逐条分发
            switch (static_cast<DemoEvent>(id)) {
            case DemoEvent::Tick:
                std::cout << "tick" << std::endl;
                break;
            case DemoEvent::Quit:
                std::cout << "quit, exit" << std::endl;
                return 0;
            default:
                std::cout << "unknown id=" << id << std::endl;
                break;
            }
        }
    }
    return 0;
}
