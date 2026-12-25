#ifndef YXIPC_DISCOVERY_HPP
#define YXIPC_DISCOVERY_HPP

// ===========================================================================
// yxipc::Discovery —— 服务可见性门面（M4 阶段 2 件 B）
//
//   list(filter, prefix) -> Expected<vector<ServiceSummary>, Error>
//       全量列举系统内存活服务；可按模式与名字前缀过滤（Any/空 = 不过滤）
//   find(name, pattern)  -> Expected<optional<ServiceSummary>, Error>
//       按名字(+模式)精确查单个；pattern=Any 时逐模式查，返回第一个命中
//
// 用途（服务发现笔记 §5 定稿）：
//   * 启动前自检：Hub/进程起手前确认要挂的服务都活着（尤其 deadline 监控源）
//   * 运维面：iox2 CLI `iox2-service list` 同款机制——不 open 即可枚举
//   * 诊断：容量冲突/类型不匹配时先 list 读先到方定格值对比本进程请求值
//
// 卫生纪律：零 iox2 类型外泄——对外只暴露自有 Pattern 枚举与 ServiceSummary。
//   （内部映射 iox2::MessagingPattern，阶段 4 API 卫生检查提前达标）
// ===========================================================================

#include "yxipc/Endpoint.hpp"
#include "yxipc/Error.hpp"

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace yxipc {

// ---------------------------------------------------------------------------
// 消息模式自有枚举（映射 iox2::MessagingPattern；Any 仅用于过滤/查找，非真实模式）
// ---------------------------------------------------------------------------
enum class Pattern {
    Any,               // list 过滤 = 不过滤；find = 逐模式查
    PublishSubscribe,  // 高频流（Channel 门面）
    Event,             // 事件门铃（Signal 门面；含 RPC 配对通知，资产 10）
    RequestResponse,   // 请求-响应（Rpc 门面）
    Blackboard,        // 键值状态平面（Blackboard 门面）
};

// ---------------------------------------------------------------------------
// 单条服务摘要：共同字段直出（StaticConfig 定格值逃生舱暂不暴露，要诊断再加）
// ---------------------------------------------------------------------------
struct ServiceSummary {
    std::string name;
    Pattern pattern;
};

class Discovery {
  public:
    // 全量列举。filter = 模式过滤（Any=不过滤）；prefix = 名字前缀（空=不过滤）。
    // 项目级服务命名空间管理：业务服务统一 "yxipc/" 前缀，list(Any, "yxipc/") 即本项目视图
    static auto list(Pattern filter = Pattern::Any, std::string_view prefix = "")
        -> bb::Expected<std::vector<ServiceSummary>, Error> {
        std::vector<ServiceSummary> found;
        const auto list_result = iox2::Service<iox2::ServiceType::Ipc>::list(
            iox2::Config::global_config(),
            [&](const auto& service) -> iox2::CallbackProgression {
                const auto& details = service.static_details;
                const auto pattern = to_pattern(details.messaging_pattern());
                if (filter != Pattern::Any && pattern != filter) {
                    return iox2::CallbackProgression::Continue;
                }
                if (!prefix.empty()
                    && !matches_prefix(details.name(), prefix)) { // C++17 无 starts_with
                    return iox2::CallbackProgression::Continue;
                }
                found.push_back(ServiceSummary{std::string(details.name()), pattern});
                return iox2::CallbackProgression::Continue;
            });
        if (!list_result.has_value()) {
            return bb::Unexpected<Error>{to_list_error(std::move(list_result).error())};
        }
        return found;
    }

    // 按名精确查。iceoryx2 服务唯一性 = 名字 + 模式（资产 9：同名不同模式共存），
    // 所以 pattern 给定才能唯一定位；pattern=Any = 逐模式查、返回第一个命中。
    // 返回 optional 为空 = 服务不存在（正常三态之一，不是错误）
    static auto find(const char* name, Pattern pattern = Pattern::Any)
        -> bb::Expected<std::optional<ServiceSummary>, Error> {
        auto service_name = Endpoint::service_name(name);
        if (!service_name.has_value()) {
            return bb::Unexpected<Error>{service_name.error()};
        }

        const auto candidates = (pattern == Pattern::Any)
            ? std::vector<iox2::MessagingPattern>{iox2::MessagingPattern::PublishSubscribe,
                                                  iox2::MessagingPattern::Event,
                                                  iox2::MessagingPattern::RequestResponse,
                                                  iox2::MessagingPattern::Blackboard}
            : std::vector<iox2::MessagingPattern>{from_pattern(pattern)};

        for (const auto candidate : candidates) {
            // details 入参是 const 引用——service_name 每轮循环复用，不可 move
            const auto details_result = iox2::Service<iox2::ServiceType::Ipc>::details(
                service_name.value(), iox2::Config::global_config(), candidate);
            if (!details_result.has_value()) {
                return bb::Unexpected<Error>{to_details_error(std::move(details_result).error(), name)};
            }
            const auto& details = std::move(details_result).value();
            if (details.has_value()) {
                const auto& static_details = details->static_details;
                return std::optional<ServiceSummary>{
                    ServiceSummary{std::string(static_details.name()),
                                   to_pattern(static_details.messaging_pattern())}};
            }
        }
        return std::optional<ServiceSummary>{}; // 四种模式都没有 = 不存在
    }

  private:
    // 前缀匹配（C++17 无 string_view::starts_with，用 compare 手写）
    static auto matches_prefix(std::string_view text, std::string_view prefix) -> bool {
        return text.size() >= prefix.size() && text.compare(0, prefix.size(), prefix) == 0;
    }

    // iox2::MessagingPattern → 自有枚举（switch 全覆盖，新增模式编译期报错）
    static auto to_pattern(const iox2::MessagingPattern mp) -> Pattern {
        switch (mp) {
        case iox2::MessagingPattern::PublishSubscribe: return Pattern::PublishSubscribe;
        case iox2::MessagingPattern::Event:            return Pattern::Event;
        case iox2::MessagingPattern::RequestResponse:  return Pattern::RequestResponse;
        case iox2::MessagingPattern::Blackboard:       return Pattern::Blackboard;
        }
        return Pattern::Any; // 不可达（switch 已全覆盖），仅安抚编译器
    }

    static auto from_pattern(const Pattern pattern) -> iox2::MessagingPattern {
        switch (pattern) {
        case Pattern::PublishSubscribe: return iox2::MessagingPattern::PublishSubscribe;
        case Pattern::Event:            return iox2::MessagingPattern::Event;
        case Pattern::RequestResponse:  return iox2::MessagingPattern::RequestResponse;
        case Pattern::Blackboard:       return iox2::MessagingPattern::Blackboard;
        case Pattern::Any:              return iox2::MessagingPattern::PublishSubscribe; // 不可达，调用侧已分流
        }
        return iox2::MessagingPattern::PublishSubscribe;
    }

    // list/details 错误 → 人话（枚举少，集中两个小映射）
    static auto to_list_error(const iox2::ServiceListError e) -> Error {
        using E = iox2::ServiceListError;
        if (e == E::InsufficientPermissions) {
            return Error{Error::Kind::ServiceListFailed,
                std::string("服务列举失败：进程权限不足（root-path 服务目录不可读）。"
                            "处置：检查 config/iceoryx2.toml 的 global.root-path 权限")};
        }
        return Error{Error::Kind::ServiceListFailed,
            std::string("服务列举失败：内部错误（实现缺陷或系统配置异常）。"
                        "处置：IOX2_LOG_LEVEL=debug 看底层日志")};
    }

    static auto to_details_error(const iox2::ServiceDetailsError e, const char* name) -> Error {
        using E = iox2::ServiceDetailsError;
        switch (e) {
        case E::Interrupt:
            return Error{Error::Kind::ServiceListFailed,
                std::string("服务查询 '") + name + "' 被信号中断。处置：重试"};
        case E::InsufficientPermissions:
            return Error{Error::Kind::ServiceListFailed,
                std::string("服务查询 '") + name
                    + "' 失败：进程权限不足。处置：检查 root-path 服务目录权限"};
        default:
            return Error{Error::Kind::ServiceListFailed,
                std::string("服务查询 '") + name
                    + "' 失败：静态信息文件损坏或不可读（服务可能正在被并发创建/清理）。"
                      "处置：重试；持续失败则 rm -rf /tmp/iceoryx2/services/* 清残留"};
        }
    }
};

} // namespace yxipc

#endif
