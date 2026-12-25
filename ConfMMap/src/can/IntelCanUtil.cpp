#include "IntelCanUtil.h"
#include "utility.h"

IntelCanUtil::IntelCanUtil()
{

}

IntelCanUtil::~IntelCanUtil()
{

}

/**
 * @brief intel can协议解析成 uint8_t 类型
 * @param buf : can矩阵
 * @param start_byte : 最低有效位所在的字节位置
 * @param start_bit : 最低有效位在字节中的起始位置
 * @param len : 长度
 * @return 成功返回具体数值，失败返回-1
 */
uint8_t IntelCanUtil::decode8(const uint8_t *buf, const uint8_t start_byte, const uint8_t start_bit, const uint8_t len)
{
    LOG_Dbg("decode to uint8_t, buf:%p start_byte:%d start_bit:%d len:%d \n", buf, start_byte, start_bit, len);
    /* len <= 8 bit ???*/
    if(len > 8) {
        LOG_Err("decode to uint8_t error, len should < 8, but now is %d \n", len);
        return -1;
    }
    //len bit 在 start_byte 行
    //设计整车通信矩阵时，不太可能设计出uint8_t跨字节这种编码结构，此处忽略
    uint8_t out = bit_mask(const_cast<uint8_t*>(&buf[start_byte]), start_bit, len);
    return out;
}

/**
 * @brief intel can协议解析成 uint16_t 类型
 * @param buf : can矩阵
 * @param start_byte : 最低有效位所在的字节位置
 * @param start_bit : 最低有效位在字节中的起始位置
 * @param len : 长度
 * @return 成功返回具体数值，失败返回-1
 */
uint16_t IntelCanUtil::decode16(const uint8_t *buf, const uint8_t start_byte, const uint8_t start_bit, const uint8_t len)
{
    LOG_Dbg("decode to uint16_t, buf:%p start_byte:%d start_bit:%d len:%d \n", buf, start_byte, start_bit, len);
    /* 8 < len < 16 bit ???  */
    if(len > 16 || len <= 8) {
        LOG_Err("decode to uint8_t error, len should 8<x<=16, but now is %d \n", len);
        return -1;
    }
    //len bit 在 start_byte 行 和 start_byte + 1 行
    //设计整车通信矩阵时，不太可能设计出uint16_t跨3个字节这种编码结构，此处忽略
    uint8_t low_bit = bit_mask(const_cast<uint8_t*>(&buf[start_byte]), start_bit, 8 - start_bit);
    uint8_t high_bit = bit_mask(const_cast<uint8_t*>(&buf[start_byte + 1]), 0, len + start_bit - 8);
    uint16_t out = ( high_bit<<(8 - start_bit) ) + low_bit;
    return out;
}

/**
 * @brief intel can协议解析成 uint32_t 类型
 * @param buf : can矩阵
 * @param start_byte : 最低有效位所在的字节位置
 * @param start_bit : 最低有效位在字节中的起始位置
 * @param len : 长度
 * @return 成功返回具体数值，失败返回-1
 */
uint32_t IntelCanUtil::decode32(const uint8_t *buf, const uint8_t start_byte, const uint8_t start_bit, const uint8_t len)
{
    LOG_Dbg("decode to uint32_t, buf:%p start_byte:%d start_bit:%d len:%d \n", buf, start_byte, start_bit, len);
    /* 8 < len < 16 bit ???  */
    if(len < 16 || len > 32) {
        LOG_Err("decode to uint32_t error, len should 16<x<=32, but now is %d \n", len);
        return -1;
    }
    uint32_t out;
    //设计整车通信矩阵时，不太可能设计出uint32_t跨5个字节这种编码结构，此处忽略

    uint8_t y = ( len - (8 - start_bit) ) % 8;
    uint8_t x = 1 + ( len - (8 - start_bit) ) / 8 + (y == 0 ? 0 : 1) ; //may be 3, 4
    if( x == 3 ) {
        //len bit 分布在 start_byte 行
        //               start_byte + 1 行
        //               start_byte + 2 行     (start_byte + 2 必须小于等于8)
        if(start_byte + 2 > 8) {
            LOG_Err("decode to uint32_t error, start_byte : %d is wrong. \n", len);
            return -1;
        }

        uint8_t low_bit = bit_mask(const_cast<uint8_t*>(&buf[start_byte]), start_bit, 8 - start_bit);
        uint8_t mid_bit = bit_mask(const_cast<uint8_t*>(&buf[start_byte + 1]), 0, 8);
        uint8_t high_bit = bit_mask(const_cast<uint8_t*>(&buf[start_byte + 2]), 0, y);

        out = ( high_bit << (len-y) )
                + ( mid_bit << (len-y-8) )
                + low_bit;
    } else if( x == 4 ) {
        //len bit 分布在 start_byte 行
        //               start_byte + 1 行
        //               start_byte + 2 行
        //               start_byte + 3 行     (start_byte + 3 必须小于等于8)
        if(start_byte + 3 > 8) {
            LOG_Err("decode to uint32_t error, start_byte : %d is wrong. \n", len);
            return -1;
        }
        uint8_t low_bit = bit_mask(const_cast<uint8_t*>(&buf[start_byte]), start_bit, 8 - start_bit);
        uint8_t mid1_bit = bit_mask(const_cast<uint8_t*>(&buf[start_byte + 1]), 0, 8);
        uint8_t mid2_bit = bit_mask(const_cast<uint8_t*>(&buf[start_byte + 2]), 0, 8);
        uint8_t high_bit = bit_mask(const_cast<uint8_t*>(&buf[start_byte] + 3), 0, y);

        out = ( high_bit << (len-y) )
                + ( mid2_bit << (len-y-8) )
                + ( mid1_bit << (len-y-8*2) )
                + low_bit;

    } else {
        return -1;
    }
    return out;
}

/**
 * @brief intel can协议解析成 uint8_t 类型
 * @param buf : can矩阵
 * @param start_bit : 最低有效位在字节中的起始位置
 * @param len : 长度
 * @return 成成功返回具体数值，失败返回-1
 */
uint8_t IntelCanUtil::decode8(const uint8_t *buf, const uint8_t start_bit, const uint8_t len)
{
    return this->decode8(buf, start_bit/8, start_bit%8, len);
}

/**
 * @brief intel can协议解析成 uint16_t 类型
 * @param buf : can矩阵
 * @param start_bit : 最低有效位在字节中的起始位置
 * @param len : 长度
 * @return 成成功返回具体数值，失败返回-1
 */
uint16_t IntelCanUtil::decode16(const uint8_t *buf, const uint8_t start_bit, const uint8_t len)
{
    return this->decode16(buf, start_bit/8, start_bit%8, len);
}

/**
 * @brief intel can协议解析成 uint32_t 类型
 * @param buf : can矩阵
 * @param start_bit : 最低有效位在字节中的起始位置
 * @param len : 长度
 * @return 成成功返回具体数值，失败返回-1
 */
uint32_t IntelCanUtil::decode32(const uint8_t *buf, const uint8_t start_bit, const uint8_t len)
{
    return this->decode32(buf, start_bit/8, start_bit%8, len);
}

