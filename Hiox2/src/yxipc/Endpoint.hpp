#ifndef YXIPC_ENDPOINT_HPP
#define YXIPC_ENDPOINT_HPP

// ===========================================================================
// yxipc::Endpoint —— 四模式公共骨架（M1.5 定稿）
//   只收两件事：node 获取（Runtime 单例）+ 服务名构造校验（错误 → yxipc::Error）。
//   builder 链留给各派生封装（Channel/Rpc/...）。
// ===========================================================================

#include "yxipc/Error.hpp"
#include "yxipc/Runtime.hpp"

#include <algorithm>
#include <string>

namespace yxipc {

class Endpoint {
  public:
    Endpoint() = default;

    static auto node() -> iox2::Node<Service>& {
        return Runtime::node();
    }

    // 服务名校验（**本库约定，非 iox2 官方要求**）：
    //   iox2 的 ServiceName 只查三条——非空、不得以 iox2:// 开头（框架内部保留）、
    //   长度 ≤255（service_name.rs:84-102 实证；ServiceNameString 就是纯长度限制的
    //   StaticString），空格/点/反斜杠/连续斜杠等野字符 iox2 照单全收（12-10 实测）。
    //   本库在门面层加白名单 [A-Za-z0-9_/-]，原因有二：
    //   1) 服务名会派生为共享内存文件名（services/ 下），野字符有文件系统/跨平台隐患；
    //   2) 统一项目命名纪律（yxipc/ 前缀分层风格），一道闸把关
    static auto service_name(const char* raw) -> bb::Expected<iox2::ServiceName, Error> {
        const std::string name{raw};
        const bool in_whitelist = !name.empty()
            && std::all_of(name.begin(), name.end(), [](char ch) -> bool {
                   return (ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z')
                       || (ch >= '0' && ch <= '9') || ch == '_' || ch == '-' || ch == '/';
               });
        if (!in_whitelist) {
            return bb::Unexpected<Error>{Error{Error::Kind::ServiceNameInvalid,
                std::string("服务名非法：'") + raw
                + "'（yxipc 项目级白名单 [A-Za-z0-9_/-]，空串与其它字符不收。"
                  "注意：这是本库约定，iox2 官方本身无字符集限制）"}};
        }
        auto n = iox2::ServiceName::create(raw);
        if (!n.has_value()) {
            // 到不了白名单拦截时才会走到这：非空但 iox2 仍拒绝（超长/iox2:// 前缀）
            return bb::Unexpected<Error>{Error{Error::Kind::ServiceNameInvalid,
                std::string("服务名被 iox2 拒绝：'") + raw
                + "'（官方校验：非空、不得以 iox2:// 开头、长度 ≤255）"}};
        }
        return std::move(n).value(); // 已 has_value() 检查，安全取值
    }
};

} // namespace yxipc

#endif
