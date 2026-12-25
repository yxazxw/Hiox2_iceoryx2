#ifndef UTILITY_H
#define UTILITY_H

#include <stdint.h>
#include <math.h>


#define LOG_LEVEL 3

#ifdef _LOG
#define LOG_Err(format, ...)   do { if(LOG_LEVEL>=1) { printf("\e[31m [ConfMMapClass] [ERROR] \e[0m"); printf( format, ##__VA_ARGS__); }}while(0)
#define LOG_Warn(format, ...)   do { if(LOG_LEVEL>=2) { printf("\e[35m [ConfMMapClass] [WARN] \e[0m"); printf( format, ##__VA_ARGS__); }}while(0)
#define LOG_Info(format, ...)   do { if(LOG_LEVEL>=3) { printf("\e[33m [ConfMMapClass] [INFO] \e[0m"); printf( format, ##__VA_ARGS__); }}while(0)
#define LOG_Dbg(format, ...)  do { if(LOG_LEVEL>=4) { printf("\e[32m [ConfMMapClass] [DEBUG] \e[0m"); printf( format, ##__VA_ARGS__); }}while(0)
#else
#define LOG_Err(format, ...)
#define LOG_Warn(format, ...)
#define LOG_Info(format, ...)
#define LOG_Dbg(format, ...)
#endif //_LOG

/**
 * @brief 取value中的某些bit
 * @param value : src byte
 * @param pos : 最低位
 * @param bitLen : 长度
 * @return 操作完的bit
 */
uint8_t bit_mask(uint8_t *value, uint8_t pos, uint8_t bitLen);

#endif
