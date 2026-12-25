/*************************************************
Author: jason
Date: 2018-8-12
Description:log design
Parameter:
Return:
**************************************************/
#include "log2syslog.h"
#include <syslog.h>

log2syslog::log2syslog() {
    openlog("Telematics", LOG_PID | LOG_CONS, LOG_LOCAL3);
    setlogmask(LOG_UPTO(LOG_INFO));
}

log2syslog::~log2syslog() {
    closelog();
}

void log2syslog::output(const std::string msg) {
    syslog(LOG_INFO, "%s \n", msg.c_str());
}

void log2syslog::setLogLevel(int level) {
    m_level = level;
}
