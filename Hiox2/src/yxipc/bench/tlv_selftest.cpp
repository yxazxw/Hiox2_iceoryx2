// ===========================================================================
// tlv_selftest —— yxipc/Tlv.hpp 单元冒烟（M4 阶段 1 件①验收）
//
// 纯内存工具，无 iox2 依赖；单进程断言式自测（住 bench/ 目录，
// 12-02 拍板：实验/验证工具与库代码分居）。
// 覆盖：小端字节序 / 单条与多条往返 / 空段 / padding 收尾 / 写满形态 /
//       放不下拒绝（半条不落盘）/ 段超限 / reset 复用 / 越界即错两形态
// ===========================================================================

#include "yxipc/Tlv.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <vector>

namespace {

int g_cases = 0;

// 单例断言：失败即打印用例名并中止（fail-fast，便于定位）
auto ok(bool cond, const char* name) -> void {
    if (!cond) {
        std::cout << "FAIL: " << name << std::endl;
        std::abort();
    }
    ++g_cases;
}

} // namespace

auto main() -> int {
    using namespace yxipc;
    constexpr size_t Cap = 4096;
    std::array<std::byte, Cap> buf{};

    // ---- 1. 显式小端字节序：tag=0x1234 → 首字节 0x34、次字节 0x12 ----
    {
        TlvWriter<Cap> w{buf};
        const uint8_t d[2] = {0xAA, 0xBB};
        ok(w.append(0x1234, d, 2), "append 基本成功");
        ok(buf[0] == std::byte{0x34} && buf[1] == std::byte{0x12}, "tag 显式小端落盘");
        ok(buf[2] == std::byte{0x02} && buf[3] == std::byte{0x00}, "len 显式小端落盘");
        ok(buf[4] == std::byte{0xAA} && buf[5] == std::byte{0xBB}, "数据原样落盘");
        ok(w.size() == 6 && w.remaining() == Cap - 6, "size/remaining 记账");
    }

    // ---- 2. 多条往返：顺序、内容、空段全对 ----
    {
        TlvWriter<Cap> w{buf};
        const uint8_t a[3] = {1, 2, 3};
        const uint8_t b[5] = {9, 8, 7, 6, 5};
        ok(w.append(0x0001, a, 3), "append #1");
        ok(w.append(0x0002, nullptr, 0), "append 空段（len=0）");
        ok(w.append(0x0003, b, 5), "append #3");
        const auto written = w.size();

        TlvView v{buf.data(), written};
        struct Rec {
            uint16_t tag;
            uint16_t len;
            uint8_t first;
        };
        std::vector<Rec> got;
        const auto good = v.for_each([&](uint16_t tag, const std::byte* data, uint16_t len) {
            got.push_back({tag, len,
                           len > 0 ? static_cast<uint8_t>(*data) : uint8_t{0}});
        });
        ok(good, "多条遍历完好");
        ok(got.size() == 3, "收到 3 条");
        ok(got[0].tag == 0x0001 && got[0].len == 3 && got[0].first == 1, "#1 内容对");
        ok(got[1].tag == 0x0002 && got[1].len == 0, "空段：tag 交付、len=0");
        ok(got[2].tag == 0x0003 && got[2].len == 5 && got[2].first == 9, "#3 内容对");
    }

    // ---- 3. padding 收尾形态：TAG_PADDING 之后不再交付 ----
    {
        TlvWriter<Cap> w{buf};
        const uint8_t a[2] = {7, 7};
        ok(w.append(0x0010, a, 2), "append #1");
        ok(w.append(TAG_PADDING, nullptr, 0), "append padding 收尾");
        ok(w.append(0x0011, a, 2), "padding 后 append（写侧不拦，读侧不读）");

        TlvView v{buf.data(), w.size()};
        int count = 0;
        const auto good = v.for_each([&](uint16_t tag, const std::byte*, uint16_t) {
            (void)tag;
            ++count;
        });
        ok(good, "padding 收尾遍历完好");
        ok(count == 1, "padding 之后的记录不交付");
    }

    // ---- 4. 写满形态：记录恰好占满容器，不收尾也能走完 ----
    {
        // Cap=16 的小容器：一条 len=12 的记录恰好写满（4+12=16）
        std::array<std::byte, 16> small{};
        TlvWriter<small.size()> w{small};
        uint8_t d[12];
        std::memset(d, 0x5A, sizeof(d));
        ok(w.append(0x0020, d, sizeof(d)), "恰好写满");
        ok(w.remaining() == 0, "容量归零");
        TlvView v{small.data(), small.size()};
        uint16_t got_len = 0xFFFF;
        const auto good =
            v.for_each([&](uint16_t, const std::byte*, uint16_t len) { got_len = len; });
        ok(good && got_len == 12, "写满形态自然走完");
    }

    // ---- 5. 放不下拒绝：半条不落盘 ----
    {
        std::array<std::byte, 16> small{};
        TlvWriter<small.size()> w{small};
        uint8_t d[12];
        std::memset(d, 0x5A, sizeof(d));
        ok(w.append(0x0020, d, sizeof(d)), "先写满");
        uint8_t x[1] = {1};
        ok(!w.append(0x0021, x, 1), "剩 0B：append 拒绝");
        ok(w.size() == 16 && w.remaining() == 0, "记账不变（半条未落）");
        // 半条防护：容器尾部没有残缺头（最后 4B 仍是 #0 的 len 字段）
        ok(static_cast<uint8_t>(small[15]) == 0x5A, "容器尾未被污染");
    }

    // ---- 6. 段超限：2049 拒绝 / 2048 放行 ----
    {
        TlvWriter<Cap> w{buf};
        w.reset();
        static uint8_t big[2048]; // 栈放不下，静态区
        std::memset(big, 1, sizeof(big));
        ok(!w.append(0x0030, big, 2049), "2049 > kMaxSegmentLen：拒绝");
        ok(w.append(0x0030, big, 2048), "2048 恰好放行");
        ok(w.size() == 4 + 2048, "大段记账");
    }

    // ---- 7. reset 复用：重写后视图只看新内容 ----
    {
        TlvWriter<Cap> w{buf};
        w.reset();
        const uint8_t a[2] = {0x11, 0x22};
        ok(w.append(0x0040, a, 2), "reset 后 append");
        TlvView v{buf.data(), w.size()};
        uint16_t got_tag = 0;
        ok(v.for_each([&](uint16_t tag, const std::byte*, uint16_t) { got_tag = tag; }),
           "重写遍历完好");
        ok(got_tag == 0x0040, "看到的是新记录");
    }

    // ---- 8. 越界即错 ①：length 越过容器尾 ----
    {
        std::array<std::byte, 32> bad{};
        store_le16(bad.data(), 0x0001);   // tag 正常
        store_le16(bad.data() + 2, 100);  // len=100，但只给 32B 容器
        TlvView v{bad.data(), bad.size()};
        int count = 0;
        const auto good = v.for_each([&](uint16_t, const std::byte*, uint16_t) {
            ++count;
        });
        ok(!good, "length 越界 → for_each 返回 false");
        ok(count == 0, "损坏记录不交付（不带病解析）");
    }

    // ---- 9. 越界即错 ②：头不完整 ----
    {
        std::array<std::byte, 32> bad{};
        store_le16(bad.data(), 0x0001);
        bad[2] = std::byte{3}; // 只给 3B：头都不完整
        TlvView v{bad.data(), 3};
        ok(!v.for_each([](uint16_t, const std::byte*, uint16_t) {}), "头不完整 → false");
    }

    // ---- 10. 空记录区合法 ----
    {
        TlvView v{buf.data(), size_t{0}};
        int count = 0;
        const auto good = v.for_each([&](uint16_t, const std::byte*, uint16_t) {
            ++count;
        });
        ok(good && count == 0, "size=0：完好且零交付");
    }

    std::cout << "tlv_selftest: " << g_cases << " cases all PASS" << std::endl;
    return 0;
}
