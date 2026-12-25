// ===========================================================================
// hub_smoke —— yxipc/Hub.hpp 冒烟自测（M4 阶段 1 件②验收·第一段）
//
// 单进程无对端：验证 ①工厂+回调注册 ②两类 signal 源 attach ③形状 A 循环启动
// ④deadline miss → on_lifecycle 健康线（无人 notify，deadline 必 miss）
// ⑤stop() 异步生效 → run() 返回。数据面排水分发留给双进程 demo（下一件）。
// ===========================================================================

#include "yxipc/Hub.hpp"

#include <cstdint>
#include <functional>

// RPC 冒烟载荷（IOX2_TYPE_NAME = 跨进程类型匹配依据，资产约束）
struct SmokeReq {
    static constexpr const char* IOX2_TYPE_NAME = "SmokeReq";
    uint32_t value;
};
struct SmokeResp {
    static constexpr const char* IOX2_TYPE_NAME = "SmokeResp";
    uint64_t square;
};

#include <atomic>
#include <chrono>
#include <iostream>
#include <string>
#include <thread>

auto main() -> int {
    std::atomic<int> data_count{0};
    std::atomic<int> signal_count{0};
    bool rpc_ok = false;
    yxipc::Hub<yxipc::Payload4K>::Callbacks cbs;
    cbs.on_sub_data = [&](const yxipc::Payload4K& p) {
        ++data_count;
        std::cout << "on_sub_data: 第 " << data_count << " 条，payload[0]="
                  << static_cast<int>(std::to_integer<unsigned>(p[0])) << std::endl;
    };
    cbs.on_signal = [&](uint64_t id, uint64_t count) {
        ++signal_count;
        std::cout << "on_signal id=" << id << " count=" << count << "（即醒岗位）" << std::endl;
    };
    int life_count = 0;
    cbs.on_lifecycle = [&](const char* name) {
        ++life_count;
        std::cout << "on_lifecycle: '" << name << "' deadline 到点没事件（第 " << life_count
                  << " 次）" << std::endl;
    };
    std::string last_err;
    cbs.on_runtime_error = [&](const yxipc::Error& e) { last_err = e.what; }; //这里可以加上日志打印

    auto hub_r = yxipc::Hub<yxipc::Payload4K>::create(std::move(cbs));
    if (!hub_r.has_value()) {
        std::cout << hub_r.error().what << std::endl;
        return 1;
    }
    auto& hub = hub_r.value();

    // 数据源（节拍排水岗位）+ 信号源 1：纯即醒（无人 notify，不该醒）
    // + 信号源 2：deadline=100ms 健康线（必 miss → on_lifecycle）
    // RPC 服务端岗位：返回值即 reply（12-03 拍板形状）——21 进 441 出
    std::function<SmokeResp(const yxipc::RpcRequestView<SmokeReq, SmokeResp>&)>
        rpc_handler = [](const yxipc::RpcRequestView<SmokeReq, SmokeResp>& req) {
            SmokeResp out{};
            std::cout << "Rpc state: " << (req.is_connected()?"true":"false") << std::endl;
            out.square = static_cast<uint64_t>(req.payload().value) * req.payload().value;
            return out;
        };
    auto d1 = hub.add_data_source("yxipc/hubsmoke/stream");
    auto s1 = hub.add_signal_source("yxipc/hubsmoke/event");
    auto s2 = hub.add_signal_source("yxipc/hubsmoke/event_deadline", 100);
    auto r1 = hub.add_rpc_server<SmokeReq, SmokeResp>("yxipc/hubsmoke/rpc", rpc_handler);
    if (!d1.has_value() || !s1.has_value() || !s2.has_value() || !r1.has_value()) {
        std::cout << (d1.has_value() ? (s1.has_value() ? (s2.has_value() ? r1 : s2) : s1)
                                      : d1)
                         .error()
                         .what
                  << std::endl;
        return 1;
    }

    std::thread stopper([&] { // 异步停止：700ms 后 stop（期间 deadline 应 miss ~5 次）
        std::this_thread::sleep_for(std::chrono::milliseconds(700));
        hub.stop();
    });
    std::thread sender([&] { // 发送端：独立句柄独立线程（资产 5），覆盖两条分发路径
        auto pub_r = yxipc::ChannelPublisher<yxipc::Payload4K>::create("yxipc/hubsmoke/stream");
        auto not_r = yxipc::SignalNotifier::create("yxipc/hubsmoke/event");
        if (!pub_r.has_value() || !not_r.has_value()) {
            std::cout << "发送端创建失败" << std::endl;
            return;
        }
        auto& pub = pub_r.value();
        std::this_thread::sleep_for(std::chrono::milliseconds(100)); // 等 hub run 起来
        for (int i = 0; i < 5; ++i) { // 高频流：节拍排水路径
            yxipc::Payload4K p{};
            p[0] = static_cast<std::byte>(i);
            auto pr = pub.publish(p);
            if (!pr.has_value()) {
                std::cout << "publish 失败（第 " << i << " 条）" << std::endl;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
        }
        auto n1 = not_r.value().notify(7);  // 低频门铃：即醒路径
        auto n2 = not_r.value().notify(42);
        std::cout << "notify 返回（收到通知的 listener 数）："
                  << (n1.has_value() ? static_cast<int>(n1.value()) : -1) << "/"
                  << (n2.has_value() ? static_cast<int>(n2.value()) : -1) << std::endl;

        // RPC 往返：send_and_wait 应被 server 的配对通知即醒处理（非节拍延迟）
        auto client_result = yxipc::RpcClient<SmokeReq, SmokeResp>::create("yxipc/hubsmoke/rpc");
        if (!client_result.has_value()) {
            std::cout << "client 创建失败" << std::endl;
            return;
        }
        auto& client = client_result.value();
        auto rpc_result = client.send_and_wait(SmokeReq{21}, std::chrono::milliseconds(2000));
        if (rpc_result.has_value() && rpc_result.value().has_value()
            && rpc_result.value().value().square == 441) {
            rpc_ok = true;
            std::cout << "RPC 往返 OK: 21^2=" << rpc_result.value()->square
                      << "（返回值即 reply，配对通知即醒）" << std::endl;
        } else {
            std::cout << "RPC 往返失败" << std::endl;
        }
    });
    auto r = hub.run(50); // 50ms 节拍
    stopper.join();
    sender.join();
    if (!r.has_value()) {
        std::cout << r.error().what << std::endl;
        return 1;
    }

    const auto pass = data_count == 5 && signal_count == 2 && life_count >= 1 && rpc_ok;
    std::cout << (pass ? "HUB SMOKE PASS" : "HUB SMOKE FAIL") << "：数据 " << data_count
              << "/5，门铃 " << signal_count << "/2，deadline miss " << life_count
              << " 次，RPC 往返 " << (rpc_ok ? "OK" : "FAIL") << "，循环启停正常" << std::endl;
    if (!last_err.empty()) {
        std::cout << "（runtime_error: " << last_err << "）" << std::endl;
    }
    return pass ? 0 : 1;
}
