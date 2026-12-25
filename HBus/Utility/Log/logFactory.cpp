/*************************************************
Author: jason
Date: 2018-8-12
Description:log design
Parameter:
Return:
**************************************************/
#include "logFactory.h"
#include "log2tty.h"
#include "log2syslog.h"
#include <cstring>

logFactory::logFactory() {
    outputAbstract = new log2tty();
    level = LOGINFO;
}

logFactory::logFactory(int mode, int ulevel) {
    if (mode == (int) LOG_TO_TTY)
        outputAbstract = new log2tty();
    else
        outputAbstract = new log2syslog();

    level = ulevel;
    mode_m = mode;
    outputAbstract->setLogLevel(level);
}

logFactory::~logFactory() {
    delete outputAbstract;
}

void logFactory::logWarn(const char* funcname, const char *format, ...) {
    if (level >= LOGWARNING) {
        va_list args;
        va_start(args, format);
        char logBuff[512];
        memset(logBuff, 0, sizeof(logBuff));
        vsprintf(logBuff, format, args);
        va_end(args);
        clock_gettime(CLOCK_MONOTONIC, &ts);
        std::stringstream ss;
        ss << getLogLevelColor(LOGWARNING)<< LOG_PRODUCT_NAME<<LOG_MODULE_NAME<<"[WARNN]"<<"["<< funcname <<"]" ;
        ss << logBuff;
        outputAbstract->output(ss.str());
    }

}

void logFactory::logError(const char* funcname, const char *format, ...) {
    if (level >= LOGERROR) {
        va_list args;
        va_start(args, format);
        char logBuff[512];
        memset(logBuff, 0, sizeof(logBuff));
        vsprintf(logBuff, format, args);
        va_end(args);
        clock_gettime(CLOCK_MONOTONIC, &ts);
        std::stringstream ss;
        ss << getLogLevelColor(LOGERROR)<< LOG_PRODUCT_NAME<<LOG_MODULE_NAME<<"[ERROR]"<<"["<< funcname <<"]" ;
        ss << logBuff;
        outputAbstract->output(ss.str());
    }

}

void logFactory::logInfo(const char* funcname, const char *format, ...) {
    if (level >= LOGINFO) {
        va_list args;
        va_start(args, format);
        char logBuff[512];
        memset(logBuff, 0, sizeof(logBuff));
        vsprintf(logBuff, format, args);
        va_end(args);
        clock_gettime(CLOCK_MONOTONIC, &ts);
        std::stringstream ss;
        ss << getLogLevelColor(LOGINFO)<< LOG_PRODUCT_NAME<<LOG_MODULE_NAME<<"[INFO ]"<<"["<< funcname <<"]" ;
        ss << logBuff;
        outputAbstract->output(ss.str());
    }

}

void logFactory::logDebug(const char* funcname, const char *format, ...) {
    if (level >= LOGDEBUG) {
        va_list args;
        va_start(args, format);
        char logBuff[512];
        memset(logBuff, 0, sizeof(logBuff));
        vsprintf(logBuff, format, args);
        va_end(args);
        clock_gettime(CLOCK_MONOTONIC, &ts);
        std::stringstream ss;
        ss << getLogLevelColor(LOGDEBUG)<< LOG_PRODUCT_NAME<<LOG_MODULE_NAME<<"[DEBUG]"<<"["<< funcname <<"]" ;
        ss << logBuff;
        outputAbstract->output(ss.str());
    }

}

std::string logFactory::getLogLevelColor(LOG_LEVEL level) {
    switch (level) {
        case LOGDEBUG: return "\033[0m"; // White
        case LOGINFO: return "\033[0m"; // White
        case LOGWARNING: return "\033[33m"; // Yellow
        case LOGERROR: return "\033[31m"; // Red
        default: return "\033[0m"; // Reset
    }
}
