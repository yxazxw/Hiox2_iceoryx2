#ifndef SERVICE_UTILITY_H
#define SERVICE_UTILITY_H

#include <mutex>
#include <list>
#include <string>
#include <ostream>
#include <cstring>
#include <vector>
#include <time.h>
#include <unistd.h>
#include <mutex>
#include <map>
#include <cstdio>
#include <string.h>
#include <functional>
#include <iomanip>
#include <memory>
#include <fstream>
#include <unistd.h>
#include <algorithm>
#include <bitset>
#include <sys/ioctl.h>
#include <algorithm>
#include "HSignal.h"
#include "threadpool.hpp"
#include "logFactory.h"
#include "ql_type.h"
#include "md5.h"


using namespace std;
#define MAX_CMD_RET_LEN 1024*10
#define U8   1
#define U16   2
#define U32   3
#define HEADLEN808 12

typedef int INT32;
typedef unsigned char BYTE;// uchar
typedef unsigned char BCD;//"12"->0x12
typedef unsigned short WORD;//2字节
typedef unsigned int DWORD;//4字节

struct CmdRet{
    bool ret;
    int ret_code;
    uint8_t data[MAX_CMD_RET_LEN];
    uint32_t len;
};

class CVirtualShell{
public:
    static CVirtualShell* getInstance();

    bool doCmd(const string cmd);
    void doCmdWithResult(const string cmd, struct CmdRet* cmd_ret);

private:
    CVirtualShell();

    static CVirtualShell* instance_;
    static std::mutex mtx_;
};


class Utility
{
public:
    static Utility* GetInstance();
    std::shared_ptr<ThreadPool> GetThreadPool();
    static logFactory* logManager;
    static uint16_t GetCRC(unsigned char *pdata, int length);
    static uint8_t FCS_calc(const uint8_t* data, size_t len);
    static uint8_t FCS808_calc(const uint8_t* headData, const uint8_t* bodyData, size_t bodylen);
    static void EndianSwap(uint8_t *pData, int startIndex, int length);
    static void memcpySwap(void* dest, void* src, int lenth);
    static const uint32_t crcTab16[];
    //ThreadPool m_execThread{50};
    void Hex2Bcd(uint8_t *data, int len);
    int BCDToInt(uint8_t value);
    string Hex2String(uint32_t len, uint8_t *data);
    //yx
    uint32_t numString2UInt(const string str, char type=U8, int offset =-1, int n=-1);
    double numString2double(const std::string str );
    float numString2float(const std::string str );
    list<string> split_lt( string str, string sep);
    vector<string> split_vtr( string str, string sep);
    pair<string,string> split_pair(string str, string sep);
    struct tm* getLocalDateTime();
    string getTimeStr808();
    string getTimeStr();
    uint32_t string2hexEx(uint8_t* dest, string& src);
    string hexEx2string(uint8_t* data, uint32_t len);
    std::string getDateFromat(bool isDateTime);
    int get_file_md5(const std::string &file_name, std::string &md5_value);

    static void syslog_init(); //初始化日志类
    static void print_full_line();

    //808cobs
    void staffData(char* src, uint SrcSize, char* dest, uint& destSize);
    void unStaffData(char* src, uint srcSize, char* dest, uint& destSize);

    bool isIPAddressValid(const char* pszIPAddr);
    std::string getSimpleFileText(const string filePath);
    bool checkDirExist(const string fileDir);
    uint8_t getBitValueByPosition(uint8_t *value, uint8_t pos, uint8_t bitLen);
	void hexdump(const void* p, int size);
private:
    static std::string sys_str_printw;

    Utility();
    std::shared_ptr<ThreadPool> m_execThread;    
    static Utility* m_instance;
    static std::mutex m_mtx;

};

#endif //SERVICE_UTILITY_H
