/*************************************************
Author: jason
Date: 2018-8-12
Description:log design
Parameter:
Return:
**************************************************/
#ifndef LOG2SYSLOG_H
#define LOG2SYSLOG_H

#include "logOutputAbstract.h"
#include <iostream>
#include <logFactory.h>
class log2syslog : public logOutputAbstract {
public:
    log2syslog();

    ~log2syslog() override;

    void output(const std::string msg) override;
    void setLogLevel(int level) override;

    int m_level;
};

#endif
