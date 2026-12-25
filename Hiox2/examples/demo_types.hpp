#ifndef DEMO_TYPES_HPP
#define DEMO_TYPES_HPP

// demo 共用载荷定义（examples 统一处，避免 pub/sub、server/client 两侧复制粘贴）。
// 零拷贝类型约束：POD、自包含、无堆指针、IOX2_TYPE_NAME
// （IOX2_TYPE_NAME 跨进程必须一致，它是共享内存里类型匹配的依据）

#include <cstdint>

// demo 信号枚举（官方 pubsub_event.hpp 范式：用户自定义 enum → cast 成 EventId）。
// id 的数值跨进程对齐是用户约定（类比 IOX2_TYPE_NAME）
enum class DemoEvent : uint8_t {
    Tick = 1, // 周期心跳信号
    Tick2 = 2, // 周期心跳信号（不同类型，演示多信号）
    Tick3 = 3, // 周期心跳信号（不同类型，演示多信号）
    Quit = 4, // 退出信号
};

// demo 黑板键（官方 blackboard_complex_key.hpp 范式：trivially copyable +
// IOX2_TYPE_NAME + operator==）；门面查找用有序 vector+二分，还需 operator<
struct DemoKey {
    static constexpr const char* IOX2_TYPE_NAME = "DemoKey";
    uint32_t id; // 板上可以有多个键，这里 demo 只用一个

    auto operator==(const DemoKey& rhs) const -> bool {
        return id == rhs.id;
    }
    auto operator<(const DemoKey& rhs) const -> bool {
        return id < rhs.id;
    }
};

struct DemoData {
    static constexpr const char* IOX2_TYPE_NAME = "DemoData";
    int32_t id;
    double value;
};

struct MathRequest {
    static constexpr const char* IOX2_TYPE_NAME = "MathRequest";
    int32_t a;
    int32_t b;
};

struct MathResponse {
    static constexpr const char* IOX2_TYPE_NAME = "MathResponse";
    int64_t sum;
};

// 转发 demo（hub_fwd_source / hub_fwd_hub）的 TLV tag 约定：
// 跨进程对齐 = 用户约定（类比 IOX2_TYPE_NAME），集中 enum 管理（0x0000 = TAG_PADDING，
// 业务段 0x0001~0x7FFF）；数据段内容字节序也是用户自约（本 demo 用宿主小端）
enum class FwdTag : uint16_t {
    Count = 0x0001, // u32 帧序号
    Text = 0x0002,  // ASCII 文本
    Mark = 0x0003,  // 转发标记（Hub 加工后追加）
};

#endif
