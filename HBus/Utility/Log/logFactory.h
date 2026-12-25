/*************************************************
Author: jason
Date: 2018-8-12
Description:log design
Parameter:
Return:
**************************************************/
#ifndef LOGFACTORY_H
#define LOGFACTORY_H

#include <iostream>
#include <sstream>
#include "logOutputAbstract.h"
#include <stdarg.h>



#define LOG_PRODUCT_NAME "TBOX"
#define LOG_MODULE_NAME "Intercore"
#define HS_LOG_DEBUG(...)                     Utility::GetInstance()->logManager->logDebug( __func__,   __VA_ARGS__)
#define HS_LOG_INFO(...)                      Utility::GetInstance()->logManager->logInfo(  __func__,   __VA_ARGS__)
#define HS_LOG_WARNING(...)                   Utility::GetInstance()->logManager->logWarn(  __func__,   __VA_ARGS__)
#define HS_LOG_ERROR(...)                     Utility::GetInstance()->logManager->logError( __func__,   __VA_ARGS__)

typedef enum logLevel {
    LOGWARNING = 0,
    LOGERROR,
    LOGINFO,
    LOGDEBUG
} LOG_LEVEL;

typedef enum logOutPutType {
    LOG_TO_TTY = 0,
    LOG_TO_SYSLOG
} LOG_OUTPUTTYPE;

class logFactory {
protected:
    int level;
    int mode_m;
    struct timespec ts;
    logOutputAbstract *outputAbstract;
public:
    logFactory();

    logFactory(int mode = LOG_TO_TTY, int ulevel = LOGINFO);

    ~logFactory();

    std::string getLogLevelColor(LOG_LEVEL level);

    void logWarn(const char*, const char *format, ...);

    void logError(const char*, const char *format, ...);

    void logInfo(const char*, const char *format, ...);

    void logDebug(const char*, const char *format, ...);

};

#endif //LOGFACTORY_H
