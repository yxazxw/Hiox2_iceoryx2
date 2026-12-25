/**
 ** 作者： 黄涌涛 <huangyongtao@hangsheng.com.cn>, 产品研发部
 **
 ** 文件： IntelCanUtil.h
 ** 描述：intel can 矩阵的解析
 ** 日期: 2019-10-23
 **/
#ifndef INTELCANUTIL_H
#define INTELCANUTIL_H

#include "ICanUtil.h"
/**
 * @brief  intel 8*8 矩阵 解析
 */
class IntelCanUtil : public ICanUtil
{
public:
    IntelCanUtil();
    virtual ~IntelCanUtil();

    //start_byte & start_bit
    virtual uint8_t decode8(const uint8_t* buf, const uint8_t start_byte, const uint8_t start_bit, const uint8_t len) override;
    virtual uint16_t decode16(const uint8_t* buf, const uint8_t start_byte, const uint8_t start_bit, const uint8_t len) override;
    virtual uint32_t decode32(const uint8_t* buf, const uint8_t start_byte, const uint8_t start_bit, const uint8_t len) override;
    //start_bit
    virtual uint8_t decode8(const uint8_t* buf, const uint8_t start_bit, const uint8_t len) override;
    virtual uint16_t decode16(const uint8_t* buf, const uint8_t start_bit, const uint8_t len) override;
    virtual uint32_t decode32(const uint8_t* buf, const uint8_t start_bit, const uint8_t len) override;

    /**
     * @brief 从给定的缓冲区中提取特定位范围的值
     * 
     * @param buff 缓冲区指针
     * @param startBit 起始位索引
     * @param len 要提取的位数
     * @return 提取的值
     * 
     * @Local variable    * result 提取的值   * currentByte 当前计算的Byte   * currentByteStartBit 当前计算的Byte的起始位
     * totalLen 总的长度   * len 剩余未计算的长度   * i   计算的Byte的当前位
     * remind
     * 需要考虑 过长越界的问题
     */
    template<typename T>
    inline T  extractValue(const uint8_t* buff, int startBit, int len) 
    { 
        T result = 0;
        int currentByte = startBit / 8;
        int currentByteStartBit = startBit % 8;
        int totalLen = len;
        while(len >0){
            for (int i = currentByteStartBit; i < 8; i++) { //8是因为一个字节就8位
                if(len >0){
                    // std::cout << "result s:"<< hex << static_cast<unsigned int>(result) << " "
                    // << static_cast<unsigned int>( ((buff[currentByte] >> i) & 1) << (totalLen-len) )
                    // << " totalLen-len:" << totalLen-len << std::endl; 
                    result = result + ( ((buff[currentByte] >> i) & 1) << (totalLen-len) );
                    len--;
                    //std::cout << "result e:"<< hex << static_cast<unsigned int>(result) << std::endl; 
                } else {
                    return result;
                }
            }
            currentByte++; //低byte算完 需要加一位 
            currentByteStartBit = 0; //下一个byte需要从bit0开始算
        }

        return result;
    }
};

#endif
