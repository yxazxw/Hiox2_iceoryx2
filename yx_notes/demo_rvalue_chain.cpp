// 右值限定成员函数（&&）最小机制演示 —— iceoryx2 builder 链式语法的根基
// 编译：g++ -std=c++17 demo_rvalue_chain.cpp -o demo && ./demo
//
// 核心一句话：参数列表后的 && = "本方法只准在右值上调用"。
// std::move(x) 本身什么都不搬——它只是给 x 贴一张"我是右值"的标签，
// 让 && 方法肯为你执行；真正的改写发生在方法体里，对象始终是同一个。

#include <cstdio>
#include <utility>

class BoardBuilder {
  public:
    //                        ┌── 这个 && 是"限定符"：只准右值调用
    auto max_readers(int v) && -> BoardBuilder&& {
        readers_ = v;                                // 改写发生在"自己"身上
        std::printf("  max_readers(%d)：改写成员，返回自引用\n", v);
        return std::move(*this);                     // 自引用只服务链式，丢弃无损失
    }
    auto add_entry(int v) && -> BoardBuilder&& {
        entries_ = v;
        std::printf("  add_entry(%d)：同上\n", v);
        return std::move(*this);
    }
    auto create() && -> int {
        std::printf("  create()：readers=%d entries=%d\n", readers_, entries_);
        return readers_ + entries_;
    }

  private:
    int readers_ = 0;
    int entries_ = 0;
};

int main() {
    std::printf("== 用法一：命名变量 + std::move（Blackboard.hpp 的写法） ==\n");
    BoardBuilder b;                      // b 是左值
    // b.max_readers(4);                // ✗ 编译错：discards qualifiers（左值不准调 && 方法）
    std::move(b).max_readers(4);         // ✓ 贴标签 → 方法执行 → b.readers_ 已是 4
    std::move(b).add_entry(3);           // ✓ 同一个对象继续改写（move 没有搬走任何东西）
    std::printf("  此时 b 的 readers 已是 4 —— 改写与 move 无关，move 只是标签\n");

    std::printf("== 用法二：临时对象一路链式（官方例子的写法） ==\n");
    auto result = BoardBuilder{}.max_readers(8).add_entry(5).create();
    std::printf("  结果=%d\n", result);
    return 0;
}
