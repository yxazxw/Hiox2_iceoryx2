
#include "Utility.h"
CVirtualShell* CVirtualShell::instance_ = NULL;
std::mutex CVirtualShell::mtx_;
CVirtualShell::CVirtualShell()
{
}

CVirtualShell* CVirtualShell::getInstance()
{
    if(instance_ == NULL)
    {
        mtx_.lock();
        if(instance_ == NULL)
            instance_ = new CVirtualShell();
        mtx_.unlock();
    }

    return instance_;
}

bool CVirtualShell::doCmd(const string cmd)
{
    if(""==cmd){

        return false;
    }

    FILE *file = popen(cmd.c_str(), "r");

    if(NULL == file)
    {
        return false;
    }

    char ret_data[MAX_CMD_RET_LEN] = {0};
    fread(ret_data, sizeof(char), MAX_CMD_RET_LEN - 1, file);
    ret_data[MAX_CMD_RET_LEN-1]='\0';

    return (pclose(file) == 0);
}

void CVirtualShell::doCmdWithResult(const string cmd, CmdRet * cmd_ret)
{
    memset(cmd_ret, '\0', sizeof(CmdRet));

    if(NULL == cmd_ret)
    {
        cmd_ret->ret = false;

        return;
    }

    if("" == cmd)
    {
        cmd_ret->ret = false;

        return;
    }

    FILE* file=popen(cmd.c_str(), "r");

    if(NULL==file)
    {
        cmd_ret->ret = false;

        return;
    }

    cmd_ret->len = fread(cmd_ret->data, sizeof(char), MAX_CMD_RET_LEN-1, file);

    cmd_ret->ret_code = pclose(file);

    cmd_ret->ret = (cmd_ret->ret_code == 0);

}


//========================================================================================================================

Utility* Utility::m_instance = NULL;
std::mutex Utility::m_mtx;
logFactory* Utility::logManager = NULL;
std::string Utility::sys_str_printw;

Utility::Utility()
{
    m_execThread = std::make_shared<ThreadPool>(10);
}

Utility* Utility::GetInstance()
{
    if(m_instance == NULL)
    {
        m_mtx.lock();
        if(m_instance == NULL)
            m_instance = new Utility();
        m_mtx.unlock();
    }
    if(logManager == NULL)
    {
        logManager = new logFactory(LOG_TO_TTY, LOGDEBUG);
    }
    return m_instance;
}

std::shared_ptr<ThreadPool> Utility::GetThreadPool()
{
    printf("===>thread_pool, %p\n", m_execThread.get());
    return m_execThread;
}

const uint32_t Utility::crcTab16[] = {
                0x0000, 0x1189, 0x2312, 0x329b, 0x4624, 0x57ad, 0x6536, 0x74bf,
                0x8c48, 0x9dc1, 0xaf5a, 0xbed3, 0xca6c, 0xdbe5, 0xe97e, 0xf8f7,
                0x1081, 0x0108, 0x3393, 0x221a, 0x56a5, 0x472c, 0x75b7, 0x643e,
                0x9cc9, 0x8d40, 0xbfdb, 0xae52, 0xdaed, 0xcb64, 0xf9ff, 0xe876,
                0x2102, 0x308b, 0x0210, 0x1399, 0x6726, 0x76af, 0x4434, 0x55bd,
                0xad4a, 0xbcc3, 0x8e58, 0x9fd1, 0xeb6e, 0xfae7, 0xc87c, 0xd9f5,
                0x3183, 0x200a, 0x1291, 0x0318, 0x77a7, 0x662e, 0x54b5, 0x453c,
                0xbdcb, 0xac42, 0x9ed9, 0x8f50, 0xfbef, 0xea66, 0xd8fd, 0xc974,

                0x4204, 0x538d, 0x6116, 0x709f, 0x0420, 0x15a9, 0x2732, 0x36bb,
                0xce4c, 0xdfc5, 0xed5e, 0xfcd7, 0x8868, 0x99e1, 0xab7a, 0xbaf3,
                0x5285, 0x430c, 0x7197, 0x601e, 0x14a1, 0x0528, 0x37b3, 0x263a,
                0xdecd, 0xcf44, 0xfddf, 0xec56, 0x98e9, 0x8960, 0xbbfb, 0xaa72,
                0x6306, 0x728f, 0x4014, 0x519d, 0x2522, 0x34ab, 0x0630, 0x17b9,
                0xef4e, 0xfec7, 0xcc5c, 0xddd5, 0xa96a, 0xb8e3, 0x8a78, 0x9bf1,
                0x7387, 0x620e, 0x5095, 0x411c, 0x35a3, 0x242a, 0x16b1, 0x0738,
                0xffcf, 0xee46, 0xdcdd, 0xcd54, 0xb9eb, 0xa862, 0x9af9, 0x8b70,

                0x8408, 0x9581, 0xa71a, 0xb693, 0xc22c, 0xd3a5, 0xe13e, 0xf0b7,
                0x0840, 0x19c9, 0x2b52, 0x3adb, 0x4e64, 0x5fed, 0x6d76, 0x7cff,
                0x9489, 0x8500, 0xb79b, 0xa612, 0xd2ad, 0xc324, 0xf1bf, 0xe036,
                0x18c1, 0x0948, 0x3bd3, 0x2a5a, 0x5ee5, 0x4f6c, 0x7df7, 0x6c7e,
                0xa50a, 0xb483, 0x8618, 0x9791, 0xe32e, 0xf2a7, 0xc03c, 0xd1b5,
                0x2942, 0x38cb, 0x0a50, 0x1bd9, 0x6f66, 0x7eef, 0x4c74, 0x5dfd,
                0xb58b, 0xa402, 0x9699, 0x8710, 0xf3af, 0xe226, 0xd0bd, 0xc134,
                0x39c3, 0x284a, 0x1ad1, 0x0b58, 0x7fe7, 0x6e6e, 0x5cf5, 0x4d7c,

                0xc60c, 0xd785, 0xe51e, 0xf497, 0x8028, 0x91a1, 0xa33a, 0xb2b3,
                0x4a44, 0x5bcd, 0x6956, 0x78df, 0x0c60, 0x1de9, 0x2f72, 0x3efb,
                0xd68d, 0xc704, 0xf59f, 0xe416, 0x90a9, 0x8120, 0xb3bb, 0xa232,
                0x5ac5, 0x4b4c, 0x79d7, 0x685e, 0x1ce1, 0x0d68, 0x3ff3, 0x2e7a,
                0xe70e, 0xf687, 0xc41c, 0xd595, 0xa12a, 0xb0a3, 0x8238, 0x93b1,
                0x6b46, 0x7acf, 0x4854, 0x59dd, 0x2d62, 0x3ceb, 0x0e70, 0x1ff9,
                0xf78f, 0xe606, 0xd49d, 0xc514, 0xb1ab, 0xa022, 0x92b9, 0x8330,
                0x7bc7, 0x6a4e, 0x58d5, 0x495c, 0x3de3, 0x2c6a, 0x1ef1, 0x0f78,
};

uint16_t Utility::GetCRC(unsigned char *pdata, int length)
{
    unsigned short crc = 0xffff;

    while (length > 0)
    {
        crc = (crc >> 8) ^ crcTab16[(crc ^ *pdata) & 0xff];
        length--;
        pdata++;
    }

    return ~crc;
}


/****************************************
 * name:    异或校验
 * arg:     data 待校验数据； len待校验数据长度
 * Feature: x与0异或==x，x与1异或==取反
 * **************************************/
uint8_t Utility::FCS_calc(const uint8_t* data, size_t len)
{
    // uint8_t FCS = 0;

    // for (uint32_t i = startIndex; i < len; i++)
    // {
    //     FCS ^= data[i];
    // }
    // return FCS;
    uint8_t bcc = *(uint8_t *)data;
    uint8_t *p = (uint8_t *)data +1;
    if (NULL == data || len <= 0)
    {
        return 0;
    }
    while (--len)
    {
        bcc ^= *p;
        p++;
    }
//    printf("===>FCS_calc, %x\n", bcc);
    return bcc;
    
}

/****************************************
 * name:    808异或校验
 * arg:     headData bodyData待校验数据； bodylen 待校验数据长度
 * Feature: x与0异或==x，x与1异或==取反
 * **************************************/
uint8_t Utility::FCS808_calc(const uint8_t* headData, const uint8_t* bodyData, size_t bodylen)
{
    uint8_t checkByte = 0;
    uint8_t checkByte2 = 0;
    size_t len = HEADLEN808;
    checkByte = Utility::FCS_calc(headData, len);
    checkByte2 = Utility::FCS_calc(bodyData, bodylen);
    checkByte = checkByte^checkByte2;
    return checkByte;
}

/****************************************
 * name:    16进制数转BCD码
 * arg:     data 待转换的数组， len  data中转换的数量
 * Feature: 99以内的十进制转BCD(Hex),yx认为命名Dec2Hex更合适，例子：十进制25-> 0010 0101(0x25)
 * **************************************/
void Utility::Hex2Bcd(uint8_t *data, int len)
{
    uint8_t tmp;
    for (int i = 0; i < len; i++)
    {
        if(data[i] > 99)
        {
            data[i] = 99;
        }
        tmp = data[i] / 10;
        data[i] = (data[i] % 10) + (tmp << 4);
    }
}

//BCD(Hex)转 十进制
int Utility::BCDToInt(uint8_t value)
{
    int temp = 0;
    temp = (value>>4)*10;
    temp += value&0x0f;
    return temp;
}

string Utility::Hex2String(uint32_t len, uint8_t *data)
{
    string data_str;
    char tmp[4];

    if(len <= 128)
    {
        for(uint i = 0; i < len; i++)
        {
            sprintf(tmp, "%02x ", data[i]);
            data_str += tmp;
        }
    }
    else {
//        LogManager::INFO("Hex2String len over 128");
    }
    return data_str;
}

//str：asc字符串 type:类型约束 pos起点，off偏移量
uint32_t Utility::numString2UInt(const std::string str , char type, int pos, int off)
{
    uint32_t sum = 0;
    uint32_t upperLimit = 0;
    uint32_t lowerLimit = 0;
    std::string strTemp = str;

    uint32_t strlen = str.size();
    if(str.size() == 0)
        return 0;

    if((pos!=-1)&&(off!=-1))
    {
        if((pos+off)<=strlen)
        {
            strTemp = str.substr(pos,off);
            strlen = strTemp.size();
        }
        else
        {
            return 0;
        }
    }

    switch (type) {
    case U8:
        upperLimit = 255;
        lowerLimit = 0;
        break;
    case U16:
        upperLimit = 65535;
        lowerLimit = 0;
        break;
    case U32:
        upperLimit = 2147483647;
        lowerLimit = 0;
        break;
    default:
        return 0;
        break;
    }
//    printf("strTemp.size() = %d \n", strTemp.size());
    for(int i=0; i<strlen; i++)
    {
        if((strTemp.at(i)>= '0') && (strTemp.at(i)<= '9'))
        {
            if(i!=0)
                sum *=10;
            sum += (strTemp.at(i) - '0');
        }
//        printf("sum = %d \n", sum);
        if((sum < lowerLimit) || (sum > upperLimit))
            return 0;
    }
    return sum;
}

//精度小数点后6位
double Utility::numString2double(const std::string str )
{
    double sum = 0.0;
    double decimals = 10.0;
    int sta = 0;
    std::string strTemp = str;
    uint32_t strlen = strTemp.size();
    if((strlen == 0) || (strlen>=13))
        return 0.0;
//    printf("strTemp.size() = %d \n", strTemp.size());
    for(int i=0; i<strlen; i++)
    {
        if((strTemp.at(i)>= '0') && (strTemp.at(i)<= '9') && (sta == 0))
        {
            if(i!=0)
                sum *=10.0;
            sum += (double)(strTemp.at(i) - '0');
        }
        else if(strTemp.at(i) == '.')
        {
            sta = 1;
        }
        else if((strTemp.at(i)>= '0') && (strTemp.at(i)<= '9') && (sta == 1))
        {
            sum += (double)(strTemp.at(i) - '0')/decimals;
            decimals *= 10.0;
        }
    }
    return sum;
}

//
float Utility::numString2float(const std::string str )
{
    float sum = 0.0;
    float decimals = 10.0;
    int sta = 0;
    std::string strTemp = str;
    uint32_t strlen = strTemp.size();
    if((strlen == 0) || (strlen>=13))
        return 0.0;
//    printf("strTemp.size() = %d \n", strTemp.size());
    for(int i=0; i<strlen; i++)
    {
        if((strTemp.at(i)>= '0') && (strTemp.at(i)<= '9') && (sta == 0))
        {
            if(i!=0)
                sum *=10.0;
            sum += (float)(strTemp.at(i) - '0');
        }
        else if(strTemp.at(i) == '.')
        {
            sta = 1;
        }
        else if((strTemp.at(i)>= '0') && (strTemp.at(i)<= '9') && (sta == 1))
        {
            sum += (float)(strTemp.at(i) - '0')/decimals;
            decimals *= 10.0;
        }
    }
    return sum;
}

/****************************************
 * name:    字符串分割
 * arg:     str:传入的原始字符串， sep:分隔符，如果传入字符串，则传入的字符串中每个字符均为分割符
 * return:  相应的格式
 * Feature: 1.不破坏传入的原始字符串，2.空格也认为是分隔符
 * **************************************/
list<string> Utility::split_lt( string str, string sep)
{
    string strSrc;
    char *p = NULL;
    char* s = NULL;
    const char* delim= NULL;
    list<string> templist;

    for(uint i=0;i<str.size();i++)
        strSrc+=str.at(i);
    s = (char*)strSrc.c_str();
    delim = sep.c_str();

    p = strtok(s,delim);
    //如果无法分隔，则返回源字符串
    if(strncmp((const char*)p,str.c_str(),str.size()) ==0)
    {
        templist.clear();
        templist.emplace_back(string(p));
        return templist;
    }
    else
    {
        templist.emplace_back(string(p));
    }
    while((p=strtok(NULL,delim)))
    {
        templist.emplace_back(string(p));
    }
    return templist;
}

vector<string> Utility::split_vtr( string str, string sep)
{
    string strSrc;
    char *p = NULL;
    char* s = NULL;
    const char* delim= NULL;
    vector<string> tempVector;

    for(uint i=0;i<str.size();i++)
        strSrc+=str.at(i);
    s = (char*)strSrc.c_str();
    delim = sep.c_str();

    p = strtok(s,delim);
    if(strncmp((const char*)p,str.c_str(),str.size()) ==0)
    {
        tempVector.clear();
        tempVector.emplace_back(string(p));
        return tempVector;
    }
    else
    {
        tempVector.emplace_back(string(p));
    }
    while((p=strtok(NULL,delim)))
    {
        tempVector.emplace_back(string(p));
    }
    return tempVector;
}

pair<string,string> Utility::split_pair(string str, string sep)
{
    string strSrc;
    char *p = NULL;
    char* s = NULL;
    const char* delim= NULL;
    pair<string,string> tempPair;

    for(uint i=0; i<str.size(); i++)
        strSrc+=str.at(i);
    s = (char*)strSrc.c_str();
    delim = sep.c_str();

    p = strtok(s,delim);
    if(strncmp((const char*)p,str.c_str(),str.size()) ==0)
    {
        tempPair = std::make_pair("error", "Null");
        return tempPair;
    }
    else
    {
        tempPair.first = string(p);
//        printf("%s\n",p);
    }
    while((p=strtok(NULL,delim)))
    {
        tempPair.second = string(p);
//        printf("%s\n",p);
    }
    return tempPair;
}

//exp: 19/08/01/17/45/20
struct tm* Utility::getLocalDateTime()
{
    time_t tm;
    time(&tm);
    localtime(&tm);
    struct tm * pTM;
    pTM = localtime(&tm);
    return pTM;
}

string Utility::getTimeStr()
{
    time_t tm;
    time(&tm);
    localtime(&tm);
    struct tm * pTM;
    pTM = localtime(&tm);
    char tbuff[100]={0};
    sprintf(tbuff,"%d/%d/%d %d:%d:%d ",
           pTM->tm_year + 1900,
           pTM->tm_mon + 1,
           pTM->tm_mday,
           pTM->tm_hour,
           pTM->tm_min,
           pTM->tm_sec );
    return string(tbuff);
}

/**
 * @brief 获取时间
 * @param getTimeStr808 true:200407102520(yyMMddhhmmss)
 */
string Utility::getTimeStr808()
{
    time_t tm;
    time(&tm);
    localtime(&tm);
    struct tm * pTM;
    pTM = localtime(&tm);
    char tbuff[100]={0};
    int year = pTM->tm_year;
//    printf("year = %d \n",year);
    if(year>=100)
        year =year -100;
    snprintf(tbuff,100,"%02d%02d%02d%02d%02d%02d",
           year,
           pTM->tm_mon + 1,
           pTM->tm_mday,
           pTM->tm_hour,
           pTM->tm_min,
           pTM->tm_sec);
//    printf("tbuff = %s \n",tbuff);
    return string(tbuff);
}

/**
 * @brief 获取时间
 * @param isDateTime true:20200407102520(yyyyMMddhhmmss)  false:20200407(yyyyMMdd)
 */
string Utility::getDateFromat(bool isDateTime)
{
    time_t timep;
    struct tm *p;
    time( &timep );
    p = localtime( &timep );
    std::stringstream strStream;
    if(isDateTime)
    {
        strStream<<(p->tm_year + 1900)<<"-"<<setw(2)<<setfill('0')<<(p->tm_mon + 1)<<"-"<<setw(2)<<setfill('0')<<p->tm_mday \
            <<"_"<<setw(2)<<setfill('0')<<p->tm_hour<<":"<<setw(2)<<setfill('0')<<p->tm_min<<":"<<setw(2)<<setfill('0')<<p->tm_sec;
    }
    else{
        strStream<<(p->tm_year + 1900)<<setw(2)<<setfill('0')<<(p->tm_mon + 1)<<setw(2)<<setfill('0')<<p->tm_mday;
    }
    return strStream.str();
}

// mcu<->soc PN\SW\HW\NCF
// 0x12 0x34 0x56 0x78-> "12345678"
string Utility::hexEx2string(uint8_t* data, uint32_t len)
{
    uint8_t hbit = 0;
    uint8_t lbit = 0;
    string str;
    uint32_t i = 0;
    char buf[100]={0};
    for(i=0; i<len; i++)
    {
        hbit = (0xf0 & data[i])>>4;
        lbit = (0x0f & data[i]);
        sprintf(buf,"%01x%01x",hbit,lbit);
        str += buf;
    }
    return str;
}

//  "12345678" -> 0x12 0x34 0x56 0x78
uint32_t Utility::string2hexEx(uint8_t* dest, string& src)
{
    uint8_t hbit = 0;
    uint8_t lbit = 0;
    uint32_t i = 0;
    uint32_t j = 0;
    uint32_t len = 0;
    len = src.length();
    string srcStr=src;
    string destStr;
//    std::cout<<"len = "<<len <<std::endl;
    if(len%2!=0)
    {
        len++;
        srcStr = "0"+srcStr;
    }
    for(i=0; i<len; i=i+2)
    {
        destStr = srcStr.substr(i,1);
        hbit = std::stoi(destStr,0,16);
        hbit = (uint8_t)(hbit<<4);

        destStr = srcStr.substr(i+1,1);
        lbit = std::stoi(destStr,0,16);
        dest[j++] = hbit+lbit;
    }
    return j;
}

//0x7e->0x7d 0x02 || 0x7d->0x7d 0x01
void Utility::staffData(char* src, uint SrcSize, char* dest, uint& destSize)
{
    vector<char> cacheDst;
    cacheDst.clear();
    cacheDst.emplace_back(0x7e);
    for(int i=0; i<SrcSize; i++)
    {
        if( *(src+i) == 0x7e)
        {
            cacheDst.emplace_back(0x7d);
            cacheDst.emplace_back(0x02);
        }
        else if( *(src+i)==0x7d)
        {
            cacheDst.emplace_back(0x7d);
            cacheDst.emplace_back(0x01);
        }
        else
        {
            cacheDst.emplace_back(*(src+i));
        }
    }
    cacheDst.emplace_back(0x7e);
    memcpy(dest, cacheDst.data(), cacheDst.size());
    destSize = cacheDst.size();
}

//0x7e->0x7d 0x02 || 0x7d->0x7d 0x01
void Utility::unStaffData(char* src, uint srcSize, char* dest, uint& destSize)
{
    destSize = 0;
    for(int i=1; i<srcSize; i++)//del 0x7e
    {
        if((*(src+i))== 0x7e) //last one
        {
            *(dest++) = 0x00;
            return;
        }
        else if((*(src+i) == 0x7d) && (*(src+i+1) == 0x01) )
        {
            *(dest++) = 0x7d;
            destSize++;
            i++;
        }
        else if((*(src+i) == 0x7d) && (*(src+i+1) == 0x02) )
        {
            *(dest++) = 0x7e;
            destSize++;
            i++;
        }
        else
        {
            *(dest++) = *(src+i);
            destSize++;
        }
    }
}

bool Utility::isIPAddressValid(const char *pszIPAddr)
{
    if (!pszIPAddr) return false; //若pszIPAddr为空
    char IP1[100],cIP[4];
    int len = strlen(pszIPAddr);
    int i = 0,j=len-1;
    int k, m = 0,n=0,num=0;
    //去除首尾空格(取出从i-1到j+1之间的字符):
    while (pszIPAddr[i++] == ' ');
    while (pszIPAddr[j--] == ' ');

    for (k = i-1; k <= j+1; k++)
    {
        IP1[m++] = *(pszIPAddr + k);
    }
    IP1[m] = '\0';

    char *p = IP1;

    while (*p!= '\0')
    {
        if (*p == ' ' || *p<'0' || *p>'9') return false;
        cIP[n++] = *p; //保存每个子段的第一个字符，用于之后判断该子段是否为0开头

        int sum = 0;  //sum为每一子段的数值，应在0到255之间
        while (*p != '.'&&*p != '\0')
        {
            if (*p == ' ' || *p<'0' || *p>'9') return false;
            sum = sum * 10 + *p-48;  //每一子段字符串转化为整数
            p++;
        }
        if (*p == '.') {
            if ((*(p - 1) >= '0'&&*(p - 1) <= '9') && (*(p + 1) >= '0'&&*(p + 1) <= '9'))//判断"."前后是否有数字，若无，则为无效IP，如“1.1.127.”
                num++;  //记录“.”出现的次数，不能大于3
            else
                return false;
        };
        if ((sum > 255) || (sum > 0 && cIP[0] =='0')||num>3) return false;//若子段的值>255或为0开头的非0子段或“.”的数目>3，则为无效IP

        if (*p != '\0') p++;
        n = 0;
    }
    if (num != 3) return false;
    return true;
}
/**
 * @brief 获取单行文本的内容
 * @param filePath   文件目录
 */
string Utility::getSimpleFileText(const string filePath)
{
    std::ifstream inFile(filePath.c_str(), std::ios::in | std::ios::binary);
    std::string line;
    if(inFile.is_open())
    {
        if(!inFile.eof())
        {
            getline(inFile, line, '\n');
        }
        inFile.close();
    }
    sync();
    return line;
}

bool Utility::checkDirExist(const string fileDir)
{
    return ( access( fileDir.c_str(), F_OK ) != -1 );
}

uint8_t Utility::getBitValueByPosition(uint8_t *value, uint8_t pos, uint8_t bitLen)
{
    uint8_t ret = 0;
    if((bitLen == 0) || (value == nullptr)){
        ret = 0;
    }else{
        uint8_t byteValue = value[(pos/8)];//获取对应字节位的数据
        uint8_t bitPos = (pos%8);//获取比特位偏移
        uint8_t lowClear = 0XFF<<bitPos;//低位清空模板
        uint8_t highClear = 0XFF>>(8-bitLen);//高位清空模板

        ret = ((byteValue&lowClear)>>bitPos)&highClear;
    }
    return ret;
}

/* @brief 大小端转换
 * @param pData 待转换数据
 * @param startIndex 起始位置
 * @param length 转换字节数
 */
void Utility::EndianSwap(uint8_t *pData, int startIndex, int length)
{
    int i,cnt,end,start;
    if(length == 1) return;
    cnt = length / 2;
    start = startIndex;
    end  = startIndex + length - 1;
    uint8_t tmp;
    for (i = 0; i < cnt; i++)
    {
        tmp            = pData[start+i];
        pData[start+i] = pData[end-i];
        pData[end-i]   = tmp;
    }
}

/* @brief 内存复制,大小端转换
 * @param lenth src转换字节数
 */
void Utility::memcpySwap(void* dest, void* src, int lenth)
{

    memcpy((void*)dest, (void*)src, lenth);
    EndianSwap((uint8_t *)dest, 0, lenth);
}


// 检查文件md5
int Utility::get_file_md5(const std::string &file_name, std::string &md5_value)
{
    md5_value.clear();

    std::ifstream file(file_name.c_str(), std::ifstream::binary);
    if (!file)
    {
        return -1;
    }

    MD5_CTX md5Context;
    MD5_Init(&md5Context);

    char buf[1024 * 16];
    while (file.good()) {
        file.read(buf, sizeof(buf));
        MD5_Update(&md5Context, buf, file.gcount());
    }

    unsigned char result[MD5_DIGEST_LENGTH];
    MD5_Final(result, &md5Context);

    char hex[35];
    memset(hex, 0, sizeof(hex));
    for (int i = 0; i < MD5_DIGEST_LENGTH; ++i)
    {
        sprintf(hex + i * 2, "%02x", result[i]);
    }
    hex[32] = '\0';
    md5_value = std::string(hex);

    return 0;
}

void Utility::syslog_init()
{

    const char *log_level_env = getenv("LOG_LEVEL");
    const char *log_mode_env = getenv("LOG_MODE");
    int loglevel = log_level_env ? atoi(log_level_env) : LOGDEBUG;  // 0:LOGWARNING 1:LOGERROR 2:LOGINFO 3:LOGDEBUG
    int logmode = log_mode_env ? atoi(log_mode_env) : LOG_TO_TTY;   // 0:LOG_TO_TTY 1:LOG_TO_SYSLOG
    printf("LOG_LEVEL = %d,LOG_MODE = %d\n", loglevel, logmode);
    Utility::GetInstance()->logManager = new logFactory(logmode,loglevel);
    HS_LOG_DEBUG("+++++++++++intercore run start+++++++++++");
    HS_LOG_INFO("+++++++++++intercore run start+++++++++++");
    HS_LOG_ERROR("+++++++++++intercore run start+++++++++++");
    HS_LOG_WARNING("+++++++++++intercore run start+++++++++++");

    struct winsize w;\
    ioctl(STDOUT_FILENO, TIOCGWINSZ, &w);\
    std::cout << "终端宽度是: " << w.ws_col << std::endl;\
    vector<char> vec_printw;\
    vec_printw.resize(w.ws_col);\
    std::fill_n(vec_printw.begin(), vec_printw.size(), '=');\
    sys_str_printw.assign(vec_printw.begin(), vec_printw.end());
    pid_t pid = getpid();  // 获取当前进程的 PID
    print_full_line();
    std::cout << "Current process ID: " << pid << std::endl;
    system("cat /proc/meminfo|grep MemAvailable");
    print_full_line();
}

void Utility::print_full_line(){
    printf("%s\n",sys_str_printw.c_str());
}

void Utility::hexdump(const void* p, int size) 
{
    const uint8_t *c = (const uint8_t *)p;
 	int line = 0;
	
    while (size > 0) {
        unsigned i;
 		printf("%06d    ", line*16);
		line++;
	
        for (i = 0; i < 16; i++) {
            if (i < size)
                printf("%02x ", c[i]);
            else
                printf("   ");
        }
 		printf("    ");
		
        for (i = 0; i < 16; i++) {
            if (i < size)
                printf("%c", c[i] >= 32 && c[i] < 127 ? c[i] : '.');
            else
                printf(" ");
        }
 
        printf("\n");
 
        c += 16;
 
        if (size <= 16)
            break;
 
        size -= 16;
    }
}







