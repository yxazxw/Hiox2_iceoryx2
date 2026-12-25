#include "yxipc/Blackboard.hpp"

#include "demo_types.hpp" // DemoKey：demo 共用黑板键

#include <chrono>
#include <cstdint>
#include <iostream>
#include <thread>

auto main() -> int {
    // opener 是纯打开者：板不存在 = creator 尚未上线 → 1s 重试等它
    // （黑板无 open_or_create——键集合与条目布局都得先有，比 pubsub 更刚性的分离）
    auto board_res = yxipc::BlackboardReader<DemoKey, int32_t>::create("yxipc/demo/board");
    while (!board_res.has_value()) {
        std::cout << "board not ready (waiting for creator), retry in 1s" << std::endl;
        std::this_thread::sleep_for(std::chrono::seconds(1));
        board_res = yxipc::BlackboardReader<DemoKey, int32_t>::create("yxipc/demo/board");
    }
    auto board = std::move(board_res);

    // 带凭据的首次读：tracked 内含代龄计数器，是 is_up_to_date 的"上次读数"凭据
    auto tracked_res = board->get_tracked(DemoKey{1});
    if (!tracked_res.has_value()) {
        std::cout << tracked_res.error().what << std::endl;
        return 1;
    }
    auto tracked = std::move(tracked_res).value();
    std::cout << "initial counter=" << *tracked << std::endl;

    for (auto i = 0; i < 50; ++i) {
        // 廉价变更检测：纯代龄数字比对（无拷值、无 operator==）
        auto check = board->is_up_to_date(DemoKey{1}, tracked);
        if (!check.has_value()) {
            std::cout << check.error().what << std::endl;
            break;
        }
        if (check.value()) {
            std::cout << "no change" << std::endl;
        } else {
            auto fresh = board->get_tracked(DemoKey{1});
            if (!fresh.has_value()) {
                std::cout << fresh.error().what << std::endl;
                break;
            }
            tracked = std::move(fresh).value(); // 刷新凭据
            std::cout << "changed -> counter=" << *tracked << std::endl;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(500));
    }
    return 0;
}
