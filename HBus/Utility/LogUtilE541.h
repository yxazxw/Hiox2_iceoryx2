#ifndef LOG_UTIL_E541_H_
#define LOG_UTIL_E541_H_

#include <stdint.h>
#include <string>
#include <syslog.h>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <iomanip>
#include <thread>

#define LOG_E541_DEBUG(...) LogUtilE541::getInstance().LogI(LogUtilE541Level::LOG_E541_DEBUG, "[D][", std::this_thread::get_id(), "][", std::string(__FILE__ + std::string(__FILE__).find_last_of("/\\") + 1), ":", __LINE__, "]", "[", __func__, "]", ##__VA_ARGS__)

#define LOG_E541_INFO(...) LogUtilE541::getInstance().LogI(LogUtilE541Level::LOG_E541_INFO, "[I][", std::this_thread::get_id(), "][", std::string(__FILE__ + std::string(__FILE__).find_last_of("/\\") + 1), ":", __LINE__, "]", "[", __func__, "]", ##__VA_ARGS__)

#define LOG_E541_WARN(...) LogUtilE541::getInstance().LogI(LogUtilE541Level::LOG_E541_WARN, "[W][", std::this_thread::get_id(), "][", std::string(__FILE__ + std::string(__FILE__).find_last_of("/\\") + 1), ":", __LINE__, "]", "[", __func__, "]", ##__VA_ARGS__)

#define LOG_E541_ERR(...) LogUtilE541::getInstance().LogI(LogUtilE541Level::LOG_E541_ERR, "[E][", std::this_thread::get_id(), "][", std::string(__FILE__ + std::string(__FILE__).find_last_of("/\\") + 1), ":", __LINE__, "]", "[", __func__, "]", ##__VA_ARGS__)

enum class LogUtilE541Level
{
    LOG_E541_DEBUG = 0, // 打印 debug, info, warn, err
    LOG_E541_INFO = 1,  // 打印  info, warn, err
    LOG_E541_WARN = 2,  // 打印  warn, err
    LOG_E541_ERR = 3    // 打印  err
};

enum class LogUtilE541OutputMode
{
    MODE_E541_SYSLOG = 0,   // 打印到syslog(默认值)
    MODE_E541_STANDARD = 1, // 打印到标准输出流
};

enum class LogUtilE541GroupId
{
    GROUPID_AUTOCORE,        // NAD端-------通过spi与M核通信，处理Nad端远控等模块消息
    GROUPID_TELEMATICS,      // NAD端-------远控
    GROUPID_INTERCORE,       // A核 -------  核间通讯（A核与M核）
    GROUPID_HSM,             // A核-------硬件安全模块
    GROUPID_LTE,             // NAD端-------4G模块
    GROUPID_GNSS,            // NAD端-------全球卫星导航系统数据处理
    GROUPID_NAD_UPDATE,      // NAD端-------本地升级服务
    GROUPID_A_UPDATE,        // A核-------升级服务-update manager
    GROUPID_WIFI,            // NAD端-------WIFI服务
    GROUPID_ENGINEERSERVER,  // NAD端-------工程模式
    GROUPID_NAD_DATASERVICE, // NAD端-------SOMEIP通讯
    GROUPID_A_DATASERVICE,   // A核-------SOMEIP通讯
    GROUPID_DOIPSERVICE,     // A核 -------DoipService
    GROUPID_NAD_LOGSERVICE,  // NAD端-------日志服务
    GROUPID_A_LOGSERVICE,    // A核-------日志服务
    GROUPID_32960,           // NAD端-------新能源32960服务相关应用
};

class LogUtilE541
{

public:
    static LogUtilE541 &getInstance();
    LogUtilE541(const LogUtilE541 &) = delete;
    LogUtilE541 &operator=(const LogUtilE541 &) = delete;
    ~LogUtilE541();

    /// @brief 初始化
    /// @param minPrintLevel 最小输出等级
    /// LOG_E541_DEBUG，打印 debug, info, warn, err
    /// LOG_E541_INFO，打印  info, warn, err
    /// LOG_E541_WARN，打印  warn, err
    /// LOG_E541_ERR，打印   err
    ///
    /// @param id  groupId，见LogUtilE541GroupId
    ///
    ///
    void init(LogUtilE541Level minPrintLevel, LogUtilE541GroupId id);

    /// @brief 设置最小打印级别
    /// @param minPrintLevel  日志的最小打印级别，只有当日志级别等于或高于此值时，日志才会被打印
    void setMinPrintLevel(LogUtilE541Level minPrintLevel);

    /// @brief 设置日志输出模式
    /// @param mode 日志输出模式，决定了日志信息如何被输出。见LogUtilE541OutputMode
    void setOutputMode(LogUtilE541OutputMode mode);

    template <typename... Args>
    void LogI(LogUtilE541Level level, const Args &...args)
    {
        if (level >= mMinPrintLevel)
            Log(LOG_INFO, mOutputMode, groupName, args...);
    }



private:
    LogUtilE541();

    LogUtilE541Level mMinPrintLevel{LogUtilE541Level::LOG_E541_DEBUG};          // 最小打印级别
    LogUtilE541OutputMode mOutputMode{LogUtilE541OutputMode::MODE_E541_SYSLOG}; // 日志输出模式
    std::string groupName{"unknown"};

    template <typename T, typename... Args>
    static void ArgsToStream(std::stringstream &strStream, T &head, Args &...args)
    {
        strStream << head;
        if constexpr (sizeof...(args) > 0)
        {
            ArgsToStream(strStream, args...);
        }
    }

    template <typename... Args>
    static void Log(int level, LogUtilE541OutputMode mode, const std::string &groupName, const Args &...args)
    {
        static struct timespec ts = {0, 0};
        clock_gettime(CLOCK_REALTIME, &ts);

        std::stringstream strStream;

        if (mode == LogUtilE541OutputMode::MODE_E541_STANDARD)
        {
            std::tm *localTime = localtime(&ts.tv_sec);
            char buffer[80];
            strftime(buffer, sizeof(buffer), "%Y-%m-%d %H:%M:%S", localTime);
            strStream << '[' << buffer << ':' << ts.tv_nsec / 1000000 << ']' << '[' << groupName.c_str() << ']';
            ArgsToStream(strStream, args...);
            printf("%s\n", strStream.str().c_str());
        }
        else
        {
            strStream << '[' << ts.tv_nsec / 1000000 << 'm' << 's' << ']';
            ArgsToStream(strStream, args...);
            syslog(level, "%s", strStream.str().c_str());
        }
    }
};

#endif // LOG_UTIL_E541_H_
