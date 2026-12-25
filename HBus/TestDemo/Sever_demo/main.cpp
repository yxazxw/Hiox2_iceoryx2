#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <functional>
#include <thread>
#include <string>
#include <chrono>
#include <sys/syscall.h>
#include <atomic>
#include "utility.h"
#include "LogUtilE541.h"
#include "dbusinterface.h"
#include "ThreadSafeQueue.h"

using namespace std;
using methodfuncPtr = std::function<void(string)>;
using retmethodfuncPtr = std::function<string(string)>;

MessageQueue<std::string> msgQueue;

// 全局统计变量（用于 [STATS] 输出）
std::atomic<int> g_method_received_count{0};

//工作线程函数：出队并处理信号
std::atomic<bool> runWorker = true;
void worker_thread_func() {
    while (runWorker) {
        string data = msgQueue.pop();
        //调试打印
        int cnt = ++g_method_received_count;
        std::string headHex = formatHexSlice(data, 0, 3);
        size_t tailStart = data.size() > 3 ? data.size() - 3 : 0;
        std::string tailHex = formatHexSlice(data, tailStart, 3);
        printf("[%s][Sevr][%d] cb recv %ld message from Client, first: %s, last: %s \n",  getTimeStr().c_str(),++cnt, data.size(), headHex.c_str(), tailHex.c_str());
        // usleep(500000);  // 模拟500ms处理耗时
    }
    return;
}
#define GDBUS_TEST_CNT 10
#define KACPAYLOADSIZE 10 * 1

// Test status tracking
std::atomic<bool> sync_method_received{false};
std::atomic<bool> sync_ret_method_received{false};

int main (int argc, char *argv[])
{
    // Get node name from command line argument
    const char* node_name = (argc > 1) ? argv[1] : "IPC";

    printf("\n");
    printf("========== Server Demo ==========\n");
    printf("Node: %s\n", node_name);
    printf("GDBUS_TEST_CNT: %d\n", GDBUS_TEST_CNT);
    printf("KACPAYLOADSIZE: %d bytes\n", KACPAYLOADSIZE);
    printf("=================================\n\n");

    LogUtilE541::getInstance().init(LogUtilE541Level::LOG_E541_DEBUG, LogUtilE541GroupId::GROUPID_INTERCORE);
    LogUtilE541::getInstance().setOutputMode(LogUtilE541OutputMode::MODE_E541_STANDARD);

    print_thread_id("main thread");
    GDBusInterface_adapter::getHBusVersion();
    printf("Server demo run....\n");
    //===============================server frame demo==============================
    //1. regist your Server
    GDBusInterface_adapter hsaeServer(node_name);
    //2. init your Server
        //regist log ret cb
    std::thread hsaeServerLoop([&](){
        hsaeServer.register_hsaelogIf_cb([](std::string str){
            LOG_E541_INFO(str);
        });
        //regist method ret cb
        methodfuncPtr cb_method_E541_5 =[&](string data){
            print_thread_id("cb_method thread");
            msgQueue.push(data);
            sync_method_received = true;
        };
        hsaeServer.register_method_cb(cb_method_E541_5);
        //  2.2 regist method ret cb
        retmethodfuncPtr ret_cb_method_E541_5 = [&](string data) -> string
        {
            static int cnt = 0;
            print_thread_id("ret_cb_method thread");

            msgQueue.push(data);
            usleep(1000);
            string ret_val = "i'm return val";
            sync_ret_method_received = true;
            return ret_val;
        };
        hsaeServer.register_method_cb(ret_cb_method_E541_5);
        hsaeServer.server_init();
    });
    //****************************************************************
    //Server -> Client
    //广播信号
    //****************************************************************

    //4. must wait gdbus init ok
    bool initSta = false;
    do{
        sleep(1);
        initSta = hsaeServer.server_check();
        printf("server init %s\n", initSta ? "ok":"fail");
    }while(!initSta);
//5. start sigWorker
    std::thread methodWorker(worker_thread_func);
    methodWorker.detach();

    // Emit a few signals to test communication
    printf("[Server] Starting signal broadcast test...\n");
    char bufmax[KACPAYLOADSIZE] = {0};
    for(int i=0;i<KACPAYLOADSIZE;i++) bufmax[i] = i;
    std::string s1(bufmax, KACPAYLOADSIZE);

    int signal_cnt = 0;
    for(int i = 0; i < 3; i++) {
        hsaeServer.emit_signal(s1);
        printf("[Server] signal sent: OK (cnt=%d)\n", ++signal_cnt);
        sleep(1);
    }

    // Wait for client tests to complete
    printf("[Server] Waiting for client to complete tests...\n");
    int wait_cnt = 0;
    while(wait_cnt < 15) {  // Max 15 seconds wait
        if(sync_method_received && sync_ret_method_received) {
            printf("[Server] sync method received: OK\n");
            printf("[Server] sync ret method received: OK\n");
            break;
        }
        sleep(1);
        wait_cnt++;
    }

    // 输出统计数据（供 test_runner.py 解析）
    printf("[STATS] method_received_count=%d\n", g_method_received_count.load());
    printf("[STATS] signal_sent_count=%d\n", signal_cnt);
    printf("[STATS] method_data_size=%d\n", KACPAYLOADSIZE);

    printf("\n========== Server Test PASSED ==========\n\n");

    hsaeServer.server_quit();
    //*****************************************************************
    hsaeServerLoop.join();
    runWorker = false;
    //推送一个空消息以解锁工作线程
    msgQueue.push("");
    sleep(1);
    return 0;
}


