#ifndef YXIPC_ERROR_HPP
#define YXIPC_ERROR_HPP

// ===========================================================================
// yxipc::Error —— 构造层统一错误（M1.5 定稿：iox2 天书错误 → 人话 + 处置建议）
//
// 两层错误策略（2026-11-11 定稿）：
//   * 构造层（::create() 工厂）           → yxipc::Error：人话，含"为什么 + 怎么办"
//   * 传输层（publish/receive/send/reply）→ 透传 iox2 错误枚举（三态分离，M1 决策不变）
//
// 典型天书翻译（实验资产 9 实录）：
//   iox2 报 CreateServiceInCorruptedState(24)，真实原因可能是
//   "非过载模式要求 subscriber_max_buffer_size >= history_size"——
//   具体错误在 FFI 边界被两级降级映射抹掉了，本库在映射层把它找回来。
// ===========================================================================

#include <cstdint>
#include <iostream>
#include <string>

namespace yxipc {

struct Error {
    enum class Kind : uint8_t {
        ServiceNameInvalid,      // 服务名不合法
        ServiceOpenCapacity,     // 后到者显式容量 > 先到者定格值（容量键向下兼容失败）
        ServiceOpenSwitch,       // 开关键与先到者不一致（必须两侧相等）
        ServiceOpenBufferSize,   // 端口参数超服务级上限（buffer/history 约束）
        ServiceOpenIncompatible, // 类型/模式/属性不兼容（同名服务被别的类型占用了？）
        ServiceOpenOther,        // open 失败（含 CorruptedState 等"天书"，见 what 里的提示）
        ServiceCreateFailed,
        ServiceExists,           // create 撞已存在（门面内部当控制流用：触发 open 兜底）
        ServiceListFailed,       // 发现服务失败（list/find；权限不足/信息文件损坏）
        PortCreateFailed,
    };

    Kind kind{};
    std::string what; // 人话：为什么 + 怎么办
};

inline auto operator<<(std::ostream& os, const Error& e) -> std::ostream& {
    return os << "yxipc::Error{" << e.what << "}";
}

} // namespace yxipc

#endif
