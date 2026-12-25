#include "utility.h"

uint8_t bit_mask(uint8_t *value, uint8_t pos, uint8_t bitLen)
{
    uint8_t ret = 0;
    if((bitLen == 0) || (value == nullptr)){
        ret = 0;
    }else{
        uint8_t byteValue = value[(pos/8)]; //获取对应字节位的数据
        uint8_t bitPos = (pos%8); //获取比特位偏移
        uint8_t lowClear = 0XFF<<bitPos; //低位清空模板
        uint8_t highClear = 0XFF>>(8-bitLen); //高位清空模板
        ret = ((byteValue&lowClear)>>bitPos)&highClear;
    }
    return ret;
}
