#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <algorithm>
#include <vector>
#include <functional>
#include "Utility.h"
#include "LogUtilE541.h"
#include "dbusinterface.h"


//#define DAN 1 //for 12/24 nidan test
#define GDBUS_TEST_CNT 1
#define NODE_NAME           HSAE_GDBUS_NODE_OTASERVICE
#define SERVICE_NAME        GDBusInterface_OTASERVICE
using methodfuncPtr = std::function<void(string)>;
using retmethodfuncPtr = std::function<string(string)>;
using namespace std;
int main (int argc, char *argv[])
{
    //初始化日志类
//    Utility::syslog_init();
    LogUtilE541::getInstance().init(LogUtilE541Level::LOG_E541_DEBUG, LogUtilE541GroupId::GROUPID_INTERCORE);
    LogUtilE541::getInstance().setOutputMode(LogUtilE541OutputMode::MODE_E541_STANDARD);

    while (1) {
        usleep(2000000);
    }
    return 0;

}










