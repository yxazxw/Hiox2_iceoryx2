#pragma once
#include <queue>
#include <deque>
#include <mutex>
#include <condition_variable>
#include <chrono>
#include <optional>

/* MessageQueue */
template <typename T>
class MessageQueue
{
public:
    void push(const T &message)
    {
        std::lock_guard<std::mutex> lock(mtx_);
        queue_.push(message);
        cv_.notify_one(); // 通知消费者
    }

    T pop()
    {
        std::unique_lock<std::mutex> lock(mtx_);
        cv_.wait(lock, [this]
                 { return !queue_.empty(); }); // 等待消息
        T message = queue_.front();
        queue_.pop();
        return message;
    }

    // 带超时的 pop 方法，返回 std::optional<T>
    // 如果超时返回 std::nullopt
    template <typename Rep, typename Period>
    std::optional<T> pop_with_timeout(const std::chrono::duration<Rep, Period>& timeout)
    {
        std::unique_lock<std::mutex> lock(mtx_);
        if (cv_.wait_for(lock, timeout, [this] { return !queue_.empty(); }))
        {
            T message = queue_.front();
            queue_.pop();
            return message;
        }
        return std::nullopt; // 超时
    }

private:
    std::queue<T> queue_;
    std::mutex mtx_;
    std::condition_variable cv_;
};
