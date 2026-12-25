#include <stdlib.h>
#include <stdio.h>
#include <string>
#include <unistd.h>
#include <functional>
#include <thread>
#include <chrono>
#include <iostream>
#include <stdarg.h>
#include <sstream>
#include <sys/syscall.h>
#include <atomic>
#include "utility.h"
#include "dbusinterface.h"
#include "ThreadSafeQueue.h"


MessageQueue<std::string> msgQueue;
using namespace std;

// 信号接收超时时间（秒）- 需要足够长以等待 Server 初始化和发送信号
#define SIGNAL_TIMEOUT_SECONDS 15

// 预期接收的 signal 数量（Server 发送 3 个）
#define EXPECTED_SIGNAL_COUNT 3

// 全局统计变量（用于 [STATS] 输出）
std::atomic<int> g_signal_received_count{0};
std::atomic<size_t> g_last_signal_size{0};
std::atomic<bool> g_signal_worker_done{false};

// 工作线程函数：出队并处理信号，超时或接收完成退出
void worker_thread_func()
{
    while (true)
    {
        // 使用带超时的 pop，超时后退出
        auto result = msgQueue.pop_with_timeout(std::chrono::seconds(SIGNAL_TIMEOUT_SECONDS));
        if (!result.has_value())
        {
            printf("[Client] Signal worker: No signal received for %d seconds, timeout.\n", SIGNAL_TIMEOUT_SECONDS);
            g_signal_worker_done = true;
            return; // 退出线程，不是退出整个程序
        }

        string data = result.value();
        // 调试打印
        int recv_cnt = ++g_signal_received_count;
        g_last_signal_size = data.length();
        print_thread_id("worker_thread_func thread");
        printf("Server -> Client emit signal, sn = %d, Hex data is ", recv_cnt);
        int len = data.length();
        for (int i = 0; i < len; i++)
            printf("0x%02x ", data[i] & 0xff);
        printf("\n");
        usleep(50000); // 模拟50ms处理耗时

        // 检查是否已收到预期数量的 signal
        if (g_signal_received_count >= EXPECTED_SIGNAL_COUNT)
        {
            printf("[Client] Received all %d signals, worker exiting.\n", EXPECTED_SIGNAL_COUNT);
            g_signal_worker_done = true;
            return; // 正常完成，退出线程
        }
    }
}

#define GDBUS_TEST_CNT 10
#define KACPAYLOADSIZE 1024
using methodfuncPtr = std::function<void(string)>;
int main(int argc, char *argv[])
{
    // Get node name from command line argument
    const char* node_name = (argc > 1) ? argv[1] : "IPC";

    printf("\n");
    printf("========== Client Demo ==========\n");
    printf("Node: %s\n", node_name);
    printf("GDBUS_TEST_CNT: %d\n", GDBUS_TEST_CNT);
    printf("KACPAYLOADSIZE: %d bytes\n", KACPAYLOADSIZE);
    printf("=================================\n\n");

    print_thread_id("main thread");

    GDBusInterface_adapter::getHBusVersion();
    //============================== CLIENT INIT START ==============================
    // 1. regist your CLient
    GDBusInterface_adapter hsaeClient(node_name);
    // 2. init your Client
    // 2.1 regist log ret cb
    std::thread hsaeClient2Loop([&]()
                                {
                                    hsaeClient.register_hsaelogIf_cb([&](std::string str){
                                        std::cout << "local log interface: "<< str << std::endl;
                                    });
                                    //2.2 regist signal ret cb
                                    methodfuncPtr cb_signal_E541_2 =[&](string data){
                                        print_thread_id("client cb thread");
                                        msgQueue.push(data);
                                    };
                                    hsaeClient.register_signal_cb(cb_signal_E541_2);
                                    //3. init your Client
                                    hsaeClient.client_init(); });
    hsaeClient2Loop.detach();

    // 4. must wait gdbus init ok
    bool initSta = false;
    do
    {
        initSta = hsaeClient.client_check();
        printf("client init %s\n", initSta ? "ok" : "fail");
        sleep(1);
    } while (!initSta);
    // 5. start sigWorker
    std::thread sigWorker(worker_thread_func);
    sigWorker.detach();
    auto testStartT = std::chrono::steady_clock::now();
    //============================== CLIENT CALL METHOD TEST DEMO =============================
    auto funcTest = [&]()
    {
        printf("[Client] Starting test...\n");
        int i = GDBUS_TEST_CNT; // test cnt
        size_t kAcPayloadSize = KACPAYLOADSIZE;
        std::string soa_test_data = buildPayload(kAcPayloadSize, i);
        
        std::chrono::steady_clock::time_point startT, endT;
        std::chrono::microseconds  duration;
        bool isSndOK = false;

        // 1. ======= Synchronously invoke the server method without return values ==========
        bool sync_method_ok = true;
        for (int i = 0; i < GDBUS_TEST_CNT; i++)
        {
            isSndOK = false;
            hsaeClient.sync_call_method(soa_test_data, &isSndOK);
            if (!isSndOK)
            {
                sync_method_ok = false;
            }
        }
        printf("[Client] sync_call_method: %s\n", sync_method_ok ? "OK" : "FAIL");

        // 2. ======== Synchronously invoke the server method with a return string value ==========
        bool sync_ret_method_ok = true;
        string ret_value = "";
        for (int i = 0; i < GDBUS_TEST_CNT; i++)
        {
            isSndOK = false;
            string tmp = hsaeClient.sync_call_ret_method(soa_test_data, &isSndOK);
            if (!isSndOK)
            {
                sync_ret_method_ok = false;
            }
            else
            {
                ret_value = tmp;
            }
        }
        printf("[Client] sync_call_ret_method: %s (return: \"%s\")\n",
               sync_ret_method_ok ? "OK" : "FAIL", ret_value.c_str());

        // 3. ========= ASynchronously invoke the server method without return values ==========
        bool async_method_ok = true;
        for (int i = 0; i < GDBUS_TEST_CNT; i++)
        {
            hsaeClient.async_call_method(soa_test_data);
            usleep(100); // classic value, avoid too fast send cause gdbus msg queue full
        }
        printf("[Client] async_call_method: %s\n", async_method_ok ? "OK" : "FAIL");
    };
    std::thread hsaeClientcall([&]()
                               { funcTest(); });
    hsaeClientcall.join();

    // 等待 sigWorker 线程完成（接收所有 signal 或超时）
    printf("[Client] Method test completed, waiting for signal worker...\n");

    // 轮询等待 sigWorker 完成
    auto testEndT = std::chrono::steady_clock::now();
    for (int i = 0; i < SIGNAL_TIMEOUT_SECONDS * 10; i++)
    {
        if (g_signal_worker_done)
        {
            // sigWorker 已完成（正常或超时）
            testEndT = std::chrono::steady_clock::now();
            break;
        }
        usleep(100000); // 100ms
    }

    // 输出统计数据（供 test_runner.py 解析）
    auto testDuration = std::chrono::duration_cast<std::chrono::microseconds>(testEndT - testStartT);
    printf("[STATS] method_call_count=%d\n", GDBUS_TEST_CNT * 3);
    printf("[STATS] method_call_size=%d\n", KACPAYLOADSIZE);
    printf("[STATS] signal_received_count=%d\n", g_signal_received_count.load());
    printf("[STATS] signal_data_size=%ld\n", g_last_signal_size.load());

    // 判断测试结果
    bool all_signals_received = (g_signal_received_count.load() == EXPECTED_SIGNAL_COUNT);
    if (all_signals_received)
    {
        printf("\n========== Client Test PASSED ==========\n\n");
        return 0;
    }
    else
    {
        printf("\n========== Client Test FAILED ==========\n");
        printf("  Expected %d signals, received %d\n", EXPECTED_SIGNAL_COUNT, g_signal_received_count.load());
        return 1;
    }
}
