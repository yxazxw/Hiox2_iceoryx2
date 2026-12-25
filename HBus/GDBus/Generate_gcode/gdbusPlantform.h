#ifndef GDBUSINTERFACEPLANTFORM
#define GDBUSINTERFACEPLANTFORM

#include <string>
#include <iostream>
#include <memory>
#include <unordered_map>
#include <functional>
#include <mutex>
#include <atomic>
#include <cstdio>
#include <cstdarg>
#include <stdarg.h>
#include <sstream>
#include <sys/syscall.h>
#ifdef __cplusplus
extern "C" {
#endif
#include "HSAEGDBus-generated.h"
#include "HSAEGDBus-generated-autocore.h"
#include "HSAEGDBus-generated-telematics.h"
#include "HSAEGDBus-generated-intercore.h"
#include "HSAEGDBus-generated-hsm.h"
#include "HSAEGDBus-generated-lte.h"
#include "HSAEGDBus-generated-gnss.h"
#include "HSAEGDBus-generated-update.h"
#include "HSAEGDBus-generated-wifi.h"
#include "HSAEGDBus-generated-engineerserver.h"
#include "HSAEGDBus-generated-dataservice.h"
#include "HSAEGDBus-generated-doipservice.h"
#include "HSAEGDBus-generated-logservice.h"
#include "HSAEGDBus-generated-autotest.h"
#include "HSAEGDBus-generated-otaservice.h"
#include "HSAEGDBus-generated-gb32960.h"
#include "HSAEGDBus-generated-ADTransfer.h"
#include "HSAEGDBus-generated-Power.h"
#include "HSAEGDBus-generated-IPC.h"
#include "HSAEGDBus-generated-Diag.h"
#include "HSAEGDBus-generated-Hsbmcctl.h"
#include "HSAEGDBus-generated-Camera.h"
#ifdef __cplusplus
}
#endif

#if !GLIB_CHECK_VERSION(2,44,0)
#error "HBUS need GLib version 2.44 or higher is required"
#endif

/*接口版本
    1.07->107 屏蔽async_call的接口
    1.08->108 增加Client的连接状态
    2.00->200 lib形式初版
    2.10->210 代码中设置环境变量
    2.11->211 新增配合py命令调试接口
    2.12->212 add GB32960 node
    3.00->300 增加最低 GLib 版本检查;同一个节点服务端和客户端dbus event loop分离; init阻塞当前线程,减少用户函数调用; 优化客户端连接检测方法
    3.01->301 date:05/11/2025, Fix the issue with the client_check () function, which may crash when running on an old version of glib2.0
    3.02->302 date:30/12/2025, Fix ret_method_sync_call() function memory leak.
    3.03->303 date:04/01/2026, Fix thread safety issue in hslogPrint_cb registration.
    3.04->304 date:30/01/2026, Refactor the GDBus interface node implementation to use CRTP pattern for better code reuse and maintainability.

 * How to add node:
 * 1. 增加新的node需要修改的点,复制autocore的接口到notepad++，作为修改的base
 *    修改gen框架内new、gen框架内new的返回值、gen的注册回调、gen的finish和complete函数
 * 2. 增加gen的node头文件
 * 3. 修改GDBusInterface_adapter
*/
#ifndef GDBUS_TEST
#define GDBUS_TEST 0
#endif
#define MY_MACRO_GDBUS_VERSION 304          //version
#define GDBUS_PRINT_BUFF_SIZE 2048          //max print buff size
#define MY_MACRO_LOCAL_PRINT_SYS_LOG    0   //log use project syslog config print
#define MY_MACRO_LOCAL_PRINT_PURE_LOG   1   //log use local standrad print
#define MY_MACRO_LOCAL_PRINT_NO_LOG     2   //log no print
#ifndef MY_MACRO_LOCAL_PRINT
#define MY_MACRO_LOCAL_PRINT MY_MACRO_LOCAL_PRINT_SYS_LOG
#endif
#define HS_LOG_GDBUS(fmt, ...)  AbstractGDBusInterface::sysPrint(fmt, ##__VA_ARGS__)

using namespace std;
namespace hsaegdbusinterfacev1_1 {
class Dbuslogger {
public:
    Dbuslogger(const std::string& funcName)
        : funcName_(funcName) {
#if MY_MACRO_LOCAL_PRINT==MY_MACRO_LOCAL_PRINT_PURE_LOG
//            std::cout << "ENTER function: " << funcName_ << std::endl;
#endif
    }

    ~Dbuslogger() {
#if MY_MACRO_LOCAL_PRINT==MY_MACRO_LOCAL_PRINT_PURE_LOG
//            std::cout << "EXIT function: " << funcName_ << std::endl;
#endif
    }
private:
    std::string funcName_;
};

class AbstractGDBusInterface {
public:
    virtual ~AbstractGDBusInterface() = default;
    virtual void gdbus_basic_value_init(GBusType, string, string)=0;
    virtual void server_init()=0;
    virtual void server_loop()=0;
    virtual bool server_check()=0;
    virtual void server_quit()=0;

    virtual void client_init()=0;
    virtual void client_loop()=0;
    virtual bool client_check()=0;
    virtual void client_quit()=0;

    virtual string ret_method_sync_call(const string arg_in, bool* isSucc) = 0;
    virtual void method_sync_call(const string arg_in, bool* isSucc) = 0;
    virtual void method_async_call(const string arg_in) = 0;
    virtual void emit_signal(const string arg_out) = 0;

    template <typename... Args>
    static void sysPrint(const char* format, const Args &...args)
    {
        char buf[1024]={0};
        int written = std::snprintf(buf,sizeof(buf),format, args...); // 使用 printf 处理变参
        if(written>0)
        {
#if MY_MACRO_LOCAL_PRINT==MY_MACRO_LOCAL_PRINT_SYS_LOG
            std::lock_guard<std::mutex> lock(hslog_mutex);
            if(hslogPrint_cb == nullptr)
                g_print("WTF, you forget regist your LOG Print interface!!! log: %s\n", buf);
            else
                hslogPrint_cb(std::string(buf, written));
#elif MY_MACRO_LOCAL_PRINT==MY_MACRO_LOCAL_PRINT_PURE_LOG
            g_print("%s\n", buf);
#endif
        }
    }

    //print current Tid
    void printTid(string name)
    {
        pid_t tid = static_cast<pid_t>(syscall(SYS_gettid));
        std::ostringstream oss;
        oss <<"Current thread ID (TID): "<< "[" << name << "] " << "std::thread::id: " << tid;
#if MY_MACRO_LOCAL_PRINT==MY_MACRO_LOCAL_PRINT_SYS_LOG
        HS_LOG_GDBUS("%s", oss.str().c_str());
#elif MY_MACRO_LOCAL_PRINT==MY_MACRO_LOCAL_PRINT_PURE_LOG
        g_error("%s\n", oss.str().c_str());
#endif
    }

    //reg client signal cb
    virtual void register_signal_cb(function<void(string)> cb) final
    {
        usrSignal_cb = cb;
    }

    //reg server method cb
    virtual void register_method_cb(function<void(string)> cb) final
    {
        usrMethod_cb = cb;
    }

    //reg ret server method cb
    virtual void register_method_cb(function<string(string)> cb) final
    {
        usr_ret_Method_cb = cb;
    }

    //reg server ret method cb
    virtual void register_ret_method_cb(function<string(string)> cb) final
    {
        usr_ret_Method_cb = cb;
    }

    //reg system log Interface
    void register_hsaelogIf_cb(function<void(string)> cb)
    {
        std::lock_guard<std::mutex> lock(hslog_mutex);
        hslogPrint_cb = cb;
    }
    
    //callback
    static inline std::mutex hslog_mutex;
    static inline function<void(string)> hslogPrint_cb = nullptr;
    function<void(string)> usrMethod_cb = nullptr;
    function<string(string)> usr_ret_Method_cb = nullptr;
    function<void(string)> usrSignal_cb = nullptr;
};

static GVariant* str2Gvariant(const std::string& src)
{
    GVariant *array_data;

    if (src.empty()) {
        // 创建空数组 (ay)
        array_data = g_variant_new_array(G_VARIANT_TYPE_BYTE, NULL, 0);
    } else {
        // 创建字节数组 (ay)
        array_data = g_variant_new_fixed_array(
            G_VARIANT_TYPE_BYTE, 
            src.data(), 
            src.size(), 
            1
        );
    }

    // 注意这里：加上 '@' 符号
    // "(ay)"  -> 后面接 GVariantBuilder*
    // "(@ay)" -> 后面接 GVariant*
    return g_variant_new("(@ay)", array_data);
}

static string gvariant2str(GVariant* gvariant)
{
    GVariant *ay_part;
    const guint8 *data;
    gsize n_elements;

    // 1. 获取元组中的 ay 部分
    // "ay" 这种基础类型在 GVariant 中是连续存储的
    g_variant_get(gvariant, "(@ay)", &ay_part);

    // 2. 直接获取底层连续内存指针
    // 这种方法不涉及循环，是 O(1) 的指针获取和 O(N) 的一次性内存拷贝
    data = (const guint8 *)g_variant_get_fixed_array(ay_part, &n_elements, sizeof(guint8));

    // 3. 构造字符串
    string result;
    if (data != nullptr && n_elements > 0) {
        result.assign((const char*)data, n_elements);
    }

    // 4. 释放临时的 ay_part 引用
    g_variant_unref(ay_part);

    return result;
}

static std::string gvariant2str_test(GVariant *gvariant)
{
    std::vector<uint8_t> vec;
    if (!g_variant_is_of_type(gvariant, G_VARIANT_TYPE("((ay))"))) {
#if MY_MACRO_LOCAL_PRINT==MY_MACRO_LOCAL_PRINT_SYS_LOG
        HS_LOG_GDBUS("error: GVariant type error, expect ((ay))");
        HS_LOG_GDBUS("\n1 GVariant type: %s\n", g_variant_get_type_string(gvariant));
#elif MY_MACRO_LOCAL_PRINT==MY_MACRO_LOCAL_PRINT_PURE_LOG
        g_error("error: GVariant type error, expect ((ay))");
        g_print("\n1 GVariant type: %s\n", g_variant_get_type_string(gvariant));
#endif
        return "";
    }
    GVariant *lvl1 = g_variant_get_child_value(gvariant, 0);
    GVariant *lvl2 = g_variant_get_child_value(lvl1, 0);
    gsize n_bytes = 0;
    const guchar *data = (const guchar *)g_variant_get_fixed_array(
        lvl2,
        &n_bytes,
        sizeof(guchar)
    );
    for (gsize i = 0; i < n_bytes; i++) {
        vec.emplace_back(data[i]);
    }
    char pbuff[100+GDBUS_PRINT_BUFF_SIZE*2]={0};
    int hasWritten=0;
    hasWritten = snprintf(pbuff+hasWritten, sizeof(pbuff)-hasWritten, "GDBus recv %lu bytes, raw Hex: \n", n_bytes);

    int print_size = n_bytes;
    if(n_bytes > GDBUS_PRINT_BUFF_SIZE)
    {
        print_size = GDBUS_PRINT_BUFF_SIZE;
#if MY_MACRO_LOCAL_PRINT==MY_MACRO_LOCAL_PRINT_SYS_LOG
        HS_LOG_GDBUS("n_bytes %ld over %d, just print %d\n", n_bytes, GDBUS_PRINT_BUFF_SIZE, GDBUS_PRINT_BUFF_SIZE);
#elif MY_MACRO_LOCAL_PRINT==MY_MACRO_LOCAL_PRINT_PURE_LOG
        g_print("n_bytes %ld, over %d, just print %d\n", n_bytes, GDBUS_PRINT_BUFF_SIZE, GDBUS_PRINT_BUFF_SIZE);
#endif
    }
    for(int i=0; i<print_size; i++)
        hasWritten += snprintf(pbuff+hasWritten, sizeof(pbuff)-hasWritten, "%02x ", vec[i]);
#if MY_MACRO_LOCAL_PRINT==MY_MACRO_LOCAL_PRINT_SYS_LOG
        HS_LOG_GDBUS("%s\n",pbuff);
#elif MY_MACRO_LOCAL_PRINT==MY_MACRO_LOCAL_PRINT_PURE_LOG
        g_print("%s\n\n", pbuff);
#endif
    g_variant_unref(lvl1);
    g_variant_unref(lvl2);
    return std::string(vec.begin(), vec.end());
}

// ============================================================================
// GDBus 节点模板基类
// 使用 CRTP (Curiously Recurring Template Pattern) 模式
// ============================================================================

template<typename SkeletonType, typename ProxyType, typename Derived>
class GDBusInterfaceNodeBase : public AbstractGDBusInterface {
public:
    // 析构函数 - 通用资源清理
    ~GDBusInterfaceNodeBase() override {
        Dbuslogger logger(__func__);
        if (Derived::interface) {
            g_object_unref(Derived::interface);
            Derived::interface = nullptr;
        }
        if (Derived::dbus_proxy) {
            g_object_unref(Derived::dbus_proxy);
            Derived::dbus_proxy = nullptr;
        }
        if (Derived::loop) {
            g_main_loop_unref(Derived::loop);
            Derived::loop = nullptr;
        }
        if (Derived::c_loop) {
            g_main_loop_unref(Derived::c_loop);
            Derived::c_loop = nullptr;
        }
        if (Derived::Connection) {
            g_object_unref(Derived::Connection);
            Derived::Connection = nullptr;
        }
        if (Derived::ClientConn) {
            g_object_unref(Derived::ClientConn);
            Derived::ClientConn = nullptr;
        }
        if (Derived::ctx) {
            g_main_context_unref(Derived::ctx);
            Derived::ctx = nullptr;
        }
    }

    // 初始化基本配置值
    void gdbus_basic_value_init(GBusType type, string bus_name, string obj_path) override {
#if MY_MACRO_LOCAL_PRINT==MY_MACRO_LOCAL_PRINT_SYS_LOG
        HS_LOG_GDBUS("GDBus_BusName = %s, GDBus_ObjectPath = %s\n", bus_name.c_str(), obj_path.c_str());
#elif MY_MACRO_LOCAL_PRINT==MY_MACRO_LOCAL_PRINT_PURE_LOG
        g_print("GDBus_BusName = %s, GDBus_ObjectPath = %s\n", bus_name.c_str(), obj_path.c_str());
#endif
        Derived::GDBus_BusType = type;
        Derived::GDBus_BusName = bus_name;
        Derived::GDBus_ObjectPath = obj_path;
    }

    // ============================= server ===============================
    void server_init() override {
        Dbuslogger logger(__func__);
#if MY_MACRO_LOCAL_PRINT==MY_MACRO_LOCAL_PRINT_SYS_LOG
        HS_LOG_GDBUS("DBus server_init start.");
#elif MY_MACRO_LOCAL_PRINT==MY_MACRO_LOCAL_PRINT_PURE_LOG
        g_print("DBus server_init start.\n");
#endif
#if !GLIB_CHECK_VERSION(2, 35, 0)
        g_type_init(); //初始化 GObject类型系统
#endif
        GError *error = nullptr;

        /* 1. 创建 main loop（默认 context） */
        if (!Derived::loop) {
            Derived::ctx = g_main_context_new();
            Derived::loop = g_main_loop_new(Derived::ctx, FALSE);
            g_main_context_push_thread_default(Derived::ctx);
        }

        /* 2. 获取 DBus connection（同步，绑定默认 context） */
        while (!Derived::Connection) {
            error = nullptr;
            Derived::Connection = g_bus_get_sync(Derived::GDBus_BusType, nullptr, &error);

            if (Derived::Connection) {
#if MY_MACRO_LOCAL_PRINT == MY_MACRO_LOCAL_PRINT_SYS_LOG
                HS_LOG_GDBUS("DBus Daemon connected successfully.");
#elif MY_MACRO_LOCAL_PRINT==MY_MACRO_LOCAL_PRINT_PURE_LOG
                g_print("DBus Daemon connected successfully.\n");
#endif
                break;
            }

#if MY_MACRO_LOCAL_PRINT == MY_MACRO_LOCAL_PRINT_SYS_LOG
            HS_LOG_GDBUS("DBus connect failed: %s. Retrying...",
                         error ? error->message : "unknown");
#elif MY_MACRO_LOCAL_PRINT==MY_MACRO_LOCAL_PRINT_PURE_LOG
            g_print("DBus connect failed: %s. Retrying...",
                         error ? error->message : "unknown\n");
#endif
            if (error)
                g_error_free(error);

            sleep(3);
        }

        /* 3. 使用已有 connection 申请 Bus Name（关键点） */
        g_bus_own_name_on_connection(
            Derived::Connection,
            Derived::GDBus_BusName.c_str(),
            G_BUS_NAME_OWNER_FLAGS_NONE,
            on_bus_acquired_static,
            on_name_lost_cb_static,
            nullptr,
            nullptr);

#if MY_MACRO_LOCAL_PRINT == MY_MACRO_LOCAL_PRINT_SYS_LOG
        HS_LOG_GDBUS("Waiting for interface export...");
#elif MY_MACRO_LOCAL_PRINT==MY_MACRO_LOCAL_PRINT_PURE_LOG
        g_print("Waiting for interface export...\n");
#endif

        /* 4. 等待 on_bus_acquired 完成对象导出 */
        while (!Derived::isServerInit) {
            g_main_context_iteration(Derived::ctx, TRUE);
            usleep(200000);
        }
#if MY_MACRO_LOCAL_PRINT == MY_MACRO_LOCAL_PRINT_SYS_LOG
        HS_LOG_GDBUS("DBus server initialized.");
#elif MY_MACRO_LOCAL_PRINT==MY_MACRO_LOCAL_PRINT_PURE_LOG
        g_print("DBus server initialized.\n");
#endif
        /* 5. 启动 server_loop 完成服务端初始化 */
        server_loop();
        g_main_context_pop_thread_default(Derived::ctx);
    }

    void server_loop() override {
        Dbuslogger logger(__func__);
        if (Derived::loop != nullptr) {
#if MY_MACRO_LOCAL_PRINT==MY_MACRO_LOCAL_PRINT_SYS_LOG
            HS_LOG_GDBUS("register dbus loop.");
#elif MY_MACRO_LOCAL_PRINT==MY_MACRO_LOCAL_PRINT_PURE_LOG
            g_print("register dbus loop.\n");
#endif
            printTid("server_loop");
            g_main_loop_run(Derived::loop);
        } else {
#if MY_MACRO_LOCAL_PRINT==MY_MACRO_LOCAL_PRINT_SYS_LOG
            HS_LOG_GDBUS("Invalid GDBUS Loop pointer!");
#elif MY_MACRO_LOCAL_PRINT==MY_MACRO_LOCAL_PRINT_PURE_LOG
            g_print("Invalid GDBUS Loop pointer!\n");
#endif
        }
        // sleep(2);
    }

    bool server_check() override {
#if MY_MACRO_LOCAL_PRINT==MY_MACRO_LOCAL_PRINT_SYS_LOG
        HS_LOG_GDBUS("Server Owner Name: %s", Derived::GDBus_BusName.c_str());
#elif MY_MACRO_LOCAL_PRINT==MY_MACRO_LOCAL_PRINT_PURE_LOG
        g_print("Server Owner Name: %s \n", Derived::GDBus_BusName.c_str());
#endif
        return Derived::isServerInit;
    }

    void server_quit() override {
        Dbuslogger logger(__func__);
        if (Derived::loop)
            g_main_loop_quit(Derived::loop);
    }

    // ============================= client ===============================
    void client_init() override {
        Dbuslogger logger(__func__);
#if !GLIB_CHECK_VERSION(2, 35, 0)
        g_type_init();
#endif
        /** create main loop, but do not start it. */
        if (Derived::c_loop == nullptr) {
            Derived::c_loop = g_main_loop_new(NULL, FALSE);
            GError *pConnError = NULL;

            while (!Derived::ClientConn) {
                pConnError = NULL;
                Derived::ClientConn = g_bus_get_sync(Derived::GDBus_BusType, NULL, &pConnError);
                if (Derived::ClientConn) {
#if MY_MACRO_LOCAL_PRINT == MY_MACRO_LOCAL_PRINT_SYS_LOG
                    HS_LOG_GDBUS("Client_init DBus Daemon connected successfully.");
#elif MY_MACRO_LOCAL_PRINT == MY_MACRO_LOCAL_PRINT_PURE_LOG
                    g_print("Client_init DBus Daemon connected successfully.\n");
#endif
                    break;
                }
#if MY_MACRO_LOCAL_PRINT == MY_MACRO_LOCAL_PRINT_SYS_LOG
                HS_LOG_GDBUS("Client_init DBus connect failed: %s. Retrying...",
                             pConnError ? pConnError->message : "unknown");
#elif MY_MACRO_LOCAL_PRINT == MY_MACRO_LOCAL_PRINT_PURE_LOG
                g_print("Client_init DBus connect failed: %s. Retrying...",
                             pConnError ? pConnError->message : "unknown");
#endif
                if (pConnError)
                    g_error_free(pConnError);

                sleep(3);
            }
            // 调用派生类的 proxy_new_for_bus 函数
            Derived::proxy_new_for_bus(Derived::GDBus_BusType,
                                      G_DBUS_PROXY_FLAGS_NONE,
                                      Derived::GDBus_BusName.c_str(),
                                      Derived::GDBus_ObjectPath.c_str(),
                                      NULL,
                                      (GAsyncReadyCallback)dbus_proxy_connect_cb_static,
                                      NULL);
        }
        client_loop();
    }

    void client_loop() override {
        Dbuslogger logger(__func__);
        if (Derived::c_loop != NULL) {
#if MY_MACRO_LOCAL_PRINT==MY_MACRO_LOCAL_PRINT_SYS_LOG
            HS_LOG_GDBUS("register Client dbus loop.");
#elif MY_MACRO_LOCAL_PRINT==MY_MACRO_LOCAL_PRINT_PURE_LOG
            g_print("register Client dbus loop.\n");
#endif
            printTid("client_loop");
            g_main_loop_run(Derived::c_loop);
        } else {
#if MY_MACRO_LOCAL_PRINT==MY_MACRO_LOCAL_PRINT_SYS_LOG
            HS_LOG_GDBUS("Invalid GDBUS Loop pointer!");
#elif MY_MACRO_LOCAL_PRINT==MY_MACRO_LOCAL_PRINT_PURE_LOG
            g_print("Invalid GDBUS Loop pointer!\n");
#endif
        }
        // sleep(2);
    }
    // return true; 代表已经连上了对应的目标服务端，而不仅仅是连上 D-Bus 守护进程总线
    bool client_check() override {
        g_autoptr(GError) error = nullptr;
        g_autofree gchar *owner = nullptr;
        g_autoptr(GVariant) result = nullptr;

        if (Derived::dbus_proxy == NULL) {
#if MY_MACRO_LOCAL_PRINT==MY_MACRO_LOCAL_PRINT_SYS_LOG
            HS_LOG_GDBUS("dbus_proxy not init Completed !");
#elif MY_MACRO_LOCAL_PRINT==MY_MACRO_LOCAL_PRINT_PURE_LOG
            g_error("dbus_proxy not init Completed !");
#endif
            return false;
        }
        /* 1. 拿到连接，直接向总线守护进程发问 */
        GDBusConnection *conn = g_dbus_proxy_get_connection((GDBusProxy*)Derived::dbus_proxy);
        if (conn == nullptr) {
#if MY_MACRO_LOCAL_PRINT==MY_MACRO_LOCAL_PRINT_SYS_LOG
            HS_LOG_GDBUS("client_check conn is null !");
#elif MY_MACRO_LOCAL_PRINT==MY_MACRO_LOCAL_PRINT_PURE_LOG
            g_error("client_check conn is null !");
#endif
            return false;
        }
        result = g_dbus_connection_call_sync(
                    conn,
                    "org.freedesktop.DBus",
                    "/org/freedesktop/DBus",
                    "org.freedesktop.DBus",
                    "GetNameOwner",
                    g_variant_new("(s)", g_dbus_proxy_get_name((GDBusProxy*)Derived::dbus_proxy)),
                    G_VARIANT_TYPE("(s)"),
                    G_DBUS_CALL_FLAGS_NONE,
                    -1, nullptr, &error);

        if (result) {
            g_variant_get(result, "(s)", &owner);
            return true;
        }

        if (g_error_matches(error, G_DBUS_ERROR, G_DBUS_ERROR_NAME_HAS_NO_OWNER))
            return false;

        g_warning("GetNameOwner 失败: %s", error->message);
        return false;
    }

    void client_quit() override {
        Dbuslogger logger(__func__);
        if (Derived::c_loop)
            g_main_loop_quit(Derived::c_loop);
    }

    // ============================= method calls ===============================
    string ret_method_sync_call(const string arg_in, bool *isSucc) override {
        Dbuslogger logger(__func__);
        if (Derived::dbus_proxy == NULL) {
#if MY_MACRO_LOCAL_PRINT == MY_MACRO_LOCAL_PRINT_SYS_LOG
            HS_LOG_GDBUS("ERROR: dbus_proxy is NULL. Please call client_init() first!");
#elif MY_MACRO_LOCAL_PRINT == MY_MACRO_LOCAL_PRINT_PURE_LOG
            g_print("ERROR: dbus_proxy is NULL. Please call client_init() first!\n");
#endif
            if (isSucc != NULL)
                *isSucc = false;
            return string();
        }
        GError *error = NULL;
        GVariant *gout = str2Gvariant(arg_in);
        GVariant *gin = NULL;
        string str_in;
        if (isSucc != NULL)
            *isSucc = Derived::call_method_ret_sync(Derived::dbus_proxy, gout, &gin, NULL, &error);
        else
            Derived::call_method_ret_sync(Derived::dbus_proxy, gout, &gin, NULL, &error);        
        if (error) {
#if MY_MACRO_LOCAL_PRINT == MY_MACRO_LOCAL_PRINT_SYS_LOG
            HS_LOG_GDBUS("failed SYNC call ret_tboxmethod: %s", error->message);
#elif MY_MACRO_LOCAL_PRINT == MY_MACRO_LOCAL_PRINT_PURE_LOG
            g_print("failed SYNC call ret_tboxmethod: %s", error->message);
#endif
            g_error_free(error);
        } else {
            ++Derived::m_total_call_Succeed_Cnt;
#if MY_MACRO_LOCAL_PRINT == MY_MACRO_LOCAL_PRINT_SYS_LOG
            HS_LOG_GDBUS("succeed to SYNC call ret_tboxmethod !\n");
#elif MY_MACRO_LOCAL_PRINT == MY_MACRO_LOCAL_PRINT_PURE_LOG
            g_print("succeed to SYNC call ret_tboxmethod !\n");
#endif
            str_in = gvariant2str(gin);
        }
        if (gin != NULL) {
            g_variant_unref(gin);
        }
        return str_in;
    }

    void method_sync_call(const string arg_in, bool *isSucc) override {
        Dbuslogger logger(__func__);
        if (Derived::dbus_proxy == NULL) {
#if MY_MACRO_LOCAL_PRINT == MY_MACRO_LOCAL_PRINT_SYS_LOG
            HS_LOG_GDBUS("ERROR: dbus_proxy is NULL. Please call client_init() first!");
#elif MY_MACRO_LOCAL_PRINT == MY_MACRO_LOCAL_PRINT_PURE_LOG
            g_print("ERROR: dbus_proxy is NULL. Please call client_init() first!\n");
#endif
            if (isSucc != NULL)
                *isSucc = false;
            return;
        }
        GError *error = NULL;
        GVariant *variant_t = str2Gvariant(arg_in);
        if (isSucc != NULL)
            *isSucc = Derived::call_method_sync(Derived::dbus_proxy, variant_t, NULL, &error);
        else
            Derived::call_method_sync(Derived::dbus_proxy, variant_t, NULL, &error);
        if (error) {
#if MY_MACRO_LOCAL_PRINT == MY_MACRO_LOCAL_PRINT_SYS_LOG
            HS_LOG_GDBUS("failed SYNC call tboxmethod: %s", error->message);
#elif MY_MACRO_LOCAL_PRINT == MY_MACRO_LOCAL_PRINT_PURE_LOG
            g_print("failed SYNC call tboxmethod: %s", error->message);
#endif
            g_error_free(error);
        } else {
            ++Derived::m_total_call_Succeed_Cnt;
#if MY_MACRO_LOCAL_PRINT == MY_MACRO_LOCAL_PRINT_SYS_LOG
            HS_LOG_GDBUS("succeed to SYNC call tboxmethod !\n");
#elif MY_MACRO_LOCAL_PRINT == MY_MACRO_LOCAL_PRINT_PURE_LOG
            g_print("succeed to SYNC call tboxmethod !\n");
#endif
        }
    }

    void method_async_call(const string arg_in) override {
        Dbuslogger logger(__func__);
        if (Derived::dbus_proxy == NULL) {
#if MY_MACRO_LOCAL_PRINT == MY_MACRO_LOCAL_PRINT_SYS_LOG
            HS_LOG_GDBUS("ERROR: dbus_proxy is NULL. Please call client_init() first!");
#elif MY_MACRO_LOCAL_PRINT == MY_MACRO_LOCAL_PRINT_PURE_LOG
            g_print("ERROR: dbus_proxy is NULL. Please call client_init() first!\n");
#endif
            return;
        }
        GVariant *variant_t = str2Gvariant(arg_in);
        Derived::call_method_async(Derived::dbus_proxy,
                                   variant_t,
                                   NULL,
                                   (GAsyncReadyCallback)async_method_done_static,
                                   NULL);
    }

    void emit_signal(const string arg_out) override {
        Dbuslogger logger(__func__);
        GVariant* variant_t = str2Gvariant(arg_out);
        Derived::emit_signal_func(Derived::interface, variant_t);
    }

protected:
    // ===== 静态成员变量 (每个模板实例化独立，避免派生类重复定义) =====
    // 计数器
    static inline std::atomic<uint> m_total_call_Succeed_Cnt{0};
    static inline std::atomic<uint> m_async_call_cnt{0};
    static inline std::atomic<uint> m_sync_call_cnt{0};
    static inline std::atomic<uint> m_ret_sync_call_cnt{0};

    // 状态标志
    static inline bool isServerInit = false;

    // D-Bus 配置 (每个节点独立)
    static inline GBusType GDBus_BusType = G_BUS_TYPE_SESSION;
    static inline std::string GDBus_BusName;
    static inline std::string GDBus_ObjectPath;

    // D-Bus 对象指针 (每个节点独立)
    static inline GMainLoop *loop = nullptr;
    static inline GMainLoop *c_loop = nullptr;
    static inline SkeletonType *interface = NULL;
    static inline ProxyType *dbus_proxy = NULL;
    static inline GDBusConnection *Connection;
    static inline GDBusConnection *ClientConn;
    static inline GMainContext *ctx = NULL;

    // 单例相关
    static inline std::once_flag once;
    static inline Derived* ins;

    // 静态回调函数包装器 - 总线获取回调
    static void on_bus_acquired_static(GDBusConnection *connection,
                                       const gchar *name,
                                       gpointer user_data) {
        GError *pError = nullptr;

        if (Derived::interface == NULL)
            Derived::interface = Derived::skeleton_new();

        g_signal_connect(Derived::interface,
                        "handle-tboxmethod",
                        G_CALLBACK(on_method_static),
                        user_data);

        g_signal_connect(Derived::interface,
                        "handle-tboxmethod-ret",
                        G_CALLBACK(on_ret_method_static),
                        user_data);

        g_dbus_interface_skeleton_export(G_DBUS_INTERFACE_SKELETON(Derived::interface),
                                         connection,
                                         Derived::GDBus_ObjectPath.c_str(),
                                         &pError);

        if (pError != nullptr) {
#if MY_MACRO_LOCAL_PRINT == MY_MACRO_LOCAL_PRINT_SYS_LOG
            HS_LOG_GDBUS("Failed to export object. Reason:%s", pError->message);
#elif MY_MACRO_LOCAL_PRINT == MY_MACRO_LOCAL_PRINT_PURE_LOG
            g_print("Failed to export object. Reason:%s\n", pError->message);
#endif
            g_error_free(pError);
            g_main_loop_quit(Derived::loop);
        } else {
#if MY_MACRO_LOCAL_PRINT == MY_MACRO_LOCAL_PRINT_SYS_LOG
            HS_LOG_GDBUS("success to export object.");
#elif MY_MACRO_LOCAL_PRINT == MY_MACRO_LOCAL_PRINT_PURE_LOG
            g_print("success to export object.\n");
#endif
            Derived::isServerInit = true;
        }
    }

    // 静态回调函数包装器 - 名称丢失回调
    static void on_name_lost_cb_static(GDBusConnection *connection, const gchar *bus_name, gpointer user_data) {
        if (connection == nullptr) {
#if MY_MACRO_LOCAL_PRINT==MY_MACRO_LOCAL_PRINT_SYS_LOG
            HS_LOG_GDBUS("DBUS name_lost_cb call, Error: Failed to connect to dbus.");
#elif MY_MACRO_LOCAL_PRINT==MY_MACRO_LOCAL_PRINT_PURE_LOG
            g_print("DBUS name_lost_cb call, Error: Failed to connect to dbus.\n");
#endif
        } else {
#if MY_MACRO_LOCAL_PRINT==MY_MACRO_LOCAL_PRINT_SYS_LOG
            HS_LOG_GDBUS("DBUS name_lost_cb call, Error: Failed to obtain to dbus name.");
#elif MY_MACRO_LOCAL_PRINT==MY_MACRO_LOCAL_PRINT_PURE_LOG
            g_print("DBUS name_lost_cb call, Error: Failed to obtain to dbus name.\n");
#endif
        }
        if (Derived::loop)
            g_main_loop_quit(Derived::loop);
        Derived::isServerInit = false;
    }

    // 静态回调函数包装器 - 处理无返回值方法调用
    static gboolean on_method_static(SkeletonType *interface,
                                     GDBusMethodInvocation *invocation,
                                     GVariant *arg_in) {
        Derived::getIns()->usrMethod_cb(gvariant2str(g_variant_ref(arg_in)));
        Derived::complete_method(interface, invocation);
        g_variant_unref(arg_in);
        return TRUE;
    }

    // 静态回调函数包装器 - 处理有返回值方法调用
    static gboolean on_ret_method_static(SkeletonType *interface,
                                         GDBusMethodInvocation *invocation,
                                         GVariant *arg_in) {
        string str = Derived::getIns()->usr_ret_Method_cb(gvariant2str(g_variant_ref(arg_in)));
        g_variant_unref(arg_in);
        GVariant* gtmp = str2Gvariant(str);
        Derived::complete_method_ret(interface, invocation, gtmp);
        return TRUE;
    }

    // 静态回调函数包装器 - proxy连接回调
    static void dbus_proxy_connect_cb_static(GObject *source_object,
                                             GAsyncResult *res,
                                             gpointer user_data) {
        GError *error = NULL;
        do {
            Derived::dbus_proxy = Derived::proxy_new_for_bus_finish(res, &error);
            if (error) {
#if MY_MACRO_LOCAL_PRINT==MY_MACRO_LOCAL_PRINT_SYS_LOG
                HS_LOG_GDBUS("dbus_proxy_connect_cb failed: %s", error->message);
#elif MY_MACRO_LOCAL_PRINT==MY_MACRO_LOCAL_PRINT_PURE_LOG
                g_warning("dbus_proxy_connect_cb failed: %s", error->message);
#endif
                g_error_free(error);
                Derived::dbus_proxy = NULL;
                sleep(1);
            } else {
                g_debug("dbus_proxy_connect_cb succeeded");
#if !defined(GDBUS_TEST) || (GDBUS_TEST == 0)
                g_signal_connect(Derived::dbus_proxy,
                                Derived::signal_name(),
                                G_CALLBACK(on_signal_static),
                                NULL);
#else
                g_dbus_connection_signal_subscribe(
                            Derived::ClientConn,
                            NULL,
                            Derived::GDBus_BusName.c_str(),
                            "TBOXSig",
                            Derived::GDBus_ObjectPath.c_str(),
                            NULL,
                            G_DBUS_SIGNAL_FLAGS_NONE,
                            GDBusSignalCallback(on_signal_conn_static),
                            NULL, NULL);
#endif
            }
        } while (Derived::dbus_proxy == NULL);
    }

    // 静态回调函数包装器 - 信号处理
    static void on_signal_static(ProxyType *proxy,
                                 GVariant *arg_arg,
                                 gpointer user_data) {
        Derived::getIns()->usrSignal_cb(gvariant2str(g_variant_ref(arg_arg)));
        g_variant_unref(arg_arg);
    }

    // 静态回调函数包装器 - 信号处理（连接方式）
    static void on_signal_conn_static(GDBusConnection *connection,
                                      const gchar *sender_name,
                                      const gchar *object_path,
                                      const gchar *interface_name,
                                      const gchar *signal_name,
                                      GVariant *parameters,
                                      gpointer user_data) {
        g_print("\nsender: %s, objectPath: %s, ifName: %s, signal_name:%s\n",
                sender_name, object_path, interface_name, signal_name);
        Derived::getIns()->usrSignal_cb(gvariant2str_test(g_variant_ref(parameters)));
        g_variant_unref(parameters);
    }

    // 静态回调函数包装器 - 异步调用完成
    static void async_method_done_static(GObject *source_object,
                                         GAsyncResult *res,
                                         gpointer user_data) {
        gboolean result = FALSE;
        GError *error = NULL;
        result = Derived::call_method_finish(Derived::dbus_proxy, res, &error);
        if (result == FALSE) {
#if MY_MACRO_LOCAL_PRINT==MY_MACRO_LOCAL_PRINT_SYS_LOG
            HS_LOG_GDBUS("ASYNC call tboxMethod failed: %s\n", error->message);
#elif MY_MACRO_LOCAL_PRINT==MY_MACRO_LOCAL_PRINT_PURE_LOG
            g_warning("ASYNC call tboxMethod failed: %s\n", error->message);
#endif
            g_error_free(error);
        } else {
            ++Derived::m_total_call_Succeed_Cnt;
#if MY_MACRO_LOCAL_PRINT==MY_MACRO_LOCAL_PRINT_SYS_LOG
            HS_LOG_GDBUS("succeed to ASYNC call tboxMethod !\n");
#elif MY_MACRO_LOCAL_PRINT==MY_MACRO_LOCAL_PRINT_PURE_LOG
            g_print("succeed to ASYNC call tboxMethod !\n");
#endif
        }
    }
};

//yxtest interface
class GDBusInterface_hsaetest : public GDBusInterfaceNodeBase<HSAETest, HSAETest, GDBusInterface_hsaetest> {
public:
    using SkeletonType = HSAETest;
    using ProxyType = HSAETest;

    // ===== 构造函数和析构函数 =====
    
    GDBusInterface_hsaetest() {
        Dbuslogger logger(__func__);
        if (interface == NULL)
            interface = skeleton_new();
    }

    // ===== 单例获取 =====
    static GDBusInterface_hsaetest* getIns() {
        std::call_once(once, []() {
            ins = new GDBusInterface_hsaetest();
        });
        return ins;
    }

    // ===== 获取接口 =====
    SkeletonType* getInterface() {
        return interface;
    }

    // ===== GLib 函数包装器 (模板基类需要) =====
    static SkeletonType* skeleton_new() {
        return hsaetest_skeleton_new();
    }

    static void complete_method(SkeletonType *interface, GDBusMethodInvocation *invocation) {
        hsaetest_complete_tboxmethod(interface, invocation);
    }

    static void complete_method_ret(SkeletonType *interface, GDBusMethodInvocation *invocation, GVariant *ret) {
        hsaetest_complete_tboxmethod_ret(interface, invocation, ret);
    }

    static void emit_signal_func(SkeletonType *interface, GVariant *arg_arg) {
        hsaetest_emit_tboxsig(interface, arg_arg);
    }

    static void proxy_new_for_bus(GBusType bus_type, GDBusProxyFlags flags,
                                  const gchar *name, const gchar *object_path,
                                  GCancellable *cancellable, GAsyncReadyCallback callback,
                                  gpointer user_data) {
        hsaetest_proxy_new_for_bus(bus_type, flags, name, object_path,
                                    cancellable, callback, user_data);
    }

    static ProxyType* proxy_new_for_bus_finish(GAsyncResult *res, GError **error) {
        return hsaetest_proxy_new_for_bus_finish(res, error);
    }

    static gboolean call_method_sync(ProxyType *proxy, GVariant *arg_in,
                                     GCancellable *cancellable, GError **error) {
        return hsaetest_call_tboxmethod_sync(proxy, arg_in, cancellable, error);
    }

    static gboolean call_method_ret_sync(ProxyType *proxy, GVariant *arg_in,
                                         GVariant **out_ret, GCancellable *cancellable, GError **error) {
        return hsaetest_call_tboxmethod_ret_sync(proxy, arg_in, out_ret, cancellable, error);
    }

    static void call_method_async(ProxyType *proxy, GVariant *arg_in,
                                  GCancellable *cancellable, GAsyncReadyCallback callback,
                                  gpointer user_data) {
        hsaetest_call_tboxmethod(proxy, arg_in, cancellable, callback, user_data);
    }

    static gboolean call_method_finish(ProxyType *proxy, GAsyncResult *res, GError **error) {
        return hsaetest_call_tboxmethod_finish(proxy, res, error);
    }

    static const char* signal_name() {
        return "tboxsig";
    }

    friend class GDBusInterfaceNodeBase<HSAETest, HSAETest, GDBusInterface_hsaetest>;
};

//autocore interface
class GDBusInterface_Autocore : public GDBusInterfaceNodeBase<OrgGtkHSAEAUTOCORE, OrgGtkHSAEAUTOCORE, GDBusInterface_Autocore>{
public:
    using SkeletonType = OrgGtkHSAEAUTOCORE;
    using ProxyType = OrgGtkHSAEAUTOCORE;

    // ===== 构造函数和析构函数 =====
    
    GDBusInterface_Autocore() {
        Dbuslogger logger(__func__);
        if (interface == NULL)
            interface = skeleton_new();
    }

    // ===== 单例获取 =====
    static GDBusInterface_Autocore* getIns() {
        std::call_once(once, []() {
            ins = new GDBusInterface_Autocore();
        });
        return ins;
    }

    // ===== 获取接口 =====
    SkeletonType* getInterface() {
        return interface;
    }

    // ===== GLib 函数包装器 (模板基类需要) =====
    // 创建 skeleton
    static SkeletonType* skeleton_new() {
        return org_gtk_hsaeautocore_skeleton_new();
    }

    // 完成无返回值方法调用
    static void complete_method(SkeletonType *interface, GDBusMethodInvocation *invocation) {
        org_gtk_hsaeautocore_complete_tboxmethod(interface, invocation);
    }

    // 完成有返回值方法调用
    static void complete_method_ret(SkeletonType *interface, GDBusMethodInvocation *invocation, GVariant *ret) {
        org_gtk_hsaeautocore_complete_tboxmethod_ret(interface, invocation, ret);
    }

    // 发射信号
    static void emit_signal_func(SkeletonType *interface, GVariant *arg_arg) {
        org_gtk_hsaeautocore_emit_tboxsig(interface, arg_arg);
    }

    // 创建 proxy (异步)
    static void proxy_new_for_bus(GBusType bus_type,
                                  GDBusProxyFlags flags,
                                  const gchar *name,
                                  const gchar *object_path,
                                  GCancellable *cancellable,
                                  GAsyncReadyCallback callback,
                                  gpointer user_data) {
        org_gtk_hsaeautocore_proxy_new_for_bus(bus_type, flags, name, object_path,
                                               cancellable, callback, user_data);
    }

    // 完成 proxy 创建
    static ProxyType* proxy_new_for_bus_finish(GAsyncResult *res, GError **error) {
        return org_gtk_hsaeautocore_proxy_new_for_bus_finish(res, error);
    }

    // 同步调用无返回值方法
    static gboolean call_method_sync(ProxyType *proxy, GVariant *arg_in,
                                     GCancellable *cancellable, GError **error) {
        return org_gtk_hsaeautocore_call_tboxmethod_sync(proxy, arg_in, cancellable, error);
    }

    // 同步调用有返回值方法
    static gboolean call_method_ret_sync(ProxyType *proxy, GVariant *arg_in,
                                         GVariant **out_ret, GCancellable *cancellable, GError **error) {
        return org_gtk_hsaeautocore_call_tboxmethod_ret_sync(proxy, arg_in, out_ret, cancellable, error);
    }

    // 异步调用无返回值方法
    static void call_method_async(ProxyType *proxy, GVariant *arg_in,
                                  GCancellable *cancellable, GAsyncReadyCallback callback,
                                  gpointer user_data) {
        org_gtk_hsaeautocore_call_tboxmethod(proxy, arg_in, cancellable, callback, user_data);
    }

    // 完成异步调用
    static gboolean call_method_finish(ProxyType *proxy, GAsyncResult *res, GError **error) {
        return org_gtk_hsaeautocore_call_tboxmethod_finish(proxy, res, error);
    }

    // 信号名称
    static const char* signal_name() {
        return "tboxsig";
    }

    // 声明友元给模板基类访问
    friend class GDBusInterfaceNodeBase<OrgGtkHSAEAUTOCORE, OrgGtkHSAEAUTOCORE, GDBusInterface_Autocore>;
};

//telematics interface
class GDBusInterface_TELEMATICS : public GDBusInterfaceNodeBase<OrgGtkHSAETELEMATICS, OrgGtkHSAETELEMATICS, GDBusInterface_TELEMATICS>{
public:
    using SkeletonType = OrgGtkHSAETELEMATICS;
    using ProxyType = OrgGtkHSAETELEMATICS;

    // ===== 构造函数和析构函数 =====
    
    GDBusInterface_TELEMATICS() {
        Dbuslogger logger(__func__);
        if (interface == NULL)
            interface = skeleton_new();
    }

    // ===== 单例获取 =====
    static GDBusInterface_TELEMATICS* getIns() {
        std::call_once(once, []() {
            ins = new GDBusInterface_TELEMATICS();
        });
        return ins;
    }

    // ===== 获取接口 =====
    SkeletonType* getInterface() {
        return interface;
    }

    // ===== GLib 函数包装器 (模板基类需要) =====
    // 创建 skeleton
    static SkeletonType* skeleton_new() {
        return org_gtk_hsaetelematics_skeleton_new();
    }

    // 完成无返回值方法调用
    static void complete_method(SkeletonType *interface, GDBusMethodInvocation *invocation) {
        org_gtk_hsaetelematics_complete_tboxmethod(interface, invocation);
    }

    // 完成有返回值方法调用
    static void complete_method_ret(SkeletonType *interface, GDBusMethodInvocation *invocation, GVariant *ret) {
        org_gtk_hsaetelematics_complete_tboxmethod_ret(interface, invocation, ret);
    }

    // 发射信号
    static void emit_signal_func(SkeletonType *interface, GVariant *arg_arg) {
        org_gtk_hsaetelematics_emit_tboxsig(interface, arg_arg);
    }

    // 创建 proxy (异步)
    static void proxy_new_for_bus(GBusType bus_type,
                                  GDBusProxyFlags flags,
                                  const gchar *name,
                                  const gchar *object_path,
                                  GCancellable *cancellable,
                                  GAsyncReadyCallback callback,
                                  gpointer user_data) {
        org_gtk_hsaetelematics_proxy_new_for_bus(bus_type, flags, name, object_path,
                                               cancellable, callback, user_data);
    }

    // 完成 proxy 创建
    static ProxyType* proxy_new_for_bus_finish(GAsyncResult *res, GError **error) {
        return org_gtk_hsaetelematics_proxy_new_for_bus_finish(res, error);
    }

    // 同步调用无返回值方法
    static gboolean call_method_sync(ProxyType *proxy, GVariant *arg_in,
                                     GCancellable *cancellable, GError **error) {
        return org_gtk_hsaetelematics_call_tboxmethod_sync(proxy, arg_in, cancellable, error);
    }

    // 同步调用有返回值方法
    static gboolean call_method_ret_sync(ProxyType *proxy, GVariant *arg_in,
                                         GVariant **out_ret, GCancellable *cancellable, GError **error) {
        return org_gtk_hsaetelematics_call_tboxmethod_ret_sync(proxy, arg_in, out_ret, cancellable, error);
    }

    // 异步调用无返回值方法
    static void call_method_async(ProxyType *proxy, GVariant *arg_in,
                                  GCancellable *cancellable, GAsyncReadyCallback callback,
                                  gpointer user_data) {
        org_gtk_hsaetelematics_call_tboxmethod(proxy, arg_in, cancellable, callback, user_data);
    }

    // 完成异步调用
    static gboolean call_method_finish(ProxyType *proxy, GAsyncResult *res, GError **error) {
        return org_gtk_hsaetelematics_call_tboxmethod_finish(proxy, res, error);
    }

    // 信号名称
    static const char* signal_name() {
        return "tboxsig";
    }

    // 声明友元给模板基类访问
    friend class GDBusInterfaceNodeBase<OrgGtkHSAETELEMATICS, OrgGtkHSAETELEMATICS, GDBusInterface_TELEMATICS>;
};

//intercore interface
class GDBusInterface_Intercore : public GDBusInterfaceNodeBase<OrgGtkHSAEINTERCORE, OrgGtkHSAEINTERCORE, GDBusInterface_Intercore> {
public:
    // ===== 类型定义 (用于简化代码) =====
    using SkeletonType = OrgGtkHSAEINTERCORE;
    using ProxyType = OrgGtkHSAEINTERCORE;

    // ===== 构造函数和析构函数 =====
    // 注意：静态成员变量已移至模板基类 GDBusInterfaceNodeBase，每个节点有独立副本
    GDBusInterface_Intercore() {
        Dbuslogger logger(__func__);
        if (interface == NULL)
            interface = skeleton_new();
    }

    // ===== 单例获取 =====
    static GDBusInterface_Intercore* getIns() {
        std::call_once(once, []() {
            ins = new GDBusInterface_Intercore();
        });
        return ins;
    }

    // ===== 获取接口 =====
    SkeletonType* getInterface() {
        return interface;
    }

    // ===== GLib 函数包装器 (模板基类需要) =====
    // 创建 skeleton
    static SkeletonType* skeleton_new() {
        return org_gtk_hsaeintercore_skeleton_new();
    }

    // 完成无返回值方法调用
    static void complete_method(SkeletonType *interface, GDBusMethodInvocation *invocation) {
        org_gtk_hsaeintercore_complete_tboxmethod(interface, invocation);
    }

    // 完成有返回值方法调用
    static void complete_method_ret(SkeletonType *interface, GDBusMethodInvocation *invocation, GVariant *ret) {
        org_gtk_hsaeintercore_complete_tboxmethod_ret(interface, invocation, ret);
    }

    // 发射信号
    static void emit_signal_func(SkeletonType *interface, GVariant *arg_arg) {
        org_gtk_hsaeintercore_emit_tboxsig(interface, arg_arg);
    }

    // 创建 proxy (异步)
    static void proxy_new_for_bus(GBusType bus_type,
                                  GDBusProxyFlags flags,
                                  const gchar *name,
                                  const gchar *object_path,
                                  GCancellable *cancellable,
                                  GAsyncReadyCallback callback,
                                  gpointer user_data) {
        org_gtk_hsaeintercore_proxy_new_for_bus(bus_type, flags, name, object_path,
                                               cancellable, callback, user_data);
    }

    // 完成 proxy 创建
    static ProxyType* proxy_new_for_bus_finish(GAsyncResult *res, GError **error) {
        return org_gtk_hsaeintercore_proxy_new_for_bus_finish(res, error);
    }

    // 同步调用无返回值方法
    static gboolean call_method_sync(ProxyType *proxy, GVariant *arg_in,
                                     GCancellable *cancellable, GError **error) {
        return org_gtk_hsaeintercore_call_tboxmethod_sync(proxy, arg_in, cancellable, error);
    }

    // 同步调用有返回值方法
    static gboolean call_method_ret_sync(ProxyType *proxy, GVariant *arg_in,
                                         GVariant **out_ret, GCancellable *cancellable, GError **error) {
        return org_gtk_hsaeintercore_call_tboxmethod_ret_sync(proxy, arg_in, out_ret, cancellable, error);
    }

    // 异步调用无返回值方法
    static void call_method_async(ProxyType *proxy, GVariant *arg_in,
                                  GCancellable *cancellable, GAsyncReadyCallback callback,
                                  gpointer user_data) {
        org_gtk_hsaeintercore_call_tboxmethod(proxy, arg_in, cancellable, callback, user_data);
    }

    // 完成异步调用
    static gboolean call_method_finish(ProxyType *proxy, GAsyncResult *res, GError **error) {
        return org_gtk_hsaeintercore_call_tboxmethod_finish(proxy, res, error);
    }

    // 信号名称
    static const char* signal_name() {
        return "tboxsig";
    }

    // 声明友元给模板基类访问
    friend class GDBusInterfaceNodeBase<OrgGtkHSAEINTERCORE, OrgGtkHSAEINTERCORE, GDBusInterface_Intercore>;
};

//HSM interface
class GDBusInterface_HSM : public GDBusInterfaceNodeBase<OrgGtkHSAEHSM, OrgGtkHSAEHSM, GDBusInterface_HSM>{
public:
    using SkeletonType = OrgGtkHSAEHSM;
    using ProxyType = OrgGtkHSAEHSM;

	// ===== 构造函数和析构函数 =====
    
    GDBusInterface_HSM() {
        Dbuslogger logger(__func__);
        if (interface == NULL)
            interface = skeleton_new();
    }
	
	// ===== 单例获取 =====
    static GDBusInterface_HSM* getIns() {
        std::call_once(once, []() {
            ins = new GDBusInterface_HSM();
        });
        return ins;
    }
	
    // ===== 获取接口 =====
    SkeletonType* getInterface() {
        return interface;
    }

    // ===== GLib 函数包装器 (模板基类需要) =====
    // 创建 skeleton
    static SkeletonType* skeleton_new() {
        return org_gtk_hsaehsm_skeleton_new();
    }
	
	// 完成无返回值方法调用
    static void complete_method(SkeletonType *interface, GDBusMethodInvocation *invocation) {
        org_gtk_hsaehsm_complete_tboxmethod(interface, invocation);
    }
	
	// 完成有返回值方法调用
    static void complete_method_ret(SkeletonType *interface, GDBusMethodInvocation *invocation, GVariant *ret) {
        org_gtk_hsaehsm_complete_tboxmethod_ret(interface, invocation, ret);
    }
	
	// 发射信号
    static void emit_signal_func(SkeletonType *interface, GVariant *arg_arg) {
        org_gtk_hsaehsm_emit_tboxsig(interface, arg_arg);
    }
	
    // 创建 proxy (异步)
    static void proxy_new_for_bus(GBusType bus_type,
                                  GDBusProxyFlags flags,
                                  const gchar *name,
                                  const gchar *object_path,
                                  GCancellable *cancellable,
                                  GAsyncReadyCallback callback,
                                  gpointer user_data) {
        org_gtk_hsaehsm_proxy_new_for_bus(bus_type, flags, name, object_path,
                                               cancellable, callback, user_data);
    }
	
	// 完成 proxy 创建
    static ProxyType* proxy_new_for_bus_finish(GAsyncResult *res, GError **error) {
        return org_gtk_hsaehsm_proxy_new_for_bus_finish(res, error);
    }

    // 同步调用无返回值方法
    static gboolean call_method_sync(ProxyType *proxy, GVariant *arg_in,
                                     GCancellable *cancellable, GError **error) {
        return org_gtk_hsaehsm_call_tboxmethod_sync(proxy, arg_in, cancellable, error);
    }

	// 同步调用有返回值方法
    static gboolean call_method_ret_sync(ProxyType *proxy, GVariant *arg_in,
                                         GVariant **out_ret, GCancellable *cancellable, GError **error) {
        return org_gtk_hsaehsm_call_tboxmethod_ret_sync(proxy, arg_in, out_ret, cancellable, error);
    }

    // 异步调用无返回值方法
    static void call_method_async(ProxyType *proxy, GVariant *arg_in,
                                  GCancellable *cancellable, GAsyncReadyCallback callback,
                                  gpointer user_data) {
        org_gtk_hsaehsm_call_tboxmethod(proxy, arg_in, cancellable, callback, user_data);
    }

	// 完成异步调用
    static gboolean call_method_finish(ProxyType *proxy, GAsyncResult *res, GError **error) {
        return org_gtk_hsaehsm_call_tboxmethod_finish(proxy, res, error);
    }

    // 信号名称
    static const char* signal_name() {
        return "tboxsig";
    }

    // 声明友元给模板基类访问
    friend class GDBusInterfaceNodeBase<OrgGtkHSAEHSM, OrgGtkHSAEHSM, GDBusInterface_HSM>;
};

//4G-LTE interface
class GDBusInterface_LTE : public GDBusInterfaceNodeBase<OrgGtkHSAELTE, OrgGtkHSAELTE, GDBusInterface_LTE> {
public:
    using SkeletonType = OrgGtkHSAELTE;
    using ProxyType = OrgGtkHSAELTE;

    // ===== 构造函数和析构函数 =====
    
    GDBusInterface_LTE() {
        Dbuslogger logger(__func__);
        if (interface == NULL)
            interface = skeleton_new();
    }

    // ===== 单例获取 =====
    static GDBusInterface_LTE* getIns() {
        std::call_once(once, []() {
            ins = new GDBusInterface_LTE();
        });
        return ins;
    }

    // ===== 获取接口 =====
    SkeletonType* getInterface() {
        return interface;
    }

    // ===== GLib 函数包装器 (模板基类需要) =====
    // 创建 skeleton
    static SkeletonType* skeleton_new() {
        return org_gtk_hsaelte_skeleton_new();
    }

    // 完成无返回值方法调用
    static void complete_method(SkeletonType *interface, GDBusMethodInvocation *invocation) {
        org_gtk_hsaelte_complete_tboxmethod(interface, invocation);
    }

    // 完成有返回值方法调用
    static void complete_method_ret(SkeletonType *interface, GDBusMethodInvocation *invocation, GVariant *ret) {
        org_gtk_hsaelte_complete_tboxmethod_ret(interface, invocation, ret);
    }

    // 发射信号
    static void emit_signal_func(SkeletonType *interface, GVariant *arg_arg) {
        org_gtk_hsaelte_emit_tboxsig(interface, arg_arg);
    }

    // 创建 proxy (异步)
    static void proxy_new_for_bus(GBusType bus_type,
                                  GDBusProxyFlags flags,
                                  const gchar *name,
                                  const gchar *object_path,
                                  GCancellable *cancellable,
                                  GAsyncReadyCallback callback,
                                  gpointer user_data) {
        org_gtk_hsaelte_proxy_new_for_bus(bus_type, flags, name, object_path,
                                               cancellable, callback, user_data);
    }

    // 完成 proxy 创建
    static ProxyType* proxy_new_for_bus_finish(GAsyncResult *res, GError **error) {
        return org_gtk_hsaelte_proxy_new_for_bus_finish(res, error);
    }

    // 同步调用无返回值方法
    static gboolean call_method_sync(ProxyType *proxy, GVariant *arg_in,
                                     GCancellable *cancellable, GError **error) {
        return org_gtk_hsaelte_call_tboxmethod_sync(proxy, arg_in, cancellable, error);
    }

    // 同步调用有返回值方法
    static gboolean call_method_ret_sync(ProxyType *proxy, GVariant *arg_in,
                                         GVariant **out_ret, GCancellable *cancellable, GError **error) {
        return org_gtk_hsaelte_call_tboxmethod_ret_sync(proxy, arg_in, out_ret, cancellable, error);
    }

    // 异步调用无返回值方法
    static void call_method_async(ProxyType *proxy, GVariant *arg_in,
                                  GCancellable *cancellable, GAsyncReadyCallback callback,
                                  gpointer user_data) {
        org_gtk_hsaelte_call_tboxmethod(proxy, arg_in, cancellable, callback, user_data);
    }

    // 完成异步调用
    static gboolean call_method_finish(ProxyType *proxy, GAsyncResult *res, GError **error) {
        return org_gtk_hsaelte_call_tboxmethod_finish(proxy, res, error);
    }

    // 信号名称
    static const char* signal_name() {
        return "tboxsig";
    }

    // 声明友元给模板基类访问
    friend class GDBusInterfaceNodeBase<OrgGtkHSAELTE, OrgGtkHSAELTE, GDBusInterface_LTE>;
};

//GNSS interface
class GDBusInterface_GNSS : public GDBusInterfaceNodeBase<OrgGtkHSAEGNSS, OrgGtkHSAEGNSS, GDBusInterface_GNSS> {
public:
    using SkeletonType = OrgGtkHSAEGNSS;
    using ProxyType = OrgGtkHSAEGNSS;

    // ===== 构造函数和析构函数 =====
    
    GDBusInterface_GNSS() {
        Dbuslogger logger(__func__);
        if (interface == NULL)
            interface = skeleton_new();
    }

    // ===== 单例获取 =====
    static GDBusInterface_GNSS* getIns() {
        std::call_once(once, []() {
            ins = new GDBusInterface_GNSS();
        });
        return ins;
    }

    // ===== 获取接口 =====
    SkeletonType* getInterface() {
        return interface;
    }

    // ===== GLib 函数包装器 (模板基类需要) =====
    // 创建 skeleton
    static SkeletonType* skeleton_new() {
        return org_gtk_hsaegnss_skeleton_new();
    }

    // 完成无返回值方法调用
    static void complete_method(SkeletonType *interface, GDBusMethodInvocation *invocation) {
        org_gtk_hsaegnss_complete_tboxmethod(interface, invocation);
    }

    // 完成有返回值方法调用
    static void complete_method_ret(SkeletonType *interface, GDBusMethodInvocation *invocation, GVariant *ret) {
        org_gtk_hsaegnss_complete_tboxmethod_ret(interface, invocation, ret);
    }

    // 发射信号
    static void emit_signal_func(SkeletonType *interface, GVariant *arg_arg) {
        org_gtk_hsaegnss_emit_tboxsig(interface, arg_arg);
    }

    // 创建 proxy (异步)
    static void proxy_new_for_bus(GBusType bus_type,
                                  GDBusProxyFlags flags,
                                  const gchar *name,
                                  const gchar *object_path,
                                  GCancellable *cancellable,
                                  GAsyncReadyCallback callback,
                                  gpointer user_data) {
        org_gtk_hsaegnss_proxy_new_for_bus(bus_type, flags, name, object_path,
                                               cancellable, callback, user_data);
    }

    // 完成 proxy 创建
    static ProxyType* proxy_new_for_bus_finish(GAsyncResult *res, GError **error) {
        return org_gtk_hsaegnss_proxy_new_for_bus_finish(res, error);
    }

    // 同步调用无返回值方法
    static gboolean call_method_sync(ProxyType *proxy, GVariant *arg_in,
                                     GCancellable *cancellable, GError **error) {
        return org_gtk_hsaegnss_call_tboxmethod_sync(proxy, arg_in, cancellable, error);
    }

    // 同步调用有返回值方法
    static gboolean call_method_ret_sync(ProxyType *proxy, GVariant *arg_in,
                                         GVariant **out_ret, GCancellable *cancellable, GError **error) {
        return org_gtk_hsaegnss_call_tboxmethod_ret_sync(proxy, arg_in, out_ret, cancellable, error);
    }

    // 异步调用无返回值方法
    static void call_method_async(ProxyType *proxy, GVariant *arg_in,
                                  GCancellable *cancellable, GAsyncReadyCallback callback,
                                  gpointer user_data) {
        org_gtk_hsaegnss_call_tboxmethod(proxy, arg_in, cancellable, callback, user_data);
    }

    // 完成异步调用
    static gboolean call_method_finish(ProxyType *proxy, GAsyncResult *res, GError **error) {
        return org_gtk_hsaegnss_call_tboxmethod_finish(proxy, res, error);
    }

    // 信号名称
    static const char* signal_name() {
        return "tboxsig";
    }

    // 声明友元给模板基类访问
    friend class GDBusInterfaceNodeBase<OrgGtkHSAEGNSS, OrgGtkHSAEGNSS, GDBusInterface_GNSS>;
};

//UPDATE interface
class GDBusInterface_UPDATE : public GDBusInterfaceNodeBase<OrgGtkHSAEUPDATE, OrgGtkHSAEUPDATE, GDBusInterface_UPDATE> {
public:
    using SkeletonType = OrgGtkHSAEUPDATE;
    using ProxyType = OrgGtkHSAEUPDATE;

    // ===== 构造函数和析构函数 =====
    
    GDBusInterface_UPDATE() {
        Dbuslogger logger(__func__);
        if (interface == NULL)
            interface = skeleton_new();
    }

    // ===== 单例获取 =====
    static GDBusInterface_UPDATE* getIns() {
        std::call_once(once, []() {
            ins = new GDBusInterface_UPDATE();
        });
        return ins;
    }

    // ===== 获取接口 =====
    SkeletonType* getInterface() {
        return interface;
    }

    // ===== GLib 函数包装器 (模板基类需要) =====
    // 创建 skeleton
    static SkeletonType* skeleton_new() {
        return org_gtk_hsaeupdate_skeleton_new();
    }

    // 完成无返回值方法调用
    static void complete_method(SkeletonType *interface, GDBusMethodInvocation *invocation) {
        org_gtk_hsaeupdate_complete_tboxmethod(interface, invocation);
    }

    // 完成有返回值方法调用
    static void complete_method_ret(SkeletonType *interface, GDBusMethodInvocation *invocation, GVariant *ret) {
        org_gtk_hsaeupdate_complete_tboxmethod_ret(interface, invocation, ret);
    }

    // 发射信号
    static void emit_signal_func(SkeletonType *interface, GVariant *arg_arg) {
        org_gtk_hsaeupdate_emit_tboxsig(interface, arg_arg);
    }

    // 创建 proxy (异步)
    static void proxy_new_for_bus(GBusType bus_type,
                                  GDBusProxyFlags flags,
                                  const gchar *name,
                                  const gchar *object_path,
                                  GCancellable *cancellable,
                                  GAsyncReadyCallback callback,
                                  gpointer user_data) {
        org_gtk_hsaeupdate_proxy_new_for_bus(bus_type, flags, name, object_path,
                                               cancellable, callback, user_data);
    }

    // 完成 proxy 创建
    static ProxyType* proxy_new_for_bus_finish(GAsyncResult *res, GError **error) {
        return org_gtk_hsaeupdate_proxy_new_for_bus_finish(res, error);
    }

    // 同步调用无返回值方法
    static gboolean call_method_sync(ProxyType *proxy, GVariant *arg_in,
                                     GCancellable *cancellable, GError **error) {
        return org_gtk_hsaeupdate_call_tboxmethod_sync(proxy, arg_in, cancellable, error);
    }

    // 同步调用有返回值方法
    static gboolean call_method_ret_sync(ProxyType *proxy, GVariant *arg_in,
                                         GVariant **out_ret, GCancellable *cancellable, GError **error) {
        return org_gtk_hsaeupdate_call_tboxmethod_ret_sync(proxy, arg_in, out_ret, cancellable, error);
    }

    // 异步调用无返回值方法
    static void call_method_async(ProxyType *proxy, GVariant *arg_in,
                                  GCancellable *cancellable, GAsyncReadyCallback callback,
                                  gpointer user_data) {
        org_gtk_hsaeupdate_call_tboxmethod(proxy, arg_in, cancellable, callback, user_data);
    }

    // 完成异步调用
    static gboolean call_method_finish(ProxyType *proxy, GAsyncResult *res, GError **error) {
        return org_gtk_hsaeupdate_call_tboxmethod_finish(proxy, res, error);
    }

    // 信号名称
    static const char* signal_name() {
        return "tboxsig";
    }

    // 声明友元给模板基类访问
    friend class GDBusInterfaceNodeBase<OrgGtkHSAEUPDATE, OrgGtkHSAEUPDATE, GDBusInterface_UPDATE>;
};

//WIFI interface
class GDBusInterface_WIFI : public GDBusInterfaceNodeBase<OrgGtkHSAEWIFI, OrgGtkHSAEWIFI, GDBusInterface_WIFI> {
public:
    using SkeletonType = OrgGtkHSAEWIFI;
    using ProxyType = OrgGtkHSAEWIFI;

    // ===== 构造函数和析构函数 =====
    
    GDBusInterface_WIFI() {
        Dbuslogger logger(__func__);
        if (interface == NULL)
            interface = skeleton_new();
    }

    // ===== 单例获取 =====
    static GDBusInterface_WIFI* getIns() {
        std::call_once(once, []() {
            ins = new GDBusInterface_WIFI();
        });
        return ins;
    }

    // ===== 获取接口 =====
    SkeletonType* getInterface() {
        return interface;
    }

    // ===== GLib 函数包装器 (模板基类需要) =====
    // 创建 skeleton
    static SkeletonType* skeleton_new() {
        return org_gtk_hsaewifi_skeleton_new();
    }

    // 完成无返回值方法调用
    static void complete_method(SkeletonType *interface, GDBusMethodInvocation *invocation) {
        org_gtk_hsaewifi_complete_tboxmethod(interface, invocation);
    }

    // 完成有返回值方法调用
    static void complete_method_ret(SkeletonType *interface, GDBusMethodInvocation *invocation, GVariant *ret) {
        org_gtk_hsaewifi_complete_tboxmethod_ret(interface, invocation, ret);
    }

    // 发射信号
    static void emit_signal_func(SkeletonType *interface, GVariant *arg_arg) {
        org_gtk_hsaewifi_emit_tboxsig(interface, arg_arg);
    }

    // 创建 proxy (异步)
    static void proxy_new_for_bus(GBusType bus_type,
                                  GDBusProxyFlags flags,
                                  const gchar *name,
                                  const gchar *object_path,
                                  GCancellable *cancellable,
                                  GAsyncReadyCallback callback,
                                  gpointer user_data) {
        org_gtk_hsaewifi_proxy_new_for_bus(bus_type, flags, name, object_path,
                                               cancellable, callback, user_data);
    }

    // 完成 proxy 创建
    static ProxyType* proxy_new_for_bus_finish(GAsyncResult *res, GError **error) {
        return org_gtk_hsaewifi_proxy_new_for_bus_finish(res, error);
    }

    // 同步调用无返回值方法
    static gboolean call_method_sync(ProxyType *proxy, GVariant *arg_in,
                                     GCancellable *cancellable, GError **error) {
        return org_gtk_hsaewifi_call_tboxmethod_sync(proxy, arg_in, cancellable, error);
    }

    // 同步调用有返回值方法
    static gboolean call_method_ret_sync(ProxyType *proxy, GVariant *arg_in,
                                         GVariant **out_ret, GCancellable *cancellable, GError **error) {
        return org_gtk_hsaewifi_call_tboxmethod_ret_sync(proxy, arg_in, out_ret, cancellable, error);
    }

    // 异步调用无返回值方法
    static void call_method_async(ProxyType *proxy, GVariant *arg_in,
                                  GCancellable *cancellable, GAsyncReadyCallback callback,
                                  gpointer user_data) {
        org_gtk_hsaewifi_call_tboxmethod(proxy, arg_in, cancellable, callback, user_data);
    }

    // 完成异步调用
    static gboolean call_method_finish(ProxyType *proxy, GAsyncResult *res, GError **error) {
        return org_gtk_hsaewifi_call_tboxmethod_finish(proxy, res, error);
    }

    // 信号名称
    static const char* signal_name() {
        return "tboxsig";
    }

    // 声明友元给模板基类访问
    friend class GDBusInterfaceNodeBase<OrgGtkHSAEWIFI, OrgGtkHSAEWIFI, GDBusInterface_WIFI>;
};

//EngineerServer interface
class GDBusInterface_ENGINEERSERVER : public GDBusInterfaceNodeBase<OrgGtkHSAEENGINEERSERVER, OrgGtkHSAEENGINEERSERVER, GDBusInterface_ENGINEERSERVER> {
public:
    using SkeletonType = OrgGtkHSAEENGINEERSERVER;
    using ProxyType = OrgGtkHSAEENGINEERSERVER;

    // ===== 构造函数和析构函数 =====
    
    GDBusInterface_ENGINEERSERVER() {
        Dbuslogger logger(__func__);
        if (interface == NULL)
            interface = skeleton_new();
    }

    // ===== 单例获取 =====
    static GDBusInterface_ENGINEERSERVER* getIns() {
        std::call_once(once, []() {
            ins = new GDBusInterface_ENGINEERSERVER();
        });
        return ins;
    }

    // ===== 获取接口 =====
    SkeletonType* getInterface() {
        return interface;
    }

    // ===== GLib 函数包装器 (模板基类需要) =====
    // 创建 skeleton
    static SkeletonType* skeleton_new() {
        return org_gtk_hsaeengineerserver_skeleton_new();
    }

    // 完成无返回值方法调用
    static void complete_method(SkeletonType *interface, GDBusMethodInvocation *invocation) {
        org_gtk_hsaeengineerserver_complete_tboxmethod(interface, invocation);
    }

    // 完成有返回值方法调用
    static void complete_method_ret(SkeletonType *interface, GDBusMethodInvocation *invocation, GVariant *ret) {
        org_gtk_hsaeengineerserver_complete_tboxmethod_ret(interface, invocation, ret);
    }

    // 发射信号
    static void emit_signal_func(SkeletonType *interface, GVariant *arg_arg) {
        org_gtk_hsaeengineerserver_emit_tboxsig(interface, arg_arg);
    }

    // 创建 proxy (异步)
    static void proxy_new_for_bus(GBusType bus_type,
                                  GDBusProxyFlags flags,
                                  const gchar *name,
                                  const gchar *object_path,
                                  GCancellable *cancellable,
                                  GAsyncReadyCallback callback,
                                  gpointer user_data) {
        org_gtk_hsaeengineerserver_proxy_new_for_bus(bus_type, flags, name, object_path,
                                               cancellable, callback, user_data);
    }

    // 完成 proxy 创建
    static ProxyType* proxy_new_for_bus_finish(GAsyncResult *res, GError **error) {
        return org_gtk_hsaeengineerserver_proxy_new_for_bus_finish(res, error);
    }

    // 同步调用无返回值方法
    static gboolean call_method_sync(ProxyType *proxy, GVariant *arg_in,
                                     GCancellable *cancellable, GError **error) {
        return org_gtk_hsaeengineerserver_call_tboxmethod_sync(proxy, arg_in, cancellable, error);
    }

    // 同步调用有返回值方法
    static gboolean call_method_ret_sync(ProxyType *proxy, GVariant *arg_in,
                                         GVariant **out_ret, GCancellable *cancellable, GError **error) {
        return org_gtk_hsaeengineerserver_call_tboxmethod_ret_sync(proxy, arg_in, out_ret, cancellable, error);
    }

    // 异步调用无返回值方法
    static void call_method_async(ProxyType *proxy, GVariant *arg_in,
                                  GCancellable *cancellable, GAsyncReadyCallback callback,
                                  gpointer user_data) {
        org_gtk_hsaeengineerserver_call_tboxmethod(proxy, arg_in, cancellable, callback, user_data);
    }

    // 完成异步调用
    static gboolean call_method_finish(ProxyType *proxy, GAsyncResult *res, GError **error) {
        return org_gtk_hsaeengineerserver_call_tboxmethod_finish(proxy, res, error);
    }

    // 信号名称
    static const char* signal_name() {
        return "tboxsig";
    }

    // 声明友元给模板基类访问
    friend class GDBusInterfaceNodeBase<OrgGtkHSAEENGINEERSERVER, OrgGtkHSAEENGINEERSERVER, GDBusInterface_ENGINEERSERVER>;
};

//DataService interface
class GDBusInterface_DATASERVICE : public GDBusInterfaceNodeBase<OrgGtkHSAEDATASERVICE, OrgGtkHSAEDATASERVICE, GDBusInterface_DATASERVICE> {
public:
    using SkeletonType = OrgGtkHSAEDATASERVICE;
    using ProxyType = OrgGtkHSAEDATASERVICE;

    // ===== 构造函数和析构函数 =====
    
    GDBusInterface_DATASERVICE() {
        Dbuslogger logger(__func__);
        if (interface == NULL)
            interface = skeleton_new();
    }

    // ===== 单例获取 =====
    static GDBusInterface_DATASERVICE* getIns() {
        std::call_once(once, []() {
            ins = new GDBusInterface_DATASERVICE();
        });
        return ins;
    }

    // ===== 获取接口 =====
    SkeletonType* getInterface() {
        return interface;
    }

    // ===== GLib 函数包装器 (模板基类需要) =====
    // 创建 skeleton
    static SkeletonType* skeleton_new() {
        return org_gtk_hsaedataservice_skeleton_new();
    }

    // 完成无返回值方法调用
    static void complete_method(SkeletonType *interface, GDBusMethodInvocation *invocation) {
        org_gtk_hsaedataservice_complete_tboxmethod(interface, invocation);
    }

    // 完成有返回值方法调用
    static void complete_method_ret(SkeletonType *interface, GDBusMethodInvocation *invocation, GVariant *ret) {
        org_gtk_hsaedataservice_complete_tboxmethod_ret(interface, invocation, ret);
    }

    // 发射信号
    static void emit_signal_func(SkeletonType *interface, GVariant *arg_arg) {
        org_gtk_hsaedataservice_emit_tboxsig(interface, arg_arg);
    }

    // 创建 proxy (异步)
    static void proxy_new_for_bus(GBusType bus_type,
                                  GDBusProxyFlags flags,
                                  const gchar *name,
                                  const gchar *object_path,
                                  GCancellable *cancellable,
                                  GAsyncReadyCallback callback,
                                  gpointer user_data) {
        org_gtk_hsaedataservice_proxy_new_for_bus(bus_type, flags, name, object_path,
                                               cancellable, callback, user_data);
    }

    // 完成 proxy 创建
    static ProxyType* proxy_new_for_bus_finish(GAsyncResult *res, GError **error) {
        return org_gtk_hsaedataservice_proxy_new_for_bus_finish(res, error);
    }

    // 同步调用无返回值方法
    static gboolean call_method_sync(ProxyType *proxy, GVariant *arg_in,
                                     GCancellable *cancellable, GError **error) {
        return org_gtk_hsaedataservice_call_tboxmethod_sync(proxy, arg_in, cancellable, error);
    }

    // 同步调用有返回值方法
    static gboolean call_method_ret_sync(ProxyType *proxy, GVariant *arg_in,
                                         GVariant **out_ret, GCancellable *cancellable, GError **error) {
        return org_gtk_hsaedataservice_call_tboxmethod_ret_sync(proxy, arg_in, out_ret, cancellable, error);
    }

    // 异步调用无返回值方法
    static void call_method_async(ProxyType *proxy, GVariant *arg_in,
                                  GCancellable *cancellable, GAsyncReadyCallback callback,
                                  gpointer user_data) {
        org_gtk_hsaedataservice_call_tboxmethod(proxy, arg_in, cancellable, callback, user_data);
    }

    // 完成异步调用
    static gboolean call_method_finish(ProxyType *proxy, GAsyncResult *res, GError **error) {
        return org_gtk_hsaedataservice_call_tboxmethod_finish(proxy, res, error);
    }

    // 信号名称
    static const char* signal_name() {
        return "tboxsig";
    }

    // 声明友元给模板基类访问
    friend class GDBusInterfaceNodeBase<OrgGtkHSAEDATASERVICE, OrgGtkHSAEDATASERVICE, GDBusInterface_DATASERVICE>;
};

//DOIPSERVICE interface
class GDBusInterface_DOIPSERVICE : public GDBusInterfaceNodeBase<OrgGtkHSAEDOIPSERVICE, OrgGtkHSAEDOIPSERVICE, GDBusInterface_DOIPSERVICE> {
public:
    using SkeletonType = OrgGtkHSAEDOIPSERVICE;
    using ProxyType = OrgGtkHSAEDOIPSERVICE;

    // ===== 构造函数和析构函数 =====
    
    GDBusInterface_DOIPSERVICE() {
        Dbuslogger logger(__func__);
        if (interface == NULL)
            interface = skeleton_new();
    }

    // ===== 单例获取 =====
    static GDBusInterface_DOIPSERVICE* getIns() {
        std::call_once(once, []() {
            ins = new GDBusInterface_DOIPSERVICE();
        });
        return ins;
    }

    // ===== 获取接口 =====
    SkeletonType* getInterface() {
        return interface;
    }

    // ===== GLib 函数包装器 (模板基类需要) =====
    // 创建 skeleton
    static SkeletonType* skeleton_new() {
        return org_gtk_hsaedoipservice_skeleton_new();
    }

    // 完成无返回值方法调用
    static void complete_method(SkeletonType *interface, GDBusMethodInvocation *invocation) {
        org_gtk_hsaedoipservice_complete_tboxmethod(interface, invocation);
    }

    // 完成有返回值方法调用
    static void complete_method_ret(SkeletonType *interface, GDBusMethodInvocation *invocation, GVariant *ret) {
        org_gtk_hsaedoipservice_complete_tboxmethod_ret(interface, invocation, ret);
    }

    // 发射信号
    static void emit_signal_func(SkeletonType *interface, GVariant *arg_arg) {
        org_gtk_hsaedoipservice_emit_tboxsig(interface, arg_arg);
    }

    // 创建 proxy (异步)
    static void proxy_new_for_bus(GBusType bus_type,
                                  GDBusProxyFlags flags,
                                  const gchar *name,
                                  const gchar *object_path,
                                  GCancellable *cancellable,
                                  GAsyncReadyCallback callback,
                                  gpointer user_data) {
        org_gtk_hsaedoipservice_proxy_new_for_bus(bus_type, flags, name, object_path,
                                               cancellable, callback, user_data);
    }

    // 完成 proxy 创建
    static ProxyType* proxy_new_for_bus_finish(GAsyncResult *res, GError **error) {
        return org_gtk_hsaedoipservice_proxy_new_for_bus_finish(res, error);
    }

    // 同步调用无返回值方法
    static gboolean call_method_sync(ProxyType *proxy, GVariant *arg_in,
                                     GCancellable *cancellable, GError **error) {
        return org_gtk_hsaedoipservice_call_tboxmethod_sync(proxy, arg_in, cancellable, error);
    }

    // 同步调用有返回值方法
    static gboolean call_method_ret_sync(ProxyType *proxy, GVariant *arg_in,
                                         GVariant **out_ret, GCancellable *cancellable, GError **error) {
        return org_gtk_hsaedoipservice_call_tboxmethod_ret_sync(proxy, arg_in, out_ret, cancellable, error);
    }

    // 异步调用无返回值方法
    static void call_method_async(ProxyType *proxy, GVariant *arg_in,
                                  GCancellable *cancellable, GAsyncReadyCallback callback,
                                  gpointer user_data) {
        org_gtk_hsaedoipservice_call_tboxmethod(proxy, arg_in, cancellable, callback, user_data);
    }

    // 完成异步调用
    static gboolean call_method_finish(ProxyType *proxy, GAsyncResult *res, GError **error) {
        return org_gtk_hsaedoipservice_call_tboxmethod_finish(proxy, res, error);
    }

    // 信号名称
    static const char* signal_name() {
        return "tboxsig";
    }

    // 声明友元给模板基类访问
    friend class GDBusInterfaceNodeBase<OrgGtkHSAEDOIPSERVICE, OrgGtkHSAEDOIPSERVICE, GDBusInterface_DOIPSERVICE>;
};

//LOGSERVICE interface
class GDBusInterface_LOGSERVICE : public GDBusInterfaceNodeBase<OrgGtkHSAELOGSERVICE, OrgGtkHSAELOGSERVICE, GDBusInterface_LOGSERVICE> {
public:
    using SkeletonType = OrgGtkHSAELOGSERVICE;
    using ProxyType = OrgGtkHSAELOGSERVICE;

    // ===== 构造函数和析构函数 =====
    
    GDBusInterface_LOGSERVICE() {
        Dbuslogger logger(__func__);
        if (interface == NULL)
            interface = skeleton_new();
    }

    // ===== 单例获取 =====
    static GDBusInterface_LOGSERVICE* getIns() {
        std::call_once(once, []() {
            ins = new GDBusInterface_LOGSERVICE();
        });
        return ins;
    }

    // ===== 获取接口 =====
    SkeletonType* getInterface() {
        return interface;
    }

    // ===== GLib 函数包装器 (模板基类需要) =====
    // 创建 skeleton
    static SkeletonType* skeleton_new() {
        return org_gtk_hsaelogservice_skeleton_new();
    }

    // 完成无返回值方法调用
    static void complete_method(SkeletonType *interface, GDBusMethodInvocation *invocation) {
        org_gtk_hsaelogservice_complete_tboxmethod(interface, invocation);
    }

    // 完成有返回值方法调用
    static void complete_method_ret(SkeletonType *interface, GDBusMethodInvocation *invocation, GVariant *ret) {
        org_gtk_hsaelogservice_complete_tboxmethod_ret(interface, invocation, ret);
    }

    // 发射信号
    static void emit_signal_func(SkeletonType *interface, GVariant *arg_arg) {
        org_gtk_hsaelogservice_emit_tboxsig(interface, arg_arg);
    }

    // 创建 proxy (异步)
    static void proxy_new_for_bus(GBusType bus_type,
                                  GDBusProxyFlags flags,
                                  const gchar *name,
                                  const gchar *object_path,
                                  GCancellable *cancellable,
                                  GAsyncReadyCallback callback,
                                  gpointer user_data) {
        org_gtk_hsaelogservice_proxy_new_for_bus(bus_type, flags, name, object_path,
                                               cancellable, callback, user_data);
    }

    // 完成 proxy 创建
    static ProxyType* proxy_new_for_bus_finish(GAsyncResult *res, GError **error) {
        return org_gtk_hsaelogservice_proxy_new_for_bus_finish(res, error);
    }

    // 同步调用无返回值方法
    static gboolean call_method_sync(ProxyType *proxy, GVariant *arg_in,
                                     GCancellable *cancellable, GError **error) {
        return org_gtk_hsaelogservice_call_tboxmethod_sync(proxy, arg_in, cancellable, error);
    }

    // 同步调用有返回值方法
    static gboolean call_method_ret_sync(ProxyType *proxy, GVariant *arg_in,
                                         GVariant **out_ret, GCancellable *cancellable, GError **error) {
        return org_gtk_hsaelogservice_call_tboxmethod_ret_sync(proxy, arg_in, out_ret, cancellable, error);
    }

    // 异步调用无返回值方法
    static void call_method_async(ProxyType *proxy, GVariant *arg_in,
                                  GCancellable *cancellable, GAsyncReadyCallback callback,
                                  gpointer user_data) {
        org_gtk_hsaelogservice_call_tboxmethod(proxy, arg_in, cancellable, callback, user_data);
    }

    // 完成异步调用
    static gboolean call_method_finish(ProxyType *proxy, GAsyncResult *res, GError **error) {
        return org_gtk_hsaelogservice_call_tboxmethod_finish(proxy, res, error);
    }

    // 信号名称
    static const char* signal_name() {
        return "tboxsig";
    }

    // 声明友元给模板基类访问
    friend class GDBusInterfaceNodeBase<OrgGtkHSAELOGSERVICE, OrgGtkHSAELOGSERVICE, GDBusInterface_LOGSERVICE>;
};

//AUTOTEST interface
class GDBusInterface_AUTOTEST : public GDBusInterfaceNodeBase<OrgGtkHSAEAUTOTEST, OrgGtkHSAEAUTOTEST, GDBusInterface_AUTOTEST> {
public:
    using SkeletonType = OrgGtkHSAEAUTOTEST;
    using ProxyType = OrgGtkHSAEAUTOTEST;

    // ===== 构造函数和析构函数 =====
    
    GDBusInterface_AUTOTEST() {
        Dbuslogger logger(__func__);
        if (interface == NULL)
            interface = skeleton_new();
    }

    // ===== 单例获取 =====
    static GDBusInterface_AUTOTEST* getIns() {
        std::call_once(once, []() {
            ins = new GDBusInterface_AUTOTEST();
        });
        return ins;
    }

    // ===== 获取接口 =====
    SkeletonType* getInterface() {
        return interface;
    }

    // ===== GLib 函数包装器 (模板基类需要) =====
    // 创建 skeleton
    static SkeletonType* skeleton_new() {
        return org_gtk_hsaeautotest_skeleton_new();
    }

    // 完成无返回值方法调用
    static void complete_method(SkeletonType *interface, GDBusMethodInvocation *invocation) {
        org_gtk_hsaeautotest_complete_tboxmethod(interface, invocation);
    }

    // 完成有返回值方法调用
    static void complete_method_ret(SkeletonType *interface, GDBusMethodInvocation *invocation, GVariant *ret) {
        org_gtk_hsaeautotest_complete_tboxmethod_ret(interface, invocation, ret);
    }

    // 发射信号
    static void emit_signal_func(SkeletonType *interface, GVariant *arg_arg) {
        org_gtk_hsaeautotest_emit_tboxsig(interface, arg_arg);
    }

    // 创建 proxy (异步)
    static void proxy_new_for_bus(GBusType bus_type,
                                  GDBusProxyFlags flags,
                                  const gchar *name,
                                  const gchar *object_path,
                                  GCancellable *cancellable,
                                  GAsyncReadyCallback callback,
                                  gpointer user_data) {
        org_gtk_hsaeautotest_proxy_new_for_bus(bus_type, flags, name, object_path,
                                               cancellable, callback, user_data);
    }

    // 完成 proxy 创建
    static ProxyType* proxy_new_for_bus_finish(GAsyncResult *res, GError **error) {
        return org_gtk_hsaeautotest_proxy_new_for_bus_finish(res, error);
    }

    // 同步调用无返回值方法
    static gboolean call_method_sync(ProxyType *proxy, GVariant *arg_in,
                                     GCancellable *cancellable, GError **error) {
        return org_gtk_hsaeautotest_call_tboxmethod_sync(proxy, arg_in, cancellable, error);
    }

    // 同步调用有返回值方法
    static gboolean call_method_ret_sync(ProxyType *proxy, GVariant *arg_in,
                                         GVariant **out_ret, GCancellable *cancellable, GError **error) {
        return org_gtk_hsaeautotest_call_tboxmethod_ret_sync(proxy, arg_in, out_ret, cancellable, error);
    }

    // 异步调用无返回值方法
    static void call_method_async(ProxyType *proxy, GVariant *arg_in,
                                  GCancellable *cancellable, GAsyncReadyCallback callback,
                                  gpointer user_data) {
        org_gtk_hsaeautotest_call_tboxmethod(proxy, arg_in, cancellable, callback, user_data);
    }

    // 完成异步调用
    static gboolean call_method_finish(ProxyType *proxy, GAsyncResult *res, GError **error) {
        return org_gtk_hsaeautotest_call_tboxmethod_finish(proxy, res, error);
    }

    // 信号名称
    static const char* signal_name() {
        return "tboxsig";
    }

    // 声明友元给模板基类访问
    friend class GDBusInterfaceNodeBase<OrgGtkHSAEAUTOTEST, OrgGtkHSAEAUTOTEST, GDBusInterface_AUTOTEST>;
};

//OTASERVICE interface
class GDBusInterface_OTASERVICE : public GDBusInterfaceNodeBase<OrgGtkHSAEOTASERVICE, OrgGtkHSAEOTASERVICE, GDBusInterface_OTASERVICE> {
public:
    using SkeletonType = OrgGtkHSAEOTASERVICE;
    using ProxyType = OrgGtkHSAEOTASERVICE;

    // ===== 构造函数和析构函数 =====
    
    GDBusInterface_OTASERVICE() {
        Dbuslogger logger(__func__);
        if (interface == NULL)
            interface = skeleton_new();
    }

    // ===== 单例获取 =====
    static GDBusInterface_OTASERVICE* getIns() {
        std::call_once(once, []() {
            ins = new GDBusInterface_OTASERVICE();
        });
        return ins;
    }

    // ===== 获取接口 =====
    SkeletonType* getInterface() {
        return interface;
    }

    // ===== GLib 函数包装器 (模板基类需要) =====
    // 创建 skeleton
    static SkeletonType* skeleton_new() {
        return org_gtk_hsaeotaservice_skeleton_new();
    }

    // 完成无返回值方法调用
    static void complete_method(SkeletonType *interface, GDBusMethodInvocation *invocation) {
        org_gtk_hsaeotaservice_complete_tboxmethod(interface, invocation);
    }

    // 完成有返回值方法调用
    static void complete_method_ret(SkeletonType *interface, GDBusMethodInvocation *invocation, GVariant *ret) {
        org_gtk_hsaeotaservice_complete_tboxmethod_ret(interface, invocation, ret);
    }

    // 发射信号
    static void emit_signal_func(SkeletonType *interface, GVariant *arg_arg) {
        org_gtk_hsaeotaservice_emit_tboxsig(interface, arg_arg);
    }

    // 创建 proxy (异步)
    static void proxy_new_for_bus(GBusType bus_type,
                                  GDBusProxyFlags flags,
                                  const gchar *name,
                                  const gchar *object_path,
                                  GCancellable *cancellable,
                                  GAsyncReadyCallback callback,
                                  gpointer user_data) {
        org_gtk_hsaeotaservice_proxy_new_for_bus(bus_type, flags, name, object_path,
                                               cancellable, callback, user_data);
    }

    // 完成 proxy 创建
    static ProxyType* proxy_new_for_bus_finish(GAsyncResult *res, GError **error) {
        return org_gtk_hsaeotaservice_proxy_new_for_bus_finish(res, error);
    }

    // 同步调用无返回值方法
    static gboolean call_method_sync(ProxyType *proxy, GVariant *arg_in,
                                     GCancellable *cancellable, GError **error) {
        return org_gtk_hsaeotaservice_call_tboxmethod_sync(proxy, arg_in, cancellable, error);
    }

    // 同步调用有返回值方法
    static gboolean call_method_ret_sync(ProxyType *proxy, GVariant *arg_in,
                                         GVariant **out_ret, GCancellable *cancellable, GError **error) {
        return org_gtk_hsaeotaservice_call_tboxmethod_ret_sync(proxy, arg_in, out_ret, cancellable, error);
    }

    // 异步调用无返回值方法
    static void call_method_async(ProxyType *proxy, GVariant *arg_in,
                                  GCancellable *cancellable, GAsyncReadyCallback callback,
                                  gpointer user_data) {
        org_gtk_hsaeotaservice_call_tboxmethod(proxy, arg_in, cancellable, callback, user_data);
    }

    // 完成异步调用
    static gboolean call_method_finish(ProxyType *proxy, GAsyncResult *res, GError **error) {
        return org_gtk_hsaeotaservice_call_tboxmethod_finish(proxy, res, error);
    }

    // 信号名称
    static const char* signal_name() {
        return "tboxsig";
    }

    // 声明友元给模板基类访问
    friend class GDBusInterfaceNodeBase<OrgGtkHSAEOTASERVICE, OrgGtkHSAEOTASERVICE, GDBusInterface_OTASERVICE>;
};

//GB32960 interface
class GDBusInterface_GB32960 : public GDBusInterfaceNodeBase<OrgGtkHSAEGB32960, OrgGtkHSAEGB32960, GDBusInterface_GB32960> {
public:
    using SkeletonType = OrgGtkHSAEGB32960;
    using ProxyType = OrgGtkHSAEGB32960;

    // ===== 构造函数和析构函数 =====
    
    GDBusInterface_GB32960() {
        Dbuslogger logger(__func__);
        if (interface == NULL)
            interface = skeleton_new();
    }

    // ===== 单例获取 =====
    static GDBusInterface_GB32960* getIns() {
        std::call_once(once, []() {
            ins = new GDBusInterface_GB32960();
        });
        return ins;
    }

    // ===== 获取接口 =====
    SkeletonType* getInterface() {
        return interface;
    }

    // ===== GLib 函数包装器 (模板基类需要) =====
    // 创建 skeleton
    static SkeletonType* skeleton_new() {
        return org_gtk_hsaegb32960_skeleton_new();
    }

    // 完成无返回值方法调用
    static void complete_method(SkeletonType *interface, GDBusMethodInvocation *invocation) {
        org_gtk_hsaegb32960_complete_tboxmethod(interface, invocation);
    }

    // 完成有返回值方法调用
    static void complete_method_ret(SkeletonType *interface, GDBusMethodInvocation *invocation, GVariant *ret) {
        org_gtk_hsaegb32960_complete_tboxmethod_ret(interface, invocation, ret);
    }

    // 发射信号
    static void emit_signal_func(SkeletonType *interface, GVariant *arg_arg) {
        org_gtk_hsaegb32960_emit_tboxsig(interface, arg_arg);
    }

    // 创建 proxy (异步)
    static void proxy_new_for_bus(GBusType bus_type,
                                  GDBusProxyFlags flags,
                                  const gchar *name,
                                  const gchar *object_path,
                                  GCancellable *cancellable,
                                  GAsyncReadyCallback callback,
                                  gpointer user_data) {
        org_gtk_hsaegb32960_proxy_new_for_bus(bus_type, flags, name, object_path,
                                               cancellable, callback, user_data);
    }

    // 完成 proxy 创建
    static ProxyType* proxy_new_for_bus_finish(GAsyncResult *res, GError **error) {
        return org_gtk_hsaegb32960_proxy_new_for_bus_finish(res, error);
    }

    // 同步调用无返回值方法
    static gboolean call_method_sync(ProxyType *proxy, GVariant *arg_in,
                                     GCancellable *cancellable, GError **error) {
        return org_gtk_hsaegb32960_call_tboxmethod_sync(proxy, arg_in, cancellable, error);
    }

    // 同步调用有返回值方法
    static gboolean call_method_ret_sync(ProxyType *proxy, GVariant *arg_in,
                                         GVariant **out_ret, GCancellable *cancellable, GError **error) {
        return org_gtk_hsaegb32960_call_tboxmethod_ret_sync(proxy, arg_in, out_ret, cancellable, error);
    }

    // 异步调用无返回值方法
    static void call_method_async(ProxyType *proxy, GVariant *arg_in,
                                  GCancellable *cancellable, GAsyncReadyCallback callback,
                                  gpointer user_data) {
        org_gtk_hsaegb32960_call_tboxmethod(proxy, arg_in, cancellable, callback, user_data);
    }

    // 完成异步调用
    static gboolean call_method_finish(ProxyType *proxy, GAsyncResult *res, GError **error) {
        return org_gtk_hsaegb32960_call_tboxmethod_finish(proxy, res, error);
    }

    // 信号名称
    static const char* signal_name() {
        return "tboxsig";
    }

    // 声明友元给模板基类访问
    friend class GDBusInterfaceNodeBase<OrgGtkHSAEGB32960, OrgGtkHSAEGB32960, GDBusInterface_GB32960>;
};

//ADTransfer interface
class GDBusInterface_ADTransfer : public GDBusInterfaceNodeBase<OrgGtkHSAEADTransfer, OrgGtkHSAEADTransfer, GDBusInterface_ADTransfer> {
public:
    using SkeletonType = OrgGtkHSAEADTransfer;
    using ProxyType = OrgGtkHSAEADTransfer;

    // ===== 构造函数和析构函数 =====
    
    GDBusInterface_ADTransfer() {
        Dbuslogger logger(__func__);
        if (interface == NULL)
            interface = skeleton_new();
    }

    // ===== 单例获取 =====
    static GDBusInterface_ADTransfer* getIns() {
        std::call_once(once, []() {
            ins = new GDBusInterface_ADTransfer();
        });
        return ins;
    }

    // ===== 获取接口 =====
    SkeletonType* getInterface() {
        return interface;
    }

    // ===== GLib 函数包装器 (模板基类需要) =====
    // 创建 skeleton
    static SkeletonType* skeleton_new() {
        return org_gtk_hsaeadtransfer_skeleton_new();
    }

    // 完成无返回值方法调用
    static void complete_method(SkeletonType *interface, GDBusMethodInvocation *invocation) {
        org_gtk_hsaeadtransfer_complete_tboxmethod(interface, invocation);
    }

    // 完成有返回值方法调用
    static void complete_method_ret(SkeletonType *interface, GDBusMethodInvocation *invocation, GVariant *ret) {
        org_gtk_hsaeadtransfer_complete_tboxmethod_ret(interface, invocation, ret);
    }

    // 发射信号
    static void emit_signal_func(SkeletonType *interface, GVariant *arg_arg) {
        org_gtk_hsaeadtransfer_emit_tboxsig(interface, arg_arg);
    }

    // 创建 proxy (异步)
    static void proxy_new_for_bus(GBusType bus_type,
                                  GDBusProxyFlags flags,
                                  const gchar *name,
                                  const gchar *object_path,
                                  GCancellable *cancellable,
                                  GAsyncReadyCallback callback,
                                  gpointer user_data) {
        org_gtk_hsaeadtransfer_proxy_new_for_bus(bus_type, flags, name, object_path,
                                               cancellable, callback, user_data);
    }

    // 完成 proxy 创建
    static ProxyType* proxy_new_for_bus_finish(GAsyncResult *res, GError **error) {
        return org_gtk_hsaeadtransfer_proxy_new_for_bus_finish(res, error);
    }

    // 同步调用无返回值方法
    static gboolean call_method_sync(ProxyType *proxy, GVariant *arg_in,
                                     GCancellable *cancellable, GError **error) {
        return org_gtk_hsaeadtransfer_call_tboxmethod_sync(proxy, arg_in, cancellable, error);
    }

    // 同步调用有返回值方法
    static gboolean call_method_ret_sync(ProxyType *proxy, GVariant *arg_in,
                                         GVariant **out_ret, GCancellable *cancellable, GError **error) {
        return org_gtk_hsaeadtransfer_call_tboxmethod_ret_sync(proxy, arg_in, out_ret, cancellable, error);
    }

    // 异步调用无返回值方法
    static void call_method_async(ProxyType *proxy, GVariant *arg_in,
                                  GCancellable *cancellable, GAsyncReadyCallback callback,
                                  gpointer user_data) {
        org_gtk_hsaeadtransfer_call_tboxmethod(proxy, arg_in, cancellable, callback, user_data);
    }

    // 完成异步调用
    static gboolean call_method_finish(ProxyType *proxy, GAsyncResult *res, GError **error) {
        return org_gtk_hsaeadtransfer_call_tboxmethod_finish(proxy, res, error);
    }

    // 信号名称
    static const char* signal_name() {
        return "tboxsig";
    }

    // 声明友元给模板基类访问
    friend class GDBusInterfaceNodeBase<OrgGtkHSAEADTransfer, OrgGtkHSAEADTransfer, GDBusInterface_ADTransfer>;
};

//Power interface
class GDBusInterface_Power : public GDBusInterfaceNodeBase<OrgGtkHSAEPower, OrgGtkHSAEPower, GDBusInterface_Power> {
public:
    using SkeletonType = OrgGtkHSAEPower;
    using ProxyType = OrgGtkHSAEPower;

    // ===== 构造函数和析构函数 =====
    
    GDBusInterface_Power() {
        Dbuslogger logger(__func__);
        if (interface == NULL)
            interface = skeleton_new();
    }

    // ===== 单例获取 =====
    static GDBusInterface_Power* getIns() {
        std::call_once(once, []() {
            ins = new GDBusInterface_Power();
        });
        return ins;
    }

    // ===== 获取接口 =====
    SkeletonType* getInterface() {
        return interface;
    }

    // ===== GLib 函数包装器 (模板基类需要) =====
    // 创建 skeleton
    static SkeletonType* skeleton_new() {
        return org_gtk_hsaepower_skeleton_new();
    }

    // 完成无返回值方法调用
    static void complete_method(SkeletonType *interface, GDBusMethodInvocation *invocation) {
        org_gtk_hsaepower_complete_tboxmethod(interface, invocation);
    }

    // 完成有返回值方法调用
    static void complete_method_ret(SkeletonType *interface, GDBusMethodInvocation *invocation, GVariant *ret) {
        org_gtk_hsaepower_complete_tboxmethod_ret(interface, invocation, ret);
    }

    // 发射信号
    static void emit_signal_func(SkeletonType *interface, GVariant *arg_arg) {
        org_gtk_hsaepower_emit_tboxsig(interface, arg_arg);
    }

    // 创建 proxy (异步)
    static void proxy_new_for_bus(GBusType bus_type,
                                  GDBusProxyFlags flags,
                                  const gchar *name,
                                  const gchar *object_path,
                                  GCancellable *cancellable,
                                  GAsyncReadyCallback callback,
                                  gpointer user_data) {
        org_gtk_hsaepower_proxy_new_for_bus(bus_type, flags, name, object_path,
                                               cancellable, callback, user_data);
    }

    // 完成 proxy 创建
    static ProxyType* proxy_new_for_bus_finish(GAsyncResult *res, GError **error) {
        return org_gtk_hsaepower_proxy_new_for_bus_finish(res, error);
    }

    // 同步调用无返回值方法
    static gboolean call_method_sync(ProxyType *proxy, GVariant *arg_in,
                                     GCancellable *cancellable, GError **error) {
        return org_gtk_hsaepower_call_tboxmethod_sync(proxy, arg_in, cancellable, error);
    }

    // 同步调用有返回值方法
    static gboolean call_method_ret_sync(ProxyType *proxy, GVariant *arg_in,
                                         GVariant **out_ret, GCancellable *cancellable, GError **error) {
        return org_gtk_hsaepower_call_tboxmethod_ret_sync(proxy, arg_in, out_ret, cancellable, error);
    }

    // 异步调用无返回值方法
    static void call_method_async(ProxyType *proxy, GVariant *arg_in,
                                  GCancellable *cancellable, GAsyncReadyCallback callback,
                                  gpointer user_data) {
        org_gtk_hsaepower_call_tboxmethod(proxy, arg_in, cancellable, callback, user_data);
    }

    // 完成异步调用
    static gboolean call_method_finish(ProxyType *proxy, GAsyncResult *res, GError **error) {
        return org_gtk_hsaepower_call_tboxmethod_finish(proxy, res, error);
    }

    // 信号名称
    static const char* signal_name() {
        return "tboxsig";
    }

    // 声明友元给模板基类访问
    friend class GDBusInterfaceNodeBase<OrgGtkHSAEPower, OrgGtkHSAEPower, GDBusInterface_Power>;
};

//Diag interface
class GDBusInterface_Diag : public GDBusInterfaceNodeBase<OrgGtkHSAEDiag, OrgGtkHSAEDiag, GDBusInterface_Diag> {
public:
    using SkeletonType = OrgGtkHSAEDiag;
    using ProxyType = OrgGtkHSAEDiag;

    // ===== 构造函数和析构函数 =====
    
    GDBusInterface_Diag() {
        Dbuslogger logger(__func__);
        if (interface == NULL)
            interface = skeleton_new();
    }

    // ===== 单例获取 =====
    static GDBusInterface_Diag* getIns() {
        std::call_once(once, []() {
            ins = new GDBusInterface_Diag();
        });
        return ins;
    }

    // ===== 获取接口 =====
    SkeletonType* getInterface() {
        return interface;
    }

    // ===== GLib 函数包装器 (模板基类需要) =====
    // 创建 skeleton
    static SkeletonType* skeleton_new() {
        return org_gtk_hsaediag_skeleton_new();
    }

    // 完成无返回值方法调用
    static void complete_method(SkeletonType *interface, GDBusMethodInvocation *invocation) {
        org_gtk_hsaediag_complete_tboxmethod(interface, invocation);
    }

    // 完成有返回值方法调用
    static void complete_method_ret(SkeletonType *interface, GDBusMethodInvocation *invocation, GVariant *ret) {
        org_gtk_hsaediag_complete_tboxmethod_ret(interface, invocation, ret);
    }

    // 发射信号
    static void emit_signal_func(SkeletonType *interface, GVariant *arg_arg) {
        org_gtk_hsaediag_emit_tboxsig(interface, arg_arg);
    }

    // 创建 proxy (异步)
    static void proxy_new_for_bus(GBusType bus_type,
                                  GDBusProxyFlags flags,
                                  const gchar *name,
                                  const gchar *object_path,
                                  GCancellable *cancellable,
                                  GAsyncReadyCallback callback,
                                  gpointer user_data) {
        org_gtk_hsaediag_proxy_new_for_bus(bus_type, flags, name, object_path,
                                               cancellable, callback, user_data);
    }

    // 完成 proxy 创建
    static ProxyType* proxy_new_for_bus_finish(GAsyncResult *res, GError **error) {
        return org_gtk_hsaediag_proxy_new_for_bus_finish(res, error);
    }

    // 同步调用无返回值方法
    static gboolean call_method_sync(ProxyType *proxy, GVariant *arg_in,
                                     GCancellable *cancellable, GError **error) {
        return org_gtk_hsaediag_call_tboxmethod_sync(proxy, arg_in, cancellable, error);
    }

    // 同步调用有返回值方法
    static gboolean call_method_ret_sync(ProxyType *proxy, GVariant *arg_in,
                                         GVariant **out_ret, GCancellable *cancellable, GError **error) {
        return org_gtk_hsaediag_call_tboxmethod_ret_sync(proxy, arg_in, out_ret, cancellable, error);
    }

    // 异步调用无返回值方法
    static void call_method_async(ProxyType *proxy, GVariant *arg_in,
                                  GCancellable *cancellable, GAsyncReadyCallback callback,
                                  gpointer user_data) {
        org_gtk_hsaediag_call_tboxmethod(proxy, arg_in, cancellable, callback, user_data);
    }

    // 完成异步调用
    static gboolean call_method_finish(ProxyType *proxy, GAsyncResult *res, GError **error) {
        return org_gtk_hsaediag_call_tboxmethod_finish(proxy, res, error);
    }

    // 信号名称
    static const char* signal_name() {
        return "tboxsig";
    }

    // 声明友元给模板基类访问
    friend class GDBusInterfaceNodeBase<OrgGtkHSAEDiag, OrgGtkHSAEDiag, GDBusInterface_Diag>;
};

//IPC interface
class GDBusInterface_IPC : public GDBusInterfaceNodeBase<OrgGtkHSAEIPC, OrgGtkHSAEIPC, GDBusInterface_IPC> {
public:
    using SkeletonType = OrgGtkHSAEIPC;
    using ProxyType = OrgGtkHSAEIPC;

    // ===== 构造函数和析构函数 =====
    
    GDBusInterface_IPC() {
        Dbuslogger logger(__func__);
        if (interface == NULL)
            interface = skeleton_new();
    }

    // ===== 单例获取 =====
    static GDBusInterface_IPC* getIns() {
        std::call_once(once, []() {
            ins = new GDBusInterface_IPC();
        });
        return ins;
    }

    // ===== 获取接口 =====
    SkeletonType* getInterface() {
        return interface;
    }

    // ===== GLib 函数包装器 (模板基类需要) =====
    // 创建 skeleton
    static SkeletonType* skeleton_new() {
        return org_gtk_hsaeipc_skeleton_new();
    }

    // 完成无返回值方法调用
    static void complete_method(SkeletonType *interface, GDBusMethodInvocation *invocation) {
        org_gtk_hsaeipc_complete_tboxmethod(interface, invocation);
    }

    // 完成有返回值方法调用
    static void complete_method_ret(SkeletonType *interface, GDBusMethodInvocation *invocation, GVariant *ret) {
        org_gtk_hsaeipc_complete_tboxmethod_ret(interface, invocation, ret);
    }

    // 发射信号
    static void emit_signal_func(SkeletonType *interface, GVariant *arg_arg) {
        org_gtk_hsaeipc_emit_tboxsig(interface, arg_arg);
    }

    // 创建 proxy (异步)
    static void proxy_new_for_bus(GBusType bus_type,
                                  GDBusProxyFlags flags,
                                  const gchar *name,
                                  const gchar *object_path,
                                  GCancellable *cancellable,
                                  GAsyncReadyCallback callback,
                                  gpointer user_data) {
        org_gtk_hsaeipc_proxy_new_for_bus(bus_type, flags, name, object_path,
                                               cancellable, callback, user_data);
    }

    // 完成 proxy 创建
    static ProxyType* proxy_new_for_bus_finish(GAsyncResult *res, GError **error) {
        return org_gtk_hsaeipc_proxy_new_for_bus_finish(res, error);
    }

    // 同步调用无返回值方法
    static gboolean call_method_sync(ProxyType *proxy, GVariant *arg_in,
                                     GCancellable *cancellable, GError **error) {
        return org_gtk_hsaeipc_call_tboxmethod_sync(proxy, arg_in, cancellable, error);
    }

    // 同步调用有返回值方法
    static gboolean call_method_ret_sync(ProxyType *proxy, GVariant *arg_in,
                                         GVariant **out_ret, GCancellable *cancellable, GError **error) {
        return org_gtk_hsaeipc_call_tboxmethod_ret_sync(proxy, arg_in, out_ret, cancellable, error);
    }

    // 异步调用无返回值方法
    static void call_method_async(ProxyType *proxy, GVariant *arg_in,
                                  GCancellable *cancellable, GAsyncReadyCallback callback,
                                  gpointer user_data) {
        org_gtk_hsaeipc_call_tboxmethod(proxy, arg_in, cancellable, callback, user_data);
    }

    // 完成异步调用
    static gboolean call_method_finish(ProxyType *proxy, GAsyncResult *res, GError **error) {
        return org_gtk_hsaeipc_call_tboxmethod_finish(proxy, res, error);
    }

    // 信号名称
    static const char* signal_name() {
        return "tboxsig";
    }

    // 声明友元给模板基类访问
    friend class GDBusInterfaceNodeBase<OrgGtkHSAEIPC, OrgGtkHSAEIPC, GDBusInterface_IPC>;
};

//Hsbmcctl interface
class GDBusInterface_Hsbmcctl : public GDBusInterfaceNodeBase<OrgGtkHSAEHsbmcctl, OrgGtkHSAEHsbmcctl, GDBusInterface_Hsbmcctl> {
public:
    using SkeletonType = OrgGtkHSAEHsbmcctl;
    using ProxyType = OrgGtkHSAEHsbmcctl;

    // ===== 构造函数和析构函数 =====
    
    GDBusInterface_Hsbmcctl() {
        Dbuslogger logger(__func__);
        if (interface == NULL)
            interface = skeleton_new();
    }

    // ===== 单例获取 =====
    static GDBusInterface_Hsbmcctl* getIns() {
        std::call_once(once, []() {
            ins = new GDBusInterface_Hsbmcctl();
        });
        return ins;
    }

    // ===== 获取接口 =====
    SkeletonType* getInterface() {
        return interface;
    }

    // ===== GLib 函数包装器 (模板基类需要) =====
    // 创建 skeleton
    static SkeletonType* skeleton_new() {
        return org_gtk_hsaehsbmcctl_skeleton_new();
    }

    // 完成无返回值方法调用
    static void complete_method(SkeletonType *interface, GDBusMethodInvocation *invocation) {
        org_gtk_hsaehsbmcctl_complete_tboxmethod(interface, invocation);
    }

    // 完成有返回值方法调用
    static void complete_method_ret(SkeletonType *interface, GDBusMethodInvocation *invocation, GVariant *ret) {
        org_gtk_hsaehsbmcctl_complete_tboxmethod_ret(interface, invocation, ret);
    }

    // 发射信号
    static void emit_signal_func(SkeletonType *interface, GVariant *arg_arg) {
        org_gtk_hsaehsbmcctl_emit_tboxsig(interface, arg_arg);
    }

    // 创建 proxy (异步)
    static void proxy_new_for_bus(GBusType bus_type,
                                  GDBusProxyFlags flags,
                                  const gchar *name,
                                  const gchar *object_path,
                                  GCancellable *cancellable,
                                  GAsyncReadyCallback callback,
                                  gpointer user_data) {
        org_gtk_hsaehsbmcctl_proxy_new_for_bus(bus_type, flags, name, object_path,
                                               cancellable, callback, user_data);
    }

    // 完成 proxy 创建
    static ProxyType* proxy_new_for_bus_finish(GAsyncResult *res, GError **error) {
        return org_gtk_hsaehsbmcctl_proxy_new_for_bus_finish(res, error);
    }

    // 同步调用无返回值方法
    static gboolean call_method_sync(ProxyType *proxy, GVariant *arg_in,
                                     GCancellable *cancellable, GError **error) {
        return org_gtk_hsaehsbmcctl_call_tboxmethod_sync(proxy, arg_in, cancellable, error);
    }

    // 同步调用有返回值方法
    static gboolean call_method_ret_sync(ProxyType *proxy, GVariant *arg_in,
                                         GVariant **out_ret, GCancellable *cancellable, GError **error) {
        return org_gtk_hsaehsbmcctl_call_tboxmethod_ret_sync(proxy, arg_in, out_ret, cancellable, error);
    }

    // 异步调用无返回值方法
    static void call_method_async(ProxyType *proxy, GVariant *arg_in,
                                  GCancellable *cancellable, GAsyncReadyCallback callback,
                                  gpointer user_data) {
        org_gtk_hsaehsbmcctl_call_tboxmethod(proxy, arg_in, cancellable, callback, user_data);
    }

    // 完成异步调用
    static gboolean call_method_finish(ProxyType *proxy, GAsyncResult *res, GError **error) {
        return org_gtk_hsaehsbmcctl_call_tboxmethod_finish(proxy, res, error);
    }

    // 信号名称
    static const char* signal_name() {
        return "tboxsig";
    }

    // 声明友元给模板基类访问
    friend class GDBusInterfaceNodeBase<OrgGtkHSAEHsbmcctl, OrgGtkHSAEHsbmcctl, GDBusInterface_Hsbmcctl>;
};

//Camera interface
class GDBusInterface_Camera : public GDBusInterfaceNodeBase<OrgGtkHSAECamera, OrgGtkHSAECamera, GDBusInterface_Camera>{
public:
    using SkeletonType = OrgGtkHSAECamera;
    using ProxyType = OrgGtkHSAECamera;

    // ===== 构造函数和析构函数 =====
    
    GDBusInterface_Camera() {
        Dbuslogger logger(__func__);
        if (interface == NULL)
            interface = skeleton_new();
    }

    // ===== 单例获取 =====
    static GDBusInterface_Camera* getIns() {
        std::call_once(once, []() {
            ins = new GDBusInterface_Camera();
        });
        return ins;
    }

    // ===== 获取接口 =====
    SkeletonType* getInterface() {
        return interface;
    }

    // ===== GLib 函数包装器 (模板基类需要) =====
    // 创建 skeleton
    static SkeletonType* skeleton_new() {
        return org_gtk_hsaecamera_skeleton_new();
    }

    // 完成无返回值方法调用
    static void complete_method(SkeletonType *interface, GDBusMethodInvocation *invocation) {
        org_gtk_hsaecamera_complete_tboxmethod(interface, invocation);
    }

    // 完成有返回值方法调用
    static void complete_method_ret(SkeletonType *interface, GDBusMethodInvocation *invocation, GVariant *ret) {
        org_gtk_hsaecamera_complete_tboxmethod_ret(interface, invocation, ret);
    }

    // 发射信号
    static void emit_signal_func(SkeletonType *interface, GVariant *arg_arg) {
        org_gtk_hsaecamera_emit_tboxsig(interface, arg_arg);
    }

    // 创建 proxy (异步)
    static void proxy_new_for_bus(GBusType bus_type,
                                  GDBusProxyFlags flags,
                                  const gchar *name,
                                  const gchar *object_path,
                                  GCancellable *cancellable,
                                  GAsyncReadyCallback callback,
                                  gpointer user_data) {
        org_gtk_hsaecamera_proxy_new_for_bus(bus_type, flags, name, object_path,
                                               cancellable, callback, user_data);
    }

    // 完成 proxy 创建
    static ProxyType* proxy_new_for_bus_finish(GAsyncResult *res, GError **error) {
        return org_gtk_hsaecamera_proxy_new_for_bus_finish(res, error);
    }

    // 同步调用无返回值方法
    static gboolean call_method_sync(ProxyType *proxy, GVariant *arg_in,
                                     GCancellable *cancellable, GError **error) {
        return org_gtk_hsaecamera_call_tboxmethod_sync(proxy, arg_in, cancellable, error);
    }

    // 同步调用有返回值方法
    static gboolean call_method_ret_sync(ProxyType *proxy, GVariant *arg_in,
                                         GVariant **out_ret, GCancellable *cancellable, GError **error) {
        return org_gtk_hsaecamera_call_tboxmethod_ret_sync(proxy, arg_in, out_ret, cancellable, error);
    }

    // 异步调用无返回值方法
    static void call_method_async(ProxyType *proxy, GVariant *arg_in,
                                  GCancellable *cancellable, GAsyncReadyCallback callback,
                                  gpointer user_data) {
        org_gtk_hsaecamera_call_tboxmethod(proxy, arg_in, cancellable, callback, user_data);
    }

    // 完成异步调用
    static gboolean call_method_finish(ProxyType *proxy, GAsyncResult *res, GError **error) {
        return org_gtk_hsaecamera_call_tboxmethod_finish(proxy, res, error);
    }

    // 信号名称
    static const char* signal_name() {
        return "tboxsig";
    }

    // 声明友元给模板基类访问
    friend class GDBusInterfaceNodeBase<OrgGtkHSAECamera, OrgGtkHSAECamera, GDBusInterface_Camera>;
};

}//end hsaegdbusinterfacev1_1

#endif
