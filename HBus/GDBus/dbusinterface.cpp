#include "dbusinterface.h"
#include "gdbusPlantform.h"

using namespace hsaegdbusinterfacev1_1;
GDBusInterface_adapter::GDBusInterface_adapter(std::string name, HSAE_GDBUS_TYPE type)
    : GDBus_BusType(type == HSAE_GDBUS_TYPE::SESSION ? G_BUS_TYPE_SESSION : G_BUS_TYPE_SYSTEM),
      GDBus_BusName("org.gtk.HSAE." + name),
      GDBus_ObjectPath("/org/gtk/HSAE/" + name)
{
#ifdef CROSS_COMPILE_MODE
        setGdbusEnv();
#endif
    nodeNameMap = {
        {HSAE_GDBUS_NODE_AUTOCORE,              []() { return (void*)GDBusInterface_Autocore::getIns(); }},
        {HSAE_GDBUS_NODE_INTERCORE,             []() { return (void*)GDBusInterface_Intercore::getIns(); }},
        {HSAE_GDBUS_NODE_HSM,                   []() { return (void*)GDBusInterface_HSM::getIns(); }},
        {HSAE_GDBUS_NODE_LTE,                   []() { return (void*)GDBusInterface_LTE::getIns(); }},
        {HSAE_GDBUS_NODE_GNSS,                  []() { return (void*)GDBusInterface_GNSS::getIns(); }},
        {HSAE_GDBUS_NODE_UPDATE,                []() { return (void*)GDBusInterface_UPDATE::getIns(); }},
        {HSAE_GDBUS_NODE_WIFI,                  []() { return (void*)GDBusInterface_WIFI::getIns(); }},
        {HSAE_GDBUS_NODE_ENGINEERSERVER,        []() { return (void*)GDBusInterface_ENGINEERSERVER::getIns(); }},
        {HSAE_GDBUS_NODE_DATASERVICE,           []() { return (void*)GDBusInterface_DATASERVICE::getIns(); }},
        {HSAE_GDBUS_NODE_DOIPSERVICE,           []() { return (void*)GDBusInterface_DOIPSERVICE::getIns(); }},
        {HSAE_GDBUS_NODE_TELEMATICS,            []() { return (void*)GDBusInterface_TELEMATICS::getIns(); }},
        {HSAE_GDBUS_NODE_LOGSERVICE,            []() { return (void*)GDBusInterface_LOGSERVICE::getIns(); }},
        {HSAE_GDBUS_NODE_AUTOTEST,              []() { return (void*)GDBusInterface_AUTOTEST::getIns(); }},
        {HSAE_GDBUS_NODE_OTASERVICE,            []() { return (void*)GDBusInterface_OTASERVICE::getIns(); }},        
        {HSAE_GDBUS_NODE_TestObject,            []() { return (void*)GDBusInterface_hsaetest::getIns(); }},
        {HSAE_GDBUS_NODE_ADTransfer,            []() { return (void*)GDBusInterface_ADTransfer::getIns(); }},
        {HSAE_GDBUS_NODE_Power,                 []() { return (void*)GDBusInterface_Power::getIns(); }},
        
        {HSAE_GDBUS_NODE_IPC,                   []() { return (void*)GDBusInterface_IPC::getIns(); }},
        {HSAE_GDBUS_NODE_Diag,                  []() { return (void*)GDBusInterface_Diag::getIns(); }},
        {HSAE_GDBUS_NODE_Hsbmcctl,              []() { return (void*)GDBusInterface_Hsbmcctl::getIns(); }},        
        {HSAE_GDBUS_NODE_GB32960, []() { return (void*)GDBusInterface_GB32960::getIns(); }},
        {HSAE_GDBUS_NODE_Camera, []() { return (void*)GDBusInterface_Camera::getIns(); }}

    };
    gdbusImpl = nodeNameMap[name]();
}

void GDBusInterface_adapter::register_signal_cb(std::function<void(std::string)> cb) {
    static_cast<AbstractGDBusInterface*>(gdbusImpl)->register_signal_cb(cb);
}

void GDBusInterface_adapter::register_method_cb(std::function<void(std::string)> cb) {
    static_cast<AbstractGDBusInterface*>(gdbusImpl)->register_method_cb(cb);
}

void GDBusInterface_adapter::register_method_cb(std::function<std::string(std::string)> cb) {
    static_cast<AbstractGDBusInterface*>(gdbusImpl)->register_method_cb(cb);
}

void GDBusInterface_adapter::register_hsaelogIf_cb(std::function<void(std::string)> cb) {
    logIf = cb;
    static_cast<AbstractGDBusInterface*>(gdbusImpl)->register_hsaelogIf_cb(cb);
}

void GDBusInterface_adapter::server_init() {
    static_cast<AbstractGDBusInterface*>(gdbusImpl)->gdbus_basic_value_init(static_cast<GBusType>(GDBus_BusType), GDBus_BusName, GDBus_ObjectPath);
    static_cast<AbstractGDBusInterface*>(gdbusImpl)->server_init();
}

void GDBusInterface_adapter::server_loop() {
    static_cast<AbstractGDBusInterface*>(gdbusImpl)->server_loop();
}

void GDBusInterface_adapter::client_init() {
    static_cast<AbstractGDBusInterface*>(gdbusImpl)->gdbus_basic_value_init(static_cast<GBusType>(GDBus_BusType), GDBus_BusName, GDBus_ObjectPath);
    static_cast<AbstractGDBusInterface*>(gdbusImpl)->client_init();
}

void GDBusInterface_adapter::client_loop() {
    static_cast<AbstractGDBusInterface*>(gdbusImpl)->client_loop();
}

bool GDBusInterface_adapter::client_check() {
    return static_cast<AbstractGDBusInterface*>(gdbusImpl)->client_check();
}

bool GDBusInterface_adapter::server_check()
{
    return static_cast<AbstractGDBusInterface*>(gdbusImpl)->server_check();
}

void GDBusInterface_adapter::server_quit(){
    static_cast<AbstractGDBusInterface*>(gdbusImpl)->server_quit();
}

void GDBusInterface_adapter::client_quit(){
    static_cast<AbstractGDBusInterface*>(gdbusImpl)->client_quit();
}

std::string GDBusInterface_adapter::sync_call_ret_method(std::string in, bool* isSucc) {
    return static_cast<AbstractGDBusInterface*>(gdbusImpl)->ret_method_sync_call(in, isSucc);
}

void GDBusInterface_adapter::sync_call_method(std::string in, bool* isSucc) {
    static_cast<AbstractGDBusInterface*>(gdbusImpl)->method_sync_call(in, isSucc);
}

void GDBusInterface_adapter::emit_signal(std::string out) {
    (static_cast<AbstractGDBusInterface*>(gdbusImpl))->emit_signal(out);
}

void GDBusInterface_adapter::async_call_method(std::string in) {
#if MY_MACRO_GDBUS_VERSION > 300
    (static_cast<AbstractGDBusInterface*>(gdbusImpl))->method_async_call(in);
#endif
}

void GDBusInterface_adapter::setGdbusEnv()
{
    const char* varName  = GDBUS_ENV_VAR_NAME;
    const char* varValue = GDBUS_ENV_VAR_VALUE;
    if (setenv(varName, varValue, 1) == 0)
    {
        std::cout << "hsae gdbus Environment variable set: " << varName << " = " << varValue << std::endl;
    }
    else
    {
        std::cerr << "hsae gdbus Failed to set environment variable." << std::endl;
    }
    const char* value = std::getenv(varName);
    if (value)
    {
        std::cout << "hsae gdbus Retrieved environment variable: " << varName << " = " << value << std::endl;
    }
    else
    {
        std::cerr << "hsae gdbus Environment variable not found." << std::endl;
    }
}

void GDBusInterface_adapter::getHBusVersion() {
    std::ostringstream oss;
    oss.precision(2);
    oss << std::fixed;
    float version = (float)MY_MACRO_GDBUS_VERSION / 100.0;
    oss << "HBUS cur version: " << version;
    std::string tmp = oss.str();
    if (logIf != NULL)
        logIf(tmp);
    else
        g_print("HBUS cur version: %.2f\n", version);
}

