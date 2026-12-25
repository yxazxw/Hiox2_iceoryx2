#ifndef YXIPC_RUNTIME_HPP
#define YXIPC_RUNTIME_HPP

// ===========================================================================
// yxipc::Runtime —— 进程级运行时（M1.5 定稿：Node 用 Meyers 单例）
//
//   * 全库唯一建 Node 的入口：惰性创建（首次 node() 时）、进程退出自动析构；
//   * signal_handling_mode(Disabled)：库不抢宿主进程的 SIGINT/SIGTERM——
//     NodeBuilder 默认 HandleTerminationRequests 会注册信号处理器
//     （Rust 侧 signal_handling_mode.rs #[default] 实证，2026-11-10 定稿）；
//   * 节点创建失败 = 环境级错误（config 非法如整数超 i64、磁盘问题），库无法继续，
//     这里是全库唯一允许的"非 Expected"退路：人话报错 + 退出（文档化决策）。
// ===========================================================================

#include "iox2/iceoryx2.hpp"

#include <cstdlib>
#include <iostream>

namespace yxipc {

namespace bb = ::iox2::bb;

// 统一 IPC 服务类型（枚举值不是类型，constexpr 变量可直接作模板实参）
constexpr auto Service = iox2::ServiceType::Ipc;

namespace Runtime {

inline auto node() -> iox2::Node<Service>& {
    // C++11 magic static：多线程首次调用也只初始化一次
    static auto instance = []() -> iox2::Node<Service> {
        auto n = iox2::NodeBuilder()
                     .signal_handling_mode(iox2::SignalHandlingMode::Disabled)
                     .create<Service>();
        if (!n.has_value()) {
            std::cerr << "yxipc: Node 创建失败（环境级，库无法继续）。"
                         "常见原因：config 文件非法（如整数超 i64 上限）或磁盘空间不足；"
                         "设 IOX2_LOG_LEVEL=trace 查看详情" << std::endl;
            std::exit(EXIT_FAILURE);
        }
        return std::move(n).value();
    }();
    return instance;
}

} // namespace Runtime


} // namespace yxipc

#endif
