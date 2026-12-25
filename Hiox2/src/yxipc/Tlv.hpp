#ifndef YXIPC_TLV_HPP
#define YXIPC_TLV_HPP

// ===========================================================================
// yxipc::Tlv —— 4KB 定长容器上的 TLV 参考布局读写工具（M4 阶段 1 件①）
//
//   定稿（2026-12-01 载荷约定）：
//   * 4KB 定长容器 = 全系统硬上限：payload 类型 std::array<std::byte, 4096>，
//     类型进 static config 定格——双侧一致从"运行时约定"（string 时代越界无检测）
//     升级为编译期保证（同一头文件）；
//   * TLV = demo 参考布局，**非强制**：实际应用间交互可自约数据格式，
//     唯一硬约束 = 4KB 容器；
//   * 本布局：2B tag + 2B length（**显式小端**，不依赖宿主字节序）+
//     ≤kMaxSegmentLen 数据段；一容器可串多条记录；
//   * tag 空间分段集中管理：0x0000 = padding/终止；业务段建议 0x0001~0x7FFF
//     （应用自定 enum，库不硬编码业务 tag）；0x8000~0xFFFF = 保留段（库内预留）。
//
//   API：
//   * TlvWriter<Cap>：append(tag, data, len) -> bool——false = 放不下/段超限/
//     参数非法，半条记录绝不落盘（容器保持上次成功写入的状态）；
//     reset() 复用容器；size() = 记录区长度 / remaining() = 剩余容量。
//   * TlvView：for_each(fn) 逐条交付；返回 true = 遍历完好结束，
//     false = 布局损坏（头不完整 / length 越过容器尾）——**只读遍历越界即错**，
//     宁拒读整包，不带病解析。
//
//   两种合法收尾形态（读侧都要能处理）：
//   ① 写满形态：记录恰好占满容器，for_each 自然走完（off == size）；
//   ② padding 收尾：append(TAG_PADDING, nullptr, 0) 提前收尾，剩余空间视为 padding；
//   写侧没写满又没收尾时，读侧须把"实际记录区长度"传给 TlvView
//   （pubsub 用 payload_size；黑板值内需自约长度字段——TlvWriter::size() 的用途）。
// ===========================================================================

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace yxipc {

// ---- 布局常量（集中管理，应用与库共用同一份）----
constexpr uint16_t kTlvHeaderLen = 4;      // 2B tag + 2B length
constexpr uint16_t kMaxSegmentLen = 2048;  // 单段数据上限（定稿）
constexpr uint16_t TAG_PADDING = 0x0000;   // padding/终止 tag——遍历遇此即停

// ---- 显式小端 16 位读写（跨架构一致：x86/a53 均小端，但写死字节序防隐患）----
inline auto store_le16(std::byte* dst, uint16_t v) -> void {
    dst[0] = static_cast<std::byte>(v & 0xFFu);
    dst[1] = static_cast<std::byte>((v >> 8) & 0xFFu);
}

inline auto load_le16(const std::byte* src) -> uint16_t {
    return static_cast<uint16_t>(static_cast<uint16_t>(src[0])
                                 | (static_cast<uint16_t>(src[1]) << 8));
}

// ===========================================================================
// 写端：绑定一个定长容器（模板容量，默认 4096 = 全系统硬上限），顺序追加记录
// ===========================================================================
template <size_t Cap = 4096>
class TlvWriter final {
  public:
    explicit TlvWriter(std::array<std::byte, Cap>& buf)
        : buf_{&buf} {
    }

    // 写指针归零（复用同一容器重写一轮）
    auto reset() -> void {
        off_ = 0;
    }

    // 追加一条记录。false = 段超限（>kMaxSegmentLen）/ data 空指针 / 剩余空间不足
    auto append(uint16_t tag, const void* data, uint16_t len) -> bool {
        if (len > kMaxSegmentLen) {
            return false; // 段超限（定稿 ≤2048）
        }
        if (len > 0 && data == nullptr) {
            return false;
        }
        const size_t need = kTlvHeaderLen + len;
        if (need > Cap - off_) {
            return false; // 剩余空间不足：放不下整条，半条绝不落盘
        }
        auto* dst = buf_->data() + off_;
        store_le16(dst, tag);
        store_le16(dst + 2, len);
        if (len > 0) {
            std::memcpy(dst + kTlvHeaderLen, data, len);
        }
        off_ += need;
        return true;
    }

    auto size() const -> size_t {
        return off_; // 已写字节数 = 记录区长度（读侧 TlvView 的 size 入参）
    }

    auto remaining() const -> size_t {
        return Cap - off_;
    }

  private:
    std::array<std::byte, Cap>* buf_;
    size_t off_ = 0;
};

// ===========================================================================
// 读端：只读遍历（越界即错，宁拒读不带病解析）
// ===========================================================================
class TlvView final {
  public:
    // data/size = 记录区（不是容器容量：没写满又没收尾时传实际长度）
    TlvView(const std::byte* data, size_t size)
        : data_{data}
        , size_{size} {
    }

    // 逐条交付：fn(tag, data, len)；len==0 时 data==nullptr（tag 本身可携带信息）。
    // 返回 true = 遍历完好结束（记录区走满 或 遇 TAG_PADDING）；
    // 返回 false = 布局损坏：头不完整 / length 越过容器尾 → 调用方应拒读整包
    template <typename Fn>
    auto for_each(Fn&& fn) const -> bool {
        size_t off = 0;
        while (off < size_) {
            if (size_ - off < kTlvHeaderLen) {
                return false; // 头都不完整：损坏
            }
            const auto tag = load_le16(data_ + off);
            const auto len = load_le16(data_ + off + 2);
            if (tag == TAG_PADDING) {
                return true; // 收尾形态：剩余空间视为 padding
            }
            if (kTlvHeaderLen + len > size_ - off) {
                return false; // length 越过容器尾：损坏
            }
            fn(tag, len > 0 ? data_ + off + kTlvHeaderLen : nullptr, len);
            off += kTlvHeaderLen + len;
        }
        return true; // 写满形态：记录区走完，正常结束
    }

  private:
    const std::byte* data_;
    size_t size_;
};

} // namespace yxipc

#endif
