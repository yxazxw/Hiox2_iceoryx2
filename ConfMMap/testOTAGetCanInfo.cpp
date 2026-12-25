#include<iostream>
#include "ConfMMapClass.h"
#include "unistd.h"
using namespace std;
using namespace confMMap;


typedef uint8_t BYTE;
typedef uint16_t WORD;
typedef uint32_t DWORD;
typedef uint64_t LLWORD;

int main(int argc, char *argv[])
{
    int choice;
    bool bWhile = true;
    if (argc > 1){
        bWhile = false;
    }
    do {
        if(bWhile){
            // 显示菜单
            std::cout << "\n请选择一个选项:" << std::endl;
            std::cout << "0. get ConfMMap Library Version" << std::endl;
            std::cout << "1. flushCan" << std::endl;
            std::cout << "2. setOTAStorageCanID true" << std::endl;
            std::cout << "3. setOTAStorageCanID false" << std::endl;
            std::cout << "4. getOTAStorageCanInfo" << std::endl;
            std::cout << "5. get onlineMode" << std::endl;
            std::cout << "6. set onlineMode" << std::endl;
            std::cout << "7. get OTA_MODE_STATE" << std::endl;
            std::cout << "8. set OTA_MODE_STATE" << std::endl;
            std::cout << "9. get lin data" << std::endl;
            std::cout << "10. get CGW buff data" << std::endl;
            std::cout << "请输入你的选择  :";
            
            std::cin >> choice;

            // 处理非数字输入，防止死循环
            if (std::cin.fail()) {
                std::cin.clear();  // 清除错误状态
                std::cin.ignore(10000, '\n');  // 丢弃缓冲区中的无效输入
                std::cout << "无效输入，请输入数字！\n";
                continue;
            }
        }else{
            choice = atoi(argv[1]);
            std::cout << "输入: " << choice <<std::endl;
        }
        

        
        // 处理用户选择
        switch (choice) {
        case 0: {
            if(!confMMapClass_g.checkConfMMapStructSize(sizeof(CanInfo_s),sizeof(TboxActiveInfo),sizeof(TboxOTAStorageCanInfo)))
                std::cout << "checkConfMMapStructSize failed" << std::endl;
            else
                std::cout << "checkConfMMapStructSize success" << std::endl;    
        }break;
        case 1: {
            std::cout << "enter flushCan..." << std::endl;
            // uint32_t pCanMsg = 0x00ffffff;
            while (1) {
                // usleep(1 * 1000 * 1000);
                // BYTE arr[4] = {0};
                // arr[0] = (pCanMsg >> 0) & 0xFF;
                // arr[1] = (pCanMsg >> 8) & 0xFF;
                // arr[2] = (pCanMsg >> 16) & 0xFF;
                // arr[3] = (pCanMsg >> 24) & 0xFF;
                //confMMapClass_g.flushCan(0x152, arr);
                // pCanMsg++;
            }
        } break;
#if 0
        case 2: {
            std::cout << "enter setOTAStorageCanID true " << std::endl;
            confMMapClass_g.setOTAStorageCanID(ACU_1, true);
        }
        break;
        case 3: {
            std::cout << "setOTAStorageCanID false " << std::endl;
            confMMapClass_g.setOTAStorageCanID(ACU_1, false);
        } break;
        case 4: {
            std::cout << "getOTAStorageCanInfo" << std::endl;
            TboxOTAStorageCanInfo_g caninfo;
            while (1) {
                usleep(1 * 1000 * 1000);
                auto ret = confMMapClass_g.getOTAStorageCanInfo(caninfo);
                if (ret != RET_OK) {
                    std::cout << "ret " << confMMapClass_g.enumToString(ret) << std::endl;
                } else {
                    for (auto val : caninfo.data) {
                        std::cout << std::hex << static_cast<int>(static_cast<uint8_t>(val)) << " ";
                    }
                    std::cout << std::endl;
                    std::cout << "channel " << caninfo.channel << std::endl;
                    std::cout << "len " <<  static_cast<int>(caninfo.len) << std::endl;
                }
            }
        } break;
#endif
        case 5:{
            std::cout << "get onlineMode:" << confMMap::confMMapClass_g.getConfig(ONLINE_MODE)  <<std::endl;
            
        } break;
        case 6:{
            std::cout << "set onlineMode ret:" << confMMap::confMMapClass_g.setConfig(ONLINE_MODE,99)  <<std::endl;
        } break;
        case 7:{
            std::cout << "get OTA_MODE_STATE:" << confMMap::confMMapClass_g.getConfig(OTA_MODE_STATE)  <<std::endl;
        } break;
        case 8:{
            std::cout << "set OTA_MODE_STATE ret:" << confMMap::confMMapClass_g.setConfig(OTA_MODE_STATE,77)  <<std::endl;
        } break;
        case 9:{
            CanInfo_s caninfo = confMMap::confMMapClass_g.getCanInfo();
            std::cout << "WiperSpeed " << static_cast<unsigned int>(caninfo.WiperSpeed)  <<std::endl;
            std::cout << "Light_On " << static_cast<unsigned int>(caninfo.Light_On)  <<std::endl;
            std::cout << "RS_Error " << static_cast<unsigned int>(caninfo.RS_Error)  <<std::endl;
            std::cout << "LS_Error " << static_cast<unsigned int>(caninfo.LS_Error)  <<std::endl;
            std::cout << "Brightness_FW " << caninfo.Brightness_FW  <<std::endl;
            std::cout << "Temperature " << caninfo.Temperature  <<std::endl;
            std::cout << "Humid " << static_cast<unsigned int>(caninfo.Humid)  <<std::endl;
            std::cout << "DewPointTemperature " << caninfo.DewPointTemperature  <<std::endl;
        } break;
        case 10: {
            // std::cout << "get CGW buff data" << std::endl;
            // TboxCGWCanBuff_s caninfo;
            // std::cout << "输入 Can ID  :";
            // string can_id;
            // std::cin >> can_id;
            // //int can_id_ = stoi(can_id,nullptr,16);
            // usleep(1 * 1000 * 1000);
            // auto ret = RET_OK;//confMMapClass_g.getCGWCanBuffStruct((CanIdNum)can_id_,caninfo);
            // if (ret != RET_OK) {
            //     std::cout << "ret " << confMMapClass_g.enumToString(ret) << std::endl;
            // } else {
            //     std::cout << "can_id  0x"<< std::hex << caninfo.canid << std::endl;
            //     for (auto val : caninfo.data) {
            //         std::cout << std::hex << static_cast<int>(static_cast<uint8_t>(val)) << " ";
            //     }
            //     std::cout << std::endl;
            //     std::cout << "channel " << caninfo.channel << std::endl;
            //     std::cout << "len " << std::dec <<static_cast<int>(caninfo.len) << std::endl;
            // }
            // std::cout << "sizeof(confMMapClass_g.CanIdNumArr) " << sizeof(confMMapClass_g.CanIdNumArr)/sizeof(CanIdNum) << std::endl;

            // for(size_t i=0; i <sizeof(confMMapClass_g.CanIdNumArr)/sizeof(CanIdNum); ++i ){
            //     //std::cout << " 0x"<<std::hex<< confMMapClass_g.CanIdNumArr[i];
            //     // auto ret = confMMapClass_g.getCGWCanBuffStruct((CanIdNum)can_id_,caninfo);
            // }
            // std::cout<< std::endl;

        } break;
        case 11: {
            std::cout << "set E541_LOG_LEVEL ret:" << confMMap::confMMapClass_g.setConfig(E541_LOG_LEVEL,2)  <<std::endl;
            std::cout << "get E541_LOG_LEVEL:" << confMMap::confMMapClass_g.getConfig(E541_LOG_LEVEL)  <<std::endl;
        }break;
        case 12: {
            VehicleConditionSig mockData;
            mockData.ChargeOnOffSts = 1;                // 第1个字段
            mockData.ChargeStartTime_Hr = 2;             // 第2个字段
            mockData.ChargeStartTime_Min = 3;            // 第3个字段
            mockData.ChargeStopTime_Hr = 4;              // 第4个字段
            mockData.ChargeStopTime_Min = 5;             // 第5个字段
            mockData.ChargeReptModSet = 6;               // 第6个字段
            mockData.ChargeMonReptSet = 7;               // 第7个字段
            mockData.ChargeTuesReptSet = 8;              // 第8个字段
            mockData.ChargeWedReptSet = 9;               // 第9个字段
            mockData.ChargeThurReptSet = 10;             // 第10个字段
            mockData.ChargeFriReptSet = 11;              // 第11个字段
            mockData.ChargeSatReptSet = 12;              // 第12个字段
            mockData.ChargeSunReptSet = 13;              // 第13个字段
            mockData.OTAOnOffSts = 14;                   // 第14个字段
            mockData.OTAStartTime_Hr = 15;               // 第15个字段
            mockData.OTAStartTime_Min = 16;              // 第16个字段
            mockData.OTAStopTime_Hr = 17;                // 第17个字段
            mockData.OTAStopTime_Min = 18;               // 第18个字段
            mockData.OTARcptModSet = 19;                 // 第19个字段
            mockData.OTAMonRcptSet = 20;                 // 第20个字段
            mockData.OTATuesRcptSet = 21;                // 第21个字段
            mockData.OTAWedRcptSet = 22;                 // 第22个字段
            mockData.OTATHurRcptSet = 23;                // 第23个字段
            mockData.OTAFriRcptSet = 24;                 // 第24个字段
            mockData.OTASatRcptSet = 25;                 // 第25个字段
            mockData.OTASunRcptSet = 26;                 // 第26个字段
            mockData.PetModeSts = 27;                    // 第27个字段
            mockData.OnOffSts_1 = 28;                    // 第28个字段
            mockData.WashCarMode = 29;                   // 第29个字段
            mockData.CampModeSts = 30;                   // 第30个字段
            mockData.TelcoSts = 31;                      // 第31个字段
            mockData.CALLType = 32;                      // 第32个字段
            mockData.CALLActSrc = 33;                    // 第33个字段
            mockData.XCALLVehStsInfoPush = 34;           // 第34个字段
            mockData.XCallDirection = 35;                // 第35个字段
            mockData.ActvSts_1 = 36;                     // 第36个字段
            mockData.SentryModeAlarmSts = 37;            // 第37个字段
            mockData.OnOffSts_2 = 38;                    // 第38个字段
            mockData.ActvSts_2 = 39;                     // 第39个字段
            mockData.PetModWarnSts = 40;                 // 第40个字段
            confMMap::confMMapClass_g.flushVehCondSig(mockData);
            std::cout << "END flushVehCondSig"  <<std::endl;
        }break;
        case 13: {
            std::cout << "start get VehCond"  <<std::endl;
            uint64_t ret = 0;
            // 测试 Notifier_SubscribeEventSettingSts 的各种 startBit
            for(int i = 0; i <=200; i+=8){
                if(RET_OK != confMMapClass_g.getCanValByStartBit(confMMap::Notifier_SubscribeEventSettingSts, i, i+7, ret)){
                    std::cerr << "getCanValByStartBit error" << std::endl;
                    return -1;
                }
                std::cout << ret << " ";
            }
            std::cout << "get VehCond success!"<< std::endl;
            std::cout << static_cast<int>(confMMapClass_g.getVehicleConditionCanInfo().PetModeSts)  << " "
            << static_cast<int>(confMMapClass_g.getVehicleConditionCanInfo().OnOffSts_1) << " "
            << static_cast<int>(confMMapClass_g.getVehicleConditionCanInfo().WashCarMode) << " "
            << static_cast<int>(confMMapClass_g.getVehicleConditionCanInfo().CampModeSts) << " "
            << static_cast<int>(confMMapClass_g.getVehicleConditionCanInfo().TelcoSts) << " " <<std::endl;
            
        }break;
        default:
            std::cout << "无效选项，请重新输入。" << std::endl;
            break;
        }
    } while (bWhile);


    return 0;
}
