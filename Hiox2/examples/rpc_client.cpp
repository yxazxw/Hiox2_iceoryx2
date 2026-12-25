#include "yxipc/Rpc.hpp"

#include "demo_types.hpp" // demo 共用载荷（examples 统一定义）

#include <chrono>
#include <cstdint>
#include <iostream>
#include <thread>

auto main() -> int {
    auto client = yxipc::RpcClient<MathRequest, MathResponse>::create("yxipc/demo/rpc");
    if (!client.has_value()) {
        std::cout << client.error().what << std::endl; // 人话错误（M1.5）
        return 1;
    }

    // ① 正常调用：三态之 Ok(Some)
    auto r1 = client->send_and_wait(MathRequest{2, 3}, std::chrono::seconds(2));
    if (!r1.has_value()) {
        std::cout << "send failed" << std::endl;
        return 1;
    }
    if (r1->has_value()) {
        std::cout << "2+3=" << r1->value().sum << std::endl;
    } else {
        std::cout << "timeout" << std::endl;
    }

    // ② 超时调用：服务端 500ms 才答，这里只等 200ms → Ok(None)。
    //    超时即放弃（2026-11-12 语义）：内部自动 cancel——server 若轮询
    //    ActiveRequest::is_connected() 可提前止损（见 rpc_server 的中止演示）
    auto r2 = client->send_and_wait(MathRequest{10, 20}, std::chrono::milliseconds(200));
    if (r2.has_value() && !r2->has_value()) {
        std::cout << "timeout (request cancelled)" << std::endl;
    }

    // ③ 异步层：多请求在途（pipeline 形状）。
    //    ② 已把超时请求自动取消——client 依然健康，照常发新请求。
    //    send() 立即返回（哪怕 server 还在忙别的请求）；句柄必须全部保存——
    //    这是多请求在途的价格：句柄丢了不取消，但也没人替你收响应
    auto c1 = client->send(MathRequest{100, 200});
    std::cout << "c1.slot use count: "<<c1->slot_useCount() << std::endl;
    auto c2 = client->send(MathRequest{300, 400});
    if (c1.has_value() && c2.has_value()) {
        std::int64_t s1 = -1, s2 = -1;
        for (auto t = 0; t < 80 && (s1 < 0 || s2 < 0); ++t) { // 最长等 4s
            auto v1 = c1->receive(); // 哪条回复先到就先收哪条（本 server 顺序应答）
            auto v2 = c2->receive();
            if (v1.has_value()) {
                s1 = v1->sum;
                std::cout << "c1: 100+200=" << s1 << std::endl;
            }
            if (v2.has_value()) {
                s2 = v2->sum;
                std::cout << "c2: 300+400=" << s2 << std::endl;
            }
            if (s1 < 0 || s2 < 0) {
                std::this_thread::sleep_for(std::chrono::milliseconds(50));
            }
        }
        if (s1 < 0 || s2 < 0) {
            std::cout << "pipeline incomplete (timeout)" << std::endl;
        }
    }
    return 0;
}
