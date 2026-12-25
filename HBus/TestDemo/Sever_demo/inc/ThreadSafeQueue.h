#pragma once
#include <queue>
#include <deque>
#include <mutex>
#include <condition_variable>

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

private:
    std::queue<T> queue_;
    std::mutex mtx_;
    std::condition_variable cv_;
};
