/*************************************************
Author: jason
Date: 2018-8-12
Description:log design
Parameter:
Return:
**************************************************/
#include "log2tty.h"

std::string log2tty::getTimeStr()
{
    struct timeval tv;
    gettimeofday(&tv, NULL);
    struct tm* tm_info = localtime(&tv.tv_sec);

    char buffer[30];
    strftime(buffer, 30, "%Y-%m-%d %H:%M:%S", tm_info);
    char currentTime[40];
    snprintf(currentTime, 40, "%s.%06ld ", buffer, tv.tv_usec);
    return std::string(currentTime);
}

void log2tty::output(const std::string msg) {
    std::cout<< getTimeStr()<< msg << "\033[0m" << std::endl;
}

void log2tty::setLogLevel(int level) {
    m_level = level;
}
