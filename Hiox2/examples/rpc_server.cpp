#include "yxipc/Rpc.hpp"

#include "demo_types.hpp" // demo 共用载荷（examples 统一定义）

#include <chrono>
#include <cstdint>
#include <iostream>
#include <thread>

auto main() -> int {
    yxipc::RpcServiceOptions svc_opts;
    svc_opts.max_response_buffer_size = 4; // 服务端→客户端响应缓冲格数（创建定格）

    auto server = yxipc::RpcServer<MathRequest, MathResponse>::create("yxipc/demo/rpc", svc_opts);
    if (!server.has_value()) {
        std::cout << server.error().what << std::endl; // 人话错误（M1.5）
        return 1;
    }

    std::cout << "server ready" << std::endl;
    // 轮询取请求约 6 秒；每请求"慢处理" 500ms（配合 client 的超时演示）
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(6);
    while (std::chrono::steady_clock::now() < deadline) {
        auto req = server->receive();
        if (!req.has_value()) {
            std::cout << "server receive error" << std::endl;
            break;
        }
        if (!req->has_value()) {
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
            continue;
        }
        const auto& payload = req.value()->payload();
        std::cout << "request a=" << payload.a << " b=" << payload.b << std::endl;
        // 慢处理（500ms），但每 50ms 查一次 client 是否已放弃——
        // 配合 client ② 的"超时即取消"：client 200ms 就撤了，这里应在 200ms 止损
        bool aborted = false;
        for (auto t = 0; t < 10; ++t) {
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
            if (!req.value()->is_connected()) {
                std::cout << "request abandoned, abort processing (no reply)" << std::endl;
                aborted = true;
                break;
            }
        }
        if (aborted) {
            continue; // Call 析构 = 答完协议（client 已不在，无副作用）
        }
        auto done = req.value()->reply(MathResponse{payload.a + payload.b});
        if (!done.has_value()) {
            std::cout << (done.error().kind == yxipc::ReplyFailure::Kind::RequestAbandoned
                              ? "reply skipped (request abandoned)"
                              : "reply send failed")
                      << std::endl;
            continue;
        }
        std::cout << "replied sum=" << payload.a + payload.b << std::endl;
        // req.value() 析构（出作用域）= 告知客户端"答完了"（RAII 协议）
    }
    return 0;
}
