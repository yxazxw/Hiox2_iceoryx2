#ifndef THREADPOOL_HPP
#define THREADPOOL_HPP

#include <iostream>
#include <vector>
#include <queue>
#include <thread>
#include <mutex>
#include <condition_variable>
#include <functional>
#include <future>
#include <atomic>
#include <stdexcept>

class ThreadPool
{
public:
    ThreadPool(size_t numThreads, size_t maxQueueSize = 1000)
        : stop(false), maxQueueSize(maxQueueSize),idleThreads(numThreads)
    {
        for (size_t i = 0; i < numThreads; ++i)
        {
            workers.emplace_back(
                        [this]()
            {
                while (true) {
                    std::function<void()> task;
                    {
                        std::unique_lock<std::mutex> lock(this->queueMutex);
                        this->condition.wait(lock, [this] { 
                            return this->stop || !this->tasks.empty(); 
                        });
                        if (this->stop && this->tasks.empty()) {
                            return;
                        }
                        task = std::move(this->tasks.front());
                        this->tasks.pop();
                    }
                    try {
                        idleThreads--;
                        task();
                        idleThreads++;
                    } catch (const std::exception& e) {
                        std::cerr << "Exception in thread pool task: " << e.what() << std::endl;
                    } catch (...) {
                        std::cerr << "Unknown exception in thread pool task" << std::endl;
                    }
                } });
        }
    }

    ~ThreadPool()
    {
        {
            std::unique_lock<std::mutex> lock(queueMutex);
            stop = true;
        }
        condition.notify_all();
        for (std::thread &worker : workers)
        {
            std::cout << "Waiting for worker thread to join..." << std::endl;
//            worker.detach();
            if(worker.joinable())
                worker.join(); // 等待任务结束， 前提：线程一定会执行完
        }
    }

    // 获取空闲线程数量
    size_t idleCount() const
    {
        return idleThreads;
    }

    template <class F, class... Args>
    auto enqueue(F &&f, Args &&...args)
        -> std::future<decltype(f(args...))>
    {
        using return_type = decltype(f(args...));

        auto task = std::make_shared<std::packaged_task<return_type()>>(
            std::bind(std::forward<F>(f), std::forward<Args>(args)...));

        std::future<return_type> res = task->get_future();
        {
            std::unique_lock<std::mutex> lock(queueMutex);
            if (stop)
            {
                throw std::runtime_error("enqueue on stopped ThreadPool");
            }
            if (tasks.size() >= maxQueueSize)
            {
                throw std::runtime_error("Task queue is full");
            }
            tasks.emplace([task]()
                          { (*task)(); });
        }
        condition.notify_one();
        return res;
    }

private:
    std::vector<std::thread> workers;
    std::queue<std::function<void()>> tasks;
    std::mutex queueMutex;
    std::condition_variable condition;
    std::atomic<bool> stop;
    size_t maxQueueSize;
    std::atomic<size_t> idleThreads;
};

// class Subject {
// private:

// public:
//     Subject() : pool(4, 1000) {} // 创建包含4个线程的线程池，最大队列大小为1000

//     void notify(const std::string &message) {
//         for (auto &observer : observers) {
//             try {
//                 pool.enqueue([&observer, message] {
//                     std::get<1>(observer)->update(message);
//                 });
//             } catch (const std::exception& e) {
//                 std::cerr << "Failed to enqueue task: " << e.what() << std::endl;
//                 // 这里可以添加一些错误处理逻辑
//             }
//         }
//     }

//     // ... 其他方法保持不变
// };
#endif // THREADPOOL_HPP
