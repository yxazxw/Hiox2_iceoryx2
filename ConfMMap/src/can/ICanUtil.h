/**
 ** 作者： 黄涌涛 <huangyongtao@hangsheng.com.cn>, 产品研发部
 **
 ** 文件： ICanUtil.h
 ** 描述： Can解析工具的接口，虚函数
 ** 日期: 2019-10-23
 **/

#ifndef ICANUTIL_H
#define ICANUTIL_H

#include <iostream>
#include <stdint.h>



/**
 * @brief 8*8 CAN矩阵的解析
 *      Can Matrix => uint8_t\uint16_t\uint32_t
 */
class ICanUtil {
public:
    virtual ~ICanUtil() {}
    //start_byte & start_bit
    virtual uint8_t decode8(const uint8_t* buf, const uint8_t start_byte, const uint8_t start_bit, const uint8_t len) = 0;
    virtual uint16_t decode16(const uint8_t* buf, const uint8_t start_byte, const uint8_t start_bit, const uint8_t len) = 0;
    virtual uint32_t decode32(const uint8_t* buf, const uint8_t start_byte, const uint8_t start_bit, const uint8_t len) = 0;
    //start_bit
    virtual uint8_t decode8(const uint8_t* buf, const uint8_t start_bit, const uint8_t len) = 0;
    virtual uint16_t decode16(const uint8_t* buf, const uint8_t start_bit, const uint8_t len) = 0;
    virtual uint32_t decode32(const uint8_t* buf, const uint8_t start_bit, const uint8_t len) = 0;
};

#endif //ICANUTIL_H
