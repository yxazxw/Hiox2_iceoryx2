/*************************************************
Author: jason
Date: 2018-8-12
Description:log design
Parameter:
Return:
**************************************************/
#ifndef LOGOUTPUTABSTRACT_H
#define LOGOUTPUTABSTRACT_H

#include <iostream>

class logOutputAbstract {
public:
    logOutputAbstract() = default;

    virtual ~logOutputAbstract() = default;

    virtual void output(const std::string msg) = 0;

    virtual void setLogLevel(int level) = 0;
};

#endif
