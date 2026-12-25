#ifndef YXIPC_PAYLOAD_HPP
#define YXIPC_PAYLOAD_HPP

// ===========================================================================
// yxipc::Payload —— 全系统载荷约定（2026-12-01 定稿）
//
//   * 4KB 定长容器 = 全系统硬上限：payload 类型 std::array<std::byte, 4096>，
//     类型进 static config 定格——双侧一致从"运行时约定"（string 时代越界无检测）
//     升级为编译期保证（同一头文件）；
//   * 独立成头的原因：源进程/下游进程只需 Channel+Tlv+本头即可通信，
//     不必拉入聚合运行时（Hub.hpp）——载荷约定是全系统级，不绑任何门面；
//   * 类型名走 iox2 的 ABI 兜底通道（typeid mangled 名，service_builder_internal.hpp
//     的 get_type_name_impl 解析序之末）：同编译器跨进程一致；生产自定义载荷类型
//     建议显式 IOX2_TYPE_NAME（跨编译器稳定）。
// ===========================================================================

#include <array>
#include <cstddef>

namespace yxipc {

using Payload4K = std::array<std::byte, 4096>;

} // namespace yxipc

#endif
