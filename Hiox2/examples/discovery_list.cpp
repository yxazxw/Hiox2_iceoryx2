// ===========================================================================
// discovery_list —— yxipc::Discovery 服务发现 demo（单进程，M4 阶段 2 件 B）
//
// 演示内容：
//   1) 造三种模式的服务（pubsub 高频流 / event 门铃 / blackboard 状态板）
//   2) Discovery::list()        —— 全量列举（带表格打印）
//   3) Discovery::list(过滤)    —— 按模式过滤 + 按名字前缀过滤
//   4) Discovery::find(name, pattern) —— 精确命中 / 未命中两种结果
//
// 看点：服务唯一性 = 名字 + 模式（资产 9）——同名 "yxipc/demo/board" 下
//   blackboard 与 pubsub 可同时存在，find 不带 pattern 会混。
// ===========================================================================

#include "yxipc/Blackboard.hpp"
#include "yxipc/Channel.hpp"
#include "yxipc/Discovery.hpp"
#include "yxipc/Signal.hpp"

#include "demo_types.hpp" // DemoData / DemoKey：demo 共用载荷与键类型

#include <iostream>
#include <string>
#include <vector>

namespace {

// Pattern → 人类可读名（demo 打印用；库不提供，避免打印格式进 API 面）
auto pattern_name(const yxipc::Pattern p) -> const char* {
    switch (p) {
    case yxipc::Pattern::PublishSubscribe: return "pubsub";
    case yxipc::Pattern::Event:            return "event";
    case yxipc::Pattern::RequestResponse:  return "req-resp";
    case yxipc::Pattern::Blackboard:       return "blackboard";
    case yxipc::Pattern::Any:              return "any";
    }
    return "?";
}

// Error::Kind → 人类可读名（demo 打印用；kind 的正经用途是程序化 switch 分支，
// 展示信息看 what——它是人话全文）
auto kind_name(const yxipc::Error::Kind kind) -> const char* {
    switch (kind) {
    case yxipc::Error::Kind::ServiceNameInvalid:      return "ServiceNameInvalid";
    case yxipc::Error::Kind::ServiceOpenCapacity:     return "ServiceOpenCapacity";
    case yxipc::Error::Kind::ServiceOpenSwitch:       return "ServiceOpenSwitch";
    case yxipc::Error::Kind::ServiceOpenBufferSize:   return "ServiceOpenBufferSize";
    case yxipc::Error::Kind::ServiceOpenIncompatible: return "ServiceOpenIncompatible";
    case yxipc::Error::Kind::ServiceOpenOther:        return "ServiceOpenOther";
    case yxipc::Error::Kind::ServiceCreateFailed:     return "ServiceCreateFailed";
    case yxipc::Error::Kind::ServiceExists:           return "ServiceExists";
    case yxipc::Error::Kind::ServiceListFailed:       return "ServiceListFailed";
    case yxipc::Error::Kind::PortCreateFailed:        return "PortCreateFailed";
    }
    return "?";
}

// 列表统一打印：两列对齐（名字左、模式右）
auto print_table(const char* title, const std::vector<yxipc::ServiceSummary>& services) -> void {
    std::cout << "\n[" << title << "] 共 " << services.size() << " 个服务\n";
    for (const auto& summary : services) {
        std::cout << "  " << summary.name << "  (" << pattern_name(summary.pattern) << ")\n";
    }
}

} // namespace

auto main() -> int {
    // ---- 1) 造三种模式的服务（发现 = 扫盘读静态信息，服务在本进程创建后立即可见）----
    auto publisher = yxipc::ChannelPublisher<DemoData>::create("yxipc/demo/channel");
    auto notifier = yxipc::SignalNotifier::create("yxipc/demo/signal");
    auto writer = yxipc::BlackboardWriter<DemoKey, int32_t>::create(
        "yxipc/demo/board", {{DemoKey{1}, 0}});
    // 逐个检查：bb::Expected 只有在无值时才可访问 error()，不能并到一条 if 里
    if (!publisher.has_value()) {
        std::cout << "服务创建失败：" << publisher.error().what << std::endl;
        return 1;
    }
    if (!notifier.has_value()) {
        std::cout << "服务创建失败：" << notifier.error().what << std::endl;
        return 1;
    }
    if (!writer.has_value()) {
        std::cout << "服务创建失败：" << writer.error().what << std::endl;
        return 1;
    }

    // ---- 2) 全量列举：注意会看到系统里 *所有* 存活服务（含其它残留进程的）----
    auto all = yxipc::Discovery::list();
    if (!all.has_value()) {
        std::cout << "list 失败：" << all.error().what << std::endl;
        return 1;
    }
    print_table("全量 list（含系统内全部服务）", all.value());

    // ---- 3) 项目级命名空间过滤：业务服务统一 "yxipc/" 前缀，只看本项目 ----
    auto mine = yxipc::Discovery::list(yxipc::Pattern::Any, "yxipc/");
    if (mine.has_value()) {
        print_table("前缀过滤 list(Any, \"yxipc/\")", mine.value());
    }

    // ---- 4) 模式过滤：只看门铃类服务（event，含 RPC 配对通知）----
    auto events = yxipc::Discovery::list(yxipc::Pattern::Event);
    if (events.has_value()) {
        print_table("模式过滤 list(Event)", events.value());
    }

    // ---- 5) find 精确查：命中 / 未命中 / 同名跨模式三种形态 ----
    // 命中：名字 + 模式都对
    auto hit = yxipc::Discovery::find("yxipc/demo/channel", yxipc::Pattern::PublishSubscribe);
    if (hit.has_value() && hit->has_value()) {
        std::cout << "\nfind 命中: " << (*hit)->name << " (" << pattern_name((*hit)->pattern) << ")\n";
    }
    // 未命中：名字存在但模式不匹配（channel 是 pubsub，不是 blackboard）
    const auto mismatch = yxipc::Discovery::find("yxipc/demo/channel", yxipc::Pattern::Blackboard);
    if (mismatch.has_value() && !mismatch->has_value()) {
        std::cout << "find 模式不匹配: 'yxipc/demo/channel' 存在但没有 blackboard 形态（空 optional，非错误）\n";
    }
    // 不存在：系统里没有这个名字
    const auto miss = yxipc::Discovery::find("yxipc/demo/nothing");
    if (miss.has_value() && !miss->has_value()) {
        std::cout << "find 未命中: 'yxipc/demo/nothing' 不存在（空 optional，非错误）\n";
    }

    // ---- 6) 错误通道两例（find 真正报错的两种形态，与"空 optional=不存在"相区分）----
    // 错误①名称含野字符：**yxipc 项目级白名单拒绝**（本库约定，iox2 官方无字符集
    // 限制）——服务名派生 shm 文件名 + 命名纪律把关，两级校验的第一级拦截
    const auto wild = yxipc::Discovery::find("123///\\_");
    if (!wild.has_value()) {
        std::cout << "find 报错① 白名单拒绝 [kind=" << kind_name(wild.error().kind)
                  << "]: " << wild.error().what << "\n";
    }
    // 错误②超长名字（>255）：261 个合法字符——白名单放行（第一级拦不住），被
    // iox2 官方长度校验拒绝（第二级拦截）。注意 error() 只能在无值时访问
    const auto too_long = yxipc::Discovery::find(std::string(256, 'a').c_str());
    if (!too_long.has_value()) {
        std::cout << "find 报错② 官方超长  [kind=" << kind_name(too_long.error().kind)
                  << "]: " << too_long.error().what << "\n";
    }
    std::cout << "\nDISCOVERY DEMO PASS\n";
    return 0;
}
