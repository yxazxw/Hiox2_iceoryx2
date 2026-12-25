#include<iostream>
#include "ConfMMapClass.h"
#include "CANLINInfoTuple.h"
#include <map>
using namespace std;
using namespace confMMap;


typedef uint8_t BYTE;
typedef uint16_t WORD;
typedef uint32_t DWORD;
typedef uint64_t LLWORD;

/*
# 测试写数据  ./testConfMMap 0x122 0 0 255 255 255 255 255 255 255 255 255 255 255  
# 第一个参数290是canid 后面的 255是数组 输出如下
Number of arguments:13
Start flushCan
canId:122
ffffffffffffffffffffff
End flushCan

#测试读数据  ./testConfMMap 0x122
#输出 Checksum_APA_1 是字段名称 :2 代表数值是 2
Number of arguments:2
Checksum_APA_1:255
LiveCounter_APA_1:15
StopDistance:4095
APASt:15
SpeedLimitation:63
APABrakeModeSt:7
FailureBrakeMode:3
TargetGearRequest_PSC:7
SteeringWAngleReq_APA:8191
SteeringWAngleSignReq_APA:1
EPSControlRequest:3
BrakeFunctionMode:15

#测试根据 canid、startBit、endBit 输出字段值  ./testConfMMap 290 0 7
# ret < 0;则输入错误
# 正常输出
Number of arguments:4
290 from 8 to 11 val=15 ret:RET_OK
#异常输出
1 from 0 to 0 val=0 ret:CANID_ERROR
290 from 8 to 7 val=0 ret:STARTBIT_GREATER_ENDBIT
290 from 8 to 9 val=0 ret:ENDBIT_ERROR
290 from 9 to 11 val=0 ret:STARTBIT_ERROR


#测试写入 VIN SN VERSION等数据  ./testConfMMap writeActiveinfo
#测试读取 VIN SN VERSION等数据  ./testConfMMap readActiveinfo
#因为 #define CONFMMAP_PATH "./confMMap" 所以需要根据路径去修改可执行路径


测试根据信号名 写入数据
比如： ./testConfMMap HighBeamSwitch 4
注意： 第二个参数数值如果超过范围会被截断，存入的是被截断的值


get::  ./testConfMMap <func> <sigName>          ---- ./testConfMMap getConfig mcu_version
set::  ./testConfMMap <func> <sigName> <value>  ---- ./testConfMMap setCanInfoBySigName SteeringWAngleReq_APA 123


hexdump -C activeInfo
*/

enum  ChooseEnum {
    LibraryVersion,
    setConfig,
    getConfig,
    setSOAConfig,
    getSOAConfig,
    setCanInfoBySigName,
    getCanInfoBySigName,
    readActiveinfo,
    writeActiveinfo,
    syncCanInfo,
    setvehsig, getvehsig,
    setSeatCmftFullEnumBits, getSeatCmftFullEnumBits,
    setcanValid,getcanValid,
    setbcminfo,getbcminfo,
    allcan
};

const std::map<std::string, ChooseEnum> chooseMap = {
    {"LibraryVersion", LibraryVersion},
    {"setConfig", setConfig},
    {"getConfig", getConfig},
    {"setCanInfoBySigName", setCanInfoBySigName},
    {"getCanInfoBySigName", getCanInfoBySigName},
    {"readActiveinfo", readActiveinfo},
    {"writeActiveinfo", writeActiveinfo},
    {"syncCanInfo",syncCanInfo},
    {"setSOAConfig",setSOAConfig},
    {"setvehsig",setvehsig},
    {"getvehsig",getvehsig},
    {"setSeatCmftFullEnumBits",setSeatCmftFullEnumBits},{"getSeatCmftFullEnumBits",getSeatCmftFullEnumBits},
    {"setbcminfo",setbcminfo},{"getbcminfo",getbcminfo},
    {"allcan",allcan}
};

void printCaninfo(uint16_t can_id){
    vecSigTuple sigTuple;
    std::cout << "can_id:0x" << can_id << std::flush;
    CANLINInfoTuple().getSigTupleByCanid(can_id, sigTuple);
    std::ostringstream oss;
    if(sigTuple.empty()){
        std::cerr << "sigTuple is empty, can_id error" << std::endl;
        return ;
    }
    for (auto& sig : sigTuple) {
        uint16_t startBit = std::get<1>(sig);
        uint16_t endBit = std::get<1>(sig) + std::get<2>(sig) -1;
        uint64_t retVal = 0;
        confMMap::confMMapClass_g.getCanValByStartBit(can_id, startBit, endBit, retVal);
        oss << std::get<0>(sig) << ":" << retVal << std::endl;
    }
    std::cout << oss.str() << std::flush;
}

int main(int argc, char *argv[])
{
    int choice = -1;
    if (argc < 2) {
        std::cerr << "Number of arguments too few:" << argc << std::endl;
        return -1;
    }
    std::string inputStr = argv[1];
    if (chooseMap.find(inputStr) != chooseMap.end()) {
        choice = chooseMap.at(inputStr);
        //std::cout << "Input:" << choice << std::endl;
    }
    
    // 处理用户选择
    switch (choice) {
    case allcan: {
        vector<CanIdNum> canIds = {
            ACU_1, ACU_Diag_Req, ACU_Diag_Resp, ADC_1, ADC_2, ADC_3, ADC_4,
            ADC_Diag_Req, ADC_Diag_Resp, ADC_indentify, AMP_Diag_Req, AMP_Diag_Resp,
            APA_1, APA_2, APC_1, APC_2, APC_3, APC_4, APC_6, ATC_1, ATC_2, ATC_3,
            ATC_4, BCM_1, BCM_Diag_Req, BCM_Diag_Resp, BCM_test_IDS, BLE_1,
            BLE_Diag_Req, BLE_Diag_Resp, BMS_1, BMS_2, BMS_3, BMS_4, BMS_CellTemp,
            BMS_CellVoltage1, BMS_CellVoltage2, BMS_CellVoltage3, BMS_CellVoltage4,
            BMS_CellVoltage5, BMS_CellVoltage6, BMS_CellVoltage7, BMS_CellVoltage8,
            BMS_Charging_1, BMS_Config, BMS_Diag, BMS_Diag_Req, BMS_Diag_Resp,
            BMS_Finish, CGW_1, CGW_2, CGW_3, CGW_4, CGW_5, CGW_Diag_Req,
            CGW_Diag_Resp, Charger_1, compressor_1, Compressor_Diag_Req,
            Compressor_Diag_Resp, CSC_1, DCDC_1, DCDC_Diag_Req, DCDC_Diag_Resp,
            DDCU_1, Diag_Fun_Req, DMS_1, DP_1, DSCU_1, DSCU_Diag_Req,
            DSCU_Diag_Resp, EEM_2, EGSM_1, EMS_1, EMS_2, EMS_Diag_Req,
            EMS_Diag_Resp, EPB_1, EPS_1, EPS_2, EPS_Diag_Req, EPS_Diag_Resp,
            ESP_1, ESP_2, ESP_3, ESP_Tyre, FL_Diag_Req, FL_Diag_Resp, FR_Diag_Req,
            FR_Diag_Resp, Fradar_1, Fradar_Diag_Req, Fradar_Diag_Resp,
            GCU_Diag_Req, GCU_Diag_Resp, GPS_1, GW_indentify, HCU_EV_1, HCU_EV_2,
            HCU_PT_1, HCU_PT_2, HCU_PT_3, HU_1, HU_2, HU_3, IBC_Diag_Req,
            IBC_Diag_Resp, IC_1, IC_2, IC_3, IC_4, IFC_Diag_Req, IFC_Diag_Resp,
            IVI_Diag_Req, IVI_Diag_Resp, IVI_indentify, LCDA_1, LCDAM_Diag_Req,
            LCDAM_Diag_Resp, LCDAS_Diag_Req, LCDAS_Diag_Resp, MCU1_1, MCU1_2,
            MCU_Diag_Req, MCU_Diag_Resp, NM_ADC, NM_AMP, NM_BCM, NM_BLE, NM_BMS,
            NM_CR_RL, NM_CR_RR, NM_DCDC, NM_DSCU, NM_EMS, NM_EPB, NM_GCU, NM_GW,
            NM_IBC, NM_IVI, NM_MCU1, NM_PLG, NM_PSCU, NM_SCS, NM_VCU, NM_WCM,
            PDC_1, PDC_Diag_Req, PDC_Diag_Resp, PDCU_1, PLG_1, PLG_Diag_Req,
            PLG_Diag_Resp, PSCU_1, PSCU_Diag_Req, PSCU_Diag_Resp, SCS_1,
            SCS_Diag_Req, SCS_Diag_Resp, TBOX_1, TPMS_1, VCU_Diag_Req,
            VCU_Diag_Resp, VHRmessage_BLE, WCM_1, WCM_Diag_Req, WCM_Diag_Resp,
            XCP_3, XCP_4, YAW_1, RLS_1, SSM_1, RLS_2, MasssageChair_D_1,
            MasssageChair_P_1, LumbarSupport_D_1, LumbarSupport_P_1};

        // 遍历并调用 printCaninfo
        for (const auto& canId : canIds) {
            printCaninfo(canId);
        }

    } break;
    case LibraryVersion: {
        if (!confMMapClass_g.checkConfMMapStructSize(sizeof(CanInfo_s), sizeof(TboxActiveInfo), sizeof(TboxOTAStorageCanInfo))) {
            std::cerr << "checkConfMMapStructSize failed" << std::endl;
            return -1;
        } else {
            std::cout << "checkConfMMapStructSize success" << std::endl;
        }

    } break;
    case setSOAConfig: 
    case setConfig: {
        if (argc < 4) {  // 至少需要：程序名 14 字段名 字段值
            std::cerr << "Usage: " << argv[0] << " 14 <field_name> <field_value>" << std::endl;
            std::cerr << "Available fields: vincode, iccid, imei, imsi, sn, mcu_version, hardware_version, phone_number" << std::endl;
            return -1;
        }
        std::string fieldName(argv[2]);
        std::string fieldValue(argv[3]);
        confMMap::TboxActiveInfo_s m_tboxActiveInfo_s;
        struct FieldMapping {
            const char* name;
            char* target;
            size_t maxLen;
        } mappings[] = {
            {"vincode", m_tboxActiveInfo_s.vincode, confMMap::VIN_CODE_LEN},
            {"iccid", m_tboxActiveInfo_s.iccid, confMMap::ICCID_LEN},
            {"imei", m_tboxActiveInfo_s.imei, confMMap::IMEI_LEN},
            {"imsi", m_tboxActiveInfo_s.imsi, confMMap::IMSI_LEN},
            {"sn", m_tboxActiveInfo_s.sn, confMMap::TBOX_SN_LEN},
            {"mcu_version", m_tboxActiveInfo_s.mcu_version, confMMap::TBOX_MCU_VERSION_LEN},
            {"hardware_version", m_tboxActiveInfo_s.hardware_version, confMMap::TBOX_HARDWARE_VERSION_LEN},
            {"phone_number", m_tboxActiveInfo_s.phone_number, confMMap::PHONE_NUMBER},
            {"SystemConfig", m_tboxActiveInfo_s.SystemConfig, confMMap::SYSTEM_CONFIG},
            {"PackBarCode", m_tboxActiveInfo_s.PackBarCode, confMMap::PACKBAR_CODE},
            };

        bool fieldFound = false;
        for (const auto& mapping : mappings) { //char
            if (fieldName == mapping.name) {
                fieldFound = true;
                strncpy(mapping.target, fieldValue.c_str(), std::min(fieldValue.length(), mapping.maxLen));

                // 调用setConfig写入共享内存
                int ret = confMMap::confMMapClass_g.setConfig(
                    m_tboxActiveInfo_s,
                    mapping.target,
                    mapping.maxLen + 1  // +1 for null-terminator
                );

                if (ret != 0) {
                    std::cerr << "Failed to write " << fieldName << " to shared memory" << std::endl;
                } else {
                    std::cout << "Successfully set " << fieldName << " = " << fieldValue << std::endl;
                }
                break;
            }
        }

        if (!fieldFound) { //Int
            int value = atoi(fieldValue.c_str());

            struct EnumMapping {
                const char* name;
                confMMap::TboxConfigMem enumVal;
            } mappingsInt[] = {
                {"ONLINE_MODE", confMMap::ONLINE_MODE},
                {"OTA_MODE_STATE", confMMap::OTA_MODE_STATE},
                {"E541_LOG_LEVEL", confMMap::E541_LOG_LEVEL},
                };
            
            for (const auto& mapping : mappingsInt) {
                if (fieldName == mapping.name) {
                    fieldFound = true;
                    int ret = confMMap::confMMapClass_g.setConfig(mapping.enumVal, value);

                    if (ret != 0) {
                        std::cerr << "Failed to set " << fieldName << " = " << value << std::endl;
                    } else {
                        std::cout << "Successfully set " << fieldName << " = " << value << std::endl;
                    }
                    break;
                }
            }
        }
        if (!fieldFound) { //Bool
            bool value = (fieldValue == "true") || (fieldValue == "1");
            struct EnumMapping {
                const char* name;
                confMMap::TboxBoolConfigMem enumVal;
            } mappingsInt[] = {
                {"HIGH_CONFIGURATION", confMMap::HIGH_CONFIGURATION},
                {"SAFE_MODE", confMMap::SAFE_MODE},
                {"OTAEnable", confMMap::OTAEnable},
            };
            for (const auto& mapping : mappingsInt) {
                if (fieldName == mapping.name) {
                    fieldFound = true;
                    int ret = confMMap::confMMapClass_g.setConfig(mapping.enumVal, value);

                    if (ret != 0) {
                        std::cerr << "Failed to set " << fieldName << " = " << value << std::endl;
                    } else {
                        std::cout << "Successfully set " << fieldName << " = " << value << std::endl;
                    }
                    break;
                }
            }
        }
        if (!fieldFound) { //SOA
            int value = atoi(fieldValue.c_str());

            int retVal = confMMap::confMMapClass_g.setSOAConfig(fieldName, value);
            if (retVal == 0) {
                std::cout << "Successfully set " << fieldName << " = " << value << std::endl;
                fieldFound = true;
            }
        }
        
        if (!fieldFound) {
            std::cerr << "Invalid field name: " << fieldName << std::endl;
        }
        
    } break;
    case getSOAConfig: 
    case readActiveinfo:
    case getConfig: {
        if (argc < 2) {
            std::cerr << "Usage: " << argv[0] << " 15 [field_name]" << std::endl;
            std::cerr << "Available fields: vincode, iccid, imei, imsi, sn, mcu_version, hardware_version, phone_number" << std::endl;
            break;
        }
        confMMap::TboxActiveInfo_s m_tboxActiveInfo_s;
        bool fieldFound = false;
        std::string fieldToGet = (argc > 2) ? argv[2] : "";  // 获取要查询的字段名

        // 定义字段映射表
        struct FieldInfo {
            const char* name;
            char* value;
            size_t maxLen;
        } fields[] = {
            {"vincode", m_tboxActiveInfo_s.vincode, confMMap::VIN_CODE_LEN},
            {"iccid", m_tboxActiveInfo_s.iccid, confMMap::ICCID_LEN},
            {"imei", m_tboxActiveInfo_s.imei, confMMap::IMEI_LEN},
            {"imsi", m_tboxActiveInfo_s.imsi, confMMap::IMSI_LEN},
            {"sn", m_tboxActiveInfo_s.sn, confMMap::TBOX_SN_LEN},
            {"mcu_version", m_tboxActiveInfo_s.mcu_version, confMMap::TBOX_MCU_VERSION_LEN},
            {"hardware_version", m_tboxActiveInfo_s.hardware_version, confMMap::TBOX_HARDWARE_VERSION_LEN},
            {"SystemConfig", m_tboxActiveInfo_s.SystemConfig, confMMap::SYSTEM_CONFIG},
            {"PackBarCode", m_tboxActiveInfo_s.PackBarCode, confMMap::PACKBAR_CODE},
            {"phone_number", m_tboxActiveInfo_s.phone_number, confMMap::PHONE_NUMBER}};

        if (fieldToGet.empty()) {
            for (const auto& field : fields) {
                confMMap::confMMapClass_g.getConfig(m_tboxActiveInfo_s, field.value, field.maxLen);
                std::cout << field.name << ": " << field.value << std::endl;
            }
        } else {
            for (const auto& field : fields) {
                if (fieldToGet == field.name) {
                    fieldFound = true;
                    confMMap::confMMapClass_g.getConfig(m_tboxActiveInfo_s, field.value, field.maxLen);
                    std::cout << field.value << std::endl;
                    break;
                }
            }
            if (!fieldFound) {  // Bool
                struct EnumMapping {
                    const char* name;
                    confMMap::TboxBoolConfigMem enumVal;
                } mappingsInt[] = {
                    {"HIGH_CONFIGURATION", confMMap::HIGH_CONFIGURATION},
                    {"SAFE_MODE", confMMap::SAFE_MODE},
                    {"OTAEnable", confMMap::OTAEnable},
                };
                for (const auto& mapping : mappingsInt) {
                    if (fieldToGet == mapping.name) {
                        fieldFound = true;
                        bool ret = confMMap::confMMapClass_g.getConfig(mapping.enumVal);
                        std::cout << fieldToGet << ": " << ret << std::endl;
                        break;
                    }
                }
            }
            if (!fieldFound) {  //SOA
                int retVal = confMMap::confMMapClass_g.getSOAConfig(fieldToGet);
                if(retVal >= 0){
                    std::cout << fieldToGet << ": " << retVal << std::endl;
                    fieldFound = true;
                }
            }
            if (!fieldFound) {
                std::cerr << "Invalid field name: " << fieldToGet << std::endl;
            }
        }
    } break;
    case setCanInfoBySigName: {
        if (argc != 4) {
            std::cerr << "Usage: ./testConfMMap <func> <sigName> <VAL> " << std::endl;
            break;
        }
        confMMapClass_g.setCanInfoBySigName(argv[2], atoi(argv[3]));
    } break;
    case getCanInfoBySigName: {
        if (argc != 3) {
            std::cerr << "Usage: ./testConfMMap <func> <sigName>" << std::endl;
            break;
        }
        std::string sigName = argv[2];

        bool canValid = (sigName.find("_Valid") != std::string::npos);
        if (canValid) {
            auto caninfo = confMMapClass_g.getCanInfo();
            
            struct CanFieldMapping {
                const char* name;
                BYTE value;
            };
            CanFieldMapping canFields[] = {
			//CAN getCanValidBySigName start
			{"ACU_1_Valid", caninfo.ACU_1_Valid},
 			{"ACU_Diag_Req_Valid", caninfo.ACU_Diag_Req_Valid},
 			{"ACU_Diag_Resp_Valid", caninfo.ACU_Diag_Resp_Valid},
 			{"ADC_1_Valid", caninfo.ADC_1_Valid},
 			{"ADC_2_Valid", caninfo.ADC_2_Valid},
 			{"ADC_3_Valid", caninfo.ADC_3_Valid},
 			{"ADC_4_Valid", caninfo.ADC_4_Valid},
 			{"ADC_Diag_Req_Valid", caninfo.ADC_Diag_Req_Valid},
 			{"ADC_Diag_Resp_Valid", caninfo.ADC_Diag_Resp_Valid},
 			{"ADC_indentify_Valid", caninfo.ADC_indentify_Valid},
 			{"AMP_Diag_Req_Valid", caninfo.AMP_Diag_Req_Valid},
 			{"AMP_Diag_Resp_Valid", caninfo.AMP_Diag_Resp_Valid},
 			{"APA_1_Valid", caninfo.APA_1_Valid},
 			{"APA_2_Valid", caninfo.APA_2_Valid},
 			{"APC_1_Valid", caninfo.APC_1_Valid},
 			{"APC_2_Valid", caninfo.APC_2_Valid},
 			{"APC_3_Valid", caninfo.APC_3_Valid},
 			{"APC_4_Valid", caninfo.APC_4_Valid},
 			{"APC_6_Valid", caninfo.APC_6_Valid},
 			{"ATC_1_Valid", caninfo.ATC_1_Valid},
 			{"ATC_2_Valid", caninfo.ATC_2_Valid},
 			{"ATC_3_Valid", caninfo.ATC_3_Valid},
 			{"ATC_4_Valid", caninfo.ATC_4_Valid},
 			{"BCM_1_Valid", caninfo.BCM_1_Valid},
 			{"BCM_Diag_Req_Valid", caninfo.BCM_Diag_Req_Valid},
 			{"BCM_Diag_Resp_Valid", caninfo.BCM_Diag_Resp_Valid},
 			{"BCM_test_IDS_Valid", caninfo.BCM_test_IDS_Valid},
 			{"BLE_1_Valid", caninfo.BLE_1_Valid},
 			{"BLE_Diag_Req_Valid", caninfo.BLE_Diag_Req_Valid},
 			{"BLE_Diag_Resp_Valid", caninfo.BLE_Diag_Resp_Valid},
 			{"BMS_1_Valid", caninfo.BMS_1_Valid},
 			{"BMS_2_Valid", caninfo.BMS_2_Valid},
 			{"BMS_3_Valid", caninfo.BMS_3_Valid},
 			{"BMS_4_Valid", caninfo.BMS_4_Valid},
 			{"BMS_CellTemp_Valid", caninfo.BMS_CellTemp_Valid},
 			{"BMS_CellVoltage1_Valid", caninfo.BMS_CellVoltage1_Valid},
 			{"BMS_CellVoltage2_Valid", caninfo.BMS_CellVoltage2_Valid},
 			{"BMS_CellVoltage3_Valid", caninfo.BMS_CellVoltage3_Valid},
 			{"BMS_CellVoltage4_Valid", caninfo.BMS_CellVoltage4_Valid},
 			{"BMS_CellVoltage5_Valid", caninfo.BMS_CellVoltage5_Valid},
 			{"BMS_CellVoltage6_Valid", caninfo.BMS_CellVoltage6_Valid},
 			{"BMS_CellVoltage7_Valid", caninfo.BMS_CellVoltage7_Valid},
 			{"BMS_CellVoltage8_Valid", caninfo.BMS_CellVoltage8_Valid},
 			{"BMS_Charging_1_Valid", caninfo.BMS_Charging_1_Valid},
 			{"BMS_Config_Valid", caninfo.BMS_Config_Valid},
 			{"BMS_Diag_Valid", caninfo.BMS_Diag_Valid},
 			{"BMS_Diag_Req_Valid", caninfo.BMS_Diag_Req_Valid},
 			{"BMS_Diag_Resp_Valid", caninfo.BMS_Diag_Resp_Valid},
 			{"BMS_Finish_Valid", caninfo.BMS_Finish_Valid},
 			{"CGW_1_Valid", caninfo.CGW_1_Valid},
 			{"CGW_2_Valid", caninfo.CGW_2_Valid},
 			{"CGW_3_Valid", caninfo.CGW_3_Valid},
 			{"CGW_4_Valid", caninfo.CGW_4_Valid},
 			{"CGW_5_Valid", caninfo.CGW_5_Valid},
 			{"CGW_Diag_Req_Valid", caninfo.CGW_Diag_Req_Valid},
 			{"CGW_Diag_Resp_Valid", caninfo.CGW_Diag_Resp_Valid},
 			{"Charger_1_Valid", caninfo.Charger_1_Valid},
 			{"compressor_1_Valid", caninfo.compressor_1_Valid},
 			{"Compressor_Diag_Req_Valid", caninfo.Compressor_Diag_Req_Valid},
 			{"Compressor_Diag_Resp_Valid", caninfo.Compressor_Diag_Resp_Valid},
 			{"CSC_1_Valid", caninfo.CSC_1_Valid},
 			{"DCDC_1_Valid", caninfo.DCDC_1_Valid},
 			{"DCDC_Diag_Req_Valid", caninfo.DCDC_Diag_Req_Valid},
 			{"DCDC_Diag_Resp_Valid", caninfo.DCDC_Diag_Resp_Valid},
 			{"DDCU_1_Valid", caninfo.DDCU_1_Valid},
 			{"Diag_Fun_Req_Valid", caninfo.Diag_Fun_Req_Valid},
 			{"DMS_1_Valid", caninfo.DMS_1_Valid},
 			{"DP_1_Valid", caninfo.DP_1_Valid},
 			{"DSCU_1_Valid", caninfo.DSCU_1_Valid},
 			{"DSCU_Diag_Req_Valid", caninfo.DSCU_Diag_Req_Valid},
 			{"DSCU_Diag_Resp_Valid", caninfo.DSCU_Diag_Resp_Valid},
 			{"EEM_2_Valid", caninfo.EEM_2_Valid},
 			{"EGSM_1_Valid", caninfo.EGSM_1_Valid},
 			{"EMS_1_Valid", caninfo.EMS_1_Valid},
 			{"EMS_2_Valid", caninfo.EMS_2_Valid},
 			{"EMS_Diag_Req_Valid", caninfo.EMS_Diag_Req_Valid},
 			{"EMS_Diag_Resp_Valid", caninfo.EMS_Diag_Resp_Valid},
 			{"EPB_1_Valid", caninfo.EPB_1_Valid},
 			{"EPS_1_Valid", caninfo.EPS_1_Valid},
 			{"EPS_2_Valid", caninfo.EPS_2_Valid},
 			{"EPS_Diag_Req_Valid", caninfo.EPS_Diag_Req_Valid},
 			{"EPS_Diag_Resp_Valid", caninfo.EPS_Diag_Resp_Valid},
 			{"ESP_1_Valid", caninfo.ESP_1_Valid},
 			{"ESP_2_Valid", caninfo.ESP_2_Valid},
 			{"ESP_3_Valid", caninfo.ESP_3_Valid},
 			{"ESP_Tyre_Valid", caninfo.ESP_Tyre_Valid},
 			{"FL_Diag_Req_Valid", caninfo.FL_Diag_Req_Valid},
 			{"FL_Diag_Resp_Valid", caninfo.FL_Diag_Resp_Valid},
 			{"FR_Diag_Req_Valid", caninfo.FR_Diag_Req_Valid},
 			{"FR_Diag_Resp_Valid", caninfo.FR_Diag_Resp_Valid},
 			{"Fradar_1_Valid", caninfo.Fradar_1_Valid},
 			{"Fradar_Diag_Req_Valid", caninfo.Fradar_Diag_Req_Valid},
 			{"Fradar_Diag_Resp_Valid", caninfo.Fradar_Diag_Resp_Valid},
 			{"GCU_Diag_Req_Valid", caninfo.GCU_Diag_Req_Valid},
 			{"GCU_Diag_Resp_Valid", caninfo.GCU_Diag_Resp_Valid},
 			{"GPS_1_Valid", caninfo.GPS_1_Valid},
 			{"GW_indentify_Valid", caninfo.GW_indentify_Valid},
 			{"HCU_EV_1_Valid", caninfo.HCU_EV_1_Valid},
 			{"HCU_EV_2_Valid", caninfo.HCU_EV_2_Valid},
 			{"HCU_PT_1_Valid", caninfo.HCU_PT_1_Valid},
 			{"HCU_PT_2_Valid", caninfo.HCU_PT_2_Valid},
 			{"HCU_PT_3_Valid", caninfo.HCU_PT_3_Valid},
 			{"HU_1_Valid", caninfo.HU_1_Valid},
 			{"HU_2_Valid", caninfo.HU_2_Valid},
 			{"HU_3_Valid", caninfo.HU_3_Valid},
 			{"IBC_Diag_Req_Valid", caninfo.IBC_Diag_Req_Valid},
 			{"IBC_Diag_Resp_Valid", caninfo.IBC_Diag_Resp_Valid},
 			{"IC_1_Valid", caninfo.IC_1_Valid},
 			{"IC_2_Valid", caninfo.IC_2_Valid},
 			{"IC_3_Valid", caninfo.IC_3_Valid},
 			{"IC_4_Valid", caninfo.IC_4_Valid},
 			{"IFC_Diag_Req_Valid", caninfo.IFC_Diag_Req_Valid},
 			{"IFC_Diag_Resp_Valid", caninfo.IFC_Diag_Resp_Valid},
 			{"IVI_Diag_Req_Valid", caninfo.IVI_Diag_Req_Valid},
 			{"IVI_Diag_Resp_Valid", caninfo.IVI_Diag_Resp_Valid},
 			{"IVI_indentify_Valid", caninfo.IVI_indentify_Valid},
 			{"LCDA_1_Valid", caninfo.LCDA_1_Valid},
 			{"LCDAM_Diag_Req_Valid", caninfo.LCDAM_Diag_Req_Valid},
 			{"LCDAM_Diag_Resp_Valid", caninfo.LCDAM_Diag_Resp_Valid},
 			{"LCDAS_Diag_Req_Valid", caninfo.LCDAS_Diag_Req_Valid},
 			{"LCDAS_Diag_Resp_Valid", caninfo.LCDAS_Diag_Resp_Valid},
 			{"MCU1_1_Valid", caninfo.MCU1_1_Valid},
 			{"MCU1_2_Valid", caninfo.MCU1_2_Valid},
 			{"MCU1_3_Valid", caninfo.MCU1_3_Valid},
 			{"MCU_Diag_Req_Valid", caninfo.MCU_Diag_Req_Valid},
 			{"MCU_Diag_Resp_Valid", caninfo.MCU_Diag_Resp_Valid},
 			{"NM_ADC_Valid", caninfo.NM_ADC_Valid},
 			{"NM_AMP_Valid", caninfo.NM_AMP_Valid},
 			{"NM_BCM_Valid", caninfo.NM_BCM_Valid},
 			{"NM_BLE_Valid", caninfo.NM_BLE_Valid},
 			{"NM_BMS_Valid", caninfo.NM_BMS_Valid},
 			{"NM_CR_RL_Valid", caninfo.NM_CR_RL_Valid},
 			{"NM_CR_RR_Valid", caninfo.NM_CR_RR_Valid},
 			{"NM_DCDC_Valid", caninfo.NM_DCDC_Valid},
 			{"NM_DSCU_Valid", caninfo.NM_DSCU_Valid},
 			{"NM_EMS_Valid", caninfo.NM_EMS_Valid},
 			{"NM_EPB_Valid", caninfo.NM_EPB_Valid},
 			{"NM_GCU_Valid", caninfo.NM_GCU_Valid},
 			{"NM_GW_Valid", caninfo.NM_GW_Valid},
 			{"NM_IBC_Valid", caninfo.NM_IBC_Valid},
 			{"NM_IVI_Valid", caninfo.NM_IVI_Valid},
 			{"NM_MCU1_Valid", caninfo.NM_MCU1_Valid},
 			{"NM_PLG_Valid", caninfo.NM_PLG_Valid},
 			{"NM_PSCU_Valid", caninfo.NM_PSCU_Valid},
 			{"NM_SCS_Valid", caninfo.NM_SCS_Valid},
 			{"NM_VCU_Valid", caninfo.NM_VCU_Valid},
 			{"NM_WCM_Valid", caninfo.NM_WCM_Valid},
 			{"PDC_1_Valid", caninfo.PDC_1_Valid},
 			{"PDC_Diag_Req_Valid", caninfo.PDC_Diag_Req_Valid},
 			{"PDC_Diag_Resp_Valid", caninfo.PDC_Diag_Resp_Valid},
 			{"PDCU_1_Valid", caninfo.PDCU_1_Valid},
 			{"PLG_1_Valid", caninfo.PLG_1_Valid},
 			{"PLG_Diag_Req_Valid", caninfo.PLG_Diag_Req_Valid},
 			{"PLG_Diag_Resp_Valid", caninfo.PLG_Diag_Resp_Valid},
 			{"PSCU_1_Valid", caninfo.PSCU_1_Valid},
 			{"PSCU_Diag_Req_Valid", caninfo.PSCU_Diag_Req_Valid},
 			{"PSCU_Diag_Resp_Valid", caninfo.PSCU_Diag_Resp_Valid},
 			{"SCS_1_Valid", caninfo.SCS_1_Valid},
 			{"SCS_Diag_Req_Valid", caninfo.SCS_Diag_Req_Valid},
 			{"SCS_Diag_Resp_Valid", caninfo.SCS_Diag_Resp_Valid},
 			{"TBOX_1_Valid", caninfo.TBOX_1_Valid},
 			{"TPMS_1_Valid", caninfo.TPMS_1_Valid},
 			{"VCU_Diag_Req_Valid", caninfo.VCU_Diag_Req_Valid},
 			{"VCU_Diag_Resp_Valid", caninfo.VCU_Diag_Resp_Valid},
 			{"VHRmessage_BLE_Valid", caninfo.VHRmessage_BLE_Valid},
 			{"WCM_1_Valid", caninfo.WCM_1_Valid},
 			{"WCM_Diag_Req_Valid", caninfo.WCM_Diag_Req_Valid},
 			{"WCM_Diag_Resp_Valid", caninfo.WCM_Diag_Resp_Valid},
 			{"XCP_3_Valid", caninfo.XCP_3_Valid},
 			{"XCP_4_Valid", caninfo.XCP_4_Valid},
 			{"YAW_1_Valid", caninfo.YAW_1_Valid},
 			//CAN getCanValidBySigName end
			//LIN getCanValidBySigName start
			{"RLS_1_Valid",  caninfo.RLS_1_Valid}, 
			{"SSM_1_Valid",  caninfo.SSM_1_Valid}, 
			{"RLS_2_Valid",  caninfo.RLS_2_Valid}, 
			//LIN getCanValidBySigName end
			//LIN3 getCanValidBySigName start
			{"MasssageChair_D_1_Valid",  caninfo.MasssageChair_D_1_Valid}, 
			{"MasssageChair_P_1_Valid",  caninfo.MasssageChair_P_1_Valid}, 
			{"MassageChair_RL_1_Valid",  caninfo.MassageChair_RL_1_Valid}, 
			{"MassageChair_RR_1_Valid",  caninfo.MassageChair_RR_1_Valid}, 
			{"LumbarSupport_D_1_Valid",  caninfo.LumbarSupport_D_1_Valid}, 
			{"LumbarSupport_P_1_Valid",  caninfo.LumbarSupport_P_1_Valid}, 
			//LIN3 getCanValidBySigName end
            
            };
            for(auto &item : canFields){
                if(item.name == sigName){   
                    std:: cout << sigName << "=" <<  static_cast<int>(item.value) << std::endl;
                    return 0;
                }
            }
            std::cerr << "can't find " << sigName << std::endl;

            break;
        }

        {
            // LIN
            auto caninfo = confMMapClass_g.getCanInfo();
            struct LinMapping {
                const char* name;
                WORD value;
            };
            LinMapping linFields[] = {
                // LIN caninfo mappings
                {"RLS_1_Valid", caninfo.RLS_1_Valid},
                {"LightSignalReady", caninfo.LightSignalReady},
                {"WiperSpeed", caninfo.WiperSpeed},
                {"Splash", caninfo.Splash},
                {"Light_On", caninfo.Light_On},
                {"Light_On_Invers", caninfo.Light_On_Invers},
                {"Twilight_On", caninfo.Twilight_On},
                {"Twilight_On_Invers", caninfo.Twilight_On_Invers},
                {"RS_Error", caninfo.RS_Error},
                {"LS_Error", caninfo.LS_Error},
                {"LIN_Error", caninfo.LIN_Error},
                {"Calibrationstatus", caninfo.Calibrationstatus},
                {"Brightness_IR_Left", caninfo.Brightness_IR_Left},
                {"Brightness_FW", caninfo.Brightness_FW},
                {"RainIntensity", caninfo.RainIntensity},
                {"Brightness_IR_Right", caninfo.Brightness_IR_Right},
                {"SSM_1_Valid", caninfo.SSM_1_Valid},
                {"Status_SSM", caninfo.Status_SSM},
                {"SystemSt_SSM", caninfo.SystemSt_SSM},
                {"CurrentPosition_SSM", caninfo.CurrentPosition_SSM},
                {"RLS_2_Valid", caninfo.RLS_2_Valid},
                {"Brightness_UP", caninfo.Brightness_UP},
                {"Temperature", caninfo.Temperature},
                {"Humid", caninfo.Humid},
                {"DewPointTemperature", caninfo.DewPointTemperature},

                // LIN3 caninfo mappings
                {"MasssageChair_D_1_Valid", caninfo.MasssageChair_D_1_Valid},
                {"MassageIntensityLevelSt_D", caninfo.MassageIntensityLevelSt_D},
                {"MassageModeSt_D", caninfo.MassageModeSt_D},
                {"MasssageChair_P_1_Valid", caninfo.MasssageChair_P_1_Valid},
                {"MassageIntensityLevelSt_P", caninfo.MassageIntensityLevelSt_P},
                {"MassageModeSt_P", caninfo.MassageModeSt_P},
                {"MassageChair_RL_1_Valid", caninfo.MassageChair_RL_1_Valid},
                {"MassageIntensityLevelSt_RL", caninfo.MassageIntensityLevelSt_RL},
                {"MassageModeSt_RL", caninfo.MassageModeSt_RL},
                {"MassageChair_RR_1_Valid", caninfo.MassageChair_RR_1_Valid},
                {"MassageIntensityLevelSt_RR", caninfo.MassageIntensityLevelSt_RR},
                {"MassageModeSt_RR", caninfo.MassageModeSt_RR},
                {"LumbarSupport_D_1_Valid", caninfo.LumbarSupport_D_1_Valid},
                {"BackSoothingWorkMode_D", caninfo.BackSoothingWorkMode_D},
                {"LS_ComfOptionalButton_D", caninfo.LS_ComfOptionalButton_D},
                {"LumbarSupport_P_1_Valid", caninfo.LumbarSupport_P_1_Valid},
                {"BackSoothingWorkMode_P", caninfo.BackSoothingWorkMode_P},
                {"LS_ComfOptionalButton_P", caninfo.LS_ComfOptionalButton_P},
            };
            for(auto &item : linFields){
                if(item.name == sigName){   
                    std:: cout << sigName << "=" <<  static_cast<int>(item.value) << std::endl;
                    return 0;
                }
            }
        }

        uint16_t can_id = 0,
                   startBit = 0, length = 0;
        uint64_t retVal = 0;
        CANLINInfoTuple cltup;
        if (!cltup.getStartBitEndBitBySigName(sigName, can_id, startBit, length)) {
            std::cerr << "getStartBitEndBitBySigName failed" << std::endl;
            return -1;
        }
        auto ret = confMMap::confMMapClass_g.getCanValByStartBit(can_id, startBit, startBit + length - 1, retVal);
        if (ret != RET_OK) {
            std::cerr << "getCanValByStartBit failed, ret:" << ret << std::endl;
            return -1;
        }
        std::cout << sigName << "=" << retVal << std::endl;
        break;

    } break;
    case writeActiveinfo:{
        confMMap::TboxActiveInfo_s m_tboxActiveInfo_s;
        char vincode[VIN_CODE_LEN + 1] = "12345678901234567";
        char iccid[ICCID_LEN + 1] = "12345678901234567890";
        char imei[IMEI_LEN + 1] = "12345678901234567890123456789012";
        char imsi[IMSI_LEN + 1] = "1234567890123456";
        char sn[TBOX_SN_LEN + 1] = "12345678901234567890123456";
        char mcu_version[TBOX_MCU_VERSION_LEN + 1] = "12345678901234567890123456789012";
        char hardware_version[TBOX_HARDWARE_VERSION_LEN + 1] = "1234567890";

        memcpy(m_tboxActiveInfo_s.vincode, vincode, std::min(strlen(vincode), (size_t)confMMap::VIN_CODE_LEN));
        memcpy(m_tboxActiveInfo_s.iccid, iccid, std::min(strlen(iccid), (size_t)confMMap::ICCID_LEN));
        memcpy(m_tboxActiveInfo_s.imei, imei, std::min(strlen(imei), (size_t)confMMap::IMEI_LEN));
        memcpy(m_tboxActiveInfo_s.imsi, imsi, std::min(strlen(imsi), (size_t)confMMap::IMSI_LEN));
        memcpy(m_tboxActiveInfo_s.sn, sn, std::min(strlen(sn), (size_t)confMMap::TBOX_SN_LEN));
        memcpy(m_tboxActiveInfo_s.mcu_version, mcu_version, std::min(strlen(mcu_version), (size_t)confMMap::TBOX_MCU_VERSION_LEN));
        memcpy(m_tboxActiveInfo_s.hardware_version, hardware_version, std::min(strlen(hardware_version), (size_t)confMMap::TBOX_HARDWARE_VERSION_LEN));

        if (confMMap::confMMapClass_g.setConfig(m_tboxActiveInfo_s, (char*)m_tboxActiveInfo_s.vincode, sizeof(m_tboxActiveInfo_s.vincode)) != 0)
            std::cerr << "failed to write vincode to shared memory." << std::endl;
        if (confMMap::confMMapClass_g.setConfig(m_tboxActiveInfo_s, (char*)m_tboxActiveInfo_s.iccid, sizeof(m_tboxActiveInfo_s.iccid)) != 0)
            std::cerr << "failed to write iccid to shared memory." << std::endl;
        if (confMMap::confMMapClass_g.setConfig(m_tboxActiveInfo_s, (char*)m_tboxActiveInfo_s.imei, sizeof(m_tboxActiveInfo_s.imei)) != 0)
            std::cerr << "failed to write imei to shared memory." << std::endl;
        if (confMMap::confMMapClass_g.setConfig(m_tboxActiveInfo_s, (char*)m_tboxActiveInfo_s.imsi, sizeof(m_tboxActiveInfo_s.imsi)) != 0)
            std::cerr << "failed to write imsi to shared memory." << std::endl;
        if (confMMap::confMMapClass_g.setConfig(m_tboxActiveInfo_s, (char*)m_tboxActiveInfo_s.sn, sizeof(m_tboxActiveInfo_s.sn)) != 0)
            std::cerr << "failed to write sn to shared memory." << std::endl;
        if (confMMap::confMMapClass_g.setConfig(m_tboxActiveInfo_s, (char*)m_tboxActiveInfo_s.mcu_version, sizeof(m_tboxActiveInfo_s.mcu_version)) != 0)
            std::cerr << "failed to write mcu_version to shared memory." << std::endl;
        if (confMMap::confMMapClass_g.setConfig(m_tboxActiveInfo_s, (char*)m_tboxActiveInfo_s.hardware_version, sizeof(m_tboxActiveInfo_s.hardware_version)) != 0)
            std::cerr << "failed to write hardware_version to shared memory." << std::endl;

        char m_phone_number[PHONE_NUMBER + 1] = {0};
        memcpy(m_phone_number, "13999999999", 10);
        memcpy(m_tboxActiveInfo_s.phone_number, m_phone_number, std::min(strlen(m_phone_number), (size_t)confMMap::PHONE_NUMBER));
        if (confMMap::confMMapClass_g.setConfig(m_tboxActiveInfo_s, (char*)m_tboxActiveInfo_s.phone_number, sizeof(m_tboxActiveInfo_s.phone_number)) != 0)
            std::cerr << "failed to write hardware_version to shared memory." << std::endl;
        std::cout << "write data to  shared memory finish" << std::endl;
    }break;
    case syncCanInfo:{
        confMMap::confMMapClass_g.syncCanInfo();
    }break;
    case setvehsig:{
        if (argc != 4) {
            std::cerr << "Usage: ./testConfMMap <func> <sigName> <VAL> " << std::endl;
            break;
        }
        std::string fieldName = argv[2];
        int value = atoi(argv[3]);
        VehicleConditionSig mockData = confMMap::confMMapClass_g.getVehicleConditionCanInfo();

        if (fieldName == "ChargeOnOffSts") mockData.ChargeOnOffSts = value;
        else if (fieldName == "ChargeStartTime_Hr") mockData.ChargeStartTime_Hr = value;
        else if (fieldName == "ChargeStartTime_Min") mockData.ChargeStartTime_Min = value;
        else if (fieldName == "ChargeStopTime_Hr") mockData.ChargeStopTime_Hr = value;
        else if (fieldName == "ChargeStopTime_Min") mockData.ChargeStopTime_Min = value;
        else if (fieldName == "ChargeReptModSet") mockData.ChargeReptModSet = value;
        else if (fieldName == "ChargeMonReptSet") mockData.ChargeMonReptSet = value;
        else if (fieldName == "ChargeTuesReptSet") mockData.ChargeTuesReptSet = value;
        else if (fieldName == "ChargeWedReptSet") mockData.ChargeWedReptSet = value;
        else if (fieldName == "ChargeThurReptSet") mockData.ChargeThurReptSet = value;
        else if (fieldName == "ChargeFriReptSet") mockData.ChargeFriReptSet = value;
        else if (fieldName == "ChargeSatReptSet") mockData.ChargeSatReptSet = value;
        else if (fieldName == "ChargeSunReptSet") mockData.ChargeSunReptSet = value;
        else if (fieldName == "OTAOnOffSts") mockData.OTAOnOffSts = value;
        else if (fieldName == "OTAStartTime_Hr") mockData.OTAStartTime_Hr = value;
        else if (fieldName == "OTAStartTime_Min") mockData.OTAStartTime_Min = value;
        else if (fieldName == "OTAStopTime_Hr") mockData.OTAStopTime_Hr = value;
        else if (fieldName == "OTAStopTime_Min") mockData.OTAStopTime_Min = value;
        else if (fieldName == "OTARcptModSet") mockData.OTARcptModSet = value;
        else if (fieldName == "OTAMonRcptSet") mockData.OTAMonRcptSet = value;
        else if (fieldName == "OTATuesRcptSet") mockData.OTATuesRcptSet = value;
        else if (fieldName == "OTAWedRcptSet") mockData.OTAWedRcptSet = value;
        else if (fieldName == "OTATHurRcptSet") mockData.OTATHurRcptSet = value;
        else if (fieldName == "OTAFriRcptSet") mockData.OTAFriRcptSet = value;
        else if (fieldName == "OTASatRcptSet") mockData.OTASatRcptSet = value;
        else if (fieldName == "OTASunRcptSet") mockData.OTASunRcptSet = value;
        else if (fieldName == "PetModeSts") mockData.PetModeSts = value;
        else if (fieldName == "OnOffSts_1") mockData.OnOffSts_1 = value;
        else if (fieldName == "WashCarMode") mockData.WashCarMode = value;
        else if (fieldName == "CampModeSts") mockData.CampModeSts = value;
        else if (fieldName == "TelcoSts") mockData.TelcoSts = value;
        else if (fieldName == "CALLType") mockData.CALLType = value;
        else if (fieldName == "CALLActSrc") mockData.CALLActSrc = value;
        else if (fieldName == "XCALLVehStsInfoPush") mockData.XCALLVehStsInfoPush = value;
        else if (fieldName == "XCallDirection") mockData.XCallDirection = value;
        else if (fieldName == "ActvSts_1") mockData.ActvSts_1 = value;
        else if (fieldName == "SentryModeAlarmSts") mockData.SentryModeAlarmSts = value;
        else if (fieldName == "OnOffSts_2") mockData.OnOffSts_2 = value;
        else if (fieldName == "ActvSts_2") mockData.ActvSts_2 = value;
        else if (fieldName == "PetModWarnSts") mockData.PetModWarnSts = value;
        else if (fieldName == "EnaSts4") mockData.EnaSts4 = value;
        else {
            std::cout << "无效字段名" << std::endl;
            break;
        }

        confMMap::confMMapClass_g.flushVehCondSig(mockData);
        std::cout << "字段 " << fieldName << " 已设置为 " << value << std::endl;

    }break;
    case getvehsig:{
        if (argc != 3) {
            std::cerr << "Usage: ./testConfMMap <func> <sigName>" << std::endl;
            break;
        }
        std::string fieldName = argv[2];
        VehicleConditionSig mockData = confMMap::confMMapClass_g.getVehicleConditionCanInfo();

        if (fieldName == "ChargeOnOffSts") std::cout << "ChargeOnOffSts: " << (int)mockData.ChargeOnOffSts << std::endl;
        else if (fieldName == "ChargeStartTime_Hr") std::cout << "ChargeStartTime_Hr: " << (int)mockData.ChargeStartTime_Hr << std::endl;
        else if (fieldName == "ChargeStartTime_Min") std::cout << "ChargeStartTime_Min: " << (int)mockData.ChargeStartTime_Min << std::endl;
        else if (fieldName == "ChargeStopTime_Hr") std::cout << "ChargeStopTime_Hr: " << (int)mockData.ChargeStopTime_Hr << std::endl;
        else if (fieldName == "ChargeStopTime_Min") std::cout << "ChargeStopTime_Min: " << (int)mockData.ChargeStopTime_Min << std::endl;
        else if (fieldName == "ChargeReptModSet") std::cout << "ChargeReptModSet: " << (int)mockData.ChargeReptModSet << std::endl;
        else if (fieldName == "ChargeMonReptSet") std::cout << "ChargeMonReptSet: " << (int)mockData.ChargeMonReptSet << std::endl;
        else if (fieldName == "ChargeTuesReptSet") std::cout << "ChargeTuesReptSet: " << (int)mockData.ChargeTuesReptSet << std::endl;
        else if (fieldName == "ChargeWedReptSet") std::cout << "ChargeWedReptSet: " << (int)mockData.ChargeWedReptSet << std::endl;
        else if (fieldName == "ChargeThurReptSet") std::cout << "ChargeThurReptSet: " << (int)mockData.ChargeThurReptSet << std::endl;
        else if (fieldName == "ChargeFriReptSet") std::cout << "ChargeFriReptSet: " << (int)mockData.ChargeFriReptSet << std::endl;
        else if (fieldName == "ChargeSatReptSet") std::cout << "ChargeSatReptSet: " << (int)mockData.ChargeSatReptSet << std::endl;
        else if (fieldName == "ChargeSunReptSet") std::cout << "ChargeSunReptSet: " << (int)mockData.ChargeSunReptSet << std::endl;
        else if (fieldName == "OTAOnOffSts") std::cout << "OTAOnOffSts: " << (int)mockData.OTAOnOffSts << std::endl;
        else if (fieldName == "OTAStartTime_Hr") std::cout << "OTAStartTime_Hr: " << (int)mockData.OTAStartTime_Hr << std::endl;
        else if (fieldName == "OTAStartTime_Min") std::cout << "OTAStartTime_Min: " << (int)mockData.OTAStartTime_Min << std::endl;
        else if (fieldName == "OTAStopTime_Hr") std::cout << "OTAStopTime_Hr: " << (int)mockData.OTAStopTime_Hr << std::endl;
        else if (fieldName == "OTAStopTime_Min") std::cout << "OTAStopTime_Min: " << (int)mockData.OTAStopTime_Min << std::endl;
        else if (fieldName == "OTARcptModSet") std::cout << "OTARcptModSet: " << (int)mockData.OTARcptModSet << std::endl;
        else if (fieldName == "OTAMonRcptSet") std::cout << "OTAMonRcptSet: " << (int)mockData.OTAMonRcptSet << std::endl;
        else if (fieldName == "OTATuesRcptSet") std::cout << "OTATuesRcptSet: " << (int)mockData.OTATuesRcptSet << std::endl;
        else if (fieldName == "OTAWedRcptSet") std::cout << "OTAWedRcptSet: " << (int)mockData.OTAWedRcptSet << std::endl;
        else if (fieldName == "OTATHurRcptSet") std::cout << "OTATHurRcptSet: " << (int)mockData.OTATHurRcptSet << std::endl;
        else if (fieldName == "OTAFriRcptSet") std::cout << "OTAFriRcptSet: " << (int)mockData.OTAFriRcptSet << std::endl;
        else if (fieldName == "OTASatRcptSet") std::cout << "OTASatRcptSet: " << (int)mockData.OTASatRcptSet << std::endl;
        else if (fieldName == "OTASunRcptSet") std::cout << "OTASunRcptSet: " << (int)mockData.OTASunRcptSet << std::endl;
        else if (fieldName == "PetModeSts") std::cout << "PetModeSts: " << (int)mockData.PetModeSts << std::endl;
        else if (fieldName == "OnOffSts_1") std::cout << "OnOffSts_1: " << (int)mockData.OnOffSts_1 << std::endl;
        else if (fieldName == "WashCarMode") std::cout << "WashCarMode: " << (int)mockData.WashCarMode << std::endl;
        else if (fieldName == "CampModeSts") std::cout << "CampModeSts: " << (int)mockData.CampModeSts << std::endl;
        else if (fieldName == "TelcoSts") std::cout << "TelcoSts: " << (int)mockData.TelcoSts << std::endl;
        else if (fieldName == "CALLType") std::cout << "CALLType: " << (int)mockData.CALLType << std::endl;
        else if (fieldName == "CALLActSrc") std::cout << "CALLActSrc: " << (int)mockData.CALLActSrc << std::endl;
        else if (fieldName == "XCALLVehStsInfoPush") std::cout << "XCALLVehStsInfoPush: " << (int)mockData.XCALLVehStsInfoPush << std::endl;
        else if (fieldName == "XCallDirection") std::cout << "XCallDirection: " << (int)mockData.XCallDirection << std::endl;
        else if (fieldName == "ActvSts_1") std::cout << "ActvSts_1: " << (int)mockData.ActvSts_1 << std::endl;
        else if (fieldName == "SentryModeAlarmSts") std::cout << "SentryModeAlarmSts: " << (int)mockData.SentryModeAlarmSts << std::endl;
        else if (fieldName == "OnOffSts_2") std::cout << "OnOffSts_2: " << (int)mockData.OnOffSts_2 << std::endl;
        else if (fieldName == "ActvSts_2") std::cout << "ActvSts_2: " << (int)mockData.ActvSts_2 << std::endl;
        else if (fieldName == "PetModWarnSts") std::cout << "PetModWarnSts: " << (int)mockData.PetModWarnSts << std::endl;
        else if (fieldName == "EnaSts4") std::cout << "EnaSts4: " << (int)mockData.EnaSts4 << std::endl;
        else {
            std::cout << "无效字段名" << std::endl;
        }



    }break;
    case setSeatCmftFullEnumBits: {
        if (argc != 4) {
            std::cerr << "Usage: ./testConfMMap <func> <sigName> <value>" << std::endl;
            break;
        }

        std::string fieldName = argv[2];
        uint16_t value = static_cast<uint16_t>(atoi(argv[3]));
        // 写入共享内存
        int ret = confMMap::confMMapClass_g.setSeatCmftFullEnumBits(fieldName, value);
        if (ret < 0) {
            std::cerr << "Failed to write " << fieldName << " to shared memory" << std::endl;
        } else {
            std::cout << "Successfully set " << fieldName << " = " << value << std::endl;
        }
    } break;
    case getSeatCmftFullEnumBits:{
        if (argc != 3) {
            std::cerr << "Usage: ./testConfMMap <func> <sigName>" << std::endl;
            break;
        }
        std::string fieldName = argv[2];
        uint16_t value = confMMap::confMMapClass_g.getSeatCmftFullEnumBits(fieldName);
        if(value < 0)
            std::cerr << "Invalid field name: " << fieldName << std::endl;
        else    
            std::cout << fieldName << ": " << value << std::endl;

    }break;   
    case setbcminfo:{
        if (argc != 4) {
            std::cerr << "Usage: ./testConfMMap <func> <sigName> <value>" << std::endl;
            break;
        }
        
        std::string fieldName = argv[2];
        uint8_t fieldValue = atoi(argv[3]);
        // 字符串到枚举值的映射表
        std::map<std::string, EM_MsgM2A_BcmField> stringToEnumMap = {
            {"CGW_RemoteStartFailureReason", FIELD_M2A_CGW_RemoteStartFailureReason},
            {"CGW_ExitRemoteModeReason", FIELD_M2A_CGW_ExitRemoteModeReason},
            {"RCF_IGOn", FIELD_M2A_RCF_IGOn},
            {"RCF_IGOff", FIELD_M2A_RCF_IGOff},
            {"RemoteIGOffFailReason", FIELD_M2A_RemoteIGOffFailReason},
            {"LightLevelAdj", FIELD_M2A_LightLevelAdj},
            {"ExteriorLightInd", FIELD_M2A_ExteriorLightInd},
            {"LowBeamCmd", FIELD_M2A_LowBeamCmd},
            {"FogBeamCmd", FIELD_M2A_FogBeamCmd},
            {"FrontPositionLight", FIELD_M2A_FrontPositionLight},
            {"Carmod", FIELD_M2A_Carmod},
            {"RLSLINCommunicationErr", FIELD_M2A_RLSLINCommunicationErr},
            {"CFG_WiperType", FIELD_M2A_CFG_WiperType},
            {"FrntWiprWashEnaSts", FIELD_M2A_FrntWiprWashEnaSts},
            {"FrntWiprEnaSts", FIELD_M2A_FrntWiprEnaSts},
            {"CarLockWindowsCloseFunInd", FIELD_M2A_CarLockWindowsCloseFunInd},
            {"RemPwrOnTiSetFb", FIELD_M2A_RemPwrOnTiSetFb},
            {"CGW_AllWin_AutoCloseResultFb", FIELD_M2A_CGW_AllWin_AutoCloseResultFb}
        };
        auto it = stringToEnumMap.find(fieldName);
        if (it == stringToEnumMap.end()) {
            std::cerr << "Error: Unknown field name: " << fieldName << std::endl;
            return false; // 如果未找到，返回错误
        }
        bool ret = confMMap::confMMapClass_g.flushBCMInfo(it->second, fieldValue);
        if(ret)
            std::cout << "Successfully set " << fieldName << " = " << static_cast<int>(fieldValue)  
                    << std::endl;
        else
            std::cout << "Failed set " << fieldName << " = " << static_cast<int>(fieldValue)  
                    << std::endl;            

    }break;
    case getbcminfo:{ 
        if (argc != 3) {
            std::cerr << "Usage: ./testConfMMap <func> <sigName>" << std::endl;
            break;
        }
        std::string fieldName = argv[2];
        Ipcf2_MsgM2A_Bcm bcminfo = confMMap::confMMapClass_g.getBCMInfo();
        struct CanFieldMapping {
            const char* name;
            uint8_t value;
        };
        CanFieldMapping canFields[] = {
            {"CGW_RemoteStartFailureReason", bcminfo.CGW_RemoteStartFailureReason},
            {"CGW_ExitRemoteModeReason", bcminfo.CGW_ExitRemoteModeReason},
            {"RCF_IGOn", bcminfo.RCF_IGOn},
            {"RCF_IGOff", bcminfo.RCF_IGOff},
            {"RemoteIGOffFailReason", bcminfo.RemoteIGOffFailReason},
            {"LightLevelAdj", bcminfo.LightLevelAdj},
            {"ExteriorLightInd", bcminfo.ExteriorLightInd},
            {"LowBeamCmd", bcminfo.LowBeamCmd},
            {"FogBeamCmd", bcminfo.FogBeamCmd},
            {"FrontPositionLight", bcminfo.FrontPositionLight},
            {"Carmod", bcminfo.Carmod},
            {"RLSLINCommunicationErr", bcminfo.RLSLINCommunicationErr},
            {"CFG_WiperType", bcminfo.CFG_WiperType},
            {"FrntWiprWashEnaSts", bcminfo.FrntWiprWashEnaSts},
            {"FrntWiprEnaSts", bcminfo.FrntWiprEnaSts},
            {"CarLockWindowsCloseFunInd", bcminfo.CarLockWindowsCloseFunInd},
            {"RemPwrOnTiSetFb", bcminfo.RemPwrOnTiSetFb},
            {"CGW_AllWin_AutoCloseResultFb", bcminfo.CGW_AllWin_AutoCloseResultFb},
        };
        for (auto& item : canFields) {
            if (item.name == fieldName) {
                std::cout << fieldName << "=" << static_cast<int>(item.value) << std::endl;
                return 0;
            }
        }
        std::cerr << "can't find " << fieldName << std::endl;
    }break;
    default:{
        if (argc == 2) {

            //confMMapClass_g.printCaninfoByCanid(confMMapClass_g.getCanInfo(), std::stoul(argv[1], nullptr, 16));
            // unsigned int speed = confMMap::confMMapClass_g.getCanInfo().VehicleSpeed * 0.01;
            // std::cout << "speed: " << speed << std::endl;
            uint16_t can_id = std::stoul(argv[1], nullptr, 16);
            vecSigTuple sigTuple;
            CANLINInfoTuple().getSigTupleByCanid(can_id, sigTuple);
            std::ostringstream oss;
            if(sigTuple.empty()){
                std::cerr << "sigTuple is empty, can_id error" << std::endl;
                return -1;
            }
            for (auto& sig : sigTuple) {
                uint16_t startBit = std::get<1>(sig);
                uint16_t endBit = std::get<1>(sig) + std::get<2>(sig) -1;
                uint64_t retVal = 0;
                confMMap::confMMapClass_g.getCanValByStartBit(can_id, startBit, endBit, retVal);
                oss << std::get<0>(sig) << ":" << retVal << std::endl;
            }
            std::cout << oss.str() << std::flush;

        } else if (argc == 3) {
            confMMapClass_g.setCanInfoBySigName(argv[1], atoi(argv[2]));

        } else if (argc == 4) {
            confMMap::RETVAL ret = CANID_ERROR;
            uint64_t val = 0;
            ret = confMMapClass_g.getCanValByStartBit(uint16_t(atoi(argv[1])), atoi(argv[2]), atoi(argv[3]), val);
            std::cout << argv[1] << " from " << atoi(argv[2]) << " to " << atoi(argv[3]) << " val=" << val
                      << " ret:" << confMMapClass_g.enumToString(ret) << std::endl;

        } else {
            std::cout << "Start flushCan" << std::endl;
            int canId = 0x122;
            // uint8_t canMsg[11] = {0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0};
            vector<uint8_t> vecCanMsg;
            uint8_t length = 0;
            bool valid = false;
            for (auto i = 1; i < argc; ++i) {
                if(i == 2) { 
                    valid = atoi(argv[i]);
                    std::cout << "valid: " << valid << std::endl;
                } else if (3 == i) {
                    length = atoi(argv[i]);
                    std::cout << "length: " << length << std::endl;
                } else if (1 == i) {
                    canId = stoi(argv[i], nullptr, 16);
                    std::cout << "canId:0x" << hex << canId << std::endl;
                } else {
                    vecCanMsg.push_back(atoi(argv[i]));
                    std::cout << " " << hex << static_cast<unsigned int>(atoi(argv[i]));
                }
            }
            std::cout << std::endl;
            uint8_t* pCanMsg = vecCanMsg.data();
	        confMMapClass_g.registerConfmmapLogFunc([](std::string log){
                std::cout << "A-register: "<< log << std::endl;
            });
            confMMapClass_g.flushCan(canId, pCanMsg, length,valid);
            //  !!!! IG OFF时需要同步一下数据，同时删除初始化标志
            //confMMapClass_g.syncCanInfo();
            std::cout << "End flushCan" << std::endl;
        }

    }
        break;
    }


    return 0;
}
