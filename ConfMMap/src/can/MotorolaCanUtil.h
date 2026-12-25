/**
 ** 作者： 黄涌涛 <huangyongtao@hangsheng.com.cn>, 产品研发部
 **
 ** 文件： MotorolaCanUtil.h
 ** 描述：motorola can 矩阵的解析
 ** 日期: 2019-10-23
 **/
#ifndef MOTORLACANUTIL_H
#define MOTORLACANUTIL_H

#include "ICanUtil.h"

/**
 * @brief  motorla 8*8 矩阵 解析
 */
class MotorolaCanUtil : public ICanUtil
{
public:
    MotorolaCanUtil();
    virtual ~MotorolaCanUtil();
    //start_byte & start_bit
    virtual uint8_t decode8(const uint8_t* buf, const uint8_t start_byte, const uint8_t start_bit, const uint8_t len) override;
    virtual uint16_t decode16(const uint8_t* buf, const uint8_t start_byte, const uint8_t start_bit, const uint8_t len) override;
    virtual uint32_t decode32(const uint8_t* buf, const uint8_t start_byte, const uint8_t start_bit, const uint8_t len) override;
    //start_bit
    virtual uint8_t decode8(const uint8_t* buf, const uint8_t start_bit, const uint8_t len) override;
    virtual uint16_t decode16(const uint8_t* buf, const uint8_t start_bit, const uint8_t len) override;
    virtual uint32_t decode32(const uint8_t* buf, const uint8_t start_bit, const uint8_t len) override;


};

#endif
