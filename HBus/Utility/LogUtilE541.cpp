#include "LogUtilE541.h"
#include <map>

LogUtilE541::LogUtilE541()
{
}

static std::map<LogUtilE541GroupId, int> logE541GroupIdMap{
    // NAD端
    {LogUtilE541GroupId::GROUPID_AUTOCORE, LOG_LOCAL0},
    {LogUtilE541GroupId::GROUPID_TELEMATICS, LOG_LOCAL1},
    {LogUtilE541GroupId::GROUPID_LTE, LOG_LOCAL2},
    {LogUtilE541GroupId::GROUPID_GNSS, LOG_LOCAL3},
    {LogUtilE541GroupId::GROUPID_NAD_UPDATE, LOG_LOCAL4},
    {LogUtilE541GroupId::GROUPID_WIFI, LOG_LOCAL5},
    {LogUtilE541GroupId::GROUPID_ENGINEERSERVER, LOG_LOCAL6},
    {LogUtilE541GroupId::GROUPID_NAD_DATASERVICE, LOG_LOCAL7},
    {LogUtilE541GroupId::GROUPID_NAD_LOGSERVICE, LOG_MAIL},
    {LogUtilE541GroupId::GROUPID_32960, LOG_NEWS},

    // A核
    {LogUtilE541GroupId::GROUPID_INTERCORE, LOG_LOCAL0},
    {LogUtilE541GroupId::GROUPID_HSM, LOG_LOCAL1},
    {LogUtilE541GroupId::GROUPID_A_UPDATE, LOG_LOCAL2},
    {LogUtilE541GroupId::GROUPID_A_DATASERVICE, LOG_LOCAL3},
    {LogUtilE541GroupId::GROUPID_DOIPSERVICE, LOG_LOCAL4},
    {LogUtilE541GroupId::GROUPID_A_LOGSERVICE, LOG_LOCAL5},
};

static std::map<LogUtilE541GroupId, std::string> logE541GroupNameMap{
    // NAD端
    {LogUtilE541GroupId::GROUPID_AUTOCORE, "[AutoCore]"},
    {LogUtilE541GroupId::GROUPID_TELEMATICS, "[Telematics]"},
    {LogUtilE541GroupId::GROUPID_LTE, "[LTE]"},
    {LogUtilE541GroupId::GROUPID_GNSS, "[GNSS]"},
    {LogUtilE541GroupId::GROUPID_NAD_UPDATE, "[NAD_Update]"},
    {LogUtilE541GroupId::GROUPID_WIFI, "[WIFI]"},
    {LogUtilE541GroupId::GROUPID_ENGINEERSERVER, "[EngineerServer]"},
    {LogUtilE541GroupId::GROUPID_NAD_DATASERVICE, "[NAD_DataService]"},
    {LogUtilE541GroupId::GROUPID_NAD_LOGSERVICE, "[NAD_LogService]"},
    {LogUtilE541GroupId::GROUPID_32960, "[32960]"},

    // A核
    {LogUtilE541GroupId::GROUPID_INTERCORE, "[InterCore]"},
    {LogUtilE541GroupId::GROUPID_HSM, "[HSM]"},
    {LogUtilE541GroupId::GROUPID_A_UPDATE, "[A_Update]"},
    {LogUtilE541GroupId::GROUPID_A_DATASERVICE, "[A_DataService]"},
    {LogUtilE541GroupId::GROUPID_DOIPSERVICE, "[DoipService]"},
    {LogUtilE541GroupId::GROUPID_A_LOGSERVICE, "[A_LogService]"},
};

void LogUtilE541::init(LogUtilE541Level minPrintLevel, LogUtilE541GroupId id)
{
    mMinPrintLevel = minPrintLevel;
    groupName = logE541GroupNameMap.at(id);
    openlog(logE541GroupNameMap.at(id).c_str(), LOG_PID | LOG_CONS, logE541GroupIdMap.at(id));
    setlogmask(LOG_UPTO(LOG_INFO)); // 输出不小于pri级别的日志
}

void LogUtilE541::setMinPrintLevel(LogUtilE541Level minPrintLevel)
{
    mMinPrintLevel = minPrintLevel;
}

void LogUtilE541::setOutputMode(LogUtilE541OutputMode mode)
{
    mOutputMode = mode;
}

LogUtilE541 &LogUtilE541::getInstance()
{
    static LogUtilE541 instance;
    return instance;
}

LogUtilE541::~LogUtilE541()
{
    closelog();
}
