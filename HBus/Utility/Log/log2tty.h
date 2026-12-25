/*************************************************
Author: jason
Date: 2018-8-12
Description:log design
Parameter:
Return:
**************************************************/
#ifndef LOG2TTY_H
#define LOG2TTY_H

#include "logOutputAbstract.h"
#include <logFactory.h>
#include "Utility.h"
#include "string.h"
#include <iostream>
#include <sys/time.h>
class log2tty : public logOutputAbstract {
public:
    log2tty() = default;
    ~log2tty() override = default;
    std::string getTimeStr();
    void output(const std::string msg) override;
    void setLogLevel(int level) override;
    int m_level;



};

#endif
