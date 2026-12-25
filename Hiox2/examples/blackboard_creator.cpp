#include "yxipc/Blackboard.hpp"

#include "demo_types.hpp" // DemoKey：demo 共用黑板键

#include <chrono>
#include <cstdint>
#include <iostream>
#include <thread>

auto main() -> int {
    // 上次实验3：set(DemoKey{99}) 被拒"键未注册"。
    // 本次用占位键接口在创建时注册 99 → 之后 set(99) 合法（键位预留的演进解法）
    auto board = yxipc::BlackboardWriter<DemoKey, int32_t>::create_with_placeholder_keys(
        "yxipc/demo/board", {DemoKey{1}, DemoKey{99}});
    if (!board.has_value()) {
        std::cout << board.error().what << std::endl; // 人话错误
        return 1;
    }
    std::cout << "blackboard created (key 1 + placeholder key 99)" << std::endl;

    for (auto i = 1; i <= 50; ++i) {
        auto r1 = board->set(DemoKey{1}, i);
        auto r99 = board->set(DemoKey{99}, i * 100); // 上次被拒的键，这次合法
        if (!r1.has_value() || !r99.has_value()) {
            std::cout << (r1.has_value() ? r99 : r1).error().what << std::endl;
            break;
        }
        std::cout << "set counter=" << i << " aux=" << i * 100 << std::endl;
        std::this_thread::sleep_for(std::chrono::milliseconds(1000));
    }
    std::cout << "creator keeps board alive for 30s (late readers get latest value)"
              << std::endl;
    // ⚠ 黑板不比参与者活得久：最后一个参与者退出时服务即被清理（资产 7 老规则）。
    // 写端活着，晚到的读者才能 get() 直达最新值——这才是"状态平面"的正确演示
    std::this_thread::sleep_for(std::chrono::seconds(30));
    return 0;
}
