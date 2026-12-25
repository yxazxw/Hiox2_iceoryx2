/*
 * MIT License
 *
 * Copyright (c) [2025] [Tommy]
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to deal
 * in the Software without restriction, including without limitation the rights
 * to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in all
 * copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 * SOFTWARE.
 *
 * How to use:
 * 1. register_method_cb() or register_signal_cb() interface
 * 2. register your log interface()
 * 3. call server init() or client init()
 * 4. call client_check() or server_check() to check your node state
 * 5. if step4 state is true, than you can call method or signal to test your interface
 * 6. call client_quit() or server_quit() to stop your node
 */

#ifndef GDBUSINTERFACE_ADAPTER_H
#define GDBUSINTERFACE_ADAPTER_H

#include <string>
#include <functional>
#include <unordered_map>
#include <memory>
#include <cstdlib>
#include <functional>
enum class HSAE_GDBUS_TYPE {
    SYSTEM,
    SESSION
};

#define GDBUS_ENV_VAR_NAME  "DBUS_SESSION_BUS_ADDRESS"
// D-Bus socket 路径由 CMake 从 cmake/platforms.cmake 传入
// 每个平台有独立的 socket 路径配置
#ifndef HSBUS_DBUS_SOCKET
// fallback: 当不由 CMake 构建时使用默认值
#define HSBUS_DBUS_SOCKET "unix:path=/var/run/dbus/session_bus_socket"
#endif
#define GDBUS_ENV_VAR_VALUE HSBUS_DBUS_SOCKET
#define HSAE_GDBUS_NODE_TestObject    			"TestObject"
#define HSAE_GDBUS_NODE_AUTOCORE      			"AUTOCORE"
#define HSAE_GDBUS_NODE_TELEMATICS    			"TELEMATICS"
#define HSAE_GDBUS_NODE_INTERCORE     			"INTERCORE"
#define HSAE_GDBUS_NODE_HSM           			"HSM"
#define HSAE_GDBUS_NODE_LTE            			"LTE"
#define HSAE_GDBUS_NODE_GNSS          			"GNSS"
#define HSAE_GDBUS_NODE_UPDATE        			"UPDATE"
#define HSAE_GDBUS_NODE_WIFI          			"WIFI"
#define HSAE_GDBUS_NODE_ENGINEERSERVER			"ENGINEERSERVER"
#define HSAE_GDBUS_NODE_DATASERVICE   			"DATASERVICE"
#define HSAE_GDBUS_NODE_LOGSERVICE   			"LOGSERVICE"
#define HSAE_GDBUS_NODE_AUTOTEST                "AUTOTEST"
//BMS
#define HSAE_GDBUS_NODE_ADTransfer              "ADTransfer"
#define HSAE_GDBUS_NODE_Power                   "Power"
#define HSAE_GDBUS_NODE_Diag                    "Diag"
#define HSAE_GDBUS_NODE_DOIPSERVICE   			"DOIPSERVICE"
#define HSAE_GDBUS_NODE_OTASERVICE              "OTASERVICE"
#define HSAE_GDBUS_NODE_IPC                     "IPC"
#define HSAE_GDBUS_NODE_Hsbmcctl                "Hsbmcctl"
#define HSAE_GDBUS_NODE_GB32960 "GB32960"
#define HSAE_GDBUS_NODE_Camera "Camera"

class GDBusInterface_adapter {
public:
    GDBusInterface_adapter() = delete;
    ~GDBusInterface_adapter() = default;
    GDBusInterface_adapter(std::string name, HSAE_GDBUS_TYPE type = HSAE_GDBUS_TYPE::SESSION);

    ///client register signal cb
    void register_signal_cb(std::function<void(std::string)> cb);
    ///server register no return method cb
    void register_method_cb(std::function<void(std::string)> cb);
    ///server register string return method cb
    void register_method_cb(std::function<std::string(std::string)> cb);
    ///register log cb
    void register_hsaelogIf_cb(std::function<void(std::string)> cb);

    ///server init
    void server_init();

    ///server start event loop and block current thread
    void server_loop();

    ///server check event loop state, 1 -- ok, 0 -- fail
    bool server_check();

    ///server quit event loop, stop recv server signal
    void server_quit();

    ///client init
    void client_init();

    ///client start event loop and block current thread
    void client_loop();

    ///client check event loop state, 1 -- ok, 0 -- fail
    bool client_check();

    ///client quit event loop, stop recv server signal
    void client_quit();

    ///client remote call server method with return value
    std::string sync_call_ret_method(std::string in, bool* isSucc = NULL);
    ///client remote call server method
    void sync_call_method(std::string in, bool* isSucc = NULL);

    ///server broadcast signal call client method
    void emit_signal(std::string out);

    /**
     * client remote async call server method
     *
     * 此接口在版本1.07-3.00被废弃, 3.01启用。
     *
     * @deprecated 低频周期数据可使用此接口。除此之外，建议使用`sync_call_method`或`sync_call_ret_method`。
     *
     * @param in 接口的参数,Client调用Server方法的参数数据。
     *
     * @return 无返回值。
     */
    void async_call_method(std::string in);

    static void getHBusVersion();
private:
    void *gdbusImpl;
    int GDBus_BusType;
    std::string GDBus_BusName;
    std::string GDBus_ObjectPath;
    std::unordered_map<std::string, std::function<void *()>> nodeNameMap;
    void setGdbusEnv();
    static inline std::function<void(std::string)> logIf = NULL;
};

#endif // GDBUSINTERFACE_ADAPTER_H
