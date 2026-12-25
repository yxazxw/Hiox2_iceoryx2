#include <unistd.h>
#include <stdio.h>
#include <string.h>
#include <iostream>
#include <fstream>
#include <sys/types.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <sys/mman.h>
#include <errno.h>
#include <mutex>
#include "utility.h"
#include "ConfMMapClass.h"
#include "IntelCanUtil.h"
#include <unordered_map>
#include <iomanip>

namespace confMMap {

ConfMMapClass confMMapClass_g;


#ifdef U_ENV //ubuntu
	#define CANINFO_PATH "./canInfo"
	#define CANINFO_INIT_PATH "./canInfo_init_flag"
	#define ACTIVEINFO_PATH "./activeInfo"
	#define SEAT_CMFT_FULL "./seatCmftFull" 
#else
	#ifdef A_ENV  //A核板子
		#define CANINFO_PATH "/HSConfig/canInfo"
		#define CANINFO_INIT_PATH "/HSConfig/canInfo_init_flag"
		#define ACTIVEINFO_PATH "/HSConfig/activeInfo"
		#define SEAT_CMFT_FULL "/HSConfig/seatCmftFull" 
	#else //nad核板子
		#define CANINFO_PATH "/HSConfig/canInfo"
		#define CANINFO_INIT_PATH "/HSConfig/canInfo_init_flag"
		#define ACTIVEINFO_PATH "/HSConfig/activeInfo"
		#define SEAT_CMFT_FULL "/HSConfig/seatCmftFull" 
	#endif
#endif

#define OTASTORAGECANINFO_NAME "otaStorageCanInfo"
#define CGWCANBUFF_NAME "CGWCanBuff"
#define CANSHM_NAME "canInfo"
#define VEHICLECONDCANSHM_NAME "vehicleCondCanInfo"
#define BCMFIELD_NAME "bcmfield"

#define UPDATE_AND_LOG(field, extractExpr,logFunc) \
    do { \
        auto newValue = extractExpr; \
		std::ostringstream logStream; \
        if (logFunc && newValue != this->pCanShm->field) { \
            logStream << #field ": " << static_cast<int>(newValue) ; \
            logFunc(logStream.str()); \
        } \
        this->pCanShm->field = newValue; \
    } while (0)

#define UPDATE_AND_LENGTH_LOG(field, extractExpr, length, logFunc) \
    do { \
		std::ostringstream logStream; \
        if (logFunc && extractExpr != this->pCanShm->field) { \
            logStream << #field ": " << static_cast<bool>(extractExpr)  << " length:"<< static_cast<int>(length); \
            logFunc(logStream.str()); \
        } \
        this->pCanShm->field = extractExpr; \
    } while (0)
/**
 * 构造
 */
ConfMMapClass::ConfMMapClass()
{
    this->init();
}

/**
 * 析构
 */
ConfMMapClass::~ConfMMapClass()
{
    /**
     * @brief Delete By huangyongtao
     *  如果库的调用者使用了libconfMMap.so,在程序退出时，会调用析构函数，取消mmap映射
     * 导致程序重启时，无法访问到正确的数据，导致全0
     */
//    /*取消映射*/

//    int ret = munmap(this->pActiveInfo, sizeof(TboxActiveInfo));
//    if(ret == -1) {
//        LOG_Err("munmap failed, error : %s \n", strerror(errno));
//    } else {
//        LOG_Info("munmap success \n");
//    }

//    ret = munmap(this->pFileMMap, sizeof(FileMMap_s));
//    if(ret == -1) {
//        LOG_Err("munmap failed, error : %s \n", strerror(errno));
//    } else {
//        LOG_Info("munmap success \n");
//    }

//    ret = munmap(this->pCanInfo, sizeof(CanInfo_s));
//    if(ret == -1) {
//        LOG_Err("munmap failed, error : %s \n", strerror(errno));
//    } else {
//        LOG_Info("munmap success \n");
//    }

//    ret = munmap(this->pCanShm, sizeof(CanInfo_s));
//    if(ret == -1) {
//        LOG_Err("munmap failed, error : %s \n", strerror(errno));
//    } else {
//        LOG_Info("munmap success \n");
//    }

//    /*删除内存共享*/
//    ret = shm_unlink(CANSHM_NAME);
//    if(ret == -1) {
//        LOG_Err("shm_unlink failed, error : %s \n", strerror(errno));
//    } else {
//        LOG_Info("munmap success \n");
//    }

}

/**
 * @brief 获取 address 开始的 len 个字节,存放在 TboxActiveInfo_s 中
 * @param out :
 * @param address : start address
 * @param len : 长度
 * @return success return 0, otherwise return -1
 */
int ConfMMapClass::getConfig(TboxActiveInfo_s &out, char *address, int len) const
{ //confMMapClass_g.getConfig(m_tboxActiveInfo_s, (char*)m_tboxActiveInfo_s.sn, TBOX_SN_LEN);
    /*获取相对偏移*/
    uint offset = address - (char*)(&out);
    if(offset + len > sizeof (TboxActiveInfo_s)) {
        LOG_Err("getConfig TboxActiveInfo_s failed, out of TboxActiveInfo_s's range \n");
        return -1;
    }
    /*执行拷贝*/
    if(this->pActiveInfo == nullptr) {
        LOG_Err("getConfig TboxActiveInfo_s failed, pActiveInfo is nullptr \n");
        return -1;
    }
    memcpy((char *)&out + offset , (char *)pActiveInfo + offset, len);
    return 0;
}

/**
 * @brief 设置 address 开始的 len 个字节,存放在 TboxActiveInfo_s 中
 * @param out :
 * @param address : start address
 * @param len : 长度
 * @return success return 0, otherwise return -1
 */
int ConfMMapClass::setConfig(TboxActiveInfo_s &out, char *address, int len)
{
    LOG_Info("setConfig TboxActiveInfo_s, start addr:%p, len:%d \n", address, len);
    uint offset = address - (char *)&out;
    if (offset + len > sizeof(TboxActiveInfo_s)) {
        LOG_Err("setConfig TboxActiveInfo_s failed, out of TboxActiveInfo_s's range \n");
        return -1;
    }
    if(this->pActiveInfo == nullptr) {
        LOG_Err("setConfig TboxActiveInfo_s failed, pActiveInfo is nullptr \n");
        return -1;
    }
    if (memcmp((char*)pActiveInfo + offset, (char *)&out + offset, len) == 0) {
        LOG_Dbg("setConfig TboxActiveInfo_s value is the same, need not to write\n");
        return 0;
    }
	mprotect(pActiveInfo, sizeof(TboxActiveInfo_s), PROT_READ | PROT_WRITE);
    memcpy((char*)pActiveInfo + offset, (char *)&out + offset, len);
    if(msync(pActiveInfo, sizeof(TboxActiveInfo_s), MS_SYNC | MS_INVALIDATE) == 0) {
        LOG_Info("TboxActiveInfo_s msync success \n");
		mprotect(pActiveInfo, sizeof(TboxActiveInfo_s), PROT_READ);        
		return 0;
    } else {
        LOG_Err("TboxActiveInfo_s msync failure \n");
		mprotect(pActiveInfo, sizeof(TboxActiveInfo_s), PROT_READ);
        return -1;
    }
}

int ConfMMapClass::getConfig(TboxConfigMem mem) const
{
	switch (mem)
	{
	case ONLINE_MODE:{
		return pActiveInfo->onlineMode;
	}	break;
    case OTA_MODE_STATE: {
        return pActiveInfo->otaModeState;
    } break;
	case PRINT_CAN_ID: {
        return pActiveInfo->printCanID;
    } break;
	case E541_LOG_LEVEL: {
        return pActiveInfo->logLevel;
    } break;
    default:{
		LOG_Err("getConfig mem can't find \n");
		return -1;
	} break;
	}
}

int ConfMMapClass::setConfig(TboxConfigMem mem, int val)
{
	mprotect(pActiveInfo, sizeof(TboxActiveInfo_s), PROT_READ | PROT_WRITE);
    switch (mem) {
    case ONLINE_MODE: {
        if (val != pActiveInfo->onlineMode)
            pActiveInfo->onlineMode = val;
    } break;
    case OTA_MODE_STATE: {
        if (val != pActiveInfo->otaModeState)
            pActiveInfo->otaModeState = val;
    } break;
    case PRINT_CAN_ID: {
        if (val != pActiveInfo->printCanID)
            pActiveInfo->printCanID = val;
    } break;
    case E541_LOG_LEVEL: {
        if (val != pActiveInfo->logLevel)
            pActiveInfo->logLevel = val;
    } break;
    default: {
        LOG_Err("setConfig mem can't find \n");
    } break;
    }
    if (msync(pActiveInfo, sizeof(TboxActiveInfo_s), MS_SYNC | MS_INVALIDATE) == 0) {
        LOG_Dbg("TboxActiveInfo_s msync success \n");
		mprotect(pActiveInfo, sizeof(TboxActiveInfo_s), PROT_READ);
        return 0;
    } else {
        LOG_Err("TboxActiveInfo_s msync failure \n");
		mprotect(pActiveInfo, sizeof(TboxActiveInfo_s), PROT_READ);
        return -1;
    }
}

bool ConfMMapClass::getConfig(TboxBoolConfigMem mem) const 
{
    switch (mem) {
    case HIGH_CONFIGURATION: {
        return pActiveInfo->highConfiguration;
    } break;
    case SAFE_MODE: {
        return pActiveInfo->safeMode;
    } break;
	case OTAEnable: {
        return pActiveInfo->OTAEnable;
    } break;
    default: {
        LOG_Err("getConfig mem can't find \n");
        return false;
    }
    }
    return false;
}

int ConfMMapClass::setConfig(TboxBoolConfigMem mem, bool val)
{
	mprotect(pActiveInfo, sizeof(TboxActiveInfo_s), PROT_READ | PROT_WRITE);
    switch (mem) {
    case HIGH_CONFIGURATION: {
        if (val != pActiveInfo->highConfiguration)
            pActiveInfo->highConfiguration = val;
    } break;
    case SAFE_MODE: {
        if (val != pActiveInfo->safeMode)
            pActiveInfo->safeMode = val;
    } break;
	case OTAEnable: {
        if (val != pActiveInfo->OTAEnable)
            pActiveInfo->OTAEnable = val;
    } break;
    default: {
        LOG_Err("setConfig mem can't find \n");
    } break;
    }
	if (msync(pActiveInfo, sizeof(TboxActiveInfo_s), MS_SYNC | MS_INVALIDATE) == 0) {
        LOG_Dbg("TboxActiveInfo_s msync success \n");
		mprotect(pActiveInfo, sizeof(TboxActiveInfo_s), PROT_READ);
        return 0;
    } else {
        LOG_Err("TboxActiveInfo_s msync failure \n");
		mprotect(pActiveInfo, sizeof(TboxActiveInfo_s), PROT_READ);
        return -1;
    }
}

/**
 * @brief 刷新 CAN 结构体信息
 * @param can_id : can id
 * @param can_data : can矩阵信息
 * @param engine_type :
 * @return success return 0, otherwise return -1
 */
int ConfMMapClass::flushCan(int can_id, BYTE can_data[], uint8_t length,bool can_valid)
{
#ifdef CAN_LOG_PRINT
	int printCanID;// = pActiveInfo->printCanID;
	bool readRst = readValueFromFile("/oemapp/etc/",printCanID);
    if (printCanID && printCanID == can_id){
        std::ostringstream oss;
        size_t length = std::get<1>(mmCanSignal[(CanIdNum)can_id]);
        oss << "flushCan can_id:" << std::hex << "0x"<<can_id << " ";
        for (size_t i = 0; i < length; ++i) {
            oss << std::hex << std::uppercase << std::setw(2) << std::setfill('0')
                << static_cast<int>(can_data[i]) << " ";
        }
        oss << std::dec;
		oss << " can_valid:" << can_valid << std::endl;
        std::cout << oss.str() << std::endl;
    }
#endif
	bool onlyWrtieValid = (0 == length);
	//::flushCan
	switch (can_id) 
	{
	case ACU_1: { 
		UPDATE_AND_LENGTH_LOG(ACU_1_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->Checksum_ACU_1 = this->pCanParse->extractValue<BYTE>(can_data, 0, 8); 
		this->pCanShm->LiveCounter_ACU_1 = this->pCanParse->extractValue<BYTE>(can_data, 8, 4); 
		this->pCanShm->CrashInfo = this->pCanParse->extractValue<BYTE>(can_data, 16, 1); 
		this->pCanShm->SysSt_ACU = this->pCanParse->extractValue<BYTE>(can_data, 17, 2); 
		this->pCanShm->SeatbeltWarningCmd_Driver = this->pCanParse->extractValue<BYTE>(can_data, 19, 2); 
		this->pCanShm->SeatbeltWarningCmd_Passenger = this->pCanParse->extractValue<BYTE>(can_data, 21, 2); 
		this->pCanShm->SeatbeltWarningCmd_RL = this->pCanParse->extractValue<BYTE>(can_data, 26, 3); 
		this->pCanShm->SeatbeltWarningCmd_RM = this->pCanParse->extractValue<BYTE>(can_data, 29, 3); 
		this->pCanShm->SeatbeltWarningCmd_RR = this->pCanParse->extractValue<BYTE>(can_data, 32, 3); 
		this->pCanShm->PassengerSeatOccupySt = this->pCanParse->extractValue<BYTE>(can_data, 36, 1); 
		this->pCanShm->SeatOccupySt_RL = this->pCanParse->extractValue<BYTE>(can_data, 37, 1); 
		this->pCanShm->SeatOccupySt_RM = this->pCanParse->extractValue<BYTE>(can_data, 38, 1); 
		this->pCanShm->SeatOccupySt_RR = this->pCanParse->extractValue<BYTE>(can_data, 39, 1); 
		UPDATE_AND_LOG(SeatBeltSt_RL, this->pCanParse->extractValue<BYTE>(can_data, 40, 1),log_info); 
		UPDATE_AND_LOG(SeatBeltSt_RM, this->pCanParse->extractValue<BYTE>(can_data, 41, 1),log_info); 
		UPDATE_AND_LOG(SeatBeltSt_RR, this->pCanParse->extractValue<BYTE>(can_data, 42, 1),log_info); 
		UPDATE_AND_LOG(SeatBeltSt_Passenger, this->pCanParse->extractValue<BYTE>(can_data, 48, 2),log_info); 
	} break;
	case ACU_Diag_Req: { 
		UPDATE_AND_LENGTH_LOG(ACU_Diag_Req_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->ACU_Phy_Req_Data = this->pCanParse->extractValue<BYTE>(can_data, 504, 8); 
	} break;
	case ACU_Diag_Resp: { 
		UPDATE_AND_LENGTH_LOG(ACU_Diag_Resp_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->ACU_Phy_Resp_Data = this->pCanParse->extractValue<BYTE>(can_data, 504, 8); 
	} break;
	case ADC_1: { 
		UPDATE_AND_LENGTH_LOG(ADC_1_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->Checksum_ADC_1 = this->pCanParse->extractValue<BYTE>(can_data, 0, 8); 
		this->pCanShm->LiveCounter_ADC_1 = this->pCanParse->extractValue<BYTE>(can_data, 8, 4); 
		this->pCanShm->ADC_CoolingFlowReq = this->pCanParse->extractValue<BYTE>(can_data, 16, 8); 
		this->pCanShm->ADC_CoolingFlowReqSt = this->pCanParse->extractValue<BYTE>(can_data, 24, 1); 
	} break;
	case ADC_2: { 
		UPDATE_AND_LENGTH_LOG(ADC_2_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->PktType = this->pCanParse->extractValue<BYTE>(can_data, 0, 8); 
		this->pCanShm->RunMode = this->pCanParse->extractValue<BYTE>(can_data, 8, 2); 
		this->pCanShm->Ver = this->pCanParse->extractValue<BYTE>(can_data, 10, 6); 
		this->pCanShm->DmStatus0 = this->pCanParse->extractValue<BYTE>(can_data, 16, 8); 
		this->pCanShm->DmStatus1 = this->pCanParse->extractValue<BYTE>(can_data, 24, 8); 
		this->pCanShm->DmStatus2 = this->pCanParse->extractValue<BYTE>(can_data, 32, 8); 
		this->pCanShm->DmStatus3 = this->pCanParse->extractValue<BYTE>(can_data, 40, 8); 
		this->pCanShm->DmStatus4 = this->pCanParse->extractValue<BYTE>(can_data, 48, 8); 
		this->pCanShm->DmStatus5 = this->pCanParse->extractValue<BYTE>(can_data, 56, 8); 
		this->pCanShm->SubSys3RstReason = this->pCanParse->extractValue<BYTE>(can_data, 64, 8); 
		this->pCanShm->LogicFsmState = this->pCanParse->extractValue<BYTE>(can_data, 72, 8); 
		this->pCanShm->SubSys1HeartStatus = this->pCanParse->extractValue<BYTE>(can_data, 80, 1); 
		this->pCanShm->SubSys2HeartStatus = this->pCanParse->extractValue<BYTE>(can_data, 81, 1); 
		this->pCanShm->VoltEnv = this->pCanParse->extractValue<BYTE>(can_data, 82, 1); 
		this->pCanShm->TempEnv = this->pCanParse->extractValue<BYTE>(can_data, 83, 1); 
		this->pCanShm->DmLogicEnv = this->pCanParse->extractValue<BYTE>(can_data, 84, 1); 
		this->pCanShm->DmPwrCntEnv = this->pCanParse->extractValue<BYTE>(can_data, 85, 1); 
		this->pCanShm->EnvResv = this->pCanParse->extractValue<BYTE>(can_data, 86, 2); 
		this->pCanShm->Volt0Val = this->pCanParse->extractValue<WORD>(can_data, 88, 16); 
		this->pCanShm->Volt1Val = this->pCanParse->extractValue<WORD>(can_data, 104, 16); 
		this->pCanShm->DomainTemp1H = this->pCanParse->extractValue<WORD>(can_data, 120, 16); 
		this->pCanShm->DomainTemp1L = this->pCanParse->extractValue<WORD>(can_data, 136, 16); 
		this->pCanShm->DomainTemp2H = this->pCanParse->extractValue<WORD>(can_data, 152, 16); 
		this->pCanShm->DomainTemp2L = this->pCanParse->extractValue<WORD>(can_data, 168, 16); 
		this->pCanShm->DomainTemp3H = this->pCanParse->extractValue<WORD>(can_data, 184, 16); 
		this->pCanShm->DomainTemp3L = this->pCanParse->extractValue<WORD>(can_data, 200, 16); 
		this->pCanShm->Power0Status = this->pCanParse->extractValue<BYTE>(can_data, 216, 4); 
		this->pCanShm->Power1Status = this->pCanParse->extractValue<BYTE>(can_data, 220, 4); 
		this->pCanShm->IOPowerStatus = this->pCanParse->extractValue<BYTE>(can_data, 224, 4); 
		this->pCanShm->CtrlPowerStatus = this->pCanParse->extractValue<BYTE>(can_data, 228, 4); 
		this->pCanShm->DmAccEnSignal = this->pCanParse->extractValue<BYTE>(can_data, 232, 1); 
		this->pCanShm->DmPwr1EnSignal0 = this->pCanParse->extractValue<BYTE>(can_data, 233, 1); 
		this->pCanShm->DmPwr1EnSignal1 = this->pCanParse->extractValue<BYTE>(can_data, 234, 1); 
		this->pCanShm->DmPwr2EnSignal = this->pCanParse->extractValue<BYTE>(can_data, 235, 1); 
		this->pCanShm->DmEnSignalResv = this->pCanParse->extractValue<BYTE>(can_data, 236, 4); 
		this->pCanShm->DmPwr1FaultSignal0 = this->pCanParse->extractValue<BYTE>(can_data, 240, 1); 
		this->pCanShm->DmPwr1FaultSignal1 = this->pCanParse->extractValue<BYTE>(can_data, 241, 1); 
		this->pCanShm->DmPmu1FaultSignal0 = this->pCanParse->extractValue<BYTE>(can_data, 242, 1); 
		this->pCanShm->DmPmu1FaultSignal1 = this->pCanParse->extractValue<BYTE>(can_data, 243, 1); 
		this->pCanShm->DmPmu2FaultSignal0 = this->pCanParse->extractValue<BYTE>(can_data, 244, 1); 
		this->pCanShm->DmPmu2FaultSignal1 = this->pCanParse->extractValue<BYTE>(can_data, 245, 1); 
		this->pCanShm->DmFaultSignalResv = this->pCanParse->extractValue<BYTE>(can_data, 246, 2); 
		this->pCanShm->DmPwr1AdcState0 = this->pCanParse->extractValue<BYTE>(can_data, 248, 1); 
		this->pCanShm->DmPwr1AdcState1 = this->pCanParse->extractValue<BYTE>(can_data, 249, 1); 
		this->pCanShm->DmPwr2AdcState0 = this->pCanParse->extractValue<BYTE>(can_data, 250, 1); 
		this->pCanShm->DmPwr2AdcState1 = this->pCanParse->extractValue<BYTE>(can_data, 251, 1); 
		this->pCanShm->Pmu1VoltAdcState0 = this->pCanParse->extractValue<BYTE>(can_data, 252, 1); 
		this->pCanShm->Pmu1VoltAdcState1 = this->pCanParse->extractValue<BYTE>(can_data, 253, 1); 
		this->pCanShm->Pmu2VoltAdcState0 = this->pCanParse->extractValue<BYTE>(can_data, 254, 1); 
		this->pCanShm->Pmu2VoltAdcState1 = this->pCanParse->extractValue<BYTE>(can_data, 255, 1); 
		this->pCanShm->LSubSysPwrOnReason = this->pCanParse->extractValue<BYTE>(can_data, 256, 3); 
		this->pCanShm->LNmState = this->pCanParse->extractValue<BYTE>(can_data, 259, 1); 
		this->pCanShm->LRecoveryState = this->pCanParse->extractValue<BYTE>(can_data, 260, 1); 
		this->pCanShm->LLogicSlpState = this->pCanParse->extractValue<BYTE>(can_data, 261, 1); 
		this->pCanShm->LPwrOnMonEnable = this->pCanParse->extractValue<BYTE>(can_data, 262, 1); 
		this->pCanShm->LRsvBit = this->pCanParse->extractValue<BYTE>(can_data, 263, 1); 
		this->pCanShm->LSysMonitorState = this->pCanParse->extractValue<BYTE>(can_data, 264, 4); 
		this->pCanShm->Lreserved = this->pCanParse->extractValue<BYTE>(can_data, 268, 4); 
		this->pCanShm->LPwrOnTimeOutCnt = this->pCanParse->extractValue<BYTE>(can_data, 272, 4); 
		this->pCanShm->LWakeUpTimeoutCnt = this->pCanParse->extractValue<BYTE>(can_data, 276, 4); 
		this->pCanShm->LSleepTimeoutCnt = this->pCanParse->extractValue<BYTE>(can_data, 280, 4); 
		this->pCanShm->LSleepSubSys2_TOC = this->pCanParse->extractValue<BYTE>(can_data, 284, 4); 
		this->pCanShm->LPowerOnCnt = this->pCanParse->extractValue<BYTE>(can_data, 288, 4); 
		this->pCanShm->LWakeUpCnt = this->pCanParse->extractValue<BYTE>(can_data, 292, 4); 
		this->pCanShm->LSleepCnt = this->pCanParse->extractValue<BYTE>(can_data, 296, 4); 
		this->pCanShm->LSubSys2SleepCnt = this->pCanParse->extractValue<BYTE>(can_data, 300, 4); 
		this->pCanShm->LPowerOnAbortCnt = this->pCanParse->extractValue<BYTE>(can_data, 304, 4); 
		this->pCanShm->LWakeUpAbortCnt = this->pCanParse->extractValue<BYTE>(can_data, 308, 4); 
		this->pCanShm->LSleepAbortCnt = this->pCanParse->extractValue<BYTE>(can_data, 312, 4); 
		this->pCanShm->LSys2SleepAbortCnt = this->pCanParse->extractValue<BYTE>(can_data, 316, 4); 
		this->pCanShm->LpmReservedByte = this->pCanParse->extractValue<WORD>(can_data, 320, 16); 
		this->pCanShm->SmHssState = this->pCanParse->extractValue<BYTE>(can_data, 336, 8); 
		this->pCanShm->SmArbitOper = this->pCanParse->extractValue<BYTE>(can_data, 344, 6); 
		this->pCanShm->SmArbitRes = this->pCanParse->extractValue<BYTE>(can_data, 350, 2); 
		this->pCanShm->SmAutoPowerOnSoc = this->pCanParse->extractValue<BYTE>(can_data, 352, 1); 
		this->pCanShm->SmFmEnableA = this->pCanParse->extractValue<BYTE>(can_data, 353, 1); 
		this->pCanShm->SmSwitchLoaderEnb = this->pCanParse->extractValue<BYTE>(can_data, 354, 1); 
		this->pCanShm->SmEnableSwtchSt = this->pCanParse->extractValue<BYTE>(can_data, 355, 1); 
		this->pCanShm->SmfwUpg = this->pCanParse->extractValue<BYTE>(can_data, 356, 1); 
		this->pCanShm->SmUpgradeFlag = this->pCanParse->extractValue<BYTE>(can_data, 357, 1); 
		this->pCanShm->SmOfflineMode = this->pCanParse->extractValue<BYTE>(can_data, 358, 1); 
		this->pCanShm->SmCommCtlMode = this->pCanParse->extractValue<BYTE>(can_data, 359, 1); 
		this->pCanShm->SmRsvBits = this->pCanParse->extractValue<BYTE>(can_data, 360, 6); 
		this->pCanShm->SmProdlineMode = this->pCanParse->extractValue<BYTE>(can_data, 366, 1); 
		this->pCanShm->SmFbdSocPwrOn = this->pCanParse->extractValue<BYTE>(can_data, 367, 1); 
		this->pCanShm->SmOpType = this->pCanParse->extractValue<BYTE>(can_data, 368, 6); 
		this->pCanShm->SmRsvBit = this->pCanParse->extractValue<BYTE>(can_data, 374, 1); 
		this->pCanShm->SmFmEnableB = this->pCanParse->extractValue<BYTE>(can_data, 375, 1); 
		this->pCanShm->SmOpReason = this->pCanParse->extractValue<BYTE>(can_data, 376, 8); 
		this->pCanShm->SmOpResult = this->pCanParse->extractValue<BYTE>(can_data, 384, 3); 
		this->pCanShm->SmHbeatRxState = this->pCanParse->extractValue<BYTE>(can_data, 387, 1); 
		this->pCanShm->SmPsmDisableBit = this->pCanParse->extractValue<BYTE>(can_data, 388, 4); 
		this->pCanShm->SmHeartBeatContent = this->pCanParse->extractValue<BYTE>(can_data, 392, 4); 
		this->pCanShm->SmHeartbeatSocMap = this->pCanParse->extractValue<BYTE>(can_data, 396, 4); 
		this->pCanShm->TIME_MONTH = this->pCanParse->extractValue<BYTE>(can_data, 400, 4); 
		this->pCanShm->TIME_YEAR = this->pCanParse->extractValue<WORD>(can_data, 404, 12); 
		this->pCanShm->TIME_DAY = this->pCanParse->extractValue<BYTE>(can_data, 416, 8); 
		this->pCanShm->TIME_Hour = this->pCanParse->extractValue<BYTE>(can_data, 424, 8); 
		this->pCanShm->TIME_Minute = this->pCanParse->extractValue<BYTE>(can_data, 432, 8); 
		this->pCanShm->TIME_Second = this->pCanParse->extractValue<BYTE>(can_data, 440, 8); 
		this->pCanShm->StartUpCnt = this->pCanParse->extractValue<BYTE>(can_data, 448, 8); 
		this->pCanShm->SsStatus0 = this->pCanParse->extractValue<BYTE>(can_data, 456, 8); 
		this->pCanShm->SsStatus1 = this->pCanParse->extractValue<BYTE>(can_data, 464, 8); 
		this->pCanShm->SsStatus2 = this->pCanParse->extractValue<BYTE>(can_data, 472, 8); 
		this->pCanShm->SsStatus3 = this->pCanParse->extractValue<BYTE>(can_data, 480, 8); 
		this->pCanShm->SsStatus4 = this->pCanParse->extractValue<BYTE>(can_data, 488, 8); 
		this->pCanShm->SsStatus5 = this->pCanParse->extractValue<BYTE>(can_data, 496, 8); 
		this->pCanShm->SsStatus6 = this->pCanParse->extractValue<BYTE>(can_data, 504, 8); 
	} break;
	case ADC_3: { 
		UPDATE_AND_LENGTH_LOG(ADC_3_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->AlarmPktType = this->pCanParse->extractValue<BYTE>(can_data, 0, 8); 
		this->pCanShm->AlarmPktCount = this->pCanParse->extractValue<BYTE>(can_data, 8, 8); 
		this->pCanShm->AlarmNum = this->pCanParse->extractValue<BYTE>(can_data, 16, 8); 
		this->pCanShm->AlarmFaultId0 = this->pCanParse->extractValue<WORD>(can_data, 24, 16); 
		this->pCanShm->AlarmKeyPara0 = this->pCanParse->extractValue<WORD>(can_data, 40, 16); 
		this->pCanShm->AlarmFaultId1 = this->pCanParse->extractValue<WORD>(can_data, 56, 16); 
		this->pCanShm->AlarmKeyPara1 = this->pCanParse->extractValue<WORD>(can_data, 72, 16); 
		this->pCanShm->AlarmFaultId2 = this->pCanParse->extractValue<WORD>(can_data, 88, 16); 
		this->pCanShm->AlarmKeyPara2 = this->pCanParse->extractValue<WORD>(can_data, 104, 16); 
		this->pCanShm->AlarmFaultId3 = this->pCanParse->extractValue<WORD>(can_data, 120, 16); 
		this->pCanShm->AlarmKeyPara3 = this->pCanParse->extractValue<WORD>(can_data, 136, 16); 
		this->pCanShm->AlarmFaultId4 = this->pCanParse->extractValue<WORD>(can_data, 152, 16); 
		this->pCanShm->AlarmKeyPara4 = this->pCanParse->extractValue<WORD>(can_data, 168, 16); 
		this->pCanShm->AlarmFaultId5 = this->pCanParse->extractValue<WORD>(can_data, 184, 16); 
		this->pCanShm->AlarmKeyPara5 = this->pCanParse->extractValue<WORD>(can_data, 200, 16); 
		this->pCanShm->AlarmFaultId6 = this->pCanParse->extractValue<WORD>(can_data, 216, 16); 
		this->pCanShm->AlarmKeyPara6 = this->pCanParse->extractValue<WORD>(can_data, 232, 16); 
		this->pCanShm->AlarmFaultId7 = this->pCanParse->extractValue<WORD>(can_data, 248, 16); 
		this->pCanShm->AlarmKeyPara7 = this->pCanParse->extractValue<WORD>(can_data, 264, 16); 
		this->pCanShm->AlarmFaultId8 = this->pCanParse->extractValue<WORD>(can_data, 280, 16); 
		this->pCanShm->AlarmKeyPara8 = this->pCanParse->extractValue<WORD>(can_data, 296, 16); 
		this->pCanShm->AlarmFaultId9 = this->pCanParse->extractValue<WORD>(can_data, 312, 16); 
		this->pCanShm->AlarmKeyPara9 = this->pCanParse->extractValue<WORD>(can_data, 328, 16); 
		this->pCanShm->AlarmFaultId10 = this->pCanParse->extractValue<WORD>(can_data, 344, 16); 
		this->pCanShm->AlarmKeyPara10 = this->pCanParse->extractValue<WORD>(can_data, 360, 16); 
		this->pCanShm->AlarmFaultId11 = this->pCanParse->extractValue<WORD>(can_data, 376, 16); 
		this->pCanShm->AlarmKeyPara11 = this->pCanParse->extractValue<WORD>(can_data, 392, 16); 
		this->pCanShm->AlarmFaultId12 = this->pCanParse->extractValue<WORD>(can_data, 408, 16); 
		this->pCanShm->AlarmKeyPara12 = this->pCanParse->extractValue<WORD>(can_data, 424, 16); 
		this->pCanShm->AlarmFaultId13 = this->pCanParse->extractValue<WORD>(can_data, 440, 16); 
		this->pCanShm->AlarmKeyPara13 = this->pCanParse->extractValue<WORD>(can_data, 456, 16); 
		this->pCanShm->AlarmFaultId14 = this->pCanParse->extractValue<WORD>(can_data, 472, 16); 
		this->pCanShm->AlarmKeyPara14 = this->pCanParse->extractValue<WORD>(can_data, 488, 16); 
		this->pCanShm->AlarmRsv = this->pCanParse->extractValue<BYTE>(can_data, 504, 8); 
	} break;
	case ADC_4: { 
		UPDATE_AND_LENGTH_LOG(ADC_4_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->EventType = this->pCanParse->extractValue<BYTE>(can_data, 0, 8); 
		this->pCanShm->EventSubModule = this->pCanParse->extractValue<BYTE>(can_data, 8, 8); 
		this->pCanShm->EventInfo0 = this->pCanParse->extractValue<BYTE>(can_data, 16, 8); 
		this->pCanShm->EventInfo1 = this->pCanParse->extractValue<BYTE>(can_data, 24, 8); 
		this->pCanShm->EventInfo2 = this->pCanParse->extractValue<BYTE>(can_data, 32, 8); 
		this->pCanShm->EventInfo3 = this->pCanParse->extractValue<BYTE>(can_data, 40, 8); 
		this->pCanShm->EventInfo4 = this->pCanParse->extractValue<BYTE>(can_data, 48, 8); 
		this->pCanShm->EventInfo5 = this->pCanParse->extractValue<BYTE>(can_data, 56, 8); 
		this->pCanShm->EventInfo6 = this->pCanParse->extractValue<BYTE>(can_data, 64, 8); 
		this->pCanShm->EventInfo7 = this->pCanParse->extractValue<BYTE>(can_data, 72, 8); 
		this->pCanShm->EventInfo8 = this->pCanParse->extractValue<BYTE>(can_data, 80, 8); 
		this->pCanShm->EventInfo9 = this->pCanParse->extractValue<BYTE>(can_data, 88, 8); 
		this->pCanShm->EventInfo10 = this->pCanParse->extractValue<BYTE>(can_data, 96, 8); 
		this->pCanShm->EventInfo11 = this->pCanParse->extractValue<BYTE>(can_data, 104, 8); 
		this->pCanShm->EventInfo12 = this->pCanParse->extractValue<BYTE>(can_data, 112, 8); 
		this->pCanShm->EventInfo13 = this->pCanParse->extractValue<BYTE>(can_data, 120, 8); 
		this->pCanShm->EventInfo14 = this->pCanParse->extractValue<BYTE>(can_data, 128, 8); 
		this->pCanShm->EventInfo15 = this->pCanParse->extractValue<BYTE>(can_data, 136, 8); 
		this->pCanShm->EventInfo16 = this->pCanParse->extractValue<BYTE>(can_data, 144, 8); 
		this->pCanShm->EventInfo17 = this->pCanParse->extractValue<BYTE>(can_data, 152, 8); 
		this->pCanShm->EventInfo18 = this->pCanParse->extractValue<BYTE>(can_data, 160, 8); 
		this->pCanShm->EventInfo19 = this->pCanParse->extractValue<BYTE>(can_data, 168, 8); 
		this->pCanShm->EventInfo20 = this->pCanParse->extractValue<BYTE>(can_data, 176, 8); 
		this->pCanShm->EventInfo21 = this->pCanParse->extractValue<BYTE>(can_data, 184, 8); 
		this->pCanShm->EventInfo22 = this->pCanParse->extractValue<BYTE>(can_data, 192, 8); 
		this->pCanShm->EventInfo23 = this->pCanParse->extractValue<BYTE>(can_data, 200, 8); 
		this->pCanShm->EventInfo24 = this->pCanParse->extractValue<BYTE>(can_data, 208, 8); 
		this->pCanShm->EventInfo25 = this->pCanParse->extractValue<BYTE>(can_data, 216, 8); 
		this->pCanShm->EventInfo26 = this->pCanParse->extractValue<BYTE>(can_data, 224, 8); 
		this->pCanShm->EventInfo27 = this->pCanParse->extractValue<BYTE>(can_data, 232, 8); 
		this->pCanShm->EventInfo28 = this->pCanParse->extractValue<BYTE>(can_data, 240, 8); 
		this->pCanShm->EventInfo29 = this->pCanParse->extractValue<BYTE>(can_data, 248, 8); 
		this->pCanShm->EventInfo30 = this->pCanParse->extractValue<BYTE>(can_data, 256, 8); 
		this->pCanShm->EventInfo31 = this->pCanParse->extractValue<BYTE>(can_data, 264, 8); 
		this->pCanShm->EventInfo32 = this->pCanParse->extractValue<BYTE>(can_data, 272, 8); 
		this->pCanShm->EventInfo33 = this->pCanParse->extractValue<BYTE>(can_data, 280, 8); 
		this->pCanShm->EventInfo34 = this->pCanParse->extractValue<BYTE>(can_data, 288, 8); 
		this->pCanShm->EventInfo35 = this->pCanParse->extractValue<BYTE>(can_data, 296, 8); 
		this->pCanShm->EventInfo36 = this->pCanParse->extractValue<BYTE>(can_data, 304, 8); 
		this->pCanShm->EventInfo37 = this->pCanParse->extractValue<BYTE>(can_data, 312, 8); 
		this->pCanShm->EventInfo38 = this->pCanParse->extractValue<BYTE>(can_data, 320, 8); 
		this->pCanShm->EventInfo39 = this->pCanParse->extractValue<BYTE>(can_data, 328, 8); 
		this->pCanShm->EventInfo40 = this->pCanParse->extractValue<BYTE>(can_data, 336, 8); 
		this->pCanShm->EventInfo41 = this->pCanParse->extractValue<BYTE>(can_data, 344, 8); 
		this->pCanShm->EventInfo42 = this->pCanParse->extractValue<BYTE>(can_data, 352, 8); 
		this->pCanShm->EventInfo43 = this->pCanParse->extractValue<BYTE>(can_data, 360, 8); 
		this->pCanShm->EventInfo44 = this->pCanParse->extractValue<BYTE>(can_data, 368, 8); 
		this->pCanShm->EventInfo45 = this->pCanParse->extractValue<BYTE>(can_data, 376, 8); 
		this->pCanShm->EventInfo46 = this->pCanParse->extractValue<BYTE>(can_data, 384, 8); 
		this->pCanShm->EventInfo47 = this->pCanParse->extractValue<BYTE>(can_data, 392, 8); 
		this->pCanShm->EventInfo48 = this->pCanParse->extractValue<BYTE>(can_data, 400, 8); 
		this->pCanShm->EventInfo49 = this->pCanParse->extractValue<BYTE>(can_data, 408, 8); 
		this->pCanShm->EventInfo50 = this->pCanParse->extractValue<BYTE>(can_data, 416, 8); 
		this->pCanShm->EventInfo51 = this->pCanParse->extractValue<BYTE>(can_data, 424, 8); 
		this->pCanShm->EventInfo52 = this->pCanParse->extractValue<BYTE>(can_data, 432, 8); 
		this->pCanShm->EventInfo53 = this->pCanParse->extractValue<BYTE>(can_data, 440, 8); 
		this->pCanShm->EventInfo54 = this->pCanParse->extractValue<BYTE>(can_data, 448, 8); 
		this->pCanShm->EventInfo55 = this->pCanParse->extractValue<BYTE>(can_data, 456, 8); 
		this->pCanShm->EventInfo56 = this->pCanParse->extractValue<BYTE>(can_data, 464, 8); 
		this->pCanShm->EventInfo57 = this->pCanParse->extractValue<BYTE>(can_data, 472, 8); 
		this->pCanShm->EventInfo58 = this->pCanParse->extractValue<BYTE>(can_data, 480, 8); 
		this->pCanShm->EventInfo59 = this->pCanParse->extractValue<BYTE>(can_data, 488, 8); 
		this->pCanShm->EventInfo60 = this->pCanParse->extractValue<BYTE>(can_data, 496, 8); 
		this->pCanShm->EventInfo61 = this->pCanParse->extractValue<BYTE>(can_data, 504, 8); 
	} break;
	case ADC_Diag_Req: { 
		UPDATE_AND_LENGTH_LOG(ADC_Diag_Req_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->ADC_Phy_Req_Data = this->pCanParse->extractValue<BYTE>(can_data, 504, 8); 
	} break;
	case ADC_Diag_Resp: { 
		UPDATE_AND_LENGTH_LOG(ADC_Diag_Resp_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->ADC_Phy_Resp_Data = this->pCanParse->extractValue<BYTE>(can_data, 504, 8); 
	} break;
	case ADC_indentify: { 
		UPDATE_AND_LENGTH_LOG(ADC_indentify_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->MessageType_ADC_GW = this->pCanParse->extractValue<BYTE>(can_data, 0, 3); 
		this->pCanShm->IdentifyReq_ADC_GW = this->pCanParse->extractValue<BYTE>(can_data, 3, 1); 
		this->pCanShm->Key_ADC_GW = this->pCanParse->extractValue<LLWORD>(can_data, 8, 64); 
	} break;
	case AMP_Diag_Req: { 
		UPDATE_AND_LENGTH_LOG(AMP_Diag_Req_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->AMP_Phy_Req_Data = this->pCanParse->extractValue<BYTE>(can_data, 504, 8); 
	} break;
	case AMP_Diag_Resp: { 
		UPDATE_AND_LENGTH_LOG(AMP_Diag_Resp_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->AMP_Phy_Resp_Data = this->pCanParse->extractValue<BYTE>(can_data, 504, 8); 
	} break;
	case APA_1: { 
		UPDATE_AND_LENGTH_LOG(APA_1_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->Checksum_APA_1 = this->pCanParse->extractValue<BYTE>(can_data, 0, 8); 
		this->pCanShm->LiveCounter_APA_1 = this->pCanParse->extractValue<BYTE>(can_data, 8, 4); 
		this->pCanShm->StopDistance = this->pCanParse->extractValue<WORD>(can_data, 16, 12); 
		this->pCanShm->APA_RCP_EPASt = this->pCanParse->extractValue<BYTE>(can_data, 28, 4); 
		this->pCanShm->SpeedLimitation = this->pCanParse->extractValue<BYTE>(can_data, 32, 6); 
		this->pCanShm->APABrakeModeSt = this->pCanParse->extractValue<BYTE>(can_data, 40, 3); 
		this->pCanShm->FailureBrakeMode = this->pCanParse->extractValue<BYTE>(can_data, 43, 2); 
		this->pCanShm->TargetGearRequest_PSC = this->pCanParse->extractValue<BYTE>(can_data, 45, 3); 
		this->pCanShm->SteeringWAngleReq_APA = this->pCanParse->extractValue<WORD>(can_data, 48, 13); 
		this->pCanShm->SteeringWAngleSignReq_APA = this->pCanParse->extractValue<BYTE>(can_data, 61, 1); 
		this->pCanShm->EPSControlRequest = this->pCanParse->extractValue<BYTE>(can_data, 62, 2); 
		this->pCanShm->BrakeFunctionMode = this->pCanParse->extractValue<BYTE>(can_data, 64, 4); 
		this->pCanShm->APA_FunctionIndication = this->pCanParse->extractValue<BYTE>(can_data, 68, 4); 
		this->pCanShm->APA_Parkingspace_Type_Current = this->pCanParse->extractValue<BYTE>(can_data, 72, 2); 
		this->pCanShm->APA_Parkingspace_Type_Last = this->pCanParse->extractValue<BYTE>(can_data, 74, 2); 
	} break;
	case APA_2: { 
		UPDATE_AND_LENGTH_LOG(APA_2_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->Checksum_APA_2 = this->pCanParse->extractValue<BYTE>(can_data, 0, 8); 
		this->pCanShm->LiveCounter_APA_2 = this->pCanParse->extractValue<BYTE>(can_data, 8, 4); 
		this->pCanShm->APA_Quit_Indication = this->pCanParse->extractValue<BYTE>(can_data, 16, 5); 
		this->pCanShm->APA_Recover_INT_Indication = this->pCanParse->extractValue<BYTE>(can_data, 21, 3); 
		this->pCanShm->APA_ButtonSt = this->pCanParse->extractValue<BYTE>(can_data, 24, 1); 
		this->pCanShm->APA_Parkslot_State = this->pCanParse->extractValue<BYTE>(can_data, 28, 2); 
		this->pCanShm->RearMirrorFoldReq = this->pCanParse->extractValue<BYTE>(can_data, 30, 2); 
		this->pCanShm->APA_Process_bar = this->pCanParse->extractValue<BYTE>(can_data, 32, 7); 
		this->pCanShm->SysTextinfo_APA = this->pCanParse->extractValue<BYTE>(can_data, 40, 7); 
		this->pCanShm->APA_SelectedSide = this->pCanParse->extractValue<BYTE>(can_data, 48, 4); 
		this->pCanShm->LightHornReq = this->pCanParse->extractValue<BYTE>(can_data, 60, 2); 
	} break;
	case APC_1: { 
		UPDATE_AND_LENGTH_LOG(APC_1_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->Checksum_APC_1 = this->pCanParse->extractValue<BYTE>(can_data, 0, 8); 
		this->pCanShm->LiveCounter_APC_1 = this->pCanParse->extractValue<BYTE>(can_data, 8, 4); 
		this->pCanShm->SteeringWheelAngleReq_LateralControl = this->pCanParse->extractValue<WORD>(can_data, 16, 15); 
		this->pCanShm->SteeringWheelAngleReqSign_LateralControl = this->pCanParse->extractValue<BYTE>(can_data, 31, 1); 
		this->pCanShm->MaxTorqueReq_LateralControl = this->pCanParse->extractValue<WORD>(can_data, 32, 10); 
		this->pCanShm->MaxTorqueReqSign_LateralControl = this->pCanParse->extractValue<BYTE>(can_data, 42, 1); 
		this->pCanShm->SteeringWheelAngleReqSt_LateralControl = this->pCanParse->extractValue<BYTE>(can_data, 43, 1); 
		this->pCanShm->MinTorqueReq_LateralControl = this->pCanParse->extractValue<WORD>(can_data, 48, 10); 
		this->pCanShm->MinTorqueReqSign_LateralControl = this->pCanParse->extractValue<BYTE>(can_data, 58, 1); 
	} break;
	case APC_2: { 
		UPDATE_AND_LENGTH_LOG(APC_2_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->Checksum_APC_2 = this->pCanParse->extractValue<BYTE>(can_data, 0, 8); 
		this->pCanShm->LiveCounter_APC_2 = this->pCanParse->extractValue<BYTE>(can_data, 8, 4); 
		this->pCanShm->DecelerationRequest = this->pCanParse->extractValue<WORD>(can_data, 16, 10); 
		this->pCanShm->DecelerationRequestSt = this->pCanParse->extractValue<BYTE>(can_data, 26, 2); 
		this->pCanShm->WorkingSt_AEB = this->pCanParse->extractValue<BYTE>(can_data, 28, 2); 
		this->pCanShm->ErrorSt_AEB = this->pCanParse->extractValue<BYTE>(can_data, 30, 1); 
		this->pCanShm->ErrorSt_ACC = this->pCanParse->extractValue<BYTE>(can_data, 31, 1); 
		this->pCanShm->TorqueRequest_ACC = this->pCanParse->extractValue<WORD>(can_data, 32, 12); 
		this->pCanShm->TorqueRequestSt_ACC = this->pCanParse->extractValue<BYTE>(can_data, 44, 1); 
		this->pCanShm->WorkingSt_ACC = this->pCanParse->extractValue<BYTE>(can_data, 45, 3); 
		this->pCanShm->StandstillRequest_ACC = this->pCanParse->extractValue<BYTE>(can_data, 48, 1); 
		this->pCanShm->ABPReq = this->pCanParse->extractValue<BYTE>(can_data, 49, 1); 
		this->pCanShm->AWBReq = this->pCanParse->extractValue<BYTE>(can_data, 50, 1); 
		this->pCanShm->AWBlevel = this->pCanParse->extractValue<BYTE>(can_data, 51, 3); 
		this->pCanShm->ABAReq = this->pCanParse->extractValue<BYTE>(can_data, 54, 1); 
		this->pCanShm->ACCFunctionLimitSt = this->pCanParse->extractValue<BYTE>(can_data, 55, 1); 
		this->pCanShm->ABAlevel = this->pCanParse->extractValue<BYTE>(can_data, 56, 3); 
		this->pCanShm->Mode_AEB = this->pCanParse->extractValue<BYTE>(can_data, 59, 3); 
		this->pCanShm->WorkingSt_FCW = this->pCanParse->extractValue<BYTE>(can_data, 62, 2); 
		this->pCanShm->ErrorSt_FCW = this->pCanParse->extractValue<BYTE>(can_data, 64, 1); 
		this->pCanShm->WarningCmd_FCW = this->pCanParse->extractValue<BYTE>(can_data, 65, 2); 
		this->pCanShm->SensitivityInd_FCW = this->pCanParse->extractValue<BYTE>(can_data, 67, 2); 
		this->pCanShm->Intervention_LDP = this->pCanParse->extractValue<BYTE>(can_data, 72, 2); 
		this->pCanShm->WorkingSt_LDP = this->pCanParse->extractValue<BYTE>(can_data, 74, 2); 
		this->pCanShm->ErrorSt_LDP = this->pCanParse->extractValue<BYTE>(can_data, 76, 1); 
		this->pCanShm->TakeOverTip_LCK = this->pCanParse->extractValue<BYTE>(can_data, 77, 1); 
		this->pCanShm->HandsOffTip_LatCtrl = this->pCanParse->extractValue<BYTE>(can_data, 78, 2); 
		this->pCanShm->Mode_ELK_Intervention = this->pCanParse->extractValue<BYTE>(can_data, 80, 2); 
		this->pCanShm->WorkingSt_ELK = this->pCanParse->extractValue<BYTE>(can_data, 83, 3); 
		this->pCanShm->ErrorSt_ELK = this->pCanParse->extractValue<BYTE>(can_data, 86, 1); 
		this->pCanShm->Intervention_ELK = this->pCanParse->extractValue<BYTE>(can_data, 88, 2); 
		this->pCanShm->WarningCmd_Line = this->pCanParse->extractValue<BYTE>(can_data, 90, 3); 
		this->pCanShm->ErrorSt_SACC = this->pCanParse->extractValue<BYTE>(can_data, 93, 1); 
		this->pCanShm->WorkingSt_SACC = this->pCanParse->extractValue<BYTE>(can_data, 96, 3); 
		this->pCanShm->ACCTargetAcceleration = this->pCanParse->extractValue<BYTE>(can_data, 104, 8); 
		this->pCanShm->TargetA_UpLimit = this->pCanParse->extractValue<BYTE>(can_data, 112, 7); 
		this->pCanShm->TargetA_UpLimitReq = this->pCanParse->extractValue<BYTE>(can_data, 119, 1); 
		this->pCanShm->TargetA_DownLimit = this->pCanParse->extractValue<BYTE>(can_data, 120, 7); 
		this->pCanShm->TargetAGradient_MaxLimit = this->pCanParse->extractValue<BYTE>(can_data, 128, 7); 
		this->pCanShm->TargetAGradient_MinLimit = this->pCanParse->extractValue<BYTE>(can_data, 136, 7); 
		this->pCanShm->ShutdownMode = this->pCanParse->extractValue<BYTE>(can_data, 144, 2); 
		this->pCanShm->ACCMode_ESP = this->pCanParse->extractValue<BYTE>(can_data, 146, 3); 
		this->pCanShm->BrakePreferReq = this->pCanParse->extractValue<BYTE>(can_data, 149, 1); 
		this->pCanShm->DriveAwayReq = this->pCanParse->extractValue<BYTE>(can_data, 151, 1); 
		this->pCanShm->DecToStopReq = this->pCanParse->extractValue<BYTE>(can_data, 152, 1); 
		this->pCanShm->ACCMode_IC = this->pCanParse->extractValue<BYTE>(can_data, 153, 3); 
		this->pCanShm->WorkingSt_SGW = this->pCanParse->extractValue<BYTE>(can_data, 156, 2); 
		this->pCanShm->WarningCmd_SGW_Car = this->pCanParse->extractValue<BYTE>(can_data, 158, 1); 
		this->pCanShm->WarningCmd_SGW_Trafficlights = this->pCanParse->extractValue<BYTE>(can_data, 159, 1); 
	} break;
	case APC_3: { 
		UPDATE_AND_LENGTH_LOG(APC_3_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->Le_Line_latDistanceZero = this->pCanParse->extractValue<WORD>(can_data, 16, 12); 
		this->pCanShm->Le_Line_latDistanceFirst = this->pCanParse->extractValue<WORD>(can_data, 28, 13); 
		this->pCanShm->Le_Line_latDistanceSecond = this->pCanParse->extractValue<WORD>(can_data, 41, 13); 
		this->pCanShm->Le_Line_latDistanceThird = this->pCanParse->extractValue<WORD>(can_data, 54, 12); 
		this->pCanShm->Le_Line_longDistanceToend = this->pCanParse->extractValue<WORD>(can_data, 66, 13); 
		this->pCanShm->NeLe_Line_latDistanceZero = this->pCanParse->extractValue<WORD>(can_data, 80, 12); 
		this->pCanShm->NeLe_Line_latDistanceFirst = this->pCanParse->extractValue<WORD>(can_data, 92, 13); 
		this->pCanShm->NeLe_Line_latDistanceSecond = this->pCanParse->extractValue<WORD>(can_data, 105, 13); 
		this->pCanShm->NeLe_Line_latDistanceThird = this->pCanParse->extractValue<WORD>(can_data, 118, 12); 
		this->pCanShm->NeLe_Line_longDistanceToend = this->pCanParse->extractValue<WORD>(can_data, 130, 13); 
		this->pCanShm->Ri_Line_latDistanceZero = this->pCanParse->extractValue<WORD>(can_data, 144, 12); 
		this->pCanShm->Ri_Line_latDistanceFirst = this->pCanParse->extractValue<WORD>(can_data, 156, 13); 
		this->pCanShm->Ri_Line_latDistanceSecond = this->pCanParse->extractValue<WORD>(can_data, 169, 13); 
		this->pCanShm->Ri_Line_latDistanceThird = this->pCanParse->extractValue<WORD>(can_data, 182, 12); 
		this->pCanShm->Ri_Line_longDistanceToend = this->pCanParse->extractValue<WORD>(can_data, 194, 13); 
		this->pCanShm->NeRi_Line_latDistanceZero = this->pCanParse->extractValue<WORD>(can_data, 208, 12); 
		this->pCanShm->NeRi_Line_latDistanceFirst = this->pCanParse->extractValue<WORD>(can_data, 220, 13); 
		this->pCanShm->NeRi_Line_latDistanceSecond = this->pCanParse->extractValue<WORD>(can_data, 233, 13); 
		this->pCanShm->NeRi_Line_latDistanceThird = this->pCanParse->extractValue<WORD>(can_data, 246, 12); 
		this->pCanShm->NeRi_Line_longDistanceToend = this->pCanParse->extractValue<WORD>(can_data, 258, 13); 
		this->pCanShm->Le_Line_LaneStartPoint_x = this->pCanParse->extractValue<WORD>(can_data, 272, 13); 
		this->pCanShm->NeLe_Line_LaneStartPoint_x = this->pCanParse->extractValue<WORD>(can_data, 285, 13); 
		this->pCanShm->Ri_Line_LaneStartPoint_x = this->pCanParse->extractValue<WORD>(can_data, 298, 13); 
		this->pCanShm->NeRi_Line_LaneStartPoint_x = this->pCanParse->extractValue<WORD>(can_data, 311, 13); 
		this->pCanShm->Le_Line_Type = this->pCanParse->extractValue<BYTE>(can_data, 324, 2); 
		this->pCanShm->Ri_Line_Type = this->pCanParse->extractValue<BYTE>(can_data, 326, 2); 
		this->pCanShm->NeLe_Line_Type = this->pCanParse->extractValue<BYTE>(can_data, 328, 2); 
		this->pCanShm->NeRi_Line_Type = this->pCanParse->extractValue<BYTE>(can_data, 330, 2); 
	} break;
	case APC_4: { 
		UPDATE_AND_LENGTH_LOG(APC_4_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->LimitedVehicleSpeed_ISA = this->pCanParse->extractValue<BYTE>(can_data, 16, 8); 
		this->pCanShm->WorkingSt_ISA = this->pCanParse->extractValue<BYTE>(can_data, 24, 2); 
		this->pCanShm->WarningCmd_ISA = this->pCanParse->extractValue<BYTE>(can_data, 26, 2); 
		this->pCanShm->ErrorSt_ISA = this->pCanParse->extractValue<BYTE>(can_data, 28, 1); 
		this->pCanShm->SysTextinfo_IFC = this->pCanParse->extractValue<BYTE>(can_data, 29, 3); 
		this->pCanShm->ErrorSt_IHC = this->pCanParse->extractValue<BYTE>(can_data, 38, 1); 
		this->pCanShm->HighbeamReq_IHC = this->pCanParse->extractValue<BYTE>(can_data, 39, 1); 
		this->pCanShm->Speed_limitation_board_type = this->pCanParse->extractValue<BYTE>(can_data, 40, 2); 
		this->pCanShm->MPCBliSts = this->pCanParse->extractValue<BYTE>(can_data, 42, 1); 
		this->pCanShm->SysTextinfo_MPC = this->pCanParse->extractValue<BYTE>(can_data, 43, 3); 
	} break;
	case APC_6: { 
		UPDATE_AND_LENGTH_LOG(APC_6_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->Checksum_APC_6 = this->pCanParse->extractValue<BYTE>(can_data, 0, 8); 
		this->pCanShm->LiveCounter_APC_6 = this->pCanParse->extractValue<BYTE>(can_data, 8, 4); 
		this->pCanShm->CruiseSpeedSetting_ACC = this->pCanParse->extractValue<BYTE>(can_data, 16, 8); 
		this->pCanShm->TimeGapSetting = this->pCanParse->extractValue<BYTE>(can_data, 24, 3); 
		this->pCanShm->ObjectSelect = this->pCanParse->extractValue<BYTE>(can_data, 27, 1); 
		this->pCanShm->SysTextinfo = this->pCanParse->extractValue<BYTE>(can_data, 28, 4); 
		this->pCanShm->CruiseStatus_SACC = this->pCanParse->extractValue<BYTE>(can_data, 32, 1); 
		this->pCanShm->ExtremeEngySaveTip_ACC = this->pCanParse->extractValue<BYTE>(can_data, 33, 1); 
		this->pCanShm->TakeOverReq = this->pCanParse->extractValue<BYTE>(can_data, 35, 1); 
		this->pCanShm->WorkingSt_FCW_IBC = this->pCanParse->extractValue<BYTE>(can_data, 36, 2); 
		this->pCanShm->ErrorSt_FCW_IBC = this->pCanParse->extractValue<BYTE>(can_data, 38, 1); 
		this->pCanShm->WorkingSt_LDW = this->pCanParse->extractValue<BYTE>(can_data, 40, 2); 
		this->pCanShm->WarningCmd_LDW = this->pCanParse->extractValue<BYTE>(can_data, 42, 2); 
		this->pCanShm->LaneDetectSt = this->pCanParse->extractValue<BYTE>(can_data, 44, 2); 
		this->pCanShm->SensitivityInd_LDW = this->pCanParse->extractValue<BYTE>(can_data, 46, 2); 
		this->pCanShm->ErrorSt_LDW = this->pCanParse->extractValue<BYTE>(can_data, 48, 1); 
		this->pCanShm->ADC_SWupgradeSt = this->pCanParse->extractValue<BYTE>(can_data, 49, 2); 
		this->pCanShm->ADC_CamFOV_HeatReq = this->pCanParse->extractValue<BYTE>(can_data, 51, 1); 
		this->pCanShm->LDWLDP_Response = this->pCanParse->extractValue<BYTE>(can_data, 58, 2); 
		this->pCanShm->WorkingSt_ASL = this->pCanParse->extractValue<BYTE>(can_data, 60, 2); 
		this->pCanShm->ErrorSt_ASL = this->pCanParse->extractValue<BYTE>(can_data, 62, 1); 
		this->pCanShm->ASLReq = this->pCanParse->extractValue<BYTE>(can_data, 63, 1); 
		this->pCanShm->ADAS_FrntTar1X_ACC = this->pCanParse->extractValue<BYTE>(can_data, 64, 8); 
		this->pCanShm->ADAS_FrntTar1Y_ACC = this->pCanParse->extractValue<BYTE>(can_data, 72, 5); 
		this->pCanShm->ADAS_FrntTar1Typ_ACC = this->pCanParse->extractValue<BYTE>(can_data, 77, 3); 
		this->pCanShm->ADAS_FrntTar2X_ACC = this->pCanParse->extractValue<BYTE>(can_data, 80, 8); 
		this->pCanShm->ADAS_FrntTar2Y_ACC = this->pCanParse->extractValue<BYTE>(can_data, 88, 5); 
		this->pCanShm->ADAS_LeFrntTarX_ACC = this->pCanParse->extractValue<BYTE>(can_data, 96, 8); 
		this->pCanShm->ADAS_LeFrntTarY_ACC = this->pCanParse->extractValue<BYTE>(can_data, 104, 5); 
		this->pCanShm->ADAS_LeFrntTarTyp_ACC = this->pCanParse->extractValue<BYTE>(can_data, 109, 3); 
		this->pCanShm->ADAS_RiFrntTarX_ACC = this->pCanParse->extractValue<BYTE>(can_data, 112, 8); 
		this->pCanShm->ADAS_RiFrntTarY_ACC = this->pCanParse->extractValue<BYTE>(can_data, 120, 5); 
		this->pCanShm->ADAS_RiFrntTarTyp_ACC = this->pCanParse->extractValue<BYTE>(can_data, 125, 3); 
	} break;
	case ATC_1: { 
		UPDATE_AND_LENGTH_LOG(ATC_1_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->Checksum_ATC_1 = this->pCanParse->extractValue<BYTE>(can_data, 0, 8); 
		this->pCanShm->LiveCounter_ATC_1 = this->pCanParse->extractValue<BYTE>(can_data, 8, 4); 
		this->pCanShm->ATC_BlowerPower = this->pCanParse->extractValue<BYTE>(can_data, 16, 8); 
		this->pCanShm->AC_PTCCurrentValue = this->pCanParse->extractValue<WORD>(can_data, 24, 10); 
		this->pCanShm->ATC_AGMRequest = this->pCanParse->extractValue<BYTE>(can_data, 37, 1); 
		this->pCanShm->AC_DeiceRunIndication = this->pCanParse->extractValue<BYTE>(can_data, 38, 2); 
		this->pCanShm->PTCActualPower = this->pCanParse->extractValue<WORD>(can_data, 40, 10); 
		this->pCanShm->ATC_ShutdownEnable_H = this->pCanParse->extractValue<BYTE>(can_data, 53, 1); 
		this->pCanShm->AC_FanRequest = this->pCanParse->extractValue<BYTE>(can_data, 54, 2); 
		this->pCanShm->ATC_PowerConsumption_H = this->pCanParse->extractValue<WORD>(can_data, 56, 9); 
		this->pCanShm->AC_EngineReq = this->pCanParse->extractValue<BYTE>(can_data, 65, 2); 
		this->pCanShm->AC_Status = this->pCanParse->extractValue<BYTE>(can_data, 69, 2); 
		this->pCanShm->BatteryHeat_RequsetHeatTip = this->pCanParse->extractValue<BYTE>(can_data, 71, 1); 
		this->pCanShm->ExpectTemp_Left = this->pCanParse->extractValue<BYTE>(can_data, 72, 6); 
		this->pCanShm->WorkingSt_AC = this->pCanParse->extractValue<BYTE>(can_data, 78, 1); 
		this->pCanShm->AutoMode = this->pCanParse->extractValue<BYTE>(can_data, 79, 1); 
		this->pCanShm->ExpectTemp_Right = this->pCanParse->extractValue<BYTE>(can_data, 80, 6); 
		this->pCanShm->SYNCMode = this->pCanParse->extractValue<BYTE>(can_data, 86, 1); 
		this->pCanShm->DEFMode = this->pCanParse->extractValue<BYTE>(can_data, 87, 1); 
		this->pCanShm->BlowLevel = this->pCanParse->extractValue<BYTE>(can_data, 88, 4); 
		this->pCanShm->BlowMode = this->pCanParse->extractValue<BYTE>(can_data, 92, 3); 
		this->pCanShm->Coldingmode_ATC = this->pCanParse->extractValue<BYTE>(can_data, 95, 1); 
		this->pCanShm->AmbientTemp = this->pCanParse->extractValue<BYTE>(can_data, 96, 8); 
		this->pCanShm->IntelligentAirOutletInd = this->pCanParse->extractValue<BYTE>(can_data, 105, 1); 
		this->pCanShm->FRSRECMode = this->pCanParse->extractValue<BYTE>(can_data, 106, 2); 
		this->pCanShm->CompressorDisplay = this->pCanParse->extractValue<BYTE>(can_data, 108, 2); 
		this->pCanShm->WindowHeatReq_Rear = this->pCanParse->extractValue<BYTE>(can_data, 110, 1); 
		this->pCanShm->ColdcatalystWarning = this->pCanParse->extractValue<BYTE>(can_data, 111, 1); 
		this->pCanShm->AC_TMHeatLevelReq = this->pCanParse->extractValue<BYTE>(can_data, 112, 3); 
		this->pCanShm->FailureState_ATC = this->pCanParse->extractValue<BYTE>(can_data, 124, 2); 
		this->pCanShm->heatingmode_ATC = this->pCanParse->extractValue<BYTE>(can_data, 126, 2); 
		this->pCanShm->ADSFunctionInd = this->pCanParse->extractValue<BYTE>(can_data, 132, 1); 
		this->pCanShm->ACFanpwmreq = this->pCanParse->extractValue<BYTE>(can_data, 136, 7); 
		this->pCanShm->ATC_AGMPositionRequest = this->pCanParse->extractValue<BYTE>(can_data, 160, 7); 
		this->pCanShm->RCF_ACPower = this->pCanParse->extractValue<BYTE>(can_data, 192, 3); 
		this->pCanShm->RCF_DEF = this->pCanParse->extractValue<BYTE>(can_data, 195, 3); 
		this->pCanShm->RCF_BlowLevelSet = this->pCanParse->extractValue<BYTE>(can_data, 203, 2); 
		this->pCanShm->Auto_RCF = this->pCanParse->extractValue<BYTE>(can_data, 205, 3); 
		this->pCanShm->RCF_BLWModeSet = this->pCanParse->extractValue<BYTE>(can_data, 208, 4); 
		this->pCanShm->RCF_TempSet = this->pCanParse->extractValue<BYTE>(can_data, 216, 2); 
		this->pCanShm->FRSREC_RemoteControlFeedback = this->pCanParse->extractValue<BYTE>(can_data, 224, 3); 
		this->pCanShm->Compressor_RemoteControlFeedback = this->pCanParse->extractValue<BYTE>(can_data, 227, 3); 
		this->pCanShm->AC_D_EWP_Setspeed = this->pCanParse->extractValue<WORD>(can_data, 232, 13); 
		this->pCanShm->AC_D_EWP_Post_running_mode = this->pCanParse->extractValue<BYTE>(can_data, 245, 3); 
		this->pCanShm->AC_B_EWP_Setspeed = this->pCanParse->extractValue<WORD>(can_data, 248, 13); 
		this->pCanShm->AC_B_EWP_Post_running_mode = this->pCanParse->extractValue<BYTE>(can_data, 261, 3); 
		this->pCanShm->AC_VCU_CMV1PosSetReq = this->pCanParse->extractValue<BYTE>(can_data, 264, 8); 
		this->pCanShm->AutoACModeFunInd = this->pCanParse->extractValue<BYTE>(can_data, 280, 4); 
		this->pCanShm->AC_VCU_HctvCmdVlvPosn = this->pCanParse->extractValue<WORD>(can_data, 304, 10); 
	} break;
	case ATC_2: { 
		UPDATE_AND_LENGTH_LOG(ATC_2_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->Checksum_ATC_2 = this->pCanParse->extractValue<BYTE>(can_data, 0, 8); 
		this->pCanShm->LiveCounter_ATC_2 = this->pCanParse->extractValue<BYTE>(can_data, 8, 4); 
		this->pCanShm->VentilationFunctionByRMKeyInd = this->pCanParse->extractValue<BYTE>(can_data, 16, 1); 
		this->pCanShm->VehUnlockandVentilationFunInd = this->pCanParse->extractValue<BYTE>(can_data, 17, 1); 
		this->pCanShm->SelfDryingFunctionInd = this->pCanParse->extractValue<BYTE>(can_data, 18, 1); 
		this->pCanShm->ACFilterRpmNotifSt = this->pCanParse->extractValue<BYTE>(can_data, 21, 1); 
		this->pCanShm->ACFilterReplacementResetFeedback = this->pCanParse->extractValue<BYTE>(can_data, 22, 2); 
		this->pCanShm->SmartPurificationFunctionInd = this->pCanParse->extractValue<BYTE>(can_data, 24, 1); 
		this->pCanShm->PopSmartPurificaionStart = this->pCanParse->extractValue<BYTE>(can_data, 25, 1); 
		this->pCanShm->ExtremeColdInd = this->pCanParse->extractValue<BYTE>(can_data, 26, 1); 
		this->pCanShm->ExtremeHotInd = this->pCanParse->extractValue<BYTE>(can_data, 27, 1); 
		this->pCanShm->ACEcoModeInd = this->pCanParse->extractValue<BYTE>(can_data, 28, 1); 
		this->pCanShm->AutoDefogInd = this->pCanParse->extractValue<BYTE>(can_data, 29, 1); 
		this->pCanShm->BlueToothPhoneACReduceInd = this->pCanParse->extractValue<BYTE>(can_data, 30, 1); 
		this->pCanShm->VehicleInsideTemp = this->pCanParse->extractValue<BYTE>(can_data, 32, 8); 
		this->pCanShm->ACTempLevelStatus = this->pCanParse->extractValue<BYTE>(can_data, 40, 5); 
		this->pCanShm->AmbientTemp_backup = this->pCanParse->extractValue<BYTE>(can_data, 48, 8); 
		this->pCanShm->AC_CompressorDispalcementDuty = this->pCanParse->extractValue<BYTE>(can_data, 56, 8); 
		this->pCanShm->AC_InternalTemp = this->pCanParse->extractValue<BYTE>(can_data, 64, 8); 
		this->pCanShm->AC_FanDutyRequest = this->pCanParse->extractValue<BYTE>(can_data, 72, 8); 
		this->pCanShm->TargetSpeed = this->pCanParse->extractValue<WORD>(can_data, 80, 16); 
		this->pCanShm->CompressorPermission = this->pCanParse->extractValue<BYTE>(can_data, 96, 1); 
		this->pCanShm->ResetRequest = this->pCanParse->extractValue<BYTE>(can_data, 97, 1); 
		this->pCanShm->ACFilterUsageLevel = this->pCanParse->extractValue<BYTE>(can_data, 98, 4); 
	} break;
	case ATC_3: { 
		UPDATE_AND_LENGTH_LOG(ATC_3_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->Checksum_ATC_3 = this->pCanParse->extractValue<BYTE>(can_data, 0, 8); 
		this->pCanShm->LiveCounter_ATC_3 = this->pCanParse->extractValue<BYTE>(can_data, 8, 4); 
		this->pCanShm->VelocityAdjustModuleVoltage = this->pCanParse->extractValue<BYTE>(can_data, 16, 8); 
		this->pCanShm->EvaporatorTemperature = this->pCanParse->extractValue<WORD>(can_data, 24, 11); 
		this->pCanShm->CompressorOutletTemperature = this->pCanParse->extractValue<WORD>(can_data, 40, 11); 
		this->pCanShm->CompressorOutletPressure = this->pCanParse->extractValue<WORD>(can_data, 56, 12); 
		this->pCanShm->CompressorInletTemperature = this->pCanParse->extractValue<WORD>(can_data, 72, 11); 
		this->pCanShm->CompressorInletPressure = this->pCanParse->extractValue<WORD>(can_data, 88, 12); 
		this->pCanShm->IndoorTemperature = this->pCanParse->extractValue<WORD>(can_data, 104, 11); 
		this->pCanShm->EnvironmentTemperature = this->pCanParse->extractValue<WORD>(can_data, 120, 11); 
		this->pCanShm->LCCWaterTemperature = this->pCanParse->extractValue<WORD>(can_data, 136, 11); 
		this->pCanShm->LCCRefrigeratingFluidTemperature = this->pCanParse->extractValue<WORD>(can_data, 152, 11); 
		this->pCanShm->PTCEffluentTemperature = this->pCanParse->extractValue<WORD>(can_data, 168, 11); 
		this->pCanShm->ModeDamperMotorVoltage = this->pCanParse->extractValue<WORD>(can_data, 184, 9); 
		this->pCanShm->DriverTemperatureDamperMotorVol = this->pCanParse->extractValue<WORD>(can_data, 200, 9); 
		this->pCanShm->PassengerTemperatureDamperMotorVol = this->pCanParse->extractValue<WORD>(can_data, 216, 9); 
		this->pCanShm->InternalCirculationMotorVol = this->pCanParse->extractValue<WORD>(can_data, 232, 9); 
		this->pCanShm->EvaporatorOutTemperature = this->pCanParse->extractValue<WORD>(can_data, 248, 11); 
		this->pCanShm->WarmAirPumpWarning = this->pCanParse->extractValue<BYTE>(can_data, 264, 1); 
		this->pCanShm->ACEvaporatorTempSensorFaultSt = this->pCanParse->extractValue<BYTE>(can_data, 265, 2); 
		this->pCanShm->ACAmbientTempSensorFaultSt = this->pCanParse->extractValue<BYTE>(can_data, 267, 2); 
		this->pCanShm->ACInCarTempSensorFaultSt = this->pCanParse->extractValue<BYTE>(can_data, 269, 2); 
		this->pCanShm->LCCOutWaterTempSensorLVFaultSt = this->pCanParse->extractValue<BYTE>(can_data, 271, 1); 
		this->pCanShm->LCCOutWaterTempSensorHVFaultSt = this->pCanParse->extractValue<BYTE>(can_data, 272, 1); 
		this->pCanShm->LCCCoolingTempSensorLVFaultSt = this->pCanParse->extractValue<BYTE>(can_data, 273, 1); 
		this->pCanShm->LCCCoolingTempSensorHVFaultSt = this->pCanParse->extractValue<BYTE>(can_data, 274, 1); 
		this->pCanShm->PColdWarmMotorOutCtrlFaultSt = this->pCanParse->extractValue<BYTE>(can_data, 275, 1); 
		this->pCanShm->PColdWarmMotorFbHVFaultSt = this->pCanParse->extractValue<BYTE>(can_data, 276, 1); 
		this->pCanShm->PColdWarmMotorFbLVFaultSt = this->pCanParse->extractValue<BYTE>(can_data, 277, 1); 
		this->pCanShm->AirOutCoolPressSensorLVFaultSt = this->pCanParse->extractValue<BYTE>(can_data, 278, 1); 
		this->pCanShm->AirOutCoolPressSensorHVFaultSt = this->pCanParse->extractValue<BYTE>(can_data, 279, 1); 
		this->pCanShm->AmbientTempSensorLVFaultSt = this->pCanParse->extractValue<BYTE>(can_data, 280, 1); 
		this->pCanShm->AmbientTempSensorHVFaultSt = this->pCanParse->extractValue<BYTE>(can_data, 281, 1); 
		this->pCanShm->EvaporatorTempSensorLVFaultSt = this->pCanParse->extractValue<BYTE>(can_data, 282, 1); 
		this->pCanShm->EvaporatorTempSensorHVFaultSt = this->pCanParse->extractValue<BYTE>(can_data, 283, 1); 
		this->pCanShm->InCarTempSensorLVFaultSt = this->pCanParse->extractValue<BYTE>(can_data, 284, 1); 
		this->pCanShm->InCarTempSensorHVFaultSt = this->pCanParse->extractValue<BYTE>(can_data, 285, 1); 
		this->pCanShm->PTCOutWaterTempSensorLVFaultSt = this->pCanParse->extractValue<BYTE>(can_data, 286, 1); 
		this->pCanShm->PTCOutWaterTempSensorHVFaultSt = this->pCanParse->extractValue<BYTE>(can_data, 287, 1); 
		this->pCanShm->AirOutTempSensorLVFaultSt = this->pCanParse->extractValue<BYTE>(can_data, 288, 1); 
		this->pCanShm->AirOutTempSensorHVFaultSt = this->pCanParse->extractValue<BYTE>(can_data, 289, 1); 
		this->pCanShm->InhalePressSensorLVFaultSt = this->pCanParse->extractValue<BYTE>(can_data, 290, 1); 
		this->pCanShm->InhalePressSensorHVFaultSt = this->pCanParse->extractValue<BYTE>(can_data, 291, 1); 
		this->pCanShm->InhaleTempSensorLVFaultSt = this->pCanParse->extractValue<BYTE>(can_data, 292, 1); 
		this->pCanShm->InhaleTempSensorHVFaultSt = this->pCanParse->extractValue<BYTE>(can_data, 293, 1); 
		this->pCanShm->DTempMotorOutCtrlFaultSt = this->pCanParse->extractValue<BYTE>(can_data, 294, 1); 
		this->pCanShm->DTempMotorFbLVFaultSt = this->pCanParse->extractValue<BYTE>(can_data, 295, 1); 
		this->pCanShm->DTempMotorFbHVFaultSt = this->pCanParse->extractValue<BYTE>(can_data, 296, 1); 
		this->pCanShm->ModeMotorOutCtrlFaultSt = this->pCanParse->extractValue<BYTE>(can_data, 297, 1); 
		this->pCanShm->ModeMotorFbLVFaultSt = this->pCanParse->extractValue<BYTE>(can_data, 298, 1); 
		this->pCanShm->ModeMotorFbHVFaultSt = this->pCanParse->extractValue<BYTE>(can_data, 299, 1); 
		this->pCanShm->CycleMotorOutCtrlFaultSt = this->pCanParse->extractValue<BYTE>(can_data, 300, 1); 
		this->pCanShm->CycleMotorFbLVFaultSt = this->pCanParse->extractValue<BYTE>(can_data, 301, 1); 
		this->pCanShm->CycleMotorFbHVFaultSt = this->pCanParse->extractValue<BYTE>(can_data, 302, 1); 
	} break;
	case ATC_4: { 
		UPDATE_AND_LENGTH_LOG(ATC_4_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->Checksum_ATC_4 = this->pCanParse->extractValue<BYTE>(can_data, 0, 8); 
		this->pCanShm->LiveCounter_ATC_4 = this->pCanParse->extractValue<BYTE>(can_data, 8, 4); 
		this->pCanShm->DriverTemperatureDamperMotor = this->pCanParse->extractValue<BYTE>(can_data, 16, 8); 
		this->pCanShm->PassengerTemperatureDamperMotor = this->pCanParse->extractValue<BYTE>(can_data, 24, 8); 
		this->pCanShm->InternalCirculationMotor = this->pCanParse->extractValue<BYTE>(can_data, 32, 8); 
		this->pCanShm->BlowerMotorVoltage = this->pCanParse->extractValue<BYTE>(can_data, 40, 8); 
		this->pCanShm->WarmAirPumpPosition = this->pCanParse->extractValue<BYTE>(can_data, 48, 8); 
		this->pCanShm->WindWarmPTCLevel = this->pCanParse->extractValue<BYTE>(can_data, 56, 3); 
		this->pCanShm->DamperMotorMode = this->pCanParse->extractValue<BYTE>(can_data, 59, 3); 
		this->pCanShm->CutoffExpansionValve = this->pCanParse->extractValue<BYTE>(can_data, 62, 1); 
		this->pCanShm->BlowerRelay = this->pCanParse->extractValue<BYTE>(can_data, 63, 1); 
		this->pCanShm->AirConditionRelay = this->pCanParse->extractValue<BYTE>(can_data, 64, 1); 
		this->pCanShm->MotorCoolSysToolStatus = this->pCanParse->extractValue<BYTE>(can_data, 65, 1); 
	} break;
	case BCM_1: { 
		UPDATE_AND_LENGTH_LOG(BCM_1_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->Checksum_BCM_1 = this->pCanParse->extractValue<BYTE>(can_data, 0, 8); 
		this->pCanShm->LiveCounter_BCM_1 = this->pCanParse->extractValue<BYTE>(can_data, 8, 4); 
		this->pCanShm->PositionLightFaultSt_front = this->pCanParse->extractValue<BYTE>(can_data, 16, 1); 
		this->pCanShm->PositionLightFaultSt_rear = this->pCanParse->extractValue<BYTE>(can_data, 17, 1); 
		this->pCanShm->ElectricReleaseDoorFaultSt_FL = this->pCanParse->extractValue<BYTE>(can_data, 18, 1); 
		this->pCanShm->LowBeamErrorSt_Left = this->pCanParse->extractValue<BYTE>(can_data, 19, 1); 
		this->pCanShm->LowBeamErrorSt_Right = this->pCanParse->extractValue<BYTE>(can_data, 20, 1); 
		this->pCanShm->ElectricReleaseDoorFaultSt_FR = this->pCanParse->extractValue<BYTE>(can_data, 21, 1); 
		this->pCanShm->HighBeamErrorSt_Left = this->pCanParse->extractValue<BYTE>(can_data, 22, 1); 
		this->pCanShm->HighBeamErrorSt_Right = this->pCanParse->extractValue<BYTE>(can_data, 23, 1); 
		this->pCanShm->AntiTheftStInner = this->pCanParse->extractValue<BYTE>(can_data, 24, 3); 
		this->pCanShm->DayRunningLightFalutSt_L = this->pCanParse->extractValue<BYTE>(can_data, 28, 1); 
		this->pCanShm->DayRunningLightFalutSt_R = this->pCanParse->extractValue<BYTE>(can_data, 29, 1); 
		this->pCanShm->FrontWiperParkPositon = this->pCanParse->extractValue<BYTE>(can_data, 30, 1); 
		this->pCanShm->ElectricReleaseDoorFaultSt_RL = this->pCanParse->extractValue<BYTE>(can_data, 31, 1); 
		this->pCanShm->TurningSWSt_Left = this->pCanParse->extractValue<BYTE>(can_data, 32, 1); 
		this->pCanShm->TurningSWSt_right = this->pCanParse->extractValue<BYTE>(can_data, 33, 1); 
		this->pCanShm->TurningWorkSt_Left = this->pCanParse->extractValue<BYTE>(can_data, 34, 1); 
		this->pCanShm->TurningWorkSt_Right = this->pCanParse->extractValue<BYTE>(can_data, 35, 1); 
		this->pCanShm->TurningLightInd_Left = this->pCanParse->extractValue<BYTE>(can_data, 36, 1); 
		this->pCanShm->TurningLightInd_Right = this->pCanParse->extractValue<BYTE>(can_data, 37, 1); 
		this->pCanShm->TurningLightFaultSt_Left = this->pCanParse->extractValue<BYTE>(can_data, 38, 1); 
		this->pCanShm->TurningLightFaultSt_Right = this->pCanParse->extractValue<BYTE>(can_data, 39, 1); 
		this->pCanShm->WiperSt_Front = this->pCanParse->extractValue<BYTE>(can_data, 40, 3); 
		this->pCanShm->SeatHeatFaultSt_Driver = this->pCanParse->extractValue<BYTE>(can_data, 43, 1); 
		this->pCanShm->SeatHeatFaultSt_Passenger = this->pCanParse->extractValue<BYTE>(can_data, 44, 1); 
		this->pCanShm->SeatVentFaultSt_Driver = this->pCanParse->extractValue<BYTE>(can_data, 45, 1); 
		this->pCanShm->SeatVentFaultSt_Passenger = this->pCanParse->extractValue<BYTE>(can_data, 46, 1); 
		this->pCanShm->LogoLightFaultSt = this->pCanParse->extractValue<BYTE>(can_data, 48, 1); 
		this->pCanShm->BLEFindCarFeedBack = this->pCanParse->extractValue<BYTE>(can_data, 49, 2); 
		this->pCanShm->RearFogLightFaultSt = this->pCanParse->extractValue<BYTE>(can_data, 51, 1); 
		this->pCanShm->ElectricReleaseDoorFaultSt_RR = this->pCanParse->extractValue<BYTE>(can_data, 52, 1); 
		this->pCanShm->WashSysSt_Front = this->pCanParse->extractValue<BYTE>(can_data, 53, 1); 
		this->pCanShm->SteeringWheelFaultSt = this->pCanParse->extractValue<BYTE>(can_data, 54, 1); 
		this->pCanShm->SteeringWheelNTCFaultSt = this->pCanParse->extractValue<BYTE>(can_data, 55, 1); 
		this->pCanShm->HazardWarningSt = this->pCanParse->extractValue<BYTE>(can_data, 56, 1); 
		this->pCanShm->SeatHeatNTCFaultSt_Driver = this->pCanParse->extractValue<BYTE>(can_data, 57, 1); 
		this->pCanShm->SeatHeatNTCFaultSt_Passenger = this->pCanParse->extractValue<BYTE>(can_data, 58, 1); 
		this->pCanShm->BrakeLightFaultSt_highPos = this->pCanParse->extractValue<BYTE>(can_data, 59, 1); 
		this->pCanShm->BrakeLightFaultSt_L = this->pCanParse->extractValue<BYTE>(can_data, 60, 1); 
		this->pCanShm->BrakeLightFaultSt_R = this->pCanParse->extractValue<BYTE>(can_data, 61, 1); 
		this->pCanShm->BackupLightFaultSt = this->pCanParse->extractValue<BYTE>(can_data, 62, 1); 
		this->pCanShm->BCM_ExitRemoteOnReason = this->pCanParse->extractValue<BYTE>(can_data, 63, 3); 
		this->pCanShm->LuggageDoorSt = this->pCanParse->extractValue<BYTE>(can_data, 66, 2); 
		this->pCanShm->LuggageAutoUnlockFunInd = this->pCanParse->extractValue<BYTE>(can_data, 68, 1); 
		this->pCanShm->DoorSwitchInsidelightInd = this->pCanParse->extractValue<BYTE>(can_data, 69, 1); 
		this->pCanShm->DoorSwitchInsidelightSt = this->pCanParse->extractValue<BYTE>(can_data, 70, 1); 
		UPDATE_AND_LOG(EngineHoodSt, this->pCanParse->extractValue<BYTE>(can_data, 71, 1),log_info); 
		this->pCanShm->RemoteUnlockSouce = this->pCanParse->extractValue<BYTE>(can_data, 72, 1); 
		this->pCanShm->UnlockEntryFunctionInd = this->pCanParse->extractValue<BYTE>(can_data, 73, 1); 
		this->pCanShm->NearCarUnlockFunInd = this->pCanParse->extractValue<BYTE>(can_data, 74, 1); 
		this->pCanShm->BCM_LuggageDoorCtrCmd = this->pCanParse->extractValue<BYTE>(can_data, 75, 2); 
		this->pCanShm->InsideLightSt = this->pCanParse->extractValue<BYTE>(can_data, 77, 1); 
		this->pCanShm->DoorLockSource = this->pCanParse->extractValue<BYTE>(can_data, 78, 4); 
		this->pCanShm->DoorUnlockSource = this->pCanParse->extractValue<BYTE>(can_data, 82, 4); 
		this->pCanShm->LeaveCarLockFunInd = this->pCanParse->extractValue<BYTE>(can_data, 86, 1); 
		this->pCanShm->PButtonPressTip = this->pCanParse->extractValue<BYTE>(can_data, 87, 1); 
		this->pCanShm->FLWindowFaultSt = this->pCanParse->extractValue<BYTE>(can_data, 88, 1); 
		this->pCanShm->FRWindowFaultSt = this->pCanParse->extractValue<BYTE>(can_data, 89, 1); 
		this->pCanShm->RLWindowFaultSt = this->pCanParse->extractValue<BYTE>(can_data, 90, 1); 
		this->pCanShm->RRWindowFaultSt = this->pCanParse->extractValue<BYTE>(can_data, 91, 1); 
		this->pCanShm->BCMSystemMode = this->pCanParse->extractValue<BYTE>(can_data, 92, 1); 
		this->pCanShm->WindowsCtrlByPEInd = this->pCanParse->extractValue<BYTE>(can_data, 95, 1); 
		this->pCanShm->SysSt_PEPS = this->pCanParse->extractValue<BYTE>(can_data, 96, 2); 
		this->pCanShm->NotFindCIDAlert_PEPS = this->pCanParse->extractValue<BYTE>(can_data, 98, 2); 
		this->pCanShm->FindCIDAlert_PEPS = this->pCanParse->extractValue<BYTE>(can_data, 100, 2); 
		this->pCanShm->LockDoorNotCloseAlert_PEPS = this->pCanParse->extractValue<BYTE>(can_data, 102, 1); 
		this->pCanShm->ReverseLightSt = this->pCanParse->extractValue<BYTE>(can_data, 103, 1); 
		this->pCanShm->WinOpenClsReqByRKEKey = this->pCanParse->extractValue<BYTE>(can_data, 110, 2); 
		this->pCanShm->IGONReason = this->pCanParse->extractValue<BYTE>(can_data, 121, 3); 
		UPDATE_AND_LOG(PowerMode, this->pCanParse->extractValue<BYTE>(can_data, 124, 4),log_info); 
		this->pCanShm->ShiftingAllow = this->pCanParse->extractValue<BYTE>(can_data, 128, 1); 
		this->pCanShm->WiperFaultSt = this->pCanParse->extractValue<BYTE>(can_data, 129, 1); 
		this->pCanShm->RMKeyBatterySt = this->pCanParse->extractValue<BYTE>(can_data, 130, 1); 
		this->pCanShm->RMKeyButtonSt = this->pCanParse->extractValue<BYTE>(can_data, 131, 2); 
		this->pCanShm->ExternalUnlockAndLockReq = this->pCanParse->extractValue<BYTE>(can_data, 133, 2); 
		this->pCanShm->SecurityVerificationError_BCM = this->pCanParse->extractValue<BYTE>(can_data, 135, 1); 
		this->pCanShm->ExternalLockSt = this->pCanParse->extractValue<BYTE>(can_data, 136, 1); 
		UPDATE_AND_LOG(AntiTheftSt, this->pCanParse->extractValue<BYTE>(can_data, 140, 3),log_info); 
		this->pCanShm->ACChargingPortUnlockRequest_BCM = this->pCanParse->extractValue<BYTE>(can_data, 143, 1); 
		this->pCanShm->WirelessChargeFunctionReq = this->pCanParse->extractValue<BYTE>(can_data, 156, 2); 
		this->pCanShm->BLE_DoorUnLock = this->pCanParse->extractValue<BYTE>(can_data, 158, 2); 
		this->pCanShm->BLE_DoorLock = this->pCanParse->extractValue<BYTE>(can_data, 160, 2); 
		this->pCanShm->ExternalLockUnlockSuccess = this->pCanParse->extractValue<BYTE>(can_data, 162, 2); 
		this->pCanShm->BCM_PLGHeightReq = this->pCanParse->extractValue<BYTE>(can_data, 184, 7); 
		this->pCanShm->EntityID0 = this->pCanParse->extractValue<BYTE>(can_data, 216, 8); 
		this->pCanShm->EntityID1 = this->pCanParse->extractValue<BYTE>(can_data, 224, 8); 
		this->pCanShm->EntityID2 = this->pCanParse->extractValue<BYTE>(can_data, 232, 8); 
		this->pCanShm->EntityID3 = this->pCanParse->extractValue<BYTE>(can_data, 240, 8); 
		this->pCanShm->EntityID4 = this->pCanParse->extractValue<BYTE>(can_data, 248, 8); 
		this->pCanShm->EntityID5 = this->pCanParse->extractValue<BYTE>(can_data, 256, 8); 
		this->pCanShm->EntityID6 = this->pCanParse->extractValue<BYTE>(can_data, 264, 8); 
		this->pCanShm->EntityID7 = this->pCanParse->extractValue<BYTE>(can_data, 272, 8); 
		this->pCanShm->EntityID8 = this->pCanParse->extractValue<BYTE>(can_data, 280, 8); 
		this->pCanShm->EntityID9 = this->pCanParse->extractValue<BYTE>(can_data, 288, 8); 
		this->pCanShm->SeatVentFaultSt_RL = this->pCanParse->extractValue<BYTE>(can_data, 296, 1); 
		this->pCanShm->SeatVentFaultSt_RR = this->pCanParse->extractValue<BYTE>(can_data, 297, 1); 
		this->pCanShm->HighpressureTankPortUnlockReq = this->pCanParse->extractValue<BYTE>(can_data, 300, 1); 
		this->pCanShm->BCM_HighpressureTankPortTipInfo = this->pCanParse->extractValue<BYTE>(can_data, 301, 2); 
		this->pCanShm->HornHonkEnaSt = this->pCanParse->extractValue<BYTE>(can_data, 338, 1); 
		this->pCanShm->LuggageDoorUnlockEnableSt = this->pCanParse->extractValue<BYTE>(can_data, 339, 1); 
		this->pCanShm->ChildSafeLockSt_L_Door = this->pCanParse->extractValue<BYTE>(can_data, 340, 1); 
		this->pCanShm->ChildSafeLockSt_R_Door = this->pCanParse->extractValue<BYTE>(can_data, 341, 1); 
		this->pCanShm->ChildSafeLockFunSt_L_Win = this->pCanParse->extractValue<BYTE>(can_data, 342, 1); 
		this->pCanShm->ChildSafeLockFunSt_R_Win = this->pCanParse->extractValue<BYTE>(can_data, 343, 1); 
		this->pCanShm->EntityID10 = this->pCanParse->extractValue<BYTE>(can_data, 344, 8); 
		this->pCanShm->EntityID11 = this->pCanParse->extractValue<BYTE>(can_data, 352, 8); 
		this->pCanShm->EntityID12 = this->pCanParse->extractValue<BYTE>(can_data, 360, 8); 
		this->pCanShm->EntityID13 = this->pCanParse->extractValue<BYTE>(can_data, 368, 8); 
		this->pCanShm->EntityID14 = this->pCanParse->extractValue<BYTE>(can_data, 376, 8); 
		this->pCanShm->EntityID15 = this->pCanParse->extractValue<BYTE>(can_data, 384, 8); 
		this->pCanShm->SteeringWheelNTCTemperature = this->pCanParse->extractValue<BYTE>(can_data, 392, 8); 
		this->pCanShm->RKEKeyLocation1 = this->pCanParse->extractValue<BYTE>(can_data, 400, 4); 
		this->pCanShm->RKEKeyLocation2 = this->pCanParse->extractValue<BYTE>(can_data, 404, 4); 
		this->pCanShm->Lock = this->pCanParse->extractValue<BYTE>(can_data, 408, 4); 
		this->pCanShm->Unlock = this->pCanParse->extractValue<BYTE>(can_data, 412, 4); 
	} break;
	case BCM_Diag_Req: { 
		UPDATE_AND_LENGTH_LOG(BCM_Diag_Req_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->BCM_Phy_Req_Data = this->pCanParse->extractValue<BYTE>(can_data, 504, 8); 
	} break;
	case BCM_Diag_Resp: { 
		UPDATE_AND_LENGTH_LOG(BCM_Diag_Resp_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->BCM_Phy_Resp_Data = this->pCanParse->extractValue<BYTE>(can_data, 504, 8); 
	} break;
	case BCM_test_IDS: { 
		UPDATE_AND_LENGTH_LOG(BCM_test_IDS_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->IDS_Req_IVI = this->pCanParse->extractValue<LLWORD>(can_data, 0, 64); 
		this->pCanShm->IDS_Rsp_BCM = this->pCanParse->extractValue<LLWORD>(can_data, 64, 64); 
	} break;
	case BLE_1: { 
		UPDATE_AND_LENGTH_LOG(BLE_1_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->BLEAntRSSI_FL = this->pCanParse->extractValue<BYTE>(can_data, 32, 8); 
		this->pCanShm->BLEAntRSSI_FR = this->pCanParse->extractValue<BYTE>(can_data, 40, 8); 
		this->pCanShm->BLEAntRSSI_Tail = this->pCanParse->extractValue<BYTE>(can_data, 48, 8); 
		this->pCanShm->BluetoothKeyLocation = this->pCanParse->extractValue<BYTE>(can_data, 64, 4); 
		this->pCanShm->BluetoothDoorLockCmd = this->pCanParse->extractValue<BYTE>(can_data, 68, 3); 
		this->pCanShm->BluetoothLuggageCmd = this->pCanParse->extractValue<BYTE>(can_data, 72, 3); 
		this->pCanShm->BluetoothWindowCmd = this->pCanParse->extractValue<BYTE>(can_data, 75, 3); 
		this->pCanShm->BluetoothFindCarModeCmd = this->pCanParse->extractValue<BYTE>(can_data, 80, 3); 
		this->pCanShm->BluetoothKeyID1 = this->pCanParse->extractValue<BYTE>(can_data, 88, 8); 
		this->pCanShm->BluetoothKeyID2 = this->pCanParse->extractValue<BYTE>(can_data, 96, 8); 
		this->pCanShm->BluetoothKeyID3 = this->pCanParse->extractValue<BYTE>(can_data, 104, 8); 
		this->pCanShm->BluetoothKeyID4 = this->pCanParse->extractValue<BYTE>(can_data, 112, 8); 
		this->pCanShm->BluetoothKeyID5 = this->pCanParse->extractValue<BYTE>(can_data, 120, 8); 
		this->pCanShm->BluetoothKeyID6 = this->pCanParse->extractValue<BYTE>(can_data, 128, 8); 
		this->pCanShm->BluetoothKeyID7 = this->pCanParse->extractValue<BYTE>(can_data, 136, 8); 
		this->pCanShm->BluetoothKeyID8 = this->pCanParse->extractValue<BYTE>(can_data, 144, 8); 
		this->pCanShm->BluetoothKeyID9 = this->pCanParse->extractValue<BYTE>(can_data, 152, 8); 
		this->pCanShm->BluetoothKeyID10 = this->pCanParse->extractValue<BYTE>(can_data, 160, 8); 
		this->pCanShm->BluetoothKeyID11 = this->pCanParse->extractValue<BYTE>(can_data, 168, 8); 
		this->pCanShm->BluetoothKeyID12 = this->pCanParse->extractValue<BYTE>(can_data, 176, 8); 
		this->pCanShm->BluetoothKeyID13 = this->pCanParse->extractValue<BYTE>(can_data, 184, 8); 
		this->pCanShm->BluetoothKeyID14 = this->pCanParse->extractValue<BYTE>(can_data, 192, 8); 
	} break;
	case BLE_Diag_Req: { 
		UPDATE_AND_LENGTH_LOG(BLE_Diag_Req_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->BLE_Phy_Req_Data = this->pCanParse->extractValue<BYTE>(can_data, 504, 8); 
	} break;
	case BLE_Diag_Resp: { 
		UPDATE_AND_LENGTH_LOG(BLE_Diag_Resp_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->BLE_Phy_Resp_Data = this->pCanParse->extractValue<BYTE>(can_data, 504, 8); 
	} break;
	case BMS_1: { 
		UPDATE_AND_LENGTH_LOG(BMS_1_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->Checksum_BMS_1 = this->pCanParse->extractValue<BYTE>(can_data, 0, 8); 
		this->pCanShm->LiveCounter_BMS_1 = this->pCanParse->extractValue<BYTE>(can_data, 8, 4); 
		this->pCanShm->BMS_BatteryPackVoltage = this->pCanParse->extractValue<WORD>(can_data, 16, 10); 
		this->pCanShm->BatteryCorrectTip = this->pCanParse->extractValue<BYTE>(can_data, 26, 1); 
		this->pCanShm->BMS_highVoltagePowerDownTip = this->pCanParse->extractValue<BYTE>(can_data, 27, 1); 
		this->pCanShm->BMS_BatteryPackCurrent = this->pCanParse->extractValue<WORD>(can_data, 32, 15); 
		this->pCanShm->BMS_ChargeStatus = this->pCanParse->extractValue<BYTE>(can_data, 49, 2); 
		this->pCanShm->BMS_BatteryPackStatus = this->pCanParse->extractValue<BYTE>(can_data, 52, 4); 
		this->pCanShm->BMS_HeatingRequest = this->pCanParse->extractValue<BYTE>(can_data, 56, 1); 
		this->pCanShm->BMS_MainPlusContactorCoilState = this->pCanParse->extractValue<BYTE>(can_data, 62, 1); 
		this->pCanShm->BMS_PrechargeContactorCoilState = this->pCanParse->extractValue<BYTE>(can_data, 64, 1); 
		this->pCanShm->BMS_MainPlusContactorCoilFault = this->pCanParse->extractValue<BYTE>(can_data, 68, 2); 
		this->pCanShm->BMS_MainMinusContactorCoilFault = this->pCanParse->extractValue<BYTE>(can_data, 70, 2); 
		this->pCanShm->BMS_PrechargeContactorCoilFault = this->pCanParse->extractValue<BYTE>(can_data, 72, 2); 
		this->pCanShm->BMS_ChargePlusContactorCoilFault = this->pCanParse->extractValue<BYTE>(can_data, 74, 2); 
		this->pCanShm->BMS_ChgMinusContactorCoilFault = this->pCanParse->extractValue<BYTE>(can_data, 76, 2); 
		this->pCanShm->BMS_MainPlusContactorFault = this->pCanParse->extractValue<BYTE>(can_data, 82, 2); 
		this->pCanShm->BMS_MainMinusContactorFault = this->pCanParse->extractValue<BYTE>(can_data, 84, 2); 
		this->pCanShm->BMS_ChargePlusContactorFault = this->pCanParse->extractValue<BYTE>(can_data, 86, 2); 
		this->pCanShm->BMS_ChargeMinusContactorFault = this->pCanParse->extractValue<BYTE>(can_data, 88, 2); 
		this->pCanShm->BMS_BatChgPowerAvailable_Con = this->pCanParse->extractValue<WORD>(can_data, 96, 13); 
		this->pCanShm->BMS_BatDischgPowerAvailable_Con = this->pCanParse->extractValue<WORD>(can_data, 112, 13); 
		this->pCanShm->BMS_BatChgPowerAvailable_Ins = this->pCanParse->extractValue<WORD>(can_data, 128, 13); 
		this->pCanShm->BMS_BatDischgPowerAvailable_Ins = this->pCanParse->extractValue<WORD>(can_data, 144, 13); 
		this->pCanShm->BMS_BatChgCurAvailable_Ins = this->pCanParse->extractValue<WORD>(can_data, 160, 15); 
		this->pCanShm->BMS_BatDisChgCurAvailable_Ins = this->pCanParse->extractValue<WORD>(can_data, 176, 15); 
	} break;
	case BMS_2: { 
		UPDATE_AND_LENGTH_LOG(BMS_2_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->Checksum_BMS_2 = this->pCanParse->extractValue<BYTE>(can_data, 0, 8); 
		this->pCanShm->LiveCounter_BMS_2 = this->pCanParse->extractValue<BYTE>(can_data, 8, 4); 
		this->pCanShm->BMS_SWVersionByte1 = this->pCanParse->extractValue<BYTE>(can_data, 56, 8); 
		this->pCanShm->BMS_SWVersionByte2 = this->pCanParse->extractValue<BYTE>(can_data, 64, 8); 
		this->pCanShm->BMS_SWVersionByte3 = this->pCanParse->extractValue<BYTE>(can_data, 72, 8); 
		this->pCanShm->BMS_SWVersionByte4 = this->pCanParse->extractValue<BYTE>(can_data, 80, 8); 
	} break;
	case BMS_3: { 
		UPDATE_AND_LENGTH_LOG(BMS_3_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->Checksum_BMS_3 = this->pCanParse->extractValue<BYTE>(can_data, 0, 8); 
		this->pCanShm->LiveCounter_BMS_3 = this->pCanParse->extractValue<BYTE>(can_data, 8, 4); 
		this->pCanShm->BatteryMAXTemperatureLocation = this->pCanParse->extractValue<BYTE>(can_data, 16, 8); 
		this->pCanShm->BatteryMAXTemperature = this->pCanParse->extractValue<BYTE>(can_data, 24, 8); 
		this->pCanShm->BatteryMINTemperatureLocation = this->pCanParse->extractValue<BYTE>(can_data, 32, 8); 
		this->pCanShm->BatteryMINTemperature = this->pCanParse->extractValue<BYTE>(can_data, 40, 8); 
		this->pCanShm->BatteryInletWaterTemperature = this->pCanParse->extractValue<BYTE>(can_data, 48, 8); 
		this->pCanShm->BatteryOutletWaterTemperature = this->pCanParse->extractValue<BYTE>(can_data, 56, 8); 
		this->pCanShm->BMS_BatteryPackTemperature = this->pCanParse->extractValue<BYTE>(can_data, 64, 8); 
		this->pCanShm->BatteryTemperatureProbeCounts = this->pCanParse->extractValue<BYTE>(can_data, 72, 8); 
		this->pCanShm->BatteryMAXCellVoltageLocation = this->pCanParse->extractValue<BYTE>(can_data, 80, 8); 
		this->pCanShm->BatteryMAXCellVoltage = this->pCanParse->extractValue<WORD>(can_data, 88, 16); 
		this->pCanShm->BatteryMINCellVoltageLocation = this->pCanParse->extractValue<BYTE>(can_data, 104, 8); 
		this->pCanShm->BatteryMINCellVoltage = this->pCanParse->extractValue<WORD>(can_data, 112, 16); 
		this->pCanShm->BatteryAvgCellVoltage = this->pCanParse->extractValue<WORD>(can_data, 128, 16); 
		this->pCanShm->BMS_ChgStaOutputCur = this->pCanParse->extractValue<WORD>(can_data, 144, 10); 
		this->pCanShm->BMS_ChgStaOutputV = this->pCanParse->extractValue<WORD>(can_data, 154, 10); 
		this->pCanShm->BMS_InstantPowerConsumption = this->pCanParse->extractValue<WORD>(can_data, 164, 12); 
		this->pCanShm->InsulationMonitorWarning = this->pCanParse->extractValue<BYTE>(can_data, 178, 2); 
		this->pCanShm->BMS_ChgStaParameterConfigSt = this->pCanParse->extractValue<BYTE>(can_data, 180, 2); 
		this->pCanShm->BMS_ChargeStationStatus = this->pCanParse->extractValue<BYTE>(can_data, 182, 2); 
		this->pCanShm->BMS_RemaingChargeTime = this->pCanParse->extractValue<WORD>(can_data, 184, 10); 
		this->pCanShm->BMS_ChargeStationHandShakeSt = this->pCanParse->extractValue<BYTE>(can_data, 194, 2); 
		this->pCanShm->BMS_BatteryPackSOH = this->pCanParse->extractValue<BYTE>(can_data, 200, 8); 
		this->pCanShm->BMS_BatteryPackSOC = this->pCanParse->extractValue<WORD>(can_data, 208, 10); 
		this->pCanShm->BMS_RemainingEnergyRatio = this->pCanParse->extractValue<WORD>(can_data, 218, 10); 
		this->pCanShm->BMS_BatteryPackSOC_Display = this->pCanParse->extractValue<WORD>(can_data, 229, 10); 
		this->pCanShm->BMS_RemaingHeatTime = this->pCanParse->extractValue<BYTE>(can_data, 240, 5); 
		this->pCanShm->BMS_BatteryChargedEnergy = this->pCanParse->extractValue<BYTE>(can_data, 248, 8); 
		this->pCanShm->BMS_BatteryDischargedEnergy = this->pCanParse->extractValue<BYTE>(can_data, 256, 8); 
		this->pCanShm->BMS_WorkingMode = this->pCanParse->extractValue<BYTE>(can_data, 264, 4); 
		this->pCanShm->BMS_CellPara_04 = this->pCanParse->extractValue<BYTE>(can_data, 348, 1); 
		this->pCanShm->BMS_CellPara_05 = this->pCanParse->extractValue<BYTE>(can_data, 349, 1); 
		this->pCanShm->BMS_CellPara_06 = this->pCanParse->extractValue<BYTE>(can_data, 350, 2); 
		this->pCanShm->BMS_CellPara_07 = this->pCanParse->extractValue<BYTE>(can_data, 352, 8); 
	} break;
	case BMS_4: { 
		UPDATE_AND_LENGTH_LOG(BMS_4_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->Checksum_BMS_4 = this->pCanParse->extractValue<BYTE>(can_data, 0, 8); 
		this->pCanShm->LiveCounter_BMS_4 = this->pCanParse->extractValue<BYTE>(can_data, 8, 4); 
		this->pCanShm->CellBalanceFlg = this->pCanParse->extractValue<BYTE>(can_data, 61, 1); 
		this->pCanShm->BMS_InitialSOCJumpFlag = this->pCanParse->extractValue<BYTE>(can_data, 71, 1); 
		this->pCanShm->BMS_ChargeCorrectSOCFlag = this->pCanParse->extractValue<BYTE>(can_data, 79, 1); 
		this->pCanShm->BMS_CellPara_01 = this->pCanParse->extractValue<WORD>(can_data, 80, 10); 
		this->pCanShm->BMS_CellPara_02 = this->pCanParse->extractValue<WORD>(can_data, 90, 10); 
		this->pCanShm->BMS_CellPara_03 = this->pCanParse->extractValue<WORD>(can_data, 100, 10); 
		this->pCanShm->BMS_CellPara_08 = this->pCanParse->extractValue<BYTE>(can_data, 110, 2); 
		this->pCanShm->InsulationResistor = this->pCanParse->extractValue<WORD>(can_data, 112, 16); 
		this->pCanShm->BMS_CellPara_09 = this->pCanParse->extractValue<BYTE>(can_data, 128, 8); 
		this->pCanShm->BMS_CellPara_10 = this->pCanParse->extractValue<WORD>(can_data, 136, 10); 
	} break;
	case BMS_CellTemp: { 
		UPDATE_AND_LENGTH_LOG(BMS_CellTemp_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->BatteryCellTempValue_01 = this->pCanParse->extractValue<BYTE>(can_data, 0, 8); 
		this->pCanShm->BatteryCellTempValue_02 = this->pCanParse->extractValue<BYTE>(can_data, 8, 8); 
		this->pCanShm->BatteryCellTempValue_03 = this->pCanParse->extractValue<BYTE>(can_data, 16, 8); 
		this->pCanShm->BatteryCellTempValue_04 = this->pCanParse->extractValue<BYTE>(can_data, 24, 8); 
		this->pCanShm->BatteryCellTempValue_05 = this->pCanParse->extractValue<BYTE>(can_data, 32, 8); 
		this->pCanShm->BatteryCellTempValue_06 = this->pCanParse->extractValue<BYTE>(can_data, 40, 8); 
		this->pCanShm->BatteryCellTempValue_07 = this->pCanParse->extractValue<BYTE>(can_data, 48, 8); 
		this->pCanShm->BatteryCellTempValue_08 = this->pCanParse->extractValue<BYTE>(can_data, 56, 8); 
		this->pCanShm->BatteryCellTempValue_09 = this->pCanParse->extractValue<BYTE>(can_data, 64, 8); 
		this->pCanShm->BatteryCellTempValue_10 = this->pCanParse->extractValue<BYTE>(can_data, 72, 8); 
		this->pCanShm->BatteryCellTempValue_11 = this->pCanParse->extractValue<BYTE>(can_data, 80, 8); 
		this->pCanShm->BatteryCellTempValue_12 = this->pCanParse->extractValue<BYTE>(can_data, 88, 8); 
		this->pCanShm->BatteryCellTempValue_13 = this->pCanParse->extractValue<BYTE>(can_data, 96, 8); 
		this->pCanShm->BatteryCellTempValue_14 = this->pCanParse->extractValue<BYTE>(can_data, 104, 8); 
		this->pCanShm->BatteryCellTempValue_15 = this->pCanParse->extractValue<BYTE>(can_data, 112, 8); 
		this->pCanShm->BatteryCellTempValue_16 = this->pCanParse->extractValue<BYTE>(can_data, 120, 8); 
		this->pCanShm->BatteryCellTempValue_17 = this->pCanParse->extractValue<BYTE>(can_data, 128, 8); 
		this->pCanShm->BatteryCellTempValue_18 = this->pCanParse->extractValue<BYTE>(can_data, 136, 8); 
		this->pCanShm->BatteryCellTempValue_19 = this->pCanParse->extractValue<BYTE>(can_data, 144, 8); 
		this->pCanShm->BatteryCellTempValue_20 = this->pCanParse->extractValue<BYTE>(can_data, 152, 8); 
		this->pCanShm->BatteryCellTempValue_21 = this->pCanParse->extractValue<BYTE>(can_data, 160, 8); 
		this->pCanShm->BatteryCellTempValue_22 = this->pCanParse->extractValue<BYTE>(can_data, 168, 8); 
		this->pCanShm->BatteryCellTempValue_23 = this->pCanParse->extractValue<BYTE>(can_data, 176, 8); 
		this->pCanShm->BatteryCellTempValue_24 = this->pCanParse->extractValue<BYTE>(can_data, 184, 8); 
		this->pCanShm->BatteryCellTempValue_25 = this->pCanParse->extractValue<BYTE>(can_data, 192, 8); 
		this->pCanShm->BatteryCellTempValue_26 = this->pCanParse->extractValue<BYTE>(can_data, 200, 8); 
		this->pCanShm->BatteryCellTempValue_27 = this->pCanParse->extractValue<BYTE>(can_data, 208, 8); 
		this->pCanShm->BatteryCellTempValue_28 = this->pCanParse->extractValue<BYTE>(can_data, 216, 8); 
		this->pCanShm->BatteryCellTempValue_29 = this->pCanParse->extractValue<BYTE>(can_data, 224, 8); 
		this->pCanShm->BatteryCellTempValue_30 = this->pCanParse->extractValue<BYTE>(can_data, 232, 8); 
		this->pCanShm->BatteryCellTempValue_31 = this->pCanParse->extractValue<BYTE>(can_data, 240, 8); 
		this->pCanShm->BatteryCellTempValue_32 = this->pCanParse->extractValue<BYTE>(can_data, 248, 8); 
		this->pCanShm->BatteryCellTempValue_33 = this->pCanParse->extractValue<BYTE>(can_data, 256, 8); 
		this->pCanShm->BatteryCellTempValue_34 = this->pCanParse->extractValue<BYTE>(can_data, 264, 8); 
		this->pCanShm->BatteryCellTempValue_35 = this->pCanParse->extractValue<BYTE>(can_data, 272, 8); 
		this->pCanShm->BatteryCellTempValue_36 = this->pCanParse->extractValue<BYTE>(can_data, 280, 8); 
		this->pCanShm->BatteryCellTempValue_37 = this->pCanParse->extractValue<BYTE>(can_data, 288, 8); 
		this->pCanShm->BatteryCellTempValue_38 = this->pCanParse->extractValue<BYTE>(can_data, 296, 8); 
		this->pCanShm->BatteryCellTempValue_39 = this->pCanParse->extractValue<BYTE>(can_data, 304, 8); 
		this->pCanShm->BatteryCellTempValue_40 = this->pCanParse->extractValue<BYTE>(can_data, 312, 8); 
		this->pCanShm->BatteryCellTempValue_41 = this->pCanParse->extractValue<BYTE>(can_data, 320, 8); 
		this->pCanShm->BatteryCellTempValue_42 = this->pCanParse->extractValue<BYTE>(can_data, 328, 8); 
		this->pCanShm->BatteryCellTempValue_43 = this->pCanParse->extractValue<BYTE>(can_data, 336, 8); 
		this->pCanShm->BatteryCellTempValue_44 = this->pCanParse->extractValue<BYTE>(can_data, 344, 8); 
		this->pCanShm->BatteryCellTempValue_45 = this->pCanParse->extractValue<BYTE>(can_data, 352, 8); 
		this->pCanShm->BatteryCellTempValue_46 = this->pCanParse->extractValue<BYTE>(can_data, 360, 8); 
		this->pCanShm->BatteryCellTempValue_47 = this->pCanParse->extractValue<BYTE>(can_data, 368, 8); 
		this->pCanShm->BatteryCellTempValue_48 = this->pCanParse->extractValue<BYTE>(can_data, 376, 8); 
	} break;
	case BMS_CellVoltage1: { 
		UPDATE_AND_LENGTH_LOG(BMS_CellVoltage1_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->BatteryCellVoltageValue_01 = this->pCanParse->extractValue<WORD>(can_data, 8, 14); 
		this->pCanShm->BatteryCellVoltageValue_02 = this->pCanParse->extractValue<WORD>(can_data, 22, 14); 
		this->pCanShm->BatteryCellVoltageValue_03 = this->pCanParse->extractValue<WORD>(can_data, 36, 14); 
		this->pCanShm->BatteryCellVoltageValue_04 = this->pCanParse->extractValue<WORD>(can_data, 50, 14); 
		this->pCanShm->BatteryCellVoltageValue_05 = this->pCanParse->extractValue<WORD>(can_data, 72, 14); 
		this->pCanShm->BatteryCellVoltageValue_06 = this->pCanParse->extractValue<WORD>(can_data, 86, 14); 
		this->pCanShm->BatteryCellVoltageValue_07 = this->pCanParse->extractValue<WORD>(can_data, 100, 14); 
		this->pCanShm->BatteryCellVoltageValue_08 = this->pCanParse->extractValue<WORD>(can_data, 114, 14); 
		this->pCanShm->BatteryCellVoltageValue_09 = this->pCanParse->extractValue<WORD>(can_data, 136, 14); 
		this->pCanShm->BatteryCellVoltageValue_10 = this->pCanParse->extractValue<WORD>(can_data, 150, 14); 
		this->pCanShm->BatteryCellVoltageValue_11 = this->pCanParse->extractValue<WORD>(can_data, 164, 14); 
		this->pCanShm->BatteryCellVoltageValue_12 = this->pCanParse->extractValue<WORD>(can_data, 178, 14); 
		this->pCanShm->BatteryCellVoltageValue_13 = this->pCanParse->extractValue<WORD>(can_data, 200, 14); 
		this->pCanShm->BatteryCellVoltageValue_14 = this->pCanParse->extractValue<WORD>(can_data, 214, 14); 
		this->pCanShm->BatteryCellVoltageValue_15 = this->pCanParse->extractValue<WORD>(can_data, 228, 14); 
		this->pCanShm->BatteryCellVoltageValue_16 = this->pCanParse->extractValue<WORD>(can_data, 242, 14); 
		this->pCanShm->BatteryCellVoltageValue_17 = this->pCanParse->extractValue<WORD>(can_data, 264, 14); 
		this->pCanShm->BatteryCellVoltageValue_18 = this->pCanParse->extractValue<WORD>(can_data, 278, 14); 
		this->pCanShm->BatteryCellVoltageValue_19 = this->pCanParse->extractValue<WORD>(can_data, 292, 14); 
		this->pCanShm->BatteryCellVoltageValue_20 = this->pCanParse->extractValue<WORD>(can_data, 306, 14); 
		this->pCanShm->BatteryCellVoltageValue_21 = this->pCanParse->extractValue<WORD>(can_data, 328, 14); 
		this->pCanShm->BatteryCellVoltageValue_22 = this->pCanParse->extractValue<WORD>(can_data, 342, 14); 
		this->pCanShm->BatteryCellVoltageValue_23 = this->pCanParse->extractValue<WORD>(can_data, 356, 14); 
		this->pCanShm->BatteryCellVoltageValue_24 = this->pCanParse->extractValue<WORD>(can_data, 370, 14); 
		this->pCanShm->BatteryCellVoltageValue_25 = this->pCanParse->extractValue<WORD>(can_data, 392, 14); 
		this->pCanShm->BatteryCellVoltageValue_26 = this->pCanParse->extractValue<WORD>(can_data, 406, 14); 
		this->pCanShm->BatteryCellVoltageValue_27 = this->pCanParse->extractValue<WORD>(can_data, 420, 14); 
		this->pCanShm->BatteryCellVoltageValue_28 = this->pCanParse->extractValue<WORD>(can_data, 434, 14); 
		this->pCanShm->BatteryCellVoltageValue_29 = this->pCanParse->extractValue<WORD>(can_data, 456, 14); 
		this->pCanShm->BatteryCellVoltageValue_30 = this->pCanParse->extractValue<WORD>(can_data, 470, 14); 
		this->pCanShm->BatteryCellVoltageValue_31 = this->pCanParse->extractValue<WORD>(can_data, 484, 14); 
		this->pCanShm->BatteryCellVoltageValue_32 = this->pCanParse->extractValue<WORD>(can_data, 498, 14); 
	} break;
	case BMS_CellVoltage2: { 
		UPDATE_AND_LENGTH_LOG(BMS_CellVoltage2_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->BatteryCellVoltageValue_33 = this->pCanParse->extractValue<WORD>(can_data, 8, 14); 
		this->pCanShm->BatteryCellVoltageValue_34 = this->pCanParse->extractValue<WORD>(can_data, 22, 14); 
		this->pCanShm->BatteryCellVoltageValue_35 = this->pCanParse->extractValue<WORD>(can_data, 36, 14); 
		this->pCanShm->BatteryCellVoltageValue_36 = this->pCanParse->extractValue<WORD>(can_data, 50, 14); 
		this->pCanShm->BatteryCellVoltageValue_37 = this->pCanParse->extractValue<WORD>(can_data, 72, 14); 
		this->pCanShm->BatteryCellVoltageValue_38 = this->pCanParse->extractValue<WORD>(can_data, 86, 14); 
		this->pCanShm->BatteryCellVoltageValue_39 = this->pCanParse->extractValue<WORD>(can_data, 100, 14); 
		this->pCanShm->BatteryCellVoltageValue_40 = this->pCanParse->extractValue<WORD>(can_data, 114, 14); 
		this->pCanShm->BatteryCellVoltageValue_41 = this->pCanParse->extractValue<WORD>(can_data, 136, 14); 
		this->pCanShm->BatteryCellVoltageValue_42 = this->pCanParse->extractValue<WORD>(can_data, 150, 14); 
		this->pCanShm->BatteryCellVoltageValue_43 = this->pCanParse->extractValue<WORD>(can_data, 164, 14); 
		this->pCanShm->BatteryCellVoltageValue_44 = this->pCanParse->extractValue<WORD>(can_data, 178, 14); 
		this->pCanShm->BatteryCellVoltageValue_45 = this->pCanParse->extractValue<WORD>(can_data, 200, 14); 
		this->pCanShm->BatteryCellVoltageValue_46 = this->pCanParse->extractValue<WORD>(can_data, 214, 14); 
		this->pCanShm->BatteryCellVoltageValue_47 = this->pCanParse->extractValue<WORD>(can_data, 228, 14); 
		this->pCanShm->BatteryCellVoltageValue_48 = this->pCanParse->extractValue<WORD>(can_data, 242, 14); 
		this->pCanShm->BatteryCellVoltageValue_49 = this->pCanParse->extractValue<WORD>(can_data, 264, 14); 
		this->pCanShm->BatteryCellVoltageValue_50 = this->pCanParse->extractValue<WORD>(can_data, 278, 14); 
		this->pCanShm->BatteryCellVoltageValue_51 = this->pCanParse->extractValue<WORD>(can_data, 292, 14); 
		this->pCanShm->BatteryCellVoltageValue_52 = this->pCanParse->extractValue<WORD>(can_data, 306, 14); 
		this->pCanShm->BatteryCellVoltageValue_53 = this->pCanParse->extractValue<WORD>(can_data, 328, 14); 
		this->pCanShm->BatteryCellVoltageValue_54 = this->pCanParse->extractValue<WORD>(can_data, 342, 14); 
		this->pCanShm->BatteryCellVoltageValue_55 = this->pCanParse->extractValue<WORD>(can_data, 356, 14); 
		this->pCanShm->BatteryCellVoltageValue_56 = this->pCanParse->extractValue<WORD>(can_data, 370, 14); 
		this->pCanShm->BatteryCellVoltageValue_57 = this->pCanParse->extractValue<WORD>(can_data, 392, 14); 
		this->pCanShm->BatteryCellVoltageValue_58 = this->pCanParse->extractValue<WORD>(can_data, 406, 14); 
		this->pCanShm->BatteryCellVoltageValue_59 = this->pCanParse->extractValue<WORD>(can_data, 420, 14); 
		this->pCanShm->BatteryCellVoltageValue_60 = this->pCanParse->extractValue<WORD>(can_data, 434, 14); 
		this->pCanShm->BatteryCellVoltageValue_61 = this->pCanParse->extractValue<WORD>(can_data, 456, 14); 
		this->pCanShm->BatteryCellVoltageValue_62 = this->pCanParse->extractValue<WORD>(can_data, 470, 14); 
		this->pCanShm->BatteryCellVoltageValue_63 = this->pCanParse->extractValue<WORD>(can_data, 484, 14); 
		this->pCanShm->BatteryCellVoltageValue_64 = this->pCanParse->extractValue<WORD>(can_data, 498, 14); 
	} break;
	case BMS_CellVoltage3: { 
		UPDATE_AND_LENGTH_LOG(BMS_CellVoltage3_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->BatteryCellVoltageValue_65 = this->pCanParse->extractValue<WORD>(can_data, 8, 14); 
		this->pCanShm->BatteryCellVoltageValue_66 = this->pCanParse->extractValue<WORD>(can_data, 22, 14); 
		this->pCanShm->BatteryCellVoltageValue_67 = this->pCanParse->extractValue<WORD>(can_data, 36, 14); 
		this->pCanShm->BatteryCellVoltageValue_68 = this->pCanParse->extractValue<WORD>(can_data, 50, 14); 
		this->pCanShm->BatteryCellVoltageValue_69 = this->pCanParse->extractValue<WORD>(can_data, 72, 14); 
		this->pCanShm->BatteryCellVoltageValue_70 = this->pCanParse->extractValue<WORD>(can_data, 86, 14); 
		this->pCanShm->BatteryCellVoltageValue_71 = this->pCanParse->extractValue<WORD>(can_data, 100, 14); 
		this->pCanShm->BatteryCellVoltageValue_72 = this->pCanParse->extractValue<WORD>(can_data, 114, 14); 
		this->pCanShm->BatteryCellVoltageValue_73 = this->pCanParse->extractValue<WORD>(can_data, 136, 14); 
		this->pCanShm->BatteryCellVoltageValue_74 = this->pCanParse->extractValue<WORD>(can_data, 150, 14); 
		this->pCanShm->BatteryCellVoltageValue_75 = this->pCanParse->extractValue<WORD>(can_data, 164, 14); 
		this->pCanShm->BatteryCellVoltageValue_76 = this->pCanParse->extractValue<WORD>(can_data, 178, 14); 
		this->pCanShm->BatteryCellVoltageValue_77 = this->pCanParse->extractValue<WORD>(can_data, 200, 14); 
		this->pCanShm->BatteryCellVoltageValue_78 = this->pCanParse->extractValue<WORD>(can_data, 214, 14); 
		this->pCanShm->BatteryCellVoltageValue_79 = this->pCanParse->extractValue<WORD>(can_data, 228, 14); 
		this->pCanShm->BatteryCellVoltageValue_80 = this->pCanParse->extractValue<WORD>(can_data, 242, 14); 
		this->pCanShm->BatteryCellVoltageValue_81 = this->pCanParse->extractValue<WORD>(can_data, 264, 14); 
		this->pCanShm->BatteryCellVoltageValue_82 = this->pCanParse->extractValue<WORD>(can_data, 278, 14); 
		this->pCanShm->BatteryCellVoltageValue_83 = this->pCanParse->extractValue<WORD>(can_data, 292, 14); 
		this->pCanShm->BatteryCellVoltageValue_84 = this->pCanParse->extractValue<WORD>(can_data, 306, 14); 
		this->pCanShm->BatteryCellVoltageValue_85 = this->pCanParse->extractValue<WORD>(can_data, 328, 14); 
		this->pCanShm->BatteryCellVoltageValue_86 = this->pCanParse->extractValue<WORD>(can_data, 342, 14); 
		this->pCanShm->BatteryCellVoltageValue_87 = this->pCanParse->extractValue<WORD>(can_data, 356, 14); 
		this->pCanShm->BatteryCellVoltageValue_88 = this->pCanParse->extractValue<WORD>(can_data, 370, 14); 
		this->pCanShm->BatteryCellVoltageValue_89 = this->pCanParse->extractValue<WORD>(can_data, 392, 14); 
		this->pCanShm->BatteryCellVoltageValue_90 = this->pCanParse->extractValue<WORD>(can_data, 406, 14); 
		this->pCanShm->BatteryCellVoltageValue_91 = this->pCanParse->extractValue<WORD>(can_data, 420, 14); 
		this->pCanShm->BatteryCellVoltageValue_92 = this->pCanParse->extractValue<WORD>(can_data, 434, 14); 
		this->pCanShm->BatteryCellVoltageValue_93 = this->pCanParse->extractValue<WORD>(can_data, 456, 14); 
		this->pCanShm->BatteryCellVoltageValue_94 = this->pCanParse->extractValue<WORD>(can_data, 470, 14); 
		this->pCanShm->BatteryCellVoltageValue_95 = this->pCanParse->extractValue<WORD>(can_data, 484, 14); 
		this->pCanShm->BatteryCellVoltageValue_96 = this->pCanParse->extractValue<WORD>(can_data, 498, 14); 
	} break;
	case BMS_CellVoltage4: { 
		UPDATE_AND_LENGTH_LOG(BMS_CellVoltage4_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->BatteryCellVoltageValue_97 = this->pCanParse->extractValue<WORD>(can_data, 8, 14); 
		this->pCanShm->BatteryCellVoltageValue_98 = this->pCanParse->extractValue<WORD>(can_data, 22, 14); 
		this->pCanShm->BatteryCellVoltageValue_99 = this->pCanParse->extractValue<WORD>(can_data, 36, 14); 
		this->pCanShm->BatteryCellVoltageValue_100 = this->pCanParse->extractValue<WORD>(can_data, 50, 14); 
		this->pCanShm->BatteryCellVoltageValue_101 = this->pCanParse->extractValue<WORD>(can_data, 72, 14); 
		this->pCanShm->BatteryCellVoltageValue_102 = this->pCanParse->extractValue<WORD>(can_data, 86, 14); 
		this->pCanShm->BatteryCellVoltageValue_103 = this->pCanParse->extractValue<WORD>(can_data, 100, 14); 
		this->pCanShm->BatteryCellVoltageValue_104 = this->pCanParse->extractValue<WORD>(can_data, 114, 14); 
		this->pCanShm->BatteryCellVoltageValue_105 = this->pCanParse->extractValue<WORD>(can_data, 136, 14); 
		this->pCanShm->BatteryCellVoltageValue_106 = this->pCanParse->extractValue<WORD>(can_data, 150, 14); 
		this->pCanShm->BatteryCellVoltageValue_107 = this->pCanParse->extractValue<WORD>(can_data, 164, 14); 
		this->pCanShm->BatteryCellVoltageValue_108 = this->pCanParse->extractValue<WORD>(can_data, 178, 14); 
		this->pCanShm->BatteryCellVoltageValue_109 = this->pCanParse->extractValue<WORD>(can_data, 200, 14); 
		this->pCanShm->BatteryCellVoltageValue_110 = this->pCanParse->extractValue<WORD>(can_data, 214, 14); 
		this->pCanShm->BatteryCellVoltageValue_111 = this->pCanParse->extractValue<WORD>(can_data, 228, 14); 
		this->pCanShm->BatteryCellVoltageValue_112 = this->pCanParse->extractValue<WORD>(can_data, 242, 14); 
		this->pCanShm->BatteryCellVoltageValue_113 = this->pCanParse->extractValue<WORD>(can_data, 264, 14); 
		this->pCanShm->BatteryCellVoltageValue_114 = this->pCanParse->extractValue<WORD>(can_data, 278, 14); 
		this->pCanShm->BatteryCellVoltageValue_115 = this->pCanParse->extractValue<WORD>(can_data, 292, 14); 
		this->pCanShm->BatteryCellVoltageValue_116 = this->pCanParse->extractValue<WORD>(can_data, 306, 14); 
		this->pCanShm->BatteryCellVoltageValue_117 = this->pCanParse->extractValue<WORD>(can_data, 328, 14); 
		this->pCanShm->BatteryCellVoltageValue_118 = this->pCanParse->extractValue<WORD>(can_data, 342, 14); 
		this->pCanShm->BatteryCellVoltageValue_119 = this->pCanParse->extractValue<WORD>(can_data, 356, 14); 
		this->pCanShm->BatteryCellVoltageValue_120 = this->pCanParse->extractValue<WORD>(can_data, 370, 14); 
		this->pCanShm->BatteryCellVoltageValue_121 = this->pCanParse->extractValue<WORD>(can_data, 392, 14); 
		this->pCanShm->BatteryCellVoltageValue_122 = this->pCanParse->extractValue<WORD>(can_data, 406, 14); 
		this->pCanShm->BatteryCellVoltageValue_123 = this->pCanParse->extractValue<WORD>(can_data, 420, 14); 
		this->pCanShm->BatteryCellVoltageValue_124 = this->pCanParse->extractValue<WORD>(can_data, 434, 14); 
		this->pCanShm->BatteryCellVoltageValue_125 = this->pCanParse->extractValue<WORD>(can_data, 456, 14); 
		this->pCanShm->BatteryCellVoltageValue_126 = this->pCanParse->extractValue<WORD>(can_data, 470, 14); 
		this->pCanShm->BatteryCellVoltageValue_127 = this->pCanParse->extractValue<WORD>(can_data, 484, 14); 
		this->pCanShm->BatteryCellVoltageValue_128 = this->pCanParse->extractValue<WORD>(can_data, 498, 14); 
	} break;
	case BMS_CellVoltage5: { 
		UPDATE_AND_LENGTH_LOG(BMS_CellVoltage5_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->BatteryCellVoltageValue_129 = this->pCanParse->extractValue<WORD>(can_data, 8, 14); 
		this->pCanShm->BatteryCellVoltageValue_130 = this->pCanParse->extractValue<WORD>(can_data, 22, 14); 
		this->pCanShm->BatteryCellVoltageValue_131 = this->pCanParse->extractValue<WORD>(can_data, 36, 14); 
		this->pCanShm->BatteryCellVoltageValue_132 = this->pCanParse->extractValue<WORD>(can_data, 50, 14); 
		this->pCanShm->BatteryCellVoltageValue_133 = this->pCanParse->extractValue<WORD>(can_data, 72, 14); 
		this->pCanShm->BatteryCellVoltageValue_134 = this->pCanParse->extractValue<WORD>(can_data, 86, 14); 
		this->pCanShm->BatteryCellVoltageValue_135 = this->pCanParse->extractValue<WORD>(can_data, 100, 14); 
		this->pCanShm->BatteryCellVoltageValue_136 = this->pCanParse->extractValue<WORD>(can_data, 114, 14); 
		this->pCanShm->BatteryCellVoltageValue_137 = this->pCanParse->extractValue<WORD>(can_data, 136, 14); 
		this->pCanShm->BatteryCellVoltageValue_138 = this->pCanParse->extractValue<WORD>(can_data, 150, 14); 
		this->pCanShm->BatteryCellVoltageValue_139 = this->pCanParse->extractValue<WORD>(can_data, 164, 14); 
		this->pCanShm->BatteryCellVoltageValue_140 = this->pCanParse->extractValue<WORD>(can_data, 178, 14); 
		this->pCanShm->BatteryCellVoltageValue_141 = this->pCanParse->extractValue<WORD>(can_data, 200, 14); 
		this->pCanShm->BatteryCellVoltageValue_142 = this->pCanParse->extractValue<WORD>(can_data, 214, 14); 
		this->pCanShm->BatteryCellVoltageValue_143 = this->pCanParse->extractValue<WORD>(can_data, 228, 14); 
		this->pCanShm->BatteryCellVoltageValue_144 = this->pCanParse->extractValue<WORD>(can_data, 242, 14); 
		this->pCanShm->BatteryCellVoltageValue_145 = this->pCanParse->extractValue<WORD>(can_data, 264, 14); 
		this->pCanShm->BatteryCellVoltageValue_146 = this->pCanParse->extractValue<WORD>(can_data, 278, 14); 
		this->pCanShm->BatteryCellVoltageValue_147 = this->pCanParse->extractValue<WORD>(can_data, 292, 14); 
		this->pCanShm->BatteryCellVoltageValue_148 = this->pCanParse->extractValue<WORD>(can_data, 306, 14); 
		this->pCanShm->BatteryCellVoltageValue_149 = this->pCanParse->extractValue<WORD>(can_data, 328, 14); 
		this->pCanShm->BatteryCellVoltageValue_150 = this->pCanParse->extractValue<WORD>(can_data, 342, 14); 
		this->pCanShm->BatteryCellVoltageValue_151 = this->pCanParse->extractValue<WORD>(can_data, 356, 14); 
		this->pCanShm->BatteryCellVoltageValue_152 = this->pCanParse->extractValue<WORD>(can_data, 370, 14); 
		this->pCanShm->BatteryCellVoltageValue_153 = this->pCanParse->extractValue<WORD>(can_data, 392, 14); 
		this->pCanShm->BatteryCellVoltageValue_154 = this->pCanParse->extractValue<WORD>(can_data, 406, 14); 
		this->pCanShm->BatteryCellVoltageValue_155 = this->pCanParse->extractValue<WORD>(can_data, 420, 14); 
		this->pCanShm->BatteryCellVoltageValue_156 = this->pCanParse->extractValue<WORD>(can_data, 434, 14); 
		this->pCanShm->BatteryCellVoltageValue_157 = this->pCanParse->extractValue<WORD>(can_data, 456, 14); 
		this->pCanShm->BatteryCellVoltageValue_158 = this->pCanParse->extractValue<WORD>(can_data, 470, 14); 
		this->pCanShm->BatteryCellVoltageValue_159 = this->pCanParse->extractValue<WORD>(can_data, 484, 14); 
		this->pCanShm->BatteryCellVoltageValue_160 = this->pCanParse->extractValue<WORD>(can_data, 498, 14); 
	} break;
	case BMS_CellVoltage6: { 
		UPDATE_AND_LENGTH_LOG(BMS_CellVoltage6_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->BatteryCellVoltageValue_161 = this->pCanParse->extractValue<WORD>(can_data, 8, 14); 
		this->pCanShm->BatteryCellVoltageValue_162 = this->pCanParse->extractValue<WORD>(can_data, 22, 14); 
		this->pCanShm->BatteryCellVoltageValue_163 = this->pCanParse->extractValue<WORD>(can_data, 36, 14); 
		this->pCanShm->BatteryCellVoltageValue_164 = this->pCanParse->extractValue<WORD>(can_data, 50, 14); 
		this->pCanShm->BatteryCellVoltageValue_165 = this->pCanParse->extractValue<WORD>(can_data, 72, 14); 
		this->pCanShm->BatteryCellVoltageValue_166 = this->pCanParse->extractValue<WORD>(can_data, 86, 14); 
		this->pCanShm->BatteryCellVoltageValue_167 = this->pCanParse->extractValue<WORD>(can_data, 100, 14); 
		this->pCanShm->BatteryCellVoltageValue_168 = this->pCanParse->extractValue<WORD>(can_data, 114, 14); 
		this->pCanShm->BatteryCellVoltageValue_169 = this->pCanParse->extractValue<WORD>(can_data, 136, 14); 
		this->pCanShm->BatteryCellVoltageValue_170 = this->pCanParse->extractValue<WORD>(can_data, 150, 14); 
		this->pCanShm->BatteryCellVoltageValue_171 = this->pCanParse->extractValue<WORD>(can_data, 164, 14); 
		this->pCanShm->BatteryCellVoltageValue_172 = this->pCanParse->extractValue<WORD>(can_data, 178, 14); 
		this->pCanShm->BatteryCellVoltageValue_173 = this->pCanParse->extractValue<WORD>(can_data, 200, 14); 
		this->pCanShm->BatteryCellVoltageValue_174 = this->pCanParse->extractValue<WORD>(can_data, 214, 14); 
		this->pCanShm->BatteryCellVoltageValue_175 = this->pCanParse->extractValue<WORD>(can_data, 228, 14); 
		this->pCanShm->BatteryCellVoltageValue_176 = this->pCanParse->extractValue<WORD>(can_data, 242, 14); 
		this->pCanShm->BatteryCellVoltageValue_177 = this->pCanParse->extractValue<WORD>(can_data, 264, 14); 
		this->pCanShm->BatteryCellVoltageValue_178 = this->pCanParse->extractValue<WORD>(can_data, 278, 14); 
		this->pCanShm->BatteryCellVoltageValue_179 = this->pCanParse->extractValue<WORD>(can_data, 292, 14); 
		this->pCanShm->BatteryCellVoltageValue_180 = this->pCanParse->extractValue<WORD>(can_data, 306, 14); 
		this->pCanShm->BatteryCellVoltageValue_181 = this->pCanParse->extractValue<WORD>(can_data, 328, 14); 
		this->pCanShm->BatteryCellVoltageValue_182 = this->pCanParse->extractValue<WORD>(can_data, 342, 14); 
		this->pCanShm->BatteryCellVoltageValue_183 = this->pCanParse->extractValue<WORD>(can_data, 356, 14); 
		this->pCanShm->BatteryCellVoltageValue_184 = this->pCanParse->extractValue<WORD>(can_data, 370, 14); 
		this->pCanShm->BatteryCellVoltageValue_185 = this->pCanParse->extractValue<WORD>(can_data, 392, 14); 
		this->pCanShm->BatteryCellVoltageValue_186 = this->pCanParse->extractValue<WORD>(can_data, 406, 14); 
		this->pCanShm->BatteryCellVoltageValue_187 = this->pCanParse->extractValue<WORD>(can_data, 420, 14); 
		this->pCanShm->BatteryCellVoltageValue_188 = this->pCanParse->extractValue<WORD>(can_data, 434, 14); 
		this->pCanShm->BatteryCellVoltageValue_189 = this->pCanParse->extractValue<WORD>(can_data, 456, 14); 
		this->pCanShm->BatteryCellVoltageValue_190 = this->pCanParse->extractValue<WORD>(can_data, 470, 14); 
		this->pCanShm->BatteryCellVoltageValue_191 = this->pCanParse->extractValue<WORD>(can_data, 484, 14); 
		this->pCanShm->BatteryCellVoltageValue_192 = this->pCanParse->extractValue<WORD>(can_data, 498, 14); 
	} break;
	case BMS_CellVoltage7: { 
		UPDATE_AND_LENGTH_LOG(BMS_CellVoltage7_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->BatteryCellVoltageValue_193 = this->pCanParse->extractValue<WORD>(can_data, 8, 14); 
		this->pCanShm->BatteryCellVoltageValue_194 = this->pCanParse->extractValue<WORD>(can_data, 22, 14); 
		this->pCanShm->BatteryCellVoltageValue_195 = this->pCanParse->extractValue<WORD>(can_data, 36, 14); 
		this->pCanShm->BatteryCellVoltageValue_196 = this->pCanParse->extractValue<WORD>(can_data, 50, 14); 
		this->pCanShm->BatteryCellVoltageValue_197 = this->pCanParse->extractValue<WORD>(can_data, 72, 14); 
		this->pCanShm->BatteryCellVoltageValue_198 = this->pCanParse->extractValue<WORD>(can_data, 86, 14); 
		this->pCanShm->BatteryCellVoltageValue_199 = this->pCanParse->extractValue<WORD>(can_data, 100, 14); 
		this->pCanShm->BatteryCellVoltageValue_200 = this->pCanParse->extractValue<WORD>(can_data, 114, 14); 
		this->pCanShm->BatteryCellVoltageValue_201 = this->pCanParse->extractValue<WORD>(can_data, 136, 14); 
		this->pCanShm->BatteryCellVoltageValue_202 = this->pCanParse->extractValue<WORD>(can_data, 150, 14); 
		this->pCanShm->BatteryCellVoltageValue_203 = this->pCanParse->extractValue<WORD>(can_data, 164, 14); 
		this->pCanShm->BatteryCellVoltageValue_204 = this->pCanParse->extractValue<WORD>(can_data, 178, 14); 
		this->pCanShm->BatteryCellVoltageValue_205 = this->pCanParse->extractValue<WORD>(can_data, 200, 14); 
		this->pCanShm->BatteryCellVoltageValue_206 = this->pCanParse->extractValue<WORD>(can_data, 214, 14); 
		this->pCanShm->BatteryCellVoltageValue_207 = this->pCanParse->extractValue<WORD>(can_data, 228, 14); 
		this->pCanShm->BatteryCellVoltageValue_208 = this->pCanParse->extractValue<WORD>(can_data, 242, 14); 
		this->pCanShm->BatteryCellVoltageValue_209 = this->pCanParse->extractValue<WORD>(can_data, 264, 14); 
		this->pCanShm->BatteryCellVoltageValue_210 = this->pCanParse->extractValue<WORD>(can_data, 278, 14); 
		this->pCanShm->BatteryCellVoltageValue_211 = this->pCanParse->extractValue<WORD>(can_data, 292, 14); 
		this->pCanShm->BatteryCellVoltageValue_212 = this->pCanParse->extractValue<WORD>(can_data, 306, 14); 
		this->pCanShm->BatteryCellVoltageValue_213 = this->pCanParse->extractValue<WORD>(can_data, 328, 14); 
		this->pCanShm->BatteryCellVoltageValue_214 = this->pCanParse->extractValue<WORD>(can_data, 342, 14); 
		this->pCanShm->BatteryCellVoltageValue_215 = this->pCanParse->extractValue<WORD>(can_data, 356, 14); 
		this->pCanShm->BatteryCellVoltageValue_216 = this->pCanParse->extractValue<WORD>(can_data, 370, 14); 
		this->pCanShm->BatteryCellVoltageValue_217 = this->pCanParse->extractValue<WORD>(can_data, 392, 14); 
		this->pCanShm->BatteryCellVoltageValue_218 = this->pCanParse->extractValue<WORD>(can_data, 406, 14); 
		this->pCanShm->BatteryCellVoltageValue_219 = this->pCanParse->extractValue<WORD>(can_data, 420, 14); 
		this->pCanShm->BatteryCellVoltageValue_220 = this->pCanParse->extractValue<WORD>(can_data, 434, 14); 
		this->pCanShm->BatteryCellVoltageValue_221 = this->pCanParse->extractValue<WORD>(can_data, 456, 14); 
		this->pCanShm->BatteryCellVoltageValue_222 = this->pCanParse->extractValue<WORD>(can_data, 470, 14); 
		this->pCanShm->BatteryCellVoltageValue_223 = this->pCanParse->extractValue<WORD>(can_data, 484, 14); 
		this->pCanShm->BatteryCellVoltageValue_224 = this->pCanParse->extractValue<WORD>(can_data, 498, 14); 
	} break;
	case BMS_CellVoltage8: { 
		UPDATE_AND_LENGTH_LOG(BMS_CellVoltage8_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->BatteryCellVoltageValue_225 = this->pCanParse->extractValue<WORD>(can_data, 8, 14); 
		this->pCanShm->BatteryCellVoltageValue_226 = this->pCanParse->extractValue<WORD>(can_data, 22, 14); 
		this->pCanShm->BatteryCellVoltageValue_227 = this->pCanParse->extractValue<WORD>(can_data, 36, 14); 
		this->pCanShm->BatteryCellVoltageValue_228 = this->pCanParse->extractValue<WORD>(can_data, 50, 14); 
		this->pCanShm->BatteryCellVoltageValue_229 = this->pCanParse->extractValue<WORD>(can_data, 72, 14); 
		this->pCanShm->BatteryCellVoltageValue_230 = this->pCanParse->extractValue<WORD>(can_data, 86, 14); 
		this->pCanShm->BatteryCellVoltageValue_231 = this->pCanParse->extractValue<WORD>(can_data, 100, 14); 
		this->pCanShm->BatteryCellVoltageValue_232 = this->pCanParse->extractValue<WORD>(can_data, 114, 14); 
		this->pCanShm->BatteryCellVoltageValue_233 = this->pCanParse->extractValue<WORD>(can_data, 136, 14); 
		this->pCanShm->BatteryCellVoltageValue_234 = this->pCanParse->extractValue<WORD>(can_data, 150, 14); 
		this->pCanShm->BatteryCellVoltageValue_235 = this->pCanParse->extractValue<WORD>(can_data, 164, 14); 
		this->pCanShm->BatteryCellVoltageValue_236 = this->pCanParse->extractValue<WORD>(can_data, 178, 14); 
		this->pCanShm->BatteryCellVoltageValue_237 = this->pCanParse->extractValue<WORD>(can_data, 200, 14); 
		this->pCanShm->BatteryCellVoltageValue_238 = this->pCanParse->extractValue<WORD>(can_data, 214, 14); 
		this->pCanShm->BatteryCellVoltageValue_239 = this->pCanParse->extractValue<WORD>(can_data, 228, 14); 
		this->pCanShm->BatteryCellVoltageValue_240 = this->pCanParse->extractValue<WORD>(can_data, 242, 14); 
		this->pCanShm->BatteryCellVoltageValue_241 = this->pCanParse->extractValue<WORD>(can_data, 264, 14); 
		this->pCanShm->BatteryCellVoltageValue_242 = this->pCanParse->extractValue<WORD>(can_data, 278, 14); 
		this->pCanShm->BatteryCellVoltageValue_243 = this->pCanParse->extractValue<WORD>(can_data, 292, 14); 
		this->pCanShm->BatteryCellVoltageValue_244 = this->pCanParse->extractValue<WORD>(can_data, 306, 14); 
		this->pCanShm->BatteryCellVoltageValue_245 = this->pCanParse->extractValue<WORD>(can_data, 328, 14); 
		this->pCanShm->BatteryCellVoltageValue_246 = this->pCanParse->extractValue<WORD>(can_data, 342, 14); 
		this->pCanShm->BatteryCellVoltageValue_247 = this->pCanParse->extractValue<WORD>(can_data, 356, 14); 
		this->pCanShm->BatteryCellVoltageValue_248 = this->pCanParse->extractValue<WORD>(can_data, 370, 14); 
		this->pCanShm->BatteryCellVoltageValue_249 = this->pCanParse->extractValue<WORD>(can_data, 392, 14); 
		this->pCanShm->BatteryCellVoltageValue_250 = this->pCanParse->extractValue<WORD>(can_data, 406, 14); 
		this->pCanShm->BatteryCellVoltageValue_251 = this->pCanParse->extractValue<WORD>(can_data, 420, 14); 
		this->pCanShm->BatteryCellVoltageValue_252 = this->pCanParse->extractValue<WORD>(can_data, 434, 14); 
		this->pCanShm->BatteryCellVoltageValue_253 = this->pCanParse->extractValue<WORD>(can_data, 456, 14); 
		this->pCanShm->BatteryCellVoltageValue_254 = this->pCanParse->extractValue<WORD>(can_data, 470, 14); 
		this->pCanShm->BatteryCellVoltageValue_255 = this->pCanParse->extractValue<WORD>(can_data, 484, 14); 
		this->pCanShm->BatteryCellVoltageValue_256 = this->pCanParse->extractValue<WORD>(can_data, 498, 14); 
	} break;
	case BMS_Charging_1: { 
		UPDATE_AND_LENGTH_LOG(BMS_Charging_1_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->BCL_VoltageNeed_BMS = this->pCanParse->extractValue<WORD>(can_data, 0, 16); 
		this->pCanShm->BCL_CurrentNeed_BMS = this->pCanParse->extractValue<WORD>(can_data, 16, 16); 
		this->pCanShm->BMS_ChargerMode = this->pCanParse->extractValue<BYTE>(can_data, 32, 8); 
		this->pCanShm->BSM_BatteryVoltageAbnormal = this->pCanParse->extractValue<BYTE>(can_data, 40, 2); 
		this->pCanShm->BSM_SOCAbnormal = this->pCanParse->extractValue<BYTE>(can_data, 42, 2); 
		this->pCanShm->BSM_OverCurrentError = this->pCanParse->extractValue<BYTE>(can_data, 44, 2); 
		this->pCanShm->BSM_OverTempError = this->pCanParse->extractValue<BYTE>(can_data, 46, 2); 
		this->pCanShm->BSM_BatteryInsulationError = this->pCanParse->extractValue<BYTE>(can_data, 48, 2); 
		this->pCanShm->BSM_ConnectSt = this->pCanParse->extractValue<BYTE>(can_data, 50, 2); 
		this->pCanShm->BMS_ChargePermission = this->pCanParse->extractValue<BYTE>(can_data, 52, 2); 
		this->pCanShm->CCS_OuputVoltage = this->pCanParse->extractValue<WORD>(can_data, 64, 16); 
		this->pCanShm->CCS_OuputCurrent = this->pCanParse->extractValue<WORD>(can_data, 80, 16); 
		this->pCanShm->CCS_ChargingTime = this->pCanParse->extractValue<WORD>(can_data, 96, 16); 
		this->pCanShm->CCS_ChargePermission = this->pCanParse->extractValue<BYTE>(can_data, 112, 2); 
		this->pCanShm->BST_SuspendReason = this->pCanParse->extractValue<BYTE>(can_data, 120, 8); 
		this->pCanShm->BST_SuspendReason_Fault = this->pCanParse->extractValue<WORD>(can_data, 128, 16); 
		this->pCanShm->BST_SuspendReason_Error = this->pCanParse->extractValue<BYTE>(can_data, 144, 8); 
		this->pCanShm->CST_SuspendReason = this->pCanParse->extractValue<BYTE>(can_data, 152, 8); 
		this->pCanShm->CST_SuspendReason_Fault = this->pCanParse->extractValue<WORD>(can_data, 160, 16); 
		this->pCanShm->CST_SuspendReason_Error = this->pCanParse->extractValue<BYTE>(can_data, 176, 8); 
	} break;
	case BMS_Config: { 
		UPDATE_AND_LENGTH_LOG(BMS_Config_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->BCP_MaxVoltageAllow_SingleCell = this->pCanParse->extractValue<WORD>(can_data, 0, 16); 
		this->pCanShm->BCP_MaxCurrentAllow = this->pCanParse->extractValue<WORD>(can_data, 16, 16); 
		this->pCanShm->BCP_MaxTempAllow = this->pCanParse->extractValue<BYTE>(can_data, 32, 8); 
		this->pCanShm->BRO_BMSReady = this->pCanParse->extractValue<BYTE>(can_data, 40, 8); 
		this->pCanShm->CRO_ChargeStationReady = this->pCanParse->extractValue<BYTE>(can_data, 48, 8); 
		this->pCanShm->CML_MaxOutputV_ChargeStation = this->pCanParse->extractValue<WORD>(can_data, 56, 16); 
		this->pCanShm->CML_MinOutputV_ChargeStation = this->pCanParse->extractValue<WORD>(can_data, 72, 16); 
		this->pCanShm->CML_MaxOutputCur_ChargeStation = this->pCanParse->extractValue<WORD>(can_data, 88, 16); 
		this->pCanShm->CML_MinOutputCur_ChargeStation = this->pCanParse->extractValue<WORD>(can_data, 104, 16); 
		this->pCanShm->CHM_ProtocolVersion = this->pCanParse->extractValue<DWORD>(can_data, 120, 24); 
		this->pCanShm->BHM_MaxChargeVoltage = this->pCanParse->extractValue<WORD>(can_data, 144, 16); 
		this->pCanShm->CRM_ChargeStationNumber = this->pCanParse->extractValue<DWORD>(can_data, 160, 32); 
		this->pCanShm->CRM_ChargeStationAreaCode = this->pCanParse->extractValue<DWORD>(can_data, 192, 24); 
		this->pCanShm->CRM_identification = this->pCanParse->extractValue<BYTE>(can_data, 216, 8); 
	} break;
	case BMS_Diag: { 
		UPDATE_AND_LENGTH_LOG(BMS_Diag_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->Checksum_BMS_Diag = this->pCanParse->extractValue<BYTE>(can_data, 0, 8); 
		this->pCanShm->LiveCounter_BMS_Diag = this->pCanParse->extractValue<BYTE>(can_data, 8, 4); 
		this->pCanShm->F_TemLow = this->pCanParse->extractValue<BYTE>(can_data, 14, 1); 
		this->pCanShm->BMS_F_TherRunaway = this->pCanParse->extractValue<BYTE>(can_data, 22, 1); 
		this->pCanShm->F_CellVolLow = this->pCanParse->extractValue<BYTE>(can_data, 24, 2); 
		this->pCanShm->F_CellVolHigh = this->pCanParse->extractValue<BYTE>(can_data, 26, 2); 
		this->pCanShm->F_SOCHigh = this->pCanParse->extractValue<BYTE>(can_data, 28, 2); 
		this->pCanShm->F_CMCChain = this->pCanParse->extractValue<BYTE>(can_data, 30, 2); 
		this->pCanShm->F_SOCLowCritical = this->pCanParse->extractValue<BYTE>(can_data, 32, 1); 
		this->pCanShm->F_IVTSensor = this->pCanParse->extractValue<BYTE>(can_data, 33, 1); 
		this->pCanShm->F_DCChgCurHigh = this->pCanParse->extractValue<BYTE>(can_data, 35, 1); 
		this->pCanShm->F_OverCharge = this->pCanParse->extractValue<BYTE>(can_data, 36, 2); 
		this->pCanShm->F_SOHLow = this->pCanParse->extractValue<BYTE>(can_data, 38, 1); 
		this->pCanShm->F_DischgCurHigh = this->pCanParse->extractValue<BYTE>(can_data, 39, 1); 
		this->pCanShm->F_ChgCurHigh = this->pCanParse->extractValue<BYTE>(can_data, 40, 1); 
		this->pCanShm->F_BalanceCircuit = this->pCanParse->extractValue<BYTE>(can_data, 41, 1); 
		this->pCanShm->F_CurSensor = this->pCanParse->extractValue<BYTE>(can_data, 42, 1); 
		this->pCanShm->F_InletTempSensor = this->pCanParse->extractValue<BYTE>(can_data, 43, 1); 
		this->pCanShm->F_OutletTempSensor = this->pCanParse->extractValue<BYTE>(can_data, 44, 1); 
		this->pCanShm->F_EEPRead = this->pCanParse->extractValue<BYTE>(can_data, 45, 1); 
		this->pCanShm->F_LVBattVol = this->pCanParse->extractValue<BYTE>(can_data, 46, 1); 
		this->pCanShm->F_Airbag = this->pCanParse->extractValue<BYTE>(can_data, 47, 1); 
		this->pCanShm->F_CellVolSam = this->pCanParse->extractValue<BYTE>(can_data, 48, 1); 
		this->pCanShm->F_ModTempSam = this->pCanParse->extractValue<BYTE>(can_data, 49, 1); 
		this->pCanShm->F_ChgPow = this->pCanParse->extractValue<BYTE>(can_data, 50, 1); 
		this->pCanShm->F_DischgPow = this->pCanParse->extractValue<BYTE>(can_data, 51, 1); 
		this->pCanShm->F_ACDCCur = this->pCanParse->extractValue<BYTE>(can_data, 52, 1); 
		this->pCanShm->F_TherRunaway = this->pCanParse->extractValue<BYTE>(can_data, 53, 1); 
		this->pCanShm->F_CANFail = this->pCanParse->extractValue<BYTE>(can_data, 54, 1); 
		this->pCanShm->F_DCTimeout = this->pCanParse->extractValue<BYTE>(can_data, 55, 1); 
		this->pCanShm->F_HCUMsg = this->pCanParse->extractValue<BYTE>(can_data, 56, 1); 
		this->pCanShm->F_TemHigh = this->pCanParse->extractValue<BYTE>(can_data, 120, 2); 
		this->pCanShm->F_HVBatSysVolLow = this->pCanParse->extractValue<BYTE>(can_data, 122, 2); 
		this->pCanShm->F_HVBatSysVolHigh = this->pCanParse->extractValue<BYTE>(can_data, 124, 2); 
		this->pCanShm->F_CellDevHigh = this->pCanParse->extractValue<BYTE>(can_data, 126, 2); 
		this->pCanShm->F_SOCJump = this->pCanParse->extractValue<BYTE>(can_data, 128, 2); 
		this->pCanShm->F_SOCLow = this->pCanParse->extractValue<BYTE>(can_data, 130, 2); 
		this->pCanShm->F_TempDevHigh = this->pCanParse->extractValue<BYTE>(can_data, 132, 2); 
	} break;
	case BMS_Diag_Req: { 
		UPDATE_AND_LENGTH_LOG(BMS_Diag_Req_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->BMS_Phy_Req_Data = this->pCanParse->extractValue<BYTE>(can_data, 504, 8); 
	} break;
	case BMS_Diag_Resp: { 
		UPDATE_AND_LENGTH_LOG(BMS_Diag_Resp_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->BMS_Phy_Resp_Data = this->pCanParse->extractValue<BYTE>(can_data, 504, 8); 
	} break;
	case BMS_Finish: { 
		UPDATE_AND_LENGTH_LOG(BMS_Finish_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->CSD_OutputPower_ChargeStation = this->pCanParse->extractValue<WORD>(can_data, 0, 16); 
		this->pCanShm->BEM_00Timeout = this->pCanParse->extractValue<BYTE>(can_data, 16, 2); 
		this->pCanShm->BEM_AATimeout = this->pCanParse->extractValue<BYTE>(can_data, 18, 2); 
		this->pCanShm->BEM_CTSCMLTimeout = this->pCanParse->extractValue<BYTE>(can_data, 20, 2); 
		this->pCanShm->BEM_CROTimeout = this->pCanParse->extractValue<BYTE>(can_data, 22, 2); 
		this->pCanShm->BEM_CCSTimeout = this->pCanParse->extractValue<BYTE>(can_data, 24, 2); 
		this->pCanShm->BEM_CSDTimeout = this->pCanParse->extractValue<BYTE>(can_data, 26, 2); 
		this->pCanShm->CEM_BRMTimeout = this->pCanParse->extractValue<BYTE>(can_data, 28, 2); 
		this->pCanShm->CEM_BCPTimeout = this->pCanParse->extractValue<BYTE>(can_data, 30, 2); 
		this->pCanShm->CEM_BROTimeout = this->pCanParse->extractValue<BYTE>(can_data, 32, 2); 
		this->pCanShm->CEM_BCSTimeout = this->pCanParse->extractValue<BYTE>(can_data, 34, 2); 
		this->pCanShm->CEM_BCLTimeout = this->pCanParse->extractValue<BYTE>(can_data, 36, 2); 
		this->pCanShm->CEM_BSTTimeout = this->pCanParse->extractValue<BYTE>(can_data, 38, 2); 
		this->pCanShm->CEM_BSDTimeout = this->pCanParse->extractValue<BYTE>(can_data, 40, 2); 
		this->pCanShm->BEM_CSTTimeout = this->pCanParse->extractValue<BYTE>(can_data, 42, 2); 
	} break;
	case CGW_1: { 
		UPDATE_AND_LENGTH_LOG(CGW_1_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->Checksum_CGW_1 = this->pCanParse->extractValue<BYTE>(can_data, 0, 8); 
		this->pCanShm->LiveCounter_CGW_1 = this->pCanParse->extractValue<BYTE>(can_data, 8, 4); 
		this->pCanShm->CGW_WindowHeatReq_Rear = this->pCanParse->extractValue<BYTE>(can_data, 17, 1); 
		this->pCanShm->CGW_CamFOV_HeatReq = this->pCanParse->extractValue<BYTE>(can_data, 18, 1); 
		this->pCanShm->CGW_LowBeamCmd = this->pCanParse->extractValue<BYTE>(can_data, 19, 1); 
		this->pCanShm->CGW_KeyLocateReq = this->pCanParse->extractValue<BYTE>(can_data, 20, 1); 
		this->pCanShm->CGW_DayRunningLightCmd = this->pCanParse->extractValue<BYTE>(can_data, 21, 1); 
		this->pCanShm->CGW_LogoLightCmd = this->pCanParse->extractValue<BYTE>(can_data, 22, 1); 
		this->pCanShm->CGW_FogBeamCmd = this->pCanParse->extractValue<BYTE>(can_data, 23, 1); 
		this->pCanShm->CGW_LightLevelAdj = this->pCanParse->extractValue<BYTE>(can_data, 24, 3); 
		this->pCanShm->CGW_LuggageDoorCtrCmd = this->pCanParse->extractValue<BYTE>(can_data, 27, 2); 
		this->pCanShm->CGW_WindowHeatReq_Front = this->pCanParse->extractValue<BYTE>(can_data, 29, 1); 
		this->pCanShm->CGW_SteeringWheelHeatReq = this->pCanParse->extractValue<BYTE>(can_data, 30, 2); 
		this->pCanShm->CGW_AllDoorLockReq = this->pCanParse->extractValue<BYTE>(can_data, 32, 2); 
		this->pCanShm->CGW_WiperSwitchCmd_Front = this->pCanParse->extractValue<BYTE>(can_data, 34, 3); 
		this->pCanShm->CGW_WashSwitchCmd_Front = this->pCanParse->extractValue<BYTE>(can_data, 37, 1); 
		this->pCanShm->CGW_HornHonkEnaReq = this->pCanParse->extractValue<BYTE>(can_data, 38, 2); 
		this->pCanShm->CGW_RemoteFindCarCmd = this->pCanParse->extractValue<BYTE>(can_data, 40, 3); 
		this->pCanShm->CGW_TurnLiLongOnOffReq = this->pCanParse->extractValue<BYTE>(can_data, 43, 2); 
		this->pCanShm->CGW_TurningLightFrequency_Ctrl = this->pCanParse->extractValue<BYTE>(can_data, 45, 3); 
		this->pCanShm->CGW_Req_FLWindow = this->pCanParse->extractValue<BYTE>(can_data, 48, 7); 
		this->pCanShm->CGW_Req_FRWindow = this->pCanParse->extractValue<BYTE>(can_data, 56, 7); 
		this->pCanShm->CGW_Req_RLWindow = this->pCanParse->extractValue<BYTE>(can_data, 64, 7); 
		this->pCanShm->CGW_Req_RRWindow = this->pCanParse->extractValue<BYTE>(can_data, 72, 7); 
		this->pCanShm->CGW_FLDoorLockReq = this->pCanParse->extractValue<BYTE>(can_data, 80, 2); 
		this->pCanShm->CGW_FRDoorLockReq = this->pCanParse->extractValue<BYTE>(can_data, 82, 2); 
		this->pCanShm->CGW_RLDoorLockReq = this->pCanParse->extractValue<BYTE>(can_data, 84, 2); 
		this->pCanShm->CGW_RRDoorLockReq = this->pCanParse->extractValue<BYTE>(can_data, 86, 2); 
		this->pCanShm->CGW_FLDoorLockElecReleaseReq = this->pCanParse->extractValue<BYTE>(can_data, 88, 1); 
		this->pCanShm->CGW_FRDoorLockElecReleaseReq = this->pCanParse->extractValue<BYTE>(can_data, 89, 1); 
		this->pCanShm->CGW_RLDoorLockElecReleaseReq = this->pCanParse->extractValue<BYTE>(can_data, 90, 1); 
		this->pCanShm->CGW_RRDoorLockElecReleaseReq = this->pCanParse->extractValue<BYTE>(can_data, 91, 1); 
		this->pCanShm->CGW_FrontPositionLightCmd = this->pCanParse->extractValue<BYTE>(can_data, 97, 1); 
		this->pCanShm->CGW_RearPositionLightCmd = this->pCanParse->extractValue<BYTE>(can_data, 98, 1); 
		this->pCanShm->CGW_ChildSafeLockFunSet_L_Win = this->pCanParse->extractValue<BYTE>(can_data, 100, 2); 
		this->pCanShm->CGW_ChildSafeLockFunSet_R_Win = this->pCanParse->extractValue<BYTE>(can_data, 102, 2); 
		this->pCanShm->CGW_DoorswitchinsidelightSet = this->pCanParse->extractValue<BYTE>(can_data, 104, 2); 
		this->pCanShm->CGW_HornSoundgReq = this->pCanParse->extractValue<BYTE>(can_data, 107, 2); 
		this->pCanShm->CGW_HighBeamCmd = this->pCanParse->extractValue<BYTE>(can_data, 109, 2); 
		this->pCanShm->CGW_HornHonkDutyCyc = this->pCanParse->extractValue<BYTE>(can_data, 112, 7); 
		this->pCanShm->CGW_SeatHeatLevel_RL_Set = this->pCanParse->extractValue<BYTE>(can_data, 121, 3); 
		this->pCanShm->CGW_SeatHeatLevel_RR_Set = this->pCanParse->extractValue<BYTE>(can_data, 124, 3); 
		this->pCanShm->CGW_BackLightBrightnessCmd = this->pCanParse->extractValue<BYTE>(can_data, 128, 8); 
		this->pCanShm->RemoteMode = this->pCanParse->extractValue<BYTE>(can_data, 136, 1); 
		this->pCanShm->CGW_VehicleBackLightCmd = this->pCanParse->extractValue<BYTE>(can_data, 137, 1); 
		this->pCanShm->CGW_SeatHeatLevel_Driver_Set = this->pCanParse->extractValue<BYTE>(can_data, 138, 3); 
		this->pCanShm->CGW_SeatHeatLevel_Passenger_Set = this->pCanParse->extractValue<BYTE>(can_data, 141, 3); 
		this->pCanShm->CGW_SeatVentLevel_Driver_Set = this->pCanParse->extractValue<BYTE>(can_data, 144, 3); 
		this->pCanShm->CGW_SeatVentLevel_Passenger_Set = this->pCanParse->extractValue<BYTE>(can_data, 147, 3); 
		this->pCanShm->CGW_PSCUSeatStopMoveReq = this->pCanParse->extractValue<BYTE>(can_data, 150, 1); 
		this->pCanShm->CGW_HornHonkCycle = this->pCanParse->extractValue<BYTE>(can_data, 152, 8); 
		this->pCanShm->CGW_DSeatReclineMotorReq = this->pCanParse->extractValue<BYTE>(can_data, 160, 7); 
		this->pCanShm->CGW_HornHonkTime = this->pCanParse->extractValue<BYTE>(can_data, 168, 8); 
		this->pCanShm->CGW_DSeatCushionMotorReq = this->pCanParse->extractValue<BYTE>(can_data, 176, 7); 
		this->pCanShm->CGW_DSeatLengthMotorReq = this->pCanParse->extractValue<BYTE>(can_data, 184, 7); 
		this->pCanShm->CGW_DSeatHeightMotorReq = this->pCanParse->extractValue<BYTE>(can_data, 192, 7); 
		this->pCanShm->CGW_PSeatReclineMotorReq = this->pCanParse->extractValue<BYTE>(can_data, 200, 7); 
		this->pCanShm->CGW_PSeatLegrestMotorReq = this->pCanParse->extractValue<BYTE>(can_data, 208, 7); 
		this->pCanShm->CGW_PSeatLengthMotorReq = this->pCanParse->extractValue<BYTE>(can_data, 216, 7); 
		this->pCanShm->CGW_PSeatHeightMotorReq = this->pCanParse->extractValue<BYTE>(can_data, 224, 7); 
		this->pCanShm->CGW_SeatVentLevel_RL_Set = this->pCanParse->extractValue<BYTE>(can_data, 232, 3); 
		this->pCanShm->CGW_SeatVentLevel_RR_Set = this->pCanParse->extractValue<BYTE>(can_data, 235, 3); 
		this->pCanShm->CGW_ChildSafeLockCmd_L_Door = this->pCanParse->extractValue<BYTE>(can_data, 240, 2); 
		this->pCanShm->CGW_ChildSafeLockCmd_R_Door = this->pCanParse->extractValue<BYTE>(can_data, 242, 2); 
		this->pCanShm->CGW_DSCUSeatStopMoveReq = this->pCanParse->extractValue<BYTE>(can_data, 244, 1); 
		this->pCanShm->CGW_DSCUPositionCmd = this->pCanParse->extractValue<BYTE>(can_data, 248, 3); 
		this->pCanShm->CGW_PSCUPositionCmd = this->pCanParse->extractValue<BYTE>(can_data, 251, 3); 
		this->pCanShm->CGW_TurningLightTime_Ctrl = this->pCanParse->extractValue<BYTE>(can_data, 256, 8); 
		this->pCanShm->CGW_EffectivePlayReq = this->pCanParse->extractValue<BYTE>(can_data, 264, 3); 
		this->pCanShm->CGW_EasyInOutFunSet_DSCU = this->pCanParse->extractValue<BYTE>(can_data, 267, 2); 
		this->pCanShm->CGW_EasyInOutFunSet_PSCU = this->pCanParse->extractValue<BYTE>(can_data, 269, 2); 
		this->pCanShm->CGW_PLGHeightReq = this->pCanParse->extractValue<BYTE>(can_data, 272, 7); 
		this->pCanShm->CGW_PLG_MemoryPositionASet = this->pCanParse->extractValue<BYTE>(can_data, 280, 7); 
		this->pCanShm->CGW_LeaveCarLockFunSet = this->pCanParse->extractValue<BYTE>(can_data, 288, 2); 
		this->pCanShm->CGW_NearCarUnlockFunSet = this->pCanParse->extractValue<BYTE>(can_data, 290, 2); 
	} break;
	case CGW_2: { 
		UPDATE_AND_LENGTH_LOG(CGW_2_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->Checksum_CGW_2 = this->pCanParse->extractValue<BYTE>(can_data, 0, 8); 
		this->pCanShm->LiveCounter_CGW_2 = this->pCanParse->extractValue<BYTE>(can_data, 8, 4); 
		this->pCanShm->CGW_PositionLightSt = this->pCanParse->extractValue<BYTE>(can_data, 16, 1); 
		this->pCanShm->CGW_OutsideLightFaultRemind = this->pCanParse->extractValue<BYTE>(can_data, 18, 1); 
		this->pCanShm->CGW_HighBeamIndicatorSt = this->pCanParse->extractValue<BYTE>(can_data, 20, 3); 
		this->pCanShm->CGW_HighBeamAutoSt = this->pCanParse->extractValue<BYTE>(can_data, 23, 1); 
		this->pCanShm->CGW_ExteriorLightInd = this->pCanParse->extractValue<BYTE>(can_data, 24, 3); 
		this->pCanShm->CGW_CamFOV_HeatSt = this->pCanParse->extractValue<BYTE>(can_data, 27, 1); 
		this->pCanShm->CGW_WiperRepairPositionInd = this->pCanParse->extractValue<BYTE>(can_data, 31, 2); 
		this->pCanShm->CGW_RearMirrorFoldFunctionInd = this->pCanParse->extractValue<BYTE>(can_data, 33, 1); 
		this->pCanShm->CGW_LamplanguageSt = this->pCanParse->extractValue<BYTE>(can_data, 34, 1); 
		this->pCanShm->CGW_OutsideRearMirrorHeatSt = this->pCanParse->extractValue<BYTE>(can_data, 35, 1); 
		this->pCanShm->CGW_RLSFlautSt = this->pCanParse->extractValue<BYTE>(can_data, 39, 1); 
		this->pCanShm->CGW_CarLockWindowsCloseFunInd = this->pCanParse->extractValue<BYTE>(can_data, 41, 1); 
		this->pCanShm->CGW_FogLight_RearFunctionInd = this->pCanParse->extractValue<BYTE>(can_data, 42, 1); 
		this->pCanShm->CGW_LogoLightFunctionInd = this->pCanParse->extractValue<BYTE>(can_data, 43, 1); 
		this->pCanShm->CGW_AllWin_AutoCloseResultFb = this->pCanParse->extractValue<BYTE>(can_data, 44, 2); 
		this->pCanShm->CGW_WelcomelightFunctionInd = this->pCanParse->extractValue<BYTE>(can_data, 46, 1); 
		this->pCanShm->CGW_ACAutoSelfDryInd = this->pCanParse->extractValue<BYTE>(can_data, 47, 1); 
		this->pCanShm->CGW_MirrorFoldSt_FL = this->pCanParse->extractValue<BYTE>(can_data, 48, 3); 
		this->pCanShm->CGW_MirrorFoldSt_FR = this->pCanParse->extractValue<BYTE>(can_data, 51, 3); 
		this->pCanShm->CGW_MirrorFoldSt_ALL = this->pCanParse->extractValue<BYTE>(can_data, 58, 3); 
		this->pCanShm->CGW_CenterLockSwitchCtrlResp = this->pCanParse->extractValue<BYTE>(can_data, 61, 2); 
		this->pCanShm->CGW_SteeringWheelHeatSt = this->pCanParse->extractValue<BYTE>(can_data, 63, 1); 
		this->pCanShm->CurrentPosition_SSM_LIN = this->pCanParse->extractValue<BYTE>(can_data, 64, 7); 
		this->pCanShm->Brightness_IR_Driver_LIN = this->pCanParse->extractValue<BYTE>(can_data, 72, 8); 
		this->pCanShm->Brightness_IR_Passenger_LIN = this->pCanParse->extractValue<BYTE>(can_data, 80, 8); 
		this->pCanShm->Brightness_FW_LIN = this->pCanParse->extractValue<WORD>(can_data, 88, 10); 
		this->pCanShm->RainIntensity_LIN = this->pCanParse->extractValue<BYTE>(can_data, 98, 4); 
		this->pCanShm->CGW_LumbarSupportHardButAjTip_D = this->pCanParse->extractValue<BYTE>(can_data, 110, 1); 
		this->pCanShm->CGW_LumbarSupportHardButAjTip_P = this->pCanParse->extractValue<BYTE>(can_data, 111, 1); 
		this->pCanShm->SetSpeed_CGW_EWP1_LIN = this->pCanParse->extractValue<BYTE>(can_data, 112, 8); 
		this->pCanShm->CGW_LeaveCarPosCtrlResult_D = this->pCanParse->extractValue<BYTE>(can_data, 122, 2); 
		this->pCanShm->CGW_LeaveCarPosCtrlResult_P = this->pCanParse->extractValue<BYTE>(can_data, 124, 2); 
		this->pCanShm->CGW_RearWindowHeatingStatus = this->pCanParse->extractValue<BYTE>(can_data, 126, 1); 
		this->pCanShm->CGW_FrontWindowHeatingStatus = this->pCanParse->extractValue<BYTE>(can_data, 127, 1); 
		this->pCanShm->CGW_BackLightBrightnessInd = this->pCanParse->extractValue<BYTE>(can_data, 128, 7); 
		this->pCanShm->Temperature_LIN = this->pCanParse->extractValue<WORD>(can_data, 135, 9); 
		this->pCanShm->CGW_LeaveCarPosTrigConditionSt = this->pCanParse->extractValue<BYTE>(can_data, 144, 1); 
		this->pCanShm->CGW_MirrorIntPivotOutFunInd_L = this->pCanParse->extractValue<BYTE>(can_data, 145, 1); 
		this->pCanShm->CGW_DriverPosTrigConditionSt = this->pCanParse->extractValue<BYTE>(can_data, 146, 1); 
		this->pCanShm->CGW_DriverPosCtrlResult_D = this->pCanParse->extractValue<BYTE>(can_data, 147, 2); 
		this->pCanShm->CGW_DriverPosCtrlResult_P = this->pCanParse->extractValue<BYTE>(can_data, 149, 2); 
		this->pCanShm->CGW_MirrorIntPivotOutFunInd_R = this->pCanParse->extractValue<BYTE>(can_data, 151, 1); 
		this->pCanShm->CGW_LockLightSiginalInd = this->pCanParse->extractValue<BYTE>(can_data, 160, 2); 
		this->pCanShm->CGW_UnLockLightSiginalInd = this->pCanParse->extractValue<BYTE>(can_data, 162, 2); 
		this->pCanShm->CGW_ChargeAVASInd = this->pCanParse->extractValue<BYTE>(can_data, 164, 1); 
		this->pCanShm->MotionSt_SSM_LIN = this->pCanParse->extractValue<BYTE>(can_data, 165, 1); 
		this->pCanShm->SensorMsgCounter_LIN = this->pCanParse->extractValue<BYTE>(can_data, 168, 4); 
		this->pCanShm->LightSignalReady_LIN = this->pCanParse->extractValue<BYTE>(can_data, 172, 1); 
		this->pCanShm->WiperSpeed_LIN = this->pCanParse->extractValue<BYTE>(can_data, 173, 3); 
		this->pCanShm->Splash_LIN = this->pCanParse->extractValue<BYTE>(can_data, 176, 1); 
		this->pCanShm->Light_On_LIN = this->pCanParse->extractValue<BYTE>(can_data, 177, 1); 
		this->pCanShm->Light_On_Invers_LIN = this->pCanParse->extractValue<BYTE>(can_data, 178, 1); 
		this->pCanShm->Twilight_On_LIN = this->pCanParse->extractValue<BYTE>(can_data, 179, 1); 
		this->pCanShm->Twilight_On_Invers_LIN = this->pCanParse->extractValue<BYTE>(can_data, 180, 1); 
		this->pCanShm->RS_Error_LIN = this->pCanParse->extractValue<BYTE>(can_data, 181, 1); 
		this->pCanShm->LS_Error_LIN = this->pCanParse->extractValue<BYTE>(can_data, 182, 1); 
		this->pCanShm->LIN_Error_LIN = this->pCanParse->extractValue<BYTE>(can_data, 183, 1); 
		this->pCanShm->Calibrationstatus_LIN = this->pCanParse->extractValue<BYTE>(can_data, 184, 2); 
		this->pCanShm->CGW_FLSeatComf_Resp = this->pCanParse->extractValue<BYTE>(can_data, 186, 2); 
		this->pCanShm->CGW_FRSeatComf_Resp = this->pCanParse->extractValue<BYTE>(can_data, 188, 2); 
		this->pCanShm->CGW_CarMode = this->pCanParse->extractValue<BYTE>(can_data, 190, 2); 
		this->pCanShm->Brightness_IR_Left_LIN = this->pCanParse->extractValue<BYTE>(can_data, 192, 8); 
		this->pCanShm->CGW_SeatHeatSt_Driver = this->pCanParse->extractValue<BYTE>(can_data, 200, 3); 
		this->pCanShm->CGW_SeatHeatSt_Passenger = this->pCanParse->extractValue<BYTE>(can_data, 203, 3); 
		this->pCanShm->Status_SSM_LIN = this->pCanParse->extractValue<BYTE>(can_data, 206, 2); 
		this->pCanShm->CGW_SeatVentSt_Driver = this->pCanParse->extractValue<BYTE>(can_data, 208, 3); 
		this->pCanShm->CGW_SeatVentSt_Passenger = this->pCanParse->extractValue<BYTE>(can_data, 211, 3); 
		this->pCanShm->ORM_R_PosMemoryCompleted_LIN = this->pCanParse->extractValue<BYTE>(can_data, 214, 2); 
		this->pCanShm->Brightness_IR_Right_LIN = this->pCanParse->extractValue<BYTE>(can_data, 216, 8); 
		this->pCanShm->CGW_D_L_HorizontalPos_Fb = this->pCanParse->extractValue<BYTE>(can_data, 224, 8); 
		this->pCanShm->CGW_D_L_VerticalPos_Fb = this->pCanParse->extractValue<BYTE>(can_data, 232, 8); 
		this->pCanShm->CGW_D_R_HorizontalPos_Fb = this->pCanParse->extractValue<BYTE>(can_data, 240, 8); 
		this->pCanShm->CGW_D_R_VerticalPos_Fb = this->pCanParse->extractValue<BYTE>(can_data, 248, 8); 
		this->pCanShm->CGW_P_L_HorizontalPos_Fb = this->pCanParse->extractValue<BYTE>(can_data, 256, 8); 
		this->pCanShm->CGW_P_L_VerticalPos_Fb = this->pCanParse->extractValue<BYTE>(can_data, 264, 8); 
		this->pCanShm->CGW_P_R_HorizontalPos_Fb = this->pCanParse->extractValue<BYTE>(can_data, 272, 8); 
		this->pCanShm->CGW_P_R_VerticalPos_Fb = this->pCanParse->extractValue<BYTE>(can_data, 280, 8); 
		this->pCanShm->CGW_D_BlowMode_Fb = this->pCanParse->extractValue<BYTE>(can_data, 288, 3); 
		this->pCanShm->CGW_P_BlowMode_Fb = this->pCanParse->extractValue<BYTE>(can_data, 291, 3); 
		this->pCanShm->CGW_D_L_OutletOpenCloseSt = this->pCanParse->extractValue<BYTE>(can_data, 294, 1); 
		this->pCanShm->CGW_D_R_OutletOpenCloseSt = this->pCanParse->extractValue<BYTE>(can_data, 295, 1); 
		this->pCanShm->CGW_P_L_OutletOpenCloseSt = this->pCanParse->extractValue<BYTE>(can_data, 296, 1); 
		this->pCanShm->CGW_P_R_OutletOpenCloseSt = this->pCanParse->extractValue<BYTE>(can_data, 297, 1); 
		this->pCanShm->ORM_R_PosWriteCompleted_LIN = this->pCanParse->extractValue<BYTE>(can_data, 298, 2); 
		this->pCanShm->ORM_L_PosWriteCompleted_LIN = this->pCanParse->extractValue<BYTE>(can_data, 300, 2); 
		this->pCanShm->ORM_L_PosMemoryCompleted_LIN = this->pCanParse->extractValue<BYTE>(can_data, 302, 2); 
		this->pCanShm->ORM_L_HorizontalPosData_LIN = this->pCanParse->extractValue<BYTE>(can_data, 304, 8); 
		this->pCanShm->ORM_L_VerticalPositionData_LIN = this->pCanParse->extractValue<BYTE>(can_data, 312, 8); 
		this->pCanShm->ORM_R_HorizontalPosData_LIN = this->pCanParse->extractValue<BYTE>(can_data, 320, 8); 
		this->pCanShm->ORM_R_VerticalPositionData_LIN = this->pCanParse->extractValue<BYTE>(can_data, 328, 8); 
		this->pCanShm->RespDATA1_ECV1_LIN = this->pCanParse->extractValue<BYTE>(can_data, 336, 8); 
		this->pCanShm->RespDATA1_ECV2_LIN = this->pCanParse->extractValue<BYTE>(can_data, 344, 8); 
		this->pCanShm->Humid_LIN = this->pCanParse->extractValue<BYTE>(can_data, 352, 8); 
		this->pCanShm->DewPointTemperature_LIN = this->pCanParse->extractValue<WORD>(can_data, 360, 11); 
		this->pCanShm->HOD_HandOffDetected_LIN = this->pCanParse->extractValue<BYTE>(can_data, 372, 2); 
		this->pCanShm->HOD_HODSystemError_LIN = this->pCanParse->extractValue<BYTE>(can_data, 374, 1); 
		this->pCanShm->HOD_HODError_LIN = this->pCanParse->extractValue<BYTE>(can_data, 375, 1); 
		this->pCanShm->HOD_CommunicationError_LIN = this->pCanParse->extractValue<BYTE>(can_data, 376, 1); 
		this->pCanShm->HOD_UnderVoltageError_LIN = this->pCanParse->extractValue<BYTE>(can_data, 377, 1); 
		this->pCanShm->HOD_OverVoltageError_LIN = this->pCanParse->extractValue<BYTE>(can_data, 378, 1); 
		this->pCanShm->HOD_MessageContentError_LIN = this->pCanParse->extractValue<BYTE>(can_data, 379, 1); 
		this->pCanShm->HOD_HODError2_LIN = this->pCanParse->extractValue<BYTE>(can_data, 380, 1); 
		this->pCanShm->Brightness_UP_LIN = this->pCanParse->extractValue<WORD>(can_data, 391, 10); 
		this->pCanShm->SystemSt_SSM_LIN = this->pCanParse->extractValue<BYTE>(can_data, 401, 1); 
	} break;
	case CGW_3: { 
		UPDATE_AND_LENGTH_LOG(CGW_3_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->Checksum_CGW_3 = this->pCanParse->extractValue<BYTE>(can_data, 0, 8); 
		this->pCanShm->LiveCounter_CGW_3 = this->pCanParse->extractValue<BYTE>(can_data, 8, 4); 
		this->pCanShm->CGW_RemoteStartFailureReason = this->pCanParse->extractValue<BYTE>(can_data, 184, 4); 
		this->pCanShm->CGW_ExitRemoteModeReason = this->pCanParse->extractValue<BYTE>(can_data, 188, 4); 
		this->pCanShm->CGW_RC_PetModeSet = this->pCanParse->extractValue<BYTE>(can_data, 194, 2); 
		this->pCanShm->CGW_RCF_IGON = this->pCanParse->extractValue<BYTE>(can_data, 196, 2); 
		this->pCanShm->CGW_RCF_IGOFF = this->pCanParse->extractValue<BYTE>(can_data, 198, 2); 
		this->pCanShm->CGW_RS_ChargeLimitSet = this->pCanParse->extractValue<BYTE>(can_data, 200, 7); 
		this->pCanShm->CGW_RemoteIGOffFailureReason = this->pCanParse->extractValue<BYTE>(can_data, 208, 2); 
		this->pCanShm->CGW_RC_AllDoorLockReq = this->pCanParse->extractValue<BYTE>(can_data, 214, 2); 
		this->pCanShm->CGW_RC_LuggageDoorLock = this->pCanParse->extractValue<BYTE>(can_data, 216, 2); 
	} break;
	case CGW_4: { 
		UPDATE_AND_LENGTH_LOG(CGW_4_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->CGW_VIN1 = this->pCanParse->extractValue<LLWORD>(can_data, 0, 64); 
		this->pCanShm->CGW_VIN2 = this->pCanParse->extractValue<LLWORD>(can_data, 64, 64); 
		this->pCanShm->CGW_VIN3 = this->pCanParse->extractValue<BYTE>(can_data, 128, 8); 
	} break;
	case CGW_5: { 
		UPDATE_AND_LENGTH_LOG(CGW_5_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->Checksum_CGW_5 = this->pCanParse->extractValue<BYTE>(can_data, 0, 8); 
		this->pCanShm->LiveCounter_CGW_5 = this->pCanParse->extractValue<BYTE>(can_data, 8, 4); 
		this->pCanShm->CGW_Rhythmiclight_PWM1 = this->pCanParse->extractValue<BYTE>(can_data, 16, 3); 
		this->pCanShm->CGW_Rhythmiclight_PWM2 = this->pCanParse->extractValue<BYTE>(can_data, 19, 3); 
	} break;
	case CGW_Diag_Req: { 
		UPDATE_AND_LENGTH_LOG(CGW_Diag_Req_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->CGW_Phy_Req_Data = this->pCanParse->extractValue<BYTE>(can_data, 504, 8); 
	} break;
	case CGW_Diag_Resp: { 
		UPDATE_AND_LENGTH_LOG(CGW_Diag_Resp_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->CGW_Phy_Resp_Data = this->pCanParse->extractValue<BYTE>(can_data, 504, 8); 
	} break;
	case Charger_1: { 
		UPDATE_AND_LENGTH_LOG(Charger_1_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->Checksum_Charger_1 = this->pCanParse->extractValue<BYTE>(can_data, 0, 8); 
		this->pCanShm->LiveCounter_Charger_1 = this->pCanParse->extractValue<BYTE>(can_data, 8, 4); 
		this->pCanShm->Charger_DCVOLTAGE = this->pCanParse->extractValue<WORD>(can_data, 16, 10); 
		this->pCanShm->Charger_Status = this->pCanParse->extractValue<BYTE>(can_data, 26, 3); 
		this->pCanShm->Charger_CPStatus = this->pCanParse->extractValue<BYTE>(can_data, 30, 2); 
		this->pCanShm->Charger_DCCURRENT = this->pCanParse->extractValue<WORD>(can_data, 32, 10); 
		this->pCanShm->ACChargingPortLockStatus = this->pCanParse->extractValue<BYTE>(can_data, 42, 1); 
		this->pCanShm->Charger_ACSupply_Status = this->pCanParse->extractValue<BYTE>(can_data, 44, 2); 
		this->pCanShm->Charger_Temperature = this->pCanParse->extractValue<BYTE>(can_data, 48, 8); 
		this->pCanShm->Charger_MaxOutputDCPower = this->pCanParse->extractValue<BYTE>(can_data, 56, 8); 
		this->pCanShm->Charger_ACVoltage = this->pCanParse->extractValue<WORD>(can_data, 68, 10); 
		this->pCanShm->Charger_ACCurrent = this->pCanParse->extractValue<WORD>(can_data, 80, 10); 
		this->pCanShm->Charger_ACPhase = this->pCanParse->extractValue<BYTE>(can_data, 95, 1); 
		this->pCanShm->Charger_ACpower = this->pCanParse->extractValue<BYTE>(can_data, 96, 8); 
		this->pCanShm->CP_PWMDuty = this->pCanParse->extractValue<BYTE>(can_data, 104, 8); 
		this->pCanShm->CP_Frequence = this->pCanParse->extractValue<BYTE>(can_data, 112, 8); 
	} break;
	case compressor_1: { 
		UPDATE_AND_LENGTH_LOG(compressor_1_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->SoftwareVersion = this->pCanParse->extractValue<WORD>(can_data, 0, 16); 
		this->pCanShm->CompressorVoltage = this->pCanParse->extractValue<WORD>(can_data, 16, 16); 
		this->pCanShm->CompressorCurrent = this->pCanParse->extractValue<WORD>(can_data, 32, 16); 
		this->pCanShm->CompressorPower = this->pCanParse->extractValue<WORD>(can_data, 48, 16); 
		this->pCanShm->CompressorTemp = this->pCanParse->extractValue<BYTE>(can_data, 64, 8); 
		this->pCanShm->CurrentSensorFault = this->pCanParse->extractValue<BYTE>(can_data, 72, 1); 
		this->pCanShm->MotorStartFault = this->pCanParse->extractValue<BYTE>(can_data, 73, 1); 
		this->pCanShm->ShortCircuitFault = this->pCanParse->extractValue<BYTE>(can_data, 74, 1); 
		this->pCanShm->OverVoltage = this->pCanParse->extractValue<BYTE>(can_data, 80, 1); 
		this->pCanShm->UnderVoltage = this->pCanParse->extractValue<BYTE>(can_data, 81, 1); 
		this->pCanShm->InverterUnderTemp = this->pCanParse->extractValue<BYTE>(can_data, 82, 1); 
		this->pCanShm->InverterOverTemp = this->pCanParse->extractValue<BYTE>(can_data, 83, 1); 
		this->pCanShm->CANCommunicationError = this->pCanParse->extractValue<BYTE>(can_data, 84, 1); 
		this->pCanShm->MotorCurrentOverCurrent = this->pCanParse->extractValue<BYTE>(can_data, 85, 1); 
		this->pCanShm->CompressorInitialize = this->pCanParse->extractValue<BYTE>(can_data, 88, 1); 
		this->pCanShm->CompressorStandby = this->pCanParse->extractValue<BYTE>(can_data, 89, 1); 
		this->pCanShm->CompressorOperation = this->pCanParse->extractValue<BYTE>(can_data, 90, 1); 
		this->pCanShm->CompressorWaitFault = this->pCanParse->extractValue<BYTE>(can_data, 91, 1); 
		this->pCanShm->CompressorSleepFault = this->pCanParse->extractValue<BYTE>(can_data, 92, 1); 
		this->pCanShm->CompressorFault = this->pCanParse->extractValue<BYTE>(can_data, 93, 1); 
		this->pCanShm->CompressorSpeed = this->pCanParse->extractValue<WORD>(can_data, 96, 16); 
	} break;
	case Compressor_Diag_Req: { 
		UPDATE_AND_LENGTH_LOG(Compressor_Diag_Req_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->Compressor_Phy_Req_Data = this->pCanParse->extractValue<BYTE>(can_data, 504, 8); 
	} break;
	case Compressor_Diag_Resp: { 
		UPDATE_AND_LENGTH_LOG(Compressor_Diag_Resp_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->Compressor_Phy_Resp_Data = this->pCanParse->extractValue<BYTE>(can_data, 504, 8); 
	} break;
	case CSC_1: { 
		UPDATE_AND_LENGTH_LOG(CSC_1_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->CruiseMainSwitch = this->pCanParse->extractValue<BYTE>(can_data, 16, 1); 
		this->pCanShm->CruiseCancelSwitch = this->pCanParse->extractValue<BYTE>(can_data, 17, 1); 
		this->pCanShm->SetOrDecreaseSpeedSwitch = this->pCanParse->extractValue<BYTE>(can_data, 18, 1); 
		this->pCanShm->ResumeOIncreaseSpeedSwitch = this->pCanParse->extractValue<BYTE>(can_data, 19, 1); 
		this->pCanShm->IncreaseDistanceSwitch = this->pCanParse->extractValue<BYTE>(can_data, 20, 1); 
		this->pCanShm->DecreaseDistanceSwitch = this->pCanParse->extractValue<BYTE>(can_data, 21, 1); 
		this->pCanShm->CruiseSwitchErrorSt = this->pCanParse->extractValue<BYTE>(can_data, 23, 1); 
	} break;
	case DCDC_1: { 
		UPDATE_AND_LENGTH_LOG(DCDC_1_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->Checksum_DCDC_1 = this->pCanParse->extractValue<BYTE>(can_data, 0, 8); 
		this->pCanShm->LiveCounter_DCDC_1 = this->pCanParse->extractValue<BYTE>(can_data, 8, 4); 
		this->pCanShm->DCDC_OutputCurrent = this->pCanParse->extractValue<WORD>(can_data, 16, 10); 
		this->pCanShm->DCDC_Status = this->pCanParse->extractValue<BYTE>(can_data, 26, 2); 
		this->pCanShm->DCDC_OverCurrentError = this->pCanParse->extractValue<BYTE>(can_data, 28, 1); 
		this->pCanShm->DCDC_LowVoltageError = this->pCanParse->extractValue<BYTE>(can_data, 29, 1); 
		this->pCanShm->DCDC_OutputVoltage = this->pCanParse->extractValue<BYTE>(can_data, 32, 8); 
		this->pCanShm->DCDC_InputCurrent = this->pCanParse->extractValue<BYTE>(can_data, 40, 8); 
		this->pCanShm->DCDC_Temperature = this->pCanParse->extractValue<BYTE>(can_data, 48, 8); 
		this->pCanShm->DCDC_InputVoltage = this->pCanParse->extractValue<WORD>(can_data, 56, 10); 
		this->pCanShm->DCDC_DTC = this->pCanParse->extractValue<BYTE>(can_data, 72, 8); 
		this->pCanShm->Charger_DTC = this->pCanParse->extractValue<BYTE>(can_data, 80, 8); 
	} break;
	case DCDC_Diag_Req: { 
		UPDATE_AND_LENGTH_LOG(DCDC_Diag_Req_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->DCDC_Phy_Req_Data = this->pCanParse->extractValue<BYTE>(can_data, 504, 8); 
	} break;
	case DCDC_Diag_Resp: { 
		UPDATE_AND_LENGTH_LOG(DCDC_Diag_Resp_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->DCDC_Phy_Resp_Data = this->pCanParse->extractValue<BYTE>(can_data, 504, 8); 
	} break;
	case DDCU_1: { 
		UPDATE_AND_LENGTH_LOG(DDCU_1_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->CurrentPosition_FLWin = this->pCanParse->extractValue<BYTE>(can_data, 16, 7); 
		this->pCanShm->DoorSt_Driver = this->pCanParse->extractValue<BYTE>(can_data, 23, 1); 
		this->pCanShm->DoorLockSt_FL = this->pCanParse->extractValue<BYTE>(can_data, 24, 2); 
		this->pCanShm->DoorLockSt_RL = this->pCanParse->extractValue<BYTE>(can_data, 38, 2); 
		this->pCanShm->CurrentPosition_RLWin = this->pCanParse->extractValue<BYTE>(can_data, 40, 7); 
		this->pCanShm->DoorSt_RL = this->pCanParse->extractValue<BYTE>(can_data, 47, 1); 
		this->pCanShm->DoorWindowWorkingSt_RL = this->pCanParse->extractValue<BYTE>(can_data, 52, 3); 
		this->pCanShm->ElectricSuctionDoorFunInd_FL = this->pCanParse->extractValue<BYTE>(can_data, 56, 1); 
		this->pCanShm->ElectricSuctionDoorFunInd_RL = this->pCanParse->extractValue<BYTE>(can_data, 57, 1); 
		this->pCanShm->DoorWindowWorkingSt_FL = this->pCanParse->extractValue<BYTE>(can_data, 58, 3); 
		this->pCanShm->ElectricSuctionDoorLockFaultSt_FL = this->pCanParse->extractValue<BYTE>(can_data, 61, 1); 
		this->pCanShm->ElectricSuctionDoorLockFaultSt_RL = this->pCanParse->extractValue<BYTE>(can_data, 62, 1); 
		this->pCanShm->DoorLockFaultSt_FL = this->pCanParse->extractValue<BYTE>(can_data, 63, 1); 
		this->pCanShm->DoorLockFaultSt_RL = this->pCanParse->extractValue<BYTE>(can_data, 64, 1); 
		this->pCanShm->WindowProtectedSt_FL = this->pCanParse->extractValue<BYTE>(can_data, 65, 1); 
		this->pCanShm->WindowProtectedSt_RL = this->pCanParse->extractValue<BYTE>(can_data, 66, 1); 
	} break;
	case Diag_Fun_Req: { 
		UPDATE_AND_LENGTH_LOG(Diag_Fun_Req_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->Diag_Fun_Req_Data = this->pCanParse->extractValue<BYTE>(can_data, 504, 8); 
	} break;
	case DMS_1: { 
		UPDATE_AND_LENGTH_LOG(DMS_1_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->Checksum_DMS_1 = this->pCanParse->extractValue<BYTE>(can_data, 0, 8); 
		this->pCanShm->LiveCounter_DMS_1 = this->pCanParse->extractValue<BYTE>(can_data, 8, 4); 
		this->pCanShm->DMS_TCUModeChangeCmd = this->pCanParse->extractValue<BYTE>(can_data, 16, 4); 
		this->pCanShm->DMS_EMSModeChangeCmd = this->pCanParse->extractValue<BYTE>(can_data, 20, 3); 
		this->pCanShm->ShowCarmode = this->pCanParse->extractValue<BYTE>(can_data, 23, 1); 
		this->pCanShm->DMS_ESCModeChangeCmd = this->pCanParse->extractValue<BYTE>(can_data, 24, 4); 
		this->pCanShm->DMS_EPSModeChangeCmd = this->pCanParse->extractValue<BYTE>(can_data, 28, 2); 
		this->pCanShm->DMS_EPBSwitchCmd = this->pCanParse->extractValue<BYTE>(can_data, 30, 2); 
		this->pCanShm->BrakePedalModeCmd = this->pCanParse->extractValue<BYTE>(can_data, 32, 2); 
		this->pCanShm->DMS_TrailerModeReq = this->pCanParse->extractValue<BYTE>(can_data, 34, 2); 
		this->pCanShm->DMS_VehicleModeInfo = this->pCanParse->extractValue<BYTE>(can_data, 36, 4); 
		this->pCanShm->DMS_VCUModeChangeCmd = this->pCanParse->extractValue<BYTE>(can_data, 40, 3); 
		this->pCanShm->DMS_ErrorStatus = this->pCanParse->extractValue<BYTE>(can_data, 43, 1); 
		this->pCanShm->DMSndividualMode_EMSTCUESP = this->pCanParse->extractValue<BYTE>(can_data, 44, 3); 
		this->pCanShm->DMS_ModeChangeInProcess = this->pCanParse->extractValue<BYTE>(can_data, 47, 1); 
		this->pCanShm->DMS_MainMode = this->pCanParse->extractValue<BYTE>(can_data, 48, 4); 
		this->pCanShm->DMS_TargetVehicleMode = this->pCanParse->extractValue<BYTE>(can_data, 52, 4); 
		this->pCanShm->DMS_TipInfo = this->pCanParse->extractValue<BYTE>(can_data, 56, 4); 
		this->pCanShm->DMSndividualMode_EPS = this->pCanParse->extractValue<BYTE>(can_data, 60, 2); 
		this->pCanShm->DMS_HCUIndividualMode_Accel = this->pCanParse->extractValue<BYTE>(can_data, 64, 3); 
		this->pCanShm->DMS_HCUIndividualMode_SlipEnerRec = this->pCanParse->extractValue<BYTE>(can_data, 67, 3); 
		this->pCanShm->DMS_HCUIndividualModeChangeCmd_Accel = this->pCanParse->extractValue<BYTE>(can_data, 72, 3); 
		this->pCanShm->DMS_HCUIndividualModeChangeCmd_SlipEnerRec = this->pCanParse->extractValue<BYTE>(can_data, 75, 3); 
		this->pCanShm->CarFuncMode_NOIGOFF = this->pCanParse->extractValue<BYTE>(can_data, 78, 1); 
		this->pCanShm->PetMode = this->pCanParse->extractValue<BYTE>(can_data, 80, 1); 
		this->pCanShm->CampingMode = this->pCanParse->extractValue<BYTE>(can_data, 81, 1); 
		this->pCanShm->WashCarMode = this->pCanParse->extractValue<BYTE>(can_data, 82, 1); 
		this->pCanShm->ShortRestMode = this->pCanParse->extractValue<BYTE>(can_data, 83, 1); 
		this->pCanShm->IntelligentSceneMode = this->pCanParse->extractValue<BYTE>(can_data, 84, 1); 
		this->pCanShm->ExtremeEnergySavingMode = this->pCanParse->extractValue<BYTE>(can_data, 85, 1); 
	} break;
	case DP_1: { 
		UPDATE_AND_LENGTH_LOG(DP_1_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->EngineISSSwitch = this->pCanParse->extractValue<BYTE>(can_data, 16, 1); 
		this->pCanShm->DP_LDWLDPSwitch = this->pCanParse->extractValue<BYTE>(can_data, 17, 2); 
	} break;
	case DSCU_1: { 
		UPDATE_AND_LENGTH_LOG(DSCU_1_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->CurrentPosition_DriverSeat_LengthMotor = this->pCanParse->extractValue<BYTE>(can_data, 16, 7); 
		this->pCanShm->CurrentPosition_DriverSeat_HeightMotor = this->pCanParse->extractValue<BYTE>(can_data, 24, 7); 
		this->pCanShm->CurrentPosition_DriverSeat_ReclineMotor = this->pCanParse->extractValue<BYTE>(can_data, 32, 7); 
		this->pCanShm->CurrentPosition_DriverSeat_CushionMotor = this->pCanParse->extractValue<BYTE>(can_data, 40, 7); 
		this->pCanShm->OneClickComfortEnjoy_Hard_D = this->pCanParse->extractValue<BYTE>(can_data, 70, 2); 
		this->pCanShm->EasyInOutFunInd_DSCU = this->pCanParse->extractValue<BYTE>(can_data, 111, 1); 
		this->pCanShm->ErrorWarning_DSCU = this->pCanParse->extractValue<BYTE>(can_data, 119, 1); 
		this->pCanShm->DSCUMemorizePosInd = this->pCanParse->extractValue<BYTE>(can_data, 160, 3); 
		this->pCanShm->DSCUPositionSt = this->pCanParse->extractValue<BYTE>(can_data, 163, 3); 
		this->pCanShm->LeaveCarPosTrigConditionSt = this->pCanParse->extractValue<BYTE>(can_data, 166, 1); 
		this->pCanShm->DriverPosTrigConditionSt = this->pCanParse->extractValue<BYTE>(can_data, 167, 1); 
		this->pCanShm->DSCUPosUpdateSt = this->pCanParse->extractValue<BYTE>(can_data, 168, 3); 
		this->pCanShm->DSCUMovementSt = this->pCanParse->extractValue<BYTE>(can_data, 174, 2); 
		this->pCanShm->DSCUEasyInOutPopWin = this->pCanParse->extractValue<BYTE>(can_data, 176, 1); 
		this->pCanShm->DSCUPosSelectedSt = this->pCanParse->extractValue<BYTE>(can_data, 177, 3); 
	} break;
	case DSCU_Diag_Req: { 
		UPDATE_AND_LENGTH_LOG(DSCU_Diag_Req_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->DSCU_Phy_Req_Data = this->pCanParse->extractValue<BYTE>(can_data, 504, 8); 
	} break;
	case DSCU_Diag_Resp: { 
		UPDATE_AND_LENGTH_LOG(DSCU_Diag_Resp_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->DSCU_Phy_Resp_Data = this->pCanParse->extractValue<BYTE>(can_data, 504, 8); 
	} break;
	case EEM_2: { 
		UPDATE_AND_LENGTH_LOG(EEM_2_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->Checksum_EEM_2 = this->pCanParse->extractValue<BYTE>(can_data, 0, 8); 
		this->pCanShm->LiveCounter_EEM_2 = this->pCanParse->extractValue<BYTE>(can_data, 8, 4); 
		this->pCanShm->EEM_DCDCLVOutputVoltageRequest = this->pCanParse->extractValue<BYTE>(can_data, 16, 8); 
		this->pCanShm->EEM_DCDCLVOutputRequest = this->pCanParse->extractValue<BYTE>(can_data, 24, 1); 
		this->pCanShm->EEM_DCDCStatus = this->pCanParse->extractValue<BYTE>(can_data, 25, 3); 
		this->pCanShm->EEM_DCDCModeControl = this->pCanParse->extractValue<BYTE>(can_data, 28, 2); 
		this->pCanShm->EEM_DCDCLVOutputCurrentLimit = this->pCanParse->extractValue<WORD>(can_data, 32, 9); 
	} break;
	case EGSM_1: { 
		UPDATE_AND_LENGTH_LOG(EGSM_1_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->Checksum_EGSM_1 = this->pCanParse->extractValue<BYTE>(can_data, 0, 8); 
		this->pCanShm->LiveCounter_EGSM_1 = this->pCanParse->extractValue<BYTE>(can_data, 8, 4); 
		this->pCanShm->EGSM_ParkButton = this->pCanParse->extractValue<BYTE>(can_data, 16, 1); 
		this->pCanShm->EGSM_ParkButtonErrorSt = this->pCanParse->extractValue<BYTE>(can_data, 17, 1); 
		this->pCanShm->EGSM_LeverPositionSwErrorSt = this->pCanParse->extractValue<BYTE>(can_data, 23, 1); 
		this->pCanShm->EGSM_LeverPosition = this->pCanParse->extractValue<BYTE>(can_data, 24, 3); 
		this->pCanShm->EGSM_ErrorStatus = this->pCanParse->extractValue<BYTE>(can_data, 27, 1); 
	} break;
	case EMS_1: { 
		UPDATE_AND_LENGTH_LOG(EMS_1_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->Checksum_EMS_1 = this->pCanParse->extractValue<BYTE>(can_data, 0, 8); 
		this->pCanShm->LiveCounter_EMS_1 = this->pCanParse->extractValue<BYTE>(can_data, 8, 4); 
		this->pCanShm->ActualNetTorq = this->pCanParse->extractValue<WORD>(can_data, 12, 12); 
		this->pCanShm->MaximumTorq = this->pCanParse->extractValue<WORD>(can_data, 24, 12); 
		this->pCanShm->MinimumTorq = this->pCanParse->extractValue<WORD>(can_data, 36, 12); 
		this->pCanShm->TorqLosses = this->pCanParse->extractValue<WORD>(can_data, 48, 10); 
		this->pCanShm->EngineSpeed = this->pCanParse->extractValue<WORD>(can_data, 88, 16); 
		this->pCanShm->TargetIdleSpeed = this->pCanParse->extractValue<BYTE>(can_data, 104, 8); 
		this->pCanShm->EngineSt = this->pCanParse->extractValue<BYTE>(can_data, 112, 3); 
		this->pCanShm->FuelCutoffSt = this->pCanParse->extractValue<BYTE>(can_data, 126, 1); 
	} break;
	case EMS_2: { 
		UPDATE_AND_LENGTH_LOG(EMS_2_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->Checksum_EMS_2 = this->pCanParse->extractValue<BYTE>(can_data, 0, 8); 
		this->pCanShm->LiveCounter_EMS_2 = this->pCanParse->extractValue<BYTE>(can_data, 8, 4); 
		this->pCanShm->FuelConsumptionInst = this->pCanParse->extractValue<WORD>(can_data, 16, 16); 
		this->pCanShm->SVSInfo = this->pCanParse->extractValue<BYTE>(can_data, 32, 1); 
		this->pCanShm->MILInfo = this->pCanParse->extractValue<BYTE>(can_data, 33, 1); 
		this->pCanShm->EngineOilPressureWarning = this->pCanParse->extractValue<BYTE>(can_data, 36, 1); 
		this->pCanShm->RelativeAirCharge = this->pCanParse->extractValue<BYTE>(can_data, 40, 8); 
		this->pCanShm->EngineTemp = this->pCanParse->extractValue<BYTE>(can_data, 48, 8); 
		this->pCanShm->DrivingCycle = this->pCanParse->extractValue<BYTE>(can_data, 68, 1); 
		this->pCanShm->WarmUpCycle = this->pCanParse->extractValue<BYTE>(can_data, 80, 1); 
		this->pCanShm->PFCCFlag = this->pCanParse->extractValue<BYTE>(can_data, 81, 1); 
		this->pCanShm->HighpressureTankPortUnlockPermission = this->pCanParse->extractValue<BYTE>(can_data, 99, 1); 
	} break;
	case EMS_Diag_Req: { 
		UPDATE_AND_LENGTH_LOG(EMS_Diag_Req_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->EMS_Phy_Req_Data = this->pCanParse->extractValue<BYTE>(can_data, 504, 8); 
	} break;
	case EMS_Diag_Resp: { 
		UPDATE_AND_LENGTH_LOG(EMS_Diag_Resp_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->EMS_Phy_Resp_Data = this->pCanParse->extractValue<BYTE>(can_data, 504, 8); 
	} break;
	case EPB_1: { 
		UPDATE_AND_LENGTH_LOG(EPB_1_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->Checksum_EPB_1 = this->pCanParse->extractValue<BYTE>(can_data, 0, 8); 
		this->pCanShm->LiveCounter_EPB_1 = this->pCanParse->extractValue<BYTE>(can_data, 8, 4); 
		this->pCanShm->EPB_Switch = this->pCanParse->extractValue<BYTE>(can_data, 12, 2); 
		this->pCanShm->RWU_Active = this->pCanParse->extractValue<BYTE>(can_data, 14, 1); 
		this->pCanShm->SRU_Active = this->pCanParse->extractValue<BYTE>(can_data, 15, 1); 
		this->pCanShm->LampCmd_EPB_1 = this->pCanParse->extractValue<BYTE>(can_data, 18, 2); 
		this->pCanShm->ErrorSt_EPB_1 = this->pCanParse->extractValue<BYTE>(can_data, 20, 2); 
		this->pCanShm->EPBDecelerationRequest = this->pCanParse->extractValue<WORD>(can_data, 24, 12); 
		this->pCanShm->StatusEPBDecelerationRequest = this->pCanParse->extractValue<BYTE>(can_data, 36, 1); 
		this->pCanShm->BrakeLightCtrlCmd_EPB_1 = this->pCanParse->extractValue<BYTE>(can_data, 47, 1); 
		this->pCanShm->WorkingSt_EPB_1 = this->pCanParse->extractValue<BYTE>(can_data, 48, 3); 
		this->pCanShm->EPB_TipInformation = this->pCanParse->extractValue<BYTE>(can_data, 53, 4); 
		this->pCanShm->AutoLockFunctionSt_EPB_1 = this->pCanParse->extractValue<BYTE>(can_data, 57, 1); 
	} break;
	case EPS_1: { 
		UPDATE_AND_LENGTH_LOG(EPS_1_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->Checksum_EPS_1 = this->pCanParse->extractValue<BYTE>(can_data, 0, 8); 
		this->pCanShm->LiveCounter_EPS_1 = this->pCanParse->extractValue<BYTE>(can_data, 8, 4); 
		this->pCanShm->ActAssistTorque_LateralCtrl = this->pCanParse->extractValue<WORD>(can_data, 16, 10); 
		this->pCanShm->ActAssistTorqueSign_LateralCtrl = this->pCanParse->extractValue<BYTE>(can_data, 26, 1); 
		this->pCanShm->EPS_ModeChangeEnable = this->pCanParse->extractValue<BYTE>(can_data, 27, 1); 
		this->pCanShm->EPS_WorkingMode = this->pCanParse->extractValue<BYTE>(can_data, 28, 4); 
		this->pCanShm->MaxAllowTorque_LateralCtrl = this->pCanParse->extractValue<WORD>(can_data, 32, 10); 
		this->pCanShm->MaxAllowTorqueSign_LateralCtrl = this->pCanParse->extractValue<BYTE>(can_data, 42, 1); 
		this->pCanShm->MinAllowTorque_LateralCtrl = this->pCanParse->extractValue<WORD>(can_data, 48, 10); 
		this->pCanShm->MinAllowTorqueSign_LateralCtrl = this->pCanParse->extractValue<BYTE>(can_data, 58, 1); 
		this->pCanShm->SteeringWheelAngle = this->pCanParse->extractValue<WORD>(can_data, 59, 15); 
		this->pCanShm->SteeringWheelAngleSign = this->pCanParse->extractValue<BYTE>(can_data, 74, 1); 
		this->pCanShm->SteeringWheelSpeed = this->pCanParse->extractValue<WORD>(can_data, 80, 15); 
		this->pCanShm->SteeringWheelSpeedSign = this->pCanParse->extractValue<BYTE>(can_data, 95, 1); 
		this->pCanShm->SAS_St = this->pCanParse->extractValue<BYTE>(can_data, 96, 2); 
	} break;
	case EPS_2: { 
		UPDATE_AND_LENGTH_LOG(EPS_2_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->Checksum_EPS_2 = this->pCanParse->extractValue<BYTE>(can_data, 0, 8); 
		this->pCanShm->LiveCounter_EPS_2 = this->pCanParse->extractValue<BYTE>(can_data, 8, 4); 
		this->pCanShm->HandSteeringTorque = this->pCanParse->extractValue<WORD>(can_data, 16, 10); 
		this->pCanShm->HandSteeringTorqueSign = this->pCanParse->extractValue<BYTE>(can_data, 26, 1); 
		this->pCanShm->ErrorStatus_EPS = this->pCanParse->extractValue<BYTE>(can_data, 27, 2); 
		this->pCanShm->EPS_SteeringCtrlStatus = this->pCanParse->extractValue<BYTE>(can_data, 29, 3); 
		this->pCanShm->EPS_APAAbortFeedback = this->pCanParse->extractValue<BYTE>(can_data, 32, 5); 
		this->pCanShm->EPS_APARequestFeedback = this->pCanParse->extractValue<BYTE>(can_data, 37, 1); 
		this->pCanShm->EPS_APAStatus = this->pCanParse->extractValue<BYTE>(can_data, 38, 1); 
	} break;
	case EPS_Diag_Req: { 
		UPDATE_AND_LENGTH_LOG(EPS_Diag_Req_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->EPS_Phy_Req_Data = this->pCanParse->extractValue<BYTE>(can_data, 504, 8); 
	} break;
	case EPS_Diag_Resp: { 
		UPDATE_AND_LENGTH_LOG(EPS_Diag_Resp_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->EPS_Phy_Resp_Data = this->pCanParse->extractValue<BYTE>(can_data, 504, 8); 
	} break;
	case ESP_1: { 
		UPDATE_AND_LENGTH_LOG(ESP_1_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->Checksum_ESP_1 = this->pCanParse->extractValue<BYTE>(can_data, 0, 8); 
		this->pCanShm->LiveCounter_ESP_1 = this->pCanParse->extractValue<BYTE>(can_data, 8, 4); 
		this->pCanShm->WheelSpeed_FL = this->pCanParse->extractValue<WORD>(can_data, 16, 15); 
		this->pCanShm->WheelSpeed_FR = this->pCanParse->extractValue<WORD>(can_data, 32, 15); 
		this->pCanShm->WheelSpeed_RL = this->pCanParse->extractValue<WORD>(can_data, 48, 15); 
		this->pCanShm->WheelSpeed_RR = this->pCanParse->extractValue<WORD>(can_data, 64, 15); 
		this->pCanShm->VehicleSpeed = this->pCanParse->extractValue<WORD>(can_data, 80, 15); 
		this->pCanShm->DrivingDirection = this->pCanParse->extractValue<BYTE>(can_data, 96, 2); 
		this->pCanShm->DrivingDirectionSt = this->pCanParse->extractValue<BYTE>(can_data, 98, 1); 
		this->pCanShm->WheelCyBrakeForce = this->pCanParse->extractValue<BYTE>(can_data, 110, 1); 
		this->pCanShm->TorqueReductionFast_TCS = this->pCanParse->extractValue<WORD>(can_data, 112, 12); 
		this->pCanShm->TorqueIncrease_MSR = this->pCanParse->extractValue<WORD>(can_data, 128, 13); 
		this->pCanShm->TorqReductionFastSt_TCS = this->pCanParse->extractValue<BYTE>(can_data, 141, 1); 
		this->pCanShm->TorqueIncreaseSt_MSR = this->pCanParse->extractValue<BYTE>(can_data, 142, 1); 
		this->pCanShm->RegenerationTorqueRequest = this->pCanParse->extractValue<WORD>(can_data, 144, 12); 
		this->pCanShm->ESC_RegenerationTorqueReq_Q = this->pCanParse->extractValue<BYTE>(can_data, 156, 2); 
		this->pCanShm->IBC_SimulatorPressure = this->pCanParse->extractValue<WORD>(can_data, 158, 10); 
		this->pCanShm->IBC_SimulatorPressureSt = this->pCanParse->extractValue<BYTE>(can_data, 168, 1); 
		this->pCanShm->IBC_SystemStatus = this->pCanParse->extractValue<BYTE>(can_data, 170, 3); 
		this->pCanShm->IBC_PlungerPressureSt = this->pCanParse->extractValue<BYTE>(can_data, 173, 1); 
		this->pCanShm->IBC_PlungerPressure = this->pCanParse->extractValue<WORD>(can_data, 174, 10); 
		this->pCanShm->IBC_InputRodStroke = this->pCanParse->extractValue<WORD>(can_data, 184, 10); 
		this->pCanShm->IBC_InputRodStrokeSt = this->pCanParse->extractValue<BYTE>(can_data, 194, 1); 
		this->pCanShm->BrakeFluidWarning = this->pCanParse->extractValue<BYTE>(can_data, 196, 2); 
		this->pCanShm->FWAWarning = this->pCanParse->extractValue<BYTE>(can_data, 200, 2); 
		this->pCanShm->TwoFootBrakeSt = this->pCanParse->extractValue<BYTE>(can_data, 202, 1); 
		this->pCanShm->DegradedBBFWarning = this->pCanParse->extractValue<BYTE>(can_data, 203, 1); 
	} break;
	case ESP_2: { 
		UPDATE_AND_LENGTH_LOG(ESP_2_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->Checksum_ESP_2 = this->pCanParse->extractValue<BYTE>(can_data, 0, 8); 
		this->pCanShm->LiveCounter_ESP_2 = this->pCanParse->extractValue<BYTE>(can_data, 8, 4); 
		this->pCanShm->WheelPulse_FL = this->pCanParse->extractValue<BYTE>(can_data, 16, 8); 
		this->pCanShm->WheelPulse_FR = this->pCanParse->extractValue<BYTE>(can_data, 24, 8); 
		this->pCanShm->WheelPulse_RL = this->pCanParse->extractValue<BYTE>(can_data, 32, 8); 
		this->pCanShm->WheelPulse_RR = this->pCanParse->extractValue<BYTE>(can_data, 40, 8); 
		this->pCanShm->WheelSpeedDirection_FL = this->pCanParse->extractValue<BYTE>(can_data, 48, 2); 
		this->pCanShm->WheelSpeedDirection_FR = this->pCanParse->extractValue<BYTE>(can_data, 50, 2); 
		this->pCanShm->WheelSpeedDirection_RL = this->pCanParse->extractValue<BYTE>(can_data, 52, 2); 
		this->pCanShm->WheelSpeedDirection_RR = this->pCanParse->extractValue<BYTE>(can_data, 54, 2); 
		this->pCanShm->BrakeTorqueOnWheels = this->pCanParse->extractValue<WORD>(can_data, 56, 12); 
		this->pCanShm->WorkingSt_ESP = this->pCanParse->extractValue<BYTE>(can_data, 68, 1); 
		this->pCanShm->ErrorSt_ESP = this->pCanParse->extractValue<BYTE>(can_data, 69, 1); 
		this->pCanShm->Intervention_ESP = this->pCanParse->extractValue<BYTE>(can_data, 70, 1); 
		this->pCanShm->ErrorSt_ABS = this->pCanParse->extractValue<BYTE>(can_data, 71, 1); 
		this->pCanShm->Intervention_ABS = this->pCanParse->extractValue<BYTE>(can_data, 72, 1); 
		this->pCanShm->ESP_Status_RollerBenchMode = this->pCanParse->extractValue<BYTE>(can_data, 73, 1); 
		this->pCanShm->Intervention_TCS = this->pCanParse->extractValue<BYTE>(can_data, 74, 1); 
		this->pCanShm->ErrorSt_EBD = this->pCanParse->extractValue<BYTE>(can_data, 75, 1); 
		this->pCanShm->AvailableSt_CDP = this->pCanParse->extractValue<BYTE>(can_data, 76, 1); 
		this->pCanShm->Intervention_CDP_RWU = this->pCanParse->extractValue<BYTE>(can_data, 77, 1); 
		this->pCanShm->AvailableSt_HHC = this->pCanParse->extractValue<BYTE>(can_data, 78, 1); 
		this->pCanShm->Intervention_HHC = this->pCanParse->extractValue<BYTE>(can_data, 79, 1); 
		this->pCanShm->ErrorSt_AVH = this->pCanParse->extractValue<BYTE>(can_data, 83, 1); 
		this->pCanShm->WorkingSt_AVH = this->pCanParse->extractValue<BYTE>(can_data, 84, 2); 
		this->pCanShm->AvailableSt_CDDS = this->pCanParse->extractValue<BYTE>(can_data, 86, 1); 
		this->pCanShm->Intervention_CDDS = this->pCanParse->extractValue<BYTE>(can_data, 87, 1); 
		this->pCanShm->AvailableSt_AEB = this->pCanParse->extractValue<BYTE>(can_data, 88, 1); 
		this->pCanShm->Intervention_AEB = this->pCanParse->extractValue<BYTE>(can_data, 89, 1); 
		this->pCanShm->AvailableSt_ABP = this->pCanParse->extractValue<BYTE>(can_data, 90, 1); 
		this->pCanShm->Intervention_ABP = this->pCanParse->extractValue<BYTE>(can_data, 91, 1); 
		this->pCanShm->AvailableSt_AWB = this->pCanParse->extractValue<BYTE>(can_data, 92, 1); 
		this->pCanShm->Intervention_AWB = this->pCanParse->extractValue<BYTE>(can_data, 93, 1); 
		this->pCanShm->AvailableSt_HBA = this->pCanParse->extractValue<BYTE>(can_data, 94, 1); 
		this->pCanShm->Intervention_HBA = this->pCanParse->extractValue<BYTE>(can_data, 95, 1); 
		this->pCanShm->Intervention_EmergencyBrake = this->pCanParse->extractValue<BYTE>(can_data, 96, 1); 
		this->pCanShm->VehicleStandstillSt = this->pCanParse->extractValue<BYTE>(can_data, 97, 1); 
		this->pCanShm->BrakeLightCtrlCmd = this->pCanParse->extractValue<BYTE>(can_data, 98, 1); 
		this->pCanShm->AvailableSt_MSR = this->pCanParse->extractValue<BYTE>(can_data, 99, 2); 
		this->pCanShm->RoughRoadLevel = this->pCanParse->extractValue<BYTE>(can_data, 101, 3); 
		this->pCanShm->BrakeOverHeat = this->pCanParse->extractValue<BYTE>(can_data, 104, 1); 
		this->pCanShm->BrakePedalModeSt = this->pCanParse->extractValue<BYTE>(can_data, 105, 2); 
		this->pCanShm->EngineTorqueReq_TCH = this->pCanParse->extractValue<WORD>(can_data, 108, 12); 
		this->pCanShm->EngineTorqueReqSt_TCH = this->pCanParse->extractValue<BYTE>(can_data, 120, 1); 
		this->pCanShm->TargetGearRequest_TCH = this->pCanParse->extractValue<BYTE>(can_data, 121, 3); 
		this->pCanShm->GearRequestEnable_TCH = this->pCanParse->extractValue<BYTE>(can_data, 124, 1); 
		this->pCanShm->APA_LCSt = this->pCanParse->extractValue<BYTE>(can_data, 125, 3); 
		this->pCanShm->APA_LCFailureSt = this->pCanParse->extractValue<BYTE>(can_data, 128, 3); 
		this->pCanShm->APA_LC_available = this->pCanParse->extractValue<BYTE>(can_data, 132, 3); 
		this->pCanShm->WorkingSt_CST = this->pCanParse->extractValue<BYTE>(can_data, 136, 2); 
	} break;
	case ESP_3: { 
		UPDATE_AND_LENGTH_LOG(ESP_3_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->Checksum_ESP_3 = this->pCanParse->extractValue<BYTE>(can_data, 0, 8); 
		this->pCanShm->LiveCounter_ESP_3 = this->pCanParse->extractValue<BYTE>(can_data, 8, 4); 
		this->pCanShm->YawRate = this->pCanParse->extractValue<WORD>(can_data, 16, 12); 
		this->pCanShm->YRSSt = this->pCanParse->extractValue<BYTE>(can_data, 28, 1); 
		this->pCanShm->Accletation_X = this->pCanParse->extractValue<WORD>(can_data, 29, 11); 
		this->pCanShm->Accletation_Y = this->pCanParse->extractValue<WORD>(can_data, 48, 11); 
		this->pCanShm->ErrorSt_YRS = this->pCanParse->extractValue<BYTE>(can_data, 59, 1); 
	} break;
	case ESP_Tyre: { 
		UPDATE_AND_LENGTH_LOG(ESP_Tyre_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->ESP_TPMSSysSt = this->pCanParse->extractValue<BYTE>(can_data, 16, 1); 
		this->pCanShm->ESP_TPMSWarningLamp = this->pCanParse->extractValue<BYTE>(can_data, 17, 1); 
		this->pCanShm->ESP_TPMSResetSt = this->pCanParse->extractValue<BYTE>(can_data, 18, 3); 
		this->pCanShm->ProhibitCaliSt = this->pCanParse->extractValue<BYTE>(can_data, 21, 2); 
		this->pCanShm->ITPMS_MajorSWNeedReset = this->pCanParse->extractValue<BYTE>(can_data, 23, 1); 
		this->pCanShm->ESP_PressureStatus_FL = this->pCanParse->extractValue<BYTE>(can_data, 24, 2); 
		this->pCanShm->ESP_PressureStatus_FR = this->pCanParse->extractValue<BYTE>(can_data, 26, 2); 
		this->pCanShm->ESP_PressureStatus_RL = this->pCanParse->extractValue<BYTE>(can_data, 28, 2); 
		this->pCanShm->ESP_PressureStatus_RR = this->pCanParse->extractValue<BYTE>(can_data, 30, 2); 
	} break;
	case FL_Diag_Req: { 
		UPDATE_AND_LENGTH_LOG(FL_Diag_Req_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->FL_Phy_Req_Data = this->pCanParse->extractValue<BYTE>(can_data, 504, 8); 
	} break;
	case FL_Diag_Resp: { 
		UPDATE_AND_LENGTH_LOG(FL_Diag_Resp_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->FL_Phy_Resp_Data = this->pCanParse->extractValue<BYTE>(can_data, 504, 8); 
	} break;
	case FR_Diag_Req: { 
		UPDATE_AND_LENGTH_LOG(FR_Diag_Req_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->FR_Phy_Req_Data = this->pCanParse->extractValue<BYTE>(can_data, 504, 8); 
	} break;
	case FR_Diag_Resp: { 
		UPDATE_AND_LENGTH_LOG(FR_Diag_Resp_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->FR_Phy_Resp_Data = this->pCanParse->extractValue<BYTE>(can_data, 504, 8); 
	} break;
	case Fradar_1: { 
		UPDATE_AND_LENGTH_LOG(Fradar_1_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->LiveCounter_Fradar_1 = this->pCanParse->extractValue<BYTE>(can_data, 8, 4); 
		this->pCanShm->CalibrationSt_FRadar1 = this->pCanParse->extractValue<BYTE>(can_data, 16, 2); 
		this->pCanShm->ErrorSt_FRadar1 = this->pCanParse->extractValue<BYTE>(can_data, 18, 2); 
		this->pCanShm->FRBliSts = this->pCanParse->extractValue<BYTE>(can_data, 20, 1); 
	} break;
	case Fradar_Diag_Req: { 
		UPDATE_AND_LENGTH_LOG(Fradar_Diag_Req_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->Fradar_Phy_Req_Data = this->pCanParse->extractValue<BYTE>(can_data, 504, 8); 
	} break;
	case Fradar_Diag_Resp: { 
		UPDATE_AND_LENGTH_LOG(Fradar_Diag_Resp_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->Fradar_Phy_Resp_Data = this->pCanParse->extractValue<BYTE>(can_data, 504, 8); 
	} break;
	case GCU_Diag_Req: { 
		UPDATE_AND_LENGTH_LOG(GCU_Diag_Req_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->GCU_Phy_Req_Data = this->pCanParse->extractValue<BYTE>(can_data, 504, 8); 
	} break;
	case GCU_Diag_Resp: { 
		UPDATE_AND_LENGTH_LOG(GCU_Diag_Resp_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->GCU_Phy_Resp_Data = this->pCanParse->extractValue<BYTE>(can_data, 504, 8); 
	} break;
	case GPS_1: { 
		UPDATE_AND_LENGTH_LOG(GPS_1_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->GPS_Latitude = this->pCanParse->extractValue<DWORD>(can_data, 16, 29); 
		this->pCanShm->GPS_LatitudeStatus = this->pCanParse->extractValue<BYTE>(can_data, 45, 2); 
		this->pCanShm->GPS_Longitude = this->pCanParse->extractValue<DWORD>(can_data, 48, 29); 
		this->pCanShm->GPS_LongitudeStatus = this->pCanParse->extractValue<BYTE>(can_data, 80, 2); 
		this->pCanShm->GPS_DirectionAngle = this->pCanParse->extractValue<WORD>(can_data, 88, 9); 
		this->pCanShm->GPS_Altitude = this->pCanParse->extractValue<WORD>(can_data, 104, 14); 
		this->pCanShm->GPS_LocationStatus = this->pCanParse->extractValue<BYTE>(can_data, 120, 2); 
	} break;
	case GW_indentify: { 
		UPDATE_AND_LENGTH_LOG(GW_indentify_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->MessageType_GW_IVI = this->pCanParse->extractValue<BYTE>(can_data, 0, 3); 
		this->pCanShm->EncryptionResult_GW_IVI = this->pCanParse->extractValue<BYTE>(can_data, 3, 3); 
		this->pCanShm->RandomSeed_GW_IVI = this->pCanParse->extractValue<DWORD>(can_data, 8, 32); 
		this->pCanShm->MessageType_GW_ADC = this->pCanParse->extractValue<BYTE>(can_data, 40, 3); 
		this->pCanShm->EncryptionResult_GW_ADC = this->pCanParse->extractValue<BYTE>(can_data, 43, 3); 
		this->pCanShm->RandomSeed_GW_ADC = this->pCanParse->extractValue<DWORD>(can_data, 48, 32); 
	} break;
	case HCU_EV_1: { 
		UPDATE_AND_LENGTH_LOG(HCU_EV_1_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->Checksum_HCU_EV_1 = this->pCanParse->extractValue<BYTE>(can_data, 0, 8); 
		this->pCanShm->LiveCounter_HCU_EV_1 = this->pCanParse->extractValue<BYTE>(can_data, 8, 4); 
		this->pCanShm->HCU_SpeedRequestToMCU1 = this->pCanParse->extractValue<WORD>(can_data, 16, 16); 
		this->pCanShm->HCU_TMTorqueRequestToMCU1 = this->pCanParse->extractValue<WORD>(can_data, 32, 14); 
		this->pCanShm->HCU_StatusTMTorqueRequestToMCU1 = this->pCanParse->extractValue<BYTE>(can_data, 48, 2); 
		this->pCanShm->HCU_MCU1Enable = this->pCanParse->extractValue<BYTE>(can_data, 50, 1); 
		this->pCanShm->HCU_RapidDischargeCmdToMCU1 = this->pCanParse->extractValue<BYTE>(can_data, 51, 1); 
		this->pCanShm->HCU_AntiJerkDisableCmdToMCU1 = this->pCanParse->extractValue<BYTE>(can_data, 52, 1); 
		this->pCanShm->HCU_MAMTorqueInSpeedModeToMCU1 = this->pCanParse->extractValue<WORD>(can_data, 56, 14); 
		this->pCanShm->HCU_MAGTorqueInSpeedModeToMCU1 = this->pCanParse->extractValue<WORD>(can_data, 72, 14); 
		this->pCanShm->BatteryConfigFault = this->pCanParse->extractValue<BYTE>(can_data, 114, 1); 
		this->pCanShm->HCU_EngineTorqueRequestSlow = this->pCanParse->extractValue<WORD>(can_data, 136, 12); 
		this->pCanShm->HCU_EngineTorqueRequestFast = this->pCanParse->extractValue<WORD>(can_data, 148, 12); 
		this->pCanShm->HCU_EngineTorqueRequestFastSt = this->pCanParse->extractValue<BYTE>(can_data, 214, 1); 
		this->pCanShm->HCU_InjectRequest = this->pCanParse->extractValue<BYTE>(can_data, 215, 1); 
	} break;
	case HCU_EV_2: { 
		UPDATE_AND_LENGTH_LOG(HCU_EV_2_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->Checksum_HCU_EV_2 = this->pCanParse->extractValue<BYTE>(can_data, 0, 8); 
		this->pCanShm->LiveCounter_HCU_EV_2 = this->pCanParse->extractValue<BYTE>(can_data, 8, 4); 
		this->pCanShm->HCU_MCUCoolingTemperature = this->pCanParse->extractValue<BYTE>(can_data, 24, 8); 
		this->pCanShm->ChargingHeatSt = this->pCanParse->extractValue<BYTE>(can_data, 55, 1); 
		this->pCanShm->HCU_MCUCoolingTemperature2 = this->pCanParse->extractValue<BYTE>(can_data, 72, 8); 
	} break;
	case HCU_PT_1: { 
		UPDATE_AND_LENGTH_LOG(HCU_PT_1_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->Checksum_HCU_PT_1 = this->pCanParse->extractValue<BYTE>(can_data, 0, 8); 
		this->pCanShm->LiveCounter_HCU_PT_1 = this->pCanParse->extractValue<BYTE>(can_data, 8, 4); 
		this->pCanShm->HCU_MCU1ActWheelTorque = this->pCanParse->extractValue<DWORD>(can_data, 16, 18); 
		this->pCanShm->HCU_MCU1MAMWheelTorque = this->pCanParse->extractValue<DWORD>(can_data, 34, 17); 
		this->pCanShm->HCU_MCU1MAGWheelTorque = this->pCanParse->extractValue<DWORD>(can_data, 51, 17); 
		this->pCanShm->HCU_LeverReq = this->pCanParse->extractValue<BYTE>(can_data, 72, 3); 
		this->pCanShm->HCU_toBCM_slope = this->pCanParse->extractValue<BYTE>(can_data, 80, 8); 
		this->pCanShm->AccelerationPedalPosition = this->pCanParse->extractValue<BYTE>(can_data, 104, 8); 
		this->pCanShm->CalcAccelerationPedalPosition = this->pCanParse->extractValue<BYTE>(can_data, 112, 8); 
		this->pCanShm->AccelerationPedalOverride = this->pCanParse->extractValue<BYTE>(can_data, 120, 1); 
		this->pCanShm->HCU_KickdownReq = this->pCanParse->extractValue<BYTE>(can_data, 121, 1); 
		this->pCanShm->HCU_ParkRequest = this->pCanParse->extractValue<BYTE>(can_data, 124, 2); 
		UPDATE_AND_LOG(HCU_BrakePedalSt, this->pCanParse->extractValue<BYTE>(can_data, 126, 2),log_info); 
		this->pCanShm->FanpwmFeedback = this->pCanParse->extractValue<BYTE>(can_data, 128, 7); 
		this->pCanShm->ConditionACON = this->pCanParse->extractValue<BYTE>(can_data, 136, 1); 
		this->pCanShm->RemoteConditionACOn = this->pCanParse->extractValue<BYTE>(can_data, 142, 2); 
		this->pCanShm->HCU_BrakeLightCtrlCmd = this->pCanParse->extractValue<BYTE>(can_data, 144, 1); 
		this->pCanShm->IndicatedDriverTorq_FrontAxle = this->pCanParse->extractValue<WORD>(can_data, 148, 12); 
		UPDATE_AND_LOG(WorkingMode, this->pCanParse->extractValue<BYTE>(can_data, 160, 3),log_info); 
		this->pCanShm->HCU_VehicleOperatingMode = this->pCanParse->extractValue<BYTE>(can_data, 168, 4); 
		UPDATE_AND_LOG(HCU_EVReady, this->pCanParse->extractValue<BYTE>(can_data, 172, 2),log_info); 
		UPDATE_AND_LOG(HCU_HVReady, this->pCanParse->extractValue<BYTE>(can_data, 174, 2),log_info); 
		this->pCanShm->HCU_MCU1TMSpeed = this->pCanParse->extractValue<WORD>(can_data, 184, 16); 
		this->pCanShm->HCU_FrontWheelActTorque = this->pCanParse->extractValue<WORD>(can_data, 200, 14); 
		this->pCanShm->HCU_FrontWheelActTorqueSt = this->pCanParse->extractValue<BYTE>(can_data, 214, 1); 
		this->pCanShm->HCU_FrontWheelMaxDriveTorque = this->pCanParse->extractValue<WORD>(can_data, 216, 13); 
		this->pCanShm->HCU_FrontWheelMaxDriveTorqueSt = this->pCanParse->extractValue<BYTE>(can_data, 229, 1); 
		this->pCanShm->HCU_FrontWheelMaxBrakeRegTorque = this->pCanParse->extractValue<WORD>(can_data, 232, 13); 
		this->pCanShm->HCU_FrWheelMaxBrakeRegTorqueSt = this->pCanParse->extractValue<BYTE>(can_data, 245, 1); 
		UPDATE_AND_LOG(ActualGear, this->pCanParse->extractValue<BYTE>(can_data, 248, 4),log_info); 
		this->pCanShm->TargetGear = this->pCanParse->extractValue<BYTE>(can_data, 256, 4); 
		this->pCanShm->HCU_FrontWheelBrakeRegTorque = this->pCanParse->extractValue<WORD>(can_data, 260, 12); 
		this->pCanShm->HCU_FrontWheelBrakeRegTorqueSt = this->pCanParse->extractValue<BYTE>(can_data, 272, 1); 
		this->pCanShm->Status_D_EWP_ActualSpeed = this->pCanParse->extractValue<BYTE>(can_data, 280, 8); 
		this->pCanShm->Status_E_EWP_ActualSpeed = this->pCanParse->extractValue<BYTE>(can_data, 288, 8); 
		this->pCanShm->BCMV1PosRes = this->pCanParse->extractValue<BYTE>(can_data, 296, 8); 
		this->pCanShm->HctvStsVlvPosn = this->pCanParse->extractValue<WORD>(can_data, 304, 10); 
		this->pCanShm->AGM1_ActualPosition = this->pCanParse->extractValue<BYTE>(can_data, 320, 8); 
		this->pCanShm->AGM2_ActualPosition = this->pCanParse->extractValue<BYTE>(can_data, 328, 8); 
	} break;
	case HCU_PT_2: { 
		UPDATE_AND_LENGTH_LOG(HCU_PT_2_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->Checksum_HCU_PT_2 = this->pCanParse->extractValue<BYTE>(can_data, 0, 8); 
		this->pCanShm->LiveCounter_HCU_PT_2 = this->pCanParse->extractValue<BYTE>(can_data, 8, 4); 
		this->pCanShm->HCU_DriverTorq_FrontWheel = this->pCanParse->extractValue<WORD>(can_data, 16, 16); 
		this->pCanShm->ACCTorqueResponseSt = this->pCanParse->extractValue<BYTE>(can_data, 32, 1); 
		this->pCanShm->CruiseControlSt = this->pCanParse->extractValue<BYTE>(can_data, 34, 2); 
		this->pCanShm->HCU_GradientAccelerationPedal = this->pCanParse->extractValue<BYTE>(can_data, 40, 8); 
		this->pCanShm->HCU_ShiftTipInfo = this->pCanParse->extractValue<BYTE>(can_data, 52, 4); 
		this->pCanShm->LeverIntervention_ACM = this->pCanParse->extractValue<BYTE>(can_data, 61, 1); 
		this->pCanShm->ACM_ResponseAPA = this->pCanParse->extractValue<BYTE>(can_data, 72, 1); 
	} break;
	case HCU_PT_3: { 
		UPDATE_AND_LENGTH_LOG(HCU_PT_3_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->Checksum_HCU_PT_3 = this->pCanParse->extractValue<BYTE>(can_data, 0, 8); 
		this->pCanShm->LiveCounter_HCU_PT_3 = this->pCanParse->extractValue<BYTE>(can_data, 8, 4); 
		this->pCanShm->CruiseSpeedSetting = this->pCanParse->extractValue<BYTE>(can_data, 16, 8); 
		this->pCanShm->RemoteConditionACOn_Tips = this->pCanParse->extractValue<BYTE>(can_data, 24, 3); 
		this->pCanShm->HCU_FactoryMode = this->pCanParse->extractValue<BYTE>(can_data, 27, 1); 
		UPDATE_AND_LOG(ChargerStatus, this->pCanParse->extractValue<BYTE>(can_data, 28, 4),log_info); 
		UPDATE_AND_LOG(ChargeConnectStatus, this->pCanParse->extractValue<BYTE>(can_data, 32, 4),log_info); 
		this->pCanShm->RemainingDriveDistance = this->pCanParse->extractValue<WORD>(can_data, 36, 12); 
		this->pCanShm->HCU_Status = this->pCanParse->extractValue<BYTE>(can_data, 48, 2); 
		this->pCanShm->InterlockSystemFault = this->pCanParse->extractValue<BYTE>(can_data, 50, 1); 
		this->pCanShm->extremeEnergySavingSt = this->pCanParse->extractValue<BYTE>(can_data, 51, 1); 
		this->pCanShm->HCU_BatteryPackCoolStatus = this->pCanParse->extractValue<BYTE>(can_data, 52, 1); 
		this->pCanShm->HCU_PreheatOrCoolRequest = this->pCanParse->extractValue<BYTE>(can_data, 53, 3); 
		this->pCanShm->RemainingDriveDistanceSetResult = this->pCanParse->extractValue<BYTE>(can_data, 56, 1); 
		this->pCanShm->HCU_HybridMode = this->pCanParse->extractValue<BYTE>(can_data, 57, 2); 
		this->pCanShm->HCU_EngineParkingChargeSt = this->pCanParse->extractValue<BYTE>(can_data, 60, 2); 
		this->pCanShm->HCU_EngyRecovAvailableSt = this->pCanParse->extractValue<BYTE>(can_data, 62, 1); 
		this->pCanShm->OutputPowerPercent = this->pCanParse->extractValue<BYTE>(can_data, 64, 8); 
		this->pCanShm->HCU_BatteryHeatingStatus = this->pCanParse->extractValue<BYTE>(can_data, 72, 2); 
		this->pCanShm->BatteryPackCoolRequest = this->pCanParse->extractValue<BYTE>(can_data, 74, 2); 
		this->pCanShm->HCU_OutputPower = this->pCanParse->extractValue<WORD>(can_data, 77, 11); 
		this->pCanShm->HCU_VehicleStartLimitStatus = this->pCanParse->extractValue<BYTE>(can_data, 98, 1); 
		this->pCanShm->HCU_PowerSystemFaultWarning = this->pCanParse->extractValue<BYTE>(can_data, 100, 4); 
		this->pCanShm->HCU_ChargeSystemError = this->pCanParse->extractValue<BYTE>(can_data, 104, 1); 
		this->pCanShm->HCU_EVReadyOperateTip = this->pCanParse->extractValue<BYTE>(can_data, 106, 2); 
		this->pCanShm->BatteryPackErrorStatus = this->pCanParse->extractValue<BYTE>(can_data, 110, 1); 
		this->pCanShm->TMErrorStatus = this->pCanParse->extractValue<BYTE>(can_data, 111, 1); 
		this->pCanShm->TMTemperatureWarning = this->pCanParse->extractValue<BYTE>(can_data, 112, 1); 
		this->pCanShm->NoReachLimitContinueChargeSt = this->pCanParse->extractValue<BYTE>(can_data, 113, 1); 
		this->pCanShm->BatterySOCWarning = this->pCanParse->extractValue<BYTE>(can_data, 124, 2); 
		this->pCanShm->BatteryPackTemperatureWarning = this->pCanParse->extractValue<BYTE>(can_data, 126, 1); 
		this->pCanShm->SmallBatChgReqFeedback = this->pCanParse->extractValue<BYTE>(can_data, 128, 3); 
		this->pCanShm->DrivePowerLimitWarning = this->pCanParse->extractValue<BYTE>(can_data, 131, 1); 
		this->pCanShm->IGOFFTimingChargingTip = this->pCanParse->extractValue<BYTE>(can_data, 132, 1); 
		this->pCanShm->InstantPower = this->pCanParse->extractValue<WORD>(can_data, 136, 13); 
		this->pCanShm->AveragePower = this->pCanParse->extractValue<WORD>(can_data, 149, 13); 
		this->pCanShm->HCU_PTC1HeatRequest = this->pCanParse->extractValue<BYTE>(can_data, 162, 1); 
		this->pCanShm->AC_PTCPowerRequest = this->pCanParse->extractValue<WORD>(can_data, 163, 13); 
		this->pCanShm->HU_EngyRecovGradeState = this->pCanParse->extractValue<BYTE>(can_data, 176, 3); 
		this->pCanShm->HU_CreepingSwitchState = this->pCanParse->extractValue<BYTE>(can_data, 180, 1); 
		this->pCanShm->VCU_TrailerModeState = this->pCanParse->extractValue<BYTE>(can_data, 181, 1); 
		this->pCanShm->HCU_TargetBatterySOC = this->pCanParse->extractValue<BYTE>(can_data, 184, 8); 
		this->pCanShm->EnergyFlowEngineToWheel = this->pCanParse->extractValue<BYTE>(can_data, 192, 1); 
		this->pCanShm->EnergyFlowEngineToBattery = this->pCanParse->extractValue<BYTE>(can_data, 193, 2); 
		this->pCanShm->EnergyFlowTm1ToBattery = this->pCanParse->extractValue<BYTE>(can_data, 195, 2); 
		this->pCanShm->TMHeatSt = this->pCanParse->extractValue<BYTE>(can_data, 197, 1); 
		this->pCanShm->RemainingEVDriveDistance = this->pCanParse->extractValue<BYTE>(can_data, 200, 8); 
		this->pCanShm->ActualTMHeatPower = this->pCanParse->extractValue<BYTE>(can_data, 208, 8); 
		this->pCanShm->DischargingLimit = this->pCanParse->extractValue<BYTE>(can_data, 216, 7); 
		this->pCanShm->ChargingLimit = this->pCanParse->extractValue<BYTE>(can_data, 224, 7); 
	} break;
	case HU_1: { 
		UPDATE_AND_LENGTH_LOG(HU_1_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->Checksum_HU_1 = this->pCanParse->extractValue<BYTE>(can_data, 0, 8); 
		this->pCanShm->LiveCounter_HU_1 = this->pCanParse->extractValue<BYTE>(can_data, 8, 4); 
		this->pCanShm->LockLightSignalSet = this->pCanParse->extractValue<BYTE>(can_data, 13, 3); 
		this->pCanShm->FCWFunctionReq = this->pCanParse->extractValue<BYTE>(can_data, 16, 2); 
		this->pCanShm->FCWSensitivitySet = this->pCanParse->extractValue<BYTE>(can_data, 18, 2); 
		this->pCanShm->AEBFunctionReq = this->pCanParse->extractValue<BYTE>(can_data, 20, 2); 
		this->pCanShm->RCTAFunctionReq = this->pCanParse->extractValue<BYTE>(can_data, 22, 2); 
		this->pCanShm->LDWSensitivitySet = this->pCanParse->extractValue<BYTE>(can_data, 24, 2); 
		this->pCanShm->LDW_LDPModeSet = this->pCanParse->extractValue<BYTE>(can_data, 26, 2); 
		this->pCanShm->HDCFunctionReq = this->pCanParse->extractValue<BYTE>(can_data, 28, 2); 
		this->pCanShm->ISAFunctionReq = this->pCanParse->extractValue<BYTE>(can_data, 30, 2); 
		this->pCanShm->LCWFunctionReq = this->pCanParse->extractValue<BYTE>(can_data, 32, 2); 
		this->pCanShm->DOWFunctionReq = this->pCanParse->extractValue<BYTE>(can_data, 34, 2); 
		this->pCanShm->RCWFunctionReq = this->pCanParse->extractValue<BYTE>(can_data, 36, 2); 
		this->pCanShm->PDCFunctionReq = this->pCanParse->extractValue<BYTE>(can_data, 38, 2); 
		this->pCanShm->InsideLightEnableReq = this->pCanParse->extractValue<BYTE>(can_data, 40, 2); 
		this->pCanShm->FragranceIndividualSet = this->pCanParse->extractValue<BYTE>(can_data, 44, 2); 
		this->pCanShm->DOWSpeechSoundsFunctionReq = this->pCanParse->extractValue<BYTE>(can_data, 46, 2); 
		this->pCanShm->EPBAutoLockFunctionReq = this->pCanParse->extractValue<BYTE>(can_data, 48, 2); 
		this->pCanShm->ESCFunctionReq = this->pCanParse->extractValue<BYTE>(can_data, 50, 2); 
		this->pCanShm->MirrorIntPivotOutFuncSet_L = this->pCanParse->extractValue<BYTE>(can_data, 54, 2); 
		this->pCanShm->DoorswitchinsidelightSet = this->pCanParse->extractValue<BYTE>(can_data, 58, 2); 
		this->pCanShm->RearMirrorFoldFunctionSet = this->pCanParse->extractValue<BYTE>(can_data, 60, 2); 
		this->pCanShm->PLGFunctionReq = this->pCanParse->extractValue<BYTE>(can_data, 62, 2); 
		this->pCanShm->NearCarUnlockFunSet = this->pCanParse->extractValue<BYTE>(can_data, 64, 2); 
		this->pCanShm->LeaveCarLockFunSet = this->pCanParse->extractValue<BYTE>(can_data, 66, 2); 
		this->pCanShm->WelcomelightSet = this->pCanParse->extractValue<BYTE>(can_data, 70, 2); 
		this->pCanShm->LeaveCarItemRemindSet = this->pCanParse->extractValue<BYTE>(can_data, 72, 2); 
		this->pCanShm->SteeringWheelHeatReq = this->pCanParse->extractValue<BYTE>(can_data, 74, 2); 
		this->pCanShm->AutoDefogSet = this->pCanParse->extractValue<BYTE>(can_data, 76, 2); 
		this->pCanShm->VehUnlkNVentilationSet = this->pCanParse->extractValue<BYTE>(can_data, 78, 2); 
		this->pCanShm->VentilationFuncByRMKeySet = this->pCanParse->extractValue<BYTE>(can_data, 80, 2); 
		this->pCanShm->ACSelfDryingSet = this->pCanParse->extractValue<BYTE>(can_data, 82, 2); 
		this->pCanShm->AVSFunctionReq = this->pCanParse->extractValue<BYTE>(can_data, 84, 2); 
		this->pCanShm->TiredRemindSet = this->pCanParse->extractValue<BYTE>(can_data, 88, 2); 
		this->pCanShm->TiredSensitivitySet = this->pCanParse->extractValue<BYTE>(can_data, 90, 2); 
		this->pCanShm->TirePressureReset = this->pCanParse->extractValue<BYTE>(can_data, 92, 1); 
		this->pCanShm->LeftMirrorPivotOutPosConfirm = this->pCanParse->extractValue<BYTE>(can_data, 96, 1); 
		this->pCanShm->LeavehomeFunctionSet = this->pCanParse->extractValue<BYTE>(can_data, 97, 3); 
		this->pCanShm->RightMirrorPivotOutPosConfirm = this->pCanParse->extractValue<BYTE>(can_data, 100, 1); 
		this->pCanShm->UnlockEntryModeSet = this->pCanParse->extractValue<BYTE>(can_data, 104, 2); 
		this->pCanShm->RearBeltWarningFunctionSet = this->pCanParse->extractValue<BYTE>(can_data, 106, 2); 
		this->pCanShm->ECOModeSwitch = this->pCanParse->extractValue<BYTE>(can_data, 108, 1); 
		this->pCanShm->ControlVehicleKeyIDSet = this->pCanParse->extractValue<BYTE>(can_data, 109, 3); 
		this->pCanShm->AutoUnlockModeSet = this->pCanParse->extractValue<BYTE>(can_data, 112, 2); 
		this->pCanShm->HU_EngineParkingChargeReq = this->pCanParse->extractValue<BYTE>(can_data, 114, 2); 
		this->pCanShm->CarLockWindowsCloseFunSet = this->pCanParse->extractValue<BYTE>(can_data, 116, 2); 
		this->pCanShm->CenterLockSwitchReq = this->pCanParse->extractValue<BYTE>(can_data, 118, 2); 
		this->pCanShm->ACAutoFunctionReq = this->pCanParse->extractValue<BYTE>(can_data, 120, 1); 
		this->pCanShm->ACPowerReq = this->pCanParse->extractValue<BYTE>(can_data, 121, 1); 
		this->pCanShm->TempAdjReq_Left = this->pCanParse->extractValue<BYTE>(can_data, 122, 6); 
		this->pCanShm->TempAdjReq_Right = this->pCanParse->extractValue<BYTE>(can_data, 128, 6); 
		this->pCanShm->ACCompressorFunctionReq = this->pCanParse->extractValue<BYTE>(can_data, 134, 1); 
		this->pCanShm->ACDefFunctionReq = this->pCanParse->extractValue<BYTE>(can_data, 135, 1); 
		this->pCanShm->BlowLevelFunctionSet = this->pCanParse->extractValue<BYTE>(can_data, 136, 4); 
		this->pCanShm->ACSYNCFunctionReq = this->pCanParse->extractValue<BYTE>(can_data, 140, 1); 
		this->pCanShm->FRSRECSwitchReq = this->pCanParse->extractValue<BYTE>(can_data, 141, 1); 
		this->pCanShm->RearWshldHeatSwitchReq = this->pCanParse->extractValue<BYTE>(can_data, 142, 1); 
		this->pCanShm->FrontWshldHeatSwitchReq = this->pCanParse->extractValue<BYTE>(can_data, 143, 1); 
		this->pCanShm->ACIntPurFuncReq = this->pCanParse->extractValue<BYTE>(can_data, 144, 2); 
		this->pCanShm->ExtremeColdReq = this->pCanParse->extractValue<BYTE>(can_data, 146, 1); 
		this->pCanShm->ExtremeHotReq = this->pCanParse->extractValue<BYTE>(can_data, 147, 1); 
		this->pCanShm->ACEcoModeReq = this->pCanParse->extractValue<BYTE>(can_data, 148, 1); 
		this->pCanShm->BlowModeSwitchReq = this->pCanParse->extractValue<BYTE>(can_data, 149, 3); 
		this->pCanShm->ClockSynSet = this->pCanParse->extractValue<BYTE>(can_data, 152, 2); 
		this->pCanShm->ClockDisplayFormatSet = this->pCanParse->extractValue<BYTE>(can_data, 154, 2); 
		this->pCanShm->ACFilterReplacementReset = this->pCanParse->extractValue<BYTE>(can_data, 156, 1); 
		this->pCanShm->Li8LevelAdjCmd_HU = this->pCanParse->extractValue<BYTE>(can_data, 157, 3); 
		this->pCanShm->SounderVolume = this->pCanParse->extractValue<BYTE>(can_data, 160, 6); 
		this->pCanShm->PreviousICMode = this->pCanParse->extractValue<BYTE>(can_data, 166, 1); 
		this->pCanShm->NextICMode = this->pCanParse->extractValue<BYTE>(can_data, 167, 1); 
		this->pCanShm->TPMSResetRequest = this->pCanParse->extractValue<BYTE>(can_data, 168, 1); 
		this->pCanShm->PowerSt_HU = this->pCanParse->extractValue<BYTE>(can_data, 169, 1); 
		this->pCanShm->CDCModeSet = this->pCanParse->extractValue<BYTE>(can_data, 170, 3); 
		this->pCanShm->LuggageAutoUnlockFunSet = this->pCanParse->extractValue<BYTE>(can_data, 173, 2); 
		this->pCanShm->HU_HighpressureTankPortOpenReq = this->pCanParse->extractValue<BYTE>(can_data, 175, 1); 
		this->pCanShm->ComfortParkFuncReq = this->pCanParse->extractValue<BYTE>(can_data, 176, 2); 
		this->pCanShm->IntelligentAirOutletSet = this->pCanParse->extractValue<BYTE>(can_data, 182, 2); 
		this->pCanShm->EasyInOutFunSet_DSCU = this->pCanParse->extractValue<BYTE>(can_data, 184, 2); 
		this->pCanShm->AutoACModeFunSet = this->pCanParse->extractValue<BYTE>(can_data, 186, 4); 
		this->pCanShm->SSMSlidePositionReq = this->pCanParse->extractValue<BYTE>(can_data, 190, 7); 
		this->pCanShm->UnlockLightSignalSet = this->pCanParse->extractValue<BYTE>(can_data, 209, 3); 
		this->pCanShm->SSMSlideCloseButton = this->pCanParse->extractValue<BYTE>(can_data, 213, 1); 
		this->pCanShm->RetrieveUserConfigCmd1 = this->pCanParse->extractValue<BYTE>(can_data, 214, 1); 
		this->pCanShm->HourInfo_SubscribeStart1 = this->pCanParse->extractValue<BYTE>(can_data, 216, 5); 
		this->pCanShm->AtmLightModeSet = this->pCanParse->extractValue<BYTE>(can_data, 221, 3); 
		this->pCanShm->MinuteInfo_SubscribeStart1 = this->pCanParse->extractValue<BYTE>(can_data, 224, 6); 
		this->pCanShm->HourInfo_SubscribeStop1 = this->pCanParse->extractValue<BYTE>(can_data, 232, 5); 
		this->pCanShm->SDWFunctionReq = this->pCanParse->extractValue<BYTE>(can_data, 237, 2); 
		this->pCanShm->AtmLightFlashFrequencySet = this->pCanParse->extractValue<BYTE>(can_data, 239, 1); 
		this->pCanShm->MinuteInfo_SubscribeStop1 = this->pCanParse->extractValue<BYTE>(can_data, 240, 6); 
		this->pCanShm->SACCFunSet = this->pCanParse->extractValue<BYTE>(can_data, 246, 2); 
		this->pCanShm->APAFunctionReq = this->pCanParse->extractValue<BYTE>(can_data, 248, 2); 
		this->pCanShm->PSCFunctionReq = this->pCanParse->extractValue<BYTE>(can_data, 250, 2); 
		this->pCanShm->APAConfirm = this->pCanParse->extractValue<BYTE>(can_data, 252, 2); 
		this->pCanShm->APASwitchSt = this->pCanParse->extractValue<BYTE>(can_data, 254, 1); 
		this->pCanShm->PDCAutoActiveReq = this->pCanParse->extractValue<BYTE>(can_data, 255, 1); 
		this->pCanShm->VehicleModuleInvisible = this->pCanParse->extractValue<BYTE>(can_data, 256, 8); 
		this->pCanShm->HWAFunctionReq = this->pCanParse->extractValue<BYTE>(can_data, 264, 2); 
		this->pCanShm->ELKreFunctionReq = this->pCanParse->extractValue<BYTE>(can_data, 266, 2); 
		this->pCanShm->ASLFunctionReq = this->pCanParse->extractValue<BYTE>(can_data, 268, 2); 
		this->pCanShm->TSRFunctionReq = this->pCanParse->extractValue<BYTE>(can_data, 270, 2); 
		this->pCanShm->FCTAFunctionReq = this->pCanParse->extractValue<BYTE>(can_data, 272, 2); 
		this->pCanShm->PDC_AVM_Button = this->pCanParse->extractValue<BYTE>(can_data, 274, 1); 
		this->pCanShm->AtmLightFunctionReq_HU = this->pCanParse->extractValue<BYTE>(can_data, 275, 1); 
		this->pCanShm->AtmLightAutoOffFuncSet = this->pCanParse->extractValue<BYTE>(can_data, 276, 2); 
		this->pCanShm->AtmLightIndividualSet = this->pCanParse->extractValue<BYTE>(can_data, 278, 2); 
		this->pCanShm->AtmLightBrightnessAdj_HU = this->pCanParse->extractValue<BYTE>(can_data, 280, 8); 
		this->pCanShm->AtmLightColorSet_HU_R = this->pCanParse->extractValue<BYTE>(can_data, 288, 8); 
		this->pCanShm->AtmLightColorSet_HU_G = this->pCanParse->extractValue<BYTE>(can_data, 296, 8); 
		this->pCanShm->AtmLightColorSet_HU_B = this->pCanParse->extractValue<BYTE>(can_data, 304, 8); 
		this->pCanShm->VehicleBackLightBrightness = this->pCanParse->extractValue<BYTE>(can_data, 312, 8); 
		this->pCanShm->BrightnessAdj_SLEL = this->pCanParse->extractValue<BYTE>(can_data, 320, 8); 
		this->pCanShm->LEDsCmd_SLEL = this->pCanParse->extractValue<BYTE>(can_data, 328, 2); 
		this->pCanShm->FogLight_RearFunctionReq = this->pCanParse->extractValue<BYTE>(can_data, 332, 2); 
		this->pCanShm->LCDBackLightBrightness = this->pCanParse->extractValue<BYTE>(can_data, 336, 8); 
		this->pCanShm->IVI_OTAcontrol = this->pCanParse->extractValue<BYTE>(can_data, 344, 1); 
		this->pCanShm->ExteriorLightSwitchReq = this->pCanParse->extractValue<BYTE>(can_data, 345, 3); 
		this->pCanShm->ExteriorLightAutoReq = this->pCanParse->extractValue<BYTE>(can_data, 348, 1); 
		this->pCanShm->ExteriorLightOffReq = this->pCanParse->extractValue<BYTE>(can_data, 349, 1); 
		this->pCanShm->FrontCarStartAlertFunSet = this->pCanParse->extractValue<BYTE>(can_data, 350, 2); 
		this->pCanShm->AtmLightFrontStripReq = this->pCanParse->extractValue<BYTE>(can_data, 352, 2); 
		this->pCanShm->LogoLightReq = this->pCanParse->extractValue<BYTE>(can_data, 354, 2); 
		this->pCanShm->EasyInOutFunSet_PSCU = this->pCanParse->extractValue<BYTE>(can_data, 356, 2); 
		this->pCanShm->OMS_PassengerSeatOccupySt = this->pCanParse->extractValue<BYTE>(can_data, 358, 2); 
		this->pCanShm->HU_TargetBatterySOCSet = this->pCanParse->extractValue<BYTE>(can_data, 360, 8); 
		this->pCanShm->OMS_SeatOccupySt_RL = this->pCanParse->extractValue<BYTE>(can_data, 368, 2); 
		this->pCanShm->OMS_SeatOccupySt_RM = this->pCanParse->extractValue<BYTE>(can_data, 370, 2); 
		this->pCanShm->OMS_SeatOccupySt_RR = this->pCanParse->extractValue<BYTE>(can_data, 372, 2); 
		this->pCanShm->HU_FindLightReq = this->pCanParse->extractValue<BYTE>(can_data, 374, 2); 
		this->pCanShm->HU_StealthLightReq = this->pCanParse->extractValue<BYTE>(can_data, 376, 2); 
		this->pCanShm->OMS_DriverSeatOccupySt = this->pCanParse->extractValue<BYTE>(can_data, 378, 2); 
		this->pCanShm->WorkingSt_OMS = this->pCanParse->extractValue<BYTE>(can_data, 380, 1); 
		this->pCanShm->IVI_SoCTemp = this->pCanParse->extractValue<WORD>(can_data, 381, 11); 
		this->pCanShm->IVI_PMICTemp = this->pCanParse->extractValue<WORD>(can_data, 392, 11); 
		this->pCanShm->IVI_DDRTemp = this->pCanParse->extractValue<WORD>(can_data, 408, 11); 
		this->pCanShm->IVI_UFSTemp = this->pCanParse->extractValue<WORD>(can_data, 424, 11); 
		this->pCanShm->OMS_ChildLeft = this->pCanParse->extractValue<BYTE>(can_data, 435, 1); 
		this->pCanShm->ChargeAVASSet = this->pCanParse->extractValue<BYTE>(can_data, 436, 2); 
		this->pCanShm->MirrorIntPivotOutFuncSet_R = this->pCanParse->extractValue<BYTE>(can_data, 438, 2); 
		this->pCanShm->IVI_InnerAmplifierTemp = this->pCanParse->extractValue<WORD>(can_data, 440, 11); 
		this->pCanShm->OMS_ErrorStatus = this->pCanParse->extractValue<BYTE>(can_data, 451, 1); 
		this->pCanShm->OMS_SeatBeltWarning_Driver = this->pCanParse->extractValue<BYTE>(can_data, 452, 2); 
		this->pCanShm->OMS_SeatBeltWarning_Passenger = this->pCanParse->extractValue<BYTE>(can_data, 454, 2); 
		this->pCanShm->OMS_SeatBeltWarning_RL = this->pCanParse->extractValue<BYTE>(can_data, 456, 2); 
		this->pCanShm->OMS_SeatBeltWarning_RM = this->pCanParse->extractValue<BYTE>(can_data, 458, 2); 
		this->pCanShm->OMS_SeatBeltWarning_RR = this->pCanParse->extractValue<BYTE>(can_data, 460, 2); 
		this->pCanShm->OMS_ItemLeft = this->pCanParse->extractValue<BYTE>(can_data, 462, 1); 
		this->pCanShm->OMS_PetLeft = this->pCanParse->extractValue<BYTE>(can_data, 463, 1); 
		this->pCanShm->ChildSafeLockCmd_L_Door = this->pCanParse->extractValue<BYTE>(can_data, 464, 2); 
		this->pCanShm->ChildSafeLockCmd_R_Door = this->pCanParse->extractValue<BYTE>(can_data, 466, 2); 
		this->pCanShm->ChildSafeLockFunSet_L_Win = this->pCanParse->extractValue<BYTE>(can_data, 468, 2); 
		this->pCanShm->ChildSafeLockFunSet_R_Win = this->pCanParse->extractValue<BYTE>(can_data, 470, 2); 
		this->pCanShm->PLG_MemoryPositionSet = this->pCanParse->extractValue<BYTE>(can_data, 472, 7); 
		this->pCanShm->HU_FLWinPosReq = this->pCanParse->extractValue<BYTE>(can_data, 480, 7); 
		this->pCanShm->HU_FRWinPosReq = this->pCanParse->extractValue<BYTE>(can_data, 488, 7); 
		this->pCanShm->HU_RLWinPosReq = this->pCanParse->extractValue<BYTE>(can_data, 496, 7); 
		this->pCanShm->IncognitoMode = this->pCanParse->extractValue<BYTE>(can_data, 503, 1); 
		this->pCanShm->HU_RRWinPosReq = this->pCanParse->extractValue<BYTE>(can_data, 504, 7); 
	} break;
	case HU_2: { 
		UPDATE_AND_LENGTH_LOG(HU_2_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->Checksum_HU_2 = this->pCanParse->extractValue<BYTE>(can_data, 0, 8); 
		this->pCanShm->LiveCounter_HU_2 = this->pCanParse->extractValue<BYTE>(can_data, 8, 4); 
		this->pCanShm->WarningCmd_Tired = this->pCanParse->extractValue<BYTE>(can_data, 16, 2); 
		this->pCanShm->WarningCmd_Smoking = this->pCanParse->extractValue<BYTE>(can_data, 19, 1); 
		this->pCanShm->WarningCmd_Phone = this->pCanParse->extractValue<BYTE>(can_data, 20, 1); 
		this->pCanShm->DSM_MovementCmd = this->pCanParse->extractValue<BYTE>(can_data, 21, 3); 
		this->pCanShm->WorkingSt_DSM = this->pCanParse->extractValue<BYTE>(can_data, 24, 1); 
		this->pCanShm->ErrorSt_DSM = this->pCanParse->extractValue<BYTE>(can_data, 25, 1); 
		this->pCanShm->WarningCmd_Distraction = this->pCanParse->extractValue<BYTE>(can_data, 30, 2); 
		this->pCanShm->ORM_HorizontalPositionDataSet = this->pCanParse->extractValue<BYTE>(can_data, 32, 8); 
		this->pCanShm->ORM_VerticalPositionDataSet = this->pCanParse->extractValue<BYTE>(can_data, 40, 8); 
		this->pCanShm->HU_HCUIndividualModeSet_Accel = this->pCanParse->extractValue<BYTE>(can_data, 80, 3); 
		this->pCanShm->HU_HCUIndividualModeSet_SlipEnerRec = this->pCanParse->extractValue<BYTE>(can_data, 83, 3); 
		this->pCanShm->RemainingDriveDistanceSet = this->pCanParse->extractValue<BYTE>(can_data, 86, 2); 
		this->pCanShm->CruiseSpeedSettingC = this->pCanParse->extractValue<BYTE>(can_data, 88, 8); 
		this->pCanShm->SpeedLimitSet = this->pCanParse->extractValue<BYTE>(can_data, 96, 4); 
		this->pCanShm->HU_ChargingCmd = this->pCanParse->extractValue<BYTE>(can_data, 108, 2); 
		this->pCanShm->NoReachLimitContinueChargeSet = this->pCanParse->extractValue<BYTE>(can_data, 110, 1); 
		this->pCanShm->ChargingHeatSet = this->pCanParse->extractValue<BYTE>(can_data, 111, 1); 
		this->pCanShm->ACChargingPortUnlockRequest_HU = this->pCanParse->extractValue<BYTE>(can_data, 112, 1); 
		this->pCanShm->TempControlButtom = this->pCanParse->extractValue<BYTE>(can_data, 116, 1); 
		this->pCanShm->HU_EngyRecovGradeCmd = this->pCanParse->extractValue<BYTE>(can_data, 117, 3); 
		this->pCanShm->HU_EngyRecovFuncReq = this->pCanParse->extractValue<BYTE>(can_data, 120, 2); 
		this->pCanShm->HU_AirbagReq_Passenger = this->pCanParse->extractValue<BYTE>(can_data, 122, 2); 
		this->pCanShm->HU_CreepModeCmd = this->pCanParse->extractValue<BYTE>(can_data, 124, 1); 
		this->pCanShm->HU_HybridModeSet = this->pCanParse->extractValue<BYTE>(can_data, 125, 3); 
		this->pCanShm->NS_SwitchSet = this->pCanParse->extractValue<BYTE>(can_data, 128, 2); 
		this->pCanShm->HU_NoiseSimulationFuncReq = this->pCanParse->extractValue<BYTE>(can_data, 130, 2); 
		this->pCanShm->HU_AVHFunctionReq = this->pCanParse->extractValue<BYTE>(can_data, 132, 2); 
		this->pCanShm->InstrumentLightSet = this->pCanParse->extractValue<BYTE>(can_data, 134, 2); 
		this->pCanShm->InstrucmentModeSwitch = this->pCanParse->extractValue<BYTE>(can_data, 136, 3); 
		this->pCanShm->NavChargestationSwitch = this->pCanParse->extractValue<BYTE>(can_data, 139, 1); 
		this->pCanShm->NavCurrRoadType = this->pCanParse->extractValue<BYTE>(can_data, 140, 4); 
		this->pCanShm->NavCountryCode = this->pCanParse->extractValue<BYTE>(can_data, 152, 8); 
		this->pCanShm->NavSpeedLimit = this->pCanParse->extractValue<BYTE>(can_data, 160, 8); 
		this->pCanShm->NavSpeedLimitStatus = this->pCanParse->extractValue<BYTE>(can_data, 168, 2); 
		this->pCanShm->NavSpeedLimitUnits = this->pCanParse->extractValue<BYTE>(can_data, 170, 2); 
		this->pCanShm->LanguageSet = this->pCanParse->extractValue<BYTE>(can_data, 172, 4); 
		this->pCanShm->PLGHeightReq = this->pCanParse->extractValue<BYTE>(can_data, 176, 7); 
		this->pCanShm->ScreenPressPosition_X = this->pCanParse->extractValue<WORD>(can_data, 184, 11); 
		this->pCanShm->PositionIndividualWriteSet = this->pCanParse->extractValue<BYTE>(can_data, 195, 1); 
		this->pCanShm->ORMPositionWriteSet = this->pCanParse->extractValue<BYTE>(can_data, 196, 3); 
		this->pCanShm->ScreenPressPosition_Y = this->pCanParse->extractValue<WORD>(can_data, 200, 11); 
		this->pCanShm->AVS_TouchEventType = this->pCanParse->extractValue<BYTE>(can_data, 211, 2); 
		this->pCanShm->AVSSt = this->pCanParse->extractValue<BYTE>(can_data, 213, 1); 
		this->pCanShm->AVSViewtype = this->pCanParse->extractValue<BYTE>(can_data, 214, 2); 
		this->pCanShm->AVSViewMode = this->pCanParse->extractValue<BYTE>(can_data, 216, 4); 
		this->pCanShm->LanguageTypeSt_AVS = this->pCanParse->extractValue<BYTE>(can_data, 220, 4); 
		this->pCanShm->AVSErrorSt = this->pCanParse->extractValue<BYTE>(can_data, 224, 1); 
		this->pCanShm->AVSCameraErrorSt_Front = this->pCanParse->extractValue<BYTE>(can_data, 225, 1); 
		this->pCanShm->AVSCameraErrorSt_Rear = this->pCanParse->extractValue<BYTE>(can_data, 226, 1); 
		this->pCanShm->AVSCameraErrorSt_Left = this->pCanParse->extractValue<BYTE>(can_data, 227, 1); 
		this->pCanShm->AVSCameraErrorSt_Right = this->pCanParse->extractValue<BYTE>(can_data, 228, 1); 
		this->pCanShm->DynamicPGSSt_AVS = this->pCanParse->extractValue<BYTE>(can_data, 229, 1); 
		this->pCanShm->MODSt_AVS = this->pCanParse->extractValue<BYTE>(can_data, 230, 1); 
		this->pCanShm->MODWarning_Front = this->pCanParse->extractValue<BYTE>(can_data, 231, 1); 
		this->pCanShm->MODWarning_Rear = this->pCanParse->extractValue<BYTE>(can_data, 232, 1); 
		this->pCanShm->AVSTurnLightFollowupFunctionSt = this->pCanParse->extractValue<BYTE>(can_data, 233, 1); 
		this->pCanShm->SwitchScreenRequest_AVS = this->pCanParse->extractValue<BYTE>(can_data, 234, 2); 
		this->pCanShm->AVSCameraBlockageSt_Front = this->pCanParse->extractValue<BYTE>(can_data, 236, 1); 
		this->pCanShm->AVSCameraBlockageSt_Rear = this->pCanParse->extractValue<BYTE>(can_data, 237, 1); 
		this->pCanShm->AVSCameraBlockageSt_Left = this->pCanParse->extractValue<BYTE>(can_data, 238, 1); 
		this->pCanShm->AVSCameraBlockageSt_Right = this->pCanParse->extractValue<BYTE>(can_data, 239, 1); 
		this->pCanShm->BlindSpotFilledFunctionInd = this->pCanParse->extractValue<BYTE>(can_data, 240, 1); 
		this->pCanShm->FoundSlotBuzzerTip = this->pCanParse->extractValue<BYTE>(can_data, 241, 1); 
		this->pCanShm->AVS_PDWarning_Front = this->pCanParse->extractValue<BYTE>(can_data, 242, 1); 
		this->pCanShm->AVS_PDWarning_Rear = this->pCanParse->extractValue<BYTE>(can_data, 243, 1); 
		this->pCanShm->AVS_AbnormalTip = this->pCanParse->extractValue<BYTE>(can_data, 244, 3); 
		this->pCanShm->OverspeedAlarmValueSet = this->pCanParse->extractValue<BYTE>(can_data, 248, 5); 
		this->pCanShm->OutsideRearMirrorPosReq = this->pCanParse->extractValue<BYTE>(can_data, 253, 3); 
		this->pCanShm->IgnitionOffButton = this->pCanParse->extractValue<BYTE>(can_data, 256, 1); 
		this->pCanShm->HU_FLseatHeatLevelSet = this->pCanParse->extractValue<BYTE>(can_data, 257, 3); 
		this->pCanShm->OutsideRearMirrorSelect = this->pCanParse->extractValue<BYTE>(can_data, 260, 1); 
		this->pCanShm->HU_FRseatHeatLevelSet = this->pCanParse->extractValue<BYTE>(can_data, 261, 3); 
		this->pCanShm->ECALLconfirmReq = this->pCanParse->extractValue<BYTE>(can_data, 264, 2); 
		this->pCanShm->HU_FLseatVentLevelSet = this->pCanParse->extractValue<BYTE>(can_data, 266, 3); 
		this->pCanShm->HU_FRseatVentLevelSet = this->pCanParse->extractValue<BYTE>(can_data, 269, 3); 
		this->pCanShm->BlueToothPhoneSt = this->pCanParse->extractValue<BYTE>(can_data, 272, 1); 
		this->pCanShm->BlueToothPhoneACReduceSet = this->pCanParse->extractValue<BYTE>(can_data, 273, 2); 
		this->pCanShm->AntiTheftTrigger = this->pCanParse->extractValue<BYTE>(can_data, 275, 1); 
		this->pCanShm->OutsideRearMirrorHeatReq = this->pCanParse->extractValue<BYTE>(can_data, 276, 2); 
		this->pCanShm->OutsideRearMirrorFoldReq = this->pCanParse->extractValue<BYTE>(can_data, 278, 2); 
		this->pCanShm->RepairWiperFunctionReq = this->pCanParse->extractValue<BYTE>(can_data, 286, 2); 
		this->pCanShm->DriveDistanceReset = this->pCanParse->extractValue<BYTE>(can_data, 288, 1); 
		this->pCanShm->Assign_Ctrl = this->pCanParse->extractValue<BYTE>(can_data, 289, 1); 
		this->pCanShm->DaytimeRunningLi8FuncReq = this->pCanParse->extractValue<BYTE>(can_data, 290, 1); 
		this->pCanShm->CountIDSelect = this->pCanParse->extractValue<BYTE>(can_data, 293, 3); 
		this->pCanShm->NavDistancetoCharge = this->pCanParse->extractValue<WORD>(can_data, 296, 16); 
		this->pCanShm->FRSeatSmartHeatSet = this->pCanParse->extractValue<BYTE>(can_data, 316, 2); 
		this->pCanShm->FLSeatUserDefinePosMemorizeSet = this->pCanParse->extractValue<BYTE>(can_data, 318, 1); 
		this->pCanShm->FRSeatUserDefinePosMemorizeSet = this->pCanParse->extractValue<BYTE>(can_data, 319, 1); 
		this->pCanShm->HU_RLseatHeatLevelSet = this->pCanParse->extractValue<BYTE>(can_data, 320, 3); 
		this->pCanShm->HU_RRseatHeatLevelSet = this->pCanParse->extractValue<BYTE>(can_data, 323, 3); 
		this->pCanShm->LeaveCarPosTriggerConditionSet = this->pCanParse->extractValue<BYTE>(can_data, 326, 2); 
		this->pCanShm->HU_RLseatVentLevelSet = this->pCanParse->extractValue<BYTE>(can_data, 328, 3); 
		this->pCanShm->HU_RRseatVentLevelSet = this->pCanParse->extractValue<BYTE>(can_data, 331, 3); 
		this->pCanShm->PSCUCountIDSelect = this->pCanParse->extractValue<BYTE>(can_data, 334, 2); 
		this->pCanShm->ElectricSuctionDoorFunSet_FL = this->pCanParse->extractValue<BYTE>(can_data, 336, 2); 
		this->pCanShm->ElectricSuctionDoorFunSet_RL = this->pCanParse->extractValue<BYTE>(can_data, 338, 2); 
		this->pCanShm->ElectricSuctionDoorFunSet_FR = this->pCanParse->extractValue<BYTE>(can_data, 340, 2); 
		this->pCanShm->ElectricSuctionDoorFunSet_RR = this->pCanParse->extractValue<BYTE>(can_data, 342, 2); 
		this->pCanShm->CurPosDriverSeatLengthMotorSet = this->pCanParse->extractValue<BYTE>(can_data, 368, 7); 
		this->pCanShm->DriverSeatLumbarUpReq = this->pCanParse->extractValue<BYTE>(can_data, 375, 1); 
		this->pCanShm->CurPosDriverSeatHeightMotorSet = this->pCanParse->extractValue<BYTE>(can_data, 376, 7); 
		this->pCanShm->DriverSeatLumbarDownReq = this->pCanParse->extractValue<BYTE>(can_data, 383, 1); 
		this->pCanShm->CurPosDriverSeatReclineMotorSet = this->pCanParse->extractValue<BYTE>(can_data, 384, 7); 
		this->pCanShm->DriverSeatLumbarForwardReq = this->pCanParse->extractValue<BYTE>(can_data, 391, 1); 
		this->pCanShm->CurPosDriverSeatCushionMotorSet = this->pCanParse->extractValue<BYTE>(can_data, 392, 7); 
		this->pCanShm->DriverSeatLumbarBackwardReq = this->pCanParse->extractValue<BYTE>(can_data, 399, 1); 
		this->pCanShm->DriverSeatLengthMotorPosWrite = this->pCanParse->extractValue<BYTE>(can_data, 400, 7); 
		this->pCanShm->DriverSeatHeigthMotorPosWrite = this->pCanParse->extractValue<BYTE>(can_data, 408, 7); 
		this->pCanShm->CurPosPassengerSeatLengthMotorSet = this->pCanParse->extractValue<BYTE>(can_data, 416, 7); 
		this->pCanShm->PassengerSeatLumbarUpReq = this->pCanParse->extractValue<BYTE>(can_data, 423, 1); 
		this->pCanShm->CurPosPassengerSeatHeightMotorSet = this->pCanParse->extractValue<BYTE>(can_data, 424, 7); 
		this->pCanShm->PassengerSeatLumbarDownReq = this->pCanParse->extractValue<BYTE>(can_data, 431, 1); 
		this->pCanShm->CurPosPassengerSeatReclineMotorSet = this->pCanParse->extractValue<BYTE>(can_data, 432, 7); 
		this->pCanShm->PassengerSeatLumbarForwardReq = this->pCanParse->extractValue<BYTE>(can_data, 439, 1); 
		this->pCanShm->CurPosPassengerSeatLegUpDownMotorSet = this->pCanParse->extractValue<BYTE>(can_data, 456, 7); 
		this->pCanShm->PassengerSeatLumbarBackwardReq = this->pCanParse->extractValue<BYTE>(can_data, 463, 1); 
		this->pCanShm->DSCUPosUpdateReq = this->pCanParse->extractValue<BYTE>(can_data, 465, 3); 
		this->pCanShm->DSCUMemorizePosSet = this->pCanParse->extractValue<BYTE>(can_data, 468, 3); 
		this->pCanShm->PSCUMemorizePosSet = this->pCanParse->extractValue<BYTE>(can_data, 471, 3); 
		this->pCanShm->DriverPosTriggerConditionSet = this->pCanParse->extractValue<BYTE>(can_data, 474, 2); 
		this->pCanShm->DSCUPositionReq = this->pCanParse->extractValue<BYTE>(can_data, 476, 3); 
		this->pCanShm->PSCUPositionReq = this->pCanParse->extractValue<BYTE>(can_data, 479, 3); 
		this->pCanShm->HU_DischargeLimitSet = this->pCanParse->extractValue<BYTE>(can_data, 496, 7); 
		this->pCanShm->HU_ChargeLimitSet = this->pCanParse->extractValue<BYTE>(can_data, 504, 7); 
	} break;
	case HU_3: { 
		UPDATE_AND_LENGTH_LOG(HU_3_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->Checksum_HU_3 = this->pCanParse->extractValue<BYTE>(can_data, 0, 8); 
		this->pCanShm->LiveCounter_HU_3 = this->pCanParse->extractValue<BYTE>(can_data, 8, 4); 
		this->pCanShm->Driver_L_HorizontalPos_Req = this->pCanParse->extractValue<BYTE>(can_data, 16, 8); 
		this->pCanShm->Driver_L_VerticalPos_Req = this->pCanParse->extractValue<BYTE>(can_data, 24, 8); 
		this->pCanShm->Driver_R_HorizontalPos_Req = this->pCanParse->extractValue<BYTE>(can_data, 32, 8); 
		this->pCanShm->Driver_R_VerticalPos_Req = this->pCanParse->extractValue<BYTE>(can_data, 40, 8); 
		this->pCanShm->Passenger_L_HorizontalPos_Req = this->pCanParse->extractValue<BYTE>(can_data, 48, 8); 
		this->pCanShm->Passenger_L_VerticalPos_Req = this->pCanParse->extractValue<BYTE>(can_data, 56, 8); 
		this->pCanShm->Passenger_R_HorizontalPos_Req = this->pCanParse->extractValue<BYTE>(can_data, 64, 8); 
		this->pCanShm->Passenger_R_VerticalPos_Req = this->pCanParse->extractValue<BYTE>(can_data, 72, 8); 
		this->pCanShm->Driver_BlowMode_Req = this->pCanParse->extractValue<BYTE>(can_data, 80, 3); 
		this->pCanShm->Passenger_BlowMode_Req = this->pCanParse->extractValue<BYTE>(can_data, 83, 3); 
		this->pCanShm->Driver_L_OutletOpenCloseReq = this->pCanParse->extractValue<BYTE>(can_data, 100, 2); 
		this->pCanShm->Driver_R_OutletOpenCloseReq = this->pCanParse->extractValue<BYTE>(can_data, 102, 2); 
		this->pCanShm->Passenger_L_OutletOpenCloseReq = this->pCanParse->extractValue<BYTE>(can_data, 104, 2); 
		this->pCanShm->Passenger_R_OutletOpenCloseReq = this->pCanParse->extractValue<BYTE>(can_data, 106, 2); 
		this->pCanShm->IVI_TotalPowerConsumption = this->pCanParse->extractValue<DWORD>(can_data, 128, 24); 
	} break;
	case IBC_Diag_Req: { 
		UPDATE_AND_LENGTH_LOG(IBC_Diag_Req_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->IBC_Phy_Req_Data = this->pCanParse->extractValue<BYTE>(can_data, 504, 8); 
	} break;
	case IBC_Diag_Resp: { 
		UPDATE_AND_LENGTH_LOG(IBC_Diag_Resp_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->IBC_Phy_Resp_Data = this->pCanParse->extractValue<BYTE>(can_data, 504, 8); 
	} break;
	case IC_1: { 
		UPDATE_AND_LENGTH_LOG(IC_1_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->Checksum_IC_1 = this->pCanParse->extractValue<BYTE>(can_data, 0, 8); 
		this->pCanShm->LiveCounter_IC_1 = this->pCanParse->extractValue<BYTE>(can_data, 8, 4); 
		this->pCanShm->FuelValue = this->pCanParse->extractValue<BYTE>(can_data, 16, 8); 
		this->pCanShm->FuelValue_unfiler = this->pCanParse->extractValue<BYTE>(can_data, 24, 8); 
		this->pCanShm->FuelValue_ShortGrould_ErrorSt = this->pCanParse->extractValue<BYTE>(can_data, 32, 1); 
		this->pCanShm->FuelValue_ShortPower_ErrorSt = this->pCanParse->extractValue<BYTE>(can_data, 33, 1); 
		this->pCanShm->FuelValue_OverRange_ErrorSt = this->pCanParse->extractValue<BYTE>(can_data, 34, 1); 
		this->pCanShm->FuelLevelWarning = this->pCanParse->extractValue<BYTE>(can_data, 35, 1); 
		this->pCanShm->FuelLevel = this->pCanParse->extractValue<BYTE>(can_data, 36, 4); 
		this->pCanShm->LongTimeFuelConsumption = this->pCanParse->extractValue<WORD>(can_data, 40, 9); 
		this->pCanShm->TimingChargeRequest = this->pCanParse->extractValue<BYTE>(can_data, 49, 3); 
		this->pCanShm->ShortTimeFuelConsumption = this->pCanParse->extractValue<WORD>(can_data, 56, 9); 
		this->pCanShm->OverspeedAlarmValueSt = this->pCanParse->extractValue<BYTE>(can_data, 65, 5); 
		this->pCanShm->System_ErrorSt = this->pCanParse->extractValue<BYTE>(can_data, 71, 1); 
		this->pCanShm->ClockDisplayFormatSt = this->pCanParse->extractValue<BYTE>(can_data, 72, 1); 
		this->pCanShm->ClockSynSt = this->pCanParse->extractValue<BYTE>(can_data, 73, 1); 
		this->pCanShm->Check_ACCmessage = this->pCanParse->extractValue<BYTE>(can_data, 74, 1); 
		this->pCanShm->HandParkingBrakeSt = this->pCanParse->extractValue<BYTE>(can_data, 75, 2); 
		this->pCanShm->Response_ASLdriver = this->pCanParse->extractValue<BYTE>(can_data, 77, 2); 
		this->pCanShm->OdometerValue = this->pCanParse->extractValue<DWORD>(can_data, 79, 25); 
		this->pCanShm->AverageSpeed = this->pCanParse->extractValue<BYTE>(can_data, 104, 8); 
		this->pCanShm->RemainOdometer = this->pCanParse->extractValue<WORD>(can_data, 120, 14); 
		this->pCanShm->MaintenanceOdometer = this->pCanParse->extractValue<WORD>(can_data, 136, 14); 
		this->pCanShm->MaintainceIndication = this->pCanParse->extractValue<BYTE>(can_data, 152, 1); 
		this->pCanShm->EngineCoolantOverTempWarning = this->pCanParse->extractValue<BYTE>(can_data, 153, 1); 
		this->pCanShm->EngineOilPressure = this->pCanParse->extractValue<BYTE>(can_data, 154, 1); 
		this->pCanShm->BrakeLiquidWarning = this->pCanParse->extractValue<BYTE>(can_data, 155, 1); 
		this->pCanShm->LeaveCarItemRemindInd = this->pCanParse->extractValue<BYTE>(can_data, 156, 1); 
		this->pCanShm->Preemptive_Ctrl = this->pCanParse->extractValue<BYTE>(can_data, 157, 1); 
		this->pCanShm->RearBeltWarningFunctionSt = this->pCanParse->extractValue<BYTE>(can_data, 158, 2); 
		this->pCanShm->OdometerValue_HEV = this->pCanParse->extractValue<DWORD>(can_data, 175, 25); 
	} break;
	case IC_2: { 
		UPDATE_AND_LENGTH_LOG(IC_2_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->Checksum_IC_2 = this->pCanParse->extractValue<BYTE>(can_data, 0, 8); 
		this->pCanShm->LiveCounter_IC_2 = this->pCanParse->extractValue<BYTE>(can_data, 8, 4); 
		this->pCanShm->AverageSpeedA = this->pCanParse->extractValue<BYTE>(can_data, 16, 8); 
		this->pCanShm->AverageSpeedB = this->pCanParse->extractValue<BYTE>(can_data, 24, 8); 
		this->pCanShm->AverageSpeedC = this->pCanParse->extractValue<BYTE>(can_data, 32, 8); 
		this->pCanShm->ShortPowerConsumption = this->pCanParse->extractValue<WORD>(can_data, 40, 14); 
		this->pCanShm->ShortOdometerA = this->pCanParse->extractValue<DWORD>(can_data, 54, 17); 
		this->pCanShm->ShortOdometerB = this->pCanParse->extractValue<DWORD>(can_data, 72, 17); 
		this->pCanShm->IC_AveragePowerConsumptionD = this->pCanParse->extractValue<WORD>(can_data, 93, 11); 
		this->pCanShm->IC_AveragePowerConsumptionA = this->pCanParse->extractValue<WORD>(can_data, 104, 11); 
		this->pCanShm->IC_AveragePowerConsumptionB = this->pCanParse->extractValue<WORD>(can_data, 117, 11); 
		this->pCanShm->IC_AveragePowerConsumptionC = this->pCanParse->extractValue<WORD>(can_data, 128, 11); 
		this->pCanShm->DriveTimeA = this->pCanParse->extractValue<WORD>(can_data, 160, 16); 
		this->pCanShm->DriveTimeB = this->pCanParse->extractValue<WORD>(can_data, 176, 16); 
		this->pCanShm->SubscribeTimingCharSetResult1 = this->pCanParse->extractValue<BYTE>(can_data, 200, 2); 
		this->pCanShm->SubscribeTimingCharSet1_IC = this->pCanParse->extractValue<BYTE>(can_data, 202, 1); 
		this->pCanShm->HourInfo_SubscribeStart1_IC = this->pCanParse->extractValue<BYTE>(can_data, 203, 5); 
		this->pCanShm->MinuteInfo_SubscribeStart1_IC = this->pCanParse->extractValue<BYTE>(can_data, 208, 6); 
		this->pCanShm->HourInfo_SubscribeStop1_IC = this->pCanParse->extractValue<BYTE>(can_data, 216, 5); 
		this->pCanShm->MinuteInfo_SubscribeStop1_IC = this->pCanParse->extractValue<BYTE>(can_data, 224, 6); 
		this->pCanShm->LCDBackLightModeSt = this->pCanParse->extractValue<BYTE>(can_data, 230, 2); 
		this->pCanShm->LCDBackLightBrightnessSt = this->pCanParse->extractValue<BYTE>(can_data, 232, 8); 
		this->pCanShm->SoundSwitchReq_IC = this->pCanParse->extractValue<BYTE>(can_data, 240, 4); 
		this->pCanShm->AverageSpeedD = this->pCanParse->extractValue<BYTE>(can_data, 248, 8); 
		this->pCanShm->DriveTimeD = this->pCanParse->extractValue<WORD>(can_data, 256, 16); 
		this->pCanShm->ShortOdometerD = this->pCanParse->extractValue<DWORD>(can_data, 272, 17); 
		this->pCanShm->DriveTimeC = this->pCanParse->extractValue<WORD>(can_data, 296, 16); 
		this->pCanShm->ShortOdometerC = this->pCanParse->extractValue<DWORD>(can_data, 312, 17); 
		this->pCanShm->IC_AverageFuelConsumptionA = this->pCanParse->extractValue<BYTE>(can_data, 336, 8); 
		this->pCanShm->IC_AverageFuelConsumptionB = this->pCanParse->extractValue<BYTE>(can_data, 344, 8); 
		this->pCanShm->IC_AverageFuelConsumptionC = this->pCanParse->extractValue<BYTE>(can_data, 352, 8); 
		this->pCanShm->IC_AverageFuelConsumptionD = this->pCanParse->extractValue<BYTE>(can_data, 360, 8); 
	} break;
	case IC_3: { 
		UPDATE_AND_LENGTH_LOG(IC_3_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->YearInfo = this->pCanParse->extractValue<BYTE>(can_data, 16, 7); 
		this->pCanShm->MonthInfo = this->pCanParse->extractValue<BYTE>(can_data, 23, 4); 
		this->pCanShm->DayInfo = this->pCanParse->extractValue<BYTE>(can_data, 27, 7); 
		this->pCanShm->HourInfo = this->pCanParse->extractValue<BYTE>(can_data, 34, 5); 
		this->pCanShm->MinuteInfo = this->pCanParse->extractValue<BYTE>(can_data, 39, 6); 
		this->pCanShm->SecondInfo = this->pCanParse->extractValue<BYTE>(can_data, 45, 6); 
		this->pCanShm->IC_DrivePowerConsumptionA = this->pCanParse->extractValue<DWORD>(can_data, 55, 17); 
		this->pCanShm->IC_DrivePowerConsumptionB = this->pCanParse->extractValue<DWORD>(can_data, 78, 17); 
		this->pCanShm->IC_DrivePowerConsumptionC = this->pCanParse->extractValue<DWORD>(can_data, 95, 17); 
		this->pCanShm->IC_ACPowerConsumptionA = this->pCanParse->extractValue<DWORD>(can_data, 112, 17); 
		this->pCanShm->IC_ACPowerConsumptionB = this->pCanParse->extractValue<DWORD>(can_data, 135, 17); 
		this->pCanShm->IC_ACPowerConsumptionC = this->pCanParse->extractValue<DWORD>(can_data, 152, 17); 
		this->pCanShm->IC_DischargePowerConsumptionA = this->pCanParse->extractValue<DWORD>(can_data, 172, 17); 
		this->pCanShm->IC_DischargePowerConsumptionB = this->pCanParse->extractValue<DWORD>(can_data, 192, 17); 
		this->pCanShm->IC_DischargePowerConsumptionC = this->pCanParse->extractValue<DWORD>(can_data, 209, 17); 
		this->pCanShm->IC_OtherPowerConsumptionA = this->pCanParse->extractValue<DWORD>(can_data, 228, 17); 
		this->pCanShm->IC_OtherPowerConsumptionB = this->pCanParse->extractValue<DWORD>(can_data, 247, 17); 
		this->pCanShm->IC_OtherPowerConsumptionC = this->pCanParse->extractValue<DWORD>(can_data, 264, 17); 
	} break;
	case IC_4: { 
		UPDATE_AND_LENGTH_LOG(IC_4_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->Checksum_IC_4 = this->pCanParse->extractValue<BYTE>(can_data, 0, 8); 
		this->pCanShm->LiveCounter_IC_4 = this->pCanParse->extractValue<BYTE>(can_data, 8, 4); 
		this->pCanShm->IndicationSpeedIC = this->pCanParse->extractValue<BYTE>(can_data, 16, 8); 
	} break;
	case IFC_Diag_Req: { 
		UPDATE_AND_LENGTH_LOG(IFC_Diag_Req_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->IFC_Phy_Req_Data = this->pCanParse->extractValue<BYTE>(can_data, 504, 8); 
	} break;
	case IFC_Diag_Resp: { 
		UPDATE_AND_LENGTH_LOG(IFC_Diag_Resp_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->IFC_Phy_Resp_Data = this->pCanParse->extractValue<BYTE>(can_data, 504, 8); 
	} break;
	case IVI_Diag_Req: { 
		UPDATE_AND_LENGTH_LOG(IVI_Diag_Req_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->IVI_Phy_Req_Data = this->pCanParse->extractValue<BYTE>(can_data, 504, 8); 
	} break;
	case IVI_Diag_Resp: { 
		UPDATE_AND_LENGTH_LOG(IVI_Diag_Resp_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->IVI_Phy_Resp_Data = this->pCanParse->extractValue<BYTE>(can_data, 504, 8); 
	} break;
	case IVI_indentify: { 
		UPDATE_AND_LENGTH_LOG(IVI_indentify_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->MessageType_IVI_GW = this->pCanParse->extractValue<BYTE>(can_data, 0, 3); 
		this->pCanShm->IdentifyReq_IVI_GW = this->pCanParse->extractValue<BYTE>(can_data, 3, 1); 
		this->pCanShm->Key_IVI_GW = this->pCanParse->extractValue<LLWORD>(can_data, 8, 64); 
	} break;
	case LCDA_1: { 
		UPDATE_AND_LENGTH_LOG(LCDA_1_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->WorkingSt_LCDA = this->pCanParse->extractValue<BYTE>(can_data, 16, 1); 
		this->pCanShm->ErrorSt_LCDA = this->pCanParse->extractValue<BYTE>(can_data, 17, 1); 
		this->pCanShm->WarningCmd_LCDA_Left = this->pCanParse->extractValue<BYTE>(can_data, 18, 2); 
		this->pCanShm->WarningCmd_LCDA_Right = this->pCanParse->extractValue<BYTE>(can_data, 20, 2); 
		this->pCanShm->RCTA_st = this->pCanParse->extractValue<BYTE>(can_data, 22, 1); 
		this->pCanShm->RCW_st = this->pCanParse->extractValue<BYTE>(can_data, 23, 1); 
		this->pCanShm->WarningCmd_RCTA_left = this->pCanParse->extractValue<BYTE>(can_data, 24, 1); 
		this->pCanShm->BuzzerCmd_RCTA_Left = this->pCanParse->extractValue<BYTE>(can_data, 25, 1); 
		this->pCanShm->WarningCmd_RCTA_Right = this->pCanParse->extractValue<BYTE>(can_data, 26, 1); 
		this->pCanShm->BuzzerCmd_RCTA_Right = this->pCanParse->extractValue<BYTE>(can_data, 27, 1); 
		this->pCanShm->CollisionWarningCmd_Rear = this->pCanParse->extractValue<BYTE>(can_data, 28, 1); 
		this->pCanShm->WarningLightBrightnessLevel = this->pCanParse->extractValue<BYTE>(can_data, 32, 5); 
		this->pCanShm->WarningCmd_DOW_Left = this->pCanParse->extractValue<BYTE>(can_data, 40, 2); 
		this->pCanShm->WarningCmd_DOW_Right = this->pCanParse->extractValue<BYTE>(can_data, 42, 2); 
		this->pCanShm->DOW_St = this->pCanParse->extractValue<BYTE>(can_data, 44, 1); 
		this->pCanShm->BuzzerCmd_DOW_FL = this->pCanParse->extractValue<BYTE>(can_data, 45, 1); 
		this->pCanShm->BuzzerCmd_DOW_FR = this->pCanParse->extractValue<BYTE>(can_data, 46, 1); 
		this->pCanShm->BuzzerCmd_DOW_RL = this->pCanParse->extractValue<BYTE>(can_data, 47, 1); 
		this->pCanShm->BuzzerCmd_DOW_RR = this->pCanParse->extractValue<BYTE>(can_data, 48, 1); 
		this->pCanShm->BuzzerSpeechSoundsCmd_DOW_FL = this->pCanParse->extractValue<BYTE>(can_data, 49, 1); 
		this->pCanShm->BuzzerSpeechSoundsCmd_DOW_FR = this->pCanParse->extractValue<BYTE>(can_data, 50, 1); 
		this->pCanShm->BuzzerSpeechSoundsCmd_DOW_RL = this->pCanParse->extractValue<BYTE>(can_data, 51, 1); 
		this->pCanShm->BuzzerSpeechSoundsCmd_DOW_RR = this->pCanParse->extractValue<BYTE>(can_data, 52, 1); 
		this->pCanShm->DOWSpeechSounds_St = this->pCanParse->extractValue<BYTE>(can_data, 53, 1); 
		this->pCanShm->LCDABliSts = this->pCanParse->extractValue<BYTE>(can_data, 54, 1); 
		this->pCanShm->CalibrationSt_LCDA = this->pCanParse->extractValue<BYTE>(can_data, 56, 2); 
		this->pCanShm->LCDASBliSts_LCDA = this->pCanParse->extractValue<BYTE>(can_data, 58, 1); 
		this->pCanShm->CalibrationSt_LCDAS_LCDA = this->pCanParse->extractValue<BYTE>(can_data, 59, 2); 
		this->pCanShm->LCW_BSD_St = this->pCanParse->extractValue<BYTE>(can_data, 61, 1); 
		this->pCanShm->WarningCmd_RCTB_Left = this->pCanParse->extractValue<BYTE>(can_data, 63, 1); 
		this->pCanShm->BuzzerCmd_RCTB_Left = this->pCanParse->extractValue<BYTE>(can_data, 64, 1); 
		this->pCanShm->WarningCmd_RCTB_Right = this->pCanParse->extractValue<BYTE>(can_data, 66, 1); 
		this->pCanShm->BuzzerCmd_RCTB_Right = this->pCanParse->extractValue<BYTE>(can_data, 67, 1); 
	} break;
	case LCDAM_Diag_Req: { 
		UPDATE_AND_LENGTH_LOG(LCDAM_Diag_Req_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->LCDAM_Phy_Req_Data = this->pCanParse->extractValue<BYTE>(can_data, 504, 8); 
	} break;
	case LCDAM_Diag_Resp: { 
		UPDATE_AND_LENGTH_LOG(LCDAM_Diag_Resp_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->LCDAM_Phy_Resp_Data = this->pCanParse->extractValue<BYTE>(can_data, 504, 8); 
	} break;
	case LCDAS_Diag_Req: { 
		UPDATE_AND_LENGTH_LOG(LCDAS_Diag_Req_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->LCDAS_Phy_Req_Data = this->pCanParse->extractValue<BYTE>(can_data, 504, 8); 
	} break;
	case LCDAS_Diag_Resp: { 
		UPDATE_AND_LENGTH_LOG(LCDAS_Diag_Resp_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->LCDAS_Phy_Resp_Data = this->pCanParse->extractValue<BYTE>(can_data, 504, 8); 
	} break;
	case MCU1_1: { 
		UPDATE_AND_LENGTH_LOG(MCU1_1_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->Checksum_MCU_1 = this->pCanParse->extractValue<BYTE>(can_data, 0, 8); 
		this->pCanShm->LiveCounter_MCU_1 = this->pCanParse->extractValue<BYTE>(can_data, 8, 4); 
		this->pCanShm->MCU1_TMSpeed = this->pCanParse->extractValue<WORD>(can_data, 16, 16); 
		this->pCanShm->MCU1_ActTMTorque = this->pCanParse->extractValue<WORD>(can_data, 32, 14); 
		this->pCanShm->MCU1_TMCapacitanceVoltage = this->pCanParse->extractValue<WORD>(can_data, 48, 10); 
		this->pCanShm->MCU1_TMStatus = this->pCanParse->extractValue<BYTE>(can_data, 58, 3); 
		this->pCanShm->MCU1_TMErrorStatus = this->pCanParse->extractValue<BYTE>(can_data, 61, 3); 
		this->pCanShm->MCU1_RapidDischargeAllow = this->pCanParse->extractValue<BYTE>(can_data, 64, 1); 
		this->pCanShm->MCU1_TMShutdownAllow = this->pCanParse->extractValue<BYTE>(can_data, 65, 1); 
		this->pCanShm->MCU1_PWM_TM = this->pCanParse->extractValue<BYTE>(can_data, 66, 2); 
		this->pCanShm->MCU1_TM_MAMTorque = this->pCanParse->extractValue<WORD>(can_data, 72, 13); 
		this->pCanShm->MCU1_TM_MAGTorque = this->pCanParse->extractValue<WORD>(can_data, 88, 13); 
		this->pCanShm->MCU1_RefTMTorque = this->pCanParse->extractValue<WORD>(can_data, 104, 14); 
	} break;
	case MCU1_2: { 
		UPDATE_AND_LENGTH_LOG(MCU1_2_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->MCU1_InverterTemperature = this->pCanParse->extractValue<BYTE>(can_data, 8, 8); 
		this->pCanShm->MCU1_TMTemperature = this->pCanParse->extractValue<BYTE>(can_data, 16, 8); 
	} break;
	case MCU1_3: { 
		UPDATE_AND_LENGTH_LOG(MCU1_3_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->MCU3_PhaseOvercurrentFault = this->pCanParse->extractValue<BYTE>(can_data, 39, 1); 
	} break;
	case MCU_Diag_Req: { 
		UPDATE_AND_LENGTH_LOG(MCU_Diag_Req_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->MCU_Phy_Req_Data = this->pCanParse->extractValue<BYTE>(can_data, 504, 8); 
	} break;
	case MCU_Diag_Resp: { 
		UPDATE_AND_LENGTH_LOG(MCU_Diag_Resp_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->MCU_Phy_Resp_Data = this->pCanParse->extractValue<BYTE>(can_data, 504, 8); 
	} break;
	case NM_ADC: { 
		UPDATE_AND_LENGTH_LOG(NM_ADC_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->ADC_SourceNodeIdentifier = this->pCanParse->extractValue<BYTE>(can_data, 0, 8); 
		this->pCanShm->ADC_ControlBitVector = this->pCanParse->extractValue<BYTE>(can_data, 8, 8); 
		this->pCanShm->ADC_WakeUpReason = this->pCanParse->extractValue<BYTE>(can_data, 16, 3); 
		this->pCanShm->ADC_StayAwakeReason = this->pCanParse->extractValue<BYTE>(can_data, 24, 3); 
	} break;
	case NM_AMP: { 
		UPDATE_AND_LENGTH_LOG(NM_AMP_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->AMP_SourceNodeIdentifie = this->pCanParse->extractValue<BYTE>(can_data, 0, 8); 
		this->pCanShm->AMP_ControlBitVector = this->pCanParse->extractValue<BYTE>(can_data, 8, 8); 
		this->pCanShm->AMP_WakeUpReason = this->pCanParse->extractValue<BYTE>(can_data, 16, 3); 
		this->pCanShm->AMP_StayAwakeReason = this->pCanParse->extractValue<BYTE>(can_data, 24, 3); 
	} break;
	case NM_BCM: { 
		UPDATE_AND_LENGTH_LOG(NM_BCM_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->BCM_SourceNodeIdentifie = this->pCanParse->extractValue<BYTE>(can_data, 0, 8); 
		this->pCanShm->BCM_ControlBitVector = this->pCanParse->extractValue<BYTE>(can_data, 8, 8); 
		this->pCanShm->BCM_WakeUpReason = this->pCanParse->extractValue<BYTE>(can_data, 16, 3); 
		this->pCanShm->BCM_StayAwakeReason = this->pCanParse->extractValue<BYTE>(can_data, 24, 3); 
	} break;
	case NM_BLE: { 
		UPDATE_AND_LENGTH_LOG(NM_BLE_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->BLE_SourceNodeIdentifie = this->pCanParse->extractValue<BYTE>(can_data, 0, 8); 
		this->pCanShm->BLE_ControlBitVector = this->pCanParse->extractValue<BYTE>(can_data, 8, 8); 
		this->pCanShm->BLE_WakeUpReason = this->pCanParse->extractValue<BYTE>(can_data, 16, 3); 
		this->pCanShm->BLE_StayAwakeReason = this->pCanParse->extractValue<BYTE>(can_data, 24, 3); 
	} break;
	case NM_BMS: { 
		UPDATE_AND_LENGTH_LOG(NM_BMS_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->BMS_SourceNodeIdentifier = this->pCanParse->extractValue<BYTE>(can_data, 0, 8); 
		this->pCanShm->BMS_ControlBitVector = this->pCanParse->extractValue<BYTE>(can_data, 8, 8); 
		this->pCanShm->BMS_WakeUpReason = this->pCanParse->extractValue<BYTE>(can_data, 16, 3); 
		this->pCanShm->BMS_StayAwakeReason = this->pCanParse->extractValue<BYTE>(can_data, 24, 3); 
	} break;
	case NM_CR_RL: { 
		UPDATE_AND_LENGTH_LOG(NM_CR_RL_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->CR_RL_SourceNodeIdentifie = this->pCanParse->extractValue<BYTE>(can_data, 0, 8); 
		this->pCanShm->CR_RL_ControlBitVector = this->pCanParse->extractValue<BYTE>(can_data, 8, 8); 
		this->pCanShm->CR_RL_WakeUpReason = this->pCanParse->extractValue<BYTE>(can_data, 16, 3); 
		this->pCanShm->CR_RL_StayAwakeReason = this->pCanParse->extractValue<BYTE>(can_data, 24, 3); 
	} break;
	case NM_CR_RR: { 
		UPDATE_AND_LENGTH_LOG(NM_CR_RR_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->CR_RR_SourceNodeIdentifie = this->pCanParse->extractValue<BYTE>(can_data, 0, 8); 
		this->pCanShm->CR_RR_ControlBitVector = this->pCanParse->extractValue<BYTE>(can_data, 8, 8); 
		this->pCanShm->CR_RR_WakeUpReason = this->pCanParse->extractValue<BYTE>(can_data, 16, 3); 
		this->pCanShm->CR_RR_StayAwakeReason = this->pCanParse->extractValue<BYTE>(can_data, 24, 3); 
	} break;
	case NM_DCDC: { 
		UPDATE_AND_LENGTH_LOG(NM_DCDC_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->DCDC_SourceNodeIdentifier = this->pCanParse->extractValue<BYTE>(can_data, 0, 8); 
		this->pCanShm->DCDC_ControlBitVector = this->pCanParse->extractValue<BYTE>(can_data, 8, 8); 
		this->pCanShm->DCDC_WakeUpReason = this->pCanParse->extractValue<BYTE>(can_data, 16, 3); 
		this->pCanShm->DCDC_StayAwakeReason = this->pCanParse->extractValue<BYTE>(can_data, 24, 3); 
	} break;
	case NM_DSCU: { 
		UPDATE_AND_LENGTH_LOG(NM_DSCU_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->DSCU_SourceNodeIdentifie = this->pCanParse->extractValue<BYTE>(can_data, 0, 8); 
		this->pCanShm->DSCU_ControlBitVector = this->pCanParse->extractValue<BYTE>(can_data, 8, 8); 
		this->pCanShm->DSCU_WakeUpReason = this->pCanParse->extractValue<BYTE>(can_data, 16, 3); 
		this->pCanShm->DSCU_StayAwakeReason = this->pCanParse->extractValue<BYTE>(can_data, 24, 3); 
	} break;
	case NM_EMS: { 
		UPDATE_AND_LENGTH_LOG(NM_EMS_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->EMS_SourceNodeIdentifier = this->pCanParse->extractValue<BYTE>(can_data, 0, 8); 
		this->pCanShm->EMS_ControlBitVector = this->pCanParse->extractValue<BYTE>(can_data, 8, 8); 
		this->pCanShm->EMS_WakeUpReason = this->pCanParse->extractValue<BYTE>(can_data, 16, 3); 
		this->pCanShm->EMS_StayAwakeReason = this->pCanParse->extractValue<BYTE>(can_data, 24, 3); 
	} break;
	case NM_EPB: { 
		UPDATE_AND_LENGTH_LOG(NM_EPB_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->EPB_SourceNodeIdentifier = this->pCanParse->extractValue<BYTE>(can_data, 0, 8); 
		this->pCanShm->EPB_ControlBitVector = this->pCanParse->extractValue<BYTE>(can_data, 8, 8); 
		this->pCanShm->EPB_WakeUpReason = this->pCanParse->extractValue<BYTE>(can_data, 16, 3); 
		this->pCanShm->EPB_StayAwakeReason = this->pCanParse->extractValue<BYTE>(can_data, 24, 3); 
	} break;
	case NM_GCU: { 
		UPDATE_AND_LENGTH_LOG(NM_GCU_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->GCU_SourceNodeIdentifier = this->pCanParse->extractValue<BYTE>(can_data, 0, 8); 
		this->pCanShm->GCU_ControlBitVector = this->pCanParse->extractValue<BYTE>(can_data, 8, 8); 
		this->pCanShm->GCU_WakeUpReason = this->pCanParse->extractValue<BYTE>(can_data, 16, 3); 
		this->pCanShm->GCU_StayAwakeReason = this->pCanParse->extractValue<BYTE>(can_data, 24, 3); 
	} break;
	case NM_GW: { 
		UPDATE_AND_LENGTH_LOG(NM_GW_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->GW_SourceNodeIdentifier = this->pCanParse->extractValue<BYTE>(can_data, 0, 8); 
		this->pCanShm->GW_ControlBitVector = this->pCanParse->extractValue<BYTE>(can_data, 8, 8); 
		this->pCanShm->GW_WakeUpReason = this->pCanParse->extractValue<BYTE>(can_data, 16, 3); 
		this->pCanShm->GW_StayAwakeReason = this->pCanParse->extractValue<BYTE>(can_data, 24, 3); 
		this->pCanShm->IdentificationSt_IVI = this->pCanParse->extractValue<BYTE>(can_data, 33, 1); 
		this->pCanShm->IdentificationSt_ADC = this->pCanParse->extractValue<BYTE>(can_data, 34, 1); 
	} break;
	case NM_IBC: { 
		UPDATE_AND_LENGTH_LOG(NM_IBC_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->IBC_SourceNodeIdentifier = this->pCanParse->extractValue<BYTE>(can_data, 0, 8); 
		this->pCanShm->IBC_ControlBitVector = this->pCanParse->extractValue<BYTE>(can_data, 8, 8); 
		this->pCanShm->IBC_WakeUpReason = this->pCanParse->extractValue<BYTE>(can_data, 16, 3); 
		this->pCanShm->IBC_StayAwakeReason = this->pCanParse->extractValue<BYTE>(can_data, 24, 3); 
	} break;
	case NM_IVI: { 
		UPDATE_AND_LENGTH_LOG(NM_IVI_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->IVI_SourceNodeIdentifie = this->pCanParse->extractValue<BYTE>(can_data, 0, 8); 
		this->pCanShm->IVI_ControlBitVector = this->pCanParse->extractValue<BYTE>(can_data, 8, 8); 
		this->pCanShm->IVI_WakeUpReason = this->pCanParse->extractValue<BYTE>(can_data, 16, 3); 
		this->pCanShm->IVI_StayAwakeReason = this->pCanParse->extractValue<BYTE>(can_data, 24, 3); 
	} break;
	case NM_MCU1: { 
		UPDATE_AND_LENGTH_LOG(NM_MCU1_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->MCU1_SourceNodeIdentifier = this->pCanParse->extractValue<BYTE>(can_data, 0, 8); 
		this->pCanShm->MCU1_ControlBitVector = this->pCanParse->extractValue<BYTE>(can_data, 8, 8); 
		this->pCanShm->MCU1_WakeUpReason = this->pCanParse->extractValue<BYTE>(can_data, 16, 3); 
		this->pCanShm->MCU1_StayAwakeReason = this->pCanParse->extractValue<BYTE>(can_data, 24, 3); 
	} break;
	case NM_PLG: { 
		UPDATE_AND_LENGTH_LOG(NM_PLG_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->PLG_SourceNodeIdentifie = this->pCanParse->extractValue<BYTE>(can_data, 0, 8); 
		this->pCanShm->PLG_ControlBitVector = this->pCanParse->extractValue<BYTE>(can_data, 8, 8); 
		this->pCanShm->PLG_WakeUpReason = this->pCanParse->extractValue<BYTE>(can_data, 16, 3); 
		this->pCanShm->PLG_StayAwakeReason = this->pCanParse->extractValue<BYTE>(can_data, 24, 3); 
	} break;
	case NM_PSCU: { 
		UPDATE_AND_LENGTH_LOG(NM_PSCU_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->PSCU_SourceNodeIdentifie = this->pCanParse->extractValue<BYTE>(can_data, 0, 8); 
		this->pCanShm->PSCU_ControlBitVector = this->pCanParse->extractValue<BYTE>(can_data, 8, 8); 
		this->pCanShm->PSCU_WakeUpReason = this->pCanParse->extractValue<BYTE>(can_data, 16, 3); 
		this->pCanShm->PSCU_StayAwakeReason = this->pCanParse->extractValue<BYTE>(can_data, 24, 3); 
	} break;
	case NM_SCS: { 
		UPDATE_AND_LENGTH_LOG(NM_SCS_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->SCS_SourceNodeIdentifier = this->pCanParse->extractValue<BYTE>(can_data, 0, 8); 
		this->pCanShm->SCS_ControlBitVector = this->pCanParse->extractValue<BYTE>(can_data, 8, 8); 
		this->pCanShm->SCS_WakeUpReason = this->pCanParse->extractValue<BYTE>(can_data, 16, 3); 
		this->pCanShm->SCS_StayAwakeReason = this->pCanParse->extractValue<BYTE>(can_data, 24, 3); 
	} break;
	case NM_VCU: { 
		UPDATE_AND_LENGTH_LOG(NM_VCU_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->VCU_SourceNodeIdentifier = this->pCanParse->extractValue<BYTE>(can_data, 0, 8); 
		this->pCanShm->VCU_ControlBitVector = this->pCanParse->extractValue<BYTE>(can_data, 8, 8); 
		this->pCanShm->VCU_WakeUpReason = this->pCanParse->extractValue<BYTE>(can_data, 16, 3); 
		this->pCanShm->VCU_StayAwakeReason = this->pCanParse->extractValue<BYTE>(can_data, 24, 3); 
	} break;
	case NM_WCM: { 
		UPDATE_AND_LENGTH_LOG(NM_WCM_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->WCM_SourceNodeIdentifie = this->pCanParse->extractValue<BYTE>(can_data, 0, 8); 
		this->pCanShm->WCM_ControlBitVector = this->pCanParse->extractValue<BYTE>(can_data, 8, 8); 
		this->pCanShm->WCM_WakeUpReason = this->pCanParse->extractValue<BYTE>(can_data, 16, 3); 
		this->pCanShm->WCM_StayAwakeReason = this->pCanParse->extractValue<BYTE>(can_data, 24, 3); 
	} break;
	case PDC_1: { 
		UPDATE_AND_LENGTH_LOG(PDC_1_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->SysSt_PDC = this->pCanParse->extractValue<BYTE>(can_data, 16, 1); 
		this->pCanShm->ErrorSt_PAS = this->pCanParse->extractValue<BYTE>(can_data, 17, 1); 
		this->pCanShm->SysSt_PAS = this->pCanParse->extractValue<BYTE>(can_data, 18, 3); 
		this->pCanShm->SysSt_PSL = this->pCanParse->extractValue<BYTE>(can_data, 21, 1); 
		this->pCanShm->DisplayReq_PAS = this->pCanParse->extractValue<BYTE>(can_data, 22, 1); 
		this->pCanShm->MinObjectRange = this->pCanParse->extractValue<BYTE>(can_data, 24, 5); 
		this->pCanShm->ObjectRange_RR = this->pCanParse->extractValue<BYTE>(can_data, 32, 3); 
		this->pCanShm->ObjectRange_RRM = this->pCanParse->extractValue<BYTE>(can_data, 36, 3); 
		this->pCanShm->ObjectRange_RLM = this->pCanParse->extractValue<BYTE>(can_data, 40, 3); 
		this->pCanShm->ObjectRange_RL = this->pCanParse->extractValue<BYTE>(can_data, 44, 3); 
		this->pCanShm->ObjectRange_RLS = this->pCanParse->extractValue<BYTE>(can_data, 48, 3); 
		this->pCanShm->ObjectRange_RRS = this->pCanParse->extractValue<BYTE>(can_data, 52, 3); 
		this->pCanShm->ObjectRange_RLD = this->pCanParse->extractValue<BYTE>(can_data, 56, 3); 
		this->pCanShm->ObjectRange_RRD = this->pCanParse->extractValue<BYTE>(can_data, 60, 3); 
		this->pCanShm->ObjectRange_FR = this->pCanParse->extractValue<BYTE>(can_data, 64, 3); 
		this->pCanShm->ObjectRange_FRM = this->pCanParse->extractValue<BYTE>(can_data, 68, 3); 
		this->pCanShm->ObjectRange_FLM = this->pCanParse->extractValue<BYTE>(can_data, 72, 3); 
		this->pCanShm->ObjectRange_FL = this->pCanParse->extractValue<BYTE>(can_data, 76, 3); 
		this->pCanShm->ObjectRange_FLS = this->pCanParse->extractValue<BYTE>(can_data, 80, 3); 
		this->pCanShm->ObjectRange_FRS = this->pCanParse->extractValue<BYTE>(can_data, 84, 3); 
		this->pCanShm->ObjectRange_FLD = this->pCanParse->extractValue<BYTE>(can_data, 88, 3); 
		this->pCanShm->ObjectRange_FRD = this->pCanParse->extractValue<BYTE>(can_data, 92, 3); 
		this->pCanShm->Distance_RRC = this->pCanParse->extractValue<BYTE>(can_data, 96, 8); 
		this->pCanShm->Distance_RLC = this->pCanParse->extractValue<BYTE>(can_data, 104, 8); 
		this->pCanShm->Distance_RRM = this->pCanParse->extractValue<BYTE>(can_data, 112, 8); 
		this->pCanShm->Distance_RLM = this->pCanParse->extractValue<BYTE>(can_data, 120, 8); 
		this->pCanShm->Distance_RRS = this->pCanParse->extractValue<BYTE>(can_data, 128, 8); 
		this->pCanShm->Distance_RLS = this->pCanParse->extractValue<BYTE>(can_data, 136, 8); 
		this->pCanShm->Distance_FRC = this->pCanParse->extractValue<BYTE>(can_data, 144, 8); 
		this->pCanShm->Distance_FLC = this->pCanParse->extractValue<BYTE>(can_data, 152, 8); 
		this->pCanShm->Distance_FRS = this->pCanParse->extractValue<BYTE>(can_data, 160, 8); 
		this->pCanShm->Distance_FLS = this->pCanParse->extractValue<BYTE>(can_data, 168, 8); 
		this->pCanShm->Distance_FRM = this->pCanParse->extractValue<BYTE>(can_data, 176, 8); 
		this->pCanShm->Distance_FLM = this->pCanParse->extractValue<BYTE>(can_data, 184, 8); 
		this->pCanShm->ErrorSt_Radar_S1 = this->pCanParse->extractValue<BYTE>(can_data, 192, 1); 
		this->pCanShm->ErrorSt_Radar_S2 = this->pCanParse->extractValue<BYTE>(can_data, 193, 1); 
		this->pCanShm->ErrorSt_Radar_S3 = this->pCanParse->extractValue<BYTE>(can_data, 194, 1); 
		this->pCanShm->ErrorSt_Radar_S4 = this->pCanParse->extractValue<BYTE>(can_data, 195, 1); 
		this->pCanShm->ErrorSt_Radar_S5 = this->pCanParse->extractValue<BYTE>(can_data, 196, 1); 
		this->pCanShm->ErrorSt_Radar_S6 = this->pCanParse->extractValue<BYTE>(can_data, 197, 1); 
		this->pCanShm->ErrorSt_Radar_S7 = this->pCanParse->extractValue<BYTE>(can_data, 198, 1); 
		this->pCanShm->ErrorSt_Radar_S8 = this->pCanParse->extractValue<BYTE>(can_data, 199, 1); 
		this->pCanShm->ErrorSt_Radar_S9 = this->pCanParse->extractValue<BYTE>(can_data, 200, 1); 
		this->pCanShm->ErrorSt_Radar_S10 = this->pCanParse->extractValue<BYTE>(can_data, 201, 1); 
		this->pCanShm->ErrorSt_Radar_S11 = this->pCanParse->extractValue<BYTE>(can_data, 202, 1); 
		this->pCanShm->ErrorSt_Radar_S12 = this->pCanParse->extractValue<BYTE>(can_data, 203, 1); 
		this->pCanShm->LeftMinDistance = this->pCanParse->extractValue<BYTE>(can_data, 208, 8); 
		this->pCanShm->RightMinDistance = this->pCanParse->extractValue<BYTE>(can_data, 216, 8); 
		this->pCanShm->RearMinDistance = this->pCanParse->extractValue<BYTE>(can_data, 224, 8); 
		this->pCanShm->FrontMinDistance = this->pCanParse->extractValue<BYTE>(can_data, 232, 8); 
	} break;
	case PDC_Diag_Req: { 
		UPDATE_AND_LENGTH_LOG(PDC_Diag_Req_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->PDC_Phy_Req_Data = this->pCanParse->extractValue<BYTE>(can_data, 504, 8); 
	} break;
	case PDC_Diag_Resp: { 
		UPDATE_AND_LENGTH_LOG(PDC_Diag_Resp_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->PDC_Phy_Resp_Data = this->pCanParse->extractValue<BYTE>(can_data, 504, 8); 
	} break;
	case PDCU_1: { 
		UPDATE_AND_LENGTH_LOG(PDCU_1_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->CurrentPosition_FRWin = this->pCanParse->extractValue<BYTE>(can_data, 16, 7); 
		this->pCanShm->DoorSt_Passenger = this->pCanParse->extractValue<BYTE>(can_data, 23, 1); 
		this->pCanShm->DoorLockSt_FR = this->pCanParse->extractValue<BYTE>(can_data, 28, 2); 
		this->pCanShm->DoorSt_RR = this->pCanParse->extractValue<BYTE>(can_data, 31, 1); 
		this->pCanShm->CurrentPosition_RRWin = this->pCanParse->extractValue<BYTE>(can_data, 32, 7); 
		this->pCanShm->DoorLockSt_RR = this->pCanParse->extractValue<BYTE>(can_data, 44, 2); 
		this->pCanShm->DoorWindowWorkingSt_RR = this->pCanParse->extractValue<BYTE>(can_data, 52, 3); 
		this->pCanShm->ElectricSuctionDoorFunInd_FR = this->pCanParse->extractValue<BYTE>(can_data, 56, 1); 
		this->pCanShm->ElectricSuctionDoorFunInd_RR = this->pCanParse->extractValue<BYTE>(can_data, 57, 1); 
		this->pCanShm->DoorWindowWorkingSt_FR = this->pCanParse->extractValue<BYTE>(can_data, 58, 3); 
		this->pCanShm->ElectricSuctionDoorLockFaultSt_FR = this->pCanParse->extractValue<BYTE>(can_data, 61, 1); 
		this->pCanShm->ElectricSuctionDoorLockFaultSt_RR = this->pCanParse->extractValue<BYTE>(can_data, 62, 1); 
		this->pCanShm->DoorLockFaultSt_FR = this->pCanParse->extractValue<BYTE>(can_data, 63, 1); 
		this->pCanShm->DoorLockFaultSt_RR = this->pCanParse->extractValue<BYTE>(can_data, 64, 1); 
		this->pCanShm->WindowProtectedSt_FR = this->pCanParse->extractValue<BYTE>(can_data, 65, 1); 
		this->pCanShm->WindowProtectedSt_RR = this->pCanParse->extractValue<BYTE>(can_data, 66, 1); 
	} break;
	case PLG_1: { 
		UPDATE_AND_LENGTH_LOG(PLG_1_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->LuggageDoorWorkingSt = this->pCanParse->extractValue<BYTE>(can_data, 16, 3); 
		this->pCanShm->LuggageDoorLockCinchSt = this->pCanParse->extractValue<BYTE>(can_data, 19, 2); 
		this->pCanShm->LuggageSwitch_inside = this->pCanParse->extractValue<BYTE>(can_data, 21, 1); 
		this->pCanShm->LuggageDoorPreviousMovement = this->pCanParse->extractValue<BYTE>(can_data, 22, 2); 
		this->pCanShm->PLG_AntiPlayProtectionSt = this->pCanParse->extractValue<BYTE>(can_data, 31, 1); 
		this->pCanShm->PLG_HazardRemind = this->pCanParse->extractValue<BYTE>(can_data, 32, 3); 
		this->pCanShm->LuggageDoorInitSt = this->pCanParse->extractValue<BYTE>(can_data, 35, 1); 
		this->pCanShm->PLG_LatchForkboltSW = this->pCanParse->extractValue<BYTE>(can_data, 36, 1); 
		this->pCanShm->PLG_LatchResetSW = this->pCanParse->extractValue<BYTE>(can_data, 37, 1); 
		this->pCanShm->PLG_LatchDetentSW = this->pCanParse->extractValue<BYTE>(can_data, 38, 1); 
		this->pCanShm->PLG_OpenValue = this->pCanParse->extractValue<BYTE>(can_data, 40, 7); 
		this->pCanShm->PLG_MotorOverTempProtection = this->pCanParse->extractValue<BYTE>(can_data, 47, 1); 
		this->pCanShm->PLG_MemoryPosition = this->pCanParse->extractValue<BYTE>(can_data, 48, 7); 
	} break;
	case PLG_Diag_Req: { 
		UPDATE_AND_LENGTH_LOG(PLG_Diag_Req_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->PLG_Phy_Req_Data = this->pCanParse->extractValue<BYTE>(can_data, 504, 8); 
	} break;
	case PLG_Diag_Resp: { 
		UPDATE_AND_LENGTH_LOG(PLG_Diag_Resp_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->PLG_Phy_Resp_Data = this->pCanParse->extractValue<BYTE>(can_data, 504, 8); 
	} break;
	case PSCU_1: { 
		UPDATE_AND_LENGTH_LOG(PSCU_1_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->CurrentPosition_PassengerSeat_LengthMotor = this->pCanParse->extractValue<BYTE>(can_data, 16, 7); 
		this->pCanShm->CurrentPosition_PassengerSeat_HeightMotor = this->pCanParse->extractValue<BYTE>(can_data, 24, 7); 
		this->pCanShm->CurrentPosition_PassengerSeat_ReclineMotor = this->pCanParse->extractValue<BYTE>(can_data, 40, 7); 
		this->pCanShm->OneClickComfortEnjoy_Hard_P = this->pCanParse->extractValue<BYTE>(can_data, 70, 2); 
		this->pCanShm->EasyInOutFunInd_PSCU = this->pCanParse->extractValue<BYTE>(can_data, 111, 1); 
		this->pCanShm->ErrorWarning_PSCU = this->pCanParse->extractValue<BYTE>(can_data, 119, 1); 
		this->pCanShm->CurrentPosition_PassengerSeat_LegrestMotor = this->pCanParse->extractValue<BYTE>(can_data, 128, 7); 
		this->pCanShm->PSCUMemorizePosInd = this->pCanParse->extractValue<BYTE>(can_data, 168, 3); 
		this->pCanShm->PSCUPositionSt = this->pCanParse->extractValue<BYTE>(can_data, 171, 3); 
		this->pCanShm->PSCUMovementSt = this->pCanParse->extractValue<BYTE>(can_data, 174, 2); 
		this->pCanShm->PSCUEasyInOutPopWin = this->pCanParse->extractValue<BYTE>(can_data, 176, 1); 
		this->pCanShm->PSCUPosSelectedSt = this->pCanParse->extractValue<BYTE>(can_data, 177, 3); 
	} break;
	case PSCU_Diag_Req: { 
		UPDATE_AND_LENGTH_LOG(PSCU_Diag_Req_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->PSCU_Phy_Req_Data = this->pCanParse->extractValue<BYTE>(can_data, 504, 8); 
	} break;
	case PSCU_Diag_Resp: { 
		UPDATE_AND_LENGTH_LOG(PSCU_Diag_Resp_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->PSCU_Phy_Resp_Data = this->pCanParse->extractValue<BYTE>(can_data, 504, 8); 
	} break;
	case SCS_1: { 
		UPDATE_AND_LENGTH_LOG(SCS_1_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->FrontWiperTip = this->pCanParse->extractValue<BYTE>(can_data, 23, 1); 
		this->pCanShm->HighBeamSwitch = this->pCanParse->extractValue<BYTE>(can_data, 24, 2); 
		this->pCanShm->LaneChangeTurnLightSwitch = this->pCanParse->extractValue<BYTE>(can_data, 26, 3); 
		this->pCanShm->WiperSwitch_Front = this->pCanParse->extractValue<BYTE>(can_data, 29, 3); 
		this->pCanShm->WashSwitch_Front = this->pCanParse->extractValue<BYTE>(can_data, 32, 1); 
		this->pCanShm->WiperSwitch_Rear = this->pCanParse->extractValue<BYTE>(can_data, 33, 2); 
		this->pCanShm->VolumeupSwitch = this->pCanParse->extractValue<BYTE>(can_data, 35, 1); 
		this->pCanShm->VolumedownSwitch = this->pCanParse->extractValue<BYTE>(can_data, 36, 1); 
		this->pCanShm->PreviousSongSwitch = this->pCanParse->extractValue<BYTE>(can_data, 37, 1); 
		this->pCanShm->NextSongSwitch = this->pCanParse->extractValue<BYTE>(can_data, 38, 1); 
		this->pCanShm->MuteSwitch = this->pCanParse->extractValue<BYTE>(can_data, 40, 1); 
		this->pCanShm->Custom_Key = this->pCanParse->extractValue<BYTE>(can_data, 41, 1); 
	} break;
	case SCS_Diag_Req: { 
		UPDATE_AND_LENGTH_LOG(SCS_Diag_Req_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->SCS_Phy_Req_Data = this->pCanParse->extractValue<BYTE>(can_data, 504, 8); 
	} break;
	case SCS_Diag_Resp: { 
		UPDATE_AND_LENGTH_LOG(SCS_Diag_Resp_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->SCS_Phy_Resp_Data = this->pCanParse->extractValue<BYTE>(can_data, 504, 8); 
	} break;
	case TBOX_1: { 
		UPDATE_AND_LENGTH_LOG(TBOX_1_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->Checksum_TBOX_1 = this->pCanParse->extractValue<BYTE>(can_data, 0, 8); 
		this->pCanShm->LiveCounter_TBOX_1 = this->pCanParse->extractValue<BYTE>(can_data, 8, 4); 
		this->pCanShm->OTAMode = this->pCanParse->extractValue<BYTE>(can_data, 16, 1); 
		this->pCanShm->GPSModuleError = this->pCanParse->extractValue<BYTE>(can_data, 18, 1); 
		this->pCanShm->LowBatteryLevelAlarm = this->pCanParse->extractValue<BYTE>(can_data, 19, 1); 
		this->pCanShm->TBOX_ChargeRequest_Remote = this->pCanParse->extractValue<BYTE>(can_data, 20, 2); 
		this->pCanShm->TBOX_Status = this->pCanParse->extractValue<BYTE>(can_data, 24, 3); 
		this->pCanShm->TBOX_SOCLimitValue_Charging = this->pCanParse->extractValue<BYTE>(can_data, 32, 7); 
		this->pCanShm->TBOX_SOCLimitValue_Discharging = this->pCanParse->extractValue<BYTE>(can_data, 40, 7); 
		this->pCanShm->BatteryVoltage = this->pCanParse->extractValue<WORD>(can_data, 48, 14); 
		this->pCanShm->TBOX_TimingChargeRequest = this->pCanParse->extractValue<BYTE>(can_data, 78, 2); 
		this->pCanShm->TBOX_BatteryHeatReq_Remote = this->pCanParse->extractValue<BYTE>(can_data, 80, 1); 
		this->pCanShm->TBOX_BatteryHeatTime_Remote = this->pCanParse->extractValue<BYTE>(can_data, 81, 6); 
		this->pCanShm->Time_Hour = this->pCanParse->extractValue<BYTE>(can_data, 96, 5); 
		this->pCanShm->Time_Minute = this->pCanParse->extractValue<BYTE>(can_data, 104, 6); 
		this->pCanShm->Time_Second = this->pCanParse->extractValue<BYTE>(can_data, 112, 6); 
		this->pCanShm->Time_Year = this->pCanParse->extractValue<BYTE>(can_data, 120, 7); 
		this->pCanShm->Time_Month = this->pCanParse->extractValue<BYTE>(can_data, 128, 4); 
		this->pCanShm->Time_Day = this->pCanParse->extractValue<BYTE>(can_data, 136, 7); 
		this->pCanShm->RC_PowermodeRequest = this->pCanParse->extractValue<BYTE>(can_data, 144, 2); 
		this->pCanShm->RemoteIGONTimeRequest = this->pCanParse->extractValue<BYTE>(can_data, 152, 8); 
		this->pCanShm->CurrentNetworkStength = this->pCanParse->extractValue<BYTE>(can_data, 160, 8); 
		this->pCanShm->CurrentServiceMode = this->pCanParse->extractValue<BYTE>(can_data, 168, 3); 
		this->pCanShm->TBOXSystemStatus = this->pCanParse->extractValue<BYTE>(can_data, 171, 3); 
		this->pCanShm->TBOXCellularServiceStatus = this->pCanParse->extractValue<BYTE>(can_data, 174, 1); 
		this->pCanShm->LocationAuthSwitchStatus = this->pCanParse->extractValue<BYTE>(can_data, 176, 1); 
		this->pCanShm->DirveAuthSwitchStatus = this->pCanParse->extractValue<BYTE>(can_data, 177, 1); 
		this->pCanShm->TBOX_MCU_Version = this->pCanParse->extractValue<DWORD>(can_data, 184, 32); 
		this->pCanShm->TBOX_OS_Version = this->pCanParse->extractValue<DWORD>(can_data, 216, 32); 
	} break;
	case TPMS_1: { 
		UPDATE_AND_LENGTH_LOG(TPMS_1_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->SysWarning_TPMS = this->pCanParse->extractValue<BYTE>(can_data, 16, 1); 
		this->pCanShm->FLTPSensorLearnSt = this->pCanParse->extractValue<BYTE>(can_data, 17, 1); 
		this->pCanShm->FRTPSensorLearnSt = this->pCanParse->extractValue<BYTE>(can_data, 18, 1); 
		this->pCanShm->RLTPSensorLearnSt = this->pCanParse->extractValue<BYTE>(can_data, 19, 1); 
		this->pCanShm->RRTPSensorLearnSt = this->pCanParse->extractValue<BYTE>(can_data, 20, 1); 
		this->pCanShm->FLTPSensorInitSt = this->pCanParse->extractValue<BYTE>(can_data, 21, 1); 
		this->pCanShm->FRTPSensorInitSt = this->pCanParse->extractValue<BYTE>(can_data, 22, 1); 
		this->pCanShm->RLTPSensorInitSt = this->pCanParse->extractValue<BYTE>(can_data, 23, 1); 
		this->pCanShm->RRTPSensorInitSt = this->pCanParse->extractValue<BYTE>(can_data, 24, 1); 
		this->pCanShm->FLTPSensorLostSt = this->pCanParse->extractValue<BYTE>(can_data, 25, 1); 
		this->pCanShm->FRTPSensorLostSt = this->pCanParse->extractValue<BYTE>(can_data, 26, 1); 
		this->pCanShm->RLTPSensorLostSt = this->pCanParse->extractValue<BYTE>(can_data, 27, 1); 
		this->pCanShm->RRTPSensorLostSt = this->pCanParse->extractValue<BYTE>(can_data, 28, 1); 
		this->pCanShm->FLTPSensorBatterySt = this->pCanParse->extractValue<BYTE>(can_data, 29, 1); 
		this->pCanShm->FRTPSensorBatterySt = this->pCanParse->extractValue<BYTE>(can_data, 30, 1); 
		this->pCanShm->RLTPSensorBatterySt = this->pCanParse->extractValue<BYTE>(can_data, 31, 1); 
		this->pCanShm->RRTPSensorBatterySt = this->pCanParse->extractValue<BYTE>(can_data, 32, 1); 
		this->pCanShm->FLTPSensorLowPressure = this->pCanParse->extractValue<BYTE>(can_data, 33, 1); 
		this->pCanShm->FRTPSensorLowPressure = this->pCanParse->extractValue<BYTE>(can_data, 34, 1); 
		this->pCanShm->RLTPSensorLowPressure = this->pCanParse->extractValue<BYTE>(can_data, 35, 1); 
		this->pCanShm->RRTPSensorLowPressure = this->pCanParse->extractValue<BYTE>(can_data, 36, 1); 
		this->pCanShm->TyrePressureValue_FL = this->pCanParse->extractValue<BYTE>(can_data, 40, 8); 
		this->pCanShm->TyrePressureValue_FR = this->pCanParse->extractValue<BYTE>(can_data, 48, 8); 
		this->pCanShm->TyrePressureValue_RL = this->pCanParse->extractValue<BYTE>(can_data, 56, 8); 
		this->pCanShm->TyrePressureValue_RR = this->pCanParse->extractValue<BYTE>(can_data, 64, 8); 
		this->pCanShm->FLtyreTemperatureValue = this->pCanParse->extractValue<BYTE>(can_data, 72, 8); 
		this->pCanShm->FRtyreTemperatureValue = this->pCanParse->extractValue<BYTE>(can_data, 80, 8); 
		this->pCanShm->RLtyreTemperatureValue = this->pCanParse->extractValue<BYTE>(can_data, 88, 8); 
		this->pCanShm->RRtyreTemperatureValue = this->pCanParse->extractValue<BYTE>(can_data, 96, 8); 
	} break;
	case VCU_Diag_Req: { 
		UPDATE_AND_LENGTH_LOG(VCU_Diag_Req_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->VCU_Phy_Req_Data = this->pCanParse->extractValue<BYTE>(can_data, 504, 8); 
	} break;
	case VCU_Diag_Resp: { 
		UPDATE_AND_LENGTH_LOG(VCU_Diag_Resp_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->VCU_Phy_Resp_Data = this->pCanParse->extractValue<BYTE>(can_data, 504, 8); 
	} break;
	case VHRmessage_BLE: { 
		UPDATE_AND_LENGTH_LOG(VHRmessage_BLE_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->Reserve_message = this->pCanParse->extractValue<LLWORD>(can_data, 0, 64); 
	} break;
	case WCM_1: { 
		UPDATE_AND_LENGTH_LOG(WCM_1_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->ForgetPhoneTip_WCM = this->pCanParse->extractValue<BYTE>(can_data, 16, 1); 
		this->pCanShm->ChargeStatus_WCM = this->pCanParse->extractValue<BYTE>(can_data, 17, 3); 
		this->pCanShm->FailureStatus_WCM = this->pCanParse->extractValue<BYTE>(can_data, 20, 4); 
		this->pCanShm->WorkStatus_WCM = this->pCanParse->extractValue<BYTE>(can_data, 24, 3); 
		this->pCanShm->WCMOccupySt = this->pCanParse->extractValue<BYTE>(can_data, 28, 1); 
	} break;
	case WCM_Diag_Req: { 
		UPDATE_AND_LENGTH_LOG(WCM_Diag_Req_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->WCM_Phy_Req_Data = this->pCanParse->extractValue<BYTE>(can_data, 504, 8); 
	} break;
	case WCM_Diag_Resp: { 
		UPDATE_AND_LENGTH_LOG(WCM_Diag_Resp_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->WCM_Phy_Resp_Data = this->pCanParse->extractValue<BYTE>(can_data, 504, 8); 
	} break;
	case XCP_3: { 
		UPDATE_AND_LENGTH_LOG(XCP_3_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->XCP_Data3 = this->pCanParse->extractValue<LLWORD>(can_data, 0, 64); 
	} break;
	case XCP_4: { 
		UPDATE_AND_LENGTH_LOG(XCP_4_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->XCP_Data4 = this->pCanParse->extractValue<LLWORD>(can_data, 0, 64); 
	} break;
	case YAW_1: { 
		UPDATE_AND_LENGTH_LOG(YAW_1_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->Checksum_YAW_1 = this->pCanParse->extractValue<BYTE>(can_data, 0, 8); 
		this->pCanShm->LiveCounter_YAW_1 = this->pCanParse->extractValue<BYTE>(can_data, 8, 4); 
		this->pCanShm->Acceleration_X_ACU = this->pCanParse->extractValue<WORD>(can_data, 12, 12); 
		this->pCanShm->Acceleration_Y_ACU = this->pCanParse->extractValue<WORD>(can_data, 24, 12); 
		UPDATE_AND_LOG(SeatBeltSt_Driver, this->pCanParse->extractValue<BYTE>(can_data, 38, 2),log_info); 
		this->pCanShm->YawRate_ACU = this->pCanParse->extractValue<WORD>(can_data, 40, 16); 
		this->pCanShm->LatSensorSt = this->pCanParse->extractValue<BYTE>(can_data, 56, 2); 
		this->pCanShm->LgtSensorSt = this->pCanParse->extractValue<BYTE>(can_data, 58, 2); 
		this->pCanShm->YRSCalibrateSt_ACU = this->pCanParse->extractValue<BYTE>(can_data, 60, 1); 
		this->pCanShm->YRSSt_ACU = this->pCanParse->extractValue<BYTE>(can_data, 61, 2); 
	} break;
//flushCan
	//LIN flushCan start
	case RLS_1: { 
		UPDATE_AND_LENGTH_LOG(RLS_1_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->LightSignalReady = this->pCanParse->extractValue<BYTE>(can_data, 4, 1);
		this->pCanShm->WiperSpeed = this->pCanParse->extractValue<BYTE>(can_data, 5, 3);
		this->pCanShm->Splash = this->pCanParse->extractValue<BYTE>(can_data, 8, 1);
		this->pCanShm->Light_On = this->pCanParse->extractValue<BYTE>(can_data, 11, 1);
		this->pCanShm->Light_On_Invers = this->pCanParse->extractValue<BYTE>(can_data, 12, 1);
		this->pCanShm->Twilight_On = this->pCanParse->extractValue<BYTE>(can_data, 14, 1);
		this->pCanShm->Twilight_On_Invers = this->pCanParse->extractValue<BYTE>(can_data, 15, 1);
		this->pCanShm->RS_Error = this->pCanParse->extractValue<BYTE>(can_data, 17, 1);
		this->pCanShm->LS_Error = this->pCanParse->extractValue<BYTE>(can_data, 18, 1);
		this->pCanShm->LIN_Error = this->pCanParse->extractValue<BYTE>(can_data, 19, 1);
		this->pCanShm->Calibrationstatus = this->pCanParse->extractValue<BYTE>(can_data, 20, 2);
		this->pCanShm->Brightness_IR_Left = this->pCanParse->extractValue<BYTE>(can_data, 24, 8);
		UPDATE_AND_LOG(Brightness_FW, this->pCanParse->extractValue<WORD>(can_data, 32, 10),log_info); 
		this->pCanShm->RainIntensity = this->pCanParse->extractValue<BYTE>(can_data, 44, 4);
		this->pCanShm->Brightness_IR_Right = this->pCanParse->extractValue<BYTE>(can_data, 48, 8);
	} break;
	case SSM_1: { 
		UPDATE_AND_LENGTH_LOG(SSM_1_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->Status_SSM = this->pCanParse->extractValue<BYTE>(can_data, 0, 2);
		this->pCanShm->SystemSt_SSM = this->pCanParse->extractValue<BYTE>(can_data, 2, 1);
		this->pCanShm->CurrentPosition_SSM = this->pCanParse->extractValue<BYTE>(can_data, 16, 7);
	} break;
	case RLS_2: { 
		UPDATE_AND_LENGTH_LOG(RLS_2_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->Brightness_UP = this->pCanParse->extractValue<WORD>(can_data, 0, 10);
		this->pCanShm->Temperature = this->pCanParse->extractValue<WORD>(can_data, 16, 9);
		this->pCanShm->Humid = this->pCanParse->extractValue<BYTE>(can_data, 32, 8);
		this->pCanShm->DewPointTemperature = this->pCanParse->extractValue<WORD>(can_data, 40, 11);
	} break;
	//LIN flushCan end
	//LIN3 flushCan start
	case MasssageChair_D_1: { 
		UPDATE_AND_LENGTH_LOG(MasssageChair_D_1_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->MassageIntensityLevelSt_D = this->pCanParse->extractValue<BYTE>(can_data, 2, 2);
		this->pCanShm->MassageModeSt_D = this->pCanParse->extractValue<BYTE>(can_data, 4, 3);
	} break;
	case MasssageChair_P_1: { 
		UPDATE_AND_LENGTH_LOG(MasssageChair_P_1_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->MassageIntensityLevelSt_P = this->pCanParse->extractValue<BYTE>(can_data, 2, 2);
		this->pCanShm->MassageModeSt_P = this->pCanParse->extractValue<BYTE>(can_data, 4, 3);
	} break;
	case MassageChair_RL_1: { 
		UPDATE_AND_LENGTH_LOG(MassageChair_RL_1_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->MassageIntensityLevelSt_RL = this->pCanParse->extractValue<BYTE>(can_data, 2, 2);
		this->pCanShm->MassageModeSt_RL = this->pCanParse->extractValue<BYTE>(can_data, 4, 3);
	} break;
	case MassageChair_RR_1: { 
		UPDATE_AND_LENGTH_LOG(MassageChair_RR_1_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->MassageIntensityLevelSt_RR = this->pCanParse->extractValue<BYTE>(can_data, 2, 2);
		this->pCanShm->MassageModeSt_RR = this->pCanParse->extractValue<BYTE>(can_data, 4, 3);
	} break;
	case LumbarSupport_D_1: { 
		UPDATE_AND_LENGTH_LOG(LumbarSupport_D_1_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->BackSoothingWorkMode_D = this->pCanParse->extractValue<BYTE>(can_data, 1, 3);
		this->pCanShm->LS_ComfOptionalButton_D = this->pCanParse->extractValue<BYTE>(can_data, 6, 1);
	} break;
	case LumbarSupport_P_1: { 
		UPDATE_AND_LENGTH_LOG(LumbarSupport_P_1_Valid, can_valid,length,log_info); 
		if (!can_valid && onlyWrtieValid)	break;
		this->pCanShm->BackSoothingWorkMode_P = this->pCanParse->extractValue<BYTE>(can_data, 1, 3);
		this->pCanShm->LS_ComfOptionalButton_P = this->pCanParse->extractValue<BYTE>(can_data, 6, 1);
	} break;
	//LIN3 flushCan end
	default:   break;
	}

	//flushOTAStorageCanInfo(can_id, can_data);
	return 0;
}

int ConfMMapClass::flushVehCondSig(VehicleConditionSig can_data)
{
	if(this->pVehCondSig == NULL){
		LOG_Err("flushVehCondSig pVehCondSig is NULL\n");
		return -1;
	}	
	LOG_Dbg("flushVehCondSig %ld\n",sizeof(*this->pVehCondSig));

	memcpy(this->pVehCondSig, &can_data, sizeof(*this->pVehCondSig));
	return 0;
}
/**
 * @brief 获取can矩阵信息
 * @param canInfo : out
 * @return success return 0, otherwise return -1
 */
CanInfo_s ConfMMapClass::getCanInfo() const
{
    CanInfo_s tmp = {0};
    memcpy(&tmp, this->pCanShm, sizeof (CanInfo_s));
    return tmp;
}

VehicleConditionSig ConfMMapClass::getVehicleConditionCanInfo() const
{
    VehicleConditionSig tmp = {0};
    memcpy(&tmp, this->pVehCondSig, sizeof (VehicleConditionSig));
    return tmp;
}

/**
 * @brief 同步CAN矩阵信息到文件中
 * @return
 */
int ConfMMapClass::syncCanInfo()
{
	return 0;
    memcpy(this->pCanInfo, this->pCanShm, sizeof(CanInfo_s));
    if(msync(pCanInfo, sizeof(CanInfo_s), MS_SYNC | MS_INVALIDATE) == 0) {
        LOG_Info("CanInfo MSYNC SUCCESS !\n");
		int caninfoMMapFlag = access(CANINFO_INIT_PATH, F_OK);
		if(0 == caninfoMMapFlag){
			std::string cmd = "rm -f " + std::string(CANINFO_INIT_PATH);
			int sysResult = system(cmd.c_str());
			sysResult = system("sync");
			(void) sysResult;
		}
        return 0;
    } else {
        LOG_Err("CanInfo MSYNC FAILURE !\n");
        return -1;
    }
}

/**
 * @brief 初始化
 *     实际上我不想在构造里做这个事情。一方面迫于目前ConfMMap的初始化形式，另一方面我没想到
 * 更好的模式，这里保留原老钱的方案。
 * 第一类  仅文件映射，保留不易变的数据
 * 第二类  仅共享内存，每次初始化完都默认是0
 * 
 */
void ConfMMapClass::init()
{
    this->pCanParse = new IntelCanUtil();
	int iexist = access(string(ACTIVEINFO_PATH).c_str(), F_OK);
    if(this->initMMap((void**)&pActiveInfo, ACTIVEINFO_PATH, sizeof(TboxActiveInfo_s)) < 0) return;
    if(0 != iexist && pActiveInfo != nullptr) {
		mprotect(pActiveInfo, sizeof(TboxActiveInfo_s), PROT_READ | PROT_WRITE);
		pActiveInfo->BackSoothingModeSt_D = 3;
		pActiveInfo->BackSoothingModeSt_P = 3;
		pActiveInfo->ExitLtgTiSet = 3;
		if (msync(pActiveInfo, sizeof(TboxActiveInfo_s), MS_SYNC | MS_INVALIDATE) == 0) {
			LOG_Dbg("TboxActiveInfo_s msync success \n");
		} else {
			LOG_Err("TboxActiveInfo_s msync failure \n");
		}
		mprotect(pActiveInfo, sizeof(TboxActiveInfo_s), PROT_READ);
	}
	//if(this->initMMap((void**)&pCanInfo, CANINFO_PATH, sizeof(CanInfo_s)) < 0) return;
	if(this->initMMap((void**)&pSeatCmftFull, SEAT_CMFT_FULL, sizeof(SeatCmftFullEnumBits)) < 0) return;
	
	if(this->initShm((void**)&pVehCondSig, NULL, VEHICLECONDCANSHM_NAME, sizeof(VehicleConditionSig)) < 0) return;
	if(this->initShm((void**)&pOTAStorageCanInfo, NULL, OTASTORAGECANINFO_NAME, sizeof(TboxOTAStorageCanInfo_s)) < 0) return;
	if(this->initShm((void**)&pCanShm, NULL, CANSHM_NAME, sizeof(CanInfo_s),CANINFO_INIT_PATH) < 0) return;
	if(this->initShm((void**)&pBCMFieldShm, NULL, BCMFIELD_NAME, sizeof(Ipcf2_MsgM2A_Bcm)) < 0) return;

	//this->initSignalInitial();
	this->initTransMap();
    LOG_Dbg("ConfMMapClass init SUCCESS !\n");
}

/**
 * @brief 初始化文件映射，管理非易变的属性
 * @param addr : 映射到内存中的起始地址
 * @param path : 位置
 * @param size : 大小
 */
int ConfMMapClass::initMMap(void** addr, const string& path, const int size)
{
    LOG_Dbg("initMmap path:%s, size:%d \n", path.c_str(), size);

    int file_fd = -1;
    int sysResult = 0;
    /* file exist ?*/
    int iexist = access(path.c_str(), F_OK);

	if(0 == iexist){
		struct stat statbuf;
		if(0 == stat(path.c_str(), &statbuf)){
			int fileLen = statbuf.st_size;
			LOG_Info("statbuf size:%d ,real size:%d \n", fileLen, size);
			if(fileLen != size){
				LOG_Err("statbuf size != real size\n");
				std::string cmd = "rm -f " + path;
				sysResult = system(cmd.c_str());
				sysResult = system("sync");
				iexist = -1;
			}
		}
	}

    if(0 == iexist) {
        /* file exist, open the file */
        file_fd = open(path.c_str(), O_RDWR);
        if(file_fd < 0) {
            LOG_Err("[%s] open failed, error : %s \n", path.c_str(), strerror(errno));
            return -1;
        } else {
            LOG_Dbg("[%s] open success \n", path.c_str());
        }
    } else {
		LOG_Err("0 != iexist need remove %s\n",path.c_str());
		std::string cmd = "rm -f " + path;
		sysResult = system(cmd.c_str());
		sysResult = system("sync");

        /* file not exist, create the file and write memsize 0*/
        file_fd = open(path.c_str(), O_RDWR|O_CREAT, 0666);
        if(file_fd < 0) {
            LOG_Err("[%s] create failed, error : %s \n", path.c_str(), strerror(errno));
            return -1;
        } else {
            LOG_Dbg("[%s] create success \n", path.c_str());
        }
        /* 为file分配空间*/
        BYTE spacing[size];
        memset(spacing, 0, size);
        file_fd = write(file_fd, spacing, size);
        if(file_fd < 0) {
            LOG_Err("[%s] write failed, error : %s \n", path.c_str(), strerror(errno));
            return -1;
        } else {
            LOG_Dbg("[%s] write success \n", path.c_str());
        }

        close(file_fd);
        file_fd = -1;
        file_fd = open(path.c_str(), O_RDWR);
    }

    /* mmap file to mem*/
    *addr = mmap(0,     /** 内存段自动分配*/
                  size,  /** 内存段长度*/
                  PROT_READ,  /** 内存段访问权限：读/写 */
                  MAP_SHARED,    /** 内存段的修改同步到文件*/
                  file_fd,   /** 文件描述符*/
                  0);    /** 偏移*/
    if(*addr == nullptr || (void*)(-1) == *addr) {
        LOG_Err("[%s] mmap failed, error : %s \n", path.c_str(), strerror(errno));
        return -1;
    } else {
        LOG_Dbg("[%s] mmap success \n", path.c_str());
        (void)sysResult;
    }
    return 0;
}

/**
 * @brief 初始化共享内存，管理易变的属性
 * @param shmAddr : out,共享内存起始指针
 * @param fileAddr : 映射文件的起始指针
 * @param path : 位置
 * @param size : 大小
 */
int ConfMMapClass::initShm(void** shmAddr, const void* fileAddr, const std::string& name, const int size, const string& initPath)
{
    LOG_Dbg("initShm path:%s, size:%d \n", name.c_str(), size);
    if(name.empty())
    {
        LOG_Err("shm name is empty!");
        return -1;
    }

    /* (1) 创建或打开一个共享库 */
    int fd = shm_open(name.c_str(), O_RDWR|O_CREAT, 0777);
    if (fd==-1) {
        LOG_Err("[%s] shm_open failed, error : %s \n", name.c_str(), strerror(errno));
        return -1;
    } else {
        LOG_Dbg("[%s] shm_open success \n", name.c_str());
    }
    /* (2) 调整共享库的大小*/
    int ret = ftruncate(fd, size);
    if( ret != 0) {
        LOG_Err("[%s] ftruncate failed, error : %s \n", name.c_str(), strerror(errno));
        return -1;
    } else {
        LOG_Dbg("[%s] ftruncate success \n", name.c_str());
    }

    /* (3) 映射目标文件的存储区 */
    *shmAddr = mmap(NULL, size, PROT_READ|PROT_WRITE, MAP_SHARED, fd, SEEK_SET);
    if(*shmAddr == NULL) {
        LOG_Err("[%s] mmap failed, error : %s \n", name.c_str(), strerror(errno));
        return -1;
    } else {
        LOG_Dbg("[%s] mmap success \n", name.c_str());
    }
    /*(4) memcpy 内存共享 写入内容*/
    if(NULL != fileAddr && (void*)(-1) != fileAddr && !initPath.empty())
    {
		int iMMapFlag = access(CANINFO_INIT_PATH, F_OK);
		if(0 != iMMapFlag){
			std::string cmd = "rm -f " + std::string(CANINFO_INIT_PATH);
			int sysResult = system(cmd.c_str());
			cmd = "touch "  + std::string(CANINFO_INIT_PATH);
			sysResult = system(cmd.c_str());
			sysResult = system("sync");
			memcpy(*shmAddr, fileAddr, size);
			
			(void) sysResult;
		}
    }

    return 0;

}

void ConfMMapClass::printCaninfoByCanid(const CanInfo_s &canInfo ,int can_id)
{
	(void)canInfo;
    (void)can_id;
	return;
}
RETVAL ConfMMapClass::getCanValByStartBit(uint16_t can_id, uint16_t startBit, uint16_t endBit, uint64_t &ret)
{
	RETVAL funcRet = RET_OK;  int length = endBit - startBit + 1;
	if(length < 1) return STARTBIT_GREATER_ENDBIT;
	switch (can_id) 
	{
	case ACU_1: { 
		switch(startBit)
		{
		case 0: if (length == 8) ret = this->pCanShm->Checksum_ACU_1; else funcRet = ENDBIT_ERROR; break;
		case 8: if (length == 4) ret = this->pCanShm->LiveCounter_ACU_1; else funcRet = ENDBIT_ERROR; break;
		case 16: if (length == 1) ret = this->pCanShm->CrashInfo; else funcRet = ENDBIT_ERROR; break;
		case 17: if (length == 2) ret = this->pCanShm->SysSt_ACU; else funcRet = ENDBIT_ERROR; break;
		case 19: if (length == 2) ret = this->pCanShm->SeatbeltWarningCmd_Driver; else funcRet = ENDBIT_ERROR; break;
		case 21: if (length == 2) ret = this->pCanShm->SeatbeltWarningCmd_Passenger; else funcRet = ENDBIT_ERROR; break;
		case 26: if (length == 3) ret = this->pCanShm->SeatbeltWarningCmd_RL; else funcRet = ENDBIT_ERROR; break;
		case 29: if (length == 3) ret = this->pCanShm->SeatbeltWarningCmd_RM; else funcRet = ENDBIT_ERROR; break;
		case 32: if (length == 3) ret = this->pCanShm->SeatbeltWarningCmd_RR; else funcRet = ENDBIT_ERROR; break;
		case 36: if (length == 1) ret = this->pCanShm->PassengerSeatOccupySt; else funcRet = ENDBIT_ERROR; break;
		case 37: if (length == 1) ret = this->pCanShm->SeatOccupySt_RL; else funcRet = ENDBIT_ERROR; break;
		case 38: if (length == 1) ret = this->pCanShm->SeatOccupySt_RM; else funcRet = ENDBIT_ERROR; break;
		case 39: if (length == 1) ret = this->pCanShm->SeatOccupySt_RR; else funcRet = ENDBIT_ERROR; break;
		case 40: if (length == 1) ret = this->pCanShm->SeatBeltSt_RL; else funcRet = ENDBIT_ERROR; break;
		case 41: if (length == 1) ret = this->pCanShm->SeatBeltSt_RM; else funcRet = ENDBIT_ERROR; break;
		case 42: if (length == 1) ret = this->pCanShm->SeatBeltSt_RR; else funcRet = ENDBIT_ERROR; break;
		case 48: if (length == 2) ret = this->pCanShm->SeatBeltSt_Passenger; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case ACU_Diag_Req: { 
		switch(startBit)
		{
		case 504: if (length == 8) ret = this->pCanShm->ACU_Phy_Req_Data; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case ACU_Diag_Resp: { 
		switch(startBit)
		{
		case 504: if (length == 8) ret = this->pCanShm->ACU_Phy_Resp_Data; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case ADC_1: { 
		switch(startBit)
		{
		case 0: if (length == 8) ret = this->pCanShm->Checksum_ADC_1; else funcRet = ENDBIT_ERROR; break;
		case 8: if (length == 4) ret = this->pCanShm->LiveCounter_ADC_1; else funcRet = ENDBIT_ERROR; break;
		case 16: if (length == 8) ret = this->pCanShm->ADC_CoolingFlowReq; else funcRet = ENDBIT_ERROR; break;
		case 24: if (length == 1) ret = this->pCanShm->ADC_CoolingFlowReqSt; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case ADC_2: { 
		switch(startBit)
		{
		case 0: if (length == 8) ret = this->pCanShm->PktType; else funcRet = ENDBIT_ERROR; break;
		case 8: if (length == 2) ret = this->pCanShm->RunMode; else funcRet = ENDBIT_ERROR; break;
		case 10: if (length == 6) ret = this->pCanShm->Ver; else funcRet = ENDBIT_ERROR; break;
		case 16: if (length == 8) ret = this->pCanShm->DmStatus0; else funcRet = ENDBIT_ERROR; break;
		case 24: if (length == 8) ret = this->pCanShm->DmStatus1; else funcRet = ENDBIT_ERROR; break;
		case 32: if (length == 8) ret = this->pCanShm->DmStatus2; else funcRet = ENDBIT_ERROR; break;
		case 40: if (length == 8) ret = this->pCanShm->DmStatus3; else funcRet = ENDBIT_ERROR; break;
		case 48: if (length == 8) ret = this->pCanShm->DmStatus4; else funcRet = ENDBIT_ERROR; break;
		case 56: if (length == 8) ret = this->pCanShm->DmStatus5; else funcRet = ENDBIT_ERROR; break;
		case 64: if (length == 8) ret = this->pCanShm->SubSys3RstReason; else funcRet = ENDBIT_ERROR; break;
		case 72: if (length == 8) ret = this->pCanShm->LogicFsmState; else funcRet = ENDBIT_ERROR; break;
		case 80: if (length == 1) ret = this->pCanShm->SubSys1HeartStatus; else funcRet = ENDBIT_ERROR; break;
		case 81: if (length == 1) ret = this->pCanShm->SubSys2HeartStatus; else funcRet = ENDBIT_ERROR; break;
		case 82: if (length == 1) ret = this->pCanShm->VoltEnv; else funcRet = ENDBIT_ERROR; break;
		case 83: if (length == 1) ret = this->pCanShm->TempEnv; else funcRet = ENDBIT_ERROR; break;
		case 84: if (length == 1) ret = this->pCanShm->DmLogicEnv; else funcRet = ENDBIT_ERROR; break;
		case 85: if (length == 1) ret = this->pCanShm->DmPwrCntEnv; else funcRet = ENDBIT_ERROR; break;
		case 86: if (length == 2) ret = this->pCanShm->EnvResv; else funcRet = ENDBIT_ERROR; break;
		case 88: if (length == 16) ret = this->pCanShm->Volt0Val; else funcRet = ENDBIT_ERROR; break;
		case 104: if (length == 16) ret = this->pCanShm->Volt1Val; else funcRet = ENDBIT_ERROR; break;
		case 120: if (length == 16) ret = this->pCanShm->DomainTemp1H; else funcRet = ENDBIT_ERROR; break;
		case 136: if (length == 16) ret = this->pCanShm->DomainTemp1L; else funcRet = ENDBIT_ERROR; break;
		case 152: if (length == 16) ret = this->pCanShm->DomainTemp2H; else funcRet = ENDBIT_ERROR; break;
		case 168: if (length == 16) ret = this->pCanShm->DomainTemp2L; else funcRet = ENDBIT_ERROR; break;
		case 184: if (length == 16) ret = this->pCanShm->DomainTemp3H; else funcRet = ENDBIT_ERROR; break;
		case 200: if (length == 16) ret = this->pCanShm->DomainTemp3L; else funcRet = ENDBIT_ERROR; break;
		case 216: if (length == 4) ret = this->pCanShm->Power0Status; else funcRet = ENDBIT_ERROR; break;
		case 220: if (length == 4) ret = this->pCanShm->Power1Status; else funcRet = ENDBIT_ERROR; break;
		case 224: if (length == 4) ret = this->pCanShm->IOPowerStatus; else funcRet = ENDBIT_ERROR; break;
		case 228: if (length == 4) ret = this->pCanShm->CtrlPowerStatus; else funcRet = ENDBIT_ERROR; break;
		case 232: if (length == 1) ret = this->pCanShm->DmAccEnSignal; else funcRet = ENDBIT_ERROR; break;
		case 233: if (length == 1) ret = this->pCanShm->DmPwr1EnSignal0; else funcRet = ENDBIT_ERROR; break;
		case 234: if (length == 1) ret = this->pCanShm->DmPwr1EnSignal1; else funcRet = ENDBIT_ERROR; break;
		case 235: if (length == 1) ret = this->pCanShm->DmPwr2EnSignal; else funcRet = ENDBIT_ERROR; break;
		case 236: if (length == 4) ret = this->pCanShm->DmEnSignalResv; else funcRet = ENDBIT_ERROR; break;
		case 240: if (length == 1) ret = this->pCanShm->DmPwr1FaultSignal0; else funcRet = ENDBIT_ERROR; break;
		case 241: if (length == 1) ret = this->pCanShm->DmPwr1FaultSignal1; else funcRet = ENDBIT_ERROR; break;
		case 242: if (length == 1) ret = this->pCanShm->DmPmu1FaultSignal0; else funcRet = ENDBIT_ERROR; break;
		case 243: if (length == 1) ret = this->pCanShm->DmPmu1FaultSignal1; else funcRet = ENDBIT_ERROR; break;
		case 244: if (length == 1) ret = this->pCanShm->DmPmu2FaultSignal0; else funcRet = ENDBIT_ERROR; break;
		case 245: if (length == 1) ret = this->pCanShm->DmPmu2FaultSignal1; else funcRet = ENDBIT_ERROR; break;
		case 246: if (length == 2) ret = this->pCanShm->DmFaultSignalResv; else funcRet = ENDBIT_ERROR; break;
		case 248: if (length == 1) ret = this->pCanShm->DmPwr1AdcState0; else funcRet = ENDBIT_ERROR; break;
		case 249: if (length == 1) ret = this->pCanShm->DmPwr1AdcState1; else funcRet = ENDBIT_ERROR; break;
		case 250: if (length == 1) ret = this->pCanShm->DmPwr2AdcState0; else funcRet = ENDBIT_ERROR; break;
		case 251: if (length == 1) ret = this->pCanShm->DmPwr2AdcState1; else funcRet = ENDBIT_ERROR; break;
		case 252: if (length == 1) ret = this->pCanShm->Pmu1VoltAdcState0; else funcRet = ENDBIT_ERROR; break;
		case 253: if (length == 1) ret = this->pCanShm->Pmu1VoltAdcState1; else funcRet = ENDBIT_ERROR; break;
		case 254: if (length == 1) ret = this->pCanShm->Pmu2VoltAdcState0; else funcRet = ENDBIT_ERROR; break;
		case 255: if (length == 1) ret = this->pCanShm->Pmu2VoltAdcState1; else funcRet = ENDBIT_ERROR; break;
		case 256: if (length == 3) ret = this->pCanShm->LSubSysPwrOnReason; else funcRet = ENDBIT_ERROR; break;
		case 259: if (length == 1) ret = this->pCanShm->LNmState; else funcRet = ENDBIT_ERROR; break;
		case 260: if (length == 1) ret = this->pCanShm->LRecoveryState; else funcRet = ENDBIT_ERROR; break;
		case 261: if (length == 1) ret = this->pCanShm->LLogicSlpState; else funcRet = ENDBIT_ERROR; break;
		case 262: if (length == 1) ret = this->pCanShm->LPwrOnMonEnable; else funcRet = ENDBIT_ERROR; break;
		case 263: if (length == 1) ret = this->pCanShm->LRsvBit; else funcRet = ENDBIT_ERROR; break;
		case 264: if (length == 4) ret = this->pCanShm->LSysMonitorState; else funcRet = ENDBIT_ERROR; break;
		case 268: if (length == 4) ret = this->pCanShm->Lreserved; else funcRet = ENDBIT_ERROR; break;
		case 272: if (length == 4) ret = this->pCanShm->LPwrOnTimeOutCnt; else funcRet = ENDBIT_ERROR; break;
		case 276: if (length == 4) ret = this->pCanShm->LWakeUpTimeoutCnt; else funcRet = ENDBIT_ERROR; break;
		case 280: if (length == 4) ret = this->pCanShm->LSleepTimeoutCnt; else funcRet = ENDBIT_ERROR; break;
		case 284: if (length == 4) ret = this->pCanShm->LSleepSubSys2_TOC; else funcRet = ENDBIT_ERROR; break;
		case 288: if (length == 4) ret = this->pCanShm->LPowerOnCnt; else funcRet = ENDBIT_ERROR; break;
		case 292: if (length == 4) ret = this->pCanShm->LWakeUpCnt; else funcRet = ENDBIT_ERROR; break;
		case 296: if (length == 4) ret = this->pCanShm->LSleepCnt; else funcRet = ENDBIT_ERROR; break;
		case 300: if (length == 4) ret = this->pCanShm->LSubSys2SleepCnt; else funcRet = ENDBIT_ERROR; break;
		case 304: if (length == 4) ret = this->pCanShm->LPowerOnAbortCnt; else funcRet = ENDBIT_ERROR; break;
		case 308: if (length == 4) ret = this->pCanShm->LWakeUpAbortCnt; else funcRet = ENDBIT_ERROR; break;
		case 312: if (length == 4) ret = this->pCanShm->LSleepAbortCnt; else funcRet = ENDBIT_ERROR; break;
		case 316: if (length == 4) ret = this->pCanShm->LSys2SleepAbortCnt; else funcRet = ENDBIT_ERROR; break;
		case 320: if (length == 16) ret = this->pCanShm->LpmReservedByte; else funcRet = ENDBIT_ERROR; break;
		case 336: if (length == 8) ret = this->pCanShm->SmHssState; else funcRet = ENDBIT_ERROR; break;
		case 344: if (length == 6) ret = this->pCanShm->SmArbitOper; else funcRet = ENDBIT_ERROR; break;
		case 350: if (length == 2) ret = this->pCanShm->SmArbitRes; else funcRet = ENDBIT_ERROR; break;
		case 352: if (length == 1) ret = this->pCanShm->SmAutoPowerOnSoc; else funcRet = ENDBIT_ERROR; break;
		case 353: if (length == 1) ret = this->pCanShm->SmFmEnableA; else funcRet = ENDBIT_ERROR; break;
		case 354: if (length == 1) ret = this->pCanShm->SmSwitchLoaderEnb; else funcRet = ENDBIT_ERROR; break;
		case 355: if (length == 1) ret = this->pCanShm->SmEnableSwtchSt; else funcRet = ENDBIT_ERROR; break;
		case 356: if (length == 1) ret = this->pCanShm->SmfwUpg; else funcRet = ENDBIT_ERROR; break;
		case 357: if (length == 1) ret = this->pCanShm->SmUpgradeFlag; else funcRet = ENDBIT_ERROR; break;
		case 358: if (length == 1) ret = this->pCanShm->SmOfflineMode; else funcRet = ENDBIT_ERROR; break;
		case 359: if (length == 1) ret = this->pCanShm->SmCommCtlMode; else funcRet = ENDBIT_ERROR; break;
		case 360: if (length == 6) ret = this->pCanShm->SmRsvBits; else funcRet = ENDBIT_ERROR; break;
		case 366: if (length == 1) ret = this->pCanShm->SmProdlineMode; else funcRet = ENDBIT_ERROR; break;
		case 367: if (length == 1) ret = this->pCanShm->SmFbdSocPwrOn; else funcRet = ENDBIT_ERROR; break;
		case 368: if (length == 6) ret = this->pCanShm->SmOpType; else funcRet = ENDBIT_ERROR; break;
		case 374: if (length == 1) ret = this->pCanShm->SmRsvBit; else funcRet = ENDBIT_ERROR; break;
		case 375: if (length == 1) ret = this->pCanShm->SmFmEnableB; else funcRet = ENDBIT_ERROR; break;
		case 376: if (length == 8) ret = this->pCanShm->SmOpReason; else funcRet = ENDBIT_ERROR; break;
		case 384: if (length == 3) ret = this->pCanShm->SmOpResult; else funcRet = ENDBIT_ERROR; break;
		case 387: if (length == 1) ret = this->pCanShm->SmHbeatRxState; else funcRet = ENDBIT_ERROR; break;
		case 388: if (length == 4) ret = this->pCanShm->SmPsmDisableBit; else funcRet = ENDBIT_ERROR; break;
		case 392: if (length == 4) ret = this->pCanShm->SmHeartBeatContent; else funcRet = ENDBIT_ERROR; break;
		case 396: if (length == 4) ret = this->pCanShm->SmHeartbeatSocMap; else funcRet = ENDBIT_ERROR; break;
		case 400: if (length == 4) ret = this->pCanShm->TIME_MONTH; else funcRet = ENDBIT_ERROR; break;
		case 404: if (length == 12) ret = this->pCanShm->TIME_YEAR; else funcRet = ENDBIT_ERROR; break;
		case 416: if (length == 8) ret = this->pCanShm->TIME_DAY; else funcRet = ENDBIT_ERROR; break;
		case 424: if (length == 8) ret = this->pCanShm->TIME_Hour; else funcRet = ENDBIT_ERROR; break;
		case 432: if (length == 8) ret = this->pCanShm->TIME_Minute; else funcRet = ENDBIT_ERROR; break;
		case 440: if (length == 8) ret = this->pCanShm->TIME_Second; else funcRet = ENDBIT_ERROR; break;
		case 448: if (length == 8) ret = this->pCanShm->StartUpCnt; else funcRet = ENDBIT_ERROR; break;
		case 456: if (length == 8) ret = this->pCanShm->SsStatus0; else funcRet = ENDBIT_ERROR; break;
		case 464: if (length == 8) ret = this->pCanShm->SsStatus1; else funcRet = ENDBIT_ERROR; break;
		case 472: if (length == 8) ret = this->pCanShm->SsStatus2; else funcRet = ENDBIT_ERROR; break;
		case 480: if (length == 8) ret = this->pCanShm->SsStatus3; else funcRet = ENDBIT_ERROR; break;
		case 488: if (length == 8) ret = this->pCanShm->SsStatus4; else funcRet = ENDBIT_ERROR; break;
		case 496: if (length == 8) ret = this->pCanShm->SsStatus5; else funcRet = ENDBIT_ERROR; break;
		case 504: if (length == 8) ret = this->pCanShm->SsStatus6; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case ADC_3: { 
		switch(startBit)
		{
		case 0: if (length == 8) ret = this->pCanShm->AlarmPktType; else funcRet = ENDBIT_ERROR; break;
		case 8: if (length == 8) ret = this->pCanShm->AlarmPktCount; else funcRet = ENDBIT_ERROR; break;
		case 16: if (length == 8) ret = this->pCanShm->AlarmNum; else funcRet = ENDBIT_ERROR; break;
		case 24: if (length == 16) ret = this->pCanShm->AlarmFaultId0; else funcRet = ENDBIT_ERROR; break;
		case 40: if (length == 16) ret = this->pCanShm->AlarmKeyPara0; else funcRet = ENDBIT_ERROR; break;
		case 56: if (length == 16) ret = this->pCanShm->AlarmFaultId1; else funcRet = ENDBIT_ERROR; break;
		case 72: if (length == 16) ret = this->pCanShm->AlarmKeyPara1; else funcRet = ENDBIT_ERROR; break;
		case 88: if (length == 16) ret = this->pCanShm->AlarmFaultId2; else funcRet = ENDBIT_ERROR; break;
		case 104: if (length == 16) ret = this->pCanShm->AlarmKeyPara2; else funcRet = ENDBIT_ERROR; break;
		case 120: if (length == 16) ret = this->pCanShm->AlarmFaultId3; else funcRet = ENDBIT_ERROR; break;
		case 136: if (length == 16) ret = this->pCanShm->AlarmKeyPara3; else funcRet = ENDBIT_ERROR; break;
		case 152: if (length == 16) ret = this->pCanShm->AlarmFaultId4; else funcRet = ENDBIT_ERROR; break;
		case 168: if (length == 16) ret = this->pCanShm->AlarmKeyPara4; else funcRet = ENDBIT_ERROR; break;
		case 184: if (length == 16) ret = this->pCanShm->AlarmFaultId5; else funcRet = ENDBIT_ERROR; break;
		case 200: if (length == 16) ret = this->pCanShm->AlarmKeyPara5; else funcRet = ENDBIT_ERROR; break;
		case 216: if (length == 16) ret = this->pCanShm->AlarmFaultId6; else funcRet = ENDBIT_ERROR; break;
		case 232: if (length == 16) ret = this->pCanShm->AlarmKeyPara6; else funcRet = ENDBIT_ERROR; break;
		case 248: if (length == 16) ret = this->pCanShm->AlarmFaultId7; else funcRet = ENDBIT_ERROR; break;
		case 264: if (length == 16) ret = this->pCanShm->AlarmKeyPara7; else funcRet = ENDBIT_ERROR; break;
		case 280: if (length == 16) ret = this->pCanShm->AlarmFaultId8; else funcRet = ENDBIT_ERROR; break;
		case 296: if (length == 16) ret = this->pCanShm->AlarmKeyPara8; else funcRet = ENDBIT_ERROR; break;
		case 312: if (length == 16) ret = this->pCanShm->AlarmFaultId9; else funcRet = ENDBIT_ERROR; break;
		case 328: if (length == 16) ret = this->pCanShm->AlarmKeyPara9; else funcRet = ENDBIT_ERROR; break;
		case 344: if (length == 16) ret = this->pCanShm->AlarmFaultId10; else funcRet = ENDBIT_ERROR; break;
		case 360: if (length == 16) ret = this->pCanShm->AlarmKeyPara10; else funcRet = ENDBIT_ERROR; break;
		case 376: if (length == 16) ret = this->pCanShm->AlarmFaultId11; else funcRet = ENDBIT_ERROR; break;
		case 392: if (length == 16) ret = this->pCanShm->AlarmKeyPara11; else funcRet = ENDBIT_ERROR; break;
		case 408: if (length == 16) ret = this->pCanShm->AlarmFaultId12; else funcRet = ENDBIT_ERROR; break;
		case 424: if (length == 16) ret = this->pCanShm->AlarmKeyPara12; else funcRet = ENDBIT_ERROR; break;
		case 440: if (length == 16) ret = this->pCanShm->AlarmFaultId13; else funcRet = ENDBIT_ERROR; break;
		case 456: if (length == 16) ret = this->pCanShm->AlarmKeyPara13; else funcRet = ENDBIT_ERROR; break;
		case 472: if (length == 16) ret = this->pCanShm->AlarmFaultId14; else funcRet = ENDBIT_ERROR; break;
		case 488: if (length == 16) ret = this->pCanShm->AlarmKeyPara14; else funcRet = ENDBIT_ERROR; break;
		case 504: if (length == 8) ret = this->pCanShm->AlarmRsv; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case ADC_4: { 
		switch(startBit)
		{
		case 0: if (length == 8) ret = this->pCanShm->EventType; else funcRet = ENDBIT_ERROR; break;
		case 8: if (length == 8) ret = this->pCanShm->EventSubModule; else funcRet = ENDBIT_ERROR; break;
		case 16: if (length == 8) ret = this->pCanShm->EventInfo0; else funcRet = ENDBIT_ERROR; break;
		case 24: if (length == 8) ret = this->pCanShm->EventInfo1; else funcRet = ENDBIT_ERROR; break;
		case 32: if (length == 8) ret = this->pCanShm->EventInfo2; else funcRet = ENDBIT_ERROR; break;
		case 40: if (length == 8) ret = this->pCanShm->EventInfo3; else funcRet = ENDBIT_ERROR; break;
		case 48: if (length == 8) ret = this->pCanShm->EventInfo4; else funcRet = ENDBIT_ERROR; break;
		case 56: if (length == 8) ret = this->pCanShm->EventInfo5; else funcRet = ENDBIT_ERROR; break;
		case 64: if (length == 8) ret = this->pCanShm->EventInfo6; else funcRet = ENDBIT_ERROR; break;
		case 72: if (length == 8) ret = this->pCanShm->EventInfo7; else funcRet = ENDBIT_ERROR; break;
		case 80: if (length == 8) ret = this->pCanShm->EventInfo8; else funcRet = ENDBIT_ERROR; break;
		case 88: if (length == 8) ret = this->pCanShm->EventInfo9; else funcRet = ENDBIT_ERROR; break;
		case 96: if (length == 8) ret = this->pCanShm->EventInfo10; else funcRet = ENDBIT_ERROR; break;
		case 104: if (length == 8) ret = this->pCanShm->EventInfo11; else funcRet = ENDBIT_ERROR; break;
		case 112: if (length == 8) ret = this->pCanShm->EventInfo12; else funcRet = ENDBIT_ERROR; break;
		case 120: if (length == 8) ret = this->pCanShm->EventInfo13; else funcRet = ENDBIT_ERROR; break;
		case 128: if (length == 8) ret = this->pCanShm->EventInfo14; else funcRet = ENDBIT_ERROR; break;
		case 136: if (length == 8) ret = this->pCanShm->EventInfo15; else funcRet = ENDBIT_ERROR; break;
		case 144: if (length == 8) ret = this->pCanShm->EventInfo16; else funcRet = ENDBIT_ERROR; break;
		case 152: if (length == 8) ret = this->pCanShm->EventInfo17; else funcRet = ENDBIT_ERROR; break;
		case 160: if (length == 8) ret = this->pCanShm->EventInfo18; else funcRet = ENDBIT_ERROR; break;
		case 168: if (length == 8) ret = this->pCanShm->EventInfo19; else funcRet = ENDBIT_ERROR; break;
		case 176: if (length == 8) ret = this->pCanShm->EventInfo20; else funcRet = ENDBIT_ERROR; break;
		case 184: if (length == 8) ret = this->pCanShm->EventInfo21; else funcRet = ENDBIT_ERROR; break;
		case 192: if (length == 8) ret = this->pCanShm->EventInfo22; else funcRet = ENDBIT_ERROR; break;
		case 200: if (length == 8) ret = this->pCanShm->EventInfo23; else funcRet = ENDBIT_ERROR; break;
		case 208: if (length == 8) ret = this->pCanShm->EventInfo24; else funcRet = ENDBIT_ERROR; break;
		case 216: if (length == 8) ret = this->pCanShm->EventInfo25; else funcRet = ENDBIT_ERROR; break;
		case 224: if (length == 8) ret = this->pCanShm->EventInfo26; else funcRet = ENDBIT_ERROR; break;
		case 232: if (length == 8) ret = this->pCanShm->EventInfo27; else funcRet = ENDBIT_ERROR; break;
		case 240: if (length == 8) ret = this->pCanShm->EventInfo28; else funcRet = ENDBIT_ERROR; break;
		case 248: if (length == 8) ret = this->pCanShm->EventInfo29; else funcRet = ENDBIT_ERROR; break;
		case 256: if (length == 8) ret = this->pCanShm->EventInfo30; else funcRet = ENDBIT_ERROR; break;
		case 264: if (length == 8) ret = this->pCanShm->EventInfo31; else funcRet = ENDBIT_ERROR; break;
		case 272: if (length == 8) ret = this->pCanShm->EventInfo32; else funcRet = ENDBIT_ERROR; break;
		case 280: if (length == 8) ret = this->pCanShm->EventInfo33; else funcRet = ENDBIT_ERROR; break;
		case 288: if (length == 8) ret = this->pCanShm->EventInfo34; else funcRet = ENDBIT_ERROR; break;
		case 296: if (length == 8) ret = this->pCanShm->EventInfo35; else funcRet = ENDBIT_ERROR; break;
		case 304: if (length == 8) ret = this->pCanShm->EventInfo36; else funcRet = ENDBIT_ERROR; break;
		case 312: if (length == 8) ret = this->pCanShm->EventInfo37; else funcRet = ENDBIT_ERROR; break;
		case 320: if (length == 8) ret = this->pCanShm->EventInfo38; else funcRet = ENDBIT_ERROR; break;
		case 328: if (length == 8) ret = this->pCanShm->EventInfo39; else funcRet = ENDBIT_ERROR; break;
		case 336: if (length == 8) ret = this->pCanShm->EventInfo40; else funcRet = ENDBIT_ERROR; break;
		case 344: if (length == 8) ret = this->pCanShm->EventInfo41; else funcRet = ENDBIT_ERROR; break;
		case 352: if (length == 8) ret = this->pCanShm->EventInfo42; else funcRet = ENDBIT_ERROR; break;
		case 360: if (length == 8) ret = this->pCanShm->EventInfo43; else funcRet = ENDBIT_ERROR; break;
		case 368: if (length == 8) ret = this->pCanShm->EventInfo44; else funcRet = ENDBIT_ERROR; break;
		case 376: if (length == 8) ret = this->pCanShm->EventInfo45; else funcRet = ENDBIT_ERROR; break;
		case 384: if (length == 8) ret = this->pCanShm->EventInfo46; else funcRet = ENDBIT_ERROR; break;
		case 392: if (length == 8) ret = this->pCanShm->EventInfo47; else funcRet = ENDBIT_ERROR; break;
		case 400: if (length == 8) ret = this->pCanShm->EventInfo48; else funcRet = ENDBIT_ERROR; break;
		case 408: if (length == 8) ret = this->pCanShm->EventInfo49; else funcRet = ENDBIT_ERROR; break;
		case 416: if (length == 8) ret = this->pCanShm->EventInfo50; else funcRet = ENDBIT_ERROR; break;
		case 424: if (length == 8) ret = this->pCanShm->EventInfo51; else funcRet = ENDBIT_ERROR; break;
		case 432: if (length == 8) ret = this->pCanShm->EventInfo52; else funcRet = ENDBIT_ERROR; break;
		case 440: if (length == 8) ret = this->pCanShm->EventInfo53; else funcRet = ENDBIT_ERROR; break;
		case 448: if (length == 8) ret = this->pCanShm->EventInfo54; else funcRet = ENDBIT_ERROR; break;
		case 456: if (length == 8) ret = this->pCanShm->EventInfo55; else funcRet = ENDBIT_ERROR; break;
		case 464: if (length == 8) ret = this->pCanShm->EventInfo56; else funcRet = ENDBIT_ERROR; break;
		case 472: if (length == 8) ret = this->pCanShm->EventInfo57; else funcRet = ENDBIT_ERROR; break;
		case 480: if (length == 8) ret = this->pCanShm->EventInfo58; else funcRet = ENDBIT_ERROR; break;
		case 488: if (length == 8) ret = this->pCanShm->EventInfo59; else funcRet = ENDBIT_ERROR; break;
		case 496: if (length == 8) ret = this->pCanShm->EventInfo60; else funcRet = ENDBIT_ERROR; break;
		case 504: if (length == 8) ret = this->pCanShm->EventInfo61; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case ADC_Diag_Req: { 
		switch(startBit)
		{
		case 504: if (length == 8) ret = this->pCanShm->ADC_Phy_Req_Data; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case ADC_Diag_Resp: { 
		switch(startBit)
		{
		case 504: if (length == 8) ret = this->pCanShm->ADC_Phy_Resp_Data; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case ADC_indentify: { 
		switch(startBit)
		{
		case 0: if (length == 3) ret = this->pCanShm->MessageType_ADC_GW; else funcRet = ENDBIT_ERROR; break;
		case 3: if (length == 1) ret = this->pCanShm->IdentifyReq_ADC_GW; else funcRet = ENDBIT_ERROR; break;
		case 8: if (length == 64) ret = this->pCanShm->Key_ADC_GW; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case AMP_Diag_Req: { 
		switch(startBit)
		{
		case 504: if (length == 8) ret = this->pCanShm->AMP_Phy_Req_Data; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case AMP_Diag_Resp: { 
		switch(startBit)
		{
		case 504: if (length == 8) ret = this->pCanShm->AMP_Phy_Resp_Data; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case APA_1: { 
		switch(startBit)
		{
		case 0: if (length == 8) ret = this->pCanShm->Checksum_APA_1; else funcRet = ENDBIT_ERROR; break;
		case 8: if (length == 4) ret = this->pCanShm->LiveCounter_APA_1; else funcRet = ENDBIT_ERROR; break;
		case 16: if (length == 12) ret = this->pCanShm->StopDistance; else funcRet = ENDBIT_ERROR; break;
		case 28: if (length == 4) ret = this->pCanShm->APA_RCP_EPASt; else funcRet = ENDBIT_ERROR; break;
		case 32: if (length == 6) ret = this->pCanShm->SpeedLimitation; else funcRet = ENDBIT_ERROR; break;
		case 40: if (length == 3) ret = this->pCanShm->APABrakeModeSt; else funcRet = ENDBIT_ERROR; break;
		case 43: if (length == 2) ret = this->pCanShm->FailureBrakeMode; else funcRet = ENDBIT_ERROR; break;
		case 45: if (length == 3) ret = this->pCanShm->TargetGearRequest_PSC; else funcRet = ENDBIT_ERROR; break;
		case 48: if (length == 13) ret = this->pCanShm->SteeringWAngleReq_APA; else funcRet = ENDBIT_ERROR; break;
		case 61: if (length == 1) ret = this->pCanShm->SteeringWAngleSignReq_APA; else funcRet = ENDBIT_ERROR; break;
		case 62: if (length == 2) ret = this->pCanShm->EPSControlRequest; else funcRet = ENDBIT_ERROR; break;
		case 64: if (length == 4) ret = this->pCanShm->BrakeFunctionMode; else funcRet = ENDBIT_ERROR; break;
		case 68: if (length == 4) ret = this->pCanShm->APA_FunctionIndication; else funcRet = ENDBIT_ERROR; break;
		case 72: if (length == 2) ret = this->pCanShm->APA_Parkingspace_Type_Current; else funcRet = ENDBIT_ERROR; break;
		case 74: if (length == 2) ret = this->pCanShm->APA_Parkingspace_Type_Last; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case APA_2: { 
		switch(startBit)
		{
		case 0: if (length == 8) ret = this->pCanShm->Checksum_APA_2; else funcRet = ENDBIT_ERROR; break;
		case 8: if (length == 4) ret = this->pCanShm->LiveCounter_APA_2; else funcRet = ENDBIT_ERROR; break;
		case 16: if (length == 5) ret = this->pCanShm->APA_Quit_Indication; else funcRet = ENDBIT_ERROR; break;
		case 21: if (length == 3) ret = this->pCanShm->APA_Recover_INT_Indication; else funcRet = ENDBIT_ERROR; break;
		case 24: if (length == 1) ret = this->pCanShm->APA_ButtonSt; else funcRet = ENDBIT_ERROR; break;
		case 28: if (length == 2) ret = this->pCanShm->APA_Parkslot_State; else funcRet = ENDBIT_ERROR; break;
		case 30: if (length == 2) ret = this->pCanShm->RearMirrorFoldReq; else funcRet = ENDBIT_ERROR; break;
		case 32: if (length == 7) ret = this->pCanShm->APA_Process_bar; else funcRet = ENDBIT_ERROR; break;
		case 40: if (length == 7) ret = this->pCanShm->SysTextinfo_APA; else funcRet = ENDBIT_ERROR; break;
		case 48: if (length == 4) ret = this->pCanShm->APA_SelectedSide; else funcRet = ENDBIT_ERROR; break;
		case 60: if (length == 2) ret = this->pCanShm->LightHornReq; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case APC_1: { 
		switch(startBit)
		{
		case 0: if (length == 8) ret = this->pCanShm->Checksum_APC_1; else funcRet = ENDBIT_ERROR; break;
		case 8: if (length == 4) ret = this->pCanShm->LiveCounter_APC_1; else funcRet = ENDBIT_ERROR; break;
		case 16: if (length == 15) ret = this->pCanShm->SteeringWheelAngleReq_LateralControl; else funcRet = ENDBIT_ERROR; break;
		case 31: if (length == 1) ret = this->pCanShm->SteeringWheelAngleReqSign_LateralControl; else funcRet = ENDBIT_ERROR; break;
		case 32: if (length == 10) ret = this->pCanShm->MaxTorqueReq_LateralControl; else funcRet = ENDBIT_ERROR; break;
		case 42: if (length == 1) ret = this->pCanShm->MaxTorqueReqSign_LateralControl; else funcRet = ENDBIT_ERROR; break;
		case 43: if (length == 1) ret = this->pCanShm->SteeringWheelAngleReqSt_LateralControl; else funcRet = ENDBIT_ERROR; break;
		case 48: if (length == 10) ret = this->pCanShm->MinTorqueReq_LateralControl; else funcRet = ENDBIT_ERROR; break;
		case 58: if (length == 1) ret = this->pCanShm->MinTorqueReqSign_LateralControl; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case APC_2: { 
		switch(startBit)
		{
		case 0: if (length == 8) ret = this->pCanShm->Checksum_APC_2; else funcRet = ENDBIT_ERROR; break;
		case 8: if (length == 4) ret = this->pCanShm->LiveCounter_APC_2; else funcRet = ENDBIT_ERROR; break;
		case 16: if (length == 10) ret = this->pCanShm->DecelerationRequest; else funcRet = ENDBIT_ERROR; break;
		case 26: if (length == 2) ret = this->pCanShm->DecelerationRequestSt; else funcRet = ENDBIT_ERROR; break;
		case 28: if (length == 2) ret = this->pCanShm->WorkingSt_AEB; else funcRet = ENDBIT_ERROR; break;
		case 30: if (length == 1) ret = this->pCanShm->ErrorSt_AEB; else funcRet = ENDBIT_ERROR; break;
		case 31: if (length == 1) ret = this->pCanShm->ErrorSt_ACC; else funcRet = ENDBIT_ERROR; break;
		case 32: if (length == 12) ret = this->pCanShm->TorqueRequest_ACC; else funcRet = ENDBIT_ERROR; break;
		case 44: if (length == 1) ret = this->pCanShm->TorqueRequestSt_ACC; else funcRet = ENDBIT_ERROR; break;
		case 45: if (length == 3) ret = this->pCanShm->WorkingSt_ACC; else funcRet = ENDBIT_ERROR; break;
		case 48: if (length == 1) ret = this->pCanShm->StandstillRequest_ACC; else funcRet = ENDBIT_ERROR; break;
		case 49: if (length == 1) ret = this->pCanShm->ABPReq; else funcRet = ENDBIT_ERROR; break;
		case 50: if (length == 1) ret = this->pCanShm->AWBReq; else funcRet = ENDBIT_ERROR; break;
		case 51: if (length == 3) ret = this->pCanShm->AWBlevel; else funcRet = ENDBIT_ERROR; break;
		case 54: if (length == 1) ret = this->pCanShm->ABAReq; else funcRet = ENDBIT_ERROR; break;
		case 55: if (length == 1) ret = this->pCanShm->ACCFunctionLimitSt; else funcRet = ENDBIT_ERROR; break;
		case 56: if (length == 3) ret = this->pCanShm->ABAlevel; else funcRet = ENDBIT_ERROR; break;
		case 59: if (length == 3) ret = this->pCanShm->Mode_AEB; else funcRet = ENDBIT_ERROR; break;
		case 62: if (length == 2) ret = this->pCanShm->WorkingSt_FCW; else funcRet = ENDBIT_ERROR; break;
		case 64: if (length == 1) ret = this->pCanShm->ErrorSt_FCW; else funcRet = ENDBIT_ERROR; break;
		case 65: if (length == 2) ret = this->pCanShm->WarningCmd_FCW; else funcRet = ENDBIT_ERROR; break;
		case 67: if (length == 2) ret = this->pCanShm->SensitivityInd_FCW; else funcRet = ENDBIT_ERROR; break;
		case 72: if (length == 2) ret = this->pCanShm->Intervention_LDP; else funcRet = ENDBIT_ERROR; break;
		case 74: if (length == 2) ret = this->pCanShm->WorkingSt_LDP; else funcRet = ENDBIT_ERROR; break;
		case 76: if (length == 1) ret = this->pCanShm->ErrorSt_LDP; else funcRet = ENDBIT_ERROR; break;
		case 77: if (length == 1) ret = this->pCanShm->TakeOverTip_LCK; else funcRet = ENDBIT_ERROR; break;
		case 78: if (length == 2) ret = this->pCanShm->HandsOffTip_LatCtrl; else funcRet = ENDBIT_ERROR; break;
		case 80: if (length == 2) ret = this->pCanShm->Mode_ELK_Intervention; else funcRet = ENDBIT_ERROR; break;
		case 83: if (length == 3) ret = this->pCanShm->WorkingSt_ELK; else funcRet = ENDBIT_ERROR; break;
		case 86: if (length == 1) ret = this->pCanShm->ErrorSt_ELK; else funcRet = ENDBIT_ERROR; break;
		case 88: if (length == 2) ret = this->pCanShm->Intervention_ELK; else funcRet = ENDBIT_ERROR; break;
		case 90: if (length == 3) ret = this->pCanShm->WarningCmd_Line; else funcRet = ENDBIT_ERROR; break;
		case 93: if (length == 1) ret = this->pCanShm->ErrorSt_SACC; else funcRet = ENDBIT_ERROR; break;
		case 96: if (length == 3) ret = this->pCanShm->WorkingSt_SACC; else funcRet = ENDBIT_ERROR; break;
		case 104: if (length == 8) ret = this->pCanShm->ACCTargetAcceleration; else funcRet = ENDBIT_ERROR; break;
		case 112: if (length == 7) ret = this->pCanShm->TargetA_UpLimit; else funcRet = ENDBIT_ERROR; break;
		case 119: if (length == 1) ret = this->pCanShm->TargetA_UpLimitReq; else funcRet = ENDBIT_ERROR; break;
		case 120: if (length == 7) ret = this->pCanShm->TargetA_DownLimit; else funcRet = ENDBIT_ERROR; break;
		case 128: if (length == 7) ret = this->pCanShm->TargetAGradient_MaxLimit; else funcRet = ENDBIT_ERROR; break;
		case 136: if (length == 7) ret = this->pCanShm->TargetAGradient_MinLimit; else funcRet = ENDBIT_ERROR; break;
		case 144: if (length == 2) ret = this->pCanShm->ShutdownMode; else funcRet = ENDBIT_ERROR; break;
		case 146: if (length == 3) ret = this->pCanShm->ACCMode_ESP; else funcRet = ENDBIT_ERROR; break;
		case 149: if (length == 1) ret = this->pCanShm->BrakePreferReq; else funcRet = ENDBIT_ERROR; break;
		case 151: if (length == 1) ret = this->pCanShm->DriveAwayReq; else funcRet = ENDBIT_ERROR; break;
		case 152: if (length == 1) ret = this->pCanShm->DecToStopReq; else funcRet = ENDBIT_ERROR; break;
		case 153: if (length == 3) ret = this->pCanShm->ACCMode_IC; else funcRet = ENDBIT_ERROR; break;
		case 156: if (length == 2) ret = this->pCanShm->WorkingSt_SGW; else funcRet = ENDBIT_ERROR; break;
		case 158: if (length == 1) ret = this->pCanShm->WarningCmd_SGW_Car; else funcRet = ENDBIT_ERROR; break;
		case 159: if (length == 1) ret = this->pCanShm->WarningCmd_SGW_Trafficlights; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case APC_3: { 
		switch(startBit)
		{
		case 16: if (length == 12) ret = this->pCanShm->Le_Line_latDistanceZero; else funcRet = ENDBIT_ERROR; break;
		case 28: if (length == 13) ret = this->pCanShm->Le_Line_latDistanceFirst; else funcRet = ENDBIT_ERROR; break;
		case 41: if (length == 13) ret = this->pCanShm->Le_Line_latDistanceSecond; else funcRet = ENDBIT_ERROR; break;
		case 54: if (length == 12) ret = this->pCanShm->Le_Line_latDistanceThird; else funcRet = ENDBIT_ERROR; break;
		case 66: if (length == 13) ret = this->pCanShm->Le_Line_longDistanceToend; else funcRet = ENDBIT_ERROR; break;
		case 80: if (length == 12) ret = this->pCanShm->NeLe_Line_latDistanceZero; else funcRet = ENDBIT_ERROR; break;
		case 92: if (length == 13) ret = this->pCanShm->NeLe_Line_latDistanceFirst; else funcRet = ENDBIT_ERROR; break;
		case 105: if (length == 13) ret = this->pCanShm->NeLe_Line_latDistanceSecond; else funcRet = ENDBIT_ERROR; break;
		case 118: if (length == 12) ret = this->pCanShm->NeLe_Line_latDistanceThird; else funcRet = ENDBIT_ERROR; break;
		case 130: if (length == 13) ret = this->pCanShm->NeLe_Line_longDistanceToend; else funcRet = ENDBIT_ERROR; break;
		case 144: if (length == 12) ret = this->pCanShm->Ri_Line_latDistanceZero; else funcRet = ENDBIT_ERROR; break;
		case 156: if (length == 13) ret = this->pCanShm->Ri_Line_latDistanceFirst; else funcRet = ENDBIT_ERROR; break;
		case 169: if (length == 13) ret = this->pCanShm->Ri_Line_latDistanceSecond; else funcRet = ENDBIT_ERROR; break;
		case 182: if (length == 12) ret = this->pCanShm->Ri_Line_latDistanceThird; else funcRet = ENDBIT_ERROR; break;
		case 194: if (length == 13) ret = this->pCanShm->Ri_Line_longDistanceToend; else funcRet = ENDBIT_ERROR; break;
		case 208: if (length == 12) ret = this->pCanShm->NeRi_Line_latDistanceZero; else funcRet = ENDBIT_ERROR; break;
		case 220: if (length == 13) ret = this->pCanShm->NeRi_Line_latDistanceFirst; else funcRet = ENDBIT_ERROR; break;
		case 233: if (length == 13) ret = this->pCanShm->NeRi_Line_latDistanceSecond; else funcRet = ENDBIT_ERROR; break;
		case 246: if (length == 12) ret = this->pCanShm->NeRi_Line_latDistanceThird; else funcRet = ENDBIT_ERROR; break;
		case 258: if (length == 13) ret = this->pCanShm->NeRi_Line_longDistanceToend; else funcRet = ENDBIT_ERROR; break;
		case 272: if (length == 13) ret = this->pCanShm->Le_Line_LaneStartPoint_x; else funcRet = ENDBIT_ERROR; break;
		case 285: if (length == 13) ret = this->pCanShm->NeLe_Line_LaneStartPoint_x; else funcRet = ENDBIT_ERROR; break;
		case 298: if (length == 13) ret = this->pCanShm->Ri_Line_LaneStartPoint_x; else funcRet = ENDBIT_ERROR; break;
		case 311: if (length == 13) ret = this->pCanShm->NeRi_Line_LaneStartPoint_x; else funcRet = ENDBIT_ERROR; break;
		case 324: if (length == 2) ret = this->pCanShm->Le_Line_Type; else funcRet = ENDBIT_ERROR; break;
		case 326: if (length == 2) ret = this->pCanShm->Ri_Line_Type; else funcRet = ENDBIT_ERROR; break;
		case 328: if (length == 2) ret = this->pCanShm->NeLe_Line_Type; else funcRet = ENDBIT_ERROR; break;
		case 330: if (length == 2) ret = this->pCanShm->NeRi_Line_Type; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case APC_4: { 
		switch(startBit)
		{
		case 16: if (length == 8) ret = this->pCanShm->LimitedVehicleSpeed_ISA; else funcRet = ENDBIT_ERROR; break;
		case 24: if (length == 2) ret = this->pCanShm->WorkingSt_ISA; else funcRet = ENDBIT_ERROR; break;
		case 26: if (length == 2) ret = this->pCanShm->WarningCmd_ISA; else funcRet = ENDBIT_ERROR; break;
		case 28: if (length == 1) ret = this->pCanShm->ErrorSt_ISA; else funcRet = ENDBIT_ERROR; break;
		case 29: if (length == 3) ret = this->pCanShm->SysTextinfo_IFC; else funcRet = ENDBIT_ERROR; break;
		case 38: if (length == 1) ret = this->pCanShm->ErrorSt_IHC; else funcRet = ENDBIT_ERROR; break;
		case 39: if (length == 1) ret = this->pCanShm->HighbeamReq_IHC; else funcRet = ENDBIT_ERROR; break;
		case 40: if (length == 2) ret = this->pCanShm->Speed_limitation_board_type; else funcRet = ENDBIT_ERROR; break;
		case 42: if (length == 1) ret = this->pCanShm->MPCBliSts; else funcRet = ENDBIT_ERROR; break;
		case 43: if (length == 3) ret = this->pCanShm->SysTextinfo_MPC; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case APC_6: { 
		switch(startBit)
		{
		case 0: if (length == 8) ret = this->pCanShm->Checksum_APC_6; else funcRet = ENDBIT_ERROR; break;
		case 8: if (length == 4) ret = this->pCanShm->LiveCounter_APC_6; else funcRet = ENDBIT_ERROR; break;
		case 16: if (length == 8) ret = this->pCanShm->CruiseSpeedSetting_ACC; else funcRet = ENDBIT_ERROR; break;
		case 24: if (length == 3) ret = this->pCanShm->TimeGapSetting; else funcRet = ENDBIT_ERROR; break;
		case 27: if (length == 1) ret = this->pCanShm->ObjectSelect; else funcRet = ENDBIT_ERROR; break;
		case 28: if (length == 4) ret = this->pCanShm->SysTextinfo; else funcRet = ENDBIT_ERROR; break;
		case 32: if (length == 1) ret = this->pCanShm->CruiseStatus_SACC; else funcRet = ENDBIT_ERROR; break;
		case 33: if (length == 1) ret = this->pCanShm->ExtremeEngySaveTip_ACC; else funcRet = ENDBIT_ERROR; break;
		case 35: if (length == 1) ret = this->pCanShm->TakeOverReq; else funcRet = ENDBIT_ERROR; break;
		case 36: if (length == 2) ret = this->pCanShm->WorkingSt_FCW_IBC; else funcRet = ENDBIT_ERROR; break;
		case 38: if (length == 1) ret = this->pCanShm->ErrorSt_FCW_IBC; else funcRet = ENDBIT_ERROR; break;
		case 40: if (length == 2) ret = this->pCanShm->WorkingSt_LDW; else funcRet = ENDBIT_ERROR; break;
		case 42: if (length == 2) ret = this->pCanShm->WarningCmd_LDW; else funcRet = ENDBIT_ERROR; break;
		case 44: if (length == 2) ret = this->pCanShm->LaneDetectSt; else funcRet = ENDBIT_ERROR; break;
		case 46: if (length == 2) ret = this->pCanShm->SensitivityInd_LDW; else funcRet = ENDBIT_ERROR; break;
		case 48: if (length == 1) ret = this->pCanShm->ErrorSt_LDW; else funcRet = ENDBIT_ERROR; break;
		case 49: if (length == 2) ret = this->pCanShm->ADC_SWupgradeSt; else funcRet = ENDBIT_ERROR; break;
		case 51: if (length == 1) ret = this->pCanShm->ADC_CamFOV_HeatReq; else funcRet = ENDBIT_ERROR; break;
		case 58: if (length == 2) ret = this->pCanShm->LDWLDP_Response; else funcRet = ENDBIT_ERROR; break;
		case 60: if (length == 2) ret = this->pCanShm->WorkingSt_ASL; else funcRet = ENDBIT_ERROR; break;
		case 62: if (length == 1) ret = this->pCanShm->ErrorSt_ASL; else funcRet = ENDBIT_ERROR; break;
		case 63: if (length == 1) ret = this->pCanShm->ASLReq; else funcRet = ENDBIT_ERROR; break;
		case 64: if (length == 8) ret = this->pCanShm->ADAS_FrntTar1X_ACC; else funcRet = ENDBIT_ERROR; break;
		case 72: if (length == 5) ret = this->pCanShm->ADAS_FrntTar1Y_ACC; else funcRet = ENDBIT_ERROR; break;
		case 77: if (length == 3) ret = this->pCanShm->ADAS_FrntTar1Typ_ACC; else funcRet = ENDBIT_ERROR; break;
		case 80: if (length == 8) ret = this->pCanShm->ADAS_FrntTar2X_ACC; else funcRet = ENDBIT_ERROR; break;
		case 88: if (length == 5) ret = this->pCanShm->ADAS_FrntTar2Y_ACC; else funcRet = ENDBIT_ERROR; break;
		case 96: if (length == 8) ret = this->pCanShm->ADAS_LeFrntTarX_ACC; else funcRet = ENDBIT_ERROR; break;
		case 104: if (length == 5) ret = this->pCanShm->ADAS_LeFrntTarY_ACC; else funcRet = ENDBIT_ERROR; break;
		case 109: if (length == 3) ret = this->pCanShm->ADAS_LeFrntTarTyp_ACC; else funcRet = ENDBIT_ERROR; break;
		case 112: if (length == 8) ret = this->pCanShm->ADAS_RiFrntTarX_ACC; else funcRet = ENDBIT_ERROR; break;
		case 120: if (length == 5) ret = this->pCanShm->ADAS_RiFrntTarY_ACC; else funcRet = ENDBIT_ERROR; break;
		case 125: if (length == 3) ret = this->pCanShm->ADAS_RiFrntTarTyp_ACC; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case ATC_1: { 
		switch(startBit)
		{
		case 0: if (length == 8) ret = this->pCanShm->Checksum_ATC_1; else funcRet = ENDBIT_ERROR; break;
		case 8: if (length == 4) ret = this->pCanShm->LiveCounter_ATC_1; else funcRet = ENDBIT_ERROR; break;
		case 16: if (length == 8) ret = this->pCanShm->ATC_BlowerPower; else funcRet = ENDBIT_ERROR; break;
		case 24: if (length == 10) ret = this->pCanShm->AC_PTCCurrentValue; else funcRet = ENDBIT_ERROR; break;
		case 37: if (length == 1) ret = this->pCanShm->ATC_AGMRequest; else funcRet = ENDBIT_ERROR; break;
		case 38: if (length == 2) ret = this->pCanShm->AC_DeiceRunIndication; else funcRet = ENDBIT_ERROR; break;
		case 40: if (length == 10) ret = this->pCanShm->PTCActualPower; else funcRet = ENDBIT_ERROR; break;
		case 53: if (length == 1) ret = this->pCanShm->ATC_ShutdownEnable_H; else funcRet = ENDBIT_ERROR; break;
		case 54: if (length == 2) ret = this->pCanShm->AC_FanRequest; else funcRet = ENDBIT_ERROR; break;
		case 56: if (length == 9) ret = this->pCanShm->ATC_PowerConsumption_H; else funcRet = ENDBIT_ERROR; break;
		case 65: if (length == 2) ret = this->pCanShm->AC_EngineReq; else funcRet = ENDBIT_ERROR; break;
		case 69: if (length == 2) ret = this->pCanShm->AC_Status; else funcRet = ENDBIT_ERROR; break;
		case 71: if (length == 1) ret = this->pCanShm->BatteryHeat_RequsetHeatTip; else funcRet = ENDBIT_ERROR; break;
		case 72: if (length == 6) ret = this->pCanShm->ExpectTemp_Left; else funcRet = ENDBIT_ERROR; break;
		case 78: if (length == 1) ret = this->pCanShm->WorkingSt_AC; else funcRet = ENDBIT_ERROR; break;
		case 79: if (length == 1) ret = this->pCanShm->AutoMode; else funcRet = ENDBIT_ERROR; break;
		case 80: if (length == 6) ret = this->pCanShm->ExpectTemp_Right; else funcRet = ENDBIT_ERROR; break;
		case 86: if (length == 1) ret = this->pCanShm->SYNCMode; else funcRet = ENDBIT_ERROR; break;
		case 87: if (length == 1) ret = this->pCanShm->DEFMode; else funcRet = ENDBIT_ERROR; break;
		case 88: if (length == 4) ret = this->pCanShm->BlowLevel; else funcRet = ENDBIT_ERROR; break;
		case 92: if (length == 3) ret = this->pCanShm->BlowMode; else funcRet = ENDBIT_ERROR; break;
		case 95: if (length == 1) ret = this->pCanShm->Coldingmode_ATC; else funcRet = ENDBIT_ERROR; break;
		case 96: if (length == 8) ret = this->pCanShm->AmbientTemp; else funcRet = ENDBIT_ERROR; break;
		case 105: if (length == 1) ret = this->pCanShm->IntelligentAirOutletInd; else funcRet = ENDBIT_ERROR; break;
		case 106: if (length == 2) ret = this->pCanShm->FRSRECMode; else funcRet = ENDBIT_ERROR; break;
		case 108: if (length == 2) ret = this->pCanShm->CompressorDisplay; else funcRet = ENDBIT_ERROR; break;
		case 110: if (length == 1) ret = this->pCanShm->WindowHeatReq_Rear; else funcRet = ENDBIT_ERROR; break;
		case 111: if (length == 1) ret = this->pCanShm->ColdcatalystWarning; else funcRet = ENDBIT_ERROR; break;
		case 112: if (length == 3) ret = this->pCanShm->AC_TMHeatLevelReq; else funcRet = ENDBIT_ERROR; break;
		case 124: if (length == 2) ret = this->pCanShm->FailureState_ATC; else funcRet = ENDBIT_ERROR; break;
		case 126: if (length == 2) ret = this->pCanShm->heatingmode_ATC; else funcRet = ENDBIT_ERROR; break;
		case 132: if (length == 1) ret = this->pCanShm->ADSFunctionInd; else funcRet = ENDBIT_ERROR; break;
		case 136: if (length == 7) ret = this->pCanShm->ACFanpwmreq; else funcRet = ENDBIT_ERROR; break;
		case 160: if (length == 7) ret = this->pCanShm->ATC_AGMPositionRequest; else funcRet = ENDBIT_ERROR; break;
		case 192: if (length == 3) ret = this->pCanShm->RCF_ACPower; else funcRet = ENDBIT_ERROR; break;
		case 195: if (length == 3) ret = this->pCanShm->RCF_DEF; else funcRet = ENDBIT_ERROR; break;
		case 203: if (length == 2) ret = this->pCanShm->RCF_BlowLevelSet; else funcRet = ENDBIT_ERROR; break;
		case 205: if (length == 3) ret = this->pCanShm->Auto_RCF; else funcRet = ENDBIT_ERROR; break;
		case 208: if (length == 4) ret = this->pCanShm->RCF_BLWModeSet; else funcRet = ENDBIT_ERROR; break;
		case 216: if (length == 2) ret = this->pCanShm->RCF_TempSet; else funcRet = ENDBIT_ERROR; break;
		case 224: if (length == 3) ret = this->pCanShm->FRSREC_RemoteControlFeedback; else funcRet = ENDBIT_ERROR; break;
		case 227: if (length == 3) ret = this->pCanShm->Compressor_RemoteControlFeedback; else funcRet = ENDBIT_ERROR; break;
		case 232: if (length == 13) ret = this->pCanShm->AC_D_EWP_Setspeed; else funcRet = ENDBIT_ERROR; break;
		case 245: if (length == 3) ret = this->pCanShm->AC_D_EWP_Post_running_mode; else funcRet = ENDBIT_ERROR; break;
		case 248: if (length == 13) ret = this->pCanShm->AC_B_EWP_Setspeed; else funcRet = ENDBIT_ERROR; break;
		case 261: if (length == 3) ret = this->pCanShm->AC_B_EWP_Post_running_mode; else funcRet = ENDBIT_ERROR; break;
		case 264: if (length == 8) ret = this->pCanShm->AC_VCU_CMV1PosSetReq; else funcRet = ENDBIT_ERROR; break;
		case 280: if (length == 4) ret = this->pCanShm->AutoACModeFunInd; else funcRet = ENDBIT_ERROR; break;
		case 304: if (length == 10) ret = this->pCanShm->AC_VCU_HctvCmdVlvPosn; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case ATC_2: { 
		switch(startBit)
		{
		case 0: if (length == 8) ret = this->pCanShm->Checksum_ATC_2; else funcRet = ENDBIT_ERROR; break;
		case 8: if (length == 4) ret = this->pCanShm->LiveCounter_ATC_2; else funcRet = ENDBIT_ERROR; break;
		case 16: if (length == 1) ret = this->pCanShm->VentilationFunctionByRMKeyInd; else funcRet = ENDBIT_ERROR; break;
		case 17: if (length == 1) ret = this->pCanShm->VehUnlockandVentilationFunInd; else funcRet = ENDBIT_ERROR; break;
		case 18: if (length == 1) ret = this->pCanShm->SelfDryingFunctionInd; else funcRet = ENDBIT_ERROR; break;
		case 21: if (length == 1) ret = this->pCanShm->ACFilterRpmNotifSt; else funcRet = ENDBIT_ERROR; break;
		case 22: if (length == 2) ret = this->pCanShm->ACFilterReplacementResetFeedback; else funcRet = ENDBIT_ERROR; break;
		case 24: if (length == 1) ret = this->pCanShm->SmartPurificationFunctionInd; else funcRet = ENDBIT_ERROR; break;
		case 25: if (length == 1) ret = this->pCanShm->PopSmartPurificaionStart; else funcRet = ENDBIT_ERROR; break;
		case 26: if (length == 1) ret = this->pCanShm->ExtremeColdInd; else funcRet = ENDBIT_ERROR; break;
		case 27: if (length == 1) ret = this->pCanShm->ExtremeHotInd; else funcRet = ENDBIT_ERROR; break;
		case 28: if (length == 1) ret = this->pCanShm->ACEcoModeInd; else funcRet = ENDBIT_ERROR; break;
		case 29: if (length == 1) ret = this->pCanShm->AutoDefogInd; else funcRet = ENDBIT_ERROR; break;
		case 30: if (length == 1) ret = this->pCanShm->BlueToothPhoneACReduceInd; else funcRet = ENDBIT_ERROR; break;
		case 32: if (length == 8) ret = this->pCanShm->VehicleInsideTemp; else funcRet = ENDBIT_ERROR; break;
		case 40: if (length == 5) ret = this->pCanShm->ACTempLevelStatus; else funcRet = ENDBIT_ERROR; break;
		case 48: if (length == 8) ret = this->pCanShm->AmbientTemp_backup; else funcRet = ENDBIT_ERROR; break;
		case 56: if (length == 8) ret = this->pCanShm->AC_CompressorDispalcementDuty; else funcRet = ENDBIT_ERROR; break;
		case 64: if (length == 8) ret = this->pCanShm->AC_InternalTemp; else funcRet = ENDBIT_ERROR; break;
		case 72: if (length == 8) ret = this->pCanShm->AC_FanDutyRequest; else funcRet = ENDBIT_ERROR; break;
		case 80: if (length == 16) ret = this->pCanShm->TargetSpeed; else funcRet = ENDBIT_ERROR; break;
		case 96: if (length == 1) ret = this->pCanShm->CompressorPermission; else funcRet = ENDBIT_ERROR; break;
		case 97: if (length == 1) ret = this->pCanShm->ResetRequest; else funcRet = ENDBIT_ERROR; break;
		case 98: if (length == 4) ret = this->pCanShm->ACFilterUsageLevel; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case ATC_3: { 
		switch(startBit)
		{
		case 0: if (length == 8) ret = this->pCanShm->Checksum_ATC_3; else funcRet = ENDBIT_ERROR; break;
		case 8: if (length == 4) ret = this->pCanShm->LiveCounter_ATC_3; else funcRet = ENDBIT_ERROR; break;
		case 16: if (length == 8) ret = this->pCanShm->VelocityAdjustModuleVoltage; else funcRet = ENDBIT_ERROR; break;
		case 24: if (length == 11) ret = this->pCanShm->EvaporatorTemperature; else funcRet = ENDBIT_ERROR; break;
		case 40: if (length == 11) ret = this->pCanShm->CompressorOutletTemperature; else funcRet = ENDBIT_ERROR; break;
		case 56: if (length == 12) ret = this->pCanShm->CompressorOutletPressure; else funcRet = ENDBIT_ERROR; break;
		case 72: if (length == 11) ret = this->pCanShm->CompressorInletTemperature; else funcRet = ENDBIT_ERROR; break;
		case 88: if (length == 12) ret = this->pCanShm->CompressorInletPressure; else funcRet = ENDBIT_ERROR; break;
		case 104: if (length == 11) ret = this->pCanShm->IndoorTemperature; else funcRet = ENDBIT_ERROR; break;
		case 120: if (length == 11) ret = this->pCanShm->EnvironmentTemperature; else funcRet = ENDBIT_ERROR; break;
		case 136: if (length == 11) ret = this->pCanShm->LCCWaterTemperature; else funcRet = ENDBIT_ERROR; break;
		case 152: if (length == 11) ret = this->pCanShm->LCCRefrigeratingFluidTemperature; else funcRet = ENDBIT_ERROR; break;
		case 168: if (length == 11) ret = this->pCanShm->PTCEffluentTemperature; else funcRet = ENDBIT_ERROR; break;
		case 184: if (length == 9) ret = this->pCanShm->ModeDamperMotorVoltage; else funcRet = ENDBIT_ERROR; break;
		case 200: if (length == 9) ret = this->pCanShm->DriverTemperatureDamperMotorVol; else funcRet = ENDBIT_ERROR; break;
		case 216: if (length == 9) ret = this->pCanShm->PassengerTemperatureDamperMotorVol; else funcRet = ENDBIT_ERROR; break;
		case 232: if (length == 9) ret = this->pCanShm->InternalCirculationMotorVol; else funcRet = ENDBIT_ERROR; break;
		case 248: if (length == 11) ret = this->pCanShm->EvaporatorOutTemperature; else funcRet = ENDBIT_ERROR; break;
		case 264: if (length == 1) ret = this->pCanShm->WarmAirPumpWarning; else funcRet = ENDBIT_ERROR; break;
		case 265: if (length == 2) ret = this->pCanShm->ACEvaporatorTempSensorFaultSt; else funcRet = ENDBIT_ERROR; break;
		case 267: if (length == 2) ret = this->pCanShm->ACAmbientTempSensorFaultSt; else funcRet = ENDBIT_ERROR; break;
		case 269: if (length == 2) ret = this->pCanShm->ACInCarTempSensorFaultSt; else funcRet = ENDBIT_ERROR; break;
		case 271: if (length == 1) ret = this->pCanShm->LCCOutWaterTempSensorLVFaultSt; else funcRet = ENDBIT_ERROR; break;
		case 272: if (length == 1) ret = this->pCanShm->LCCOutWaterTempSensorHVFaultSt; else funcRet = ENDBIT_ERROR; break;
		case 273: if (length == 1) ret = this->pCanShm->LCCCoolingTempSensorLVFaultSt; else funcRet = ENDBIT_ERROR; break;
		case 274: if (length == 1) ret = this->pCanShm->LCCCoolingTempSensorHVFaultSt; else funcRet = ENDBIT_ERROR; break;
		case 275: if (length == 1) ret = this->pCanShm->PColdWarmMotorOutCtrlFaultSt; else funcRet = ENDBIT_ERROR; break;
		case 276: if (length == 1) ret = this->pCanShm->PColdWarmMotorFbHVFaultSt; else funcRet = ENDBIT_ERROR; break;
		case 277: if (length == 1) ret = this->pCanShm->PColdWarmMotorFbLVFaultSt; else funcRet = ENDBIT_ERROR; break;
		case 278: if (length == 1) ret = this->pCanShm->AirOutCoolPressSensorLVFaultSt; else funcRet = ENDBIT_ERROR; break;
		case 279: if (length == 1) ret = this->pCanShm->AirOutCoolPressSensorHVFaultSt; else funcRet = ENDBIT_ERROR; break;
		case 280: if (length == 1) ret = this->pCanShm->AmbientTempSensorLVFaultSt; else funcRet = ENDBIT_ERROR; break;
		case 281: if (length == 1) ret = this->pCanShm->AmbientTempSensorHVFaultSt; else funcRet = ENDBIT_ERROR; break;
		case 282: if (length == 1) ret = this->pCanShm->EvaporatorTempSensorLVFaultSt; else funcRet = ENDBIT_ERROR; break;
		case 283: if (length == 1) ret = this->pCanShm->EvaporatorTempSensorHVFaultSt; else funcRet = ENDBIT_ERROR; break;
		case 284: if (length == 1) ret = this->pCanShm->InCarTempSensorLVFaultSt; else funcRet = ENDBIT_ERROR; break;
		case 285: if (length == 1) ret = this->pCanShm->InCarTempSensorHVFaultSt; else funcRet = ENDBIT_ERROR; break;
		case 286: if (length == 1) ret = this->pCanShm->PTCOutWaterTempSensorLVFaultSt; else funcRet = ENDBIT_ERROR; break;
		case 287: if (length == 1) ret = this->pCanShm->PTCOutWaterTempSensorHVFaultSt; else funcRet = ENDBIT_ERROR; break;
		case 288: if (length == 1) ret = this->pCanShm->AirOutTempSensorLVFaultSt; else funcRet = ENDBIT_ERROR; break;
		case 289: if (length == 1) ret = this->pCanShm->AirOutTempSensorHVFaultSt; else funcRet = ENDBIT_ERROR; break;
		case 290: if (length == 1) ret = this->pCanShm->InhalePressSensorLVFaultSt; else funcRet = ENDBIT_ERROR; break;
		case 291: if (length == 1) ret = this->pCanShm->InhalePressSensorHVFaultSt; else funcRet = ENDBIT_ERROR; break;
		case 292: if (length == 1) ret = this->pCanShm->InhaleTempSensorLVFaultSt; else funcRet = ENDBIT_ERROR; break;
		case 293: if (length == 1) ret = this->pCanShm->InhaleTempSensorHVFaultSt; else funcRet = ENDBIT_ERROR; break;
		case 294: if (length == 1) ret = this->pCanShm->DTempMotorOutCtrlFaultSt; else funcRet = ENDBIT_ERROR; break;
		case 295: if (length == 1) ret = this->pCanShm->DTempMotorFbLVFaultSt; else funcRet = ENDBIT_ERROR; break;
		case 296: if (length == 1) ret = this->pCanShm->DTempMotorFbHVFaultSt; else funcRet = ENDBIT_ERROR; break;
		case 297: if (length == 1) ret = this->pCanShm->ModeMotorOutCtrlFaultSt; else funcRet = ENDBIT_ERROR; break;
		case 298: if (length == 1) ret = this->pCanShm->ModeMotorFbLVFaultSt; else funcRet = ENDBIT_ERROR; break;
		case 299: if (length == 1) ret = this->pCanShm->ModeMotorFbHVFaultSt; else funcRet = ENDBIT_ERROR; break;
		case 300: if (length == 1) ret = this->pCanShm->CycleMotorOutCtrlFaultSt; else funcRet = ENDBIT_ERROR; break;
		case 301: if (length == 1) ret = this->pCanShm->CycleMotorFbLVFaultSt; else funcRet = ENDBIT_ERROR; break;
		case 302: if (length == 1) ret = this->pCanShm->CycleMotorFbHVFaultSt; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case ATC_4: { 
		switch(startBit)
		{
		case 0: if (length == 8) ret = this->pCanShm->Checksum_ATC_4; else funcRet = ENDBIT_ERROR; break;
		case 8: if (length == 4) ret = this->pCanShm->LiveCounter_ATC_4; else funcRet = ENDBIT_ERROR; break;
		case 16: if (length == 8) ret = this->pCanShm->DriverTemperatureDamperMotor; else funcRet = ENDBIT_ERROR; break;
		case 24: if (length == 8) ret = this->pCanShm->PassengerTemperatureDamperMotor; else funcRet = ENDBIT_ERROR; break;
		case 32: if (length == 8) ret = this->pCanShm->InternalCirculationMotor; else funcRet = ENDBIT_ERROR; break;
		case 40: if (length == 8) ret = this->pCanShm->BlowerMotorVoltage; else funcRet = ENDBIT_ERROR; break;
		case 48: if (length == 8) ret = this->pCanShm->WarmAirPumpPosition; else funcRet = ENDBIT_ERROR; break;
		case 56: if (length == 3) ret = this->pCanShm->WindWarmPTCLevel; else funcRet = ENDBIT_ERROR; break;
		case 59: if (length == 3) ret = this->pCanShm->DamperMotorMode; else funcRet = ENDBIT_ERROR; break;
		case 62: if (length == 1) ret = this->pCanShm->CutoffExpansionValve; else funcRet = ENDBIT_ERROR; break;
		case 63: if (length == 1) ret = this->pCanShm->BlowerRelay; else funcRet = ENDBIT_ERROR; break;
		case 64: if (length == 1) ret = this->pCanShm->AirConditionRelay; else funcRet = ENDBIT_ERROR; break;
		case 65: if (length == 1) ret = this->pCanShm->MotorCoolSysToolStatus; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case BCM_1: { 
		switch(startBit)
		{
		case 0: if (length == 8) ret = this->pCanShm->Checksum_BCM_1; else funcRet = ENDBIT_ERROR; break;
		case 8: if (length == 4) ret = this->pCanShm->LiveCounter_BCM_1; else funcRet = ENDBIT_ERROR; break;
		case 16: if (length == 1) ret = this->pCanShm->PositionLightFaultSt_front; else funcRet = ENDBIT_ERROR; break;
		case 17: if (length == 1) ret = this->pCanShm->PositionLightFaultSt_rear; else funcRet = ENDBIT_ERROR; break;
		case 18: if (length == 1) ret = this->pCanShm->ElectricReleaseDoorFaultSt_FL; else funcRet = ENDBIT_ERROR; break;
		case 19: if (length == 1) ret = this->pCanShm->LowBeamErrorSt_Left; else funcRet = ENDBIT_ERROR; break;
		case 20: if (length == 1) ret = this->pCanShm->LowBeamErrorSt_Right; else funcRet = ENDBIT_ERROR; break;
		case 21: if (length == 1) ret = this->pCanShm->ElectricReleaseDoorFaultSt_FR; else funcRet = ENDBIT_ERROR; break;
		case 22: if (length == 1) ret = this->pCanShm->HighBeamErrorSt_Left; else funcRet = ENDBIT_ERROR; break;
		case 23: if (length == 1) ret = this->pCanShm->HighBeamErrorSt_Right; else funcRet = ENDBIT_ERROR; break;
		case 24: if (length == 3) ret = this->pCanShm->AntiTheftStInner; else funcRet = ENDBIT_ERROR; break;
		case 28: if (length == 1) ret = this->pCanShm->DayRunningLightFalutSt_L; else funcRet = ENDBIT_ERROR; break;
		case 29: if (length == 1) ret = this->pCanShm->DayRunningLightFalutSt_R; else funcRet = ENDBIT_ERROR; break;
		case 30: if (length == 1) ret = this->pCanShm->FrontWiperParkPositon; else funcRet = ENDBIT_ERROR; break;
		case 31: if (length == 1) ret = this->pCanShm->ElectricReleaseDoorFaultSt_RL; else funcRet = ENDBIT_ERROR; break;
		case 32: if (length == 1) ret = this->pCanShm->TurningSWSt_Left; else funcRet = ENDBIT_ERROR; break;
		case 33: if (length == 1) ret = this->pCanShm->TurningSWSt_right; else funcRet = ENDBIT_ERROR; break;
		case 34: if (length == 1) ret = this->pCanShm->TurningWorkSt_Left; else funcRet = ENDBIT_ERROR; break;
		case 35: if (length == 1) ret = this->pCanShm->TurningWorkSt_Right; else funcRet = ENDBIT_ERROR; break;
		case 36: if (length == 1) ret = this->pCanShm->TurningLightInd_Left; else funcRet = ENDBIT_ERROR; break;
		case 37: if (length == 1) ret = this->pCanShm->TurningLightInd_Right; else funcRet = ENDBIT_ERROR; break;
		case 38: if (length == 1) ret = this->pCanShm->TurningLightFaultSt_Left; else funcRet = ENDBIT_ERROR; break;
		case 39: if (length == 1) ret = this->pCanShm->TurningLightFaultSt_Right; else funcRet = ENDBIT_ERROR; break;
		case 40: if (length == 3) ret = this->pCanShm->WiperSt_Front; else funcRet = ENDBIT_ERROR; break;
		case 43: if (length == 1) ret = this->pCanShm->SeatHeatFaultSt_Driver; else funcRet = ENDBIT_ERROR; break;
		case 44: if (length == 1) ret = this->pCanShm->SeatHeatFaultSt_Passenger; else funcRet = ENDBIT_ERROR; break;
		case 45: if (length == 1) ret = this->pCanShm->SeatVentFaultSt_Driver; else funcRet = ENDBIT_ERROR; break;
		case 46: if (length == 1) ret = this->pCanShm->SeatVentFaultSt_Passenger; else funcRet = ENDBIT_ERROR; break;
		case 48: if (length == 1) ret = this->pCanShm->LogoLightFaultSt; else funcRet = ENDBIT_ERROR; break;
		case 49: if (length == 2) ret = this->pCanShm->BLEFindCarFeedBack; else funcRet = ENDBIT_ERROR; break;
		case 51: if (length == 1) ret = this->pCanShm->RearFogLightFaultSt; else funcRet = ENDBIT_ERROR; break;
		case 52: if (length == 1) ret = this->pCanShm->ElectricReleaseDoorFaultSt_RR; else funcRet = ENDBIT_ERROR; break;
		case 53: if (length == 1) ret = this->pCanShm->WashSysSt_Front; else funcRet = ENDBIT_ERROR; break;
		case 54: if (length == 1) ret = this->pCanShm->SteeringWheelFaultSt; else funcRet = ENDBIT_ERROR; break;
		case 55: if (length == 1) ret = this->pCanShm->SteeringWheelNTCFaultSt; else funcRet = ENDBIT_ERROR; break;
		case 56: if (length == 1) ret = this->pCanShm->HazardWarningSt; else funcRet = ENDBIT_ERROR; break;
		case 57: if (length == 1) ret = this->pCanShm->SeatHeatNTCFaultSt_Driver; else funcRet = ENDBIT_ERROR; break;
		case 58: if (length == 1) ret = this->pCanShm->SeatHeatNTCFaultSt_Passenger; else funcRet = ENDBIT_ERROR; break;
		case 59: if (length == 1) ret = this->pCanShm->BrakeLightFaultSt_highPos; else funcRet = ENDBIT_ERROR; break;
		case 60: if (length == 1) ret = this->pCanShm->BrakeLightFaultSt_L; else funcRet = ENDBIT_ERROR; break;
		case 61: if (length == 1) ret = this->pCanShm->BrakeLightFaultSt_R; else funcRet = ENDBIT_ERROR; break;
		case 62: if (length == 1) ret = this->pCanShm->BackupLightFaultSt; else funcRet = ENDBIT_ERROR; break;
		case 63: if (length == 3) ret = this->pCanShm->BCM_ExitRemoteOnReason; else funcRet = ENDBIT_ERROR; break;
		case 66: if (length == 2) ret = this->pCanShm->LuggageDoorSt; else funcRet = ENDBIT_ERROR; break;
		case 68: if (length == 1) ret = this->pCanShm->LuggageAutoUnlockFunInd; else funcRet = ENDBIT_ERROR; break;
		case 69: if (length == 1) ret = this->pCanShm->DoorSwitchInsidelightInd; else funcRet = ENDBIT_ERROR; break;
		case 70: if (length == 1) ret = this->pCanShm->DoorSwitchInsidelightSt; else funcRet = ENDBIT_ERROR; break;
		case 71: if (length == 1) ret = this->pCanShm->EngineHoodSt; else funcRet = ENDBIT_ERROR; break;
		case 72: if (length == 1) ret = this->pCanShm->RemoteUnlockSouce; else funcRet = ENDBIT_ERROR; break;
		case 73: if (length == 1) ret = this->pCanShm->UnlockEntryFunctionInd; else funcRet = ENDBIT_ERROR; break;
		case 74: if (length == 1) ret = this->pCanShm->NearCarUnlockFunInd; else funcRet = ENDBIT_ERROR; break;
		case 75: if (length == 2) ret = this->pCanShm->BCM_LuggageDoorCtrCmd; else funcRet = ENDBIT_ERROR; break;
		case 77: if (length == 1) ret = this->pCanShm->InsideLightSt; else funcRet = ENDBIT_ERROR; break;
		case 78: if (length == 4) ret = this->pCanShm->DoorLockSource; else funcRet = ENDBIT_ERROR; break;
		case 82: if (length == 4) ret = this->pCanShm->DoorUnlockSource; else funcRet = ENDBIT_ERROR; break;
		case 86: if (length == 1) ret = this->pCanShm->LeaveCarLockFunInd; else funcRet = ENDBIT_ERROR; break;
		case 87: if (length == 1) ret = this->pCanShm->PButtonPressTip; else funcRet = ENDBIT_ERROR; break;
		case 88: if (length == 1) ret = this->pCanShm->FLWindowFaultSt; else funcRet = ENDBIT_ERROR; break;
		case 89: if (length == 1) ret = this->pCanShm->FRWindowFaultSt; else funcRet = ENDBIT_ERROR; break;
		case 90: if (length == 1) ret = this->pCanShm->RLWindowFaultSt; else funcRet = ENDBIT_ERROR; break;
		case 91: if (length == 1) ret = this->pCanShm->RRWindowFaultSt; else funcRet = ENDBIT_ERROR; break;
		case 92: if (length == 1) ret = this->pCanShm->BCMSystemMode; else funcRet = ENDBIT_ERROR; break;
		case 95: if (length == 1) ret = this->pCanShm->WindowsCtrlByPEInd; else funcRet = ENDBIT_ERROR; break;
		case 96: if (length == 2) ret = this->pCanShm->SysSt_PEPS; else funcRet = ENDBIT_ERROR; break;
		case 98: if (length == 2) ret = this->pCanShm->NotFindCIDAlert_PEPS; else funcRet = ENDBIT_ERROR; break;
		case 100: if (length == 2) ret = this->pCanShm->FindCIDAlert_PEPS; else funcRet = ENDBIT_ERROR; break;
		case 102: if (length == 1) ret = this->pCanShm->LockDoorNotCloseAlert_PEPS; else funcRet = ENDBIT_ERROR; break;
		case 103: if (length == 1) ret = this->pCanShm->ReverseLightSt; else funcRet = ENDBIT_ERROR; break;
		case 110: if (length == 2) ret = this->pCanShm->WinOpenClsReqByRKEKey; else funcRet = ENDBIT_ERROR; break;
		case 121: if (length == 3) ret = this->pCanShm->IGONReason; else funcRet = ENDBIT_ERROR; break;
		case 124: if (length == 4) ret = this->pCanShm->PowerMode; else funcRet = ENDBIT_ERROR; break;
		case 128: if (length == 1) ret = this->pCanShm->ShiftingAllow; else funcRet = ENDBIT_ERROR; break;
		case 129: if (length == 1) ret = this->pCanShm->WiperFaultSt; else funcRet = ENDBIT_ERROR; break;
		case 130: if (length == 1) ret = this->pCanShm->RMKeyBatterySt; else funcRet = ENDBIT_ERROR; break;
		case 131: if (length == 2) ret = this->pCanShm->RMKeyButtonSt; else funcRet = ENDBIT_ERROR; break;
		case 133: if (length == 2) ret = this->pCanShm->ExternalUnlockAndLockReq; else funcRet = ENDBIT_ERROR; break;
		case 135: if (length == 1) ret = this->pCanShm->SecurityVerificationError_BCM; else funcRet = ENDBIT_ERROR; break;
		case 136: if (length == 1) ret = this->pCanShm->ExternalLockSt; else funcRet = ENDBIT_ERROR; break;
		case 140: if (length == 3) ret = this->pCanShm->AntiTheftSt; else funcRet = ENDBIT_ERROR; break;
		case 143: if (length == 1) ret = this->pCanShm->ACChargingPortUnlockRequest_BCM; else funcRet = ENDBIT_ERROR; break;
		case 156: if (length == 2) ret = this->pCanShm->WirelessChargeFunctionReq; else funcRet = ENDBIT_ERROR; break;
		case 158: if (length == 2) ret = this->pCanShm->BLE_DoorUnLock; else funcRet = ENDBIT_ERROR; break;
		case 160: if (length == 2) ret = this->pCanShm->BLE_DoorLock; else funcRet = ENDBIT_ERROR; break;
		case 162: if (length == 2) ret = this->pCanShm->ExternalLockUnlockSuccess; else funcRet = ENDBIT_ERROR; break;
		case 184: if (length == 7) ret = this->pCanShm->BCM_PLGHeightReq; else funcRet = ENDBIT_ERROR; break;
		case 216: if (length == 8) ret = this->pCanShm->EntityID0; else funcRet = ENDBIT_ERROR; break;
		case 224: if (length == 8) ret = this->pCanShm->EntityID1; else funcRet = ENDBIT_ERROR; break;
		case 232: if (length == 8) ret = this->pCanShm->EntityID2; else funcRet = ENDBIT_ERROR; break;
		case 240: if (length == 8) ret = this->pCanShm->EntityID3; else funcRet = ENDBIT_ERROR; break;
		case 248: if (length == 8) ret = this->pCanShm->EntityID4; else funcRet = ENDBIT_ERROR; break;
		case 256: if (length == 8) ret = this->pCanShm->EntityID5; else funcRet = ENDBIT_ERROR; break;
		case 264: if (length == 8) ret = this->pCanShm->EntityID6; else funcRet = ENDBIT_ERROR; break;
		case 272: if (length == 8) ret = this->pCanShm->EntityID7; else funcRet = ENDBIT_ERROR; break;
		case 280: if (length == 8) ret = this->pCanShm->EntityID8; else funcRet = ENDBIT_ERROR; break;
		case 288: if (length == 8) ret = this->pCanShm->EntityID9; else funcRet = ENDBIT_ERROR; break;
		case 296: if (length == 1) ret = this->pCanShm->SeatVentFaultSt_RL; else funcRet = ENDBIT_ERROR; break;
		case 297: if (length == 1) ret = this->pCanShm->SeatVentFaultSt_RR; else funcRet = ENDBIT_ERROR; break;
		case 300: if (length == 1) ret = this->pCanShm->HighpressureTankPortUnlockReq; else funcRet = ENDBIT_ERROR; break;
		case 301: if (length == 2) ret = this->pCanShm->BCM_HighpressureTankPortTipInfo; else funcRet = ENDBIT_ERROR; break;
		case 338: if (length == 1) ret = this->pCanShm->HornHonkEnaSt; else funcRet = ENDBIT_ERROR; break;
		case 339: if (length == 1) ret = this->pCanShm->LuggageDoorUnlockEnableSt; else funcRet = ENDBIT_ERROR; break;
		case 340: if (length == 1) ret = this->pCanShm->ChildSafeLockSt_L_Door; else funcRet = ENDBIT_ERROR; break;
		case 341: if (length == 1) ret = this->pCanShm->ChildSafeLockSt_R_Door; else funcRet = ENDBIT_ERROR; break;
		case 342: if (length == 1) ret = this->pCanShm->ChildSafeLockFunSt_L_Win; else funcRet = ENDBIT_ERROR; break;
		case 343: if (length == 1) ret = this->pCanShm->ChildSafeLockFunSt_R_Win; else funcRet = ENDBIT_ERROR; break;
		case 344: if (length == 8) ret = this->pCanShm->EntityID10; else funcRet = ENDBIT_ERROR; break;
		case 352: if (length == 8) ret = this->pCanShm->EntityID11; else funcRet = ENDBIT_ERROR; break;
		case 360: if (length == 8) ret = this->pCanShm->EntityID12; else funcRet = ENDBIT_ERROR; break;
		case 368: if (length == 8) ret = this->pCanShm->EntityID13; else funcRet = ENDBIT_ERROR; break;
		case 376: if (length == 8) ret = this->pCanShm->EntityID14; else funcRet = ENDBIT_ERROR; break;
		case 384: if (length == 8) ret = this->pCanShm->EntityID15; else funcRet = ENDBIT_ERROR; break;
		case 392: if (length == 8) ret = this->pCanShm->SteeringWheelNTCTemperature; else funcRet = ENDBIT_ERROR; break;
		case 400: if (length == 4) ret = this->pCanShm->RKEKeyLocation1; else funcRet = ENDBIT_ERROR; break;
		case 404: if (length == 4) ret = this->pCanShm->RKEKeyLocation2; else funcRet = ENDBIT_ERROR; break;
		case 408: if (length == 4) ret = this->pCanShm->Lock; else funcRet = ENDBIT_ERROR; break;
		case 412: if (length == 4) ret = this->pCanShm->Unlock; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case BCM_Diag_Req: { 
		switch(startBit)
		{
		case 504: if (length == 8) ret = this->pCanShm->BCM_Phy_Req_Data; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case BCM_Diag_Resp: { 
		switch(startBit)
		{
		case 504: if (length == 8) ret = this->pCanShm->BCM_Phy_Resp_Data; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case BCM_test_IDS: { 
		switch(startBit)
		{
		case 0: if (length == 64) ret = this->pCanShm->IDS_Req_IVI; else funcRet = ENDBIT_ERROR; break;
		case 64: if (length == 64) ret = this->pCanShm->IDS_Rsp_BCM; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case BLE_1: { 
		switch(startBit)
		{
		case 32: if (length == 8) ret = this->pCanShm->BLEAntRSSI_FL; else funcRet = ENDBIT_ERROR; break;
		case 40: if (length == 8) ret = this->pCanShm->BLEAntRSSI_FR; else funcRet = ENDBIT_ERROR; break;
		case 48: if (length == 8) ret = this->pCanShm->BLEAntRSSI_Tail; else funcRet = ENDBIT_ERROR; break;
		case 64: if (length == 4) ret = this->pCanShm->BluetoothKeyLocation; else funcRet = ENDBIT_ERROR; break;
		case 68: if (length == 3) ret = this->pCanShm->BluetoothDoorLockCmd; else funcRet = ENDBIT_ERROR; break;
		case 72: if (length == 3) ret = this->pCanShm->BluetoothLuggageCmd; else funcRet = ENDBIT_ERROR; break;
		case 75: if (length == 3) ret = this->pCanShm->BluetoothWindowCmd; else funcRet = ENDBIT_ERROR; break;
		case 80: if (length == 3) ret = this->pCanShm->BluetoothFindCarModeCmd; else funcRet = ENDBIT_ERROR; break;
		case 88: if (length == 8) ret = this->pCanShm->BluetoothKeyID1; else funcRet = ENDBIT_ERROR; break;
		case 96: if (length == 8) ret = this->pCanShm->BluetoothKeyID2; else funcRet = ENDBIT_ERROR; break;
		case 104: if (length == 8) ret = this->pCanShm->BluetoothKeyID3; else funcRet = ENDBIT_ERROR; break;
		case 112: if (length == 8) ret = this->pCanShm->BluetoothKeyID4; else funcRet = ENDBIT_ERROR; break;
		case 120: if (length == 8) ret = this->pCanShm->BluetoothKeyID5; else funcRet = ENDBIT_ERROR; break;
		case 128: if (length == 8) ret = this->pCanShm->BluetoothKeyID6; else funcRet = ENDBIT_ERROR; break;
		case 136: if (length == 8) ret = this->pCanShm->BluetoothKeyID7; else funcRet = ENDBIT_ERROR; break;
		case 144: if (length == 8) ret = this->pCanShm->BluetoothKeyID8; else funcRet = ENDBIT_ERROR; break;
		case 152: if (length == 8) ret = this->pCanShm->BluetoothKeyID9; else funcRet = ENDBIT_ERROR; break;
		case 160: if (length == 8) ret = this->pCanShm->BluetoothKeyID10; else funcRet = ENDBIT_ERROR; break;
		case 168: if (length == 8) ret = this->pCanShm->BluetoothKeyID11; else funcRet = ENDBIT_ERROR; break;
		case 176: if (length == 8) ret = this->pCanShm->BluetoothKeyID12; else funcRet = ENDBIT_ERROR; break;
		case 184: if (length == 8) ret = this->pCanShm->BluetoothKeyID13; else funcRet = ENDBIT_ERROR; break;
		case 192: if (length == 8) ret = this->pCanShm->BluetoothKeyID14; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case BLE_Diag_Req: { 
		switch(startBit)
		{
		case 504: if (length == 8) ret = this->pCanShm->BLE_Phy_Req_Data; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case BLE_Diag_Resp: { 
		switch(startBit)
		{
		case 504: if (length == 8) ret = this->pCanShm->BLE_Phy_Resp_Data; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case BMS_1: { 
		switch(startBit)
		{
		case 0: if (length == 8) ret = this->pCanShm->Checksum_BMS_1; else funcRet = ENDBIT_ERROR; break;
		case 8: if (length == 4) ret = this->pCanShm->LiveCounter_BMS_1; else funcRet = ENDBIT_ERROR; break;
		case 16: if (length == 10) ret = this->pCanShm->BMS_BatteryPackVoltage; else funcRet = ENDBIT_ERROR; break;
		case 26: if (length == 1) ret = this->pCanShm->BatteryCorrectTip; else funcRet = ENDBIT_ERROR; break;
		case 27: if (length == 1) ret = this->pCanShm->BMS_highVoltagePowerDownTip; else funcRet = ENDBIT_ERROR; break;
		case 32: if (length == 15) ret = this->pCanShm->BMS_BatteryPackCurrent; else funcRet = ENDBIT_ERROR; break;
		case 49: if (length == 2) ret = this->pCanShm->BMS_ChargeStatus; else funcRet = ENDBIT_ERROR; break;
		case 52: if (length == 4) ret = this->pCanShm->BMS_BatteryPackStatus; else funcRet = ENDBIT_ERROR; break;
		case 56: if (length == 1) ret = this->pCanShm->BMS_HeatingRequest; else funcRet = ENDBIT_ERROR; break;
		case 62: if (length == 1) ret = this->pCanShm->BMS_MainPlusContactorCoilState; else funcRet = ENDBIT_ERROR; break;
		case 64: if (length == 1) ret = this->pCanShm->BMS_PrechargeContactorCoilState; else funcRet = ENDBIT_ERROR; break;
		case 68: if (length == 2) ret = this->pCanShm->BMS_MainPlusContactorCoilFault; else funcRet = ENDBIT_ERROR; break;
		case 70: if (length == 2) ret = this->pCanShm->BMS_MainMinusContactorCoilFault; else funcRet = ENDBIT_ERROR; break;
		case 72: if (length == 2) ret = this->pCanShm->BMS_PrechargeContactorCoilFault; else funcRet = ENDBIT_ERROR; break;
		case 74: if (length == 2) ret = this->pCanShm->BMS_ChargePlusContactorCoilFault; else funcRet = ENDBIT_ERROR; break;
		case 76: if (length == 2) ret = this->pCanShm->BMS_ChgMinusContactorCoilFault; else funcRet = ENDBIT_ERROR; break;
		case 82: if (length == 2) ret = this->pCanShm->BMS_MainPlusContactorFault; else funcRet = ENDBIT_ERROR; break;
		case 84: if (length == 2) ret = this->pCanShm->BMS_MainMinusContactorFault; else funcRet = ENDBIT_ERROR; break;
		case 86: if (length == 2) ret = this->pCanShm->BMS_ChargePlusContactorFault; else funcRet = ENDBIT_ERROR; break;
		case 88: if (length == 2) ret = this->pCanShm->BMS_ChargeMinusContactorFault; else funcRet = ENDBIT_ERROR; break;
		case 96: if (length == 13) ret = this->pCanShm->BMS_BatChgPowerAvailable_Con; else funcRet = ENDBIT_ERROR; break;
		case 112: if (length == 13) ret = this->pCanShm->BMS_BatDischgPowerAvailable_Con; else funcRet = ENDBIT_ERROR; break;
		case 128: if (length == 13) ret = this->pCanShm->BMS_BatChgPowerAvailable_Ins; else funcRet = ENDBIT_ERROR; break;
		case 144: if (length == 13) ret = this->pCanShm->BMS_BatDischgPowerAvailable_Ins; else funcRet = ENDBIT_ERROR; break;
		case 160: if (length == 15) ret = this->pCanShm->BMS_BatChgCurAvailable_Ins; else funcRet = ENDBIT_ERROR; break;
		case 176: if (length == 15) ret = this->pCanShm->BMS_BatDisChgCurAvailable_Ins; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case BMS_2: { 
		switch(startBit)
		{
		case 0: if (length == 8) ret = this->pCanShm->Checksum_BMS_2; else funcRet = ENDBIT_ERROR; break;
		case 8: if (length == 4) ret = this->pCanShm->LiveCounter_BMS_2; else funcRet = ENDBIT_ERROR; break;
		case 56: if (length == 8) ret = this->pCanShm->BMS_SWVersionByte1; else funcRet = ENDBIT_ERROR; break;
		case 64: if (length == 8) ret = this->pCanShm->BMS_SWVersionByte2; else funcRet = ENDBIT_ERROR; break;
		case 72: if (length == 8) ret = this->pCanShm->BMS_SWVersionByte3; else funcRet = ENDBIT_ERROR; break;
		case 80: if (length == 8) ret = this->pCanShm->BMS_SWVersionByte4; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case BMS_3: { 
		switch(startBit)
		{
		case 0: if (length == 8) ret = this->pCanShm->Checksum_BMS_3; else funcRet = ENDBIT_ERROR; break;
		case 8: if (length == 4) ret = this->pCanShm->LiveCounter_BMS_3; else funcRet = ENDBIT_ERROR; break;
		case 16: if (length == 8) ret = this->pCanShm->BatteryMAXTemperatureLocation; else funcRet = ENDBIT_ERROR; break;
		case 24: if (length == 8) ret = this->pCanShm->BatteryMAXTemperature; else funcRet = ENDBIT_ERROR; break;
		case 32: if (length == 8) ret = this->pCanShm->BatteryMINTemperatureLocation; else funcRet = ENDBIT_ERROR; break;
		case 40: if (length == 8) ret = this->pCanShm->BatteryMINTemperature; else funcRet = ENDBIT_ERROR; break;
		case 48: if (length == 8) ret = this->pCanShm->BatteryInletWaterTemperature; else funcRet = ENDBIT_ERROR; break;
		case 56: if (length == 8) ret = this->pCanShm->BatteryOutletWaterTemperature; else funcRet = ENDBIT_ERROR; break;
		case 64: if (length == 8) ret = this->pCanShm->BMS_BatteryPackTemperature; else funcRet = ENDBIT_ERROR; break;
		case 72: if (length == 8) ret = this->pCanShm->BatteryTemperatureProbeCounts; else funcRet = ENDBIT_ERROR; break;
		case 80: if (length == 8) ret = this->pCanShm->BatteryMAXCellVoltageLocation; else funcRet = ENDBIT_ERROR; break;
		case 88: if (length == 16) ret = this->pCanShm->BatteryMAXCellVoltage; else funcRet = ENDBIT_ERROR; break;
		case 104: if (length == 8) ret = this->pCanShm->BatteryMINCellVoltageLocation; else funcRet = ENDBIT_ERROR; break;
		case 112: if (length == 16) ret = this->pCanShm->BatteryMINCellVoltage; else funcRet = ENDBIT_ERROR; break;
		case 128: if (length == 16) ret = this->pCanShm->BatteryAvgCellVoltage; else funcRet = ENDBIT_ERROR; break;
		case 144: if (length == 10) ret = this->pCanShm->BMS_ChgStaOutputCur; else funcRet = ENDBIT_ERROR; break;
		case 154: if (length == 10) ret = this->pCanShm->BMS_ChgStaOutputV; else funcRet = ENDBIT_ERROR; break;
		case 164: if (length == 12) ret = this->pCanShm->BMS_InstantPowerConsumption; else funcRet = ENDBIT_ERROR; break;
		case 178: if (length == 2) ret = this->pCanShm->InsulationMonitorWarning; else funcRet = ENDBIT_ERROR; break;
		case 180: if (length == 2) ret = this->pCanShm->BMS_ChgStaParameterConfigSt; else funcRet = ENDBIT_ERROR; break;
		case 182: if (length == 2) ret = this->pCanShm->BMS_ChargeStationStatus; else funcRet = ENDBIT_ERROR; break;
		case 184: if (length == 10) ret = this->pCanShm->BMS_RemaingChargeTime; else funcRet = ENDBIT_ERROR; break;
		case 194: if (length == 2) ret = this->pCanShm->BMS_ChargeStationHandShakeSt; else funcRet = ENDBIT_ERROR; break;
		case 200: if (length == 8) ret = this->pCanShm->BMS_BatteryPackSOH; else funcRet = ENDBIT_ERROR; break;
		case 208: if (length == 10) ret = this->pCanShm->BMS_BatteryPackSOC; else funcRet = ENDBIT_ERROR; break;
		case 218: if (length == 10) ret = this->pCanShm->BMS_RemainingEnergyRatio; else funcRet = ENDBIT_ERROR; break;
		case 229: if (length == 10) ret = this->pCanShm->BMS_BatteryPackSOC_Display; else funcRet = ENDBIT_ERROR; break;
		case 240: if (length == 5) ret = this->pCanShm->BMS_RemaingHeatTime; else funcRet = ENDBIT_ERROR; break;
		case 248: if (length == 8) ret = this->pCanShm->BMS_BatteryChargedEnergy; else funcRet = ENDBIT_ERROR; break;
		case 256: if (length == 8) ret = this->pCanShm->BMS_BatteryDischargedEnergy; else funcRet = ENDBIT_ERROR; break;
		case 264: if (length == 4) ret = this->pCanShm->BMS_WorkingMode; else funcRet = ENDBIT_ERROR; break;
		case 348: if (length == 1) ret = this->pCanShm->BMS_CellPara_04; else funcRet = ENDBIT_ERROR; break;
		case 349: if (length == 1) ret = this->pCanShm->BMS_CellPara_05; else funcRet = ENDBIT_ERROR; break;
		case 350: if (length == 2) ret = this->pCanShm->BMS_CellPara_06; else funcRet = ENDBIT_ERROR; break;
		case 352: if (length == 8) ret = this->pCanShm->BMS_CellPara_07; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case BMS_4: { 
		switch(startBit)
		{
		case 0: if (length == 8) ret = this->pCanShm->Checksum_BMS_4; else funcRet = ENDBIT_ERROR; break;
		case 8: if (length == 4) ret = this->pCanShm->LiveCounter_BMS_4; else funcRet = ENDBIT_ERROR; break;
		case 61: if (length == 1) ret = this->pCanShm->CellBalanceFlg; else funcRet = ENDBIT_ERROR; break;
		case 71: if (length == 1) ret = this->pCanShm->BMS_InitialSOCJumpFlag; else funcRet = ENDBIT_ERROR; break;
		case 79: if (length == 1) ret = this->pCanShm->BMS_ChargeCorrectSOCFlag; else funcRet = ENDBIT_ERROR; break;
		case 80: if (length == 10) ret = this->pCanShm->BMS_CellPara_01; else funcRet = ENDBIT_ERROR; break;
		case 90: if (length == 10) ret = this->pCanShm->BMS_CellPara_02; else funcRet = ENDBIT_ERROR; break;
		case 100: if (length == 10) ret = this->pCanShm->BMS_CellPara_03; else funcRet = ENDBIT_ERROR; break;
		case 110: if (length == 2) ret = this->pCanShm->BMS_CellPara_08; else funcRet = ENDBIT_ERROR; break;
		case 112: if (length == 16) ret = this->pCanShm->InsulationResistor; else funcRet = ENDBIT_ERROR; break;
		case 128: if (length == 8) ret = this->pCanShm->BMS_CellPara_09; else funcRet = ENDBIT_ERROR; break;
		case 136: if (length == 10) ret = this->pCanShm->BMS_CellPara_10; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case BMS_CellTemp: { 
		switch(startBit)
		{
		case 0: if (length == 8) ret = this->pCanShm->BatteryCellTempValue_01; else funcRet = ENDBIT_ERROR; break;
		case 8: if (length == 8) ret = this->pCanShm->BatteryCellTempValue_02; else funcRet = ENDBIT_ERROR; break;
		case 16: if (length == 8) ret = this->pCanShm->BatteryCellTempValue_03; else funcRet = ENDBIT_ERROR; break;
		case 24: if (length == 8) ret = this->pCanShm->BatteryCellTempValue_04; else funcRet = ENDBIT_ERROR; break;
		case 32: if (length == 8) ret = this->pCanShm->BatteryCellTempValue_05; else funcRet = ENDBIT_ERROR; break;
		case 40: if (length == 8) ret = this->pCanShm->BatteryCellTempValue_06; else funcRet = ENDBIT_ERROR; break;
		case 48: if (length == 8) ret = this->pCanShm->BatteryCellTempValue_07; else funcRet = ENDBIT_ERROR; break;
		case 56: if (length == 8) ret = this->pCanShm->BatteryCellTempValue_08; else funcRet = ENDBIT_ERROR; break;
		case 64: if (length == 8) ret = this->pCanShm->BatteryCellTempValue_09; else funcRet = ENDBIT_ERROR; break;
		case 72: if (length == 8) ret = this->pCanShm->BatteryCellTempValue_10; else funcRet = ENDBIT_ERROR; break;
		case 80: if (length == 8) ret = this->pCanShm->BatteryCellTempValue_11; else funcRet = ENDBIT_ERROR; break;
		case 88: if (length == 8) ret = this->pCanShm->BatteryCellTempValue_12; else funcRet = ENDBIT_ERROR; break;
		case 96: if (length == 8) ret = this->pCanShm->BatteryCellTempValue_13; else funcRet = ENDBIT_ERROR; break;
		case 104: if (length == 8) ret = this->pCanShm->BatteryCellTempValue_14; else funcRet = ENDBIT_ERROR; break;
		case 112: if (length == 8) ret = this->pCanShm->BatteryCellTempValue_15; else funcRet = ENDBIT_ERROR; break;
		case 120: if (length == 8) ret = this->pCanShm->BatteryCellTempValue_16; else funcRet = ENDBIT_ERROR; break;
		case 128: if (length == 8) ret = this->pCanShm->BatteryCellTempValue_17; else funcRet = ENDBIT_ERROR; break;
		case 136: if (length == 8) ret = this->pCanShm->BatteryCellTempValue_18; else funcRet = ENDBIT_ERROR; break;
		case 144: if (length == 8) ret = this->pCanShm->BatteryCellTempValue_19; else funcRet = ENDBIT_ERROR; break;
		case 152: if (length == 8) ret = this->pCanShm->BatteryCellTempValue_20; else funcRet = ENDBIT_ERROR; break;
		case 160: if (length == 8) ret = this->pCanShm->BatteryCellTempValue_21; else funcRet = ENDBIT_ERROR; break;
		case 168: if (length == 8) ret = this->pCanShm->BatteryCellTempValue_22; else funcRet = ENDBIT_ERROR; break;
		case 176: if (length == 8) ret = this->pCanShm->BatteryCellTempValue_23; else funcRet = ENDBIT_ERROR; break;
		case 184: if (length == 8) ret = this->pCanShm->BatteryCellTempValue_24; else funcRet = ENDBIT_ERROR; break;
		case 192: if (length == 8) ret = this->pCanShm->BatteryCellTempValue_25; else funcRet = ENDBIT_ERROR; break;
		case 200: if (length == 8) ret = this->pCanShm->BatteryCellTempValue_26; else funcRet = ENDBIT_ERROR; break;
		case 208: if (length == 8) ret = this->pCanShm->BatteryCellTempValue_27; else funcRet = ENDBIT_ERROR; break;
		case 216: if (length == 8) ret = this->pCanShm->BatteryCellTempValue_28; else funcRet = ENDBIT_ERROR; break;
		case 224: if (length == 8) ret = this->pCanShm->BatteryCellTempValue_29; else funcRet = ENDBIT_ERROR; break;
		case 232: if (length == 8) ret = this->pCanShm->BatteryCellTempValue_30; else funcRet = ENDBIT_ERROR; break;
		case 240: if (length == 8) ret = this->pCanShm->BatteryCellTempValue_31; else funcRet = ENDBIT_ERROR; break;
		case 248: if (length == 8) ret = this->pCanShm->BatteryCellTempValue_32; else funcRet = ENDBIT_ERROR; break;
		case 256: if (length == 8) ret = this->pCanShm->BatteryCellTempValue_33; else funcRet = ENDBIT_ERROR; break;
		case 264: if (length == 8) ret = this->pCanShm->BatteryCellTempValue_34; else funcRet = ENDBIT_ERROR; break;
		case 272: if (length == 8) ret = this->pCanShm->BatteryCellTempValue_35; else funcRet = ENDBIT_ERROR; break;
		case 280: if (length == 8) ret = this->pCanShm->BatteryCellTempValue_36; else funcRet = ENDBIT_ERROR; break;
		case 288: if (length == 8) ret = this->pCanShm->BatteryCellTempValue_37; else funcRet = ENDBIT_ERROR; break;
		case 296: if (length == 8) ret = this->pCanShm->BatteryCellTempValue_38; else funcRet = ENDBIT_ERROR; break;
		case 304: if (length == 8) ret = this->pCanShm->BatteryCellTempValue_39; else funcRet = ENDBIT_ERROR; break;
		case 312: if (length == 8) ret = this->pCanShm->BatteryCellTempValue_40; else funcRet = ENDBIT_ERROR; break;
		case 320: if (length == 8) ret = this->pCanShm->BatteryCellTempValue_41; else funcRet = ENDBIT_ERROR; break;
		case 328: if (length == 8) ret = this->pCanShm->BatteryCellTempValue_42; else funcRet = ENDBIT_ERROR; break;
		case 336: if (length == 8) ret = this->pCanShm->BatteryCellTempValue_43; else funcRet = ENDBIT_ERROR; break;
		case 344: if (length == 8) ret = this->pCanShm->BatteryCellTempValue_44; else funcRet = ENDBIT_ERROR; break;
		case 352: if (length == 8) ret = this->pCanShm->BatteryCellTempValue_45; else funcRet = ENDBIT_ERROR; break;
		case 360: if (length == 8) ret = this->pCanShm->BatteryCellTempValue_46; else funcRet = ENDBIT_ERROR; break;
		case 368: if (length == 8) ret = this->pCanShm->BatteryCellTempValue_47; else funcRet = ENDBIT_ERROR; break;
		case 376: if (length == 8) ret = this->pCanShm->BatteryCellTempValue_48; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case BMS_CellVoltage1: { 
		switch(startBit)
		{
		case 8: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_01; else funcRet = ENDBIT_ERROR; break;
		case 22: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_02; else funcRet = ENDBIT_ERROR; break;
		case 36: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_03; else funcRet = ENDBIT_ERROR; break;
		case 50: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_04; else funcRet = ENDBIT_ERROR; break;
		case 72: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_05; else funcRet = ENDBIT_ERROR; break;
		case 86: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_06; else funcRet = ENDBIT_ERROR; break;
		case 100: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_07; else funcRet = ENDBIT_ERROR; break;
		case 114: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_08; else funcRet = ENDBIT_ERROR; break;
		case 136: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_09; else funcRet = ENDBIT_ERROR; break;
		case 150: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_10; else funcRet = ENDBIT_ERROR; break;
		case 164: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_11; else funcRet = ENDBIT_ERROR; break;
		case 178: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_12; else funcRet = ENDBIT_ERROR; break;
		case 200: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_13; else funcRet = ENDBIT_ERROR; break;
		case 214: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_14; else funcRet = ENDBIT_ERROR; break;
		case 228: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_15; else funcRet = ENDBIT_ERROR; break;
		case 242: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_16; else funcRet = ENDBIT_ERROR; break;
		case 264: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_17; else funcRet = ENDBIT_ERROR; break;
		case 278: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_18; else funcRet = ENDBIT_ERROR; break;
		case 292: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_19; else funcRet = ENDBIT_ERROR; break;
		case 306: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_20; else funcRet = ENDBIT_ERROR; break;
		case 328: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_21; else funcRet = ENDBIT_ERROR; break;
		case 342: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_22; else funcRet = ENDBIT_ERROR; break;
		case 356: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_23; else funcRet = ENDBIT_ERROR; break;
		case 370: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_24; else funcRet = ENDBIT_ERROR; break;
		case 392: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_25; else funcRet = ENDBIT_ERROR; break;
		case 406: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_26; else funcRet = ENDBIT_ERROR; break;
		case 420: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_27; else funcRet = ENDBIT_ERROR; break;
		case 434: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_28; else funcRet = ENDBIT_ERROR; break;
		case 456: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_29; else funcRet = ENDBIT_ERROR; break;
		case 470: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_30; else funcRet = ENDBIT_ERROR; break;
		case 484: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_31; else funcRet = ENDBIT_ERROR; break;
		case 498: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_32; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case BMS_CellVoltage2: { 
		switch(startBit)
		{
		case 8: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_33; else funcRet = ENDBIT_ERROR; break;
		case 22: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_34; else funcRet = ENDBIT_ERROR; break;
		case 36: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_35; else funcRet = ENDBIT_ERROR; break;
		case 50: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_36; else funcRet = ENDBIT_ERROR; break;
		case 72: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_37; else funcRet = ENDBIT_ERROR; break;
		case 86: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_38; else funcRet = ENDBIT_ERROR; break;
		case 100: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_39; else funcRet = ENDBIT_ERROR; break;
		case 114: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_40; else funcRet = ENDBIT_ERROR; break;
		case 136: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_41; else funcRet = ENDBIT_ERROR; break;
		case 150: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_42; else funcRet = ENDBIT_ERROR; break;
		case 164: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_43; else funcRet = ENDBIT_ERROR; break;
		case 178: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_44; else funcRet = ENDBIT_ERROR; break;
		case 200: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_45; else funcRet = ENDBIT_ERROR; break;
		case 214: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_46; else funcRet = ENDBIT_ERROR; break;
		case 228: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_47; else funcRet = ENDBIT_ERROR; break;
		case 242: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_48; else funcRet = ENDBIT_ERROR; break;
		case 264: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_49; else funcRet = ENDBIT_ERROR; break;
		case 278: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_50; else funcRet = ENDBIT_ERROR; break;
		case 292: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_51; else funcRet = ENDBIT_ERROR; break;
		case 306: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_52; else funcRet = ENDBIT_ERROR; break;
		case 328: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_53; else funcRet = ENDBIT_ERROR; break;
		case 342: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_54; else funcRet = ENDBIT_ERROR; break;
		case 356: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_55; else funcRet = ENDBIT_ERROR; break;
		case 370: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_56; else funcRet = ENDBIT_ERROR; break;
		case 392: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_57; else funcRet = ENDBIT_ERROR; break;
		case 406: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_58; else funcRet = ENDBIT_ERROR; break;
		case 420: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_59; else funcRet = ENDBIT_ERROR; break;
		case 434: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_60; else funcRet = ENDBIT_ERROR; break;
		case 456: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_61; else funcRet = ENDBIT_ERROR; break;
		case 470: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_62; else funcRet = ENDBIT_ERROR; break;
		case 484: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_63; else funcRet = ENDBIT_ERROR; break;
		case 498: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_64; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case BMS_CellVoltage3: { 
		switch(startBit)
		{
		case 8: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_65; else funcRet = ENDBIT_ERROR; break;
		case 22: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_66; else funcRet = ENDBIT_ERROR; break;
		case 36: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_67; else funcRet = ENDBIT_ERROR; break;
		case 50: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_68; else funcRet = ENDBIT_ERROR; break;
		case 72: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_69; else funcRet = ENDBIT_ERROR; break;
		case 86: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_70; else funcRet = ENDBIT_ERROR; break;
		case 100: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_71; else funcRet = ENDBIT_ERROR; break;
		case 114: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_72; else funcRet = ENDBIT_ERROR; break;
		case 136: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_73; else funcRet = ENDBIT_ERROR; break;
		case 150: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_74; else funcRet = ENDBIT_ERROR; break;
		case 164: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_75; else funcRet = ENDBIT_ERROR; break;
		case 178: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_76; else funcRet = ENDBIT_ERROR; break;
		case 200: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_77; else funcRet = ENDBIT_ERROR; break;
		case 214: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_78; else funcRet = ENDBIT_ERROR; break;
		case 228: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_79; else funcRet = ENDBIT_ERROR; break;
		case 242: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_80; else funcRet = ENDBIT_ERROR; break;
		case 264: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_81; else funcRet = ENDBIT_ERROR; break;
		case 278: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_82; else funcRet = ENDBIT_ERROR; break;
		case 292: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_83; else funcRet = ENDBIT_ERROR; break;
		case 306: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_84; else funcRet = ENDBIT_ERROR; break;
		case 328: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_85; else funcRet = ENDBIT_ERROR; break;
		case 342: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_86; else funcRet = ENDBIT_ERROR; break;
		case 356: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_87; else funcRet = ENDBIT_ERROR; break;
		case 370: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_88; else funcRet = ENDBIT_ERROR; break;
		case 392: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_89; else funcRet = ENDBIT_ERROR; break;
		case 406: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_90; else funcRet = ENDBIT_ERROR; break;
		case 420: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_91; else funcRet = ENDBIT_ERROR; break;
		case 434: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_92; else funcRet = ENDBIT_ERROR; break;
		case 456: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_93; else funcRet = ENDBIT_ERROR; break;
		case 470: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_94; else funcRet = ENDBIT_ERROR; break;
		case 484: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_95; else funcRet = ENDBIT_ERROR; break;
		case 498: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_96; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case BMS_CellVoltage4: { 
		switch(startBit)
		{
		case 8: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_97; else funcRet = ENDBIT_ERROR; break;
		case 22: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_98; else funcRet = ENDBIT_ERROR; break;
		case 36: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_99; else funcRet = ENDBIT_ERROR; break;
		case 50: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_100; else funcRet = ENDBIT_ERROR; break;
		case 72: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_101; else funcRet = ENDBIT_ERROR; break;
		case 86: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_102; else funcRet = ENDBIT_ERROR; break;
		case 100: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_103; else funcRet = ENDBIT_ERROR; break;
		case 114: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_104; else funcRet = ENDBIT_ERROR; break;
		case 136: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_105; else funcRet = ENDBIT_ERROR; break;
		case 150: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_106; else funcRet = ENDBIT_ERROR; break;
		case 164: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_107; else funcRet = ENDBIT_ERROR; break;
		case 178: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_108; else funcRet = ENDBIT_ERROR; break;
		case 200: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_109; else funcRet = ENDBIT_ERROR; break;
		case 214: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_110; else funcRet = ENDBIT_ERROR; break;
		case 228: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_111; else funcRet = ENDBIT_ERROR; break;
		case 242: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_112; else funcRet = ENDBIT_ERROR; break;
		case 264: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_113; else funcRet = ENDBIT_ERROR; break;
		case 278: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_114; else funcRet = ENDBIT_ERROR; break;
		case 292: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_115; else funcRet = ENDBIT_ERROR; break;
		case 306: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_116; else funcRet = ENDBIT_ERROR; break;
		case 328: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_117; else funcRet = ENDBIT_ERROR; break;
		case 342: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_118; else funcRet = ENDBIT_ERROR; break;
		case 356: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_119; else funcRet = ENDBIT_ERROR; break;
		case 370: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_120; else funcRet = ENDBIT_ERROR; break;
		case 392: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_121; else funcRet = ENDBIT_ERROR; break;
		case 406: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_122; else funcRet = ENDBIT_ERROR; break;
		case 420: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_123; else funcRet = ENDBIT_ERROR; break;
		case 434: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_124; else funcRet = ENDBIT_ERROR; break;
		case 456: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_125; else funcRet = ENDBIT_ERROR; break;
		case 470: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_126; else funcRet = ENDBIT_ERROR; break;
		case 484: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_127; else funcRet = ENDBIT_ERROR; break;
		case 498: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_128; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case BMS_CellVoltage5: { 
		switch(startBit)
		{
		case 8: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_129; else funcRet = ENDBIT_ERROR; break;
		case 22: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_130; else funcRet = ENDBIT_ERROR; break;
		case 36: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_131; else funcRet = ENDBIT_ERROR; break;
		case 50: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_132; else funcRet = ENDBIT_ERROR; break;
		case 72: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_133; else funcRet = ENDBIT_ERROR; break;
		case 86: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_134; else funcRet = ENDBIT_ERROR; break;
		case 100: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_135; else funcRet = ENDBIT_ERROR; break;
		case 114: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_136; else funcRet = ENDBIT_ERROR; break;
		case 136: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_137; else funcRet = ENDBIT_ERROR; break;
		case 150: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_138; else funcRet = ENDBIT_ERROR; break;
		case 164: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_139; else funcRet = ENDBIT_ERROR; break;
		case 178: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_140; else funcRet = ENDBIT_ERROR; break;
		case 200: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_141; else funcRet = ENDBIT_ERROR; break;
		case 214: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_142; else funcRet = ENDBIT_ERROR; break;
		case 228: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_143; else funcRet = ENDBIT_ERROR; break;
		case 242: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_144; else funcRet = ENDBIT_ERROR; break;
		case 264: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_145; else funcRet = ENDBIT_ERROR; break;
		case 278: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_146; else funcRet = ENDBIT_ERROR; break;
		case 292: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_147; else funcRet = ENDBIT_ERROR; break;
		case 306: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_148; else funcRet = ENDBIT_ERROR; break;
		case 328: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_149; else funcRet = ENDBIT_ERROR; break;
		case 342: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_150; else funcRet = ENDBIT_ERROR; break;
		case 356: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_151; else funcRet = ENDBIT_ERROR; break;
		case 370: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_152; else funcRet = ENDBIT_ERROR; break;
		case 392: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_153; else funcRet = ENDBIT_ERROR; break;
		case 406: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_154; else funcRet = ENDBIT_ERROR; break;
		case 420: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_155; else funcRet = ENDBIT_ERROR; break;
		case 434: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_156; else funcRet = ENDBIT_ERROR; break;
		case 456: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_157; else funcRet = ENDBIT_ERROR; break;
		case 470: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_158; else funcRet = ENDBIT_ERROR; break;
		case 484: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_159; else funcRet = ENDBIT_ERROR; break;
		case 498: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_160; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case BMS_CellVoltage6: { 
		switch(startBit)
		{
		case 8: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_161; else funcRet = ENDBIT_ERROR; break;
		case 22: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_162; else funcRet = ENDBIT_ERROR; break;
		case 36: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_163; else funcRet = ENDBIT_ERROR; break;
		case 50: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_164; else funcRet = ENDBIT_ERROR; break;
		case 72: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_165; else funcRet = ENDBIT_ERROR; break;
		case 86: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_166; else funcRet = ENDBIT_ERROR; break;
		case 100: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_167; else funcRet = ENDBIT_ERROR; break;
		case 114: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_168; else funcRet = ENDBIT_ERROR; break;
		case 136: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_169; else funcRet = ENDBIT_ERROR; break;
		case 150: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_170; else funcRet = ENDBIT_ERROR; break;
		case 164: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_171; else funcRet = ENDBIT_ERROR; break;
		case 178: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_172; else funcRet = ENDBIT_ERROR; break;
		case 200: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_173; else funcRet = ENDBIT_ERROR; break;
		case 214: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_174; else funcRet = ENDBIT_ERROR; break;
		case 228: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_175; else funcRet = ENDBIT_ERROR; break;
		case 242: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_176; else funcRet = ENDBIT_ERROR; break;
		case 264: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_177; else funcRet = ENDBIT_ERROR; break;
		case 278: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_178; else funcRet = ENDBIT_ERROR; break;
		case 292: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_179; else funcRet = ENDBIT_ERROR; break;
		case 306: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_180; else funcRet = ENDBIT_ERROR; break;
		case 328: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_181; else funcRet = ENDBIT_ERROR; break;
		case 342: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_182; else funcRet = ENDBIT_ERROR; break;
		case 356: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_183; else funcRet = ENDBIT_ERROR; break;
		case 370: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_184; else funcRet = ENDBIT_ERROR; break;
		case 392: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_185; else funcRet = ENDBIT_ERROR; break;
		case 406: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_186; else funcRet = ENDBIT_ERROR; break;
		case 420: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_187; else funcRet = ENDBIT_ERROR; break;
		case 434: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_188; else funcRet = ENDBIT_ERROR; break;
		case 456: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_189; else funcRet = ENDBIT_ERROR; break;
		case 470: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_190; else funcRet = ENDBIT_ERROR; break;
		case 484: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_191; else funcRet = ENDBIT_ERROR; break;
		case 498: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_192; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case BMS_CellVoltage7: { 
		switch(startBit)
		{
		case 8: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_193; else funcRet = ENDBIT_ERROR; break;
		case 22: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_194; else funcRet = ENDBIT_ERROR; break;
		case 36: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_195; else funcRet = ENDBIT_ERROR; break;
		case 50: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_196; else funcRet = ENDBIT_ERROR; break;
		case 72: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_197; else funcRet = ENDBIT_ERROR; break;
		case 86: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_198; else funcRet = ENDBIT_ERROR; break;
		case 100: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_199; else funcRet = ENDBIT_ERROR; break;
		case 114: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_200; else funcRet = ENDBIT_ERROR; break;
		case 136: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_201; else funcRet = ENDBIT_ERROR; break;
		case 150: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_202; else funcRet = ENDBIT_ERROR; break;
		case 164: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_203; else funcRet = ENDBIT_ERROR; break;
		case 178: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_204; else funcRet = ENDBIT_ERROR; break;
		case 200: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_205; else funcRet = ENDBIT_ERROR; break;
		case 214: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_206; else funcRet = ENDBIT_ERROR; break;
		case 228: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_207; else funcRet = ENDBIT_ERROR; break;
		case 242: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_208; else funcRet = ENDBIT_ERROR; break;
		case 264: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_209; else funcRet = ENDBIT_ERROR; break;
		case 278: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_210; else funcRet = ENDBIT_ERROR; break;
		case 292: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_211; else funcRet = ENDBIT_ERROR; break;
		case 306: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_212; else funcRet = ENDBIT_ERROR; break;
		case 328: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_213; else funcRet = ENDBIT_ERROR; break;
		case 342: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_214; else funcRet = ENDBIT_ERROR; break;
		case 356: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_215; else funcRet = ENDBIT_ERROR; break;
		case 370: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_216; else funcRet = ENDBIT_ERROR; break;
		case 392: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_217; else funcRet = ENDBIT_ERROR; break;
		case 406: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_218; else funcRet = ENDBIT_ERROR; break;
		case 420: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_219; else funcRet = ENDBIT_ERROR; break;
		case 434: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_220; else funcRet = ENDBIT_ERROR; break;
		case 456: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_221; else funcRet = ENDBIT_ERROR; break;
		case 470: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_222; else funcRet = ENDBIT_ERROR; break;
		case 484: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_223; else funcRet = ENDBIT_ERROR; break;
		case 498: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_224; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case BMS_CellVoltage8: { 
		switch(startBit)
		{
		case 8: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_225; else funcRet = ENDBIT_ERROR; break;
		case 22: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_226; else funcRet = ENDBIT_ERROR; break;
		case 36: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_227; else funcRet = ENDBIT_ERROR; break;
		case 50: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_228; else funcRet = ENDBIT_ERROR; break;
		case 72: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_229; else funcRet = ENDBIT_ERROR; break;
		case 86: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_230; else funcRet = ENDBIT_ERROR; break;
		case 100: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_231; else funcRet = ENDBIT_ERROR; break;
		case 114: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_232; else funcRet = ENDBIT_ERROR; break;
		case 136: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_233; else funcRet = ENDBIT_ERROR; break;
		case 150: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_234; else funcRet = ENDBIT_ERROR; break;
		case 164: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_235; else funcRet = ENDBIT_ERROR; break;
		case 178: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_236; else funcRet = ENDBIT_ERROR; break;
		case 200: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_237; else funcRet = ENDBIT_ERROR; break;
		case 214: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_238; else funcRet = ENDBIT_ERROR; break;
		case 228: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_239; else funcRet = ENDBIT_ERROR; break;
		case 242: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_240; else funcRet = ENDBIT_ERROR; break;
		case 264: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_241; else funcRet = ENDBIT_ERROR; break;
		case 278: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_242; else funcRet = ENDBIT_ERROR; break;
		case 292: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_243; else funcRet = ENDBIT_ERROR; break;
		case 306: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_244; else funcRet = ENDBIT_ERROR; break;
		case 328: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_245; else funcRet = ENDBIT_ERROR; break;
		case 342: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_246; else funcRet = ENDBIT_ERROR; break;
		case 356: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_247; else funcRet = ENDBIT_ERROR; break;
		case 370: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_248; else funcRet = ENDBIT_ERROR; break;
		case 392: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_249; else funcRet = ENDBIT_ERROR; break;
		case 406: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_250; else funcRet = ENDBIT_ERROR; break;
		case 420: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_251; else funcRet = ENDBIT_ERROR; break;
		case 434: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_252; else funcRet = ENDBIT_ERROR; break;
		case 456: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_253; else funcRet = ENDBIT_ERROR; break;
		case 470: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_254; else funcRet = ENDBIT_ERROR; break;
		case 484: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_255; else funcRet = ENDBIT_ERROR; break;
		case 498: if (length == 14) ret = this->pCanShm->BatteryCellVoltageValue_256; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case BMS_Charging_1: { 
		switch(startBit)
		{
		case 0: if (length == 16) ret = this->pCanShm->BCL_VoltageNeed_BMS; else funcRet = ENDBIT_ERROR; break;
		case 16: if (length == 16) ret = this->pCanShm->BCL_CurrentNeed_BMS; else funcRet = ENDBIT_ERROR; break;
		case 32: if (length == 8) ret = this->pCanShm->BMS_ChargerMode; else funcRet = ENDBIT_ERROR; break;
		case 40: if (length == 2) ret = this->pCanShm->BSM_BatteryVoltageAbnormal; else funcRet = ENDBIT_ERROR; break;
		case 42: if (length == 2) ret = this->pCanShm->BSM_SOCAbnormal; else funcRet = ENDBIT_ERROR; break;
		case 44: if (length == 2) ret = this->pCanShm->BSM_OverCurrentError; else funcRet = ENDBIT_ERROR; break;
		case 46: if (length == 2) ret = this->pCanShm->BSM_OverTempError; else funcRet = ENDBIT_ERROR; break;
		case 48: if (length == 2) ret = this->pCanShm->BSM_BatteryInsulationError; else funcRet = ENDBIT_ERROR; break;
		case 50: if (length == 2) ret = this->pCanShm->BSM_ConnectSt; else funcRet = ENDBIT_ERROR; break;
		case 52: if (length == 2) ret = this->pCanShm->BMS_ChargePermission; else funcRet = ENDBIT_ERROR; break;
		case 64: if (length == 16) ret = this->pCanShm->CCS_OuputVoltage; else funcRet = ENDBIT_ERROR; break;
		case 80: if (length == 16) ret = this->pCanShm->CCS_OuputCurrent; else funcRet = ENDBIT_ERROR; break;
		case 96: if (length == 16) ret = this->pCanShm->CCS_ChargingTime; else funcRet = ENDBIT_ERROR; break;
		case 112: if (length == 2) ret = this->pCanShm->CCS_ChargePermission; else funcRet = ENDBIT_ERROR; break;
		case 120: if (length == 8) ret = this->pCanShm->BST_SuspendReason; else funcRet = ENDBIT_ERROR; break;
		case 128: if (length == 16) ret = this->pCanShm->BST_SuspendReason_Fault; else funcRet = ENDBIT_ERROR; break;
		case 144: if (length == 8) ret = this->pCanShm->BST_SuspendReason_Error; else funcRet = ENDBIT_ERROR; break;
		case 152: if (length == 8) ret = this->pCanShm->CST_SuspendReason; else funcRet = ENDBIT_ERROR; break;
		case 160: if (length == 16) ret = this->pCanShm->CST_SuspendReason_Fault; else funcRet = ENDBIT_ERROR; break;
		case 176: if (length == 8) ret = this->pCanShm->CST_SuspendReason_Error; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case BMS_Config: { 
		switch(startBit)
		{
		case 0: if (length == 16) ret = this->pCanShm->BCP_MaxVoltageAllow_SingleCell; else funcRet = ENDBIT_ERROR; break;
		case 16: if (length == 16) ret = this->pCanShm->BCP_MaxCurrentAllow; else funcRet = ENDBIT_ERROR; break;
		case 32: if (length == 8) ret = this->pCanShm->BCP_MaxTempAllow; else funcRet = ENDBIT_ERROR; break;
		case 40: if (length == 8) ret = this->pCanShm->BRO_BMSReady; else funcRet = ENDBIT_ERROR; break;
		case 48: if (length == 8) ret = this->pCanShm->CRO_ChargeStationReady; else funcRet = ENDBIT_ERROR; break;
		case 56: if (length == 16) ret = this->pCanShm->CML_MaxOutputV_ChargeStation; else funcRet = ENDBIT_ERROR; break;
		case 72: if (length == 16) ret = this->pCanShm->CML_MinOutputV_ChargeStation; else funcRet = ENDBIT_ERROR; break;
		case 88: if (length == 16) ret = this->pCanShm->CML_MaxOutputCur_ChargeStation; else funcRet = ENDBIT_ERROR; break;
		case 104: if (length == 16) ret = this->pCanShm->CML_MinOutputCur_ChargeStation; else funcRet = ENDBIT_ERROR; break;
		case 120: if (length == 24) ret = this->pCanShm->CHM_ProtocolVersion; else funcRet = ENDBIT_ERROR; break;
		case 144: if (length == 16) ret = this->pCanShm->BHM_MaxChargeVoltage; else funcRet = ENDBIT_ERROR; break;
		case 160: if (length == 32) ret = this->pCanShm->CRM_ChargeStationNumber; else funcRet = ENDBIT_ERROR; break;
		case 192: if (length == 24) ret = this->pCanShm->CRM_ChargeStationAreaCode; else funcRet = ENDBIT_ERROR; break;
		case 216: if (length == 8) ret = this->pCanShm->CRM_identification; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case BMS_Diag: { 
		switch(startBit)
		{
		case 0: if (length == 8) ret = this->pCanShm->Checksum_BMS_Diag; else funcRet = ENDBIT_ERROR; break;
		case 8: if (length == 4) ret = this->pCanShm->LiveCounter_BMS_Diag; else funcRet = ENDBIT_ERROR; break;
		case 14: if (length == 1) ret = this->pCanShm->F_TemLow; else funcRet = ENDBIT_ERROR; break;
		case 22: if (length == 1) ret = this->pCanShm->BMS_F_TherRunaway; else funcRet = ENDBIT_ERROR; break;
		case 24: if (length == 2) ret = this->pCanShm->F_CellVolLow; else funcRet = ENDBIT_ERROR; break;
		case 26: if (length == 2) ret = this->pCanShm->F_CellVolHigh; else funcRet = ENDBIT_ERROR; break;
		case 28: if (length == 2) ret = this->pCanShm->F_SOCHigh; else funcRet = ENDBIT_ERROR; break;
		case 30: if (length == 2) ret = this->pCanShm->F_CMCChain; else funcRet = ENDBIT_ERROR; break;
		case 32: if (length == 1) ret = this->pCanShm->F_SOCLowCritical; else funcRet = ENDBIT_ERROR; break;
		case 33: if (length == 1) ret = this->pCanShm->F_IVTSensor; else funcRet = ENDBIT_ERROR; break;
		case 35: if (length == 1) ret = this->pCanShm->F_DCChgCurHigh; else funcRet = ENDBIT_ERROR; break;
		case 36: if (length == 2) ret = this->pCanShm->F_OverCharge; else funcRet = ENDBIT_ERROR; break;
		case 38: if (length == 1) ret = this->pCanShm->F_SOHLow; else funcRet = ENDBIT_ERROR; break;
		case 39: if (length == 1) ret = this->pCanShm->F_DischgCurHigh; else funcRet = ENDBIT_ERROR; break;
		case 40: if (length == 1) ret = this->pCanShm->F_ChgCurHigh; else funcRet = ENDBIT_ERROR; break;
		case 41: if (length == 1) ret = this->pCanShm->F_BalanceCircuit; else funcRet = ENDBIT_ERROR; break;
		case 42: if (length == 1) ret = this->pCanShm->F_CurSensor; else funcRet = ENDBIT_ERROR; break;
		case 43: if (length == 1) ret = this->pCanShm->F_InletTempSensor; else funcRet = ENDBIT_ERROR; break;
		case 44: if (length == 1) ret = this->pCanShm->F_OutletTempSensor; else funcRet = ENDBIT_ERROR; break;
		case 45: if (length == 1) ret = this->pCanShm->F_EEPRead; else funcRet = ENDBIT_ERROR; break;
		case 46: if (length == 1) ret = this->pCanShm->F_LVBattVol; else funcRet = ENDBIT_ERROR; break;
		case 47: if (length == 1) ret = this->pCanShm->F_Airbag; else funcRet = ENDBIT_ERROR; break;
		case 48: if (length == 1) ret = this->pCanShm->F_CellVolSam; else funcRet = ENDBIT_ERROR; break;
		case 49: if (length == 1) ret = this->pCanShm->F_ModTempSam; else funcRet = ENDBIT_ERROR; break;
		case 50: if (length == 1) ret = this->pCanShm->F_ChgPow; else funcRet = ENDBIT_ERROR; break;
		case 51: if (length == 1) ret = this->pCanShm->F_DischgPow; else funcRet = ENDBIT_ERROR; break;
		case 52: if (length == 1) ret = this->pCanShm->F_ACDCCur; else funcRet = ENDBIT_ERROR; break;
		case 53: if (length == 1) ret = this->pCanShm->F_TherRunaway; else funcRet = ENDBIT_ERROR; break;
		case 54: if (length == 1) ret = this->pCanShm->F_CANFail; else funcRet = ENDBIT_ERROR; break;
		case 55: if (length == 1) ret = this->pCanShm->F_DCTimeout; else funcRet = ENDBIT_ERROR; break;
		case 56: if (length == 1) ret = this->pCanShm->F_HCUMsg; else funcRet = ENDBIT_ERROR; break;
		case 120: if (length == 2) ret = this->pCanShm->F_TemHigh; else funcRet = ENDBIT_ERROR; break;
		case 122: if (length == 2) ret = this->pCanShm->F_HVBatSysVolLow; else funcRet = ENDBIT_ERROR; break;
		case 124: if (length == 2) ret = this->pCanShm->F_HVBatSysVolHigh; else funcRet = ENDBIT_ERROR; break;
		case 126: if (length == 2) ret = this->pCanShm->F_CellDevHigh; else funcRet = ENDBIT_ERROR; break;
		case 128: if (length == 2) ret = this->pCanShm->F_SOCJump; else funcRet = ENDBIT_ERROR; break;
		case 130: if (length == 2) ret = this->pCanShm->F_SOCLow; else funcRet = ENDBIT_ERROR; break;
		case 132: if (length == 2) ret = this->pCanShm->F_TempDevHigh; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case BMS_Diag_Req: { 
		switch(startBit)
		{
		case 504: if (length == 8) ret = this->pCanShm->BMS_Phy_Req_Data; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case BMS_Diag_Resp: { 
		switch(startBit)
		{
		case 504: if (length == 8) ret = this->pCanShm->BMS_Phy_Resp_Data; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case BMS_Finish: { 
		switch(startBit)
		{
		case 0: if (length == 16) ret = this->pCanShm->CSD_OutputPower_ChargeStation; else funcRet = ENDBIT_ERROR; break;
		case 16: if (length == 2) ret = this->pCanShm->BEM_00Timeout; else funcRet = ENDBIT_ERROR; break;
		case 18: if (length == 2) ret = this->pCanShm->BEM_AATimeout; else funcRet = ENDBIT_ERROR; break;
		case 20: if (length == 2) ret = this->pCanShm->BEM_CTSCMLTimeout; else funcRet = ENDBIT_ERROR; break;
		case 22: if (length == 2) ret = this->pCanShm->BEM_CROTimeout; else funcRet = ENDBIT_ERROR; break;
		case 24: if (length == 2) ret = this->pCanShm->BEM_CCSTimeout; else funcRet = ENDBIT_ERROR; break;
		case 26: if (length == 2) ret = this->pCanShm->BEM_CSDTimeout; else funcRet = ENDBIT_ERROR; break;
		case 28: if (length == 2) ret = this->pCanShm->CEM_BRMTimeout; else funcRet = ENDBIT_ERROR; break;
		case 30: if (length == 2) ret = this->pCanShm->CEM_BCPTimeout; else funcRet = ENDBIT_ERROR; break;
		case 32: if (length == 2) ret = this->pCanShm->CEM_BROTimeout; else funcRet = ENDBIT_ERROR; break;
		case 34: if (length == 2) ret = this->pCanShm->CEM_BCSTimeout; else funcRet = ENDBIT_ERROR; break;
		case 36: if (length == 2) ret = this->pCanShm->CEM_BCLTimeout; else funcRet = ENDBIT_ERROR; break;
		case 38: if (length == 2) ret = this->pCanShm->CEM_BSTTimeout; else funcRet = ENDBIT_ERROR; break;
		case 40: if (length == 2) ret = this->pCanShm->CEM_BSDTimeout; else funcRet = ENDBIT_ERROR; break;
		case 42: if (length == 2) ret = this->pCanShm->BEM_CSTTimeout; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case CGW_1: { 
		switch(startBit)
		{
		case 0: if (length == 8) ret = this->pCanShm->Checksum_CGW_1; else funcRet = ENDBIT_ERROR; break;
		case 8: if (length == 4) ret = this->pCanShm->LiveCounter_CGW_1; else funcRet = ENDBIT_ERROR; break;
		case 17: if (length == 1) ret = this->pCanShm->CGW_WindowHeatReq_Rear; else funcRet = ENDBIT_ERROR; break;
		case 18: if (length == 1) ret = this->pCanShm->CGW_CamFOV_HeatReq; else funcRet = ENDBIT_ERROR; break;
		case 19: if (length == 1) ret = this->pCanShm->CGW_LowBeamCmd; else funcRet = ENDBIT_ERROR; break;
		case 20: if (length == 1) ret = this->pCanShm->CGW_KeyLocateReq; else funcRet = ENDBIT_ERROR; break;
		case 21: if (length == 1) ret = this->pCanShm->CGW_DayRunningLightCmd; else funcRet = ENDBIT_ERROR; break;
		case 22: if (length == 1) ret = this->pCanShm->CGW_LogoLightCmd; else funcRet = ENDBIT_ERROR; break;
		case 23: if (length == 1) ret = this->pCanShm->CGW_FogBeamCmd; else funcRet = ENDBIT_ERROR; break;
		case 24: if (length == 3) ret = this->pCanShm->CGW_LightLevelAdj; else funcRet = ENDBIT_ERROR; break;
		case 27: if (length == 2) ret = this->pCanShm->CGW_LuggageDoorCtrCmd; else funcRet = ENDBIT_ERROR; break;
		case 29: if (length == 1) ret = this->pCanShm->CGW_WindowHeatReq_Front; else funcRet = ENDBIT_ERROR; break;
		case 30: if (length == 2) ret = this->pCanShm->CGW_SteeringWheelHeatReq; else funcRet = ENDBIT_ERROR; break;
		case 32: if (length == 2) ret = this->pCanShm->CGW_AllDoorLockReq; else funcRet = ENDBIT_ERROR; break;
		case 34: if (length == 3) ret = this->pCanShm->CGW_WiperSwitchCmd_Front; else funcRet = ENDBIT_ERROR; break;
		case 37: if (length == 1) ret = this->pCanShm->CGW_WashSwitchCmd_Front; else funcRet = ENDBIT_ERROR; break;
		case 38: if (length == 2) ret = this->pCanShm->CGW_HornHonkEnaReq; else funcRet = ENDBIT_ERROR; break;
		case 40: if (length == 3) ret = this->pCanShm->CGW_RemoteFindCarCmd; else funcRet = ENDBIT_ERROR; break;
		case 43: if (length == 2) ret = this->pCanShm->CGW_TurnLiLongOnOffReq; else funcRet = ENDBIT_ERROR; break;
		case 45: if (length == 3) ret = this->pCanShm->CGW_TurningLightFrequency_Ctrl; else funcRet = ENDBIT_ERROR; break;
		case 48: if (length == 7) ret = this->pCanShm->CGW_Req_FLWindow; else funcRet = ENDBIT_ERROR; break;
		case 56: if (length == 7) ret = this->pCanShm->CGW_Req_FRWindow; else funcRet = ENDBIT_ERROR; break;
		case 64: if (length == 7) ret = this->pCanShm->CGW_Req_RLWindow; else funcRet = ENDBIT_ERROR; break;
		case 72: if (length == 7) ret = this->pCanShm->CGW_Req_RRWindow; else funcRet = ENDBIT_ERROR; break;
		case 80: if (length == 2) ret = this->pCanShm->CGW_FLDoorLockReq; else funcRet = ENDBIT_ERROR; break;
		case 82: if (length == 2) ret = this->pCanShm->CGW_FRDoorLockReq; else funcRet = ENDBIT_ERROR; break;
		case 84: if (length == 2) ret = this->pCanShm->CGW_RLDoorLockReq; else funcRet = ENDBIT_ERROR; break;
		case 86: if (length == 2) ret = this->pCanShm->CGW_RRDoorLockReq; else funcRet = ENDBIT_ERROR; break;
		case 88: if (length == 1) ret = this->pCanShm->CGW_FLDoorLockElecReleaseReq; else funcRet = ENDBIT_ERROR; break;
		case 89: if (length == 1) ret = this->pCanShm->CGW_FRDoorLockElecReleaseReq; else funcRet = ENDBIT_ERROR; break;
		case 90: if (length == 1) ret = this->pCanShm->CGW_RLDoorLockElecReleaseReq; else funcRet = ENDBIT_ERROR; break;
		case 91: if (length == 1) ret = this->pCanShm->CGW_RRDoorLockElecReleaseReq; else funcRet = ENDBIT_ERROR; break;
		case 97: if (length == 1) ret = this->pCanShm->CGW_FrontPositionLightCmd; else funcRet = ENDBIT_ERROR; break;
		case 98: if (length == 1) ret = this->pCanShm->CGW_RearPositionLightCmd; else funcRet = ENDBIT_ERROR; break;
		case 100: if (length == 2) ret = this->pCanShm->CGW_ChildSafeLockFunSet_L_Win; else funcRet = ENDBIT_ERROR; break;
		case 102: if (length == 2) ret = this->pCanShm->CGW_ChildSafeLockFunSet_R_Win; else funcRet = ENDBIT_ERROR; break;
		case 104: if (length == 2) ret = this->pCanShm->CGW_DoorswitchinsidelightSet; else funcRet = ENDBIT_ERROR; break;
		case 107: if (length == 2) ret = this->pCanShm->CGW_HornSoundgReq; else funcRet = ENDBIT_ERROR; break;
		case 109: if (length == 2) ret = this->pCanShm->CGW_HighBeamCmd; else funcRet = ENDBIT_ERROR; break;
		case 112: if (length == 7) ret = this->pCanShm->CGW_HornHonkDutyCyc; else funcRet = ENDBIT_ERROR; break;
		case 121: if (length == 3) ret = this->pCanShm->CGW_SeatHeatLevel_RL_Set; else funcRet = ENDBIT_ERROR; break;
		case 124: if (length == 3) ret = this->pCanShm->CGW_SeatHeatLevel_RR_Set; else funcRet = ENDBIT_ERROR; break;
		case 128: if (length == 8) ret = this->pCanShm->CGW_BackLightBrightnessCmd; else funcRet = ENDBIT_ERROR; break;
		case 136: if (length == 1) ret = this->pCanShm->RemoteMode; else funcRet = ENDBIT_ERROR; break;
		case 137: if (length == 1) ret = this->pCanShm->CGW_VehicleBackLightCmd; else funcRet = ENDBIT_ERROR; break;
		case 138: if (length == 3) ret = this->pCanShm->CGW_SeatHeatLevel_Driver_Set; else funcRet = ENDBIT_ERROR; break;
		case 141: if (length == 3) ret = this->pCanShm->CGW_SeatHeatLevel_Passenger_Set; else funcRet = ENDBIT_ERROR; break;
		case 144: if (length == 3) ret = this->pCanShm->CGW_SeatVentLevel_Driver_Set; else funcRet = ENDBIT_ERROR; break;
		case 147: if (length == 3) ret = this->pCanShm->CGW_SeatVentLevel_Passenger_Set; else funcRet = ENDBIT_ERROR; break;
		case 150: if (length == 1) ret = this->pCanShm->CGW_PSCUSeatStopMoveReq; else funcRet = ENDBIT_ERROR; break;
		case 152: if (length == 8) ret = this->pCanShm->CGW_HornHonkCycle; else funcRet = ENDBIT_ERROR; break;
		case 160: if (length == 7) ret = this->pCanShm->CGW_DSeatReclineMotorReq; else funcRet = ENDBIT_ERROR; break;
		case 168: if (length == 8) ret = this->pCanShm->CGW_HornHonkTime; else funcRet = ENDBIT_ERROR; break;
		case 176: if (length == 7) ret = this->pCanShm->CGW_DSeatCushionMotorReq; else funcRet = ENDBIT_ERROR; break;
		case 184: if (length == 7) ret = this->pCanShm->CGW_DSeatLengthMotorReq; else funcRet = ENDBIT_ERROR; break;
		case 192: if (length == 7) ret = this->pCanShm->CGW_DSeatHeightMotorReq; else funcRet = ENDBIT_ERROR; break;
		case 200: if (length == 7) ret = this->pCanShm->CGW_PSeatReclineMotorReq; else funcRet = ENDBIT_ERROR; break;
		case 208: if (length == 7) ret = this->pCanShm->CGW_PSeatLegrestMotorReq; else funcRet = ENDBIT_ERROR; break;
		case 216: if (length == 7) ret = this->pCanShm->CGW_PSeatLengthMotorReq; else funcRet = ENDBIT_ERROR; break;
		case 224: if (length == 7) ret = this->pCanShm->CGW_PSeatHeightMotorReq; else funcRet = ENDBIT_ERROR; break;
		case 232: if (length == 3) ret = this->pCanShm->CGW_SeatVentLevel_RL_Set; else funcRet = ENDBIT_ERROR; break;
		case 235: if (length == 3) ret = this->pCanShm->CGW_SeatVentLevel_RR_Set; else funcRet = ENDBIT_ERROR; break;
		case 240: if (length == 2) ret = this->pCanShm->CGW_ChildSafeLockCmd_L_Door; else funcRet = ENDBIT_ERROR; break;
		case 242: if (length == 2) ret = this->pCanShm->CGW_ChildSafeLockCmd_R_Door; else funcRet = ENDBIT_ERROR; break;
		case 244: if (length == 1) ret = this->pCanShm->CGW_DSCUSeatStopMoveReq; else funcRet = ENDBIT_ERROR; break;
		case 248: if (length == 3) ret = this->pCanShm->CGW_DSCUPositionCmd; else funcRet = ENDBIT_ERROR; break;
		case 251: if (length == 3) ret = this->pCanShm->CGW_PSCUPositionCmd; else funcRet = ENDBIT_ERROR; break;
		case 256: if (length == 8) ret = this->pCanShm->CGW_TurningLightTime_Ctrl; else funcRet = ENDBIT_ERROR; break;
		case 264: if (length == 3) ret = this->pCanShm->CGW_EffectivePlayReq; else funcRet = ENDBIT_ERROR; break;
		case 267: if (length == 2) ret = this->pCanShm->CGW_EasyInOutFunSet_DSCU; else funcRet = ENDBIT_ERROR; break;
		case 269: if (length == 2) ret = this->pCanShm->CGW_EasyInOutFunSet_PSCU; else funcRet = ENDBIT_ERROR; break;
		case 272: if (length == 7) ret = this->pCanShm->CGW_PLGHeightReq; else funcRet = ENDBIT_ERROR; break;
		case 280: if (length == 7) ret = this->pCanShm->CGW_PLG_MemoryPositionASet; else funcRet = ENDBIT_ERROR; break;
		case 288: if (length == 2) ret = this->pCanShm->CGW_LeaveCarLockFunSet; else funcRet = ENDBIT_ERROR; break;
		case 290: if (length == 2) ret = this->pCanShm->CGW_NearCarUnlockFunSet; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case CGW_2: { 
		switch(startBit)
		{
		case 0: if (length == 8) ret = this->pCanShm->Checksum_CGW_2; else funcRet = ENDBIT_ERROR; break;
		case 8: if (length == 4) ret = this->pCanShm->LiveCounter_CGW_2; else funcRet = ENDBIT_ERROR; break;
		case 16: if (length == 1) ret = this->pCanShm->CGW_PositionLightSt; else funcRet = ENDBIT_ERROR; break;
		case 18: if (length == 1) ret = this->pCanShm->CGW_OutsideLightFaultRemind; else funcRet = ENDBIT_ERROR; break;
		case 20: if (length == 3) ret = this->pCanShm->CGW_HighBeamIndicatorSt; else funcRet = ENDBIT_ERROR; break;
		case 23: if (length == 1) ret = this->pCanShm->CGW_HighBeamAutoSt; else funcRet = ENDBIT_ERROR; break;
		case 24: if (length == 3) ret = this->pCanShm->CGW_ExteriorLightInd; else funcRet = ENDBIT_ERROR; break;
		case 27: if (length == 1) ret = this->pCanShm->CGW_CamFOV_HeatSt; else funcRet = ENDBIT_ERROR; break;
		case 31: if (length == 2) ret = this->pCanShm->CGW_WiperRepairPositionInd; else funcRet = ENDBIT_ERROR; break;
		case 33: if (length == 1) ret = this->pCanShm->CGW_RearMirrorFoldFunctionInd; else funcRet = ENDBIT_ERROR; break;
		case 34: if (length == 1) ret = this->pCanShm->CGW_LamplanguageSt; else funcRet = ENDBIT_ERROR; break;
		case 35: if (length == 1) ret = this->pCanShm->CGW_OutsideRearMirrorHeatSt; else funcRet = ENDBIT_ERROR; break;
		case 39: if (length == 1) ret = this->pCanShm->CGW_RLSFlautSt; else funcRet = ENDBIT_ERROR; break;
		case 41: if (length == 1) ret = this->pCanShm->CGW_CarLockWindowsCloseFunInd; else funcRet = ENDBIT_ERROR; break;
		case 42: if (length == 1) ret = this->pCanShm->CGW_FogLight_RearFunctionInd; else funcRet = ENDBIT_ERROR; break;
		case 43: if (length == 1) ret = this->pCanShm->CGW_LogoLightFunctionInd; else funcRet = ENDBIT_ERROR; break;
		case 44: if (length == 2) ret = this->pCanShm->CGW_AllWin_AutoCloseResultFb; else funcRet = ENDBIT_ERROR; break;
		case 46: if (length == 1) ret = this->pCanShm->CGW_WelcomelightFunctionInd; else funcRet = ENDBIT_ERROR; break;
		case 47: if (length == 1) ret = this->pCanShm->CGW_ACAutoSelfDryInd; else funcRet = ENDBIT_ERROR; break;
		case 48: if (length == 3) ret = this->pCanShm->CGW_MirrorFoldSt_FL; else funcRet = ENDBIT_ERROR; break;
		case 51: if (length == 3) ret = this->pCanShm->CGW_MirrorFoldSt_FR; else funcRet = ENDBIT_ERROR; break;
		case 58: if (length == 3) ret = this->pCanShm->CGW_MirrorFoldSt_ALL; else funcRet = ENDBIT_ERROR; break;
		case 61: if (length == 2) ret = this->pCanShm->CGW_CenterLockSwitchCtrlResp; else funcRet = ENDBIT_ERROR; break;
		case 63: if (length == 1) ret = this->pCanShm->CGW_SteeringWheelHeatSt; else funcRet = ENDBIT_ERROR; break;
		case 64: if (length == 7) ret = this->pCanShm->CurrentPosition_SSM_LIN; else funcRet = ENDBIT_ERROR; break;
		case 72: if (length == 8) ret = this->pCanShm->Brightness_IR_Driver_LIN; else funcRet = ENDBIT_ERROR; break;
		case 80: if (length == 8) ret = this->pCanShm->Brightness_IR_Passenger_LIN; else funcRet = ENDBIT_ERROR; break;
		case 88: if (length == 10) ret = this->pCanShm->Brightness_FW_LIN; else funcRet = ENDBIT_ERROR; break;
		case 98: if (length == 4) ret = this->pCanShm->RainIntensity_LIN; else funcRet = ENDBIT_ERROR; break;
		case 110: if (length == 1) ret = this->pCanShm->CGW_LumbarSupportHardButAjTip_D; else funcRet = ENDBIT_ERROR; break;
		case 111: if (length == 1) ret = this->pCanShm->CGW_LumbarSupportHardButAjTip_P; else funcRet = ENDBIT_ERROR; break;
		case 112: if (length == 8) ret = this->pCanShm->SetSpeed_CGW_EWP1_LIN; else funcRet = ENDBIT_ERROR; break;
		case 122: if (length == 2) ret = this->pCanShm->CGW_LeaveCarPosCtrlResult_D; else funcRet = ENDBIT_ERROR; break;
		case 124: if (length == 2) ret = this->pCanShm->CGW_LeaveCarPosCtrlResult_P; else funcRet = ENDBIT_ERROR; break;
		case 126: if (length == 1) ret = this->pCanShm->CGW_RearWindowHeatingStatus; else funcRet = ENDBIT_ERROR; break;
		case 127: if (length == 1) ret = this->pCanShm->CGW_FrontWindowHeatingStatus; else funcRet = ENDBIT_ERROR; break;
		case 128: if (length == 7) ret = this->pCanShm->CGW_BackLightBrightnessInd; else funcRet = ENDBIT_ERROR; break;
		case 135: if (length == 9) ret = this->pCanShm->Temperature_LIN; else funcRet = ENDBIT_ERROR; break;
		case 144: if (length == 1) ret = this->pCanShm->CGW_LeaveCarPosTrigConditionSt; else funcRet = ENDBIT_ERROR; break;
		case 145: if (length == 1) ret = this->pCanShm->CGW_MirrorIntPivotOutFunInd_L; else funcRet = ENDBIT_ERROR; break;
		case 146: if (length == 1) ret = this->pCanShm->CGW_DriverPosTrigConditionSt; else funcRet = ENDBIT_ERROR; break;
		case 147: if (length == 2) ret = this->pCanShm->CGW_DriverPosCtrlResult_D; else funcRet = ENDBIT_ERROR; break;
		case 149: if (length == 2) ret = this->pCanShm->CGW_DriverPosCtrlResult_P; else funcRet = ENDBIT_ERROR; break;
		case 151: if (length == 1) ret = this->pCanShm->CGW_MirrorIntPivotOutFunInd_R; else funcRet = ENDBIT_ERROR; break;
		case 160: if (length == 2) ret = this->pCanShm->CGW_LockLightSiginalInd; else funcRet = ENDBIT_ERROR; break;
		case 162: if (length == 2) ret = this->pCanShm->CGW_UnLockLightSiginalInd; else funcRet = ENDBIT_ERROR; break;
		case 164: if (length == 1) ret = this->pCanShm->CGW_ChargeAVASInd; else funcRet = ENDBIT_ERROR; break;
		case 165: if (length == 1) ret = this->pCanShm->MotionSt_SSM_LIN; else funcRet = ENDBIT_ERROR; break;
		case 168: if (length == 4) ret = this->pCanShm->SensorMsgCounter_LIN; else funcRet = ENDBIT_ERROR; break;
		case 172: if (length == 1) ret = this->pCanShm->LightSignalReady_LIN; else funcRet = ENDBIT_ERROR; break;
		case 173: if (length == 3) ret = this->pCanShm->WiperSpeed_LIN; else funcRet = ENDBIT_ERROR; break;
		case 176: if (length == 1) ret = this->pCanShm->Splash_LIN; else funcRet = ENDBIT_ERROR; break;
		case 177: if (length == 1) ret = this->pCanShm->Light_On_LIN; else funcRet = ENDBIT_ERROR; break;
		case 178: if (length == 1) ret = this->pCanShm->Light_On_Invers_LIN; else funcRet = ENDBIT_ERROR; break;
		case 179: if (length == 1) ret = this->pCanShm->Twilight_On_LIN; else funcRet = ENDBIT_ERROR; break;
		case 180: if (length == 1) ret = this->pCanShm->Twilight_On_Invers_LIN; else funcRet = ENDBIT_ERROR; break;
		case 181: if (length == 1) ret = this->pCanShm->RS_Error_LIN; else funcRet = ENDBIT_ERROR; break;
		case 182: if (length == 1) ret = this->pCanShm->LS_Error_LIN; else funcRet = ENDBIT_ERROR; break;
		case 183: if (length == 1) ret = this->pCanShm->LIN_Error_LIN; else funcRet = ENDBIT_ERROR; break;
		case 184: if (length == 2) ret = this->pCanShm->Calibrationstatus_LIN; else funcRet = ENDBIT_ERROR; break;
		case 186: if (length == 2) ret = this->pCanShm->CGW_FLSeatComf_Resp; else funcRet = ENDBIT_ERROR; break;
		case 188: if (length == 2) ret = this->pCanShm->CGW_FRSeatComf_Resp; else funcRet = ENDBIT_ERROR; break;
		case 190: if (length == 2) ret = this->pCanShm->CGW_CarMode; else funcRet = ENDBIT_ERROR; break;
		case 192: if (length == 8) ret = this->pCanShm->Brightness_IR_Left_LIN; else funcRet = ENDBIT_ERROR; break;
		case 200: if (length == 3) ret = this->pCanShm->CGW_SeatHeatSt_Driver; else funcRet = ENDBIT_ERROR; break;
		case 203: if (length == 3) ret = this->pCanShm->CGW_SeatHeatSt_Passenger; else funcRet = ENDBIT_ERROR; break;
		case 206: if (length == 2) ret = this->pCanShm->Status_SSM_LIN; else funcRet = ENDBIT_ERROR; break;
		case 208: if (length == 3) ret = this->pCanShm->CGW_SeatVentSt_Driver; else funcRet = ENDBIT_ERROR; break;
		case 211: if (length == 3) ret = this->pCanShm->CGW_SeatVentSt_Passenger; else funcRet = ENDBIT_ERROR; break;
		case 214: if (length == 2) ret = this->pCanShm->ORM_R_PosMemoryCompleted_LIN; else funcRet = ENDBIT_ERROR; break;
		case 216: if (length == 8) ret = this->pCanShm->Brightness_IR_Right_LIN; else funcRet = ENDBIT_ERROR; break;
		case 224: if (length == 8) ret = this->pCanShm->CGW_D_L_HorizontalPos_Fb; else funcRet = ENDBIT_ERROR; break;
		case 232: if (length == 8) ret = this->pCanShm->CGW_D_L_VerticalPos_Fb; else funcRet = ENDBIT_ERROR; break;
		case 240: if (length == 8) ret = this->pCanShm->CGW_D_R_HorizontalPos_Fb; else funcRet = ENDBIT_ERROR; break;
		case 248: if (length == 8) ret = this->pCanShm->CGW_D_R_VerticalPos_Fb; else funcRet = ENDBIT_ERROR; break;
		case 256: if (length == 8) ret = this->pCanShm->CGW_P_L_HorizontalPos_Fb; else funcRet = ENDBIT_ERROR; break;
		case 264: if (length == 8) ret = this->pCanShm->CGW_P_L_VerticalPos_Fb; else funcRet = ENDBIT_ERROR; break;
		case 272: if (length == 8) ret = this->pCanShm->CGW_P_R_HorizontalPos_Fb; else funcRet = ENDBIT_ERROR; break;
		case 280: if (length == 8) ret = this->pCanShm->CGW_P_R_VerticalPos_Fb; else funcRet = ENDBIT_ERROR; break;
		case 288: if (length == 3) ret = this->pCanShm->CGW_D_BlowMode_Fb; else funcRet = ENDBIT_ERROR; break;
		case 291: if (length == 3) ret = this->pCanShm->CGW_P_BlowMode_Fb; else funcRet = ENDBIT_ERROR; break;
		case 294: if (length == 1) ret = this->pCanShm->CGW_D_L_OutletOpenCloseSt; else funcRet = ENDBIT_ERROR; break;
		case 295: if (length == 1) ret = this->pCanShm->CGW_D_R_OutletOpenCloseSt; else funcRet = ENDBIT_ERROR; break;
		case 296: if (length == 1) ret = this->pCanShm->CGW_P_L_OutletOpenCloseSt; else funcRet = ENDBIT_ERROR; break;
		case 297: if (length == 1) ret = this->pCanShm->CGW_P_R_OutletOpenCloseSt; else funcRet = ENDBIT_ERROR; break;
		case 298: if (length == 2) ret = this->pCanShm->ORM_R_PosWriteCompleted_LIN; else funcRet = ENDBIT_ERROR; break;
		case 300: if (length == 2) ret = this->pCanShm->ORM_L_PosWriteCompleted_LIN; else funcRet = ENDBIT_ERROR; break;
		case 302: if (length == 2) ret = this->pCanShm->ORM_L_PosMemoryCompleted_LIN; else funcRet = ENDBIT_ERROR; break;
		case 304: if (length == 8) ret = this->pCanShm->ORM_L_HorizontalPosData_LIN; else funcRet = ENDBIT_ERROR; break;
		case 312: if (length == 8) ret = this->pCanShm->ORM_L_VerticalPositionData_LIN; else funcRet = ENDBIT_ERROR; break;
		case 320: if (length == 8) ret = this->pCanShm->ORM_R_HorizontalPosData_LIN; else funcRet = ENDBIT_ERROR; break;
		case 328: if (length == 8) ret = this->pCanShm->ORM_R_VerticalPositionData_LIN; else funcRet = ENDBIT_ERROR; break;
		case 336: if (length == 8) ret = this->pCanShm->RespDATA1_ECV1_LIN; else funcRet = ENDBIT_ERROR; break;
		case 344: if (length == 8) ret = this->pCanShm->RespDATA1_ECV2_LIN; else funcRet = ENDBIT_ERROR; break;
		case 352: if (length == 8) ret = this->pCanShm->Humid_LIN; else funcRet = ENDBIT_ERROR; break;
		case 360: if (length == 11) ret = this->pCanShm->DewPointTemperature_LIN; else funcRet = ENDBIT_ERROR; break;
		case 372: if (length == 2) ret = this->pCanShm->HOD_HandOffDetected_LIN; else funcRet = ENDBIT_ERROR; break;
		case 374: if (length == 1) ret = this->pCanShm->HOD_HODSystemError_LIN; else funcRet = ENDBIT_ERROR; break;
		case 375: if (length == 1) ret = this->pCanShm->HOD_HODError_LIN; else funcRet = ENDBIT_ERROR; break;
		case 376: if (length == 1) ret = this->pCanShm->HOD_CommunicationError_LIN; else funcRet = ENDBIT_ERROR; break;
		case 377: if (length == 1) ret = this->pCanShm->HOD_UnderVoltageError_LIN; else funcRet = ENDBIT_ERROR; break;
		case 378: if (length == 1) ret = this->pCanShm->HOD_OverVoltageError_LIN; else funcRet = ENDBIT_ERROR; break;
		case 379: if (length == 1) ret = this->pCanShm->HOD_MessageContentError_LIN; else funcRet = ENDBIT_ERROR; break;
		case 380: if (length == 1) ret = this->pCanShm->HOD_HODError2_LIN; else funcRet = ENDBIT_ERROR; break;
		case 391: if (length == 10) ret = this->pCanShm->Brightness_UP_LIN; else funcRet = ENDBIT_ERROR; break;
		case 401: if (length == 1) ret = this->pCanShm->SystemSt_SSM_LIN; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case CGW_3: { 
		switch(startBit)
		{
		case 0: if (length == 8) ret = this->pCanShm->Checksum_CGW_3; else funcRet = ENDBIT_ERROR; break;
		case 8: if (length == 4) ret = this->pCanShm->LiveCounter_CGW_3; else funcRet = ENDBIT_ERROR; break;
		case 184: if (length == 4) ret = this->pCanShm->CGW_RemoteStartFailureReason; else funcRet = ENDBIT_ERROR; break;
		case 188: if (length == 4) ret = this->pCanShm->CGW_ExitRemoteModeReason; else funcRet = ENDBIT_ERROR; break;
		case 194: if (length == 2) ret = this->pCanShm->CGW_RC_PetModeSet; else funcRet = ENDBIT_ERROR; break;
		case 196: if (length == 2) ret = this->pCanShm->CGW_RCF_IGON; else funcRet = ENDBIT_ERROR; break;
		case 198: if (length == 2) ret = this->pCanShm->CGW_RCF_IGOFF; else funcRet = ENDBIT_ERROR; break;
		case 200: if (length == 7) ret = this->pCanShm->CGW_RS_ChargeLimitSet; else funcRet = ENDBIT_ERROR; break;
		case 208: if (length == 2) ret = this->pCanShm->CGW_RemoteIGOffFailureReason; else funcRet = ENDBIT_ERROR; break;
		case 214: if (length == 2) ret = this->pCanShm->CGW_RC_AllDoorLockReq; else funcRet = ENDBIT_ERROR; break;
		case 216: if (length == 2) ret = this->pCanShm->CGW_RC_LuggageDoorLock; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case CGW_4: { 
		switch(startBit)
		{
		case 0: if (length == 64) ret = this->pCanShm->CGW_VIN1; else funcRet = ENDBIT_ERROR; break;
		case 64: if (length == 64) ret = this->pCanShm->CGW_VIN2; else funcRet = ENDBIT_ERROR; break;
		case 128: if (length == 8) ret = this->pCanShm->CGW_VIN3; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case CGW_5: { 
		switch(startBit)
		{
		case 0: if (length == 8) ret = this->pCanShm->Checksum_CGW_5; else funcRet = ENDBIT_ERROR; break;
		case 8: if (length == 4) ret = this->pCanShm->LiveCounter_CGW_5; else funcRet = ENDBIT_ERROR; break;
		case 16: if (length == 3) ret = this->pCanShm->CGW_Rhythmiclight_PWM1; else funcRet = ENDBIT_ERROR; break;
		case 19: if (length == 3) ret = this->pCanShm->CGW_Rhythmiclight_PWM2; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case CGW_Diag_Req: { 
		switch(startBit)
		{
		case 504: if (length == 8) ret = this->pCanShm->CGW_Phy_Req_Data; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case CGW_Diag_Resp: { 
		switch(startBit)
		{
		case 504: if (length == 8) ret = this->pCanShm->CGW_Phy_Resp_Data; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case Charger_1: { 
		switch(startBit)
		{
		case 0: if (length == 8) ret = this->pCanShm->Checksum_Charger_1; else funcRet = ENDBIT_ERROR; break;
		case 8: if (length == 4) ret = this->pCanShm->LiveCounter_Charger_1; else funcRet = ENDBIT_ERROR; break;
		case 16: if (length == 10) ret = this->pCanShm->Charger_DCVOLTAGE; else funcRet = ENDBIT_ERROR; break;
		case 26: if (length == 3) ret = this->pCanShm->Charger_Status; else funcRet = ENDBIT_ERROR; break;
		case 30: if (length == 2) ret = this->pCanShm->Charger_CPStatus; else funcRet = ENDBIT_ERROR; break;
		case 32: if (length == 10) ret = this->pCanShm->Charger_DCCURRENT; else funcRet = ENDBIT_ERROR; break;
		case 42: if (length == 1) ret = this->pCanShm->ACChargingPortLockStatus; else funcRet = ENDBIT_ERROR; break;
		case 44: if (length == 2) ret = this->pCanShm->Charger_ACSupply_Status; else funcRet = ENDBIT_ERROR; break;
		case 48: if (length == 8) ret = this->pCanShm->Charger_Temperature; else funcRet = ENDBIT_ERROR; break;
		case 56: if (length == 8) ret = this->pCanShm->Charger_MaxOutputDCPower; else funcRet = ENDBIT_ERROR; break;
		case 68: if (length == 10) ret = this->pCanShm->Charger_ACVoltage; else funcRet = ENDBIT_ERROR; break;
		case 80: if (length == 10) ret = this->pCanShm->Charger_ACCurrent; else funcRet = ENDBIT_ERROR; break;
		case 95: if (length == 1) ret = this->pCanShm->Charger_ACPhase; else funcRet = ENDBIT_ERROR; break;
		case 96: if (length == 8) ret = this->pCanShm->Charger_ACpower; else funcRet = ENDBIT_ERROR; break;
		case 104: if (length == 8) ret = this->pCanShm->CP_PWMDuty; else funcRet = ENDBIT_ERROR; break;
		case 112: if (length == 8) ret = this->pCanShm->CP_Frequence; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case compressor_1: { 
		switch(startBit)
		{
		case 0: if (length == 16) ret = this->pCanShm->SoftwareVersion; else funcRet = ENDBIT_ERROR; break;
		case 16: if (length == 16) ret = this->pCanShm->CompressorVoltage; else funcRet = ENDBIT_ERROR; break;
		case 32: if (length == 16) ret = this->pCanShm->CompressorCurrent; else funcRet = ENDBIT_ERROR; break;
		case 48: if (length == 16) ret = this->pCanShm->CompressorPower; else funcRet = ENDBIT_ERROR; break;
		case 64: if (length == 8) ret = this->pCanShm->CompressorTemp; else funcRet = ENDBIT_ERROR; break;
		case 72: if (length == 1) ret = this->pCanShm->CurrentSensorFault; else funcRet = ENDBIT_ERROR; break;
		case 73: if (length == 1) ret = this->pCanShm->MotorStartFault; else funcRet = ENDBIT_ERROR; break;
		case 74: if (length == 1) ret = this->pCanShm->ShortCircuitFault; else funcRet = ENDBIT_ERROR; break;
		case 80: if (length == 1) ret = this->pCanShm->OverVoltage; else funcRet = ENDBIT_ERROR; break;
		case 81: if (length == 1) ret = this->pCanShm->UnderVoltage; else funcRet = ENDBIT_ERROR; break;
		case 82: if (length == 1) ret = this->pCanShm->InverterUnderTemp; else funcRet = ENDBIT_ERROR; break;
		case 83: if (length == 1) ret = this->pCanShm->InverterOverTemp; else funcRet = ENDBIT_ERROR; break;
		case 84: if (length == 1) ret = this->pCanShm->CANCommunicationError; else funcRet = ENDBIT_ERROR; break;
		case 85: if (length == 1) ret = this->pCanShm->MotorCurrentOverCurrent; else funcRet = ENDBIT_ERROR; break;
		case 88: if (length == 1) ret = this->pCanShm->CompressorInitialize; else funcRet = ENDBIT_ERROR; break;
		case 89: if (length == 1) ret = this->pCanShm->CompressorStandby; else funcRet = ENDBIT_ERROR; break;
		case 90: if (length == 1) ret = this->pCanShm->CompressorOperation; else funcRet = ENDBIT_ERROR; break;
		case 91: if (length == 1) ret = this->pCanShm->CompressorWaitFault; else funcRet = ENDBIT_ERROR; break;
		case 92: if (length == 1) ret = this->pCanShm->CompressorSleepFault; else funcRet = ENDBIT_ERROR; break;
		case 93: if (length == 1) ret = this->pCanShm->CompressorFault; else funcRet = ENDBIT_ERROR; break;
		case 96: if (length == 16) ret = this->pCanShm->CompressorSpeed; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case Compressor_Diag_Req: { 
		switch(startBit)
		{
		case 504: if (length == 8) ret = this->pCanShm->Compressor_Phy_Req_Data; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case Compressor_Diag_Resp: { 
		switch(startBit)
		{
		case 504: if (length == 8) ret = this->pCanShm->Compressor_Phy_Resp_Data; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case CSC_1: { 
		switch(startBit)
		{
		case 16: if (length == 1) ret = this->pCanShm->CruiseMainSwitch; else funcRet = ENDBIT_ERROR; break;
		case 17: if (length == 1) ret = this->pCanShm->CruiseCancelSwitch; else funcRet = ENDBIT_ERROR; break;
		case 18: if (length == 1) ret = this->pCanShm->SetOrDecreaseSpeedSwitch; else funcRet = ENDBIT_ERROR; break;
		case 19: if (length == 1) ret = this->pCanShm->ResumeOIncreaseSpeedSwitch; else funcRet = ENDBIT_ERROR; break;
		case 20: if (length == 1) ret = this->pCanShm->IncreaseDistanceSwitch; else funcRet = ENDBIT_ERROR; break;
		case 21: if (length == 1) ret = this->pCanShm->DecreaseDistanceSwitch; else funcRet = ENDBIT_ERROR; break;
		case 23: if (length == 1) ret = this->pCanShm->CruiseSwitchErrorSt; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case DCDC_1: { 
		switch(startBit)
		{
		case 0: if (length == 8) ret = this->pCanShm->Checksum_DCDC_1; else funcRet = ENDBIT_ERROR; break;
		case 8: if (length == 4) ret = this->pCanShm->LiveCounter_DCDC_1; else funcRet = ENDBIT_ERROR; break;
		case 16: if (length == 10) ret = this->pCanShm->DCDC_OutputCurrent; else funcRet = ENDBIT_ERROR; break;
		case 26: if (length == 2) ret = this->pCanShm->DCDC_Status; else funcRet = ENDBIT_ERROR; break;
		case 28: if (length == 1) ret = this->pCanShm->DCDC_OverCurrentError; else funcRet = ENDBIT_ERROR; break;
		case 29: if (length == 1) ret = this->pCanShm->DCDC_LowVoltageError; else funcRet = ENDBIT_ERROR; break;
		case 32: if (length == 8) ret = this->pCanShm->DCDC_OutputVoltage; else funcRet = ENDBIT_ERROR; break;
		case 40: if (length == 8) ret = this->pCanShm->DCDC_InputCurrent; else funcRet = ENDBIT_ERROR; break;
		case 48: if (length == 8) ret = this->pCanShm->DCDC_Temperature; else funcRet = ENDBIT_ERROR; break;
		case 56: if (length == 10) ret = this->pCanShm->DCDC_InputVoltage; else funcRet = ENDBIT_ERROR; break;
		case 72: if (length == 8) ret = this->pCanShm->DCDC_DTC; else funcRet = ENDBIT_ERROR; break;
		case 80: if (length == 8) ret = this->pCanShm->Charger_DTC; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case DCDC_Diag_Req: { 
		switch(startBit)
		{
		case 504: if (length == 8) ret = this->pCanShm->DCDC_Phy_Req_Data; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case DCDC_Diag_Resp: { 
		switch(startBit)
		{
		case 504: if (length == 8) ret = this->pCanShm->DCDC_Phy_Resp_Data; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case DDCU_1: { 
		switch(startBit)
		{
		case 16: if (length == 7) ret = this->pCanShm->CurrentPosition_FLWin; else funcRet = ENDBIT_ERROR; break;
		case 23: if (length == 1) ret = this->pCanShm->DoorSt_Driver; else funcRet = ENDBIT_ERROR; break;
		case 24: if (length == 2) ret = this->pCanShm->DoorLockSt_FL; else funcRet = ENDBIT_ERROR; break;
		case 38: if (length == 2) ret = this->pCanShm->DoorLockSt_RL; else funcRet = ENDBIT_ERROR; break;
		case 40: if (length == 7) ret = this->pCanShm->CurrentPosition_RLWin; else funcRet = ENDBIT_ERROR; break;
		case 47: if (length == 1) ret = this->pCanShm->DoorSt_RL; else funcRet = ENDBIT_ERROR; break;
		case 52: if (length == 3) ret = this->pCanShm->DoorWindowWorkingSt_RL; else funcRet = ENDBIT_ERROR; break;
		case 56: if (length == 1) ret = this->pCanShm->ElectricSuctionDoorFunInd_FL; else funcRet = ENDBIT_ERROR; break;
		case 57: if (length == 1) ret = this->pCanShm->ElectricSuctionDoorFunInd_RL; else funcRet = ENDBIT_ERROR; break;
		case 58: if (length == 3) ret = this->pCanShm->DoorWindowWorkingSt_FL; else funcRet = ENDBIT_ERROR; break;
		case 61: if (length == 1) ret = this->pCanShm->ElectricSuctionDoorLockFaultSt_FL; else funcRet = ENDBIT_ERROR; break;
		case 62: if (length == 1) ret = this->pCanShm->ElectricSuctionDoorLockFaultSt_RL; else funcRet = ENDBIT_ERROR; break;
		case 63: if (length == 1) ret = this->pCanShm->DoorLockFaultSt_FL; else funcRet = ENDBIT_ERROR; break;
		case 64: if (length == 1) ret = this->pCanShm->DoorLockFaultSt_RL; else funcRet = ENDBIT_ERROR; break;
		case 65: if (length == 1) ret = this->pCanShm->WindowProtectedSt_FL; else funcRet = ENDBIT_ERROR; break;
		case 66: if (length == 1) ret = this->pCanShm->WindowProtectedSt_RL; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case Diag_Fun_Req: { 
		switch(startBit)
		{
		case 504: if (length == 8) ret = this->pCanShm->Diag_Fun_Req_Data; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case DMS_1: { 
		switch(startBit)
		{
		case 0: if (length == 8) ret = this->pCanShm->Checksum_DMS_1; else funcRet = ENDBIT_ERROR; break;
		case 8: if (length == 4) ret = this->pCanShm->LiveCounter_DMS_1; else funcRet = ENDBIT_ERROR; break;
		case 16: if (length == 4) ret = this->pCanShm->DMS_TCUModeChangeCmd; else funcRet = ENDBIT_ERROR; break;
		case 20: if (length == 3) ret = this->pCanShm->DMS_EMSModeChangeCmd; else funcRet = ENDBIT_ERROR; break;
		case 23: if (length == 1) ret = this->pCanShm->ShowCarmode; else funcRet = ENDBIT_ERROR; break;
		case 24: if (length == 4) ret = this->pCanShm->DMS_ESCModeChangeCmd; else funcRet = ENDBIT_ERROR; break;
		case 28: if (length == 2) ret = this->pCanShm->DMS_EPSModeChangeCmd; else funcRet = ENDBIT_ERROR; break;
		case 30: if (length == 2) ret = this->pCanShm->DMS_EPBSwitchCmd; else funcRet = ENDBIT_ERROR; break;
		case 32: if (length == 2) ret = this->pCanShm->BrakePedalModeCmd; else funcRet = ENDBIT_ERROR; break;
		case 34: if (length == 2) ret = this->pCanShm->DMS_TrailerModeReq; else funcRet = ENDBIT_ERROR; break;
		case 36: if (length == 4) ret = this->pCanShm->DMS_VehicleModeInfo; else funcRet = ENDBIT_ERROR; break;
		case 40: if (length == 3) ret = this->pCanShm->DMS_VCUModeChangeCmd; else funcRet = ENDBIT_ERROR; break;
		case 43: if (length == 1) ret = this->pCanShm->DMS_ErrorStatus; else funcRet = ENDBIT_ERROR; break;
		case 44: if (length == 3) ret = this->pCanShm->DMSndividualMode_EMSTCUESP; else funcRet = ENDBIT_ERROR; break;
		case 47: if (length == 1) ret = this->pCanShm->DMS_ModeChangeInProcess; else funcRet = ENDBIT_ERROR; break;
		case 48: if (length == 4) ret = this->pCanShm->DMS_MainMode; else funcRet = ENDBIT_ERROR; break;
		case 52: if (length == 4) ret = this->pCanShm->DMS_TargetVehicleMode; else funcRet = ENDBIT_ERROR; break;
		case 56: if (length == 4) ret = this->pCanShm->DMS_TipInfo; else funcRet = ENDBIT_ERROR; break;
		case 60: if (length == 2) ret = this->pCanShm->DMSndividualMode_EPS; else funcRet = ENDBIT_ERROR; break;
		case 64: if (length == 3) ret = this->pCanShm->DMS_HCUIndividualMode_Accel; else funcRet = ENDBIT_ERROR; break;
		case 67: if (length == 3) ret = this->pCanShm->DMS_HCUIndividualMode_SlipEnerRec; else funcRet = ENDBIT_ERROR; break;
		case 72: if (length == 3) ret = this->pCanShm->DMS_HCUIndividualModeChangeCmd_Accel; else funcRet = ENDBIT_ERROR; break;
		case 75: if (length == 3) ret = this->pCanShm->DMS_HCUIndividualModeChangeCmd_SlipEnerRec; else funcRet = ENDBIT_ERROR; break;
		case 78: if (length == 1) ret = this->pCanShm->CarFuncMode_NOIGOFF; else funcRet = ENDBIT_ERROR; break;
		case 80: if (length == 1) ret = this->pCanShm->PetMode; else funcRet = ENDBIT_ERROR; break;
		case 81: if (length == 1) ret = this->pCanShm->CampingMode; else funcRet = ENDBIT_ERROR; break;
		case 82: if (length == 1) ret = this->pCanShm->WashCarMode; else funcRet = ENDBIT_ERROR; break;
		case 83: if (length == 1) ret = this->pCanShm->ShortRestMode; else funcRet = ENDBIT_ERROR; break;
		case 84: if (length == 1) ret = this->pCanShm->IntelligentSceneMode; else funcRet = ENDBIT_ERROR; break;
		case 85: if (length == 1) ret = this->pCanShm->ExtremeEnergySavingMode; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case DP_1: { 
		switch(startBit)
		{
		case 16: if (length == 1) ret = this->pCanShm->EngineISSSwitch; else funcRet = ENDBIT_ERROR; break;
		case 17: if (length == 2) ret = this->pCanShm->DP_LDWLDPSwitch; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case DSCU_1: { 
		switch(startBit)
		{
		case 16: if (length == 7) ret = this->pCanShm->CurrentPosition_DriverSeat_LengthMotor; else funcRet = ENDBIT_ERROR; break;
		case 24: if (length == 7) ret = this->pCanShm->CurrentPosition_DriverSeat_HeightMotor; else funcRet = ENDBIT_ERROR; break;
		case 32: if (length == 7) ret = this->pCanShm->CurrentPosition_DriverSeat_ReclineMotor; else funcRet = ENDBIT_ERROR; break;
		case 40: if (length == 7) ret = this->pCanShm->CurrentPosition_DriverSeat_CushionMotor; else funcRet = ENDBIT_ERROR; break;
		case 70: if (length == 2) ret = this->pCanShm->OneClickComfortEnjoy_Hard_D; else funcRet = ENDBIT_ERROR; break;
		case 111: if (length == 1) ret = this->pCanShm->EasyInOutFunInd_DSCU; else funcRet = ENDBIT_ERROR; break;
		case 119: if (length == 1) ret = this->pCanShm->ErrorWarning_DSCU; else funcRet = ENDBIT_ERROR; break;
		case 160: if (length == 3) ret = this->pCanShm->DSCUMemorizePosInd; else funcRet = ENDBIT_ERROR; break;
		case 163: if (length == 3) ret = this->pCanShm->DSCUPositionSt; else funcRet = ENDBIT_ERROR; break;
		case 166: if (length == 1) ret = this->pCanShm->LeaveCarPosTrigConditionSt; else funcRet = ENDBIT_ERROR; break;
		case 167: if (length == 1) ret = this->pCanShm->DriverPosTrigConditionSt; else funcRet = ENDBIT_ERROR; break;
		case 168: if (length == 3) ret = this->pCanShm->DSCUPosUpdateSt; else funcRet = ENDBIT_ERROR; break;
		case 174: if (length == 2) ret = this->pCanShm->DSCUMovementSt; else funcRet = ENDBIT_ERROR; break;
		case 176: if (length == 1) ret = this->pCanShm->DSCUEasyInOutPopWin; else funcRet = ENDBIT_ERROR; break;
		case 177: if (length == 3) ret = this->pCanShm->DSCUPosSelectedSt; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case DSCU_Diag_Req: { 
		switch(startBit)
		{
		case 504: if (length == 8) ret = this->pCanShm->DSCU_Phy_Req_Data; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case DSCU_Diag_Resp: { 
		switch(startBit)
		{
		case 504: if (length == 8) ret = this->pCanShm->DSCU_Phy_Resp_Data; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case EEM_2: { 
		switch(startBit)
		{
		case 0: if (length == 8) ret = this->pCanShm->Checksum_EEM_2; else funcRet = ENDBIT_ERROR; break;
		case 8: if (length == 4) ret = this->pCanShm->LiveCounter_EEM_2; else funcRet = ENDBIT_ERROR; break;
		case 16: if (length == 8) ret = this->pCanShm->EEM_DCDCLVOutputVoltageRequest; else funcRet = ENDBIT_ERROR; break;
		case 24: if (length == 1) ret = this->pCanShm->EEM_DCDCLVOutputRequest; else funcRet = ENDBIT_ERROR; break;
		case 25: if (length == 3) ret = this->pCanShm->EEM_DCDCStatus; else funcRet = ENDBIT_ERROR; break;
		case 28: if (length == 2) ret = this->pCanShm->EEM_DCDCModeControl; else funcRet = ENDBIT_ERROR; break;
		case 32: if (length == 9) ret = this->pCanShm->EEM_DCDCLVOutputCurrentLimit; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case EGSM_1: { 
		switch(startBit)
		{
		case 0: if (length == 8) ret = this->pCanShm->Checksum_EGSM_1; else funcRet = ENDBIT_ERROR; break;
		case 8: if (length == 4) ret = this->pCanShm->LiveCounter_EGSM_1; else funcRet = ENDBIT_ERROR; break;
		case 16: if (length == 1) ret = this->pCanShm->EGSM_ParkButton; else funcRet = ENDBIT_ERROR; break;
		case 17: if (length == 1) ret = this->pCanShm->EGSM_ParkButtonErrorSt; else funcRet = ENDBIT_ERROR; break;
		case 23: if (length == 1) ret = this->pCanShm->EGSM_LeverPositionSwErrorSt; else funcRet = ENDBIT_ERROR; break;
		case 24: if (length == 3) ret = this->pCanShm->EGSM_LeverPosition; else funcRet = ENDBIT_ERROR; break;
		case 27: if (length == 1) ret = this->pCanShm->EGSM_ErrorStatus; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case EMS_1: { 
		switch(startBit)
		{
		case 0: if (length == 8) ret = this->pCanShm->Checksum_EMS_1; else funcRet = ENDBIT_ERROR; break;
		case 8: if (length == 4) ret = this->pCanShm->LiveCounter_EMS_1; else funcRet = ENDBIT_ERROR; break;
		case 12: if (length == 12) ret = this->pCanShm->ActualNetTorq; else funcRet = ENDBIT_ERROR; break;
		case 24: if (length == 12) ret = this->pCanShm->MaximumTorq; else funcRet = ENDBIT_ERROR; break;
		case 36: if (length == 12) ret = this->pCanShm->MinimumTorq; else funcRet = ENDBIT_ERROR; break;
		case 48: if (length == 10) ret = this->pCanShm->TorqLosses; else funcRet = ENDBIT_ERROR; break;
		case 88: if (length == 16) ret = this->pCanShm->EngineSpeed; else funcRet = ENDBIT_ERROR; break;
		case 104: if (length == 8) ret = this->pCanShm->TargetIdleSpeed; else funcRet = ENDBIT_ERROR; break;
		case 112: if (length == 3) ret = this->pCanShm->EngineSt; else funcRet = ENDBIT_ERROR; break;
		case 126: if (length == 1) ret = this->pCanShm->FuelCutoffSt; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case EMS_2: { 
		switch(startBit)
		{
		case 0: if (length == 8) ret = this->pCanShm->Checksum_EMS_2; else funcRet = ENDBIT_ERROR; break;
		case 8: if (length == 4) ret = this->pCanShm->LiveCounter_EMS_2; else funcRet = ENDBIT_ERROR; break;
		case 16: if (length == 16) ret = this->pCanShm->FuelConsumptionInst; else funcRet = ENDBIT_ERROR; break;
		case 32: if (length == 1) ret = this->pCanShm->SVSInfo; else funcRet = ENDBIT_ERROR; break;
		case 33: if (length == 1) ret = this->pCanShm->MILInfo; else funcRet = ENDBIT_ERROR; break;
		case 36: if (length == 1) ret = this->pCanShm->EngineOilPressureWarning; else funcRet = ENDBIT_ERROR; break;
		case 40: if (length == 8) ret = this->pCanShm->RelativeAirCharge; else funcRet = ENDBIT_ERROR; break;
		case 48: if (length == 8) ret = this->pCanShm->EngineTemp; else funcRet = ENDBIT_ERROR; break;
		case 68: if (length == 1) ret = this->pCanShm->DrivingCycle; else funcRet = ENDBIT_ERROR; break;
		case 80: if (length == 1) ret = this->pCanShm->WarmUpCycle; else funcRet = ENDBIT_ERROR; break;
		case 81: if (length == 1) ret = this->pCanShm->PFCCFlag; else funcRet = ENDBIT_ERROR; break;
		case 99: if (length == 1) ret = this->pCanShm->HighpressureTankPortUnlockPermission; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case EMS_Diag_Req: { 
		switch(startBit)
		{
		case 504: if (length == 8) ret = this->pCanShm->EMS_Phy_Req_Data; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case EMS_Diag_Resp: { 
		switch(startBit)
		{
		case 504: if (length == 8) ret = this->pCanShm->EMS_Phy_Resp_Data; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case EPB_1: { 
		switch(startBit)
		{
		case 0: if (length == 8) ret = this->pCanShm->Checksum_EPB_1; else funcRet = ENDBIT_ERROR; break;
		case 8: if (length == 4) ret = this->pCanShm->LiveCounter_EPB_1; else funcRet = ENDBIT_ERROR; break;
		case 12: if (length == 2) ret = this->pCanShm->EPB_Switch; else funcRet = ENDBIT_ERROR; break;
		case 14: if (length == 1) ret = this->pCanShm->RWU_Active; else funcRet = ENDBIT_ERROR; break;
		case 15: if (length == 1) ret = this->pCanShm->SRU_Active; else funcRet = ENDBIT_ERROR; break;
		case 18: if (length == 2) ret = this->pCanShm->LampCmd_EPB_1; else funcRet = ENDBIT_ERROR; break;
		case 20: if (length == 2) ret = this->pCanShm->ErrorSt_EPB_1; else funcRet = ENDBIT_ERROR; break;
		case 24: if (length == 12) ret = this->pCanShm->EPBDecelerationRequest; else funcRet = ENDBIT_ERROR; break;
		case 36: if (length == 1) ret = this->pCanShm->StatusEPBDecelerationRequest; else funcRet = ENDBIT_ERROR; break;
		case 47: if (length == 1) ret = this->pCanShm->BrakeLightCtrlCmd_EPB_1; else funcRet = ENDBIT_ERROR; break;
		case 48: if (length == 3) ret = this->pCanShm->WorkingSt_EPB_1; else funcRet = ENDBIT_ERROR; break;
		case 53: if (length == 4) ret = this->pCanShm->EPB_TipInformation; else funcRet = ENDBIT_ERROR; break;
		case 57: if (length == 1) ret = this->pCanShm->AutoLockFunctionSt_EPB_1; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case EPS_1: { 
		switch(startBit)
		{
		case 0: if (length == 8) ret = this->pCanShm->Checksum_EPS_1; else funcRet = ENDBIT_ERROR; break;
		case 8: if (length == 4) ret = this->pCanShm->LiveCounter_EPS_1; else funcRet = ENDBIT_ERROR; break;
		case 16: if (length == 10) ret = this->pCanShm->ActAssistTorque_LateralCtrl; else funcRet = ENDBIT_ERROR; break;
		case 26: if (length == 1) ret = this->pCanShm->ActAssistTorqueSign_LateralCtrl; else funcRet = ENDBIT_ERROR; break;
		case 27: if (length == 1) ret = this->pCanShm->EPS_ModeChangeEnable; else funcRet = ENDBIT_ERROR; break;
		case 28: if (length == 4) ret = this->pCanShm->EPS_WorkingMode; else funcRet = ENDBIT_ERROR; break;
		case 32: if (length == 10) ret = this->pCanShm->MaxAllowTorque_LateralCtrl; else funcRet = ENDBIT_ERROR; break;
		case 42: if (length == 1) ret = this->pCanShm->MaxAllowTorqueSign_LateralCtrl; else funcRet = ENDBIT_ERROR; break;
		case 48: if (length == 10) ret = this->pCanShm->MinAllowTorque_LateralCtrl; else funcRet = ENDBIT_ERROR; break;
		case 58: if (length == 1) ret = this->pCanShm->MinAllowTorqueSign_LateralCtrl; else funcRet = ENDBIT_ERROR; break;
		case 59: if (length == 15) ret = this->pCanShm->SteeringWheelAngle; else funcRet = ENDBIT_ERROR; break;
		case 74: if (length == 1) ret = this->pCanShm->SteeringWheelAngleSign; else funcRet = ENDBIT_ERROR; break;
		case 80: if (length == 15) ret = this->pCanShm->SteeringWheelSpeed; else funcRet = ENDBIT_ERROR; break;
		case 95: if (length == 1) ret = this->pCanShm->SteeringWheelSpeedSign; else funcRet = ENDBIT_ERROR; break;
		case 96: if (length == 2) ret = this->pCanShm->SAS_St; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case EPS_2: { 
		switch(startBit)
		{
		case 0: if (length == 8) ret = this->pCanShm->Checksum_EPS_2; else funcRet = ENDBIT_ERROR; break;
		case 8: if (length == 4) ret = this->pCanShm->LiveCounter_EPS_2; else funcRet = ENDBIT_ERROR; break;
		case 16: if (length == 10) ret = this->pCanShm->HandSteeringTorque; else funcRet = ENDBIT_ERROR; break;
		case 26: if (length == 1) ret = this->pCanShm->HandSteeringTorqueSign; else funcRet = ENDBIT_ERROR; break;
		case 27: if (length == 2) ret = this->pCanShm->ErrorStatus_EPS; else funcRet = ENDBIT_ERROR; break;
		case 29: if (length == 3) ret = this->pCanShm->EPS_SteeringCtrlStatus; else funcRet = ENDBIT_ERROR; break;
		case 32: if (length == 5) ret = this->pCanShm->EPS_APAAbortFeedback; else funcRet = ENDBIT_ERROR; break;
		case 37: if (length == 1) ret = this->pCanShm->EPS_APARequestFeedback; else funcRet = ENDBIT_ERROR; break;
		case 38: if (length == 1) ret = this->pCanShm->EPS_APAStatus; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case EPS_Diag_Req: { 
		switch(startBit)
		{
		case 504: if (length == 8) ret = this->pCanShm->EPS_Phy_Req_Data; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case EPS_Diag_Resp: { 
		switch(startBit)
		{
		case 504: if (length == 8) ret = this->pCanShm->EPS_Phy_Resp_Data; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case ESP_1: { 
		switch(startBit)
		{
		case 0: if (length == 8) ret = this->pCanShm->Checksum_ESP_1; else funcRet = ENDBIT_ERROR; break;
		case 8: if (length == 4) ret = this->pCanShm->LiveCounter_ESP_1; else funcRet = ENDBIT_ERROR; break;
		case 16: if (length == 15) ret = this->pCanShm->WheelSpeed_FL; else funcRet = ENDBIT_ERROR; break;
		case 32: if (length == 15) ret = this->pCanShm->WheelSpeed_FR; else funcRet = ENDBIT_ERROR; break;
		case 48: if (length == 15) ret = this->pCanShm->WheelSpeed_RL; else funcRet = ENDBIT_ERROR; break;
		case 64: if (length == 15) ret = this->pCanShm->WheelSpeed_RR; else funcRet = ENDBIT_ERROR; break;
		case 80: if (length == 15) ret = this->pCanShm->VehicleSpeed; else funcRet = ENDBIT_ERROR; break;
		case 96: if (length == 2) ret = this->pCanShm->DrivingDirection; else funcRet = ENDBIT_ERROR; break;
		case 98: if (length == 1) ret = this->pCanShm->DrivingDirectionSt; else funcRet = ENDBIT_ERROR; break;
		case 110: if (length == 1) ret = this->pCanShm->WheelCyBrakeForce; else funcRet = ENDBIT_ERROR; break;
		case 112: if (length == 12) ret = this->pCanShm->TorqueReductionFast_TCS; else funcRet = ENDBIT_ERROR; break;
		case 128: if (length == 13) ret = this->pCanShm->TorqueIncrease_MSR; else funcRet = ENDBIT_ERROR; break;
		case 141: if (length == 1) ret = this->pCanShm->TorqReductionFastSt_TCS; else funcRet = ENDBIT_ERROR; break;
		case 142: if (length == 1) ret = this->pCanShm->TorqueIncreaseSt_MSR; else funcRet = ENDBIT_ERROR; break;
		case 144: if (length == 12) ret = this->pCanShm->RegenerationTorqueRequest; else funcRet = ENDBIT_ERROR; break;
		case 156: if (length == 2) ret = this->pCanShm->ESC_RegenerationTorqueReq_Q; else funcRet = ENDBIT_ERROR; break;
		case 158: if (length == 10) ret = this->pCanShm->IBC_SimulatorPressure; else funcRet = ENDBIT_ERROR; break;
		case 168: if (length == 1) ret = this->pCanShm->IBC_SimulatorPressureSt; else funcRet = ENDBIT_ERROR; break;
		case 170: if (length == 3) ret = this->pCanShm->IBC_SystemStatus; else funcRet = ENDBIT_ERROR; break;
		case 173: if (length == 1) ret = this->pCanShm->IBC_PlungerPressureSt; else funcRet = ENDBIT_ERROR; break;
		case 174: if (length == 10) ret = this->pCanShm->IBC_PlungerPressure; else funcRet = ENDBIT_ERROR; break;
		case 184: if (length == 10) ret = this->pCanShm->IBC_InputRodStroke; else funcRet = ENDBIT_ERROR; break;
		case 194: if (length == 1) ret = this->pCanShm->IBC_InputRodStrokeSt; else funcRet = ENDBIT_ERROR; break;
		case 196: if (length == 2) ret = this->pCanShm->BrakeFluidWarning; else funcRet = ENDBIT_ERROR; break;
		case 200: if (length == 2) ret = this->pCanShm->FWAWarning; else funcRet = ENDBIT_ERROR; break;
		case 202: if (length == 1) ret = this->pCanShm->TwoFootBrakeSt; else funcRet = ENDBIT_ERROR; break;
		case 203: if (length == 1) ret = this->pCanShm->DegradedBBFWarning; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case ESP_2: { 
		switch(startBit)
		{
		case 0: if (length == 8) ret = this->pCanShm->Checksum_ESP_2; else funcRet = ENDBIT_ERROR; break;
		case 8: if (length == 4) ret = this->pCanShm->LiveCounter_ESP_2; else funcRet = ENDBIT_ERROR; break;
		case 16: if (length == 8) ret = this->pCanShm->WheelPulse_FL; else funcRet = ENDBIT_ERROR; break;
		case 24: if (length == 8) ret = this->pCanShm->WheelPulse_FR; else funcRet = ENDBIT_ERROR; break;
		case 32: if (length == 8) ret = this->pCanShm->WheelPulse_RL; else funcRet = ENDBIT_ERROR; break;
		case 40: if (length == 8) ret = this->pCanShm->WheelPulse_RR; else funcRet = ENDBIT_ERROR; break;
		case 48: if (length == 2) ret = this->pCanShm->WheelSpeedDirection_FL; else funcRet = ENDBIT_ERROR; break;
		case 50: if (length == 2) ret = this->pCanShm->WheelSpeedDirection_FR; else funcRet = ENDBIT_ERROR; break;
		case 52: if (length == 2) ret = this->pCanShm->WheelSpeedDirection_RL; else funcRet = ENDBIT_ERROR; break;
		case 54: if (length == 2) ret = this->pCanShm->WheelSpeedDirection_RR; else funcRet = ENDBIT_ERROR; break;
		case 56: if (length == 12) ret = this->pCanShm->BrakeTorqueOnWheels; else funcRet = ENDBIT_ERROR; break;
		case 68: if (length == 1) ret = this->pCanShm->WorkingSt_ESP; else funcRet = ENDBIT_ERROR; break;
		case 69: if (length == 1) ret = this->pCanShm->ErrorSt_ESP; else funcRet = ENDBIT_ERROR; break;
		case 70: if (length == 1) ret = this->pCanShm->Intervention_ESP; else funcRet = ENDBIT_ERROR; break;
		case 71: if (length == 1) ret = this->pCanShm->ErrorSt_ABS; else funcRet = ENDBIT_ERROR; break;
		case 72: if (length == 1) ret = this->pCanShm->Intervention_ABS; else funcRet = ENDBIT_ERROR; break;
		case 73: if (length == 1) ret = this->pCanShm->ESP_Status_RollerBenchMode; else funcRet = ENDBIT_ERROR; break;
		case 74: if (length == 1) ret = this->pCanShm->Intervention_TCS; else funcRet = ENDBIT_ERROR; break;
		case 75: if (length == 1) ret = this->pCanShm->ErrorSt_EBD; else funcRet = ENDBIT_ERROR; break;
		case 76: if (length == 1) ret = this->pCanShm->AvailableSt_CDP; else funcRet = ENDBIT_ERROR; break;
		case 77: if (length == 1) ret = this->pCanShm->Intervention_CDP_RWU; else funcRet = ENDBIT_ERROR; break;
		case 78: if (length == 1) ret = this->pCanShm->AvailableSt_HHC; else funcRet = ENDBIT_ERROR; break;
		case 79: if (length == 1) ret = this->pCanShm->Intervention_HHC; else funcRet = ENDBIT_ERROR; break;
		case 83: if (length == 1) ret = this->pCanShm->ErrorSt_AVH; else funcRet = ENDBIT_ERROR; break;
		case 84: if (length == 2) ret = this->pCanShm->WorkingSt_AVH; else funcRet = ENDBIT_ERROR; break;
		case 86: if (length == 1) ret = this->pCanShm->AvailableSt_CDDS; else funcRet = ENDBIT_ERROR; break;
		case 87: if (length == 1) ret = this->pCanShm->Intervention_CDDS; else funcRet = ENDBIT_ERROR; break;
		case 88: if (length == 1) ret = this->pCanShm->AvailableSt_AEB; else funcRet = ENDBIT_ERROR; break;
		case 89: if (length == 1) ret = this->pCanShm->Intervention_AEB; else funcRet = ENDBIT_ERROR; break;
		case 90: if (length == 1) ret = this->pCanShm->AvailableSt_ABP; else funcRet = ENDBIT_ERROR; break;
		case 91: if (length == 1) ret = this->pCanShm->Intervention_ABP; else funcRet = ENDBIT_ERROR; break;
		case 92: if (length == 1) ret = this->pCanShm->AvailableSt_AWB; else funcRet = ENDBIT_ERROR; break;
		case 93: if (length == 1) ret = this->pCanShm->Intervention_AWB; else funcRet = ENDBIT_ERROR; break;
		case 94: if (length == 1) ret = this->pCanShm->AvailableSt_HBA; else funcRet = ENDBIT_ERROR; break;
		case 95: if (length == 1) ret = this->pCanShm->Intervention_HBA; else funcRet = ENDBIT_ERROR; break;
		case 96: if (length == 1) ret = this->pCanShm->Intervention_EmergencyBrake; else funcRet = ENDBIT_ERROR; break;
		case 97: if (length == 1) ret = this->pCanShm->VehicleStandstillSt; else funcRet = ENDBIT_ERROR; break;
		case 98: if (length == 1) ret = this->pCanShm->BrakeLightCtrlCmd; else funcRet = ENDBIT_ERROR; break;
		case 99: if (length == 2) ret = this->pCanShm->AvailableSt_MSR; else funcRet = ENDBIT_ERROR; break;
		case 101: if (length == 3) ret = this->pCanShm->RoughRoadLevel; else funcRet = ENDBIT_ERROR; break;
		case 104: if (length == 1) ret = this->pCanShm->BrakeOverHeat; else funcRet = ENDBIT_ERROR; break;
		case 105: if (length == 2) ret = this->pCanShm->BrakePedalModeSt; else funcRet = ENDBIT_ERROR; break;
		case 108: if (length == 12) ret = this->pCanShm->EngineTorqueReq_TCH; else funcRet = ENDBIT_ERROR; break;
		case 120: if (length == 1) ret = this->pCanShm->EngineTorqueReqSt_TCH; else funcRet = ENDBIT_ERROR; break;
		case 121: if (length == 3) ret = this->pCanShm->TargetGearRequest_TCH; else funcRet = ENDBIT_ERROR; break;
		case 124: if (length == 1) ret = this->pCanShm->GearRequestEnable_TCH; else funcRet = ENDBIT_ERROR; break;
		case 125: if (length == 3) ret = this->pCanShm->APA_LCSt; else funcRet = ENDBIT_ERROR; break;
		case 128: if (length == 3) ret = this->pCanShm->APA_LCFailureSt; else funcRet = ENDBIT_ERROR; break;
		case 132: if (length == 3) ret = this->pCanShm->APA_LC_available; else funcRet = ENDBIT_ERROR; break;
		case 136: if (length == 2) ret = this->pCanShm->WorkingSt_CST; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case ESP_3: { 
		switch(startBit)
		{
		case 0: if (length == 8) ret = this->pCanShm->Checksum_ESP_3; else funcRet = ENDBIT_ERROR; break;
		case 8: if (length == 4) ret = this->pCanShm->LiveCounter_ESP_3; else funcRet = ENDBIT_ERROR; break;
		case 16: if (length == 12) ret = this->pCanShm->YawRate; else funcRet = ENDBIT_ERROR; break;
		case 28: if (length == 1) ret = this->pCanShm->YRSSt; else funcRet = ENDBIT_ERROR; break;
		case 29: if (length == 11) ret = this->pCanShm->Accletation_X; else funcRet = ENDBIT_ERROR; break;
		case 48: if (length == 11) ret = this->pCanShm->Accletation_Y; else funcRet = ENDBIT_ERROR; break;
		case 59: if (length == 1) ret = this->pCanShm->ErrorSt_YRS; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case ESP_Tyre: { 
		switch(startBit)
		{
		case 16: if (length == 1) ret = this->pCanShm->ESP_TPMSSysSt; else funcRet = ENDBIT_ERROR; break;
		case 17: if (length == 1) ret = this->pCanShm->ESP_TPMSWarningLamp; else funcRet = ENDBIT_ERROR; break;
		case 18: if (length == 3) ret = this->pCanShm->ESP_TPMSResetSt; else funcRet = ENDBIT_ERROR; break;
		case 21: if (length == 2) ret = this->pCanShm->ProhibitCaliSt; else funcRet = ENDBIT_ERROR; break;
		case 23: if (length == 1) ret = this->pCanShm->ITPMS_MajorSWNeedReset; else funcRet = ENDBIT_ERROR; break;
		case 24: if (length == 2) ret = this->pCanShm->ESP_PressureStatus_FL; else funcRet = ENDBIT_ERROR; break;
		case 26: if (length == 2) ret = this->pCanShm->ESP_PressureStatus_FR; else funcRet = ENDBIT_ERROR; break;
		case 28: if (length == 2) ret = this->pCanShm->ESP_PressureStatus_RL; else funcRet = ENDBIT_ERROR; break;
		case 30: if (length == 2) ret = this->pCanShm->ESP_PressureStatus_RR; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case FL_Diag_Req: { 
		switch(startBit)
		{
		case 504: if (length == 8) ret = this->pCanShm->FL_Phy_Req_Data; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case FL_Diag_Resp: { 
		switch(startBit)
		{
		case 504: if (length == 8) ret = this->pCanShm->FL_Phy_Resp_Data; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case FR_Diag_Req: { 
		switch(startBit)
		{
		case 504: if (length == 8) ret = this->pCanShm->FR_Phy_Req_Data; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case FR_Diag_Resp: { 
		switch(startBit)
		{
		case 504: if (length == 8) ret = this->pCanShm->FR_Phy_Resp_Data; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case Fradar_1: { 
		switch(startBit)
		{
		case 8: if (length == 4) ret = this->pCanShm->LiveCounter_Fradar_1; else funcRet = ENDBIT_ERROR; break;
		case 16: if (length == 2) ret = this->pCanShm->CalibrationSt_FRadar1; else funcRet = ENDBIT_ERROR; break;
		case 18: if (length == 2) ret = this->pCanShm->ErrorSt_FRadar1; else funcRet = ENDBIT_ERROR; break;
		case 20: if (length == 1) ret = this->pCanShm->FRBliSts; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case Fradar_Diag_Req: { 
		switch(startBit)
		{
		case 504: if (length == 8) ret = this->pCanShm->Fradar_Phy_Req_Data; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case Fradar_Diag_Resp: { 
		switch(startBit)
		{
		case 504: if (length == 8) ret = this->pCanShm->Fradar_Phy_Resp_Data; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case GCU_Diag_Req: { 
		switch(startBit)
		{
		case 504: if (length == 8) ret = this->pCanShm->GCU_Phy_Req_Data; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case GCU_Diag_Resp: { 
		switch(startBit)
		{
		case 504: if (length == 8) ret = this->pCanShm->GCU_Phy_Resp_Data; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case GPS_1: { 
		switch(startBit)
		{
		case 16: if (length == 29) ret = this->pCanShm->GPS_Latitude; else funcRet = ENDBIT_ERROR; break;
		case 45: if (length == 2) ret = this->pCanShm->GPS_LatitudeStatus; else funcRet = ENDBIT_ERROR; break;
		case 48: if (length == 29) ret = this->pCanShm->GPS_Longitude; else funcRet = ENDBIT_ERROR; break;
		case 80: if (length == 2) ret = this->pCanShm->GPS_LongitudeStatus; else funcRet = ENDBIT_ERROR; break;
		case 88: if (length == 9) ret = this->pCanShm->GPS_DirectionAngle; else funcRet = ENDBIT_ERROR; break;
		case 104: if (length == 14) ret = this->pCanShm->GPS_Altitude; else funcRet = ENDBIT_ERROR; break;
		case 120: if (length == 2) ret = this->pCanShm->GPS_LocationStatus; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case GW_indentify: { 
		switch(startBit)
		{
		case 0: if (length == 3) ret = this->pCanShm->MessageType_GW_IVI; else funcRet = ENDBIT_ERROR; break;
		case 3: if (length == 3) ret = this->pCanShm->EncryptionResult_GW_IVI; else funcRet = ENDBIT_ERROR; break;
		case 8: if (length == 32) ret = this->pCanShm->RandomSeed_GW_IVI; else funcRet = ENDBIT_ERROR; break;
		case 40: if (length == 3) ret = this->pCanShm->MessageType_GW_ADC; else funcRet = ENDBIT_ERROR; break;
		case 43: if (length == 3) ret = this->pCanShm->EncryptionResult_GW_ADC; else funcRet = ENDBIT_ERROR; break;
		case 48: if (length == 32) ret = this->pCanShm->RandomSeed_GW_ADC; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case HCU_EV_1: { 
		switch(startBit)
		{
		case 0: if (length == 8) ret = this->pCanShm->Checksum_HCU_EV_1; else funcRet = ENDBIT_ERROR; break;
		case 8: if (length == 4) ret = this->pCanShm->LiveCounter_HCU_EV_1; else funcRet = ENDBIT_ERROR; break;
		case 16: if (length == 16) ret = this->pCanShm->HCU_SpeedRequestToMCU1; else funcRet = ENDBIT_ERROR; break;
		case 32: if (length == 14) ret = this->pCanShm->HCU_TMTorqueRequestToMCU1; else funcRet = ENDBIT_ERROR; break;
		case 48: if (length == 2) ret = this->pCanShm->HCU_StatusTMTorqueRequestToMCU1; else funcRet = ENDBIT_ERROR; break;
		case 50: if (length == 1) ret = this->pCanShm->HCU_MCU1Enable; else funcRet = ENDBIT_ERROR; break;
		case 51: if (length == 1) ret = this->pCanShm->HCU_RapidDischargeCmdToMCU1; else funcRet = ENDBIT_ERROR; break;
		case 52: if (length == 1) ret = this->pCanShm->HCU_AntiJerkDisableCmdToMCU1; else funcRet = ENDBIT_ERROR; break;
		case 56: if (length == 14) ret = this->pCanShm->HCU_MAMTorqueInSpeedModeToMCU1; else funcRet = ENDBIT_ERROR; break;
		case 72: if (length == 14) ret = this->pCanShm->HCU_MAGTorqueInSpeedModeToMCU1; else funcRet = ENDBIT_ERROR; break;
		case 114: if (length == 1) ret = this->pCanShm->BatteryConfigFault; else funcRet = ENDBIT_ERROR; break;
		case 136: if (length == 12) ret = this->pCanShm->HCU_EngineTorqueRequestSlow; else funcRet = ENDBIT_ERROR; break;
		case 148: if (length == 12) ret = this->pCanShm->HCU_EngineTorqueRequestFast; else funcRet = ENDBIT_ERROR; break;
		case 214: if (length == 1) ret = this->pCanShm->HCU_EngineTorqueRequestFastSt; else funcRet = ENDBIT_ERROR; break;
		case 215: if (length == 1) ret = this->pCanShm->HCU_InjectRequest; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case HCU_EV_2: { 
		switch(startBit)
		{
		case 0: if (length == 8) ret = this->pCanShm->Checksum_HCU_EV_2; else funcRet = ENDBIT_ERROR; break;
		case 8: if (length == 4) ret = this->pCanShm->LiveCounter_HCU_EV_2; else funcRet = ENDBIT_ERROR; break;
		case 24: if (length == 8) ret = this->pCanShm->HCU_MCUCoolingTemperature; else funcRet = ENDBIT_ERROR; break;
		case 55: if (length == 1) ret = this->pCanShm->ChargingHeatSt; else funcRet = ENDBIT_ERROR; break;
		case 72: if (length == 8) ret = this->pCanShm->HCU_MCUCoolingTemperature2; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case HCU_PT_1: { 
		switch(startBit)
		{
		case 0: if (length == 8) ret = this->pCanShm->Checksum_HCU_PT_1; else funcRet = ENDBIT_ERROR; break;
		case 8: if (length == 4) ret = this->pCanShm->LiveCounter_HCU_PT_1; else funcRet = ENDBIT_ERROR; break;
		case 16: if (length == 18) ret = this->pCanShm->HCU_MCU1ActWheelTorque; else funcRet = ENDBIT_ERROR; break;
		case 34: if (length == 17) ret = this->pCanShm->HCU_MCU1MAMWheelTorque; else funcRet = ENDBIT_ERROR; break;
		case 51: if (length == 17) ret = this->pCanShm->HCU_MCU1MAGWheelTorque; else funcRet = ENDBIT_ERROR; break;
		case 72: if (length == 3) ret = this->pCanShm->HCU_LeverReq; else funcRet = ENDBIT_ERROR; break;
		case 80: if (length == 8) ret = this->pCanShm->HCU_toBCM_slope; else funcRet = ENDBIT_ERROR; break;
		case 104: if (length == 8) ret = this->pCanShm->AccelerationPedalPosition; else funcRet = ENDBIT_ERROR; break;
		case 112: if (length == 8) ret = this->pCanShm->CalcAccelerationPedalPosition; else funcRet = ENDBIT_ERROR; break;
		case 120: if (length == 1) ret = this->pCanShm->AccelerationPedalOverride; else funcRet = ENDBIT_ERROR; break;
		case 121: if (length == 1) ret = this->pCanShm->HCU_KickdownReq; else funcRet = ENDBIT_ERROR; break;
		case 124: if (length == 2) ret = this->pCanShm->HCU_ParkRequest; else funcRet = ENDBIT_ERROR; break;
		case 126: if (length == 2) ret = this->pCanShm->HCU_BrakePedalSt; else funcRet = ENDBIT_ERROR; break;
		case 128: if (length == 7) ret = this->pCanShm->FanpwmFeedback; else funcRet = ENDBIT_ERROR; break;
		case 136: if (length == 1) ret = this->pCanShm->ConditionACON; else funcRet = ENDBIT_ERROR; break;
		case 142: if (length == 2) ret = this->pCanShm->RemoteConditionACOn; else funcRet = ENDBIT_ERROR; break;
		case 144: if (length == 1) ret = this->pCanShm->HCU_BrakeLightCtrlCmd; else funcRet = ENDBIT_ERROR; break;
		case 148: if (length == 12) ret = this->pCanShm->IndicatedDriverTorq_FrontAxle; else funcRet = ENDBIT_ERROR; break;
		case 160: if (length == 3) ret = this->pCanShm->WorkingMode; else funcRet = ENDBIT_ERROR; break;
		case 168: if (length == 4) ret = this->pCanShm->HCU_VehicleOperatingMode; else funcRet = ENDBIT_ERROR; break;
		case 172: if (length == 2) ret = this->pCanShm->HCU_EVReady; else funcRet = ENDBIT_ERROR; break;
		case 174: if (length == 2) ret = this->pCanShm->HCU_HVReady; else funcRet = ENDBIT_ERROR; break;
		case 184: if (length == 16) ret = this->pCanShm->HCU_MCU1TMSpeed; else funcRet = ENDBIT_ERROR; break;
		case 200: if (length == 14) ret = this->pCanShm->HCU_FrontWheelActTorque; else funcRet = ENDBIT_ERROR; break;
		case 214: if (length == 1) ret = this->pCanShm->HCU_FrontWheelActTorqueSt; else funcRet = ENDBIT_ERROR; break;
		case 216: if (length == 13) ret = this->pCanShm->HCU_FrontWheelMaxDriveTorque; else funcRet = ENDBIT_ERROR; break;
		case 229: if (length == 1) ret = this->pCanShm->HCU_FrontWheelMaxDriveTorqueSt; else funcRet = ENDBIT_ERROR; break;
		case 232: if (length == 13) ret = this->pCanShm->HCU_FrontWheelMaxBrakeRegTorque; else funcRet = ENDBIT_ERROR; break;
		case 245: if (length == 1) ret = this->pCanShm->HCU_FrWheelMaxBrakeRegTorqueSt; else funcRet = ENDBIT_ERROR; break;
		case 248: if (length == 4) ret = this->pCanShm->ActualGear; else funcRet = ENDBIT_ERROR; break;
		case 256: if (length == 4) ret = this->pCanShm->TargetGear; else funcRet = ENDBIT_ERROR; break;
		case 260: if (length == 12) ret = this->pCanShm->HCU_FrontWheelBrakeRegTorque; else funcRet = ENDBIT_ERROR; break;
		case 272: if (length == 1) ret = this->pCanShm->HCU_FrontWheelBrakeRegTorqueSt; else funcRet = ENDBIT_ERROR; break;
		case 280: if (length == 8) ret = this->pCanShm->Status_D_EWP_ActualSpeed; else funcRet = ENDBIT_ERROR; break;
		case 288: if (length == 8) ret = this->pCanShm->Status_E_EWP_ActualSpeed; else funcRet = ENDBIT_ERROR; break;
		case 296: if (length == 8) ret = this->pCanShm->BCMV1PosRes; else funcRet = ENDBIT_ERROR; break;
		case 304: if (length == 10) ret = this->pCanShm->HctvStsVlvPosn; else funcRet = ENDBIT_ERROR; break;
		case 320: if (length == 8) ret = this->pCanShm->AGM1_ActualPosition; else funcRet = ENDBIT_ERROR; break;
		case 328: if (length == 8) ret = this->pCanShm->AGM2_ActualPosition; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case HCU_PT_2: { 
		switch(startBit)
		{
		case 0: if (length == 8) ret = this->pCanShm->Checksum_HCU_PT_2; else funcRet = ENDBIT_ERROR; break;
		case 8: if (length == 4) ret = this->pCanShm->LiveCounter_HCU_PT_2; else funcRet = ENDBIT_ERROR; break;
		case 16: if (length == 16) ret = this->pCanShm->HCU_DriverTorq_FrontWheel; else funcRet = ENDBIT_ERROR; break;
		case 32: if (length == 1) ret = this->pCanShm->ACCTorqueResponseSt; else funcRet = ENDBIT_ERROR; break;
		case 34: if (length == 2) ret = this->pCanShm->CruiseControlSt; else funcRet = ENDBIT_ERROR; break;
		case 40: if (length == 8) ret = this->pCanShm->HCU_GradientAccelerationPedal; else funcRet = ENDBIT_ERROR; break;
		case 52: if (length == 4) ret = this->pCanShm->HCU_ShiftTipInfo; else funcRet = ENDBIT_ERROR; break;
		case 61: if (length == 1) ret = this->pCanShm->LeverIntervention_ACM; else funcRet = ENDBIT_ERROR; break;
		case 72: if (length == 1) ret = this->pCanShm->ACM_ResponseAPA; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case HCU_PT_3: { 
		switch(startBit)
		{
		case 0: if (length == 8) ret = this->pCanShm->Checksum_HCU_PT_3; else funcRet = ENDBIT_ERROR; break;
		case 8: if (length == 4) ret = this->pCanShm->LiveCounter_HCU_PT_3; else funcRet = ENDBIT_ERROR; break;
		case 16: if (length == 8) ret = this->pCanShm->CruiseSpeedSetting; else funcRet = ENDBIT_ERROR; break;
		case 24: if (length == 3) ret = this->pCanShm->RemoteConditionACOn_Tips; else funcRet = ENDBIT_ERROR; break;
		case 27: if (length == 1) ret = this->pCanShm->HCU_FactoryMode; else funcRet = ENDBIT_ERROR; break;
		case 28: if (length == 4) ret = this->pCanShm->ChargerStatus; else funcRet = ENDBIT_ERROR; break;
		case 32: if (length == 4) ret = this->pCanShm->ChargeConnectStatus; else funcRet = ENDBIT_ERROR; break;
		case 36: if (length == 12) ret = this->pCanShm->RemainingDriveDistance; else funcRet = ENDBIT_ERROR; break;
		case 48: if (length == 2) ret = this->pCanShm->HCU_Status; else funcRet = ENDBIT_ERROR; break;
		case 50: if (length == 1) ret = this->pCanShm->InterlockSystemFault; else funcRet = ENDBIT_ERROR; break;
		case 51: if (length == 1) ret = this->pCanShm->extremeEnergySavingSt; else funcRet = ENDBIT_ERROR; break;
		case 52: if (length == 1) ret = this->pCanShm->HCU_BatteryPackCoolStatus; else funcRet = ENDBIT_ERROR; break;
		case 53: if (length == 3) ret = this->pCanShm->HCU_PreheatOrCoolRequest; else funcRet = ENDBIT_ERROR; break;
		case 56: if (length == 1) ret = this->pCanShm->RemainingDriveDistanceSetResult; else funcRet = ENDBIT_ERROR; break;
		case 57: if (length == 2) ret = this->pCanShm->HCU_HybridMode; else funcRet = ENDBIT_ERROR; break;
		case 60: if (length == 2) ret = this->pCanShm->HCU_EngineParkingChargeSt; else funcRet = ENDBIT_ERROR; break;
		case 62: if (length == 1) ret = this->pCanShm->HCU_EngyRecovAvailableSt; else funcRet = ENDBIT_ERROR; break;
		case 64: if (length == 8) ret = this->pCanShm->OutputPowerPercent; else funcRet = ENDBIT_ERROR; break;
		case 72: if (length == 2) ret = this->pCanShm->HCU_BatteryHeatingStatus; else funcRet = ENDBIT_ERROR; break;
		case 74: if (length == 2) ret = this->pCanShm->BatteryPackCoolRequest; else funcRet = ENDBIT_ERROR; break;
		case 77: if (length == 11) ret = this->pCanShm->HCU_OutputPower; else funcRet = ENDBIT_ERROR; break;
		case 98: if (length == 1) ret = this->pCanShm->HCU_VehicleStartLimitStatus; else funcRet = ENDBIT_ERROR; break;
		case 100: if (length == 4) ret = this->pCanShm->HCU_PowerSystemFaultWarning; else funcRet = ENDBIT_ERROR; break;
		case 104: if (length == 1) ret = this->pCanShm->HCU_ChargeSystemError; else funcRet = ENDBIT_ERROR; break;
		case 106: if (length == 2) ret = this->pCanShm->HCU_EVReadyOperateTip; else funcRet = ENDBIT_ERROR; break;
		case 110: if (length == 1) ret = this->pCanShm->BatteryPackErrorStatus; else funcRet = ENDBIT_ERROR; break;
		case 111: if (length == 1) ret = this->pCanShm->TMErrorStatus; else funcRet = ENDBIT_ERROR; break;
		case 112: if (length == 1) ret = this->pCanShm->TMTemperatureWarning; else funcRet = ENDBIT_ERROR; break;
		case 113: if (length == 1) ret = this->pCanShm->NoReachLimitContinueChargeSt; else funcRet = ENDBIT_ERROR; break;
		case 124: if (length == 2) ret = this->pCanShm->BatterySOCWarning; else funcRet = ENDBIT_ERROR; break;
		case 126: if (length == 1) ret = this->pCanShm->BatteryPackTemperatureWarning; else funcRet = ENDBIT_ERROR; break;
		case 128: if (length == 3) ret = this->pCanShm->SmallBatChgReqFeedback; else funcRet = ENDBIT_ERROR; break;
		case 131: if (length == 1) ret = this->pCanShm->DrivePowerLimitWarning; else funcRet = ENDBIT_ERROR; break;
		case 132: if (length == 1) ret = this->pCanShm->IGOFFTimingChargingTip; else funcRet = ENDBIT_ERROR; break;
		case 136: if (length == 13) ret = this->pCanShm->InstantPower; else funcRet = ENDBIT_ERROR; break;
		case 149: if (length == 13) ret = this->pCanShm->AveragePower; else funcRet = ENDBIT_ERROR; break;
		case 162: if (length == 1) ret = this->pCanShm->HCU_PTC1HeatRequest; else funcRet = ENDBIT_ERROR; break;
		case 163: if (length == 13) ret = this->pCanShm->AC_PTCPowerRequest; else funcRet = ENDBIT_ERROR; break;
		case 176: if (length == 3) ret = this->pCanShm->HU_EngyRecovGradeState; else funcRet = ENDBIT_ERROR; break;
		case 180: if (length == 1) ret = this->pCanShm->HU_CreepingSwitchState; else funcRet = ENDBIT_ERROR; break;
		case 181: if (length == 1) ret = this->pCanShm->VCU_TrailerModeState; else funcRet = ENDBIT_ERROR; break;
		case 184: if (length == 8) ret = this->pCanShm->HCU_TargetBatterySOC; else funcRet = ENDBIT_ERROR; break;
		case 192: if (length == 1) ret = this->pCanShm->EnergyFlowEngineToWheel; else funcRet = ENDBIT_ERROR; break;
		case 193: if (length == 2) ret = this->pCanShm->EnergyFlowEngineToBattery; else funcRet = ENDBIT_ERROR; break;
		case 195: if (length == 2) ret = this->pCanShm->EnergyFlowTm1ToBattery; else funcRet = ENDBIT_ERROR; break;
		case 197: if (length == 1) ret = this->pCanShm->TMHeatSt; else funcRet = ENDBIT_ERROR; break;
		case 200: if (length == 8) ret = this->pCanShm->RemainingEVDriveDistance; else funcRet = ENDBIT_ERROR; break;
		case 208: if (length == 8) ret = this->pCanShm->ActualTMHeatPower; else funcRet = ENDBIT_ERROR; break;
		case 216: if (length == 7) ret = this->pCanShm->DischargingLimit; else funcRet = ENDBIT_ERROR; break;
		case 224: if (length == 7) ret = this->pCanShm->ChargingLimit; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case HU_1: { 
		switch(startBit)
		{
		case 0: if (length == 8) ret = this->pCanShm->Checksum_HU_1; else funcRet = ENDBIT_ERROR; break;
		case 8: if (length == 4) ret = this->pCanShm->LiveCounter_HU_1; else funcRet = ENDBIT_ERROR; break;
		case 13: if (length == 3) ret = this->pCanShm->LockLightSignalSet; else funcRet = ENDBIT_ERROR; break;
		case 16: if (length == 2) ret = this->pCanShm->FCWFunctionReq; else funcRet = ENDBIT_ERROR; break;
		case 18: if (length == 2) ret = this->pCanShm->FCWSensitivitySet; else funcRet = ENDBIT_ERROR; break;
		case 20: if (length == 2) ret = this->pCanShm->AEBFunctionReq; else funcRet = ENDBIT_ERROR; break;
		case 22: if (length == 2) ret = this->pCanShm->RCTAFunctionReq; else funcRet = ENDBIT_ERROR; break;
		case 24: if (length == 2) ret = this->pCanShm->LDWSensitivitySet; else funcRet = ENDBIT_ERROR; break;
		case 26: if (length == 2) ret = this->pCanShm->LDW_LDPModeSet; else funcRet = ENDBIT_ERROR; break;
		case 28: if (length == 2) ret = this->pCanShm->HDCFunctionReq; else funcRet = ENDBIT_ERROR; break;
		case 30: if (length == 2) ret = this->pCanShm->ISAFunctionReq; else funcRet = ENDBIT_ERROR; break;
		case 32: if (length == 2) ret = this->pCanShm->LCWFunctionReq; else funcRet = ENDBIT_ERROR; break;
		case 34: if (length == 2) ret = this->pCanShm->DOWFunctionReq; else funcRet = ENDBIT_ERROR; break;
		case 36: if (length == 2) ret = this->pCanShm->RCWFunctionReq; else funcRet = ENDBIT_ERROR; break;
		case 38: if (length == 2) ret = this->pCanShm->PDCFunctionReq; else funcRet = ENDBIT_ERROR; break;
		case 40: if (length == 2) ret = this->pCanShm->InsideLightEnableReq; else funcRet = ENDBIT_ERROR; break;
		case 44: if (length == 2) ret = this->pCanShm->FragranceIndividualSet; else funcRet = ENDBIT_ERROR; break;
		case 46: if (length == 2) ret = this->pCanShm->DOWSpeechSoundsFunctionReq; else funcRet = ENDBIT_ERROR; break;
		case 48: if (length == 2) ret = this->pCanShm->EPBAutoLockFunctionReq; else funcRet = ENDBIT_ERROR; break;
		case 50: if (length == 2) ret = this->pCanShm->ESCFunctionReq; else funcRet = ENDBIT_ERROR; break;
		case 54: if (length == 2) ret = this->pCanShm->MirrorIntPivotOutFuncSet_L; else funcRet = ENDBIT_ERROR; break;
		case 58: if (length == 2) ret = this->pCanShm->DoorswitchinsidelightSet; else funcRet = ENDBIT_ERROR; break;
		case 60: if (length == 2) ret = this->pCanShm->RearMirrorFoldFunctionSet; else funcRet = ENDBIT_ERROR; break;
		case 62: if (length == 2) ret = this->pCanShm->PLGFunctionReq; else funcRet = ENDBIT_ERROR; break;
		case 64: if (length == 2) ret = this->pCanShm->NearCarUnlockFunSet; else funcRet = ENDBIT_ERROR; break;
		case 66: if (length == 2) ret = this->pCanShm->LeaveCarLockFunSet; else funcRet = ENDBIT_ERROR; break;
		case 70: if (length == 2) ret = this->pCanShm->WelcomelightSet; else funcRet = ENDBIT_ERROR; break;
		case 72: if (length == 2) ret = this->pCanShm->LeaveCarItemRemindSet; else funcRet = ENDBIT_ERROR; break;
		case 74: if (length == 2) ret = this->pCanShm->SteeringWheelHeatReq; else funcRet = ENDBIT_ERROR; break;
		case 76: if (length == 2) ret = this->pCanShm->AutoDefogSet; else funcRet = ENDBIT_ERROR; break;
		case 78: if (length == 2) ret = this->pCanShm->VehUnlkNVentilationSet; else funcRet = ENDBIT_ERROR; break;
		case 80: if (length == 2) ret = this->pCanShm->VentilationFuncByRMKeySet; else funcRet = ENDBIT_ERROR; break;
		case 82: if (length == 2) ret = this->pCanShm->ACSelfDryingSet; else funcRet = ENDBIT_ERROR; break;
		case 84: if (length == 2) ret = this->pCanShm->AVSFunctionReq; else funcRet = ENDBIT_ERROR; break;
		case 88: if (length == 2) ret = this->pCanShm->TiredRemindSet; else funcRet = ENDBIT_ERROR; break;
		case 90: if (length == 2) ret = this->pCanShm->TiredSensitivitySet; else funcRet = ENDBIT_ERROR; break;
		case 92: if (length == 1) ret = this->pCanShm->TirePressureReset; else funcRet = ENDBIT_ERROR; break;
		case 96: if (length == 1) ret = this->pCanShm->LeftMirrorPivotOutPosConfirm; else funcRet = ENDBIT_ERROR; break;
		case 97: if (length == 3) ret = this->pCanShm->LeavehomeFunctionSet; else funcRet = ENDBIT_ERROR; break;
		case 100: if (length == 1) ret = this->pCanShm->RightMirrorPivotOutPosConfirm; else funcRet = ENDBIT_ERROR; break;
		case 104: if (length == 2) ret = this->pCanShm->UnlockEntryModeSet; else funcRet = ENDBIT_ERROR; break;
		case 106: if (length == 2) ret = this->pCanShm->RearBeltWarningFunctionSet; else funcRet = ENDBIT_ERROR; break;
		case 108: if (length == 1) ret = this->pCanShm->ECOModeSwitch; else funcRet = ENDBIT_ERROR; break;
		case 109: if (length == 3) ret = this->pCanShm->ControlVehicleKeyIDSet; else funcRet = ENDBIT_ERROR; break;
		case 112: if (length == 2) ret = this->pCanShm->AutoUnlockModeSet; else funcRet = ENDBIT_ERROR; break;
		case 114: if (length == 2) ret = this->pCanShm->HU_EngineParkingChargeReq; else funcRet = ENDBIT_ERROR; break;
		case 116: if (length == 2) ret = this->pCanShm->CarLockWindowsCloseFunSet; else funcRet = ENDBIT_ERROR; break;
		case 118: if (length == 2) ret = this->pCanShm->CenterLockSwitchReq; else funcRet = ENDBIT_ERROR; break;
		case 120: if (length == 1) ret = this->pCanShm->ACAutoFunctionReq; else funcRet = ENDBIT_ERROR; break;
		case 121: if (length == 1) ret = this->pCanShm->ACPowerReq; else funcRet = ENDBIT_ERROR; break;
		case 122: if (length == 6) ret = this->pCanShm->TempAdjReq_Left; else funcRet = ENDBIT_ERROR; break;
		case 128: if (length == 6) ret = this->pCanShm->TempAdjReq_Right; else funcRet = ENDBIT_ERROR; break;
		case 134: if (length == 1) ret = this->pCanShm->ACCompressorFunctionReq; else funcRet = ENDBIT_ERROR; break;
		case 135: if (length == 1) ret = this->pCanShm->ACDefFunctionReq; else funcRet = ENDBIT_ERROR; break;
		case 136: if (length == 4) ret = this->pCanShm->BlowLevelFunctionSet; else funcRet = ENDBIT_ERROR; break;
		case 140: if (length == 1) ret = this->pCanShm->ACSYNCFunctionReq; else funcRet = ENDBIT_ERROR; break;
		case 141: if (length == 1) ret = this->pCanShm->FRSRECSwitchReq; else funcRet = ENDBIT_ERROR; break;
		case 142: if (length == 1) ret = this->pCanShm->RearWshldHeatSwitchReq; else funcRet = ENDBIT_ERROR; break;
		case 143: if (length == 1) ret = this->pCanShm->FrontWshldHeatSwitchReq; else funcRet = ENDBIT_ERROR; break;
		case 144: if (length == 2) ret = this->pCanShm->ACIntPurFuncReq; else funcRet = ENDBIT_ERROR; break;
		case 146: if (length == 1) ret = this->pCanShm->ExtremeColdReq; else funcRet = ENDBIT_ERROR; break;
		case 147: if (length == 1) ret = this->pCanShm->ExtremeHotReq; else funcRet = ENDBIT_ERROR; break;
		case 148: if (length == 1) ret = this->pCanShm->ACEcoModeReq; else funcRet = ENDBIT_ERROR; break;
		case 149: if (length == 3) ret = this->pCanShm->BlowModeSwitchReq; else funcRet = ENDBIT_ERROR; break;
		case 152: if (length == 2) ret = this->pCanShm->ClockSynSet; else funcRet = ENDBIT_ERROR; break;
		case 154: if (length == 2) ret = this->pCanShm->ClockDisplayFormatSet; else funcRet = ENDBIT_ERROR; break;
		case 156: if (length == 1) ret = this->pCanShm->ACFilterReplacementReset; else funcRet = ENDBIT_ERROR; break;
		case 157: if (length == 3) ret = this->pCanShm->Li8LevelAdjCmd_HU; else funcRet = ENDBIT_ERROR; break;
		case 160: if (length == 6) ret = this->pCanShm->SounderVolume; else funcRet = ENDBIT_ERROR; break;
		case 166: if (length == 1) ret = this->pCanShm->PreviousICMode; else funcRet = ENDBIT_ERROR; break;
		case 167: if (length == 1) ret = this->pCanShm->NextICMode; else funcRet = ENDBIT_ERROR; break;
		case 168: if (length == 1) ret = this->pCanShm->TPMSResetRequest; else funcRet = ENDBIT_ERROR; break;
		case 169: if (length == 1) ret = this->pCanShm->PowerSt_HU; else funcRet = ENDBIT_ERROR; break;
		case 170: if (length == 3) ret = this->pCanShm->CDCModeSet; else funcRet = ENDBIT_ERROR; break;
		case 173: if (length == 2) ret = this->pCanShm->LuggageAutoUnlockFunSet; else funcRet = ENDBIT_ERROR; break;
		case 175: if (length == 1) ret = this->pCanShm->HU_HighpressureTankPortOpenReq; else funcRet = ENDBIT_ERROR; break;
		case 176: if (length == 2) ret = this->pCanShm->ComfortParkFuncReq; else funcRet = ENDBIT_ERROR; break;
		case 182: if (length == 2) ret = this->pCanShm->IntelligentAirOutletSet; else funcRet = ENDBIT_ERROR; break;
		case 184: if (length == 2) ret = this->pCanShm->EasyInOutFunSet_DSCU; else funcRet = ENDBIT_ERROR; break;
		case 186: if (length == 4) ret = this->pCanShm->AutoACModeFunSet; else funcRet = ENDBIT_ERROR; break;
		case 190: if (length == 7) ret = this->pCanShm->SSMSlidePositionReq; else funcRet = ENDBIT_ERROR; break;
		case 209: if (length == 3) ret = this->pCanShm->UnlockLightSignalSet; else funcRet = ENDBIT_ERROR; break;
		case 213: if (length == 1) ret = this->pCanShm->SSMSlideCloseButton; else funcRet = ENDBIT_ERROR; break;
		case 214: if (length == 1) ret = this->pCanShm->RetrieveUserConfigCmd1; else funcRet = ENDBIT_ERROR; break;
		case 216: if (length == 5) ret = this->pCanShm->HourInfo_SubscribeStart1; else funcRet = ENDBIT_ERROR; break;
		case 221: if (length == 3) ret = this->pCanShm->AtmLightModeSet; else funcRet = ENDBIT_ERROR; break;
		case 224: if (length == 6) ret = this->pCanShm->MinuteInfo_SubscribeStart1; else funcRet = ENDBIT_ERROR; break;
		case 232: if (length == 5) ret = this->pCanShm->HourInfo_SubscribeStop1; else funcRet = ENDBIT_ERROR; break;
		case 237: if (length == 2) ret = this->pCanShm->SDWFunctionReq; else funcRet = ENDBIT_ERROR; break;
		case 239: if (length == 1) ret = this->pCanShm->AtmLightFlashFrequencySet; else funcRet = ENDBIT_ERROR; break;
		case 240: if (length == 6) ret = this->pCanShm->MinuteInfo_SubscribeStop1; else funcRet = ENDBIT_ERROR; break;
		case 246: if (length == 2) ret = this->pCanShm->SACCFunSet; else funcRet = ENDBIT_ERROR; break;
		case 248: if (length == 2) ret = this->pCanShm->APAFunctionReq; else funcRet = ENDBIT_ERROR; break;
		case 250: if (length == 2) ret = this->pCanShm->PSCFunctionReq; else funcRet = ENDBIT_ERROR; break;
		case 252: if (length == 2) ret = this->pCanShm->APAConfirm; else funcRet = ENDBIT_ERROR; break;
		case 254: if (length == 1) ret = this->pCanShm->APASwitchSt; else funcRet = ENDBIT_ERROR; break;
		case 255: if (length == 1) ret = this->pCanShm->PDCAutoActiveReq; else funcRet = ENDBIT_ERROR; break;
		case 256: if (length == 8) ret = this->pCanShm->VehicleModuleInvisible; else funcRet = ENDBIT_ERROR; break;
		case 264: if (length == 2) ret = this->pCanShm->HWAFunctionReq; else funcRet = ENDBIT_ERROR; break;
		case 266: if (length == 2) ret = this->pCanShm->ELKreFunctionReq; else funcRet = ENDBIT_ERROR; break;
		case 268: if (length == 2) ret = this->pCanShm->ASLFunctionReq; else funcRet = ENDBIT_ERROR; break;
		case 270: if (length == 2) ret = this->pCanShm->TSRFunctionReq; else funcRet = ENDBIT_ERROR; break;
		case 272: if (length == 2) ret = this->pCanShm->FCTAFunctionReq; else funcRet = ENDBIT_ERROR; break;
		case 274: if (length == 1) ret = this->pCanShm->PDC_AVM_Button; else funcRet = ENDBIT_ERROR; break;
		case 275: if (length == 1) ret = this->pCanShm->AtmLightFunctionReq_HU; else funcRet = ENDBIT_ERROR; break;
		case 276: if (length == 2) ret = this->pCanShm->AtmLightAutoOffFuncSet; else funcRet = ENDBIT_ERROR; break;
		case 278: if (length == 2) ret = this->pCanShm->AtmLightIndividualSet; else funcRet = ENDBIT_ERROR; break;
		case 280: if (length == 8) ret = this->pCanShm->AtmLightBrightnessAdj_HU; else funcRet = ENDBIT_ERROR; break;
		case 288: if (length == 8) ret = this->pCanShm->AtmLightColorSet_HU_R; else funcRet = ENDBIT_ERROR; break;
		case 296: if (length == 8) ret = this->pCanShm->AtmLightColorSet_HU_G; else funcRet = ENDBIT_ERROR; break;
		case 304: if (length == 8) ret = this->pCanShm->AtmLightColorSet_HU_B; else funcRet = ENDBIT_ERROR; break;
		case 312: if (length == 8) ret = this->pCanShm->VehicleBackLightBrightness; else funcRet = ENDBIT_ERROR; break;
		case 320: if (length == 8) ret = this->pCanShm->BrightnessAdj_SLEL; else funcRet = ENDBIT_ERROR; break;
		case 328: if (length == 2) ret = this->pCanShm->LEDsCmd_SLEL; else funcRet = ENDBIT_ERROR; break;
		case 332: if (length == 2) ret = this->pCanShm->FogLight_RearFunctionReq; else funcRet = ENDBIT_ERROR; break;
		case 336: if (length == 8) ret = this->pCanShm->LCDBackLightBrightness; else funcRet = ENDBIT_ERROR; break;
		case 344: if (length == 1) ret = this->pCanShm->IVI_OTAcontrol; else funcRet = ENDBIT_ERROR; break;
		case 345: if (length == 3) ret = this->pCanShm->ExteriorLightSwitchReq; else funcRet = ENDBIT_ERROR; break;
		case 348: if (length == 1) ret = this->pCanShm->ExteriorLightAutoReq; else funcRet = ENDBIT_ERROR; break;
		case 349: if (length == 1) ret = this->pCanShm->ExteriorLightOffReq; else funcRet = ENDBIT_ERROR; break;
		case 350: if (length == 2) ret = this->pCanShm->FrontCarStartAlertFunSet; else funcRet = ENDBIT_ERROR; break;
		case 352: if (length == 2) ret = this->pCanShm->AtmLightFrontStripReq; else funcRet = ENDBIT_ERROR; break;
		case 354: if (length == 2) ret = this->pCanShm->LogoLightReq; else funcRet = ENDBIT_ERROR; break;
		case 356: if (length == 2) ret = this->pCanShm->EasyInOutFunSet_PSCU; else funcRet = ENDBIT_ERROR; break;
		case 358: if (length == 2) ret = this->pCanShm->OMS_PassengerSeatOccupySt; else funcRet = ENDBIT_ERROR; break;
		case 360: if (length == 8) ret = this->pCanShm->HU_TargetBatterySOCSet; else funcRet = ENDBIT_ERROR; break;
		case 368: if (length == 2) ret = this->pCanShm->OMS_SeatOccupySt_RL; else funcRet = ENDBIT_ERROR; break;
		case 370: if (length == 2) ret = this->pCanShm->OMS_SeatOccupySt_RM; else funcRet = ENDBIT_ERROR; break;
		case 372: if (length == 2) ret = this->pCanShm->OMS_SeatOccupySt_RR; else funcRet = ENDBIT_ERROR; break;
		case 374: if (length == 2) ret = this->pCanShm->HU_FindLightReq; else funcRet = ENDBIT_ERROR; break;
		case 376: if (length == 2) ret = this->pCanShm->HU_StealthLightReq; else funcRet = ENDBIT_ERROR; break;
		case 378: if (length == 2) ret = this->pCanShm->OMS_DriverSeatOccupySt; else funcRet = ENDBIT_ERROR; break;
		case 380: if (length == 1) ret = this->pCanShm->WorkingSt_OMS; else funcRet = ENDBIT_ERROR; break;
		case 381: if (length == 11) ret = this->pCanShm->IVI_SoCTemp; else funcRet = ENDBIT_ERROR; break;
		case 392: if (length == 11) ret = this->pCanShm->IVI_PMICTemp; else funcRet = ENDBIT_ERROR; break;
		case 408: if (length == 11) ret = this->pCanShm->IVI_DDRTemp; else funcRet = ENDBIT_ERROR; break;
		case 424: if (length == 11) ret = this->pCanShm->IVI_UFSTemp; else funcRet = ENDBIT_ERROR; break;
		case 435: if (length == 1) ret = this->pCanShm->OMS_ChildLeft; else funcRet = ENDBIT_ERROR; break;
		case 436: if (length == 2) ret = this->pCanShm->ChargeAVASSet; else funcRet = ENDBIT_ERROR; break;
		case 438: if (length == 2) ret = this->pCanShm->MirrorIntPivotOutFuncSet_R; else funcRet = ENDBIT_ERROR; break;
		case 440: if (length == 11) ret = this->pCanShm->IVI_InnerAmplifierTemp; else funcRet = ENDBIT_ERROR; break;
		case 451: if (length == 1) ret = this->pCanShm->OMS_ErrorStatus; else funcRet = ENDBIT_ERROR; break;
		case 452: if (length == 2) ret = this->pCanShm->OMS_SeatBeltWarning_Driver; else funcRet = ENDBIT_ERROR; break;
		case 454: if (length == 2) ret = this->pCanShm->OMS_SeatBeltWarning_Passenger; else funcRet = ENDBIT_ERROR; break;
		case 456: if (length == 2) ret = this->pCanShm->OMS_SeatBeltWarning_RL; else funcRet = ENDBIT_ERROR; break;
		case 458: if (length == 2) ret = this->pCanShm->OMS_SeatBeltWarning_RM; else funcRet = ENDBIT_ERROR; break;
		case 460: if (length == 2) ret = this->pCanShm->OMS_SeatBeltWarning_RR; else funcRet = ENDBIT_ERROR; break;
		case 462: if (length == 1) ret = this->pCanShm->OMS_ItemLeft; else funcRet = ENDBIT_ERROR; break;
		case 463: if (length == 1) ret = this->pCanShm->OMS_PetLeft; else funcRet = ENDBIT_ERROR; break;
		case 464: if (length == 2) ret = this->pCanShm->ChildSafeLockCmd_L_Door; else funcRet = ENDBIT_ERROR; break;
		case 466: if (length == 2) ret = this->pCanShm->ChildSafeLockCmd_R_Door; else funcRet = ENDBIT_ERROR; break;
		case 468: if (length == 2) ret = this->pCanShm->ChildSafeLockFunSet_L_Win; else funcRet = ENDBIT_ERROR; break;
		case 470: if (length == 2) ret = this->pCanShm->ChildSafeLockFunSet_R_Win; else funcRet = ENDBIT_ERROR; break;
		case 472: if (length == 7) ret = this->pCanShm->PLG_MemoryPositionSet; else funcRet = ENDBIT_ERROR; break;
		case 480: if (length == 7) ret = this->pCanShm->HU_FLWinPosReq; else funcRet = ENDBIT_ERROR; break;
		case 488: if (length == 7) ret = this->pCanShm->HU_FRWinPosReq; else funcRet = ENDBIT_ERROR; break;
		case 496: if (length == 7) ret = this->pCanShm->HU_RLWinPosReq; else funcRet = ENDBIT_ERROR; break;
		case 503: if (length == 1) ret = this->pCanShm->IncognitoMode; else funcRet = ENDBIT_ERROR; break;
		case 504: if (length == 7) ret = this->pCanShm->HU_RRWinPosReq; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case HU_2: { 
		switch(startBit)
		{
		case 0: if (length == 8) ret = this->pCanShm->Checksum_HU_2; else funcRet = ENDBIT_ERROR; break;
		case 8: if (length == 4) ret = this->pCanShm->LiveCounter_HU_2; else funcRet = ENDBIT_ERROR; break;
		case 16: if (length == 2) ret = this->pCanShm->WarningCmd_Tired; else funcRet = ENDBIT_ERROR; break;
		case 19: if (length == 1) ret = this->pCanShm->WarningCmd_Smoking; else funcRet = ENDBIT_ERROR; break;
		case 20: if (length == 1) ret = this->pCanShm->WarningCmd_Phone; else funcRet = ENDBIT_ERROR; break;
		case 21: if (length == 3) ret = this->pCanShm->DSM_MovementCmd; else funcRet = ENDBIT_ERROR; break;
		case 24: if (length == 1) ret = this->pCanShm->WorkingSt_DSM; else funcRet = ENDBIT_ERROR; break;
		case 25: if (length == 1) ret = this->pCanShm->ErrorSt_DSM; else funcRet = ENDBIT_ERROR; break;
		case 30: if (length == 2) ret = this->pCanShm->WarningCmd_Distraction; else funcRet = ENDBIT_ERROR; break;
		case 32: if (length == 8) ret = this->pCanShm->ORM_HorizontalPositionDataSet; else funcRet = ENDBIT_ERROR; break;
		case 40: if (length == 8) ret = this->pCanShm->ORM_VerticalPositionDataSet; else funcRet = ENDBIT_ERROR; break;
		case 80: if (length == 3) ret = this->pCanShm->HU_HCUIndividualModeSet_Accel; else funcRet = ENDBIT_ERROR; break;
		case 83: if (length == 3) ret = this->pCanShm->HU_HCUIndividualModeSet_SlipEnerRec; else funcRet = ENDBIT_ERROR; break;
		case 86: if (length == 2) ret = this->pCanShm->RemainingDriveDistanceSet; else funcRet = ENDBIT_ERROR; break;
		case 88: if (length == 8) ret = this->pCanShm->CruiseSpeedSettingC; else funcRet = ENDBIT_ERROR; break;
		case 96: if (length == 4) ret = this->pCanShm->SpeedLimitSet; else funcRet = ENDBIT_ERROR; break;
		case 108: if (length == 2) ret = this->pCanShm->HU_ChargingCmd; else funcRet = ENDBIT_ERROR; break;
		case 110: if (length == 1) ret = this->pCanShm->NoReachLimitContinueChargeSet; else funcRet = ENDBIT_ERROR; break;
		case 111: if (length == 1) ret = this->pCanShm->ChargingHeatSet; else funcRet = ENDBIT_ERROR; break;
		case 112: if (length == 1) ret = this->pCanShm->ACChargingPortUnlockRequest_HU; else funcRet = ENDBIT_ERROR; break;
		case 116: if (length == 1) ret = this->pCanShm->TempControlButtom; else funcRet = ENDBIT_ERROR; break;
		case 117: if (length == 3) ret = this->pCanShm->HU_EngyRecovGradeCmd; else funcRet = ENDBIT_ERROR; break;
		case 120: if (length == 2) ret = this->pCanShm->HU_EngyRecovFuncReq; else funcRet = ENDBIT_ERROR; break;
		case 122: if (length == 2) ret = this->pCanShm->HU_AirbagReq_Passenger; else funcRet = ENDBIT_ERROR; break;
		case 124: if (length == 1) ret = this->pCanShm->HU_CreepModeCmd; else funcRet = ENDBIT_ERROR; break;
		case 125: if (length == 3) ret = this->pCanShm->HU_HybridModeSet; else funcRet = ENDBIT_ERROR; break;
		case 128: if (length == 2) ret = this->pCanShm->NS_SwitchSet; else funcRet = ENDBIT_ERROR; break;
		case 130: if (length == 2) ret = this->pCanShm->HU_NoiseSimulationFuncReq; else funcRet = ENDBIT_ERROR; break;
		case 132: if (length == 2) ret = this->pCanShm->HU_AVHFunctionReq; else funcRet = ENDBIT_ERROR; break;
		case 134: if (length == 2) ret = this->pCanShm->InstrumentLightSet; else funcRet = ENDBIT_ERROR; break;
		case 136: if (length == 3) ret = this->pCanShm->InstrucmentModeSwitch; else funcRet = ENDBIT_ERROR; break;
		case 139: if (length == 1) ret = this->pCanShm->NavChargestationSwitch; else funcRet = ENDBIT_ERROR; break;
		case 140: if (length == 4) ret = this->pCanShm->NavCurrRoadType; else funcRet = ENDBIT_ERROR; break;
		case 152: if (length == 8) ret = this->pCanShm->NavCountryCode; else funcRet = ENDBIT_ERROR; break;
		case 160: if (length == 8) ret = this->pCanShm->NavSpeedLimit; else funcRet = ENDBIT_ERROR; break;
		case 168: if (length == 2) ret = this->pCanShm->NavSpeedLimitStatus; else funcRet = ENDBIT_ERROR; break;
		case 170: if (length == 2) ret = this->pCanShm->NavSpeedLimitUnits; else funcRet = ENDBIT_ERROR; break;
		case 172: if (length == 4) ret = this->pCanShm->LanguageSet; else funcRet = ENDBIT_ERROR; break;
		case 176: if (length == 7) ret = this->pCanShm->PLGHeightReq; else funcRet = ENDBIT_ERROR; break;
		case 184: if (length == 11) ret = this->pCanShm->ScreenPressPosition_X; else funcRet = ENDBIT_ERROR; break;
		case 195: if (length == 1) ret = this->pCanShm->PositionIndividualWriteSet; else funcRet = ENDBIT_ERROR; break;
		case 196: if (length == 3) ret = this->pCanShm->ORMPositionWriteSet; else funcRet = ENDBIT_ERROR; break;
		case 200: if (length == 11) ret = this->pCanShm->ScreenPressPosition_Y; else funcRet = ENDBIT_ERROR; break;
		case 211: if (length == 2) ret = this->pCanShm->AVS_TouchEventType; else funcRet = ENDBIT_ERROR; break;
		case 213: if (length == 1) ret = this->pCanShm->AVSSt; else funcRet = ENDBIT_ERROR; break;
		case 214: if (length == 2) ret = this->pCanShm->AVSViewtype; else funcRet = ENDBIT_ERROR; break;
		case 216: if (length == 4) ret = this->pCanShm->AVSViewMode; else funcRet = ENDBIT_ERROR; break;
		case 220: if (length == 4) ret = this->pCanShm->LanguageTypeSt_AVS; else funcRet = ENDBIT_ERROR; break;
		case 224: if (length == 1) ret = this->pCanShm->AVSErrorSt; else funcRet = ENDBIT_ERROR; break;
		case 225: if (length == 1) ret = this->pCanShm->AVSCameraErrorSt_Front; else funcRet = ENDBIT_ERROR; break;
		case 226: if (length == 1) ret = this->pCanShm->AVSCameraErrorSt_Rear; else funcRet = ENDBIT_ERROR; break;
		case 227: if (length == 1) ret = this->pCanShm->AVSCameraErrorSt_Left; else funcRet = ENDBIT_ERROR; break;
		case 228: if (length == 1) ret = this->pCanShm->AVSCameraErrorSt_Right; else funcRet = ENDBIT_ERROR; break;
		case 229: if (length == 1) ret = this->pCanShm->DynamicPGSSt_AVS; else funcRet = ENDBIT_ERROR; break;
		case 230: if (length == 1) ret = this->pCanShm->MODSt_AVS; else funcRet = ENDBIT_ERROR; break;
		case 231: if (length == 1) ret = this->pCanShm->MODWarning_Front; else funcRet = ENDBIT_ERROR; break;
		case 232: if (length == 1) ret = this->pCanShm->MODWarning_Rear; else funcRet = ENDBIT_ERROR; break;
		case 233: if (length == 1) ret = this->pCanShm->AVSTurnLightFollowupFunctionSt; else funcRet = ENDBIT_ERROR; break;
		case 234: if (length == 2) ret = this->pCanShm->SwitchScreenRequest_AVS; else funcRet = ENDBIT_ERROR; break;
		case 236: if (length == 1) ret = this->pCanShm->AVSCameraBlockageSt_Front; else funcRet = ENDBIT_ERROR; break;
		case 237: if (length == 1) ret = this->pCanShm->AVSCameraBlockageSt_Rear; else funcRet = ENDBIT_ERROR; break;
		case 238: if (length == 1) ret = this->pCanShm->AVSCameraBlockageSt_Left; else funcRet = ENDBIT_ERROR; break;
		case 239: if (length == 1) ret = this->pCanShm->AVSCameraBlockageSt_Right; else funcRet = ENDBIT_ERROR; break;
		case 240: if (length == 1) ret = this->pCanShm->BlindSpotFilledFunctionInd; else funcRet = ENDBIT_ERROR; break;
		case 241: if (length == 1) ret = this->pCanShm->FoundSlotBuzzerTip; else funcRet = ENDBIT_ERROR; break;
		case 242: if (length == 1) ret = this->pCanShm->AVS_PDWarning_Front; else funcRet = ENDBIT_ERROR; break;
		case 243: if (length == 1) ret = this->pCanShm->AVS_PDWarning_Rear; else funcRet = ENDBIT_ERROR; break;
		case 244: if (length == 3) ret = this->pCanShm->AVS_AbnormalTip; else funcRet = ENDBIT_ERROR; break;
		case 248: if (length == 5) ret = this->pCanShm->OverspeedAlarmValueSet; else funcRet = ENDBIT_ERROR; break;
		case 253: if (length == 3) ret = this->pCanShm->OutsideRearMirrorPosReq; else funcRet = ENDBIT_ERROR; break;
		case 256: if (length == 1) ret = this->pCanShm->IgnitionOffButton; else funcRet = ENDBIT_ERROR; break;
		case 257: if (length == 3) ret = this->pCanShm->HU_FLseatHeatLevelSet; else funcRet = ENDBIT_ERROR; break;
		case 260: if (length == 1) ret = this->pCanShm->OutsideRearMirrorSelect; else funcRet = ENDBIT_ERROR; break;
		case 261: if (length == 3) ret = this->pCanShm->HU_FRseatHeatLevelSet; else funcRet = ENDBIT_ERROR; break;
		case 264: if (length == 2) ret = this->pCanShm->ECALLconfirmReq; else funcRet = ENDBIT_ERROR; break;
		case 266: if (length == 3) ret = this->pCanShm->HU_FLseatVentLevelSet; else funcRet = ENDBIT_ERROR; break;
		case 269: if (length == 3) ret = this->pCanShm->HU_FRseatVentLevelSet; else funcRet = ENDBIT_ERROR; break;
		case 272: if (length == 1) ret = this->pCanShm->BlueToothPhoneSt; else funcRet = ENDBIT_ERROR; break;
		case 273: if (length == 2) ret = this->pCanShm->BlueToothPhoneACReduceSet; else funcRet = ENDBIT_ERROR; break;
		case 275: if (length == 1) ret = this->pCanShm->AntiTheftTrigger; else funcRet = ENDBIT_ERROR; break;
		case 276: if (length == 2) ret = this->pCanShm->OutsideRearMirrorHeatReq; else funcRet = ENDBIT_ERROR; break;
		case 278: if (length == 2) ret = this->pCanShm->OutsideRearMirrorFoldReq; else funcRet = ENDBIT_ERROR; break;
		case 286: if (length == 2) ret = this->pCanShm->RepairWiperFunctionReq; else funcRet = ENDBIT_ERROR; break;
		case 288: if (length == 1) ret = this->pCanShm->DriveDistanceReset; else funcRet = ENDBIT_ERROR; break;
		case 289: if (length == 1) ret = this->pCanShm->Assign_Ctrl; else funcRet = ENDBIT_ERROR; break;
		case 290: if (length == 1) ret = this->pCanShm->DaytimeRunningLi8FuncReq; else funcRet = ENDBIT_ERROR; break;
		case 293: if (length == 3) ret = this->pCanShm->CountIDSelect; else funcRet = ENDBIT_ERROR; break;
		case 296: if (length == 16) ret = this->pCanShm->NavDistancetoCharge; else funcRet = ENDBIT_ERROR; break;
		case 316: if (length == 2) ret = this->pCanShm->FRSeatSmartHeatSet; else funcRet = ENDBIT_ERROR; break;
		case 318: if (length == 1) ret = this->pCanShm->FLSeatUserDefinePosMemorizeSet; else funcRet = ENDBIT_ERROR; break;
		case 319: if (length == 1) ret = this->pCanShm->FRSeatUserDefinePosMemorizeSet; else funcRet = ENDBIT_ERROR; break;
		case 320: if (length == 3) ret = this->pCanShm->HU_RLseatHeatLevelSet; else funcRet = ENDBIT_ERROR; break;
		case 323: if (length == 3) ret = this->pCanShm->HU_RRseatHeatLevelSet; else funcRet = ENDBIT_ERROR; break;
		case 326: if (length == 2) ret = this->pCanShm->LeaveCarPosTriggerConditionSet; else funcRet = ENDBIT_ERROR; break;
		case 328: if (length == 3) ret = this->pCanShm->HU_RLseatVentLevelSet; else funcRet = ENDBIT_ERROR; break;
		case 331: if (length == 3) ret = this->pCanShm->HU_RRseatVentLevelSet; else funcRet = ENDBIT_ERROR; break;
		case 334: if (length == 2) ret = this->pCanShm->PSCUCountIDSelect; else funcRet = ENDBIT_ERROR; break;
		case 336: if (length == 2) ret = this->pCanShm->ElectricSuctionDoorFunSet_FL; else funcRet = ENDBIT_ERROR; break;
		case 338: if (length == 2) ret = this->pCanShm->ElectricSuctionDoorFunSet_RL; else funcRet = ENDBIT_ERROR; break;
		case 340: if (length == 2) ret = this->pCanShm->ElectricSuctionDoorFunSet_FR; else funcRet = ENDBIT_ERROR; break;
		case 342: if (length == 2) ret = this->pCanShm->ElectricSuctionDoorFunSet_RR; else funcRet = ENDBIT_ERROR; break;
		case 368: if (length == 7) ret = this->pCanShm->CurPosDriverSeatLengthMotorSet; else funcRet = ENDBIT_ERROR; break;
		case 375: if (length == 1) ret = this->pCanShm->DriverSeatLumbarUpReq; else funcRet = ENDBIT_ERROR; break;
		case 376: if (length == 7) ret = this->pCanShm->CurPosDriverSeatHeightMotorSet; else funcRet = ENDBIT_ERROR; break;
		case 383: if (length == 1) ret = this->pCanShm->DriverSeatLumbarDownReq; else funcRet = ENDBIT_ERROR; break;
		case 384: if (length == 7) ret = this->pCanShm->CurPosDriverSeatReclineMotorSet; else funcRet = ENDBIT_ERROR; break;
		case 391: if (length == 1) ret = this->pCanShm->DriverSeatLumbarForwardReq; else funcRet = ENDBIT_ERROR; break;
		case 392: if (length == 7) ret = this->pCanShm->CurPosDriverSeatCushionMotorSet; else funcRet = ENDBIT_ERROR; break;
		case 399: if (length == 1) ret = this->pCanShm->DriverSeatLumbarBackwardReq; else funcRet = ENDBIT_ERROR; break;
		case 400: if (length == 7) ret = this->pCanShm->DriverSeatLengthMotorPosWrite; else funcRet = ENDBIT_ERROR; break;
		case 408: if (length == 7) ret = this->pCanShm->DriverSeatHeigthMotorPosWrite; else funcRet = ENDBIT_ERROR; break;
		case 416: if (length == 7) ret = this->pCanShm->CurPosPassengerSeatLengthMotorSet; else funcRet = ENDBIT_ERROR; break;
		case 423: if (length == 1) ret = this->pCanShm->PassengerSeatLumbarUpReq; else funcRet = ENDBIT_ERROR; break;
		case 424: if (length == 7) ret = this->pCanShm->CurPosPassengerSeatHeightMotorSet; else funcRet = ENDBIT_ERROR; break;
		case 431: if (length == 1) ret = this->pCanShm->PassengerSeatLumbarDownReq; else funcRet = ENDBIT_ERROR; break;
		case 432: if (length == 7) ret = this->pCanShm->CurPosPassengerSeatReclineMotorSet; else funcRet = ENDBIT_ERROR; break;
		case 439: if (length == 1) ret = this->pCanShm->PassengerSeatLumbarForwardReq; else funcRet = ENDBIT_ERROR; break;
		case 456: if (length == 7) ret = this->pCanShm->CurPosPassengerSeatLegUpDownMotorSet; else funcRet = ENDBIT_ERROR; break;
		case 463: if (length == 1) ret = this->pCanShm->PassengerSeatLumbarBackwardReq; else funcRet = ENDBIT_ERROR; break;
		case 465: if (length == 3) ret = this->pCanShm->DSCUPosUpdateReq; else funcRet = ENDBIT_ERROR; break;
		case 468: if (length == 3) ret = this->pCanShm->DSCUMemorizePosSet; else funcRet = ENDBIT_ERROR; break;
		case 471: if (length == 3) ret = this->pCanShm->PSCUMemorizePosSet; else funcRet = ENDBIT_ERROR; break;
		case 474: if (length == 2) ret = this->pCanShm->DriverPosTriggerConditionSet; else funcRet = ENDBIT_ERROR; break;
		case 476: if (length == 3) ret = this->pCanShm->DSCUPositionReq; else funcRet = ENDBIT_ERROR; break;
		case 479: if (length == 3) ret = this->pCanShm->PSCUPositionReq; else funcRet = ENDBIT_ERROR; break;
		case 496: if (length == 7) ret = this->pCanShm->HU_DischargeLimitSet; else funcRet = ENDBIT_ERROR; break;
		case 504: if (length == 7) ret = this->pCanShm->HU_ChargeLimitSet; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case HU_3: { 
		switch(startBit)
		{
		case 0: if (length == 8) ret = this->pCanShm->Checksum_HU_3; else funcRet = ENDBIT_ERROR; break;
		case 8: if (length == 4) ret = this->pCanShm->LiveCounter_HU_3; else funcRet = ENDBIT_ERROR; break;
		case 16: if (length == 8) ret = this->pCanShm->Driver_L_HorizontalPos_Req; else funcRet = ENDBIT_ERROR; break;
		case 24: if (length == 8) ret = this->pCanShm->Driver_L_VerticalPos_Req; else funcRet = ENDBIT_ERROR; break;
		case 32: if (length == 8) ret = this->pCanShm->Driver_R_HorizontalPos_Req; else funcRet = ENDBIT_ERROR; break;
		case 40: if (length == 8) ret = this->pCanShm->Driver_R_VerticalPos_Req; else funcRet = ENDBIT_ERROR; break;
		case 48: if (length == 8) ret = this->pCanShm->Passenger_L_HorizontalPos_Req; else funcRet = ENDBIT_ERROR; break;
		case 56: if (length == 8) ret = this->pCanShm->Passenger_L_VerticalPos_Req; else funcRet = ENDBIT_ERROR; break;
		case 64: if (length == 8) ret = this->pCanShm->Passenger_R_HorizontalPos_Req; else funcRet = ENDBIT_ERROR; break;
		case 72: if (length == 8) ret = this->pCanShm->Passenger_R_VerticalPos_Req; else funcRet = ENDBIT_ERROR; break;
		case 80: if (length == 3) ret = this->pCanShm->Driver_BlowMode_Req; else funcRet = ENDBIT_ERROR; break;
		case 83: if (length == 3) ret = this->pCanShm->Passenger_BlowMode_Req; else funcRet = ENDBIT_ERROR; break;
		case 100: if (length == 2) ret = this->pCanShm->Driver_L_OutletOpenCloseReq; else funcRet = ENDBIT_ERROR; break;
		case 102: if (length == 2) ret = this->pCanShm->Driver_R_OutletOpenCloseReq; else funcRet = ENDBIT_ERROR; break;
		case 104: if (length == 2) ret = this->pCanShm->Passenger_L_OutletOpenCloseReq; else funcRet = ENDBIT_ERROR; break;
		case 106: if (length == 2) ret = this->pCanShm->Passenger_R_OutletOpenCloseReq; else funcRet = ENDBIT_ERROR; break;
		case 128: if (length == 24) ret = this->pCanShm->IVI_TotalPowerConsumption; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case IBC_Diag_Req: { 
		switch(startBit)
		{
		case 504: if (length == 8) ret = this->pCanShm->IBC_Phy_Req_Data; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case IBC_Diag_Resp: { 
		switch(startBit)
		{
		case 504: if (length == 8) ret = this->pCanShm->IBC_Phy_Resp_Data; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case IC_1: { 
		switch(startBit)
		{
		case 0: if (length == 8) ret = this->pCanShm->Checksum_IC_1; else funcRet = ENDBIT_ERROR; break;
		case 8: if (length == 4) ret = this->pCanShm->LiveCounter_IC_1; else funcRet = ENDBIT_ERROR; break;
		case 16: if (length == 8) ret = this->pCanShm->FuelValue; else funcRet = ENDBIT_ERROR; break;
		case 24: if (length == 8) ret = this->pCanShm->FuelValue_unfiler; else funcRet = ENDBIT_ERROR; break;
		case 32: if (length == 1) ret = this->pCanShm->FuelValue_ShortGrould_ErrorSt; else funcRet = ENDBIT_ERROR; break;
		case 33: if (length == 1) ret = this->pCanShm->FuelValue_ShortPower_ErrorSt; else funcRet = ENDBIT_ERROR; break;
		case 34: if (length == 1) ret = this->pCanShm->FuelValue_OverRange_ErrorSt; else funcRet = ENDBIT_ERROR; break;
		case 35: if (length == 1) ret = this->pCanShm->FuelLevelWarning; else funcRet = ENDBIT_ERROR; break;
		case 36: if (length == 4) ret = this->pCanShm->FuelLevel; else funcRet = ENDBIT_ERROR; break;
		case 40: if (length == 9) ret = this->pCanShm->LongTimeFuelConsumption; else funcRet = ENDBIT_ERROR; break;
		case 49: if (length == 3) ret = this->pCanShm->TimingChargeRequest; else funcRet = ENDBIT_ERROR; break;
		case 56: if (length == 9) ret = this->pCanShm->ShortTimeFuelConsumption; else funcRet = ENDBIT_ERROR; break;
		case 65: if (length == 5) ret = this->pCanShm->OverspeedAlarmValueSt; else funcRet = ENDBIT_ERROR; break;
		case 71: if (length == 1) ret = this->pCanShm->System_ErrorSt; else funcRet = ENDBIT_ERROR; break;
		case 72: if (length == 1) ret = this->pCanShm->ClockDisplayFormatSt; else funcRet = ENDBIT_ERROR; break;
		case 73: if (length == 1) ret = this->pCanShm->ClockSynSt; else funcRet = ENDBIT_ERROR; break;
		case 74: if (length == 1) ret = this->pCanShm->Check_ACCmessage; else funcRet = ENDBIT_ERROR; break;
		case 75: if (length == 2) ret = this->pCanShm->HandParkingBrakeSt; else funcRet = ENDBIT_ERROR; break;
		case 77: if (length == 2) ret = this->pCanShm->Response_ASLdriver; else funcRet = ENDBIT_ERROR; break;
		case 79: if (length == 25) ret = this->pCanShm->OdometerValue; else funcRet = ENDBIT_ERROR; break;
		case 104: if (length == 8) ret = this->pCanShm->AverageSpeed; else funcRet = ENDBIT_ERROR; break;
		case 120: if (length == 14) ret = this->pCanShm->RemainOdometer; else funcRet = ENDBIT_ERROR; break;
		case 136: if (length == 14) ret = this->pCanShm->MaintenanceOdometer; else funcRet = ENDBIT_ERROR; break;
		case 152: if (length == 1) ret = this->pCanShm->MaintainceIndication; else funcRet = ENDBIT_ERROR; break;
		case 153: if (length == 1) ret = this->pCanShm->EngineCoolantOverTempWarning; else funcRet = ENDBIT_ERROR; break;
		case 154: if (length == 1) ret = this->pCanShm->EngineOilPressure; else funcRet = ENDBIT_ERROR; break;
		case 155: if (length == 1) ret = this->pCanShm->BrakeLiquidWarning; else funcRet = ENDBIT_ERROR; break;
		case 156: if (length == 1) ret = this->pCanShm->LeaveCarItemRemindInd; else funcRet = ENDBIT_ERROR; break;
		case 157: if (length == 1) ret = this->pCanShm->Preemptive_Ctrl; else funcRet = ENDBIT_ERROR; break;
		case 158: if (length == 2) ret = this->pCanShm->RearBeltWarningFunctionSt; else funcRet = ENDBIT_ERROR; break;
		case 175: if (length == 25) ret = this->pCanShm->OdometerValue_HEV; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case IC_2: { 
		switch(startBit)
		{
		case 0: if (length == 8) ret = this->pCanShm->Checksum_IC_2; else funcRet = ENDBIT_ERROR; break;
		case 8: if (length == 4) ret = this->pCanShm->LiveCounter_IC_2; else funcRet = ENDBIT_ERROR; break;
		case 16: if (length == 8) ret = this->pCanShm->AverageSpeedA; else funcRet = ENDBIT_ERROR; break;
		case 24: if (length == 8) ret = this->pCanShm->AverageSpeedB; else funcRet = ENDBIT_ERROR; break;
		case 32: if (length == 8) ret = this->pCanShm->AverageSpeedC; else funcRet = ENDBIT_ERROR; break;
		case 40: if (length == 14) ret = this->pCanShm->ShortPowerConsumption; else funcRet = ENDBIT_ERROR; break;
		case 54: if (length == 17) ret = this->pCanShm->ShortOdometerA; else funcRet = ENDBIT_ERROR; break;
		case 72: if (length == 17) ret = this->pCanShm->ShortOdometerB; else funcRet = ENDBIT_ERROR; break;
		case 93: if (length == 11) ret = this->pCanShm->IC_AveragePowerConsumptionD; else funcRet = ENDBIT_ERROR; break;
		case 104: if (length == 11) ret = this->pCanShm->IC_AveragePowerConsumptionA; else funcRet = ENDBIT_ERROR; break;
		case 117: if (length == 11) ret = this->pCanShm->IC_AveragePowerConsumptionB; else funcRet = ENDBIT_ERROR; break;
		case 128: if (length == 11) ret = this->pCanShm->IC_AveragePowerConsumptionC; else funcRet = ENDBIT_ERROR; break;
		case 160: if (length == 16) ret = this->pCanShm->DriveTimeA; else funcRet = ENDBIT_ERROR; break;
		case 176: if (length == 16) ret = this->pCanShm->DriveTimeB; else funcRet = ENDBIT_ERROR; break;
		case 200: if (length == 2) ret = this->pCanShm->SubscribeTimingCharSetResult1; else funcRet = ENDBIT_ERROR; break;
		case 202: if (length == 1) ret = this->pCanShm->SubscribeTimingCharSet1_IC; else funcRet = ENDBIT_ERROR; break;
		case 203: if (length == 5) ret = this->pCanShm->HourInfo_SubscribeStart1_IC; else funcRet = ENDBIT_ERROR; break;
		case 208: if (length == 6) ret = this->pCanShm->MinuteInfo_SubscribeStart1_IC; else funcRet = ENDBIT_ERROR; break;
		case 216: if (length == 5) ret = this->pCanShm->HourInfo_SubscribeStop1_IC; else funcRet = ENDBIT_ERROR; break;
		case 224: if (length == 6) ret = this->pCanShm->MinuteInfo_SubscribeStop1_IC; else funcRet = ENDBIT_ERROR; break;
		case 230: if (length == 2) ret = this->pCanShm->LCDBackLightModeSt; else funcRet = ENDBIT_ERROR; break;
		case 232: if (length == 8) ret = this->pCanShm->LCDBackLightBrightnessSt; else funcRet = ENDBIT_ERROR; break;
		case 240: if (length == 4) ret = this->pCanShm->SoundSwitchReq_IC; else funcRet = ENDBIT_ERROR; break;
		case 248: if (length == 8) ret = this->pCanShm->AverageSpeedD; else funcRet = ENDBIT_ERROR; break;
		case 256: if (length == 16) ret = this->pCanShm->DriveTimeD; else funcRet = ENDBIT_ERROR; break;
		case 272: if (length == 17) ret = this->pCanShm->ShortOdometerD; else funcRet = ENDBIT_ERROR; break;
		case 296: if (length == 16) ret = this->pCanShm->DriveTimeC; else funcRet = ENDBIT_ERROR; break;
		case 312: if (length == 17) ret = this->pCanShm->ShortOdometerC; else funcRet = ENDBIT_ERROR; break;
		case 336: if (length == 8) ret = this->pCanShm->IC_AverageFuelConsumptionA; else funcRet = ENDBIT_ERROR; break;
		case 344: if (length == 8) ret = this->pCanShm->IC_AverageFuelConsumptionB; else funcRet = ENDBIT_ERROR; break;
		case 352: if (length == 8) ret = this->pCanShm->IC_AverageFuelConsumptionC; else funcRet = ENDBIT_ERROR; break;
		case 360: if (length == 8) ret = this->pCanShm->IC_AverageFuelConsumptionD; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case IC_3: { 
		switch(startBit)
		{
		case 16: if (length == 7) ret = this->pCanShm->YearInfo; else funcRet = ENDBIT_ERROR; break;
		case 23: if (length == 4) ret = this->pCanShm->MonthInfo; else funcRet = ENDBIT_ERROR; break;
		case 27: if (length == 7) ret = this->pCanShm->DayInfo; else funcRet = ENDBIT_ERROR; break;
		case 34: if (length == 5) ret = this->pCanShm->HourInfo; else funcRet = ENDBIT_ERROR; break;
		case 39: if (length == 6) ret = this->pCanShm->MinuteInfo; else funcRet = ENDBIT_ERROR; break;
		case 45: if (length == 6) ret = this->pCanShm->SecondInfo; else funcRet = ENDBIT_ERROR; break;
		case 55: if (length == 17) ret = this->pCanShm->IC_DrivePowerConsumptionA; else funcRet = ENDBIT_ERROR; break;
		case 78: if (length == 17) ret = this->pCanShm->IC_DrivePowerConsumptionB; else funcRet = ENDBIT_ERROR; break;
		case 95: if (length == 17) ret = this->pCanShm->IC_DrivePowerConsumptionC; else funcRet = ENDBIT_ERROR; break;
		case 112: if (length == 17) ret = this->pCanShm->IC_ACPowerConsumptionA; else funcRet = ENDBIT_ERROR; break;
		case 135: if (length == 17) ret = this->pCanShm->IC_ACPowerConsumptionB; else funcRet = ENDBIT_ERROR; break;
		case 152: if (length == 17) ret = this->pCanShm->IC_ACPowerConsumptionC; else funcRet = ENDBIT_ERROR; break;
		case 172: if (length == 17) ret = this->pCanShm->IC_DischargePowerConsumptionA; else funcRet = ENDBIT_ERROR; break;
		case 192: if (length == 17) ret = this->pCanShm->IC_DischargePowerConsumptionB; else funcRet = ENDBIT_ERROR; break;
		case 209: if (length == 17) ret = this->pCanShm->IC_DischargePowerConsumptionC; else funcRet = ENDBIT_ERROR; break;
		case 228: if (length == 17) ret = this->pCanShm->IC_OtherPowerConsumptionA; else funcRet = ENDBIT_ERROR; break;
		case 247: if (length == 17) ret = this->pCanShm->IC_OtherPowerConsumptionB; else funcRet = ENDBIT_ERROR; break;
		case 264: if (length == 17) ret = this->pCanShm->IC_OtherPowerConsumptionC; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case IC_4: { 
		switch(startBit)
		{
		case 0: if (length == 8) ret = this->pCanShm->Checksum_IC_4; else funcRet = ENDBIT_ERROR; break;
		case 8: if (length == 4) ret = this->pCanShm->LiveCounter_IC_4; else funcRet = ENDBIT_ERROR; break;
		case 16: if (length == 8) ret = this->pCanShm->IndicationSpeedIC; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case IFC_Diag_Req: { 
		switch(startBit)
		{
		case 504: if (length == 8) ret = this->pCanShm->IFC_Phy_Req_Data; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case IFC_Diag_Resp: { 
		switch(startBit)
		{
		case 504: if (length == 8) ret = this->pCanShm->IFC_Phy_Resp_Data; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case IVI_Diag_Req: { 
		switch(startBit)
		{
		case 504: if (length == 8) ret = this->pCanShm->IVI_Phy_Req_Data; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case IVI_Diag_Resp: { 
		switch(startBit)
		{
		case 504: if (length == 8) ret = this->pCanShm->IVI_Phy_Resp_Data; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case IVI_indentify: { 
		switch(startBit)
		{
		case 0: if (length == 3) ret = this->pCanShm->MessageType_IVI_GW; else funcRet = ENDBIT_ERROR; break;
		case 3: if (length == 1) ret = this->pCanShm->IdentifyReq_IVI_GW; else funcRet = ENDBIT_ERROR; break;
		case 8: if (length == 64) ret = this->pCanShm->Key_IVI_GW; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case LCDA_1: { 
		switch(startBit)
		{
		case 16: if (length == 1) ret = this->pCanShm->WorkingSt_LCDA; else funcRet = ENDBIT_ERROR; break;
		case 17: if (length == 1) ret = this->pCanShm->ErrorSt_LCDA; else funcRet = ENDBIT_ERROR; break;
		case 18: if (length == 2) ret = this->pCanShm->WarningCmd_LCDA_Left; else funcRet = ENDBIT_ERROR; break;
		case 20: if (length == 2) ret = this->pCanShm->WarningCmd_LCDA_Right; else funcRet = ENDBIT_ERROR; break;
		case 22: if (length == 1) ret = this->pCanShm->RCTA_st; else funcRet = ENDBIT_ERROR; break;
		case 23: if (length == 1) ret = this->pCanShm->RCW_st; else funcRet = ENDBIT_ERROR; break;
		case 24: if (length == 1) ret = this->pCanShm->WarningCmd_RCTA_left; else funcRet = ENDBIT_ERROR; break;
		case 25: if (length == 1) ret = this->pCanShm->BuzzerCmd_RCTA_Left; else funcRet = ENDBIT_ERROR; break;
		case 26: if (length == 1) ret = this->pCanShm->WarningCmd_RCTA_Right; else funcRet = ENDBIT_ERROR; break;
		case 27: if (length == 1) ret = this->pCanShm->BuzzerCmd_RCTA_Right; else funcRet = ENDBIT_ERROR; break;
		case 28: if (length == 1) ret = this->pCanShm->CollisionWarningCmd_Rear; else funcRet = ENDBIT_ERROR; break;
		case 32: if (length == 5) ret = this->pCanShm->WarningLightBrightnessLevel; else funcRet = ENDBIT_ERROR; break;
		case 40: if (length == 2) ret = this->pCanShm->WarningCmd_DOW_Left; else funcRet = ENDBIT_ERROR; break;
		case 42: if (length == 2) ret = this->pCanShm->WarningCmd_DOW_Right; else funcRet = ENDBIT_ERROR; break;
		case 44: if (length == 1) ret = this->pCanShm->DOW_St; else funcRet = ENDBIT_ERROR; break;
		case 45: if (length == 1) ret = this->pCanShm->BuzzerCmd_DOW_FL; else funcRet = ENDBIT_ERROR; break;
		case 46: if (length == 1) ret = this->pCanShm->BuzzerCmd_DOW_FR; else funcRet = ENDBIT_ERROR; break;
		case 47: if (length == 1) ret = this->pCanShm->BuzzerCmd_DOW_RL; else funcRet = ENDBIT_ERROR; break;
		case 48: if (length == 1) ret = this->pCanShm->BuzzerCmd_DOW_RR; else funcRet = ENDBIT_ERROR; break;
		case 49: if (length == 1) ret = this->pCanShm->BuzzerSpeechSoundsCmd_DOW_FL; else funcRet = ENDBIT_ERROR; break;
		case 50: if (length == 1) ret = this->pCanShm->BuzzerSpeechSoundsCmd_DOW_FR; else funcRet = ENDBIT_ERROR; break;
		case 51: if (length == 1) ret = this->pCanShm->BuzzerSpeechSoundsCmd_DOW_RL; else funcRet = ENDBIT_ERROR; break;
		case 52: if (length == 1) ret = this->pCanShm->BuzzerSpeechSoundsCmd_DOW_RR; else funcRet = ENDBIT_ERROR; break;
		case 53: if (length == 1) ret = this->pCanShm->DOWSpeechSounds_St; else funcRet = ENDBIT_ERROR; break;
		case 54: if (length == 1) ret = this->pCanShm->LCDABliSts; else funcRet = ENDBIT_ERROR; break;
		case 56: if (length == 2) ret = this->pCanShm->CalibrationSt_LCDA; else funcRet = ENDBIT_ERROR; break;
		case 58: if (length == 1) ret = this->pCanShm->LCDASBliSts_LCDA; else funcRet = ENDBIT_ERROR; break;
		case 59: if (length == 2) ret = this->pCanShm->CalibrationSt_LCDAS_LCDA; else funcRet = ENDBIT_ERROR; break;
		case 61: if (length == 1) ret = this->pCanShm->LCW_BSD_St; else funcRet = ENDBIT_ERROR; break;
		case 63: if (length == 1) ret = this->pCanShm->WarningCmd_RCTB_Left; else funcRet = ENDBIT_ERROR; break;
		case 64: if (length == 1) ret = this->pCanShm->BuzzerCmd_RCTB_Left; else funcRet = ENDBIT_ERROR; break;
		case 66: if (length == 1) ret = this->pCanShm->WarningCmd_RCTB_Right; else funcRet = ENDBIT_ERROR; break;
		case 67: if (length == 1) ret = this->pCanShm->BuzzerCmd_RCTB_Right; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case LCDAM_Diag_Req: { 
		switch(startBit)
		{
		case 504: if (length == 8) ret = this->pCanShm->LCDAM_Phy_Req_Data; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case LCDAM_Diag_Resp: { 
		switch(startBit)
		{
		case 504: if (length == 8) ret = this->pCanShm->LCDAM_Phy_Resp_Data; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case LCDAS_Diag_Req: { 
		switch(startBit)
		{
		case 504: if (length == 8) ret = this->pCanShm->LCDAS_Phy_Req_Data; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case LCDAS_Diag_Resp: { 
		switch(startBit)
		{
		case 504: if (length == 8) ret = this->pCanShm->LCDAS_Phy_Resp_Data; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case MCU1_1: { 
		switch(startBit)
		{
		case 0: if (length == 8) ret = this->pCanShm->Checksum_MCU_1; else funcRet = ENDBIT_ERROR; break;
		case 8: if (length == 4) ret = this->pCanShm->LiveCounter_MCU_1; else funcRet = ENDBIT_ERROR; break;
		case 16: if (length == 16) ret = this->pCanShm->MCU1_TMSpeed; else funcRet = ENDBIT_ERROR; break;
		case 32: if (length == 14) ret = this->pCanShm->MCU1_ActTMTorque; else funcRet = ENDBIT_ERROR; break;
		case 48: if (length == 10) ret = this->pCanShm->MCU1_TMCapacitanceVoltage; else funcRet = ENDBIT_ERROR; break;
		case 58: if (length == 3) ret = this->pCanShm->MCU1_TMStatus; else funcRet = ENDBIT_ERROR; break;
		case 61: if (length == 3) ret = this->pCanShm->MCU1_TMErrorStatus; else funcRet = ENDBIT_ERROR; break;
		case 64: if (length == 1) ret = this->pCanShm->MCU1_RapidDischargeAllow; else funcRet = ENDBIT_ERROR; break;
		case 65: if (length == 1) ret = this->pCanShm->MCU1_TMShutdownAllow; else funcRet = ENDBIT_ERROR; break;
		case 66: if (length == 2) ret = this->pCanShm->MCU1_PWM_TM; else funcRet = ENDBIT_ERROR; break;
		case 72: if (length == 13) ret = this->pCanShm->MCU1_TM_MAMTorque; else funcRet = ENDBIT_ERROR; break;
		case 88: if (length == 13) ret = this->pCanShm->MCU1_TM_MAGTorque; else funcRet = ENDBIT_ERROR; break;
		case 104: if (length == 14) ret = this->pCanShm->MCU1_RefTMTorque; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case MCU1_2: { 
		switch(startBit)
		{
		case 8: if (length == 8) ret = this->pCanShm->MCU1_InverterTemperature; else funcRet = ENDBIT_ERROR; break;
		case 16: if (length == 8) ret = this->pCanShm->MCU1_TMTemperature; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case MCU1_3: { 
		switch(startBit)
		{
		case 39: if (length == 1) ret = this->pCanShm->MCU3_PhaseOvercurrentFault; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case MCU_Diag_Req: { 
		switch(startBit)
		{
		case 504: if (length == 8) ret = this->pCanShm->MCU_Phy_Req_Data; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case MCU_Diag_Resp: { 
		switch(startBit)
		{
		case 504: if (length == 8) ret = this->pCanShm->MCU_Phy_Resp_Data; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case NM_ADC: { 
		switch(startBit)
		{
		case 0: if (length == 8) ret = this->pCanShm->ADC_SourceNodeIdentifier; else funcRet = ENDBIT_ERROR; break;
		case 8: if (length == 8) ret = this->pCanShm->ADC_ControlBitVector; else funcRet = ENDBIT_ERROR; break;
		case 16: if (length == 3) ret = this->pCanShm->ADC_WakeUpReason; else funcRet = ENDBIT_ERROR; break;
		case 24: if (length == 3) ret = this->pCanShm->ADC_StayAwakeReason; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case NM_AMP: { 
		switch(startBit)
		{
		case 0: if (length == 8) ret = this->pCanShm->AMP_SourceNodeIdentifie; else funcRet = ENDBIT_ERROR; break;
		case 8: if (length == 8) ret = this->pCanShm->AMP_ControlBitVector; else funcRet = ENDBIT_ERROR; break;
		case 16: if (length == 3) ret = this->pCanShm->AMP_WakeUpReason; else funcRet = ENDBIT_ERROR; break;
		case 24: if (length == 3) ret = this->pCanShm->AMP_StayAwakeReason; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case NM_BCM: { 
		switch(startBit)
		{
		case 0: if (length == 8) ret = this->pCanShm->BCM_SourceNodeIdentifie; else funcRet = ENDBIT_ERROR; break;
		case 8: if (length == 8) ret = this->pCanShm->BCM_ControlBitVector; else funcRet = ENDBIT_ERROR; break;
		case 16: if (length == 3) ret = this->pCanShm->BCM_WakeUpReason; else funcRet = ENDBIT_ERROR; break;
		case 24: if (length == 3) ret = this->pCanShm->BCM_StayAwakeReason; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case NM_BLE: { 
		switch(startBit)
		{
		case 0: if (length == 8) ret = this->pCanShm->BLE_SourceNodeIdentifie; else funcRet = ENDBIT_ERROR; break;
		case 8: if (length == 8) ret = this->pCanShm->BLE_ControlBitVector; else funcRet = ENDBIT_ERROR; break;
		case 16: if (length == 3) ret = this->pCanShm->BLE_WakeUpReason; else funcRet = ENDBIT_ERROR; break;
		case 24: if (length == 3) ret = this->pCanShm->BLE_StayAwakeReason; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case NM_BMS: { 
		switch(startBit)
		{
		case 0: if (length == 8) ret = this->pCanShm->BMS_SourceNodeIdentifier; else funcRet = ENDBIT_ERROR; break;
		case 8: if (length == 8) ret = this->pCanShm->BMS_ControlBitVector; else funcRet = ENDBIT_ERROR; break;
		case 16: if (length == 3) ret = this->pCanShm->BMS_WakeUpReason; else funcRet = ENDBIT_ERROR; break;
		case 24: if (length == 3) ret = this->pCanShm->BMS_StayAwakeReason; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case NM_CR_RL: { 
		switch(startBit)
		{
		case 0: if (length == 8) ret = this->pCanShm->CR_RL_SourceNodeIdentifie; else funcRet = ENDBIT_ERROR; break;
		case 8: if (length == 8) ret = this->pCanShm->CR_RL_ControlBitVector; else funcRet = ENDBIT_ERROR; break;
		case 16: if (length == 3) ret = this->pCanShm->CR_RL_WakeUpReason; else funcRet = ENDBIT_ERROR; break;
		case 24: if (length == 3) ret = this->pCanShm->CR_RL_StayAwakeReason; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case NM_CR_RR: { 
		switch(startBit)
		{
		case 0: if (length == 8) ret = this->pCanShm->CR_RR_SourceNodeIdentifie; else funcRet = ENDBIT_ERROR; break;
		case 8: if (length == 8) ret = this->pCanShm->CR_RR_ControlBitVector; else funcRet = ENDBIT_ERROR; break;
		case 16: if (length == 3) ret = this->pCanShm->CR_RR_WakeUpReason; else funcRet = ENDBIT_ERROR; break;
		case 24: if (length == 3) ret = this->pCanShm->CR_RR_StayAwakeReason; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case NM_DCDC: { 
		switch(startBit)
		{
		case 0: if (length == 8) ret = this->pCanShm->DCDC_SourceNodeIdentifier; else funcRet = ENDBIT_ERROR; break;
		case 8: if (length == 8) ret = this->pCanShm->DCDC_ControlBitVector; else funcRet = ENDBIT_ERROR; break;
		case 16: if (length == 3) ret = this->pCanShm->DCDC_WakeUpReason; else funcRet = ENDBIT_ERROR; break;
		case 24: if (length == 3) ret = this->pCanShm->DCDC_StayAwakeReason; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case NM_DSCU: { 
		switch(startBit)
		{
		case 0: if (length == 8) ret = this->pCanShm->DSCU_SourceNodeIdentifie; else funcRet = ENDBIT_ERROR; break;
		case 8: if (length == 8) ret = this->pCanShm->DSCU_ControlBitVector; else funcRet = ENDBIT_ERROR; break;
		case 16: if (length == 3) ret = this->pCanShm->DSCU_WakeUpReason; else funcRet = ENDBIT_ERROR; break;
		case 24: if (length == 3) ret = this->pCanShm->DSCU_StayAwakeReason; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case NM_EMS: { 
		switch(startBit)
		{
		case 0: if (length == 8) ret = this->pCanShm->EMS_SourceNodeIdentifier; else funcRet = ENDBIT_ERROR; break;
		case 8: if (length == 8) ret = this->pCanShm->EMS_ControlBitVector; else funcRet = ENDBIT_ERROR; break;
		case 16: if (length == 3) ret = this->pCanShm->EMS_WakeUpReason; else funcRet = ENDBIT_ERROR; break;
		case 24: if (length == 3) ret = this->pCanShm->EMS_StayAwakeReason; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case NM_EPB: { 
		switch(startBit)
		{
		case 0: if (length == 8) ret = this->pCanShm->EPB_SourceNodeIdentifier; else funcRet = ENDBIT_ERROR; break;
		case 8: if (length == 8) ret = this->pCanShm->EPB_ControlBitVector; else funcRet = ENDBIT_ERROR; break;
		case 16: if (length == 3) ret = this->pCanShm->EPB_WakeUpReason; else funcRet = ENDBIT_ERROR; break;
		case 24: if (length == 3) ret = this->pCanShm->EPB_StayAwakeReason; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case NM_GCU: { 
		switch(startBit)
		{
		case 0: if (length == 8) ret = this->pCanShm->GCU_SourceNodeIdentifier; else funcRet = ENDBIT_ERROR; break;
		case 8: if (length == 8) ret = this->pCanShm->GCU_ControlBitVector; else funcRet = ENDBIT_ERROR; break;
		case 16: if (length == 3) ret = this->pCanShm->GCU_WakeUpReason; else funcRet = ENDBIT_ERROR; break;
		case 24: if (length == 3) ret = this->pCanShm->GCU_StayAwakeReason; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case NM_GW: { 
		switch(startBit)
		{
		case 0: if (length == 8) ret = this->pCanShm->GW_SourceNodeIdentifier; else funcRet = ENDBIT_ERROR; break;
		case 8: if (length == 8) ret = this->pCanShm->GW_ControlBitVector; else funcRet = ENDBIT_ERROR; break;
		case 16: if (length == 3) ret = this->pCanShm->GW_WakeUpReason; else funcRet = ENDBIT_ERROR; break;
		case 24: if (length == 3) ret = this->pCanShm->GW_StayAwakeReason; else funcRet = ENDBIT_ERROR; break;
		case 33: if (length == 1) ret = this->pCanShm->IdentificationSt_IVI; else funcRet = ENDBIT_ERROR; break;
		case 34: if (length == 1) ret = this->pCanShm->IdentificationSt_ADC; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case NM_IBC: { 
		switch(startBit)
		{
		case 0: if (length == 8) ret = this->pCanShm->IBC_SourceNodeIdentifier; else funcRet = ENDBIT_ERROR; break;
		case 8: if (length == 8) ret = this->pCanShm->IBC_ControlBitVector; else funcRet = ENDBIT_ERROR; break;
		case 16: if (length == 3) ret = this->pCanShm->IBC_WakeUpReason; else funcRet = ENDBIT_ERROR; break;
		case 24: if (length == 3) ret = this->pCanShm->IBC_StayAwakeReason; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case NM_IVI: { 
		switch(startBit)
		{
		case 0: if (length == 8) ret = this->pCanShm->IVI_SourceNodeIdentifie; else funcRet = ENDBIT_ERROR; break;
		case 8: if (length == 8) ret = this->pCanShm->IVI_ControlBitVector; else funcRet = ENDBIT_ERROR; break;
		case 16: if (length == 3) ret = this->pCanShm->IVI_WakeUpReason; else funcRet = ENDBIT_ERROR; break;
		case 24: if (length == 3) ret = this->pCanShm->IVI_StayAwakeReason; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case NM_MCU1: { 
		switch(startBit)
		{
		case 0: if (length == 8) ret = this->pCanShm->MCU1_SourceNodeIdentifier; else funcRet = ENDBIT_ERROR; break;
		case 8: if (length == 8) ret = this->pCanShm->MCU1_ControlBitVector; else funcRet = ENDBIT_ERROR; break;
		case 16: if (length == 3) ret = this->pCanShm->MCU1_WakeUpReason; else funcRet = ENDBIT_ERROR; break;
		case 24: if (length == 3) ret = this->pCanShm->MCU1_StayAwakeReason; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case NM_PLG: { 
		switch(startBit)
		{
		case 0: if (length == 8) ret = this->pCanShm->PLG_SourceNodeIdentifie; else funcRet = ENDBIT_ERROR; break;
		case 8: if (length == 8) ret = this->pCanShm->PLG_ControlBitVector; else funcRet = ENDBIT_ERROR; break;
		case 16: if (length == 3) ret = this->pCanShm->PLG_WakeUpReason; else funcRet = ENDBIT_ERROR; break;
		case 24: if (length == 3) ret = this->pCanShm->PLG_StayAwakeReason; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case NM_PSCU: { 
		switch(startBit)
		{
		case 0: if (length == 8) ret = this->pCanShm->PSCU_SourceNodeIdentifie; else funcRet = ENDBIT_ERROR; break;
		case 8: if (length == 8) ret = this->pCanShm->PSCU_ControlBitVector; else funcRet = ENDBIT_ERROR; break;
		case 16: if (length == 3) ret = this->pCanShm->PSCU_WakeUpReason; else funcRet = ENDBIT_ERROR; break;
		case 24: if (length == 3) ret = this->pCanShm->PSCU_StayAwakeReason; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case NM_SCS: { 
		switch(startBit)
		{
		case 0: if (length == 8) ret = this->pCanShm->SCS_SourceNodeIdentifier; else funcRet = ENDBIT_ERROR; break;
		case 8: if (length == 8) ret = this->pCanShm->SCS_ControlBitVector; else funcRet = ENDBIT_ERROR; break;
		case 16: if (length == 3) ret = this->pCanShm->SCS_WakeUpReason; else funcRet = ENDBIT_ERROR; break;
		case 24: if (length == 3) ret = this->pCanShm->SCS_StayAwakeReason; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case NM_VCU: { 
		switch(startBit)
		{
		case 0: if (length == 8) ret = this->pCanShm->VCU_SourceNodeIdentifier; else funcRet = ENDBIT_ERROR; break;
		case 8: if (length == 8) ret = this->pCanShm->VCU_ControlBitVector; else funcRet = ENDBIT_ERROR; break;
		case 16: if (length == 3) ret = this->pCanShm->VCU_WakeUpReason; else funcRet = ENDBIT_ERROR; break;
		case 24: if (length == 3) ret = this->pCanShm->VCU_StayAwakeReason; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case NM_WCM: { 
		switch(startBit)
		{
		case 0: if (length == 8) ret = this->pCanShm->WCM_SourceNodeIdentifie; else funcRet = ENDBIT_ERROR; break;
		case 8: if (length == 8) ret = this->pCanShm->WCM_ControlBitVector; else funcRet = ENDBIT_ERROR; break;
		case 16: if (length == 3) ret = this->pCanShm->WCM_WakeUpReason; else funcRet = ENDBIT_ERROR; break;
		case 24: if (length == 3) ret = this->pCanShm->WCM_StayAwakeReason; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case PDC_1: { 
		switch(startBit)
		{
		case 16: if (length == 1) ret = this->pCanShm->SysSt_PDC; else funcRet = ENDBIT_ERROR; break;
		case 17: if (length == 1) ret = this->pCanShm->ErrorSt_PAS; else funcRet = ENDBIT_ERROR; break;
		case 18: if (length == 3) ret = this->pCanShm->SysSt_PAS; else funcRet = ENDBIT_ERROR; break;
		case 21: if (length == 1) ret = this->pCanShm->SysSt_PSL; else funcRet = ENDBIT_ERROR; break;
		case 22: if (length == 1) ret = this->pCanShm->DisplayReq_PAS; else funcRet = ENDBIT_ERROR; break;
		case 24: if (length == 5) ret = this->pCanShm->MinObjectRange; else funcRet = ENDBIT_ERROR; break;
		case 32: if (length == 3) ret = this->pCanShm->ObjectRange_RR; else funcRet = ENDBIT_ERROR; break;
		case 36: if (length == 3) ret = this->pCanShm->ObjectRange_RRM; else funcRet = ENDBIT_ERROR; break;
		case 40: if (length == 3) ret = this->pCanShm->ObjectRange_RLM; else funcRet = ENDBIT_ERROR; break;
		case 44: if (length == 3) ret = this->pCanShm->ObjectRange_RL; else funcRet = ENDBIT_ERROR; break;
		case 48: if (length == 3) ret = this->pCanShm->ObjectRange_RLS; else funcRet = ENDBIT_ERROR; break;
		case 52: if (length == 3) ret = this->pCanShm->ObjectRange_RRS; else funcRet = ENDBIT_ERROR; break;
		case 56: if (length == 3) ret = this->pCanShm->ObjectRange_RLD; else funcRet = ENDBIT_ERROR; break;
		case 60: if (length == 3) ret = this->pCanShm->ObjectRange_RRD; else funcRet = ENDBIT_ERROR; break;
		case 64: if (length == 3) ret = this->pCanShm->ObjectRange_FR; else funcRet = ENDBIT_ERROR; break;
		case 68: if (length == 3) ret = this->pCanShm->ObjectRange_FRM; else funcRet = ENDBIT_ERROR; break;
		case 72: if (length == 3) ret = this->pCanShm->ObjectRange_FLM; else funcRet = ENDBIT_ERROR; break;
		case 76: if (length == 3) ret = this->pCanShm->ObjectRange_FL; else funcRet = ENDBIT_ERROR; break;
		case 80: if (length == 3) ret = this->pCanShm->ObjectRange_FLS; else funcRet = ENDBIT_ERROR; break;
		case 84: if (length == 3) ret = this->pCanShm->ObjectRange_FRS; else funcRet = ENDBIT_ERROR; break;
		case 88: if (length == 3) ret = this->pCanShm->ObjectRange_FLD; else funcRet = ENDBIT_ERROR; break;
		case 92: if (length == 3) ret = this->pCanShm->ObjectRange_FRD; else funcRet = ENDBIT_ERROR; break;
		case 96: if (length == 8) ret = this->pCanShm->Distance_RRC; else funcRet = ENDBIT_ERROR; break;
		case 104: if (length == 8) ret = this->pCanShm->Distance_RLC; else funcRet = ENDBIT_ERROR; break;
		case 112: if (length == 8) ret = this->pCanShm->Distance_RRM; else funcRet = ENDBIT_ERROR; break;
		case 120: if (length == 8) ret = this->pCanShm->Distance_RLM; else funcRet = ENDBIT_ERROR; break;
		case 128: if (length == 8) ret = this->pCanShm->Distance_RRS; else funcRet = ENDBIT_ERROR; break;
		case 136: if (length == 8) ret = this->pCanShm->Distance_RLS; else funcRet = ENDBIT_ERROR; break;
		case 144: if (length == 8) ret = this->pCanShm->Distance_FRC; else funcRet = ENDBIT_ERROR; break;
		case 152: if (length == 8) ret = this->pCanShm->Distance_FLC; else funcRet = ENDBIT_ERROR; break;
		case 160: if (length == 8) ret = this->pCanShm->Distance_FRS; else funcRet = ENDBIT_ERROR; break;
		case 168: if (length == 8) ret = this->pCanShm->Distance_FLS; else funcRet = ENDBIT_ERROR; break;
		case 176: if (length == 8) ret = this->pCanShm->Distance_FRM; else funcRet = ENDBIT_ERROR; break;
		case 184: if (length == 8) ret = this->pCanShm->Distance_FLM; else funcRet = ENDBIT_ERROR; break;
		case 192: if (length == 1) ret = this->pCanShm->ErrorSt_Radar_S1; else funcRet = ENDBIT_ERROR; break;
		case 193: if (length == 1) ret = this->pCanShm->ErrorSt_Radar_S2; else funcRet = ENDBIT_ERROR; break;
		case 194: if (length == 1) ret = this->pCanShm->ErrorSt_Radar_S3; else funcRet = ENDBIT_ERROR; break;
		case 195: if (length == 1) ret = this->pCanShm->ErrorSt_Radar_S4; else funcRet = ENDBIT_ERROR; break;
		case 196: if (length == 1) ret = this->pCanShm->ErrorSt_Radar_S5; else funcRet = ENDBIT_ERROR; break;
		case 197: if (length == 1) ret = this->pCanShm->ErrorSt_Radar_S6; else funcRet = ENDBIT_ERROR; break;
		case 198: if (length == 1) ret = this->pCanShm->ErrorSt_Radar_S7; else funcRet = ENDBIT_ERROR; break;
		case 199: if (length == 1) ret = this->pCanShm->ErrorSt_Radar_S8; else funcRet = ENDBIT_ERROR; break;
		case 200: if (length == 1) ret = this->pCanShm->ErrorSt_Radar_S9; else funcRet = ENDBIT_ERROR; break;
		case 201: if (length == 1) ret = this->pCanShm->ErrorSt_Radar_S10; else funcRet = ENDBIT_ERROR; break;
		case 202: if (length == 1) ret = this->pCanShm->ErrorSt_Radar_S11; else funcRet = ENDBIT_ERROR; break;
		case 203: if (length == 1) ret = this->pCanShm->ErrorSt_Radar_S12; else funcRet = ENDBIT_ERROR; break;
		case 208: if (length == 8) ret = this->pCanShm->LeftMinDistance; else funcRet = ENDBIT_ERROR; break;
		case 216: if (length == 8) ret = this->pCanShm->RightMinDistance; else funcRet = ENDBIT_ERROR; break;
		case 224: if (length == 8) ret = this->pCanShm->RearMinDistance; else funcRet = ENDBIT_ERROR; break;
		case 232: if (length == 8) ret = this->pCanShm->FrontMinDistance; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case PDC_Diag_Req: { 
		switch(startBit)
		{
		case 504: if (length == 8) ret = this->pCanShm->PDC_Phy_Req_Data; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case PDC_Diag_Resp: { 
		switch(startBit)
		{
		case 504: if (length == 8) ret = this->pCanShm->PDC_Phy_Resp_Data; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case PDCU_1: { 
		switch(startBit)
		{
		case 16: if (length == 7) ret = this->pCanShm->CurrentPosition_FRWin; else funcRet = ENDBIT_ERROR; break;
		case 23: if (length == 1) ret = this->pCanShm->DoorSt_Passenger; else funcRet = ENDBIT_ERROR; break;
		case 28: if (length == 2) ret = this->pCanShm->DoorLockSt_FR; else funcRet = ENDBIT_ERROR; break;
		case 31: if (length == 1) ret = this->pCanShm->DoorSt_RR; else funcRet = ENDBIT_ERROR; break;
		case 32: if (length == 7) ret = this->pCanShm->CurrentPosition_RRWin; else funcRet = ENDBIT_ERROR; break;
		case 44: if (length == 2) ret = this->pCanShm->DoorLockSt_RR; else funcRet = ENDBIT_ERROR; break;
		case 52: if (length == 3) ret = this->pCanShm->DoorWindowWorkingSt_RR; else funcRet = ENDBIT_ERROR; break;
		case 56: if (length == 1) ret = this->pCanShm->ElectricSuctionDoorFunInd_FR; else funcRet = ENDBIT_ERROR; break;
		case 57: if (length == 1) ret = this->pCanShm->ElectricSuctionDoorFunInd_RR; else funcRet = ENDBIT_ERROR; break;
		case 58: if (length == 3) ret = this->pCanShm->DoorWindowWorkingSt_FR; else funcRet = ENDBIT_ERROR; break;
		case 61: if (length == 1) ret = this->pCanShm->ElectricSuctionDoorLockFaultSt_FR; else funcRet = ENDBIT_ERROR; break;
		case 62: if (length == 1) ret = this->pCanShm->ElectricSuctionDoorLockFaultSt_RR; else funcRet = ENDBIT_ERROR; break;
		case 63: if (length == 1) ret = this->pCanShm->DoorLockFaultSt_FR; else funcRet = ENDBIT_ERROR; break;
		case 64: if (length == 1) ret = this->pCanShm->DoorLockFaultSt_RR; else funcRet = ENDBIT_ERROR; break;
		case 65: if (length == 1) ret = this->pCanShm->WindowProtectedSt_FR; else funcRet = ENDBIT_ERROR; break;
		case 66: if (length == 1) ret = this->pCanShm->WindowProtectedSt_RR; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case PLG_1: { 
		switch(startBit)
		{
		case 16: if (length == 3) ret = this->pCanShm->LuggageDoorWorkingSt; else funcRet = ENDBIT_ERROR; break;
		case 19: if (length == 2) ret = this->pCanShm->LuggageDoorLockCinchSt; else funcRet = ENDBIT_ERROR; break;
		case 21: if (length == 1) ret = this->pCanShm->LuggageSwitch_inside; else funcRet = ENDBIT_ERROR; break;
		case 22: if (length == 2) ret = this->pCanShm->LuggageDoorPreviousMovement; else funcRet = ENDBIT_ERROR; break;
		case 31: if (length == 1) ret = this->pCanShm->PLG_AntiPlayProtectionSt; else funcRet = ENDBIT_ERROR; break;
		case 32: if (length == 3) ret = this->pCanShm->PLG_HazardRemind; else funcRet = ENDBIT_ERROR; break;
		case 35: if (length == 1) ret = this->pCanShm->LuggageDoorInitSt; else funcRet = ENDBIT_ERROR; break;
		case 36: if (length == 1) ret = this->pCanShm->PLG_LatchForkboltSW; else funcRet = ENDBIT_ERROR; break;
		case 37: if (length == 1) ret = this->pCanShm->PLG_LatchResetSW; else funcRet = ENDBIT_ERROR; break;
		case 38: if (length == 1) ret = this->pCanShm->PLG_LatchDetentSW; else funcRet = ENDBIT_ERROR; break;
		case 40: if (length == 7) ret = this->pCanShm->PLG_OpenValue; else funcRet = ENDBIT_ERROR; break;
		case 47: if (length == 1) ret = this->pCanShm->PLG_MotorOverTempProtection; else funcRet = ENDBIT_ERROR; break;
		case 48: if (length == 7) ret = this->pCanShm->PLG_MemoryPosition; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case PLG_Diag_Req: { 
		switch(startBit)
		{
		case 504: if (length == 8) ret = this->pCanShm->PLG_Phy_Req_Data; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case PLG_Diag_Resp: { 
		switch(startBit)
		{
		case 504: if (length == 8) ret = this->pCanShm->PLG_Phy_Resp_Data; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case PSCU_1: { 
		switch(startBit)
		{
		case 16: if (length == 7) ret = this->pCanShm->CurrentPosition_PassengerSeat_LengthMotor; else funcRet = ENDBIT_ERROR; break;
		case 24: if (length == 7) ret = this->pCanShm->CurrentPosition_PassengerSeat_HeightMotor; else funcRet = ENDBIT_ERROR; break;
		case 40: if (length == 7) ret = this->pCanShm->CurrentPosition_PassengerSeat_ReclineMotor; else funcRet = ENDBIT_ERROR; break;
		case 70: if (length == 2) ret = this->pCanShm->OneClickComfortEnjoy_Hard_P; else funcRet = ENDBIT_ERROR; break;
		case 111: if (length == 1) ret = this->pCanShm->EasyInOutFunInd_PSCU; else funcRet = ENDBIT_ERROR; break;
		case 119: if (length == 1) ret = this->pCanShm->ErrorWarning_PSCU; else funcRet = ENDBIT_ERROR; break;
		case 128: if (length == 7) ret = this->pCanShm->CurrentPosition_PassengerSeat_LegrestMotor; else funcRet = ENDBIT_ERROR; break;
		case 168: if (length == 3) ret = this->pCanShm->PSCUMemorizePosInd; else funcRet = ENDBIT_ERROR; break;
		case 171: if (length == 3) ret = this->pCanShm->PSCUPositionSt; else funcRet = ENDBIT_ERROR; break;
		case 174: if (length == 2) ret = this->pCanShm->PSCUMovementSt; else funcRet = ENDBIT_ERROR; break;
		case 176: if (length == 1) ret = this->pCanShm->PSCUEasyInOutPopWin; else funcRet = ENDBIT_ERROR; break;
		case 177: if (length == 3) ret = this->pCanShm->PSCUPosSelectedSt; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case PSCU_Diag_Req: { 
		switch(startBit)
		{
		case 504: if (length == 8) ret = this->pCanShm->PSCU_Phy_Req_Data; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case PSCU_Diag_Resp: { 
		switch(startBit)
		{
		case 504: if (length == 8) ret = this->pCanShm->PSCU_Phy_Resp_Data; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case SCS_1: { 
		switch(startBit)
		{
		case 23: if (length == 1) ret = this->pCanShm->FrontWiperTip; else funcRet = ENDBIT_ERROR; break;
		case 24: if (length == 2) ret = this->pCanShm->HighBeamSwitch; else funcRet = ENDBIT_ERROR; break;
		case 26: if (length == 3) ret = this->pCanShm->LaneChangeTurnLightSwitch; else funcRet = ENDBIT_ERROR; break;
		case 29: if (length == 3) ret = this->pCanShm->WiperSwitch_Front; else funcRet = ENDBIT_ERROR; break;
		case 32: if (length == 1) ret = this->pCanShm->WashSwitch_Front; else funcRet = ENDBIT_ERROR; break;
		case 33: if (length == 2) ret = this->pCanShm->WiperSwitch_Rear; else funcRet = ENDBIT_ERROR; break;
		case 35: if (length == 1) ret = this->pCanShm->VolumeupSwitch; else funcRet = ENDBIT_ERROR; break;
		case 36: if (length == 1) ret = this->pCanShm->VolumedownSwitch; else funcRet = ENDBIT_ERROR; break;
		case 37: if (length == 1) ret = this->pCanShm->PreviousSongSwitch; else funcRet = ENDBIT_ERROR; break;
		case 38: if (length == 1) ret = this->pCanShm->NextSongSwitch; else funcRet = ENDBIT_ERROR; break;
		case 40: if (length == 1) ret = this->pCanShm->MuteSwitch; else funcRet = ENDBIT_ERROR; break;
		case 41: if (length == 1) ret = this->pCanShm->Custom_Key; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case SCS_Diag_Req: { 
		switch(startBit)
		{
		case 504: if (length == 8) ret = this->pCanShm->SCS_Phy_Req_Data; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case SCS_Diag_Resp: { 
		switch(startBit)
		{
		case 504: if (length == 8) ret = this->pCanShm->SCS_Phy_Resp_Data; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case TBOX_1: { 
		switch(startBit)
		{
		case 0: if (length == 8) ret = this->pCanShm->Checksum_TBOX_1; else funcRet = ENDBIT_ERROR; break;
		case 8: if (length == 4) ret = this->pCanShm->LiveCounter_TBOX_1; else funcRet = ENDBIT_ERROR; break;
		case 16: if (length == 1) ret = this->pCanShm->OTAMode; else funcRet = ENDBIT_ERROR; break;
		case 18: if (length == 1) ret = this->pCanShm->GPSModuleError; else funcRet = ENDBIT_ERROR; break;
		case 19: if (length == 1) ret = this->pCanShm->LowBatteryLevelAlarm; else funcRet = ENDBIT_ERROR; break;
		case 20: if (length == 2) ret = this->pCanShm->TBOX_ChargeRequest_Remote; else funcRet = ENDBIT_ERROR; break;
		case 24: if (length == 3) ret = this->pCanShm->TBOX_Status; else funcRet = ENDBIT_ERROR; break;
		case 32: if (length == 7) ret = this->pCanShm->TBOX_SOCLimitValue_Charging; else funcRet = ENDBIT_ERROR; break;
		case 40: if (length == 7) ret = this->pCanShm->TBOX_SOCLimitValue_Discharging; else funcRet = ENDBIT_ERROR; break;
		case 48: if (length == 14) ret = this->pCanShm->BatteryVoltage; else funcRet = ENDBIT_ERROR; break;
		case 78: if (length == 2) ret = this->pCanShm->TBOX_TimingChargeRequest; else funcRet = ENDBIT_ERROR; break;
		case 80: if (length == 1) ret = this->pCanShm->TBOX_BatteryHeatReq_Remote; else funcRet = ENDBIT_ERROR; break;
		case 81: if (length == 6) ret = this->pCanShm->TBOX_BatteryHeatTime_Remote; else funcRet = ENDBIT_ERROR; break;
		case 96: if (length == 5) ret = this->pCanShm->Time_Hour; else funcRet = ENDBIT_ERROR; break;
		case 104: if (length == 6) ret = this->pCanShm->Time_Minute; else funcRet = ENDBIT_ERROR; break;
		case 112: if (length == 6) ret = this->pCanShm->Time_Second; else funcRet = ENDBIT_ERROR; break;
		case 120: if (length == 7) ret = this->pCanShm->Time_Year; else funcRet = ENDBIT_ERROR; break;
		case 128: if (length == 4) ret = this->pCanShm->Time_Month; else funcRet = ENDBIT_ERROR; break;
		case 136: if (length == 7) ret = this->pCanShm->Time_Day; else funcRet = ENDBIT_ERROR; break;
		case 144: if (length == 2) ret = this->pCanShm->RC_PowermodeRequest; else funcRet = ENDBIT_ERROR; break;
		case 152: if (length == 8) ret = this->pCanShm->RemoteIGONTimeRequest; else funcRet = ENDBIT_ERROR; break;
		case 160: if (length == 8) ret = this->pCanShm->CurrentNetworkStength; else funcRet = ENDBIT_ERROR; break;
		case 168: if (length == 3) ret = this->pCanShm->CurrentServiceMode; else funcRet = ENDBIT_ERROR; break;
		case 171: if (length == 3) ret = this->pCanShm->TBOXSystemStatus; else funcRet = ENDBIT_ERROR; break;
		case 174: if (length == 1) ret = this->pCanShm->TBOXCellularServiceStatus; else funcRet = ENDBIT_ERROR; break;
		case 176: if (length == 1) ret = this->pCanShm->LocationAuthSwitchStatus; else funcRet = ENDBIT_ERROR; break;
		case 177: if (length == 1) ret = this->pCanShm->DirveAuthSwitchStatus; else funcRet = ENDBIT_ERROR; break;
		case 184: if (length == 32) ret = this->pCanShm->TBOX_MCU_Version; else funcRet = ENDBIT_ERROR; break;
		case 216: if (length == 32) ret = this->pCanShm->TBOX_OS_Version; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case TPMS_1: { 
		switch(startBit)
		{
		case 16: if (length == 1) ret = this->pCanShm->SysWarning_TPMS; else funcRet = ENDBIT_ERROR; break;
		case 17: if (length == 1) ret = this->pCanShm->FLTPSensorLearnSt; else funcRet = ENDBIT_ERROR; break;
		case 18: if (length == 1) ret = this->pCanShm->FRTPSensorLearnSt; else funcRet = ENDBIT_ERROR; break;
		case 19: if (length == 1) ret = this->pCanShm->RLTPSensorLearnSt; else funcRet = ENDBIT_ERROR; break;
		case 20: if (length == 1) ret = this->pCanShm->RRTPSensorLearnSt; else funcRet = ENDBIT_ERROR; break;
		case 21: if (length == 1) ret = this->pCanShm->FLTPSensorInitSt; else funcRet = ENDBIT_ERROR; break;
		case 22: if (length == 1) ret = this->pCanShm->FRTPSensorInitSt; else funcRet = ENDBIT_ERROR; break;
		case 23: if (length == 1) ret = this->pCanShm->RLTPSensorInitSt; else funcRet = ENDBIT_ERROR; break;
		case 24: if (length == 1) ret = this->pCanShm->RRTPSensorInitSt; else funcRet = ENDBIT_ERROR; break;
		case 25: if (length == 1) ret = this->pCanShm->FLTPSensorLostSt; else funcRet = ENDBIT_ERROR; break;
		case 26: if (length == 1) ret = this->pCanShm->FRTPSensorLostSt; else funcRet = ENDBIT_ERROR; break;
		case 27: if (length == 1) ret = this->pCanShm->RLTPSensorLostSt; else funcRet = ENDBIT_ERROR; break;
		case 28: if (length == 1) ret = this->pCanShm->RRTPSensorLostSt; else funcRet = ENDBIT_ERROR; break;
		case 29: if (length == 1) ret = this->pCanShm->FLTPSensorBatterySt; else funcRet = ENDBIT_ERROR; break;
		case 30: if (length == 1) ret = this->pCanShm->FRTPSensorBatterySt; else funcRet = ENDBIT_ERROR; break;
		case 31: if (length == 1) ret = this->pCanShm->RLTPSensorBatterySt; else funcRet = ENDBIT_ERROR; break;
		case 32: if (length == 1) ret = this->pCanShm->RRTPSensorBatterySt; else funcRet = ENDBIT_ERROR; break;
		case 33: if (length == 1) ret = this->pCanShm->FLTPSensorLowPressure; else funcRet = ENDBIT_ERROR; break;
		case 34: if (length == 1) ret = this->pCanShm->FRTPSensorLowPressure; else funcRet = ENDBIT_ERROR; break;
		case 35: if (length == 1) ret = this->pCanShm->RLTPSensorLowPressure; else funcRet = ENDBIT_ERROR; break;
		case 36: if (length == 1) ret = this->pCanShm->RRTPSensorLowPressure; else funcRet = ENDBIT_ERROR; break;
		case 40: if (length == 8) ret = this->pCanShm->TyrePressureValue_FL; else funcRet = ENDBIT_ERROR; break;
		case 48: if (length == 8) ret = this->pCanShm->TyrePressureValue_FR; else funcRet = ENDBIT_ERROR; break;
		case 56: if (length == 8) ret = this->pCanShm->TyrePressureValue_RL; else funcRet = ENDBIT_ERROR; break;
		case 64: if (length == 8) ret = this->pCanShm->TyrePressureValue_RR; else funcRet = ENDBIT_ERROR; break;
		case 72: if (length == 8) ret = this->pCanShm->FLtyreTemperatureValue; else funcRet = ENDBIT_ERROR; break;
		case 80: if (length == 8) ret = this->pCanShm->FRtyreTemperatureValue; else funcRet = ENDBIT_ERROR; break;
		case 88: if (length == 8) ret = this->pCanShm->RLtyreTemperatureValue; else funcRet = ENDBIT_ERROR; break;
		case 96: if (length == 8) ret = this->pCanShm->RRtyreTemperatureValue; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case VCU_Diag_Req: { 
		switch(startBit)
		{
		case 504: if (length == 8) ret = this->pCanShm->VCU_Phy_Req_Data; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case VCU_Diag_Resp: { 
		switch(startBit)
		{
		case 504: if (length == 8) ret = this->pCanShm->VCU_Phy_Resp_Data; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case VHRmessage_BLE: { 
		switch(startBit)
		{
		case 0: if (length == 64) ret = this->pCanShm->Reserve_message; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case WCM_1: { 
		switch(startBit)
		{
		case 16: if (length == 1) ret = this->pCanShm->ForgetPhoneTip_WCM; else funcRet = ENDBIT_ERROR; break;
		case 17: if (length == 3) ret = this->pCanShm->ChargeStatus_WCM; else funcRet = ENDBIT_ERROR; break;
		case 20: if (length == 4) ret = this->pCanShm->FailureStatus_WCM; else funcRet = ENDBIT_ERROR; break;
		case 24: if (length == 3) ret = this->pCanShm->WorkStatus_WCM; else funcRet = ENDBIT_ERROR; break;
		case 28: if (length == 1) ret = this->pCanShm->WCMOccupySt; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case WCM_Diag_Req: { 
		switch(startBit)
		{
		case 504: if (length == 8) ret = this->pCanShm->WCM_Phy_Req_Data; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case WCM_Diag_Resp: { 
		switch(startBit)
		{
		case 504: if (length == 8) ret = this->pCanShm->WCM_Phy_Resp_Data; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case XCP_3: { 
		switch(startBit)
		{
		case 0: if (length == 64) ret = this->pCanShm->XCP_Data3; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case XCP_4: { 
		switch(startBit)
		{
		case 0: if (length == 64) ret = this->pCanShm->XCP_Data4; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case YAW_1: { 
		switch(startBit)
		{
		case 0: if (length == 8) ret = this->pCanShm->Checksum_YAW_1; else funcRet = ENDBIT_ERROR; break;
		case 8: if (length == 4) ret = this->pCanShm->LiveCounter_YAW_1; else funcRet = ENDBIT_ERROR; break;
		case 12: if (length == 12) ret = this->pCanShm->Acceleration_X_ACU; else funcRet = ENDBIT_ERROR; break;
		case 24: if (length == 12) ret = this->pCanShm->Acceleration_Y_ACU; else funcRet = ENDBIT_ERROR; break;
		case 38: if (length == 2) ret = this->pCanShm->SeatBeltSt_Driver; else funcRet = ENDBIT_ERROR; break;
		case 40: if (length == 16) ret = this->pCanShm->YawRate_ACU; else funcRet = ENDBIT_ERROR; break;
		case 56: if (length == 2) ret = this->pCanShm->LatSensorSt; else funcRet = ENDBIT_ERROR; break;
		case 58: if (length == 2) ret = this->pCanShm->LgtSensorSt; else funcRet = ENDBIT_ERROR; break;
		case 60: if (length == 1) ret = this->pCanShm->YRSCalibrateSt_ACU; else funcRet = ENDBIT_ERROR; break;
		case 61: if (length == 2) ret = this->pCanShm->YRSSt_ACU; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	default: funcRet = CANID_ERROR;  break;
	}
	return funcRet;
}//getCanValByStartBit

RETVAL ConfMMapClass::getCanValByStartBit(uint32_t can_id, uint16_t startBit, uint16_t endBit, uint64_t &ret)
{
	RETVAL funcRet = RET_OK;  int length = endBit - startBit + 1;
	if(length < 1) return STARTBIT_GREATER_ENDBIT;
	switch (can_id) 
	{
	case Notifier_SubscribeEventSettingSts: { 
		switch(startBit)
		{
		case 0: if (length == 8) ret = this->pVehCondSig->ChargeOnOffSts; else funcRet = ENDBIT_ERROR; break;
		case 8: if (length == 8) ret = this->pVehCondSig->ChargeStartTime_Hr; else funcRet = ENDBIT_ERROR; break;
		case 16: if (length == 8) ret = this->pVehCondSig->ChargeStartTime_Min; else funcRet = ENDBIT_ERROR; break;
		case 24: if (length == 8) ret = this->pVehCondSig->ChargeStopTime_Hr; else funcRet = ENDBIT_ERROR; break;
		case 32: if (length == 8) ret = this->pVehCondSig->ChargeStopTime_Min; else funcRet = ENDBIT_ERROR; break;
		case 40: if (length == 8) ret = this->pVehCondSig->ChargeReptModSet; else funcRet = ENDBIT_ERROR; break;
		case 48: if (length == 8) ret = this->pVehCondSig->ChargeMonReptSet; else funcRet = ENDBIT_ERROR; break;
		case 56: if (length == 8) ret = this->pVehCondSig->ChargeTuesReptSet; else funcRet = ENDBIT_ERROR; break;
		case 64: if (length == 8) ret = this->pVehCondSig->ChargeWedReptSet; else funcRet = ENDBIT_ERROR; break;
		case 72: if (length == 8) ret = this->pVehCondSig->ChargeThurReptSet; else funcRet = ENDBIT_ERROR; break;
		case 80: if (length == 8) ret = this->pVehCondSig->ChargeFriReptSet; else funcRet = ENDBIT_ERROR; break;
		case 88: if (length == 8) ret = this->pVehCondSig->ChargeSatReptSet; else funcRet = ENDBIT_ERROR; break;
		case 96: if (length == 8) ret = this->pVehCondSig->ChargeSunReptSet; else funcRet = ENDBIT_ERROR; break;
		case 104: if (length == 8) ret = this->pVehCondSig->OTAOnOffSts; else funcRet = ENDBIT_ERROR; break;
		case 112: if (length == 8) ret = this->pVehCondSig->OTAStartTime_Hr; else funcRet = ENDBIT_ERROR; break;
		case 120: if (length == 8) ret = this->pVehCondSig->OTAStartTime_Min; else funcRet = ENDBIT_ERROR; break;
		case 128: if (length == 8) ret = this->pVehCondSig->OTAStopTime_Hr; else funcRet = ENDBIT_ERROR; break;
		case 136: if (length == 8) ret = this->pVehCondSig->OTAStopTime_Min; else funcRet = ENDBIT_ERROR; break;
		case 144: if (length == 8) ret = this->pVehCondSig->OTARcptModSet; else funcRet = ENDBIT_ERROR; break;
		case 152: if (length == 8) ret = this->pVehCondSig->OTAMonRcptSet; else funcRet = ENDBIT_ERROR; break;
		case 160: if (length == 8) ret = this->pVehCondSig->OTATuesRcptSet; else funcRet = ENDBIT_ERROR; break;
		case 168: if (length == 8) ret = this->pVehCondSig->OTAWedRcptSet; else funcRet = ENDBIT_ERROR; break;
		case 176: if (length == 8) ret = this->pVehCondSig->OTATHurRcptSet; else funcRet = ENDBIT_ERROR; break;
		case 184: if (length == 8) ret = this->pVehCondSig->OTAFriRcptSet; else funcRet = ENDBIT_ERROR; break;
		case 192: if (length == 8) ret = this->pVehCondSig->OTASatRcptSet; else funcRet = ENDBIT_ERROR; break;
		case 200: if (length == 8) ret = this->pVehCondSig->OTASunRcptSet; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case Notifier_PetMode: { 
		switch(startBit)
		{
		case 0: if (length == 8) ret = this->pVehCondSig->PetModeSts; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case Notifier_SentryModSts: { 
		switch(startBit)
		{
		case 0: if (length == 8) ret = this->pVehCondSig->OnOffSts_1; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case Notifier_WashCarMode: { 
		switch(startBit)
		{
		case 0: if (length == 8) ret = this->pVehCondSig->WashCarMode; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case Notifier_CampingMode: { 
		switch(startBit)
		{
		case 0: if (length == 8) ret = this->pVehCondSig->CampModeSts; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case Notification_XCALLTelcoStsAndCALLTYPE: { 
		switch(startBit)
		{
		case 0: if (length == 8) ret = this->pVehCondSig->TelcoSts; else funcRet = ENDBIT_ERROR; break;
		case 8: if (length == 8) ret = this->pVehCondSig->CALLType; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case Notification_XCALLInfoPushAndActSrc: { 
		switch(startBit)
		{
		case 0: if (length == 8) ret = this->pVehCondSig->CALLActSrc; else funcRet = ENDBIT_ERROR; break;
		case 8: if (length == 8) ret = this->pVehCondSig->XCALLVehStsInfoPush; else funcRet = ENDBIT_ERROR; break;
		case 16: if (length == 8) ret = this->pVehCondSig->XCallDirection; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case Notification_RemLuggageUnCloseFb: { 
		switch(startBit)
		{
		case 0: if (length == 8) ret = this->pVehCondSig->ActvSts_1; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case Notification_SentryModAlarmSts: { 
		switch(startBit)
		{
		case 0: if (length == 8) ret = this->pVehCondSig->SentryModeAlarmSts; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case Notifier_ACFilerRpmNotifSt: { 
		switch(startBit)
		{
		case 0: if (length == 8) ret = this->pVehCondSig->OnOffSts_2; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case Notifier_CampingModeWarnSts: { 
		switch(startBit)
		{
		case 0: if (length == 8) ret = this->pVehCondSig->ActvSts_2; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case Notifier_PetModeWarnSts: { 
		switch(startBit)
		{
		case 0: if (length == 8) ret = this->pVehCondSig->PetModWarnSts; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	case Notifier_RemLuggageDoorUnlockEnableSts: { 
		switch(startBit)
		{
		case 0: if (length == 8) ret = this->pVehCondSig->EnaSts4; else funcRet = ENDBIT_ERROR; break;
		default: funcRet = STARTBIT_ERROR;  break;
		}
	} break;
	default: funcRet = CANID_ERROR;  break;
	}
	return funcRet;
}

std::string ConfMMapClass::enumToString(RETVAL value)
{
	auto it = enumStrings.find(value);
	if (it != enumStrings.end())
	{
		return it->second;
	}

	return "UNKNOWN";
}

void ConfMMapClass::initTransMap()
{
#if CAN_LOG_PRINT	
	this->mmCanSignal = {
		{ ACU_1, {EVandPTCAN, 8, false, false}},
		{ ACU_Diag_Req, {DiagCAN, 64, false, false}},
		{ ACU_Diag_Resp, {EVandPTCAN, 64, false, false}},
		{ ADC_1, {ChassisandADASCAN, 16, false, false}},
		{ ADC_2, {ChassisandADASCAN, 64, false, false}},
		{ ADC_3, {ChassisandADASCAN, 64, false, false}},
		{ ADC_4, {ChassisandADASCAN, 64, false, false}},
		{ ADC_Diag_Req, {DiagCAN, 64, false, false}},
		{ ADC_Diag_Resp, {ChassisandADASCAN, 64, false, false}},
		{ ADC_indentify, {ChassisandADASCAN, 16, false, false}},
		{ AMP_Diag_Req, {DiagCAN, 64, false, false}},
		{ AMP_Diag_Resp, {InfoCAN, 64, false, false}},
		{ APA_1, {ChassisandADASCAN, 16, false, false}},
		{ APA_2, {ChassisandADASCAN, 16, false, false}},
		{ APC_1, {ChassisandADASCAN, 8, false, false}},
		{ APC_2, {ChassisandADASCAN, 24, false, false}},
		{ APC_3, {ChassisandADASCAN, 48, false, false}},
		{ APC_4, {ChassisandADASCAN, 8, false, false}},
		{ APC_6, {ChassisandADASCAN, 24, false, false}},
		{ ATC_1, {CGW, 48, false, false}},
		{ ATC_2, {CGW, 24, false, false}},
		{ ATC_3, {ComfCAN, 48, false, false}},
		{ ATC_4, {CGW, 16, false, false}},
		{ BCM_1, {ComfCAN, 64, false, false}},
		{ BCM_Diag_Req, {DiagCAN, 64, false, false}},
		{ BCM_Diag_Resp, {ComfCAN, 64, false, false}},
		{ BCM_test_IDS, {ComfCAN, 16, false, false}},
		{ BLE_1, {ComfCAN, 32, false, false}},
		{ BLE_Diag_Req, {DiagCAN, 64, false, false}},
		{ BLE_Diag_Resp, {ComfCAN, 64, false, false}},
		{ BMS_1, {EVandPTCAN, 32, false, false}},
		{ BMS_2, {EVandPTCAN, 16, false, false}},
		{ BMS_3, {EVandPTCAN, 64, false, false}},
		{ BMS_4, {EVandPTCAN, 32, false, false}},
		{ BMS_CellTemp, {EVandPTCAN, 64, false, false}},
		{ BMS_CellVoltage1, {EVandPTCAN, 64, false, false}},
		{ BMS_CellVoltage2, {EVandPTCAN, 64, false, false}},
		{ BMS_CellVoltage3, {EVandPTCAN, 64, false, false}},
		{ BMS_CellVoltage4, {EVandPTCAN, 64, false, false}},
		{ BMS_CellVoltage5, {EVandPTCAN, 64, false, false}},
		{ BMS_CellVoltage6, {EVandPTCAN, 64, false, false}},
		{ BMS_CellVoltage7, {EVandPTCAN, 64, false, false}},
		{ BMS_CellVoltage8, {EVandPTCAN, 64, false, false}},
		{ BMS_Charging_1, {EVandPTCAN, 32, false, false}},
		{ BMS_Config, {EVandPTCAN, 32, false, false}},
		{ BMS_Diag, {EVandPTCAN, 32, false, false}},
		{ BMS_Diag_Req, {DiagCAN, 64, false, false}},
		{ BMS_Diag_Resp, {EVandPTCAN, 64, false, false}},
		{ BMS_Finish, {EVandPTCAN, 24, false, false}},
		{ CGW_1, {CGW, 64, false, false}},
		{ CGW_2, {CGW, 64, false, false}},
		{ CGW_3, {CGW, 32, false, false}},
		{ CGW_4, {CGW, 32, false, false}},
		{ CGW_5, {CGW, 32, false, false}},
		{ CGW_Diag_Req, {DiagCAN, 64, false, false}},
		{ CGW_Diag_Resp, {CGW, 64, false, false}},
		{ Charger_1, {EVandPTCAN, 24, false, false}},
		{ compressor_1, {EVandPTCAN, 16, false, false}},
		{ Compressor_Diag_Req, {DiagCAN, 64, false, false}},
		{ Compressor_Diag_Resp, {EVandPTCAN, 64, false, false}},
		{ CSC_1, {EVandPTCAN, 8, false, false}},
		{ DCDC_1, {EVandPTCAN, 16, false, false}},
		{ DCDC_Diag_Req, {DiagCAN, 64, false, false}},
		{ DCDC_Diag_Resp, {EVandPTCAN, 64, false, false}},
		{ DDCU_1, {ComfCAN, 16, false, false}},
		{ Diag_Fun_Req, {DiagCAN, 64, false, false}},
		{ DMS_1, {InfoCAN, 16, false, false}},
		{ DP_1, {InfoCAN, 8, false, false}},
		{ DSCU_1, {ComfCAN, 32, false, false}},
		{ DSCU_Diag_Req, {DiagCAN, 64, false, false}},
		{ DSCU_Diag_Resp, {ComfCAN, 64, false, false}},
		{ EEM_2, {CGW, 8, false, false}},
		{ EGSM_1, {EVandPTCAN, 8, false, false}},
		{ EMS_1, {EVandPTCAN, 32, false, false}},
		{ EMS_2, {EVandPTCAN, 32, false, false}},
		{ EMS_Diag_Req, {DiagCAN, 64, false, false}},
		{ EMS_Diag_Resp, {EVandPTCAN, 64, false, false}},
		{ EPB_1, {ChassisandADASCAN, 16, false, false}},
		{ EPS_1, {ChassisandADASCAN, 32, false, false}},
		{ EPS_2, {ChassisandADASCAN, 16, false, false}},
		{ EPS_Diag_Req, {DiagCAN, 64, false, false}},
		{ EPS_Diag_Resp, {ChassisandADASCAN, 64, false, false}},
		{ ESP_1, {ChassisandADASCAN, 32, false, false}},
		{ ESP_2, {ChassisandADASCAN, 32, false, false}},
		{ ESP_3, {ChassisandADASCAN, 8, false, false}},
		{ ESP_Tyre, {ChassisandADASCAN, 8, false, false}},
		{ FL_Diag_Req, {DiagCAN, 64, false, false}},
		{ FL_Diag_Resp, {ChassisandADASCAN, 64, false, false}},
		{ FR_Diag_Req, {DiagCAN, 64, false, false}},
		{ FR_Diag_Resp, {ChassisandADASCAN, 64, false, false}},
		{ Fradar_1, {ChassisandADASCAN, 8, false, false}},
		{ Fradar_Diag_Req, {DiagCAN, 64, false, false}},
		{ Fradar_Diag_Resp, {ChassisandADASCAN, 64, false, false}},
		{ GCU_Diag_Req, {DiagCAN, 64, false, false}},
		{ GCU_Diag_Resp, {EVandPTCAN, 64, false, false}},
		{ GPS_1, {CGW, 24, false, false}},
		{ GW_indentify, {CGW, 16, false, false}},
		{ HCU_EV_1, {EVandPTCAN, 32, false, false}},
		{ HCU_EV_2, {EVandPTCAN, 16, false, false}},
		{ HCU_PT_1, {EVandPTCAN, 48, false, false}},
		{ HCU_PT_2, {EVandPTCAN, 16, false, false}},
		{ HCU_PT_3, {EVandPTCAN, 32, false, false}},
		{ HU_1, {InfoCAN, 64, false, false}},
		{ HU_2, {InfoCAN, 64, false, false}},
		{ HU_3, {InfoCAN, 24, false, false}},
		{ IBC_Diag_Req, {DiagCAN, 64, false, false}},
		{ IBC_Diag_Resp, {ChassisandADASCAN, 64, false, false}},
		{ IC_1, {InfoCAN, 32, false, false}},
		{ IC_2, {InfoCAN, 48, false, false}},
		{ IC_3, {InfoCAN, 64, false, false}},
		{ IC_4, {InfoCAN, 16, false, false}},
		{ IFC_Diag_Req, {DiagCAN, 64, false, false}},
		{ IFC_Diag_Resp, {ChassisandADASCAN, 64, false, false}},
		{ IVI_Diag_Req, {DiagCAN, 64, false, false}},
		{ IVI_Diag_Resp, {InfoCAN, 64, false, false}},
		{ IVI_indentify, {InfoCAN, 16, false, false}},
		{ LCDA_1, {ChassisandADASCAN, 16, false, false}},
		{ LCDAM_Diag_Req, {DiagCAN, 64, false, false}},
		{ LCDAM_Diag_Resp, {ChassisandADASCAN, 64, false, false}},
		{ LCDAS_Diag_Req, {DiagCAN, 64, false, false}},
		{ LCDAS_Diag_Resp, {ChassisandADASCAN, 64, false, false}},
		{ MCU1_1, {EVandPTCAN, 16, false, false}},
		{ MCU1_2, {EVandPTCAN, 16, false, false}},
		{ MCU1_3, {EVandPTCAN, 64, false, false}},
		{ MCU_Diag_Req, {DiagCAN, 64, false, false}},
		{ MCU_Diag_Resp, {EVandPTCAN, 64, false, false}},
		{ NM_ADC, {ChassisandADASCAN, 8, false, false}},
		{ NM_AMP, {InfoCAN, 8, false, false}},
		{ NM_BCM, {ComfCAN, 8, false, false}},
		{ NM_BLE, {ComfCAN, 8, false, false}},
		{ NM_BMS, {EVandPTCAN, 8, false, false}},
		{ NM_CR_RL, {ChassisandADASCAN, 8, false, false}},
		{ NM_CR_RR, {ChassisandADASCAN, 8, false, false}},
		{ NM_DCDC, {EVandPTCAN, 8, false, false}},
		{ NM_DSCU, {ComfCAN, 8, false, false}},
		{ NM_EMS, {ChassisandADASCAN, 8, false, false}},
		{ NM_EPB, {ChassisandADASCAN, 8, false, false}},
		{ NM_GCU, {EVandPTCAN, 8, false, false}},
		{ NM_GW, {CGW, 8, false, false}},
		{ NM_IBC, {ChassisandADASCAN, 8, false, false}},
		{ NM_IVI, {InfoCAN, 8, false, false}},
		{ NM_MCU1, {EVandPTCAN, 8, false, false}},
		{ NM_PLG, {ComfCAN, 8, false, false}},
		{ NM_PSCU, {ComfCAN, 8, false, false}},
		{ NM_SCS, {EVandPTCAN, 8, false, false}},
		{ NM_VCU, {ChassisandADASCAN, 8, false, false}},
		{ NM_WCM, {InfoCAN, 8, false, false}},
		{ PDC_1, {ChassisandADASCAN, 32, false, false}},
		{ PDC_Diag_Req, {DiagCAN, 64, false, false}},
		{ PDC_Diag_Resp, {ChassisandADASCAN, 64, false, false}},
		{ PDCU_1, {ComfCAN, 16, false, false}},
		{ PLG_1, {ComfCAN, 16, false, false}},
		{ PLG_Diag_Req, {DiagCAN, 64, false, false}},
		{ PLG_Diag_Resp, {ComfCAN, 64, false, false}},
		{ PSCU_1, {ComfCAN, 32, false, false}},
		{ PSCU_Diag_Req, {DiagCAN, 64, false, false}},
		{ PSCU_Diag_Resp, {ComfCAN, 64, false, false}},
		{ SCS_1, {EVandPTCAN, 8, false, false}},
		{ SCS_Diag_Req, {DiagCAN, 64, false, false}},
		{ SCS_Diag_Resp, {EVandPTCAN, 64, false, false}},
		{ TBOX_1, {CGW, 32, false, false}},
		{ TPMS_1, {ComfCAN, 16, false, false}},
		{ VCU_Diag_Req, {DiagCAN, 64, false, false}},
		{ VCU_Diag_Resp, {EVandPTCAN, 64, false, false}},
		{ VHRmessage_BLE, {ComfCAN, 8, false, false}},
		{ WCM_1, {InfoCAN, 16, false, false}},
		{ WCM_Diag_Req, {DiagCAN, 64, false, false}},
		{ WCM_Diag_Resp, {InfoCAN, 64, false, false}},
		{ XCP_3, {CGW, 16, false, false}},
		{ XCP_4, {CGW, 16, false, false}},
		{ YAW_1, {EVandPTCAN, 8, false, false}},
	}; //mmCanSignal
#endif
	this->soaConfigMap = {
		{"ExtrMirrAutoHeatEnaSts", &pActiveInfo->ExtrMirrAutoHeatEnaSts},
		{"BackSoothingModeSt_D", &pActiveInfo->BackSoothingModeSt_D},
		{"BackSoothingModeSt_P", &pActiveInfo->BackSoothingModeSt_P},
		{"MassageModeSt_D", &pActiveInfo->MassageModeSt_D},
		{"MassageModeSt_P", &pActiveInfo->MassageModeSt_P},
		{"MassageIntensityLevelSt_D", &pActiveInfo->MassageIntensityLevelSt_D},
		{"MassageIntensityLevelSt_P", &pActiveInfo->MassageIntensityLevelSt_P},
		{"ExitLtgTiSet", &pActiveInfo->ExitLtgTiSet},
		
	};
}

#if 0 //OTA不再需要
void ConfMMapClass::flushOTAStorageCanInfo(int can_id, BYTE can_data[])
{
    if (pOTAStorageCanInfo->storageFlag && can_id == pOTAStorageCanInfo->storageCanId) {
        //std::thread tStorageCanInfo([=]() {
            LOG_Dbg("flushCanInfo start");
            //sem_wait(&pOTAStorageCanInfo->semaphore);
            memset(pOTAStorageCanInfo->can_data, 0, MAX_CAN_SIZE);
            memcpy(pOTAStorageCanInfo->can_data, can_data, std::get<1>(mmCanSignal[(CanIdNum)can_id])); //mmCanValidLen[(CanIdNum)can_id]
            pOTAStorageCanInfo->ret = RET_OK;
            //sem_post(&pOTAStorageCanInfo->semaphore);
            LOG_Dbg("flushCanInfo end");
        //});
        //tStorageCanInfo.detach();
    }
}

void  ConfMMapClass::setOTAStorageCanID(CanIdNum canid, bool needStorage)
{
	//sem_wait(&pOTAStorageCanInfo->semaphore);
	if(needStorage){
		pOTAStorageCanInfo->storageFlag = true;
		pOTAStorageCanInfo->storageCanId = canid;
	} else {
		pOTAStorageCanInfo->storageFlag = false;
	}
	memset(pOTAStorageCanInfo->can_data,0,MAX_CAN_SIZE);
	pOTAStorageCanInfo->ret = CANINFO_INVALID;
	//sem_post(&pOTAStorageCanInfo->semaphore);
	return;
}

RETVAL  ConfMMapClass::getOTAStorageCanInfo(TboxOTAStorageCanInfo_g &caninfo)
{
	if(!pOTAStorageCanInfo->storageFlag){
		return SROTRAGEFLAG_ERROR;
	}
	if(RET_OK != pOTAStorageCanInfo->ret){
		return pOTAStorageCanInfo->ret;
	}
	LOG_Dbg("getOTAStorageCanInfo start");
	//sem_wait(&pOTAStorageCanInfo->semaphore);
	memcpy(caninfo.data, pOTAStorageCanInfo->can_data, MAX_CAN_SIZE);
	caninfo.channel = std::get<0>(mmCanSignal[pOTAStorageCanInfo->storageCanId]);//mmCanTransmitter[pOTAStorageCanInfo->storageCanId];
	caninfo.len	  = std::get<1>(mmCanSignal[pOTAStorageCanInfo->storageCanId]);//mmCanValidLen[pOTAStorageCanInfo->storageCanId];
	caninfo.canid = pOTAStorageCanInfo->storageCanId;
	//sem_post(&pOTAStorageCanInfo->semaphore);
	LOG_Dbg("getOTAStorageCanInfo end");
	return 	RET_OK;
}
#endif
bool ConfMMapClass::checkConfMMapStructSize(size_t caninfo,size_t activeInfo,size_t otastorage, const char* filename)
{
	if(caninfo != sizeof(CanInfo_s))
		LOG_Info("checkConfMMapStructSize caninfo: app size:%ld != so size:%ld\n", caninfo, sizeof(CanInfo_s) );
	if(activeInfo != sizeof(TboxActiveInfo))
		LOG_Info("checkConfMMapStructSize activeInfo: app size:%ld != so size:%ld\n", activeInfo, sizeof(TboxActiveInfo));
	if(otastorage != sizeof(TboxOTAStorageCanInfo))
		LOG_Info("checkConfMMapStructSize otastorage: app size:%ld != so size:%ld\n", otastorage, sizeof(TboxOTAStorageCanInfo) );
	
	//DBC_FILE_NAME start
	const char* dbcFileName = "FAW_E541_CGW_CGW_CANFDDBC_V5.4.dbc";
	//DBC_FILE_NAME end
	LOG_Info("The current libconfMMap.so depends on the file:%s \n",dbcFileName);	
	LOG_Info("The current ConfMMapClass.h depends on the file:%s \n",filename);
			
	return (caninfo == sizeof(CanInfo_s) && activeInfo == sizeof(TboxActiveInfo) && otastorage == sizeof(TboxOTAStorageCanInfo)
		&& 0 == strcmp(filename,dbcFileName));
}

void ConfMMapClass::setCanInfoBySigName(string sigName,LLWORD val)
{
	LOG_Info("setCanInfoBySigName sigName:%s val: %ld\n", sigName.c_str(), val );	
	//setCanInfoBySigName start
	if(sigName == "ACU_1_Valid"){ this->pCanShm->ACU_1_Valid=val;}
	else if(sigName == "Checksum_ACU_1"){ this->pCanShm->Checksum_ACU_1=val;}
	else if(sigName == "LiveCounter_ACU_1"){ this->pCanShm->LiveCounter_ACU_1=val;}
	else if(sigName == "CrashInfo"){ this->pCanShm->CrashInfo=val;}
	else if(sigName == "SysSt_ACU"){ this->pCanShm->SysSt_ACU=val;}
	else if(sigName == "SeatbeltWarningCmd_Driver"){ this->pCanShm->SeatbeltWarningCmd_Driver=val;}
	else if(sigName == "SeatbeltWarningCmd_Passenger"){ this->pCanShm->SeatbeltWarningCmd_Passenger=val;}
	else if(sigName == "SeatbeltWarningCmd_RL"){ this->pCanShm->SeatbeltWarningCmd_RL=val;}
	else if(sigName == "SeatbeltWarningCmd_RM"){ this->pCanShm->SeatbeltWarningCmd_RM=val;}
	else if(sigName == "SeatbeltWarningCmd_RR"){ this->pCanShm->SeatbeltWarningCmd_RR=val;}
	else if(sigName == "PassengerSeatOccupySt"){ this->pCanShm->PassengerSeatOccupySt=val;}
	else if(sigName == "SeatOccupySt_RL"){ this->pCanShm->SeatOccupySt_RL=val;}
	else if(sigName == "SeatOccupySt_RM"){ this->pCanShm->SeatOccupySt_RM=val;}
	else if(sigName == "SeatOccupySt_RR"){ this->pCanShm->SeatOccupySt_RR=val;}
	else if(sigName == "SeatBeltSt_RL"){ this->pCanShm->SeatBeltSt_RL=val;}
	else if(sigName == "SeatBeltSt_RM"){ this->pCanShm->SeatBeltSt_RM=val;}
	else if(sigName == "SeatBeltSt_RR"){ this->pCanShm->SeatBeltSt_RR=val;}
	else if(sigName == "SeatBeltSt_Passenger"){ this->pCanShm->SeatBeltSt_Passenger=val;}
	else if(sigName == "ACU_Diag_Req_Valid"){ this->pCanShm->ACU_Diag_Req_Valid=val;}
	else if(sigName == "ACU_Phy_Req_Data"){ this->pCanShm->ACU_Phy_Req_Data=val;}
	else if(sigName == "ACU_Diag_Resp_Valid"){ this->pCanShm->ACU_Diag_Resp_Valid=val;}
	else if(sigName == "ACU_Phy_Resp_Data"){ this->pCanShm->ACU_Phy_Resp_Data=val;}
	else if(sigName == "ADC_1_Valid"){ this->pCanShm->ADC_1_Valid=val;}
	else if(sigName == "Checksum_ADC_1"){ this->pCanShm->Checksum_ADC_1=val;}
	else if(sigName == "LiveCounter_ADC_1"){ this->pCanShm->LiveCounter_ADC_1=val;}
	else if(sigName == "ADC_CoolingFlowReq"){ this->pCanShm->ADC_CoolingFlowReq=val;}
	else if(sigName == "ADC_CoolingFlowReqSt"){ this->pCanShm->ADC_CoolingFlowReqSt=val;}
	else if(sigName == "ADC_2_Valid"){ this->pCanShm->ADC_2_Valid=val;}
	else if(sigName == "PktType"){ this->pCanShm->PktType=val;}
	else if(sigName == "RunMode"){ this->pCanShm->RunMode=val;}
	else if(sigName == "Ver"){ this->pCanShm->Ver=val;}
	else if(sigName == "DmStatus0"){ this->pCanShm->DmStatus0=val;}
	else if(sigName == "DmStatus1"){ this->pCanShm->DmStatus1=val;}
	else if(sigName == "DmStatus2"){ this->pCanShm->DmStatus2=val;}
	else if(sigName == "DmStatus3"){ this->pCanShm->DmStatus3=val;}
	else if(sigName == "DmStatus4"){ this->pCanShm->DmStatus4=val;}
	else if(sigName == "DmStatus5"){ this->pCanShm->DmStatus5=val;}
	else if(sigName == "SubSys3RstReason"){ this->pCanShm->SubSys3RstReason=val;}
	else if(sigName == "LogicFsmState"){ this->pCanShm->LogicFsmState=val;}
	else if(sigName == "SubSys1HeartStatus"){ this->pCanShm->SubSys1HeartStatus=val;}
	else if(sigName == "SubSys2HeartStatus"){ this->pCanShm->SubSys2HeartStatus=val;}
	else if(sigName == "VoltEnv"){ this->pCanShm->VoltEnv=val;}
	else if(sigName == "TempEnv"){ this->pCanShm->TempEnv=val;}
	else if(sigName == "DmLogicEnv"){ this->pCanShm->DmLogicEnv=val;}
	else if(sigName == "DmPwrCntEnv"){ this->pCanShm->DmPwrCntEnv=val;}
	else if(sigName == "EnvResv"){ this->pCanShm->EnvResv=val;}
	else if(sigName == "Volt0Val"){ this->pCanShm->Volt0Val=val;}
	else if(sigName == "Volt1Val"){ this->pCanShm->Volt1Val=val;}
	else if(sigName == "DomainTemp1H"){ this->pCanShm->DomainTemp1H=val;}
	else if(sigName == "DomainTemp1L"){ this->pCanShm->DomainTemp1L=val;}
	else if(sigName == "DomainTemp2H"){ this->pCanShm->DomainTemp2H=val;}
	else if(sigName == "DomainTemp2L"){ this->pCanShm->DomainTemp2L=val;}
	else if(sigName == "DomainTemp3H"){ this->pCanShm->DomainTemp3H=val;}
	else if(sigName == "DomainTemp3L"){ this->pCanShm->DomainTemp3L=val;}
	else if(sigName == "Power0Status"){ this->pCanShm->Power0Status=val;}
	else if(sigName == "Power1Status"){ this->pCanShm->Power1Status=val;}
	else if(sigName == "IOPowerStatus"){ this->pCanShm->IOPowerStatus=val;}
	else if(sigName == "CtrlPowerStatus"){ this->pCanShm->CtrlPowerStatus=val;}
	else if(sigName == "DmAccEnSignal"){ this->pCanShm->DmAccEnSignal=val;}
	else if(sigName == "DmPwr1EnSignal0"){ this->pCanShm->DmPwr1EnSignal0=val;}
	else if(sigName == "DmPwr1EnSignal1"){ this->pCanShm->DmPwr1EnSignal1=val;}
	else if(sigName == "DmPwr2EnSignal"){ this->pCanShm->DmPwr2EnSignal=val;}
	else if(sigName == "DmEnSignalResv"){ this->pCanShm->DmEnSignalResv=val;}
	else if(sigName == "DmPwr1FaultSignal0"){ this->pCanShm->DmPwr1FaultSignal0=val;}
	else if(sigName == "DmPwr1FaultSignal1"){ this->pCanShm->DmPwr1FaultSignal1=val;}
	else if(sigName == "DmPmu1FaultSignal0"){ this->pCanShm->DmPmu1FaultSignal0=val;}
	else if(sigName == "DmPmu1FaultSignal1"){ this->pCanShm->DmPmu1FaultSignal1=val;}
	else if(sigName == "DmPmu2FaultSignal0"){ this->pCanShm->DmPmu2FaultSignal0=val;}
	else if(sigName == "DmPmu2FaultSignal1"){ this->pCanShm->DmPmu2FaultSignal1=val;}
	else if(sigName == "DmFaultSignalResv"){ this->pCanShm->DmFaultSignalResv=val;}
	else if(sigName == "DmPwr1AdcState0"){ this->pCanShm->DmPwr1AdcState0=val;}
	else if(sigName == "DmPwr1AdcState1"){ this->pCanShm->DmPwr1AdcState1=val;}
	else if(sigName == "DmPwr2AdcState0"){ this->pCanShm->DmPwr2AdcState0=val;}
	else if(sigName == "DmPwr2AdcState1"){ this->pCanShm->DmPwr2AdcState1=val;}
	else if(sigName == "Pmu1VoltAdcState0"){ this->pCanShm->Pmu1VoltAdcState0=val;}
	else if(sigName == "Pmu1VoltAdcState1"){ this->pCanShm->Pmu1VoltAdcState1=val;}
	else if(sigName == "Pmu2VoltAdcState0"){ this->pCanShm->Pmu2VoltAdcState0=val;}
	else if(sigName == "Pmu2VoltAdcState1"){ this->pCanShm->Pmu2VoltAdcState1=val;}
	else if(sigName == "LSubSysPwrOnReason"){ this->pCanShm->LSubSysPwrOnReason=val;}
	else if(sigName == "LNmState"){ this->pCanShm->LNmState=val;}
	else if(sigName == "LRecoveryState"){ this->pCanShm->LRecoveryState=val;}
	else if(sigName == "LLogicSlpState"){ this->pCanShm->LLogicSlpState=val;}
	else if(sigName == "LPwrOnMonEnable"){ this->pCanShm->LPwrOnMonEnable=val;}
	else if(sigName == "LRsvBit"){ this->pCanShm->LRsvBit=val;}
	else if(sigName == "LSysMonitorState"){ this->pCanShm->LSysMonitorState=val;}
	else if(sigName == "Lreserved"){ this->pCanShm->Lreserved=val;}
	else if(sigName == "LPwrOnTimeOutCnt"){ this->pCanShm->LPwrOnTimeOutCnt=val;}
	else if(sigName == "LWakeUpTimeoutCnt"){ this->pCanShm->LWakeUpTimeoutCnt=val;}
	else if(sigName == "LSleepTimeoutCnt"){ this->pCanShm->LSleepTimeoutCnt=val;}
	else if(sigName == "LSleepSubSys2_TOC"){ this->pCanShm->LSleepSubSys2_TOC=val;}
	else if(sigName == "LPowerOnCnt"){ this->pCanShm->LPowerOnCnt=val;}
	else if(sigName == "LWakeUpCnt"){ this->pCanShm->LWakeUpCnt=val;}
	else if(sigName == "LSleepCnt"){ this->pCanShm->LSleepCnt=val;}
	else if(sigName == "LSubSys2SleepCnt"){ this->pCanShm->LSubSys2SleepCnt=val;}
	else if(sigName == "LPowerOnAbortCnt"){ this->pCanShm->LPowerOnAbortCnt=val;}
	else if(sigName == "LWakeUpAbortCnt"){ this->pCanShm->LWakeUpAbortCnt=val;}
	else if(sigName == "LSleepAbortCnt"){ this->pCanShm->LSleepAbortCnt=val;}
	else if(sigName == "LSys2SleepAbortCnt"){ this->pCanShm->LSys2SleepAbortCnt=val;}
	else if(sigName == "LpmReservedByte"){ this->pCanShm->LpmReservedByte=val;}
	else if(sigName == "SmHssState"){ this->pCanShm->SmHssState=val;}
	else if(sigName == "SmArbitOper"){ this->pCanShm->SmArbitOper=val;}
	else if(sigName == "SmArbitRes"){ this->pCanShm->SmArbitRes=val;}
	else if(sigName == "SmAutoPowerOnSoc"){ this->pCanShm->SmAutoPowerOnSoc=val;}
	else if(sigName == "SmFmEnableA"){ this->pCanShm->SmFmEnableA=val;}
	else if(sigName == "SmSwitchLoaderEnb"){ this->pCanShm->SmSwitchLoaderEnb=val;}
	else if(sigName == "SmEnableSwtchSt"){ this->pCanShm->SmEnableSwtchSt=val;}
	else if(sigName == "SmfwUpg"){ this->pCanShm->SmfwUpg=val;}
	else if(sigName == "SmUpgradeFlag"){ this->pCanShm->SmUpgradeFlag=val;}
	else if(sigName == "SmOfflineMode"){ this->pCanShm->SmOfflineMode=val;}
	else if(sigName == "SmCommCtlMode"){ this->pCanShm->SmCommCtlMode=val;}
	else if(sigName == "SmRsvBits"){ this->pCanShm->SmRsvBits=val;}
	else if(sigName == "SmProdlineMode"){ this->pCanShm->SmProdlineMode=val;}
	else if(sigName == "SmFbdSocPwrOn"){ this->pCanShm->SmFbdSocPwrOn=val;}
	else if(sigName == "SmOpType"){ this->pCanShm->SmOpType=val;}
	else if(sigName == "SmRsvBit"){ this->pCanShm->SmRsvBit=val;}
	else if(sigName == "SmFmEnableB"){ this->pCanShm->SmFmEnableB=val;}
	else if(sigName == "SmOpReason"){ this->pCanShm->SmOpReason=val;}
	else if(sigName == "SmOpResult"){ this->pCanShm->SmOpResult=val;}
	else if(sigName == "SmHbeatRxState"){ this->pCanShm->SmHbeatRxState=val;}
	else if(sigName == "SmPsmDisableBit"){ this->pCanShm->SmPsmDisableBit=val;}
	else if(sigName == "SmHeartBeatContent"){ this->pCanShm->SmHeartBeatContent=val;}
	else if(sigName == "SmHeartbeatSocMap"){ this->pCanShm->SmHeartbeatSocMap=val;}
	else if(sigName == "TIME_MONTH"){ this->pCanShm->TIME_MONTH=val;}
	else if(sigName == "TIME_YEAR"){ this->pCanShm->TIME_YEAR=val;}
	else if(sigName == "TIME_DAY"){ this->pCanShm->TIME_DAY=val;}
	else if(sigName == "TIME_Hour"){ this->pCanShm->TIME_Hour=val;}
	else if(sigName == "TIME_Minute"){ this->pCanShm->TIME_Minute=val;}
	else if(sigName == "TIME_Second"){ this->pCanShm->TIME_Second=val;}
	else if(sigName == "StartUpCnt"){ this->pCanShm->StartUpCnt=val;}
	else if(sigName == "SsStatus0"){ this->pCanShm->SsStatus0=val;}
	else if(sigName == "SsStatus1"){ this->pCanShm->SsStatus1=val;}
	else if(sigName == "SsStatus2"){ this->pCanShm->SsStatus2=val;}
	else if(sigName == "SsStatus3"){ this->pCanShm->SsStatus3=val;}
	else if(sigName == "SsStatus4"){ this->pCanShm->SsStatus4=val;}
	else if(sigName == "SsStatus5"){ this->pCanShm->SsStatus5=val;}
	else if(sigName == "SsStatus6"){ this->pCanShm->SsStatus6=val;}
	else if(sigName == "ADC_3_Valid"){ this->pCanShm->ADC_3_Valid=val;}
	else if(sigName == "AlarmPktType"){ this->pCanShm->AlarmPktType=val;}
	else if(sigName == "AlarmPktCount"){ this->pCanShm->AlarmPktCount=val;}
	else if(sigName == "AlarmNum"){ this->pCanShm->AlarmNum=val;}
	else if(sigName == "AlarmFaultId0"){ this->pCanShm->AlarmFaultId0=val;}
	else if(sigName == "AlarmKeyPara0"){ this->pCanShm->AlarmKeyPara0=val;}
	else if(sigName == "AlarmFaultId1"){ this->pCanShm->AlarmFaultId1=val;}
	else if(sigName == "AlarmKeyPara1"){ this->pCanShm->AlarmKeyPara1=val;}
	else if(sigName == "AlarmFaultId2"){ this->pCanShm->AlarmFaultId2=val;}
	else if(sigName == "AlarmKeyPara2"){ this->pCanShm->AlarmKeyPara2=val;}
	else if(sigName == "AlarmFaultId3"){ this->pCanShm->AlarmFaultId3=val;}
	else if(sigName == "AlarmKeyPara3"){ this->pCanShm->AlarmKeyPara3=val;}
	else if(sigName == "AlarmFaultId4"){ this->pCanShm->AlarmFaultId4=val;}
	else if(sigName == "AlarmKeyPara4"){ this->pCanShm->AlarmKeyPara4=val;}
	else if(sigName == "AlarmFaultId5"){ this->pCanShm->AlarmFaultId5=val;}
	else if(sigName == "AlarmKeyPara5"){ this->pCanShm->AlarmKeyPara5=val;}
	else if(sigName == "AlarmFaultId6"){ this->pCanShm->AlarmFaultId6=val;}
	else if(sigName == "AlarmKeyPara6"){ this->pCanShm->AlarmKeyPara6=val;}
	else if(sigName == "AlarmFaultId7"){ this->pCanShm->AlarmFaultId7=val;}
	else if(sigName == "AlarmKeyPara7"){ this->pCanShm->AlarmKeyPara7=val;}
	else if(sigName == "AlarmFaultId8"){ this->pCanShm->AlarmFaultId8=val;}
	else if(sigName == "AlarmKeyPara8"){ this->pCanShm->AlarmKeyPara8=val;}
	else if(sigName == "AlarmFaultId9"){ this->pCanShm->AlarmFaultId9=val;}
	else if(sigName == "AlarmKeyPara9"){ this->pCanShm->AlarmKeyPara9=val;}
	else if(sigName == "AlarmFaultId10"){ this->pCanShm->AlarmFaultId10=val;}
	else if(sigName == "AlarmKeyPara10"){ this->pCanShm->AlarmKeyPara10=val;}
	else if(sigName == "AlarmFaultId11"){ this->pCanShm->AlarmFaultId11=val;}
	else if(sigName == "AlarmKeyPara11"){ this->pCanShm->AlarmKeyPara11=val;}
	else if(sigName == "AlarmFaultId12"){ this->pCanShm->AlarmFaultId12=val;}
	else if(sigName == "AlarmKeyPara12"){ this->pCanShm->AlarmKeyPara12=val;}
	else if(sigName == "AlarmFaultId13"){ this->pCanShm->AlarmFaultId13=val;}
	else if(sigName == "AlarmKeyPara13"){ this->pCanShm->AlarmKeyPara13=val;}
	else if(sigName == "AlarmFaultId14"){ this->pCanShm->AlarmFaultId14=val;}
	else if(sigName == "AlarmKeyPara14"){ this->pCanShm->AlarmKeyPara14=val;}
	else if(sigName == "AlarmRsv"){ this->pCanShm->AlarmRsv=val;}
	else if(sigName == "ADC_4_Valid"){ this->pCanShm->ADC_4_Valid=val;}
	else if(sigName == "EventType"){ this->pCanShm->EventType=val;}
	else if(sigName == "EventSubModule"){ this->pCanShm->EventSubModule=val;}
	else if(sigName == "EventInfo0"){ this->pCanShm->EventInfo0=val;}
	else if(sigName == "EventInfo1"){ this->pCanShm->EventInfo1=val;}
	else if(sigName == "EventInfo2"){ this->pCanShm->EventInfo2=val;}
	else if(sigName == "EventInfo3"){ this->pCanShm->EventInfo3=val;}
	else if(sigName == "EventInfo4"){ this->pCanShm->EventInfo4=val;}
	else if(sigName == "EventInfo5"){ this->pCanShm->EventInfo5=val;}
	else if(sigName == "EventInfo6"){ this->pCanShm->EventInfo6=val;}
	else if(sigName == "EventInfo7"){ this->pCanShm->EventInfo7=val;}
	else if(sigName == "EventInfo8"){ this->pCanShm->EventInfo8=val;}
	else if(sigName == "EventInfo9"){ this->pCanShm->EventInfo9=val;}
	else if(sigName == "EventInfo10"){ this->pCanShm->EventInfo10=val;}
	else if(sigName == "EventInfo11"){ this->pCanShm->EventInfo11=val;}
	else if(sigName == "EventInfo12"){ this->pCanShm->EventInfo12=val;}
	else if(sigName == "EventInfo13"){ this->pCanShm->EventInfo13=val;}
	else if(sigName == "EventInfo14"){ this->pCanShm->EventInfo14=val;}
	else if(sigName == "EventInfo15"){ this->pCanShm->EventInfo15=val;}
	else if(sigName == "EventInfo16"){ this->pCanShm->EventInfo16=val;}
	else if(sigName == "EventInfo17"){ this->pCanShm->EventInfo17=val;}
	else if(sigName == "EventInfo18"){ this->pCanShm->EventInfo18=val;}
	else if(sigName == "EventInfo19"){ this->pCanShm->EventInfo19=val;}
	else if(sigName == "EventInfo20"){ this->pCanShm->EventInfo20=val;}
	else if(sigName == "EventInfo21"){ this->pCanShm->EventInfo21=val;}
	else if(sigName == "EventInfo22"){ this->pCanShm->EventInfo22=val;}
	else if(sigName == "EventInfo23"){ this->pCanShm->EventInfo23=val;}
	else if(sigName == "EventInfo24"){ this->pCanShm->EventInfo24=val;}
	else if(sigName == "EventInfo25"){ this->pCanShm->EventInfo25=val;}
	else if(sigName == "EventInfo26"){ this->pCanShm->EventInfo26=val;}
	else if(sigName == "EventInfo27"){ this->pCanShm->EventInfo27=val;}
	else if(sigName == "EventInfo28"){ this->pCanShm->EventInfo28=val;}
	else if(sigName == "EventInfo29"){ this->pCanShm->EventInfo29=val;}
	else if(sigName == "EventInfo30"){ this->pCanShm->EventInfo30=val;}
	else if(sigName == "EventInfo31"){ this->pCanShm->EventInfo31=val;}
	else if(sigName == "EventInfo32"){ this->pCanShm->EventInfo32=val;}
	else if(sigName == "EventInfo33"){ this->pCanShm->EventInfo33=val;}
	else if(sigName == "EventInfo34"){ this->pCanShm->EventInfo34=val;}
	else if(sigName == "EventInfo35"){ this->pCanShm->EventInfo35=val;}
	else if(sigName == "EventInfo36"){ this->pCanShm->EventInfo36=val;}
	else if(sigName == "EventInfo37"){ this->pCanShm->EventInfo37=val;}
	else if(sigName == "EventInfo38"){ this->pCanShm->EventInfo38=val;}
	else if(sigName == "EventInfo39"){ this->pCanShm->EventInfo39=val;}
	else if(sigName == "EventInfo40"){ this->pCanShm->EventInfo40=val;}
	else if(sigName == "EventInfo41"){ this->pCanShm->EventInfo41=val;}
	else if(sigName == "EventInfo42"){ this->pCanShm->EventInfo42=val;}
	else if(sigName == "EventInfo43"){ this->pCanShm->EventInfo43=val;}
	else if(sigName == "EventInfo44"){ this->pCanShm->EventInfo44=val;}
	else if(sigName == "EventInfo45"){ this->pCanShm->EventInfo45=val;}
	else if(sigName == "EventInfo46"){ this->pCanShm->EventInfo46=val;}
	else if(sigName == "EventInfo47"){ this->pCanShm->EventInfo47=val;}
	else if(sigName == "EventInfo48"){ this->pCanShm->EventInfo48=val;}
	else if(sigName == "EventInfo49"){ this->pCanShm->EventInfo49=val;}
	else if(sigName == "EventInfo50"){ this->pCanShm->EventInfo50=val;}
	else if(sigName == "EventInfo51"){ this->pCanShm->EventInfo51=val;}
	else if(sigName == "EventInfo52"){ this->pCanShm->EventInfo52=val;}
	else if(sigName == "EventInfo53"){ this->pCanShm->EventInfo53=val;}
	else if(sigName == "EventInfo54"){ this->pCanShm->EventInfo54=val;}
	else if(sigName == "EventInfo55"){ this->pCanShm->EventInfo55=val;}
	else if(sigName == "EventInfo56"){ this->pCanShm->EventInfo56=val;}
	else if(sigName == "EventInfo57"){ this->pCanShm->EventInfo57=val;}
	else if(sigName == "EventInfo58"){ this->pCanShm->EventInfo58=val;}
	else if(sigName == "EventInfo59"){ this->pCanShm->EventInfo59=val;}
	else if(sigName == "EventInfo60"){ this->pCanShm->EventInfo60=val;}
	else if(sigName == "EventInfo61"){ this->pCanShm->EventInfo61=val;}
	else if(sigName == "ADC_Diag_Req_Valid"){ this->pCanShm->ADC_Diag_Req_Valid=val;}
	else if(sigName == "ADC_Phy_Req_Data"){ this->pCanShm->ADC_Phy_Req_Data=val;}
	else if(sigName == "ADC_Diag_Resp_Valid"){ this->pCanShm->ADC_Diag_Resp_Valid=val;}
	else if(sigName == "ADC_Phy_Resp_Data"){ this->pCanShm->ADC_Phy_Resp_Data=val;}
	else if(sigName == "ADC_indentify_Valid"){ this->pCanShm->ADC_indentify_Valid=val;}
	else if(sigName == "MessageType_ADC_GW"){ this->pCanShm->MessageType_ADC_GW=val;}
	else if(sigName == "IdentifyReq_ADC_GW"){ this->pCanShm->IdentifyReq_ADC_GW=val;}
	else if(sigName == "Key_ADC_GW"){ this->pCanShm->Key_ADC_GW=val;}
	else if(sigName == "AMP_Diag_Req_Valid"){ this->pCanShm->AMP_Diag_Req_Valid=val;}
	else if(sigName == "AMP_Phy_Req_Data"){ this->pCanShm->AMP_Phy_Req_Data=val;}
	else if(sigName == "AMP_Diag_Resp_Valid"){ this->pCanShm->AMP_Diag_Resp_Valid=val;}
	else if(sigName == "AMP_Phy_Resp_Data"){ this->pCanShm->AMP_Phy_Resp_Data=val;}
	else if(sigName == "APA_1_Valid"){ this->pCanShm->APA_1_Valid=val;}
	else if(sigName == "Checksum_APA_1"){ this->pCanShm->Checksum_APA_1=val;}
	else if(sigName == "LiveCounter_APA_1"){ this->pCanShm->LiveCounter_APA_1=val;}
	else if(sigName == "StopDistance"){ this->pCanShm->StopDistance=val;}
	else if(sigName == "APA_RCP_EPASt"){ this->pCanShm->APA_RCP_EPASt=val;}
	else if(sigName == "SpeedLimitation"){ this->pCanShm->SpeedLimitation=val;}
	else if(sigName == "APABrakeModeSt"){ this->pCanShm->APABrakeModeSt=val;}
	else if(sigName == "FailureBrakeMode"){ this->pCanShm->FailureBrakeMode=val;}
	else if(sigName == "TargetGearRequest_PSC"){ this->pCanShm->TargetGearRequest_PSC=val;}
	else if(sigName == "SteeringWAngleReq_APA"){ this->pCanShm->SteeringWAngleReq_APA=val;}
	else if(sigName == "SteeringWAngleSignReq_APA"){ this->pCanShm->SteeringWAngleSignReq_APA=val;}
	else if(sigName == "EPSControlRequest"){ this->pCanShm->EPSControlRequest=val;}
	else if(sigName == "BrakeFunctionMode"){ this->pCanShm->BrakeFunctionMode=val;}
	else if(sigName == "APA_FunctionIndication"){ this->pCanShm->APA_FunctionIndication=val;}
	else if(sigName == "APA_Parkingspace_Type_Current"){ this->pCanShm->APA_Parkingspace_Type_Current=val;}
	else if(sigName == "APA_Parkingspace_Type_Last"){ this->pCanShm->APA_Parkingspace_Type_Last=val;}
	else if(sigName == "APA_2_Valid"){ this->pCanShm->APA_2_Valid=val;}
	else if(sigName == "Checksum_APA_2"){ this->pCanShm->Checksum_APA_2=val;}
	else if(sigName == "LiveCounter_APA_2"){ this->pCanShm->LiveCounter_APA_2=val;}
	else if(sigName == "APA_Quit_Indication"){ this->pCanShm->APA_Quit_Indication=val;}
	else if(sigName == "APA_Recover_INT_Indication"){ this->pCanShm->APA_Recover_INT_Indication=val;}
	else if(sigName == "APA_ButtonSt"){ this->pCanShm->APA_ButtonSt=val;}
	else if(sigName == "APA_Parkslot_State"){ this->pCanShm->APA_Parkslot_State=val;}
	else if(sigName == "RearMirrorFoldReq"){ this->pCanShm->RearMirrorFoldReq=val;}
	else if(sigName == "APA_Process_bar"){ this->pCanShm->APA_Process_bar=val;}
	else if(sigName == "SysTextinfo_APA"){ this->pCanShm->SysTextinfo_APA=val;}
	else if(sigName == "APA_SelectedSide"){ this->pCanShm->APA_SelectedSide=val;}
	else if(sigName == "LightHornReq"){ this->pCanShm->LightHornReq=val;}
	else if(sigName == "APC_1_Valid"){ this->pCanShm->APC_1_Valid=val;}
	else if(sigName == "Checksum_APC_1"){ this->pCanShm->Checksum_APC_1=val;}
	else if(sigName == "LiveCounter_APC_1"){ this->pCanShm->LiveCounter_APC_1=val;}
	else if(sigName == "SteeringWheelAngleReq_LateralControl"){ this->pCanShm->SteeringWheelAngleReq_LateralControl=val;}
	else if(sigName == "SteeringWheelAngleReqSign_LateralControl"){ this->pCanShm->SteeringWheelAngleReqSign_LateralControl=val;}
	else if(sigName == "MaxTorqueReq_LateralControl"){ this->pCanShm->MaxTorqueReq_LateralControl=val;}
	else if(sigName == "MaxTorqueReqSign_LateralControl"){ this->pCanShm->MaxTorqueReqSign_LateralControl=val;}
	else if(sigName == "SteeringWheelAngleReqSt_LateralControl"){ this->pCanShm->SteeringWheelAngleReqSt_LateralControl=val;}
	else if(sigName == "MinTorqueReq_LateralControl"){ this->pCanShm->MinTorqueReq_LateralControl=val;}
	else if(sigName == "MinTorqueReqSign_LateralControl"){ this->pCanShm->MinTorqueReqSign_LateralControl=val;}
	else if(sigName == "APC_2_Valid"){ this->pCanShm->APC_2_Valid=val;}
	else if(sigName == "Checksum_APC_2"){ this->pCanShm->Checksum_APC_2=val;}
	else if(sigName == "LiveCounter_APC_2"){ this->pCanShm->LiveCounter_APC_2=val;}
	else if(sigName == "DecelerationRequest"){ this->pCanShm->DecelerationRequest=val;}
	else if(sigName == "DecelerationRequestSt"){ this->pCanShm->DecelerationRequestSt=val;}
	else if(sigName == "WorkingSt_AEB"){ this->pCanShm->WorkingSt_AEB=val;}
	else if(sigName == "ErrorSt_AEB"){ this->pCanShm->ErrorSt_AEB=val;}
	else if(sigName == "ErrorSt_ACC"){ this->pCanShm->ErrorSt_ACC=val;}
	else if(sigName == "TorqueRequest_ACC"){ this->pCanShm->TorqueRequest_ACC=val;}
	else if(sigName == "TorqueRequestSt_ACC"){ this->pCanShm->TorqueRequestSt_ACC=val;}
	else if(sigName == "WorkingSt_ACC"){ this->pCanShm->WorkingSt_ACC=val;}
	else if(sigName == "StandstillRequest_ACC"){ this->pCanShm->StandstillRequest_ACC=val;}
	else if(sigName == "ABPReq"){ this->pCanShm->ABPReq=val;}
	else if(sigName == "AWBReq"){ this->pCanShm->AWBReq=val;}
	else if(sigName == "AWBlevel"){ this->pCanShm->AWBlevel=val;}
	else if(sigName == "ABAReq"){ this->pCanShm->ABAReq=val;}
	else if(sigName == "ACCFunctionLimitSt"){ this->pCanShm->ACCFunctionLimitSt=val;}
	else if(sigName == "ABAlevel"){ this->pCanShm->ABAlevel=val;}
	else if(sigName == "Mode_AEB"){ this->pCanShm->Mode_AEB=val;}
	else if(sigName == "WorkingSt_FCW"){ this->pCanShm->WorkingSt_FCW=val;}
	else if(sigName == "ErrorSt_FCW"){ this->pCanShm->ErrorSt_FCW=val;}
	else if(sigName == "WarningCmd_FCW"){ this->pCanShm->WarningCmd_FCW=val;}
	else if(sigName == "SensitivityInd_FCW"){ this->pCanShm->SensitivityInd_FCW=val;}
	else if(sigName == "Intervention_LDP"){ this->pCanShm->Intervention_LDP=val;}
	else if(sigName == "WorkingSt_LDP"){ this->pCanShm->WorkingSt_LDP=val;}
	else if(sigName == "ErrorSt_LDP"){ this->pCanShm->ErrorSt_LDP=val;}
	else if(sigName == "TakeOverTip_LCK"){ this->pCanShm->TakeOverTip_LCK=val;}
	else if(sigName == "HandsOffTip_LatCtrl"){ this->pCanShm->HandsOffTip_LatCtrl=val;}
	else if(sigName == "Mode_ELK_Intervention"){ this->pCanShm->Mode_ELK_Intervention=val;}
	else if(sigName == "WorkingSt_ELK"){ this->pCanShm->WorkingSt_ELK=val;}
	else if(sigName == "ErrorSt_ELK"){ this->pCanShm->ErrorSt_ELK=val;}
	else if(sigName == "Intervention_ELK"){ this->pCanShm->Intervention_ELK=val;}
	else if(sigName == "WarningCmd_Line"){ this->pCanShm->WarningCmd_Line=val;}
	else if(sigName == "ErrorSt_SACC"){ this->pCanShm->ErrorSt_SACC=val;}
	else if(sigName == "WorkingSt_SACC"){ this->pCanShm->WorkingSt_SACC=val;}
	else if(sigName == "ACCTargetAcceleration"){ this->pCanShm->ACCTargetAcceleration=val;}
	else if(sigName == "TargetA_UpLimit"){ this->pCanShm->TargetA_UpLimit=val;}
	else if(sigName == "TargetA_UpLimitReq"){ this->pCanShm->TargetA_UpLimitReq=val;}
	else if(sigName == "TargetA_DownLimit"){ this->pCanShm->TargetA_DownLimit=val;}
	else if(sigName == "TargetAGradient_MaxLimit"){ this->pCanShm->TargetAGradient_MaxLimit=val;}
	else if(sigName == "TargetAGradient_MinLimit"){ this->pCanShm->TargetAGradient_MinLimit=val;}
	else if(sigName == "ShutdownMode"){ this->pCanShm->ShutdownMode=val;}
	else if(sigName == "ACCMode_ESP"){ this->pCanShm->ACCMode_ESP=val;}
	else if(sigName == "BrakePreferReq"){ this->pCanShm->BrakePreferReq=val;}
	else if(sigName == "DriveAwayReq"){ this->pCanShm->DriveAwayReq=val;}
	else if(sigName == "DecToStopReq"){ this->pCanShm->DecToStopReq=val;}
	else if(sigName == "ACCMode_IC"){ this->pCanShm->ACCMode_IC=val;}
	else if(sigName == "WorkingSt_SGW"){ this->pCanShm->WorkingSt_SGW=val;}
	else if(sigName == "WarningCmd_SGW_Car"){ this->pCanShm->WarningCmd_SGW_Car=val;}
	else if(sigName == "WarningCmd_SGW_Trafficlights"){ this->pCanShm->WarningCmd_SGW_Trafficlights=val;}
	else if(sigName == "APC_3_Valid"){ this->pCanShm->APC_3_Valid=val;}
	else if(sigName == "Le_Line_latDistanceZero"){ this->pCanShm->Le_Line_latDistanceZero=val;}
	else if(sigName == "Le_Line_latDistanceFirst"){ this->pCanShm->Le_Line_latDistanceFirst=val;}
	else if(sigName == "Le_Line_latDistanceSecond"){ this->pCanShm->Le_Line_latDistanceSecond=val;}
	else if(sigName == "Le_Line_latDistanceThird"){ this->pCanShm->Le_Line_latDistanceThird=val;}
	else if(sigName == "Le_Line_longDistanceToend"){ this->pCanShm->Le_Line_longDistanceToend=val;}
	else if(sigName == "NeLe_Line_latDistanceZero"){ this->pCanShm->NeLe_Line_latDistanceZero=val;}
	else if(sigName == "NeLe_Line_latDistanceFirst"){ this->pCanShm->NeLe_Line_latDistanceFirst=val;}
	else if(sigName == "NeLe_Line_latDistanceSecond"){ this->pCanShm->NeLe_Line_latDistanceSecond=val;}
	else if(sigName == "NeLe_Line_latDistanceThird"){ this->pCanShm->NeLe_Line_latDistanceThird=val;}
	else if(sigName == "NeLe_Line_longDistanceToend"){ this->pCanShm->NeLe_Line_longDistanceToend=val;}
	else if(sigName == "Ri_Line_latDistanceZero"){ this->pCanShm->Ri_Line_latDistanceZero=val;}
	else if(sigName == "Ri_Line_latDistanceFirst"){ this->pCanShm->Ri_Line_latDistanceFirst=val;}
	else if(sigName == "Ri_Line_latDistanceSecond"){ this->pCanShm->Ri_Line_latDistanceSecond=val;}
	else if(sigName == "Ri_Line_latDistanceThird"){ this->pCanShm->Ri_Line_latDistanceThird=val;}
	else if(sigName == "Ri_Line_longDistanceToend"){ this->pCanShm->Ri_Line_longDistanceToend=val;}
	else if(sigName == "NeRi_Line_latDistanceZero"){ this->pCanShm->NeRi_Line_latDistanceZero=val;}
	else if(sigName == "NeRi_Line_latDistanceFirst"){ this->pCanShm->NeRi_Line_latDistanceFirst=val;}
	else if(sigName == "NeRi_Line_latDistanceSecond"){ this->pCanShm->NeRi_Line_latDistanceSecond=val;}
	else if(sigName == "NeRi_Line_latDistanceThird"){ this->pCanShm->NeRi_Line_latDistanceThird=val;}
	else if(sigName == "NeRi_Line_longDistanceToend"){ this->pCanShm->NeRi_Line_longDistanceToend=val;}
	else if(sigName == "Le_Line_LaneStartPoint_x"){ this->pCanShm->Le_Line_LaneStartPoint_x=val;}
	else if(sigName == "NeLe_Line_LaneStartPoint_x"){ this->pCanShm->NeLe_Line_LaneStartPoint_x=val;}
	else if(sigName == "Ri_Line_LaneStartPoint_x"){ this->pCanShm->Ri_Line_LaneStartPoint_x=val;}
	else if(sigName == "NeRi_Line_LaneStartPoint_x"){ this->pCanShm->NeRi_Line_LaneStartPoint_x=val;}
	else if(sigName == "Le_Line_Type"){ this->pCanShm->Le_Line_Type=val;}
	else if(sigName == "Ri_Line_Type"){ this->pCanShm->Ri_Line_Type=val;}
	else if(sigName == "NeLe_Line_Type"){ this->pCanShm->NeLe_Line_Type=val;}
	else if(sigName == "NeRi_Line_Type"){ this->pCanShm->NeRi_Line_Type=val;}
	else if(sigName == "APC_4_Valid"){ this->pCanShm->APC_4_Valid=val;}
	else if(sigName == "LimitedVehicleSpeed_ISA"){ this->pCanShm->LimitedVehicleSpeed_ISA=val;}
	else if(sigName == "WorkingSt_ISA"){ this->pCanShm->WorkingSt_ISA=val;}
	else if(sigName == "WarningCmd_ISA"){ this->pCanShm->WarningCmd_ISA=val;}
	else if(sigName == "ErrorSt_ISA"){ this->pCanShm->ErrorSt_ISA=val;}
	else if(sigName == "SysTextinfo_IFC"){ this->pCanShm->SysTextinfo_IFC=val;}
	else if(sigName == "ErrorSt_IHC"){ this->pCanShm->ErrorSt_IHC=val;}
	else if(sigName == "HighbeamReq_IHC"){ this->pCanShm->HighbeamReq_IHC=val;}
	else if(sigName == "Speed_limitation_board_type"){ this->pCanShm->Speed_limitation_board_type=val;}
	else if(sigName == "MPCBliSts"){ this->pCanShm->MPCBliSts=val;}
	else if(sigName == "SysTextinfo_MPC"){ this->pCanShm->SysTextinfo_MPC=val;}
	else if(sigName == "APC_6_Valid"){ this->pCanShm->APC_6_Valid=val;}
	else if(sigName == "Checksum_APC_6"){ this->pCanShm->Checksum_APC_6=val;}
	else if(sigName == "LiveCounter_APC_6"){ this->pCanShm->LiveCounter_APC_6=val;}
	else if(sigName == "CruiseSpeedSetting_ACC"){ this->pCanShm->CruiseSpeedSetting_ACC=val;}
	else if(sigName == "TimeGapSetting"){ this->pCanShm->TimeGapSetting=val;}
	else if(sigName == "ObjectSelect"){ this->pCanShm->ObjectSelect=val;}
	else if(sigName == "SysTextinfo"){ this->pCanShm->SysTextinfo=val;}
	else if(sigName == "CruiseStatus_SACC"){ this->pCanShm->CruiseStatus_SACC=val;}
	else if(sigName == "ExtremeEngySaveTip_ACC"){ this->pCanShm->ExtremeEngySaveTip_ACC=val;}
	else if(sigName == "TakeOverReq"){ this->pCanShm->TakeOverReq=val;}
	else if(sigName == "WorkingSt_FCW_IBC"){ this->pCanShm->WorkingSt_FCW_IBC=val;}
	else if(sigName == "ErrorSt_FCW_IBC"){ this->pCanShm->ErrorSt_FCW_IBC=val;}
	else if(sigName == "WorkingSt_LDW"){ this->pCanShm->WorkingSt_LDW=val;}
	else if(sigName == "WarningCmd_LDW"){ this->pCanShm->WarningCmd_LDW=val;}
	else if(sigName == "LaneDetectSt"){ this->pCanShm->LaneDetectSt=val;}
	else if(sigName == "SensitivityInd_LDW"){ this->pCanShm->SensitivityInd_LDW=val;}
	else if(sigName == "ErrorSt_LDW"){ this->pCanShm->ErrorSt_LDW=val;}
	else if(sigName == "ADC_SWupgradeSt"){ this->pCanShm->ADC_SWupgradeSt=val;}
	else if(sigName == "ADC_CamFOV_HeatReq"){ this->pCanShm->ADC_CamFOV_HeatReq=val;}
	else if(sigName == "LDWLDP_Response"){ this->pCanShm->LDWLDP_Response=val;}
	else if(sigName == "WorkingSt_ASL"){ this->pCanShm->WorkingSt_ASL=val;}
	else if(sigName == "ErrorSt_ASL"){ this->pCanShm->ErrorSt_ASL=val;}
	else if(sigName == "ASLReq"){ this->pCanShm->ASLReq=val;}
	else if(sigName == "ADAS_FrntTar1X_ACC"){ this->pCanShm->ADAS_FrntTar1X_ACC=val;}
	else if(sigName == "ADAS_FrntTar1Y_ACC"){ this->pCanShm->ADAS_FrntTar1Y_ACC=val;}
	else if(sigName == "ADAS_FrntTar1Typ_ACC"){ this->pCanShm->ADAS_FrntTar1Typ_ACC=val;}
	else if(sigName == "ADAS_FrntTar2X_ACC"){ this->pCanShm->ADAS_FrntTar2X_ACC=val;}
	else if(sigName == "ADAS_FrntTar2Y_ACC"){ this->pCanShm->ADAS_FrntTar2Y_ACC=val;}
	else if(sigName == "ADAS_LeFrntTarX_ACC"){ this->pCanShm->ADAS_LeFrntTarX_ACC=val;}
	else if(sigName == "ADAS_LeFrntTarY_ACC"){ this->pCanShm->ADAS_LeFrntTarY_ACC=val;}
	else if(sigName == "ADAS_LeFrntTarTyp_ACC"){ this->pCanShm->ADAS_LeFrntTarTyp_ACC=val;}
	else if(sigName == "ADAS_RiFrntTarX_ACC"){ this->pCanShm->ADAS_RiFrntTarX_ACC=val;}
	else if(sigName == "ADAS_RiFrntTarY_ACC"){ this->pCanShm->ADAS_RiFrntTarY_ACC=val;}
	else if(sigName == "ADAS_RiFrntTarTyp_ACC"){ this->pCanShm->ADAS_RiFrntTarTyp_ACC=val;}
	else if(sigName == "ATC_1_Valid"){ this->pCanShm->ATC_1_Valid=val;}
	else if(sigName == "Checksum_ATC_1"){ this->pCanShm->Checksum_ATC_1=val;}
	else if(sigName == "LiveCounter_ATC_1"){ this->pCanShm->LiveCounter_ATC_1=val;}
	else if(sigName == "ATC_BlowerPower"){ this->pCanShm->ATC_BlowerPower=val;}
	else if(sigName == "AC_PTCCurrentValue"){ this->pCanShm->AC_PTCCurrentValue=val;}
	else if(sigName == "ATC_AGMRequest"){ this->pCanShm->ATC_AGMRequest=val;}
	else if(sigName == "AC_DeiceRunIndication"){ this->pCanShm->AC_DeiceRunIndication=val;}
	else if(sigName == "PTCActualPower"){ this->pCanShm->PTCActualPower=val;}
	else if(sigName == "ATC_ShutdownEnable_H"){ this->pCanShm->ATC_ShutdownEnable_H=val;}
	else if(sigName == "AC_FanRequest"){ this->pCanShm->AC_FanRequest=val;}
	else if(sigName == "ATC_PowerConsumption_H"){ this->pCanShm->ATC_PowerConsumption_H=val;}
	else if(sigName == "AC_EngineReq"){ this->pCanShm->AC_EngineReq=val;}
	else if(sigName == "AC_Status"){ this->pCanShm->AC_Status=val;}
	else if(sigName == "BatteryHeat_RequsetHeatTip"){ this->pCanShm->BatteryHeat_RequsetHeatTip=val;}
	else if(sigName == "ExpectTemp_Left"){ this->pCanShm->ExpectTemp_Left=val;}
	else if(sigName == "WorkingSt_AC"){ this->pCanShm->WorkingSt_AC=val;}
	else if(sigName == "AutoMode"){ this->pCanShm->AutoMode=val;}
	else if(sigName == "ExpectTemp_Right"){ this->pCanShm->ExpectTemp_Right=val;}
	else if(sigName == "SYNCMode"){ this->pCanShm->SYNCMode=val;}
	else if(sigName == "DEFMode"){ this->pCanShm->DEFMode=val;}
	else if(sigName == "BlowLevel"){ this->pCanShm->BlowLevel=val;}
	else if(sigName == "BlowMode"){ this->pCanShm->BlowMode=val;}
	else if(sigName == "Coldingmode_ATC"){ this->pCanShm->Coldingmode_ATC=val;}
	else if(sigName == "AmbientTemp"){ this->pCanShm->AmbientTemp=val;}
	else if(sigName == "IntelligentAirOutletInd"){ this->pCanShm->IntelligentAirOutletInd=val;}
	else if(sigName == "FRSRECMode"){ this->pCanShm->FRSRECMode=val;}
	else if(sigName == "CompressorDisplay"){ this->pCanShm->CompressorDisplay=val;}
	else if(sigName == "WindowHeatReq_Rear"){ this->pCanShm->WindowHeatReq_Rear=val;}
	else if(sigName == "ColdcatalystWarning"){ this->pCanShm->ColdcatalystWarning=val;}
	else if(sigName == "AC_TMHeatLevelReq"){ this->pCanShm->AC_TMHeatLevelReq=val;}
	else if(sigName == "FailureState_ATC"){ this->pCanShm->FailureState_ATC=val;}
	else if(sigName == "heatingmode_ATC"){ this->pCanShm->heatingmode_ATC=val;}
	else if(sigName == "ADSFunctionInd"){ this->pCanShm->ADSFunctionInd=val;}
	else if(sigName == "ACFanpwmreq"){ this->pCanShm->ACFanpwmreq=val;}
	else if(sigName == "ATC_AGMPositionRequest"){ this->pCanShm->ATC_AGMPositionRequest=val;}
	else if(sigName == "RCF_ACPower"){ this->pCanShm->RCF_ACPower=val;}
	else if(sigName == "RCF_DEF"){ this->pCanShm->RCF_DEF=val;}
	else if(sigName == "RCF_BlowLevelSet"){ this->pCanShm->RCF_BlowLevelSet=val;}
	else if(sigName == "Auto_RCF"){ this->pCanShm->Auto_RCF=val;}
	else if(sigName == "RCF_BLWModeSet"){ this->pCanShm->RCF_BLWModeSet=val;}
	else if(sigName == "RCF_TempSet"){ this->pCanShm->RCF_TempSet=val;}
	else if(sigName == "FRSREC_RemoteControlFeedback"){ this->pCanShm->FRSREC_RemoteControlFeedback=val;}
	else if(sigName == "Compressor_RemoteControlFeedback"){ this->pCanShm->Compressor_RemoteControlFeedback=val;}
	else if(sigName == "AC_D_EWP_Setspeed"){ this->pCanShm->AC_D_EWP_Setspeed=val;}
	else if(sigName == "AC_D_EWP_Post_running_mode"){ this->pCanShm->AC_D_EWP_Post_running_mode=val;}
	else if(sigName == "AC_B_EWP_Setspeed"){ this->pCanShm->AC_B_EWP_Setspeed=val;}
	else if(sigName == "AC_B_EWP_Post_running_mode"){ this->pCanShm->AC_B_EWP_Post_running_mode=val;}
	else if(sigName == "AC_VCU_CMV1PosSetReq"){ this->pCanShm->AC_VCU_CMV1PosSetReq=val;}
	else if(sigName == "AutoACModeFunInd"){ this->pCanShm->AutoACModeFunInd=val;}
	else if(sigName == "AC_VCU_HctvCmdVlvPosn"){ this->pCanShm->AC_VCU_HctvCmdVlvPosn=val;}
	else if(sigName == "ATC_2_Valid"){ this->pCanShm->ATC_2_Valid=val;}
	else if(sigName == "Checksum_ATC_2"){ this->pCanShm->Checksum_ATC_2=val;}
	else if(sigName == "LiveCounter_ATC_2"){ this->pCanShm->LiveCounter_ATC_2=val;}
	else if(sigName == "VentilationFunctionByRMKeyInd"){ this->pCanShm->VentilationFunctionByRMKeyInd=val;}
	else if(sigName == "VehUnlockandVentilationFunInd"){ this->pCanShm->VehUnlockandVentilationFunInd=val;}
	else if(sigName == "SelfDryingFunctionInd"){ this->pCanShm->SelfDryingFunctionInd=val;}
	else if(sigName == "ACFilterRpmNotifSt"){ this->pCanShm->ACFilterRpmNotifSt=val;}
	else if(sigName == "ACFilterReplacementResetFeedback"){ this->pCanShm->ACFilterReplacementResetFeedback=val;}
	else if(sigName == "SmartPurificationFunctionInd"){ this->pCanShm->SmartPurificationFunctionInd=val;}
	else if(sigName == "PopSmartPurificaionStart"){ this->pCanShm->PopSmartPurificaionStart=val;}
	else if(sigName == "ExtremeColdInd"){ this->pCanShm->ExtremeColdInd=val;}
	else if(sigName == "ExtremeHotInd"){ this->pCanShm->ExtremeHotInd=val;}
	else if(sigName == "ACEcoModeInd"){ this->pCanShm->ACEcoModeInd=val;}
	else if(sigName == "AutoDefogInd"){ this->pCanShm->AutoDefogInd=val;}
	else if(sigName == "BlueToothPhoneACReduceInd"){ this->pCanShm->BlueToothPhoneACReduceInd=val;}
	else if(sigName == "VehicleInsideTemp"){ this->pCanShm->VehicleInsideTemp=val;}
	else if(sigName == "ACTempLevelStatus"){ this->pCanShm->ACTempLevelStatus=val;}
	else if(sigName == "AmbientTemp_backup"){ this->pCanShm->AmbientTemp_backup=val;}
	else if(sigName == "AC_CompressorDispalcementDuty"){ this->pCanShm->AC_CompressorDispalcementDuty=val;}
	else if(sigName == "AC_InternalTemp"){ this->pCanShm->AC_InternalTemp=val;}
	else if(sigName == "AC_FanDutyRequest"){ this->pCanShm->AC_FanDutyRequest=val;}
	else if(sigName == "TargetSpeed"){ this->pCanShm->TargetSpeed=val;}
	else if(sigName == "CompressorPermission"){ this->pCanShm->CompressorPermission=val;}
	else if(sigName == "ResetRequest"){ this->pCanShm->ResetRequest=val;}
	else if(sigName == "ACFilterUsageLevel"){ this->pCanShm->ACFilterUsageLevel=val;}
	else if(sigName == "ATC_3_Valid"){ this->pCanShm->ATC_3_Valid=val;}
	else if(sigName == "Checksum_ATC_3"){ this->pCanShm->Checksum_ATC_3=val;}
	else if(sigName == "LiveCounter_ATC_3"){ this->pCanShm->LiveCounter_ATC_3=val;}
	else if(sigName == "VelocityAdjustModuleVoltage"){ this->pCanShm->VelocityAdjustModuleVoltage=val;}
	else if(sigName == "EvaporatorTemperature"){ this->pCanShm->EvaporatorTemperature=val;}
	else if(sigName == "CompressorOutletTemperature"){ this->pCanShm->CompressorOutletTemperature=val;}
	else if(sigName == "CompressorOutletPressure"){ this->pCanShm->CompressorOutletPressure=val;}
	else if(sigName == "CompressorInletTemperature"){ this->pCanShm->CompressorInletTemperature=val;}
	else if(sigName == "CompressorInletPressure"){ this->pCanShm->CompressorInletPressure=val;}
	else if(sigName == "IndoorTemperature"){ this->pCanShm->IndoorTemperature=val;}
	else if(sigName == "EnvironmentTemperature"){ this->pCanShm->EnvironmentTemperature=val;}
	else if(sigName == "LCCWaterTemperature"){ this->pCanShm->LCCWaterTemperature=val;}
	else if(sigName == "LCCRefrigeratingFluidTemperature"){ this->pCanShm->LCCRefrigeratingFluidTemperature=val;}
	else if(sigName == "PTCEffluentTemperature"){ this->pCanShm->PTCEffluentTemperature=val;}
	else if(sigName == "ModeDamperMotorVoltage"){ this->pCanShm->ModeDamperMotorVoltage=val;}
	else if(sigName == "DriverTemperatureDamperMotorVol"){ this->pCanShm->DriverTemperatureDamperMotorVol=val;}
	else if(sigName == "PassengerTemperatureDamperMotorVol"){ this->pCanShm->PassengerTemperatureDamperMotorVol=val;}
	else if(sigName == "InternalCirculationMotorVol"){ this->pCanShm->InternalCirculationMotorVol=val;}
	else if(sigName == "EvaporatorOutTemperature"){ this->pCanShm->EvaporatorOutTemperature=val;}
	else if(sigName == "WarmAirPumpWarning"){ this->pCanShm->WarmAirPumpWarning=val;}
	else if(sigName == "ACEvaporatorTempSensorFaultSt"){ this->pCanShm->ACEvaporatorTempSensorFaultSt=val;}
	else if(sigName == "ACAmbientTempSensorFaultSt"){ this->pCanShm->ACAmbientTempSensorFaultSt=val;}
	else if(sigName == "ACInCarTempSensorFaultSt"){ this->pCanShm->ACInCarTempSensorFaultSt=val;}
	else if(sigName == "LCCOutWaterTempSensorLVFaultSt"){ this->pCanShm->LCCOutWaterTempSensorLVFaultSt=val;}
	else if(sigName == "LCCOutWaterTempSensorHVFaultSt"){ this->pCanShm->LCCOutWaterTempSensorHVFaultSt=val;}
	else if(sigName == "LCCCoolingTempSensorLVFaultSt"){ this->pCanShm->LCCCoolingTempSensorLVFaultSt=val;}
	else if(sigName == "LCCCoolingTempSensorHVFaultSt"){ this->pCanShm->LCCCoolingTempSensorHVFaultSt=val;}
	else if(sigName == "PColdWarmMotorOutCtrlFaultSt"){ this->pCanShm->PColdWarmMotorOutCtrlFaultSt=val;}
	else if(sigName == "PColdWarmMotorFbHVFaultSt"){ this->pCanShm->PColdWarmMotorFbHVFaultSt=val;}
	else if(sigName == "PColdWarmMotorFbLVFaultSt"){ this->pCanShm->PColdWarmMotorFbLVFaultSt=val;}
	else if(sigName == "AirOutCoolPressSensorLVFaultSt"){ this->pCanShm->AirOutCoolPressSensorLVFaultSt=val;}
	else if(sigName == "AirOutCoolPressSensorHVFaultSt"){ this->pCanShm->AirOutCoolPressSensorHVFaultSt=val;}
	else if(sigName == "AmbientTempSensorLVFaultSt"){ this->pCanShm->AmbientTempSensorLVFaultSt=val;}
	else if(sigName == "AmbientTempSensorHVFaultSt"){ this->pCanShm->AmbientTempSensorHVFaultSt=val;}
	else if(sigName == "EvaporatorTempSensorLVFaultSt"){ this->pCanShm->EvaporatorTempSensorLVFaultSt=val;}
	else if(sigName == "EvaporatorTempSensorHVFaultSt"){ this->pCanShm->EvaporatorTempSensorHVFaultSt=val;}
	else if(sigName == "InCarTempSensorLVFaultSt"){ this->pCanShm->InCarTempSensorLVFaultSt=val;}
	else if(sigName == "InCarTempSensorHVFaultSt"){ this->pCanShm->InCarTempSensorHVFaultSt=val;}
	else if(sigName == "PTCOutWaterTempSensorLVFaultSt"){ this->pCanShm->PTCOutWaterTempSensorLVFaultSt=val;}
	else if(sigName == "PTCOutWaterTempSensorHVFaultSt"){ this->pCanShm->PTCOutWaterTempSensorHVFaultSt=val;}
	else if(sigName == "AirOutTempSensorLVFaultSt"){ this->pCanShm->AirOutTempSensorLVFaultSt=val;}
	else if(sigName == "AirOutTempSensorHVFaultSt"){ this->pCanShm->AirOutTempSensorHVFaultSt=val;}
	else if(sigName == "InhalePressSensorLVFaultSt"){ this->pCanShm->InhalePressSensorLVFaultSt=val;}
	else if(sigName == "InhalePressSensorHVFaultSt"){ this->pCanShm->InhalePressSensorHVFaultSt=val;}
	else if(sigName == "InhaleTempSensorLVFaultSt"){ this->pCanShm->InhaleTempSensorLVFaultSt=val;}
	else if(sigName == "InhaleTempSensorHVFaultSt"){ this->pCanShm->InhaleTempSensorHVFaultSt=val;}
	else if(sigName == "DTempMotorOutCtrlFaultSt"){ this->pCanShm->DTempMotorOutCtrlFaultSt=val;}
	else if(sigName == "DTempMotorFbLVFaultSt"){ this->pCanShm->DTempMotorFbLVFaultSt=val;}
	else if(sigName == "DTempMotorFbHVFaultSt"){ this->pCanShm->DTempMotorFbHVFaultSt=val;}
	else if(sigName == "ModeMotorOutCtrlFaultSt"){ this->pCanShm->ModeMotorOutCtrlFaultSt=val;}
	else if(sigName == "ModeMotorFbLVFaultSt"){ this->pCanShm->ModeMotorFbLVFaultSt=val;}
	else if(sigName == "ModeMotorFbHVFaultSt"){ this->pCanShm->ModeMotorFbHVFaultSt=val;}
	else if(sigName == "CycleMotorOutCtrlFaultSt"){ this->pCanShm->CycleMotorOutCtrlFaultSt=val;}
	else if(sigName == "CycleMotorFbLVFaultSt"){ this->pCanShm->CycleMotorFbLVFaultSt=val;}
	else if(sigName == "CycleMotorFbHVFaultSt"){ this->pCanShm->CycleMotorFbHVFaultSt=val;}
	else if(sigName == "ATC_4_Valid"){ this->pCanShm->ATC_4_Valid=val;}
	else if(sigName == "Checksum_ATC_4"){ this->pCanShm->Checksum_ATC_4=val;}
	else if(sigName == "LiveCounter_ATC_4"){ this->pCanShm->LiveCounter_ATC_4=val;}
	else if(sigName == "DriverTemperatureDamperMotor"){ this->pCanShm->DriverTemperatureDamperMotor=val;}
	else if(sigName == "PassengerTemperatureDamperMotor"){ this->pCanShm->PassengerTemperatureDamperMotor=val;}
	else if(sigName == "InternalCirculationMotor"){ this->pCanShm->InternalCirculationMotor=val;}
	else if(sigName == "BlowerMotorVoltage"){ this->pCanShm->BlowerMotorVoltage=val;}
	else if(sigName == "WarmAirPumpPosition"){ this->pCanShm->WarmAirPumpPosition=val;}
	else if(sigName == "WindWarmPTCLevel"){ this->pCanShm->WindWarmPTCLevel=val;}
	else if(sigName == "DamperMotorMode"){ this->pCanShm->DamperMotorMode=val;}
	else if(sigName == "CutoffExpansionValve"){ this->pCanShm->CutoffExpansionValve=val;}
	else if(sigName == "BlowerRelay"){ this->pCanShm->BlowerRelay=val;}
	else if(sigName == "AirConditionRelay"){ this->pCanShm->AirConditionRelay=val;}
	else if(sigName == "MotorCoolSysToolStatus"){ this->pCanShm->MotorCoolSysToolStatus=val;}
	else if(sigName == "BCM_1_Valid"){ this->pCanShm->BCM_1_Valid=val;}
	else if(sigName == "Checksum_BCM_1"){ this->pCanShm->Checksum_BCM_1=val;}
	else if(sigName == "LiveCounter_BCM_1"){ this->pCanShm->LiveCounter_BCM_1=val;}
	else if(sigName == "PositionLightFaultSt_front"){ this->pCanShm->PositionLightFaultSt_front=val;}
	else if(sigName == "PositionLightFaultSt_rear"){ this->pCanShm->PositionLightFaultSt_rear=val;}
	else if(sigName == "ElectricReleaseDoorFaultSt_FL"){ this->pCanShm->ElectricReleaseDoorFaultSt_FL=val;}
	else if(sigName == "LowBeamErrorSt_Left"){ this->pCanShm->LowBeamErrorSt_Left=val;}
	else if(sigName == "LowBeamErrorSt_Right"){ this->pCanShm->LowBeamErrorSt_Right=val;}
	else if(sigName == "ElectricReleaseDoorFaultSt_FR"){ this->pCanShm->ElectricReleaseDoorFaultSt_FR=val;}
	else if(sigName == "HighBeamErrorSt_Left"){ this->pCanShm->HighBeamErrorSt_Left=val;}
	else if(sigName == "HighBeamErrorSt_Right"){ this->pCanShm->HighBeamErrorSt_Right=val;}
	else if(sigName == "AntiTheftStInner"){ this->pCanShm->AntiTheftStInner=val;}
	else if(sigName == "DayRunningLightFalutSt_L"){ this->pCanShm->DayRunningLightFalutSt_L=val;}
	else if(sigName == "DayRunningLightFalutSt_R"){ this->pCanShm->DayRunningLightFalutSt_R=val;}
	else if(sigName == "FrontWiperParkPositon"){ this->pCanShm->FrontWiperParkPositon=val;}
	else if(sigName == "ElectricReleaseDoorFaultSt_RL"){ this->pCanShm->ElectricReleaseDoorFaultSt_RL=val;}
	else if(sigName == "TurningSWSt_Left"){ this->pCanShm->TurningSWSt_Left=val;}
	else if(sigName == "TurningSWSt_right"){ this->pCanShm->TurningSWSt_right=val;}
	else if(sigName == "TurningWorkSt_Left"){ this->pCanShm->TurningWorkSt_Left=val;}
	else if(sigName == "TurningWorkSt_Right"){ this->pCanShm->TurningWorkSt_Right=val;}
	else if(sigName == "TurningLightInd_Left"){ this->pCanShm->TurningLightInd_Left=val;}
	else if(sigName == "TurningLightInd_Right"){ this->pCanShm->TurningLightInd_Right=val;}
	else if(sigName == "TurningLightFaultSt_Left"){ this->pCanShm->TurningLightFaultSt_Left=val;}
	else if(sigName == "TurningLightFaultSt_Right"){ this->pCanShm->TurningLightFaultSt_Right=val;}
	else if(sigName == "WiperSt_Front"){ this->pCanShm->WiperSt_Front=val;}
	else if(sigName == "SeatHeatFaultSt_Driver"){ this->pCanShm->SeatHeatFaultSt_Driver=val;}
	else if(sigName == "SeatHeatFaultSt_Passenger"){ this->pCanShm->SeatHeatFaultSt_Passenger=val;}
	else if(sigName == "SeatVentFaultSt_Driver"){ this->pCanShm->SeatVentFaultSt_Driver=val;}
	else if(sigName == "SeatVentFaultSt_Passenger"){ this->pCanShm->SeatVentFaultSt_Passenger=val;}
	else if(sigName == "LogoLightFaultSt"){ this->pCanShm->LogoLightFaultSt=val;}
	else if(sigName == "BLEFindCarFeedBack"){ this->pCanShm->BLEFindCarFeedBack=val;}
	else if(sigName == "RearFogLightFaultSt"){ this->pCanShm->RearFogLightFaultSt=val;}
	else if(sigName == "ElectricReleaseDoorFaultSt_RR"){ this->pCanShm->ElectricReleaseDoorFaultSt_RR=val;}
	else if(sigName == "WashSysSt_Front"){ this->pCanShm->WashSysSt_Front=val;}
	else if(sigName == "SteeringWheelFaultSt"){ this->pCanShm->SteeringWheelFaultSt=val;}
	else if(sigName == "SteeringWheelNTCFaultSt"){ this->pCanShm->SteeringWheelNTCFaultSt=val;}
	else if(sigName == "HazardWarningSt"){ this->pCanShm->HazardWarningSt=val;}
	else if(sigName == "SeatHeatNTCFaultSt_Driver"){ this->pCanShm->SeatHeatNTCFaultSt_Driver=val;}
	else if(sigName == "SeatHeatNTCFaultSt_Passenger"){ this->pCanShm->SeatHeatNTCFaultSt_Passenger=val;}
	else if(sigName == "BrakeLightFaultSt_highPos"){ this->pCanShm->BrakeLightFaultSt_highPos=val;}
	else if(sigName == "BrakeLightFaultSt_L"){ this->pCanShm->BrakeLightFaultSt_L=val;}
	else if(sigName == "BrakeLightFaultSt_R"){ this->pCanShm->BrakeLightFaultSt_R=val;}
	else if(sigName == "BackupLightFaultSt"){ this->pCanShm->BackupLightFaultSt=val;}
	else if(sigName == "BCM_ExitRemoteOnReason"){ this->pCanShm->BCM_ExitRemoteOnReason=val;}
	else if(sigName == "LuggageDoorSt"){ this->pCanShm->LuggageDoorSt=val;}
	else if(sigName == "LuggageAutoUnlockFunInd"){ this->pCanShm->LuggageAutoUnlockFunInd=val;}
	else if(sigName == "DoorSwitchInsidelightInd"){ this->pCanShm->DoorSwitchInsidelightInd=val;}
	else if(sigName == "DoorSwitchInsidelightSt"){ this->pCanShm->DoorSwitchInsidelightSt=val;}
	else if(sigName == "EngineHoodSt"){ this->pCanShm->EngineHoodSt=val;}
	else if(sigName == "RemoteUnlockSouce"){ this->pCanShm->RemoteUnlockSouce=val;}
	else if(sigName == "UnlockEntryFunctionInd"){ this->pCanShm->UnlockEntryFunctionInd=val;}
	else if(sigName == "NearCarUnlockFunInd"){ this->pCanShm->NearCarUnlockFunInd=val;}
	else if(sigName == "BCM_LuggageDoorCtrCmd"){ this->pCanShm->BCM_LuggageDoorCtrCmd=val;}
	else if(sigName == "InsideLightSt"){ this->pCanShm->InsideLightSt=val;}
	else if(sigName == "DoorLockSource"){ this->pCanShm->DoorLockSource=val;}
	else if(sigName == "DoorUnlockSource"){ this->pCanShm->DoorUnlockSource=val;}
	else if(sigName == "LeaveCarLockFunInd"){ this->pCanShm->LeaveCarLockFunInd=val;}
	else if(sigName == "PButtonPressTip"){ this->pCanShm->PButtonPressTip=val;}
	else if(sigName == "FLWindowFaultSt"){ this->pCanShm->FLWindowFaultSt=val;}
	else if(sigName == "FRWindowFaultSt"){ this->pCanShm->FRWindowFaultSt=val;}
	else if(sigName == "RLWindowFaultSt"){ this->pCanShm->RLWindowFaultSt=val;}
	else if(sigName == "RRWindowFaultSt"){ this->pCanShm->RRWindowFaultSt=val;}
	else if(sigName == "BCMSystemMode"){ this->pCanShm->BCMSystemMode=val;}
	else if(sigName == "WindowsCtrlByPEInd"){ this->pCanShm->WindowsCtrlByPEInd=val;}
	else if(sigName == "SysSt_PEPS"){ this->pCanShm->SysSt_PEPS=val;}
	else if(sigName == "NotFindCIDAlert_PEPS"){ this->pCanShm->NotFindCIDAlert_PEPS=val;}
	else if(sigName == "FindCIDAlert_PEPS"){ this->pCanShm->FindCIDAlert_PEPS=val;}
	else if(sigName == "LockDoorNotCloseAlert_PEPS"){ this->pCanShm->LockDoorNotCloseAlert_PEPS=val;}
	else if(sigName == "ReverseLightSt"){ this->pCanShm->ReverseLightSt=val;}
	else if(sigName == "WinOpenClsReqByRKEKey"){ this->pCanShm->WinOpenClsReqByRKEKey=val;}
	else if(sigName == "IGONReason"){ this->pCanShm->IGONReason=val;}
	else if(sigName == "PowerMode"){ this->pCanShm->PowerMode=val;}
	else if(sigName == "ShiftingAllow"){ this->pCanShm->ShiftingAllow=val;}
	else if(sigName == "WiperFaultSt"){ this->pCanShm->WiperFaultSt=val;}
	else if(sigName == "RMKeyBatterySt"){ this->pCanShm->RMKeyBatterySt=val;}
	else if(sigName == "RMKeyButtonSt"){ this->pCanShm->RMKeyButtonSt=val;}
	else if(sigName == "ExternalUnlockAndLockReq"){ this->pCanShm->ExternalUnlockAndLockReq=val;}
	else if(sigName == "SecurityVerificationError_BCM"){ this->pCanShm->SecurityVerificationError_BCM=val;}
	else if(sigName == "ExternalLockSt"){ this->pCanShm->ExternalLockSt=val;}
	else if(sigName == "AntiTheftSt"){ this->pCanShm->AntiTheftSt=val;}
	else if(sigName == "ACChargingPortUnlockRequest_BCM"){ this->pCanShm->ACChargingPortUnlockRequest_BCM=val;}
	else if(sigName == "WirelessChargeFunctionReq"){ this->pCanShm->WirelessChargeFunctionReq=val;}
	else if(sigName == "BLE_DoorUnLock"){ this->pCanShm->BLE_DoorUnLock=val;}
	else if(sigName == "BLE_DoorLock"){ this->pCanShm->BLE_DoorLock=val;}
	else if(sigName == "ExternalLockUnlockSuccess"){ this->pCanShm->ExternalLockUnlockSuccess=val;}
	else if(sigName == "BCM_PLGHeightReq"){ this->pCanShm->BCM_PLGHeightReq=val;}
	else if(sigName == "EntityID0"){ this->pCanShm->EntityID0=val;}
	else if(sigName == "EntityID1"){ this->pCanShm->EntityID1=val;}
	else if(sigName == "EntityID2"){ this->pCanShm->EntityID2=val;}
	else if(sigName == "EntityID3"){ this->pCanShm->EntityID3=val;}
	else if(sigName == "EntityID4"){ this->pCanShm->EntityID4=val;}
	else if(sigName == "EntityID5"){ this->pCanShm->EntityID5=val;}
	else if(sigName == "EntityID6"){ this->pCanShm->EntityID6=val;}
	else if(sigName == "EntityID7"){ this->pCanShm->EntityID7=val;}
	else if(sigName == "EntityID8"){ this->pCanShm->EntityID8=val;}
	else if(sigName == "EntityID9"){ this->pCanShm->EntityID9=val;}
	else if(sigName == "SeatVentFaultSt_RL"){ this->pCanShm->SeatVentFaultSt_RL=val;}
	else if(sigName == "SeatVentFaultSt_RR"){ this->pCanShm->SeatVentFaultSt_RR=val;}
	else if(sigName == "HighpressureTankPortUnlockReq"){ this->pCanShm->HighpressureTankPortUnlockReq=val;}
	else if(sigName == "BCM_HighpressureTankPortTipInfo"){ this->pCanShm->BCM_HighpressureTankPortTipInfo=val;}
	else if(sigName == "HornHonkEnaSt"){ this->pCanShm->HornHonkEnaSt=val;}
	else if(sigName == "LuggageDoorUnlockEnableSt"){ this->pCanShm->LuggageDoorUnlockEnableSt=val;}
	else if(sigName == "ChildSafeLockSt_L_Door"){ this->pCanShm->ChildSafeLockSt_L_Door=val;}
	else if(sigName == "ChildSafeLockSt_R_Door"){ this->pCanShm->ChildSafeLockSt_R_Door=val;}
	else if(sigName == "ChildSafeLockFunSt_L_Win"){ this->pCanShm->ChildSafeLockFunSt_L_Win=val;}
	else if(sigName == "ChildSafeLockFunSt_R_Win"){ this->pCanShm->ChildSafeLockFunSt_R_Win=val;}
	else if(sigName == "EntityID10"){ this->pCanShm->EntityID10=val;}
	else if(sigName == "EntityID11"){ this->pCanShm->EntityID11=val;}
	else if(sigName == "EntityID12"){ this->pCanShm->EntityID12=val;}
	else if(sigName == "EntityID13"){ this->pCanShm->EntityID13=val;}
	else if(sigName == "EntityID14"){ this->pCanShm->EntityID14=val;}
	else if(sigName == "EntityID15"){ this->pCanShm->EntityID15=val;}
	else if(sigName == "SteeringWheelNTCTemperature"){ this->pCanShm->SteeringWheelNTCTemperature=val;}
	else if(sigName == "RKEKeyLocation1"){ this->pCanShm->RKEKeyLocation1=val;}
	else if(sigName == "RKEKeyLocation2"){ this->pCanShm->RKEKeyLocation2=val;}
	else if(sigName == "Lock"){ this->pCanShm->Lock=val;}
	else if(sigName == "Unlock"){ this->pCanShm->Unlock=val;}
	else if(sigName == "BCM_Diag_Req_Valid"){ this->pCanShm->BCM_Diag_Req_Valid=val;}
	else if(sigName == "BCM_Phy_Req_Data"){ this->pCanShm->BCM_Phy_Req_Data=val;}
	else if(sigName == "BCM_Diag_Resp_Valid"){ this->pCanShm->BCM_Diag_Resp_Valid=val;}
	else if(sigName == "BCM_Phy_Resp_Data"){ this->pCanShm->BCM_Phy_Resp_Data=val;}
	else if(sigName == "BCM_test_IDS_Valid"){ this->pCanShm->BCM_test_IDS_Valid=val;}
	else if(sigName == "IDS_Req_IVI"){ this->pCanShm->IDS_Req_IVI=val;}
	else if(sigName == "IDS_Rsp_BCM"){ this->pCanShm->IDS_Rsp_BCM=val;}
	else if(sigName == "BLE_1_Valid"){ this->pCanShm->BLE_1_Valid=val;}
	else if(sigName == "BLEAntRSSI_FL"){ this->pCanShm->BLEAntRSSI_FL=val;}
	else if(sigName == "BLEAntRSSI_FR"){ this->pCanShm->BLEAntRSSI_FR=val;}
	else if(sigName == "BLEAntRSSI_Tail"){ this->pCanShm->BLEAntRSSI_Tail=val;}
	else if(sigName == "BluetoothKeyLocation"){ this->pCanShm->BluetoothKeyLocation=val;}
	else if(sigName == "BluetoothDoorLockCmd"){ this->pCanShm->BluetoothDoorLockCmd=val;}
	else if(sigName == "BluetoothLuggageCmd"){ this->pCanShm->BluetoothLuggageCmd=val;}
	else if(sigName == "BluetoothWindowCmd"){ this->pCanShm->BluetoothWindowCmd=val;}
	else if(sigName == "BluetoothFindCarModeCmd"){ this->pCanShm->BluetoothFindCarModeCmd=val;}
	else if(sigName == "BluetoothKeyID1"){ this->pCanShm->BluetoothKeyID1=val;}
	else if(sigName == "BluetoothKeyID2"){ this->pCanShm->BluetoothKeyID2=val;}
	else if(sigName == "BluetoothKeyID3"){ this->pCanShm->BluetoothKeyID3=val;}
	else if(sigName == "BluetoothKeyID4"){ this->pCanShm->BluetoothKeyID4=val;}
	else if(sigName == "BluetoothKeyID5"){ this->pCanShm->BluetoothKeyID5=val;}
	else if(sigName == "BluetoothKeyID6"){ this->pCanShm->BluetoothKeyID6=val;}
	else if(sigName == "BluetoothKeyID7"){ this->pCanShm->BluetoothKeyID7=val;}
	else if(sigName == "BluetoothKeyID8"){ this->pCanShm->BluetoothKeyID8=val;}
	else if(sigName == "BluetoothKeyID9"){ this->pCanShm->BluetoothKeyID9=val;}
	else if(sigName == "BluetoothKeyID10"){ this->pCanShm->BluetoothKeyID10=val;}
	else if(sigName == "BluetoothKeyID11"){ this->pCanShm->BluetoothKeyID11=val;}
	else if(sigName == "BluetoothKeyID12"){ this->pCanShm->BluetoothKeyID12=val;}
	else if(sigName == "BluetoothKeyID13"){ this->pCanShm->BluetoothKeyID13=val;}
	else if(sigName == "BluetoothKeyID14"){ this->pCanShm->BluetoothKeyID14=val;}
	else if(sigName == "BLE_Diag_Req_Valid"){ this->pCanShm->BLE_Diag_Req_Valid=val;}
	else if(sigName == "BLE_Phy_Req_Data"){ this->pCanShm->BLE_Phy_Req_Data=val;}
	else if(sigName == "BLE_Diag_Resp_Valid"){ this->pCanShm->BLE_Diag_Resp_Valid=val;}
	else if(sigName == "BLE_Phy_Resp_Data"){ this->pCanShm->BLE_Phy_Resp_Data=val;}
	else if(sigName == "BMS_1_Valid"){ this->pCanShm->BMS_1_Valid=val;}
	else if(sigName == "Checksum_BMS_1"){ this->pCanShm->Checksum_BMS_1=val;}
	else if(sigName == "LiveCounter_BMS_1"){ this->pCanShm->LiveCounter_BMS_1=val;}
	else if(sigName == "BMS_BatteryPackVoltage"){ this->pCanShm->BMS_BatteryPackVoltage=val;}
	else if(sigName == "BatteryCorrectTip"){ this->pCanShm->BatteryCorrectTip=val;}
	else if(sigName == "BMS_highVoltagePowerDownTip"){ this->pCanShm->BMS_highVoltagePowerDownTip=val;}
	else if(sigName == "BMS_BatteryPackCurrent"){ this->pCanShm->BMS_BatteryPackCurrent=val;}
	else if(sigName == "BMS_ChargeStatus"){ this->pCanShm->BMS_ChargeStatus=val;}
	else if(sigName == "BMS_BatteryPackStatus"){ this->pCanShm->BMS_BatteryPackStatus=val;}
	else if(sigName == "BMS_HeatingRequest"){ this->pCanShm->BMS_HeatingRequest=val;}
	else if(sigName == "BMS_MainPlusContactorCoilState"){ this->pCanShm->BMS_MainPlusContactorCoilState=val;}
	else if(sigName == "BMS_PrechargeContactorCoilState"){ this->pCanShm->BMS_PrechargeContactorCoilState=val;}
	else if(sigName == "BMS_MainPlusContactorCoilFault"){ this->pCanShm->BMS_MainPlusContactorCoilFault=val;}
	else if(sigName == "BMS_MainMinusContactorCoilFault"){ this->pCanShm->BMS_MainMinusContactorCoilFault=val;}
	else if(sigName == "BMS_PrechargeContactorCoilFault"){ this->pCanShm->BMS_PrechargeContactorCoilFault=val;}
	else if(sigName == "BMS_ChargePlusContactorCoilFault"){ this->pCanShm->BMS_ChargePlusContactorCoilFault=val;}
	else if(sigName == "BMS_ChgMinusContactorCoilFault"){ this->pCanShm->BMS_ChgMinusContactorCoilFault=val;}
	else if(sigName == "BMS_MainPlusContactorFault"){ this->pCanShm->BMS_MainPlusContactorFault=val;}
	else if(sigName == "BMS_MainMinusContactorFault"){ this->pCanShm->BMS_MainMinusContactorFault=val;}
	else if(sigName == "BMS_ChargePlusContactorFault"){ this->pCanShm->BMS_ChargePlusContactorFault=val;}
	else if(sigName == "BMS_ChargeMinusContactorFault"){ this->pCanShm->BMS_ChargeMinusContactorFault=val;}
	else if(sigName == "BMS_BatChgPowerAvailable_Con"){ this->pCanShm->BMS_BatChgPowerAvailable_Con=val;}
	else if(sigName == "BMS_BatDischgPowerAvailable_Con"){ this->pCanShm->BMS_BatDischgPowerAvailable_Con=val;}
	else if(sigName == "BMS_BatChgPowerAvailable_Ins"){ this->pCanShm->BMS_BatChgPowerAvailable_Ins=val;}
	else if(sigName == "BMS_BatDischgPowerAvailable_Ins"){ this->pCanShm->BMS_BatDischgPowerAvailable_Ins=val;}
	else if(sigName == "BMS_BatChgCurAvailable_Ins"){ this->pCanShm->BMS_BatChgCurAvailable_Ins=val;}
	else if(sigName == "BMS_BatDisChgCurAvailable_Ins"){ this->pCanShm->BMS_BatDisChgCurAvailable_Ins=val;}
	else if(sigName == "BMS_2_Valid"){ this->pCanShm->BMS_2_Valid=val;}
	else if(sigName == "Checksum_BMS_2"){ this->pCanShm->Checksum_BMS_2=val;}
	else if(sigName == "LiveCounter_BMS_2"){ this->pCanShm->LiveCounter_BMS_2=val;}
	else if(sigName == "BMS_SWVersionByte1"){ this->pCanShm->BMS_SWVersionByte1=val;}
	else if(sigName == "BMS_SWVersionByte2"){ this->pCanShm->BMS_SWVersionByte2=val;}
	else if(sigName == "BMS_SWVersionByte3"){ this->pCanShm->BMS_SWVersionByte3=val;}
	else if(sigName == "BMS_SWVersionByte4"){ this->pCanShm->BMS_SWVersionByte4=val;}
	else if(sigName == "BMS_3_Valid"){ this->pCanShm->BMS_3_Valid=val;}
	else if(sigName == "Checksum_BMS_3"){ this->pCanShm->Checksum_BMS_3=val;}
	else if(sigName == "LiveCounter_BMS_3"){ this->pCanShm->LiveCounter_BMS_3=val;}
	else if(sigName == "BatteryMAXTemperatureLocation"){ this->pCanShm->BatteryMAXTemperatureLocation=val;}
	else if(sigName == "BatteryMAXTemperature"){ this->pCanShm->BatteryMAXTemperature=val;}
	else if(sigName == "BatteryMINTemperatureLocation"){ this->pCanShm->BatteryMINTemperatureLocation=val;}
	else if(sigName == "BatteryMINTemperature"){ this->pCanShm->BatteryMINTemperature=val;}
	else if(sigName == "BatteryInletWaterTemperature"){ this->pCanShm->BatteryInletWaterTemperature=val;}
	else if(sigName == "BatteryOutletWaterTemperature"){ this->pCanShm->BatteryOutletWaterTemperature=val;}
	else if(sigName == "BMS_BatteryPackTemperature"){ this->pCanShm->BMS_BatteryPackTemperature=val;}
	else if(sigName == "BatteryTemperatureProbeCounts"){ this->pCanShm->BatteryTemperatureProbeCounts=val;}
	else if(sigName == "BatteryMAXCellVoltageLocation"){ this->pCanShm->BatteryMAXCellVoltageLocation=val;}
	else if(sigName == "BatteryMAXCellVoltage"){ this->pCanShm->BatteryMAXCellVoltage=val;}
	else if(sigName == "BatteryMINCellVoltageLocation"){ this->pCanShm->BatteryMINCellVoltageLocation=val;}
	else if(sigName == "BatteryMINCellVoltage"){ this->pCanShm->BatteryMINCellVoltage=val;}
	else if(sigName == "BatteryAvgCellVoltage"){ this->pCanShm->BatteryAvgCellVoltage=val;}
	else if(sigName == "BMS_ChgStaOutputCur"){ this->pCanShm->BMS_ChgStaOutputCur=val;}
	else if(sigName == "BMS_ChgStaOutputV"){ this->pCanShm->BMS_ChgStaOutputV=val;}
	else if(sigName == "BMS_InstantPowerConsumption"){ this->pCanShm->BMS_InstantPowerConsumption=val;}
	else if(sigName == "InsulationMonitorWarning"){ this->pCanShm->InsulationMonitorWarning=val;}
	else if(sigName == "BMS_ChgStaParameterConfigSt"){ this->pCanShm->BMS_ChgStaParameterConfigSt=val;}
	else if(sigName == "BMS_ChargeStationStatus"){ this->pCanShm->BMS_ChargeStationStatus=val;}
	else if(sigName == "BMS_RemaingChargeTime"){ this->pCanShm->BMS_RemaingChargeTime=val;}
	else if(sigName == "BMS_ChargeStationHandShakeSt"){ this->pCanShm->BMS_ChargeStationHandShakeSt=val;}
	else if(sigName == "BMS_BatteryPackSOH"){ this->pCanShm->BMS_BatteryPackSOH=val;}
	else if(sigName == "BMS_BatteryPackSOC"){ this->pCanShm->BMS_BatteryPackSOC=val;}
	else if(sigName == "BMS_RemainingEnergyRatio"){ this->pCanShm->BMS_RemainingEnergyRatio=val;}
	else if(sigName == "BMS_BatteryPackSOC_Display"){ this->pCanShm->BMS_BatteryPackSOC_Display=val;}
	else if(sigName == "BMS_RemaingHeatTime"){ this->pCanShm->BMS_RemaingHeatTime=val;}
	else if(sigName == "BMS_BatteryChargedEnergy"){ this->pCanShm->BMS_BatteryChargedEnergy=val;}
	else if(sigName == "BMS_BatteryDischargedEnergy"){ this->pCanShm->BMS_BatteryDischargedEnergy=val;}
	else if(sigName == "BMS_WorkingMode"){ this->pCanShm->BMS_WorkingMode=val;}
	else if(sigName == "BMS_CellPara_04"){ this->pCanShm->BMS_CellPara_04=val;}
	else if(sigName == "BMS_CellPara_05"){ this->pCanShm->BMS_CellPara_05=val;}
	else if(sigName == "BMS_CellPara_06"){ this->pCanShm->BMS_CellPara_06=val;}
	else if(sigName == "BMS_CellPara_07"){ this->pCanShm->BMS_CellPara_07=val;}
	else if(sigName == "BMS_4_Valid"){ this->pCanShm->BMS_4_Valid=val;}
	else if(sigName == "Checksum_BMS_4"){ this->pCanShm->Checksum_BMS_4=val;}
	else if(sigName == "LiveCounter_BMS_4"){ this->pCanShm->LiveCounter_BMS_4=val;}
	else if(sigName == "CellBalanceFlg"){ this->pCanShm->CellBalanceFlg=val;}
	else if(sigName == "BMS_InitialSOCJumpFlag"){ this->pCanShm->BMS_InitialSOCJumpFlag=val;}
	else if(sigName == "BMS_ChargeCorrectSOCFlag"){ this->pCanShm->BMS_ChargeCorrectSOCFlag=val;}
	else if(sigName == "BMS_CellPara_01"){ this->pCanShm->BMS_CellPara_01=val;}
	else if(sigName == "BMS_CellPara_02"){ this->pCanShm->BMS_CellPara_02=val;}
	else if(sigName == "BMS_CellPara_03"){ this->pCanShm->BMS_CellPara_03=val;}
	else if(sigName == "BMS_CellPara_08"){ this->pCanShm->BMS_CellPara_08=val;}
	else if(sigName == "InsulationResistor"){ this->pCanShm->InsulationResistor=val;}
	else if(sigName == "BMS_CellPara_09"){ this->pCanShm->BMS_CellPara_09=val;}
	else if(sigName == "BMS_CellPara_10"){ this->pCanShm->BMS_CellPara_10=val;}
	else if(sigName == "BMS_CellTemp_Valid"){ this->pCanShm->BMS_CellTemp_Valid=val;}
	else if(sigName == "BatteryCellTempValue_01"){ this->pCanShm->BatteryCellTempValue_01=val;}
	else if(sigName == "BatteryCellTempValue_02"){ this->pCanShm->BatteryCellTempValue_02=val;}
	else if(sigName == "BatteryCellTempValue_03"){ this->pCanShm->BatteryCellTempValue_03=val;}
	else if(sigName == "BatteryCellTempValue_04"){ this->pCanShm->BatteryCellTempValue_04=val;}
	else if(sigName == "BatteryCellTempValue_05"){ this->pCanShm->BatteryCellTempValue_05=val;}
	else if(sigName == "BatteryCellTempValue_06"){ this->pCanShm->BatteryCellTempValue_06=val;}
	else if(sigName == "BatteryCellTempValue_07"){ this->pCanShm->BatteryCellTempValue_07=val;}
	else if(sigName == "BatteryCellTempValue_08"){ this->pCanShm->BatteryCellTempValue_08=val;}
	else if(sigName == "BatteryCellTempValue_09"){ this->pCanShm->BatteryCellTempValue_09=val;}
	else if(sigName == "BatteryCellTempValue_10"){ this->pCanShm->BatteryCellTempValue_10=val;}
	else if(sigName == "BatteryCellTempValue_11"){ this->pCanShm->BatteryCellTempValue_11=val;}
	else if(sigName == "BatteryCellTempValue_12"){ this->pCanShm->BatteryCellTempValue_12=val;}
	else if(sigName == "BatteryCellTempValue_13"){ this->pCanShm->BatteryCellTempValue_13=val;}
	else if(sigName == "BatteryCellTempValue_14"){ this->pCanShm->BatteryCellTempValue_14=val;}
	else if(sigName == "BatteryCellTempValue_15"){ this->pCanShm->BatteryCellTempValue_15=val;}
	else if(sigName == "BatteryCellTempValue_16"){ this->pCanShm->BatteryCellTempValue_16=val;}
	else if(sigName == "BatteryCellTempValue_17"){ this->pCanShm->BatteryCellTempValue_17=val;}
	else if(sigName == "BatteryCellTempValue_18"){ this->pCanShm->BatteryCellTempValue_18=val;}
	else if(sigName == "BatteryCellTempValue_19"){ this->pCanShm->BatteryCellTempValue_19=val;}
	else if(sigName == "BatteryCellTempValue_20"){ this->pCanShm->BatteryCellTempValue_20=val;}
	else if(sigName == "BatteryCellTempValue_21"){ this->pCanShm->BatteryCellTempValue_21=val;}
	else if(sigName == "BatteryCellTempValue_22"){ this->pCanShm->BatteryCellTempValue_22=val;}
	else if(sigName == "BatteryCellTempValue_23"){ this->pCanShm->BatteryCellTempValue_23=val;}
	else if(sigName == "BatteryCellTempValue_24"){ this->pCanShm->BatteryCellTempValue_24=val;}
	else if(sigName == "BatteryCellTempValue_25"){ this->pCanShm->BatteryCellTempValue_25=val;}
	else if(sigName == "BatteryCellTempValue_26"){ this->pCanShm->BatteryCellTempValue_26=val;}
	else if(sigName == "BatteryCellTempValue_27"){ this->pCanShm->BatteryCellTempValue_27=val;}
	else if(sigName == "BatteryCellTempValue_28"){ this->pCanShm->BatteryCellTempValue_28=val;}
	else if(sigName == "BatteryCellTempValue_29"){ this->pCanShm->BatteryCellTempValue_29=val;}
	else if(sigName == "BatteryCellTempValue_30"){ this->pCanShm->BatteryCellTempValue_30=val;}
	else if(sigName == "BatteryCellTempValue_31"){ this->pCanShm->BatteryCellTempValue_31=val;}
	else if(sigName == "BatteryCellTempValue_32"){ this->pCanShm->BatteryCellTempValue_32=val;}
	else if(sigName == "BatteryCellTempValue_33"){ this->pCanShm->BatteryCellTempValue_33=val;}
	else if(sigName == "BatteryCellTempValue_34"){ this->pCanShm->BatteryCellTempValue_34=val;}
	else if(sigName == "BatteryCellTempValue_35"){ this->pCanShm->BatteryCellTempValue_35=val;}
	else if(sigName == "BatteryCellTempValue_36"){ this->pCanShm->BatteryCellTempValue_36=val;}
	else if(sigName == "BatteryCellTempValue_37"){ this->pCanShm->BatteryCellTempValue_37=val;}
	else if(sigName == "BatteryCellTempValue_38"){ this->pCanShm->BatteryCellTempValue_38=val;}
	else if(sigName == "BatteryCellTempValue_39"){ this->pCanShm->BatteryCellTempValue_39=val;}
	else if(sigName == "BatteryCellTempValue_40"){ this->pCanShm->BatteryCellTempValue_40=val;}
	else if(sigName == "BatteryCellTempValue_41"){ this->pCanShm->BatteryCellTempValue_41=val;}
	else if(sigName == "BatteryCellTempValue_42"){ this->pCanShm->BatteryCellTempValue_42=val;}
	else if(sigName == "BatteryCellTempValue_43"){ this->pCanShm->BatteryCellTempValue_43=val;}
	else if(sigName == "BatteryCellTempValue_44"){ this->pCanShm->BatteryCellTempValue_44=val;}
	else if(sigName == "BatteryCellTempValue_45"){ this->pCanShm->BatteryCellTempValue_45=val;}
	else if(sigName == "BatteryCellTempValue_46"){ this->pCanShm->BatteryCellTempValue_46=val;}
	else if(sigName == "BatteryCellTempValue_47"){ this->pCanShm->BatteryCellTempValue_47=val;}
	else if(sigName == "BatteryCellTempValue_48"){ this->pCanShm->BatteryCellTempValue_48=val;}
	else if(sigName == "BMS_CellVoltage1_Valid"){ this->pCanShm->BMS_CellVoltage1_Valid=val;}
	else if(sigName == "BatteryCellVoltageValue_01"){ this->pCanShm->BatteryCellVoltageValue_01=val;}
	else if(sigName == "BatteryCellVoltageValue_02"){ this->pCanShm->BatteryCellVoltageValue_02=val;}
	else if(sigName == "BatteryCellVoltageValue_03"){ this->pCanShm->BatteryCellVoltageValue_03=val;}
	else if(sigName == "BatteryCellVoltageValue_04"){ this->pCanShm->BatteryCellVoltageValue_04=val;}
	else if(sigName == "BatteryCellVoltageValue_05"){ this->pCanShm->BatteryCellVoltageValue_05=val;}
	else if(sigName == "BatteryCellVoltageValue_06"){ this->pCanShm->BatteryCellVoltageValue_06=val;}
	else if(sigName == "BatteryCellVoltageValue_07"){ this->pCanShm->BatteryCellVoltageValue_07=val;}
	else if(sigName == "BatteryCellVoltageValue_08"){ this->pCanShm->BatteryCellVoltageValue_08=val;}
	else if(sigName == "BatteryCellVoltageValue_09"){ this->pCanShm->BatteryCellVoltageValue_09=val;}
	else if(sigName == "BatteryCellVoltageValue_10"){ this->pCanShm->BatteryCellVoltageValue_10=val;}
	else if(sigName == "BatteryCellVoltageValue_11"){ this->pCanShm->BatteryCellVoltageValue_11=val;}
	else if(sigName == "BatteryCellVoltageValue_12"){ this->pCanShm->BatteryCellVoltageValue_12=val;}
	else if(sigName == "BatteryCellVoltageValue_13"){ this->pCanShm->BatteryCellVoltageValue_13=val;}
	else if(sigName == "BatteryCellVoltageValue_14"){ this->pCanShm->BatteryCellVoltageValue_14=val;}
	else if(sigName == "BatteryCellVoltageValue_15"){ this->pCanShm->BatteryCellVoltageValue_15=val;}
	else if(sigName == "BatteryCellVoltageValue_16"){ this->pCanShm->BatteryCellVoltageValue_16=val;}
	else if(sigName == "BatteryCellVoltageValue_17"){ this->pCanShm->BatteryCellVoltageValue_17=val;}
	else if(sigName == "BatteryCellVoltageValue_18"){ this->pCanShm->BatteryCellVoltageValue_18=val;}
	else if(sigName == "BatteryCellVoltageValue_19"){ this->pCanShm->BatteryCellVoltageValue_19=val;}
	else if(sigName == "BatteryCellVoltageValue_20"){ this->pCanShm->BatteryCellVoltageValue_20=val;}
	else if(sigName == "BatteryCellVoltageValue_21"){ this->pCanShm->BatteryCellVoltageValue_21=val;}
	else if(sigName == "BatteryCellVoltageValue_22"){ this->pCanShm->BatteryCellVoltageValue_22=val;}
	else if(sigName == "BatteryCellVoltageValue_23"){ this->pCanShm->BatteryCellVoltageValue_23=val;}
	else if(sigName == "BatteryCellVoltageValue_24"){ this->pCanShm->BatteryCellVoltageValue_24=val;}
	else if(sigName == "BatteryCellVoltageValue_25"){ this->pCanShm->BatteryCellVoltageValue_25=val;}
	else if(sigName == "BatteryCellVoltageValue_26"){ this->pCanShm->BatteryCellVoltageValue_26=val;}
	else if(sigName == "BatteryCellVoltageValue_27"){ this->pCanShm->BatteryCellVoltageValue_27=val;}
	else if(sigName == "BatteryCellVoltageValue_28"){ this->pCanShm->BatteryCellVoltageValue_28=val;}
	else if(sigName == "BatteryCellVoltageValue_29"){ this->pCanShm->BatteryCellVoltageValue_29=val;}
	else if(sigName == "BatteryCellVoltageValue_30"){ this->pCanShm->BatteryCellVoltageValue_30=val;}
	else if(sigName == "BatteryCellVoltageValue_31"){ this->pCanShm->BatteryCellVoltageValue_31=val;}
	else if(sigName == "BatteryCellVoltageValue_32"){ this->pCanShm->BatteryCellVoltageValue_32=val;}
	else if(sigName == "BMS_CellVoltage2_Valid"){ this->pCanShm->BMS_CellVoltage2_Valid=val;}
	else if(sigName == "BatteryCellVoltageValue_33"){ this->pCanShm->BatteryCellVoltageValue_33=val;}
	else if(sigName == "BatteryCellVoltageValue_34"){ this->pCanShm->BatteryCellVoltageValue_34=val;}
	else if(sigName == "BatteryCellVoltageValue_35"){ this->pCanShm->BatteryCellVoltageValue_35=val;}
	else if(sigName == "BatteryCellVoltageValue_36"){ this->pCanShm->BatteryCellVoltageValue_36=val;}
	else if(sigName == "BatteryCellVoltageValue_37"){ this->pCanShm->BatteryCellVoltageValue_37=val;}
	else if(sigName == "BatteryCellVoltageValue_38"){ this->pCanShm->BatteryCellVoltageValue_38=val;}
	else if(sigName == "BatteryCellVoltageValue_39"){ this->pCanShm->BatteryCellVoltageValue_39=val;}
	else if(sigName == "BatteryCellVoltageValue_40"){ this->pCanShm->BatteryCellVoltageValue_40=val;}
	else if(sigName == "BatteryCellVoltageValue_41"){ this->pCanShm->BatteryCellVoltageValue_41=val;}
	else if(sigName == "BatteryCellVoltageValue_42"){ this->pCanShm->BatteryCellVoltageValue_42=val;}
	else if(sigName == "BatteryCellVoltageValue_43"){ this->pCanShm->BatteryCellVoltageValue_43=val;}
	else if(sigName == "BatteryCellVoltageValue_44"){ this->pCanShm->BatteryCellVoltageValue_44=val;}
	else if(sigName == "BatteryCellVoltageValue_45"){ this->pCanShm->BatteryCellVoltageValue_45=val;}
	else if(sigName == "BatteryCellVoltageValue_46"){ this->pCanShm->BatteryCellVoltageValue_46=val;}
	else if(sigName == "BatteryCellVoltageValue_47"){ this->pCanShm->BatteryCellVoltageValue_47=val;}
	else if(sigName == "BatteryCellVoltageValue_48"){ this->pCanShm->BatteryCellVoltageValue_48=val;}
	else if(sigName == "BatteryCellVoltageValue_49"){ this->pCanShm->BatteryCellVoltageValue_49=val;}
	else if(sigName == "BatteryCellVoltageValue_50"){ this->pCanShm->BatteryCellVoltageValue_50=val;}
	else if(sigName == "BatteryCellVoltageValue_51"){ this->pCanShm->BatteryCellVoltageValue_51=val;}
	else if(sigName == "BatteryCellVoltageValue_52"){ this->pCanShm->BatteryCellVoltageValue_52=val;}
	else if(sigName == "BatteryCellVoltageValue_53"){ this->pCanShm->BatteryCellVoltageValue_53=val;}
	else if(sigName == "BatteryCellVoltageValue_54"){ this->pCanShm->BatteryCellVoltageValue_54=val;}
	else if(sigName == "BatteryCellVoltageValue_55"){ this->pCanShm->BatteryCellVoltageValue_55=val;}
	else if(sigName == "BatteryCellVoltageValue_56"){ this->pCanShm->BatteryCellVoltageValue_56=val;}
	else if(sigName == "BatteryCellVoltageValue_57"){ this->pCanShm->BatteryCellVoltageValue_57=val;}
	else if(sigName == "BatteryCellVoltageValue_58"){ this->pCanShm->BatteryCellVoltageValue_58=val;}
	else if(sigName == "BatteryCellVoltageValue_59"){ this->pCanShm->BatteryCellVoltageValue_59=val;}
	else if(sigName == "BatteryCellVoltageValue_60"){ this->pCanShm->BatteryCellVoltageValue_60=val;}
	else if(sigName == "BatteryCellVoltageValue_61"){ this->pCanShm->BatteryCellVoltageValue_61=val;}
	else if(sigName == "BatteryCellVoltageValue_62"){ this->pCanShm->BatteryCellVoltageValue_62=val;}
	else if(sigName == "BatteryCellVoltageValue_63"){ this->pCanShm->BatteryCellVoltageValue_63=val;}
	else if(sigName == "BatteryCellVoltageValue_64"){ this->pCanShm->BatteryCellVoltageValue_64=val;}
	else if(sigName == "BMS_CellVoltage3_Valid"){ this->pCanShm->BMS_CellVoltage3_Valid=val;}
	else if(sigName == "BatteryCellVoltageValue_65"){ this->pCanShm->BatteryCellVoltageValue_65=val;}
	else if(sigName == "BatteryCellVoltageValue_66"){ this->pCanShm->BatteryCellVoltageValue_66=val;}
	else if(sigName == "BatteryCellVoltageValue_67"){ this->pCanShm->BatteryCellVoltageValue_67=val;}
	else if(sigName == "BatteryCellVoltageValue_68"){ this->pCanShm->BatteryCellVoltageValue_68=val;}
	else if(sigName == "BatteryCellVoltageValue_69"){ this->pCanShm->BatteryCellVoltageValue_69=val;}
	else if(sigName == "BatteryCellVoltageValue_70"){ this->pCanShm->BatteryCellVoltageValue_70=val;}
	else if(sigName == "BatteryCellVoltageValue_71"){ this->pCanShm->BatteryCellVoltageValue_71=val;}
	else if(sigName == "BatteryCellVoltageValue_72"){ this->pCanShm->BatteryCellVoltageValue_72=val;}
	else if(sigName == "BatteryCellVoltageValue_73"){ this->pCanShm->BatteryCellVoltageValue_73=val;}
	else if(sigName == "BatteryCellVoltageValue_74"){ this->pCanShm->BatteryCellVoltageValue_74=val;}
	else if(sigName == "BatteryCellVoltageValue_75"){ this->pCanShm->BatteryCellVoltageValue_75=val;}
	else if(sigName == "BatteryCellVoltageValue_76"){ this->pCanShm->BatteryCellVoltageValue_76=val;}
	else if(sigName == "BatteryCellVoltageValue_77"){ this->pCanShm->BatteryCellVoltageValue_77=val;}
	else if(sigName == "BatteryCellVoltageValue_78"){ this->pCanShm->BatteryCellVoltageValue_78=val;}
	else if(sigName == "BatteryCellVoltageValue_79"){ this->pCanShm->BatteryCellVoltageValue_79=val;}
	else if(sigName == "BatteryCellVoltageValue_80"){ this->pCanShm->BatteryCellVoltageValue_80=val;}
	else if(sigName == "BatteryCellVoltageValue_81"){ this->pCanShm->BatteryCellVoltageValue_81=val;}
	else if(sigName == "BatteryCellVoltageValue_82"){ this->pCanShm->BatteryCellVoltageValue_82=val;}
	else if(sigName == "BatteryCellVoltageValue_83"){ this->pCanShm->BatteryCellVoltageValue_83=val;}
	else if(sigName == "BatteryCellVoltageValue_84"){ this->pCanShm->BatteryCellVoltageValue_84=val;}
	else if(sigName == "BatteryCellVoltageValue_85"){ this->pCanShm->BatteryCellVoltageValue_85=val;}
	else if(sigName == "BatteryCellVoltageValue_86"){ this->pCanShm->BatteryCellVoltageValue_86=val;}
	else if(sigName == "BatteryCellVoltageValue_87"){ this->pCanShm->BatteryCellVoltageValue_87=val;}
	else if(sigName == "BatteryCellVoltageValue_88"){ this->pCanShm->BatteryCellVoltageValue_88=val;}
	else if(sigName == "BatteryCellVoltageValue_89"){ this->pCanShm->BatteryCellVoltageValue_89=val;}
	else if(sigName == "BatteryCellVoltageValue_90"){ this->pCanShm->BatteryCellVoltageValue_90=val;}
	else if(sigName == "BatteryCellVoltageValue_91"){ this->pCanShm->BatteryCellVoltageValue_91=val;}
	else if(sigName == "BatteryCellVoltageValue_92"){ this->pCanShm->BatteryCellVoltageValue_92=val;}
	else if(sigName == "BatteryCellVoltageValue_93"){ this->pCanShm->BatteryCellVoltageValue_93=val;}
	else if(sigName == "BatteryCellVoltageValue_94"){ this->pCanShm->BatteryCellVoltageValue_94=val;}
	else if(sigName == "BatteryCellVoltageValue_95"){ this->pCanShm->BatteryCellVoltageValue_95=val;}
	else if(sigName == "BatteryCellVoltageValue_96"){ this->pCanShm->BatteryCellVoltageValue_96=val;}
	else if(sigName == "BMS_CellVoltage4_Valid"){ this->pCanShm->BMS_CellVoltage4_Valid=val;}
	else if(sigName == "BatteryCellVoltageValue_97"){ this->pCanShm->BatteryCellVoltageValue_97=val;}
	else if(sigName == "BatteryCellVoltageValue_98"){ this->pCanShm->BatteryCellVoltageValue_98=val;}
	else if(sigName == "BatteryCellVoltageValue_99"){ this->pCanShm->BatteryCellVoltageValue_99=val;}
	else if(sigName == "BatteryCellVoltageValue_100"){ this->pCanShm->BatteryCellVoltageValue_100=val;}
	else if(sigName == "BatteryCellVoltageValue_101"){ this->pCanShm->BatteryCellVoltageValue_101=val;}
	else if(sigName == "BatteryCellVoltageValue_102"){ this->pCanShm->BatteryCellVoltageValue_102=val;}
	else if(sigName == "BatteryCellVoltageValue_103"){ this->pCanShm->BatteryCellVoltageValue_103=val;}
	else if(sigName == "BatteryCellVoltageValue_104"){ this->pCanShm->BatteryCellVoltageValue_104=val;}
	else if(sigName == "BatteryCellVoltageValue_105"){ this->pCanShm->BatteryCellVoltageValue_105=val;}
	else if(sigName == "BatteryCellVoltageValue_106"){ this->pCanShm->BatteryCellVoltageValue_106=val;}
	else if(sigName == "BatteryCellVoltageValue_107"){ this->pCanShm->BatteryCellVoltageValue_107=val;}
	else if(sigName == "BatteryCellVoltageValue_108"){ this->pCanShm->BatteryCellVoltageValue_108=val;}
	else if(sigName == "BatteryCellVoltageValue_109"){ this->pCanShm->BatteryCellVoltageValue_109=val;}
	else if(sigName == "BatteryCellVoltageValue_110"){ this->pCanShm->BatteryCellVoltageValue_110=val;}
	else if(sigName == "BatteryCellVoltageValue_111"){ this->pCanShm->BatteryCellVoltageValue_111=val;}
	else if(sigName == "BatteryCellVoltageValue_112"){ this->pCanShm->BatteryCellVoltageValue_112=val;}
	else if(sigName == "BatteryCellVoltageValue_113"){ this->pCanShm->BatteryCellVoltageValue_113=val;}
	else if(sigName == "BatteryCellVoltageValue_114"){ this->pCanShm->BatteryCellVoltageValue_114=val;}
	else if(sigName == "BatteryCellVoltageValue_115"){ this->pCanShm->BatteryCellVoltageValue_115=val;}
	else if(sigName == "BatteryCellVoltageValue_116"){ this->pCanShm->BatteryCellVoltageValue_116=val;}
	else if(sigName == "BatteryCellVoltageValue_117"){ this->pCanShm->BatteryCellVoltageValue_117=val;}
	else if(sigName == "BatteryCellVoltageValue_118"){ this->pCanShm->BatteryCellVoltageValue_118=val;}
	else if(sigName == "BatteryCellVoltageValue_119"){ this->pCanShm->BatteryCellVoltageValue_119=val;}
	else if(sigName == "BatteryCellVoltageValue_120"){ this->pCanShm->BatteryCellVoltageValue_120=val;}
	else if(sigName == "BatteryCellVoltageValue_121"){ this->pCanShm->BatteryCellVoltageValue_121=val;}
	else if(sigName == "BatteryCellVoltageValue_122"){ this->pCanShm->BatteryCellVoltageValue_122=val;}
	else if(sigName == "BatteryCellVoltageValue_123"){ this->pCanShm->BatteryCellVoltageValue_123=val;}
	else if(sigName == "BatteryCellVoltageValue_124"){ this->pCanShm->BatteryCellVoltageValue_124=val;}
	else if(sigName == "BatteryCellVoltageValue_125"){ this->pCanShm->BatteryCellVoltageValue_125=val;}
	else if(sigName == "BatteryCellVoltageValue_126"){ this->pCanShm->BatteryCellVoltageValue_126=val;}
	else if(sigName == "BatteryCellVoltageValue_127"){ this->pCanShm->BatteryCellVoltageValue_127=val;}
	else if(sigName == "BatteryCellVoltageValue_128"){ this->pCanShm->BatteryCellVoltageValue_128=val;}
	else if(sigName == "BMS_CellVoltage5_Valid"){ this->pCanShm->BMS_CellVoltage5_Valid=val;}
	else if(sigName == "BatteryCellVoltageValue_129"){ this->pCanShm->BatteryCellVoltageValue_129=val;}
	else if(sigName == "BatteryCellVoltageValue_130"){ this->pCanShm->BatteryCellVoltageValue_130=val;}
	else if(sigName == "BatteryCellVoltageValue_131"){ this->pCanShm->BatteryCellVoltageValue_131=val;}
	else if(sigName == "BatteryCellVoltageValue_132"){ this->pCanShm->BatteryCellVoltageValue_132=val;}
	else if(sigName == "BatteryCellVoltageValue_133"){ this->pCanShm->BatteryCellVoltageValue_133=val;}
	else if(sigName == "BatteryCellVoltageValue_134"){ this->pCanShm->BatteryCellVoltageValue_134=val;}
	else if(sigName == "BatteryCellVoltageValue_135"){ this->pCanShm->BatteryCellVoltageValue_135=val;}
	else if(sigName == "BatteryCellVoltageValue_136"){ this->pCanShm->BatteryCellVoltageValue_136=val;}
	else if(sigName == "BatteryCellVoltageValue_137"){ this->pCanShm->BatteryCellVoltageValue_137=val;}
	else if(sigName == "BatteryCellVoltageValue_138"){ this->pCanShm->BatteryCellVoltageValue_138=val;}
	else if(sigName == "BatteryCellVoltageValue_139"){ this->pCanShm->BatteryCellVoltageValue_139=val;}
	else if(sigName == "BatteryCellVoltageValue_140"){ this->pCanShm->BatteryCellVoltageValue_140=val;}
	else if(sigName == "BatteryCellVoltageValue_141"){ this->pCanShm->BatteryCellVoltageValue_141=val;}
	else if(sigName == "BatteryCellVoltageValue_142"){ this->pCanShm->BatteryCellVoltageValue_142=val;}
	else if(sigName == "BatteryCellVoltageValue_143"){ this->pCanShm->BatteryCellVoltageValue_143=val;}
	else if(sigName == "BatteryCellVoltageValue_144"){ this->pCanShm->BatteryCellVoltageValue_144=val;}
	else if(sigName == "BatteryCellVoltageValue_145"){ this->pCanShm->BatteryCellVoltageValue_145=val;}
	else if(sigName == "BatteryCellVoltageValue_146"){ this->pCanShm->BatteryCellVoltageValue_146=val;}
	else if(sigName == "BatteryCellVoltageValue_147"){ this->pCanShm->BatteryCellVoltageValue_147=val;}
	else if(sigName == "BatteryCellVoltageValue_148"){ this->pCanShm->BatteryCellVoltageValue_148=val;}
	else if(sigName == "BatteryCellVoltageValue_149"){ this->pCanShm->BatteryCellVoltageValue_149=val;}
	else if(sigName == "BatteryCellVoltageValue_150"){ this->pCanShm->BatteryCellVoltageValue_150=val;}
	else if(sigName == "BatteryCellVoltageValue_151"){ this->pCanShm->BatteryCellVoltageValue_151=val;}
	else if(sigName == "BatteryCellVoltageValue_152"){ this->pCanShm->BatteryCellVoltageValue_152=val;}
	else if(sigName == "BatteryCellVoltageValue_153"){ this->pCanShm->BatteryCellVoltageValue_153=val;}
	else if(sigName == "BatteryCellVoltageValue_154"){ this->pCanShm->BatteryCellVoltageValue_154=val;}
	else if(sigName == "BatteryCellVoltageValue_155"){ this->pCanShm->BatteryCellVoltageValue_155=val;}
	else if(sigName == "BatteryCellVoltageValue_156"){ this->pCanShm->BatteryCellVoltageValue_156=val;}
	else if(sigName == "BatteryCellVoltageValue_157"){ this->pCanShm->BatteryCellVoltageValue_157=val;}
	else if(sigName == "BatteryCellVoltageValue_158"){ this->pCanShm->BatteryCellVoltageValue_158=val;}
	else if(sigName == "BatteryCellVoltageValue_159"){ this->pCanShm->BatteryCellVoltageValue_159=val;}
	else if(sigName == "BatteryCellVoltageValue_160"){ this->pCanShm->BatteryCellVoltageValue_160=val;}
	else if(sigName == "BMS_CellVoltage6_Valid"){ this->pCanShm->BMS_CellVoltage6_Valid=val;}
	else if(sigName == "BatteryCellVoltageValue_161"){ this->pCanShm->BatteryCellVoltageValue_161=val;}
	else if(sigName == "BatteryCellVoltageValue_162"){ this->pCanShm->BatteryCellVoltageValue_162=val;}
	else if(sigName == "BatteryCellVoltageValue_163"){ this->pCanShm->BatteryCellVoltageValue_163=val;}
	else if(sigName == "BatteryCellVoltageValue_164"){ this->pCanShm->BatteryCellVoltageValue_164=val;}
	else if(sigName == "BatteryCellVoltageValue_165"){ this->pCanShm->BatteryCellVoltageValue_165=val;}
	else if(sigName == "BatteryCellVoltageValue_166"){ this->pCanShm->BatteryCellVoltageValue_166=val;}
	else if(sigName == "BatteryCellVoltageValue_167"){ this->pCanShm->BatteryCellVoltageValue_167=val;}
	else if(sigName == "BatteryCellVoltageValue_168"){ this->pCanShm->BatteryCellVoltageValue_168=val;}
	else if(sigName == "BatteryCellVoltageValue_169"){ this->pCanShm->BatteryCellVoltageValue_169=val;}
	else if(sigName == "BatteryCellVoltageValue_170"){ this->pCanShm->BatteryCellVoltageValue_170=val;}
	else if(sigName == "BatteryCellVoltageValue_171"){ this->pCanShm->BatteryCellVoltageValue_171=val;}
	else if(sigName == "BatteryCellVoltageValue_172"){ this->pCanShm->BatteryCellVoltageValue_172=val;}
	else if(sigName == "BatteryCellVoltageValue_173"){ this->pCanShm->BatteryCellVoltageValue_173=val;}
	else if(sigName == "BatteryCellVoltageValue_174"){ this->pCanShm->BatteryCellVoltageValue_174=val;}
	else if(sigName == "BatteryCellVoltageValue_175"){ this->pCanShm->BatteryCellVoltageValue_175=val;}
	else if(sigName == "BatteryCellVoltageValue_176"){ this->pCanShm->BatteryCellVoltageValue_176=val;}
	else if(sigName == "BatteryCellVoltageValue_177"){ this->pCanShm->BatteryCellVoltageValue_177=val;}
	else if(sigName == "BatteryCellVoltageValue_178"){ this->pCanShm->BatteryCellVoltageValue_178=val;}
	else if(sigName == "BatteryCellVoltageValue_179"){ this->pCanShm->BatteryCellVoltageValue_179=val;}
	else if(sigName == "BatteryCellVoltageValue_180"){ this->pCanShm->BatteryCellVoltageValue_180=val;}
	else if(sigName == "BatteryCellVoltageValue_181"){ this->pCanShm->BatteryCellVoltageValue_181=val;}
	else if(sigName == "BatteryCellVoltageValue_182"){ this->pCanShm->BatteryCellVoltageValue_182=val;}
	else if(sigName == "BatteryCellVoltageValue_183"){ this->pCanShm->BatteryCellVoltageValue_183=val;}
	else if(sigName == "BatteryCellVoltageValue_184"){ this->pCanShm->BatteryCellVoltageValue_184=val;}
	else if(sigName == "BatteryCellVoltageValue_185"){ this->pCanShm->BatteryCellVoltageValue_185=val;}
	else if(sigName == "BatteryCellVoltageValue_186"){ this->pCanShm->BatteryCellVoltageValue_186=val;}
	else if(sigName == "BatteryCellVoltageValue_187"){ this->pCanShm->BatteryCellVoltageValue_187=val;}
	else if(sigName == "BatteryCellVoltageValue_188"){ this->pCanShm->BatteryCellVoltageValue_188=val;}
	else if(sigName == "BatteryCellVoltageValue_189"){ this->pCanShm->BatteryCellVoltageValue_189=val;}
	else if(sigName == "BatteryCellVoltageValue_190"){ this->pCanShm->BatteryCellVoltageValue_190=val;}
	else if(sigName == "BatteryCellVoltageValue_191"){ this->pCanShm->BatteryCellVoltageValue_191=val;}
	else if(sigName == "BatteryCellVoltageValue_192"){ this->pCanShm->BatteryCellVoltageValue_192=val;}
	else if(sigName == "BMS_CellVoltage7_Valid"){ this->pCanShm->BMS_CellVoltage7_Valid=val;}
	else if(sigName == "BatteryCellVoltageValue_193"){ this->pCanShm->BatteryCellVoltageValue_193=val;}
	else if(sigName == "BatteryCellVoltageValue_194"){ this->pCanShm->BatteryCellVoltageValue_194=val;}
	else if(sigName == "BatteryCellVoltageValue_195"){ this->pCanShm->BatteryCellVoltageValue_195=val;}
	else if(sigName == "BatteryCellVoltageValue_196"){ this->pCanShm->BatteryCellVoltageValue_196=val;}
	else if(sigName == "BatteryCellVoltageValue_197"){ this->pCanShm->BatteryCellVoltageValue_197=val;}
	else if(sigName == "BatteryCellVoltageValue_198"){ this->pCanShm->BatteryCellVoltageValue_198=val;}
	else if(sigName == "BatteryCellVoltageValue_199"){ this->pCanShm->BatteryCellVoltageValue_199=val;}
	else if(sigName == "BatteryCellVoltageValue_200"){ this->pCanShm->BatteryCellVoltageValue_200=val;}
	else if(sigName == "BatteryCellVoltageValue_201"){ this->pCanShm->BatteryCellVoltageValue_201=val;}
	else if(sigName == "BatteryCellVoltageValue_202"){ this->pCanShm->BatteryCellVoltageValue_202=val;}
	else if(sigName == "BatteryCellVoltageValue_203"){ this->pCanShm->BatteryCellVoltageValue_203=val;}
	else if(sigName == "BatteryCellVoltageValue_204"){ this->pCanShm->BatteryCellVoltageValue_204=val;}
	else if(sigName == "BatteryCellVoltageValue_205"){ this->pCanShm->BatteryCellVoltageValue_205=val;}
	else if(sigName == "BatteryCellVoltageValue_206"){ this->pCanShm->BatteryCellVoltageValue_206=val;}
	else if(sigName == "BatteryCellVoltageValue_207"){ this->pCanShm->BatteryCellVoltageValue_207=val;}
	else if(sigName == "BatteryCellVoltageValue_208"){ this->pCanShm->BatteryCellVoltageValue_208=val;}
	else if(sigName == "BatteryCellVoltageValue_209"){ this->pCanShm->BatteryCellVoltageValue_209=val;}
	else if(sigName == "BatteryCellVoltageValue_210"){ this->pCanShm->BatteryCellVoltageValue_210=val;}
	else if(sigName == "BatteryCellVoltageValue_211"){ this->pCanShm->BatteryCellVoltageValue_211=val;}
	else if(sigName == "BatteryCellVoltageValue_212"){ this->pCanShm->BatteryCellVoltageValue_212=val;}
	else if(sigName == "BatteryCellVoltageValue_213"){ this->pCanShm->BatteryCellVoltageValue_213=val;}
	else if(sigName == "BatteryCellVoltageValue_214"){ this->pCanShm->BatteryCellVoltageValue_214=val;}
	else if(sigName == "BatteryCellVoltageValue_215"){ this->pCanShm->BatteryCellVoltageValue_215=val;}
	else if(sigName == "BatteryCellVoltageValue_216"){ this->pCanShm->BatteryCellVoltageValue_216=val;}
	else if(sigName == "BatteryCellVoltageValue_217"){ this->pCanShm->BatteryCellVoltageValue_217=val;}
	else if(sigName == "BatteryCellVoltageValue_218"){ this->pCanShm->BatteryCellVoltageValue_218=val;}
	else if(sigName == "BatteryCellVoltageValue_219"){ this->pCanShm->BatteryCellVoltageValue_219=val;}
	else if(sigName == "BatteryCellVoltageValue_220"){ this->pCanShm->BatteryCellVoltageValue_220=val;}
	else if(sigName == "BatteryCellVoltageValue_221"){ this->pCanShm->BatteryCellVoltageValue_221=val;}
	else if(sigName == "BatteryCellVoltageValue_222"){ this->pCanShm->BatteryCellVoltageValue_222=val;}
	else if(sigName == "BatteryCellVoltageValue_223"){ this->pCanShm->BatteryCellVoltageValue_223=val;}
	else if(sigName == "BatteryCellVoltageValue_224"){ this->pCanShm->BatteryCellVoltageValue_224=val;}
	else if(sigName == "BMS_CellVoltage8_Valid"){ this->pCanShm->BMS_CellVoltage8_Valid=val;}
	else if(sigName == "BatteryCellVoltageValue_225"){ this->pCanShm->BatteryCellVoltageValue_225=val;}
	else if(sigName == "BatteryCellVoltageValue_226"){ this->pCanShm->BatteryCellVoltageValue_226=val;}
	else if(sigName == "BatteryCellVoltageValue_227"){ this->pCanShm->BatteryCellVoltageValue_227=val;}
	else if(sigName == "BatteryCellVoltageValue_228"){ this->pCanShm->BatteryCellVoltageValue_228=val;}
	else if(sigName == "BatteryCellVoltageValue_229"){ this->pCanShm->BatteryCellVoltageValue_229=val;}
	else if(sigName == "BatteryCellVoltageValue_230"){ this->pCanShm->BatteryCellVoltageValue_230=val;}
	else if(sigName == "BatteryCellVoltageValue_231"){ this->pCanShm->BatteryCellVoltageValue_231=val;}
	else if(sigName == "BatteryCellVoltageValue_232"){ this->pCanShm->BatteryCellVoltageValue_232=val;}
	else if(sigName == "BatteryCellVoltageValue_233"){ this->pCanShm->BatteryCellVoltageValue_233=val;}
	else if(sigName == "BatteryCellVoltageValue_234"){ this->pCanShm->BatteryCellVoltageValue_234=val;}
	else if(sigName == "BatteryCellVoltageValue_235"){ this->pCanShm->BatteryCellVoltageValue_235=val;}
	else if(sigName == "BatteryCellVoltageValue_236"){ this->pCanShm->BatteryCellVoltageValue_236=val;}
	else if(sigName == "BatteryCellVoltageValue_237"){ this->pCanShm->BatteryCellVoltageValue_237=val;}
	else if(sigName == "BatteryCellVoltageValue_238"){ this->pCanShm->BatteryCellVoltageValue_238=val;}
	else if(sigName == "BatteryCellVoltageValue_239"){ this->pCanShm->BatteryCellVoltageValue_239=val;}
	else if(sigName == "BatteryCellVoltageValue_240"){ this->pCanShm->BatteryCellVoltageValue_240=val;}
	else if(sigName == "BatteryCellVoltageValue_241"){ this->pCanShm->BatteryCellVoltageValue_241=val;}
	else if(sigName == "BatteryCellVoltageValue_242"){ this->pCanShm->BatteryCellVoltageValue_242=val;}
	else if(sigName == "BatteryCellVoltageValue_243"){ this->pCanShm->BatteryCellVoltageValue_243=val;}
	else if(sigName == "BatteryCellVoltageValue_244"){ this->pCanShm->BatteryCellVoltageValue_244=val;}
	else if(sigName == "BatteryCellVoltageValue_245"){ this->pCanShm->BatteryCellVoltageValue_245=val;}
	else if(sigName == "BatteryCellVoltageValue_246"){ this->pCanShm->BatteryCellVoltageValue_246=val;}
	else if(sigName == "BatteryCellVoltageValue_247"){ this->pCanShm->BatteryCellVoltageValue_247=val;}
	else if(sigName == "BatteryCellVoltageValue_248"){ this->pCanShm->BatteryCellVoltageValue_248=val;}
	else if(sigName == "BatteryCellVoltageValue_249"){ this->pCanShm->BatteryCellVoltageValue_249=val;}
	else if(sigName == "BatteryCellVoltageValue_250"){ this->pCanShm->BatteryCellVoltageValue_250=val;}
	else if(sigName == "BatteryCellVoltageValue_251"){ this->pCanShm->BatteryCellVoltageValue_251=val;}
	else if(sigName == "BatteryCellVoltageValue_252"){ this->pCanShm->BatteryCellVoltageValue_252=val;}
	else if(sigName == "BatteryCellVoltageValue_253"){ this->pCanShm->BatteryCellVoltageValue_253=val;}
	else if(sigName == "BatteryCellVoltageValue_254"){ this->pCanShm->BatteryCellVoltageValue_254=val;}
	else if(sigName == "BatteryCellVoltageValue_255"){ this->pCanShm->BatteryCellVoltageValue_255=val;}
	else if(sigName == "BatteryCellVoltageValue_256"){ this->pCanShm->BatteryCellVoltageValue_256=val;}
	else if(sigName == "BMS_Charging_1_Valid"){ this->pCanShm->BMS_Charging_1_Valid=val;}
	else if(sigName == "BCL_VoltageNeed_BMS"){ this->pCanShm->BCL_VoltageNeed_BMS=val;}
	else if(sigName == "BCL_CurrentNeed_BMS"){ this->pCanShm->BCL_CurrentNeed_BMS=val;}
	else if(sigName == "BMS_ChargerMode"){ this->pCanShm->BMS_ChargerMode=val;}
	else if(sigName == "BSM_BatteryVoltageAbnormal"){ this->pCanShm->BSM_BatteryVoltageAbnormal=val;}
	else if(sigName == "BSM_SOCAbnormal"){ this->pCanShm->BSM_SOCAbnormal=val;}
	else if(sigName == "BSM_OverCurrentError"){ this->pCanShm->BSM_OverCurrentError=val;}
	else if(sigName == "BSM_OverTempError"){ this->pCanShm->BSM_OverTempError=val;}
	else if(sigName == "BSM_BatteryInsulationError"){ this->pCanShm->BSM_BatteryInsulationError=val;}
	else if(sigName == "BSM_ConnectSt"){ this->pCanShm->BSM_ConnectSt=val;}
	else if(sigName == "BMS_ChargePermission"){ this->pCanShm->BMS_ChargePermission=val;}
	else if(sigName == "CCS_OuputVoltage"){ this->pCanShm->CCS_OuputVoltage=val;}
	else if(sigName == "CCS_OuputCurrent"){ this->pCanShm->CCS_OuputCurrent=val;}
	else if(sigName == "CCS_ChargingTime"){ this->pCanShm->CCS_ChargingTime=val;}
	else if(sigName == "CCS_ChargePermission"){ this->pCanShm->CCS_ChargePermission=val;}
	else if(sigName == "BST_SuspendReason"){ this->pCanShm->BST_SuspendReason=val;}
	else if(sigName == "BST_SuspendReason_Fault"){ this->pCanShm->BST_SuspendReason_Fault=val;}
	else if(sigName == "BST_SuspendReason_Error"){ this->pCanShm->BST_SuspendReason_Error=val;}
	else if(sigName == "CST_SuspendReason"){ this->pCanShm->CST_SuspendReason=val;}
	else if(sigName == "CST_SuspendReason_Fault"){ this->pCanShm->CST_SuspendReason_Fault=val;}
	else if(sigName == "CST_SuspendReason_Error"){ this->pCanShm->CST_SuspendReason_Error=val;}
	else if(sigName == "BMS_Config_Valid"){ this->pCanShm->BMS_Config_Valid=val;}
	else if(sigName == "BCP_MaxVoltageAllow_SingleCell"){ this->pCanShm->BCP_MaxVoltageAllow_SingleCell=val;}
	else if(sigName == "BCP_MaxCurrentAllow"){ this->pCanShm->BCP_MaxCurrentAllow=val;}
	else if(sigName == "BCP_MaxTempAllow"){ this->pCanShm->BCP_MaxTempAllow=val;}
	else if(sigName == "BRO_BMSReady"){ this->pCanShm->BRO_BMSReady=val;}
	else if(sigName == "CRO_ChargeStationReady"){ this->pCanShm->CRO_ChargeStationReady=val;}
	else if(sigName == "CML_MaxOutputV_ChargeStation"){ this->pCanShm->CML_MaxOutputV_ChargeStation=val;}
	else if(sigName == "CML_MinOutputV_ChargeStation"){ this->pCanShm->CML_MinOutputV_ChargeStation=val;}
	else if(sigName == "CML_MaxOutputCur_ChargeStation"){ this->pCanShm->CML_MaxOutputCur_ChargeStation=val;}
	else if(sigName == "CML_MinOutputCur_ChargeStation"){ this->pCanShm->CML_MinOutputCur_ChargeStation=val;}
	else if(sigName == "CHM_ProtocolVersion"){ this->pCanShm->CHM_ProtocolVersion=val;}
	else if(sigName == "BHM_MaxChargeVoltage"){ this->pCanShm->BHM_MaxChargeVoltage=val;}
	else if(sigName == "CRM_ChargeStationNumber"){ this->pCanShm->CRM_ChargeStationNumber=val;}
	else if(sigName == "CRM_ChargeStationAreaCode"){ this->pCanShm->CRM_ChargeStationAreaCode=val;}
	else if(sigName == "CRM_identification"){ this->pCanShm->CRM_identification=val;}
	else if(sigName == "BMS_Diag_Valid"){ this->pCanShm->BMS_Diag_Valid=val;}
	else if(sigName == "Checksum_BMS_Diag"){ this->pCanShm->Checksum_BMS_Diag=val;}
	else if(sigName == "LiveCounter_BMS_Diag"){ this->pCanShm->LiveCounter_BMS_Diag=val;}
	else if(sigName == "F_TemLow"){ this->pCanShm->F_TemLow=val;}
	else if(sigName == "BMS_F_TherRunaway"){ this->pCanShm->BMS_F_TherRunaway=val;}
	else if(sigName == "F_CellVolLow"){ this->pCanShm->F_CellVolLow=val;}
	else if(sigName == "F_CellVolHigh"){ this->pCanShm->F_CellVolHigh=val;}
	else if(sigName == "F_SOCHigh"){ this->pCanShm->F_SOCHigh=val;}
	else if(sigName == "F_CMCChain"){ this->pCanShm->F_CMCChain=val;}
	else if(sigName == "F_SOCLowCritical"){ this->pCanShm->F_SOCLowCritical=val;}
	else if(sigName == "F_IVTSensor"){ this->pCanShm->F_IVTSensor=val;}
	else if(sigName == "F_DCChgCurHigh"){ this->pCanShm->F_DCChgCurHigh=val;}
	else if(sigName == "F_OverCharge"){ this->pCanShm->F_OverCharge=val;}
	else if(sigName == "F_SOHLow"){ this->pCanShm->F_SOHLow=val;}
	else if(sigName == "F_DischgCurHigh"){ this->pCanShm->F_DischgCurHigh=val;}
	else if(sigName == "F_ChgCurHigh"){ this->pCanShm->F_ChgCurHigh=val;}
	else if(sigName == "F_BalanceCircuit"){ this->pCanShm->F_BalanceCircuit=val;}
	else if(sigName == "F_CurSensor"){ this->pCanShm->F_CurSensor=val;}
	else if(sigName == "F_InletTempSensor"){ this->pCanShm->F_InletTempSensor=val;}
	else if(sigName == "F_OutletTempSensor"){ this->pCanShm->F_OutletTempSensor=val;}
	else if(sigName == "F_EEPRead"){ this->pCanShm->F_EEPRead=val;}
	else if(sigName == "F_LVBattVol"){ this->pCanShm->F_LVBattVol=val;}
	else if(sigName == "F_Airbag"){ this->pCanShm->F_Airbag=val;}
	else if(sigName == "F_CellVolSam"){ this->pCanShm->F_CellVolSam=val;}
	else if(sigName == "F_ModTempSam"){ this->pCanShm->F_ModTempSam=val;}
	else if(sigName == "F_ChgPow"){ this->pCanShm->F_ChgPow=val;}
	else if(sigName == "F_DischgPow"){ this->pCanShm->F_DischgPow=val;}
	else if(sigName == "F_ACDCCur"){ this->pCanShm->F_ACDCCur=val;}
	else if(sigName == "F_TherRunaway"){ this->pCanShm->F_TherRunaway=val;}
	else if(sigName == "F_CANFail"){ this->pCanShm->F_CANFail=val;}
	else if(sigName == "F_DCTimeout"){ this->pCanShm->F_DCTimeout=val;}
	else if(sigName == "F_HCUMsg"){ this->pCanShm->F_HCUMsg=val;}
	else if(sigName == "F_TemHigh"){ this->pCanShm->F_TemHigh=val;}
	else if(sigName == "F_HVBatSysVolLow"){ this->pCanShm->F_HVBatSysVolLow=val;}
	else if(sigName == "F_HVBatSysVolHigh"){ this->pCanShm->F_HVBatSysVolHigh=val;}
	else if(sigName == "F_CellDevHigh"){ this->pCanShm->F_CellDevHigh=val;}
	else if(sigName == "F_SOCJump"){ this->pCanShm->F_SOCJump=val;}
	else if(sigName == "F_SOCLow"){ this->pCanShm->F_SOCLow=val;}
	else if(sigName == "F_TempDevHigh"){ this->pCanShm->F_TempDevHigh=val;}
	else if(sigName == "BMS_Diag_Req_Valid"){ this->pCanShm->BMS_Diag_Req_Valid=val;}
	else if(sigName == "BMS_Phy_Req_Data"){ this->pCanShm->BMS_Phy_Req_Data=val;}
	else if(sigName == "BMS_Diag_Resp_Valid"){ this->pCanShm->BMS_Diag_Resp_Valid=val;}
	else if(sigName == "BMS_Phy_Resp_Data"){ this->pCanShm->BMS_Phy_Resp_Data=val;}
	else if(sigName == "BMS_Finish_Valid"){ this->pCanShm->BMS_Finish_Valid=val;}
	else if(sigName == "CSD_OutputPower_ChargeStation"){ this->pCanShm->CSD_OutputPower_ChargeStation=val;}
	else if(sigName == "BEM_00Timeout"){ this->pCanShm->BEM_00Timeout=val;}
	else if(sigName == "BEM_AATimeout"){ this->pCanShm->BEM_AATimeout=val;}
	else if(sigName == "BEM_CTSCMLTimeout"){ this->pCanShm->BEM_CTSCMLTimeout=val;}
	else if(sigName == "BEM_CROTimeout"){ this->pCanShm->BEM_CROTimeout=val;}
	else if(sigName == "BEM_CCSTimeout"){ this->pCanShm->BEM_CCSTimeout=val;}
	else if(sigName == "BEM_CSDTimeout"){ this->pCanShm->BEM_CSDTimeout=val;}
	else if(sigName == "CEM_BRMTimeout"){ this->pCanShm->CEM_BRMTimeout=val;}
	else if(sigName == "CEM_BCPTimeout"){ this->pCanShm->CEM_BCPTimeout=val;}
	else if(sigName == "CEM_BROTimeout"){ this->pCanShm->CEM_BROTimeout=val;}
	else if(sigName == "CEM_BCSTimeout"){ this->pCanShm->CEM_BCSTimeout=val;}
	else if(sigName == "CEM_BCLTimeout"){ this->pCanShm->CEM_BCLTimeout=val;}
	else if(sigName == "CEM_BSTTimeout"){ this->pCanShm->CEM_BSTTimeout=val;}
	else if(sigName == "CEM_BSDTimeout"){ this->pCanShm->CEM_BSDTimeout=val;}
	else if(sigName == "BEM_CSTTimeout"){ this->pCanShm->BEM_CSTTimeout=val;}
	else if(sigName == "CGW_1_Valid"){ this->pCanShm->CGW_1_Valid=val;}
	else if(sigName == "Checksum_CGW_1"){ this->pCanShm->Checksum_CGW_1=val;}
	else if(sigName == "LiveCounter_CGW_1"){ this->pCanShm->LiveCounter_CGW_1=val;}
	else if(sigName == "CGW_WindowHeatReq_Rear"){ this->pCanShm->CGW_WindowHeatReq_Rear=val;}
	else if(sigName == "CGW_CamFOV_HeatReq"){ this->pCanShm->CGW_CamFOV_HeatReq=val;}
	else if(sigName == "CGW_LowBeamCmd"){ this->pCanShm->CGW_LowBeamCmd=val;}
	else if(sigName == "CGW_KeyLocateReq"){ this->pCanShm->CGW_KeyLocateReq=val;}
	else if(sigName == "CGW_DayRunningLightCmd"){ this->pCanShm->CGW_DayRunningLightCmd=val;}
	else if(sigName == "CGW_LogoLightCmd"){ this->pCanShm->CGW_LogoLightCmd=val;}
	else if(sigName == "CGW_FogBeamCmd"){ this->pCanShm->CGW_FogBeamCmd=val;}
	else if(sigName == "CGW_LightLevelAdj"){ this->pCanShm->CGW_LightLevelAdj=val;}
	else if(sigName == "CGW_LuggageDoorCtrCmd"){ this->pCanShm->CGW_LuggageDoorCtrCmd=val;}
	else if(sigName == "CGW_WindowHeatReq_Front"){ this->pCanShm->CGW_WindowHeatReq_Front=val;}
	else if(sigName == "CGW_SteeringWheelHeatReq"){ this->pCanShm->CGW_SteeringWheelHeatReq=val;}
	else if(sigName == "CGW_AllDoorLockReq"){ this->pCanShm->CGW_AllDoorLockReq=val;}
	else if(sigName == "CGW_WiperSwitchCmd_Front"){ this->pCanShm->CGW_WiperSwitchCmd_Front=val;}
	else if(sigName == "CGW_WashSwitchCmd_Front"){ this->pCanShm->CGW_WashSwitchCmd_Front=val;}
	else if(sigName == "CGW_HornHonkEnaReq"){ this->pCanShm->CGW_HornHonkEnaReq=val;}
	else if(sigName == "CGW_RemoteFindCarCmd"){ this->pCanShm->CGW_RemoteFindCarCmd=val;}
	else if(sigName == "CGW_TurnLiLongOnOffReq"){ this->pCanShm->CGW_TurnLiLongOnOffReq=val;}
	else if(sigName == "CGW_TurningLightFrequency_Ctrl"){ this->pCanShm->CGW_TurningLightFrequency_Ctrl=val;}
	else if(sigName == "CGW_Req_FLWindow"){ this->pCanShm->CGW_Req_FLWindow=val;}
	else if(sigName == "CGW_Req_FRWindow"){ this->pCanShm->CGW_Req_FRWindow=val;}
	else if(sigName == "CGW_Req_RLWindow"){ this->pCanShm->CGW_Req_RLWindow=val;}
	else if(sigName == "CGW_Req_RRWindow"){ this->pCanShm->CGW_Req_RRWindow=val;}
	else if(sigName == "CGW_FLDoorLockReq"){ this->pCanShm->CGW_FLDoorLockReq=val;}
	else if(sigName == "CGW_FRDoorLockReq"){ this->pCanShm->CGW_FRDoorLockReq=val;}
	else if(sigName == "CGW_RLDoorLockReq"){ this->pCanShm->CGW_RLDoorLockReq=val;}
	else if(sigName == "CGW_RRDoorLockReq"){ this->pCanShm->CGW_RRDoorLockReq=val;}
	else if(sigName == "CGW_FLDoorLockElecReleaseReq"){ this->pCanShm->CGW_FLDoorLockElecReleaseReq=val;}
	else if(sigName == "CGW_FRDoorLockElecReleaseReq"){ this->pCanShm->CGW_FRDoorLockElecReleaseReq=val;}
	else if(sigName == "CGW_RLDoorLockElecReleaseReq"){ this->pCanShm->CGW_RLDoorLockElecReleaseReq=val;}
	else if(sigName == "CGW_RRDoorLockElecReleaseReq"){ this->pCanShm->CGW_RRDoorLockElecReleaseReq=val;}
	else if(sigName == "CGW_FrontPositionLightCmd"){ this->pCanShm->CGW_FrontPositionLightCmd=val;}
	else if(sigName == "CGW_RearPositionLightCmd"){ this->pCanShm->CGW_RearPositionLightCmd=val;}
	else if(sigName == "CGW_ChildSafeLockFunSet_L_Win"){ this->pCanShm->CGW_ChildSafeLockFunSet_L_Win=val;}
	else if(sigName == "CGW_ChildSafeLockFunSet_R_Win"){ this->pCanShm->CGW_ChildSafeLockFunSet_R_Win=val;}
	else if(sigName == "CGW_DoorswitchinsidelightSet"){ this->pCanShm->CGW_DoorswitchinsidelightSet=val;}
	else if(sigName == "CGW_HornSoundgReq"){ this->pCanShm->CGW_HornSoundgReq=val;}
	else if(sigName == "CGW_HighBeamCmd"){ this->pCanShm->CGW_HighBeamCmd=val;}
	else if(sigName == "CGW_HornHonkDutyCyc"){ this->pCanShm->CGW_HornHonkDutyCyc=val;}
	else if(sigName == "CGW_SeatHeatLevel_RL_Set"){ this->pCanShm->CGW_SeatHeatLevel_RL_Set=val;}
	else if(sigName == "CGW_SeatHeatLevel_RR_Set"){ this->pCanShm->CGW_SeatHeatLevel_RR_Set=val;}
	else if(sigName == "CGW_BackLightBrightnessCmd"){ this->pCanShm->CGW_BackLightBrightnessCmd=val;}
	else if(sigName == "RemoteMode"){ this->pCanShm->RemoteMode=val;}
	else if(sigName == "CGW_VehicleBackLightCmd"){ this->pCanShm->CGW_VehicleBackLightCmd=val;}
	else if(sigName == "CGW_SeatHeatLevel_Driver_Set"){ this->pCanShm->CGW_SeatHeatLevel_Driver_Set=val;}
	else if(sigName == "CGW_SeatHeatLevel_Passenger_Set"){ this->pCanShm->CGW_SeatHeatLevel_Passenger_Set=val;}
	else if(sigName == "CGW_SeatVentLevel_Driver_Set"){ this->pCanShm->CGW_SeatVentLevel_Driver_Set=val;}
	else if(sigName == "CGW_SeatVentLevel_Passenger_Set"){ this->pCanShm->CGW_SeatVentLevel_Passenger_Set=val;}
	else if(sigName == "CGW_PSCUSeatStopMoveReq"){ this->pCanShm->CGW_PSCUSeatStopMoveReq=val;}
	else if(sigName == "CGW_HornHonkCycle"){ this->pCanShm->CGW_HornHonkCycle=val;}
	else if(sigName == "CGW_DSeatReclineMotorReq"){ this->pCanShm->CGW_DSeatReclineMotorReq=val;}
	else if(sigName == "CGW_HornHonkTime"){ this->pCanShm->CGW_HornHonkTime=val;}
	else if(sigName == "CGW_DSeatCushionMotorReq"){ this->pCanShm->CGW_DSeatCushionMotorReq=val;}
	else if(sigName == "CGW_DSeatLengthMotorReq"){ this->pCanShm->CGW_DSeatLengthMotorReq=val;}
	else if(sigName == "CGW_DSeatHeightMotorReq"){ this->pCanShm->CGW_DSeatHeightMotorReq=val;}
	else if(sigName == "CGW_PSeatReclineMotorReq"){ this->pCanShm->CGW_PSeatReclineMotorReq=val;}
	else if(sigName == "CGW_PSeatLegrestMotorReq"){ this->pCanShm->CGW_PSeatLegrestMotorReq=val;}
	else if(sigName == "CGW_PSeatLengthMotorReq"){ this->pCanShm->CGW_PSeatLengthMotorReq=val;}
	else if(sigName == "CGW_PSeatHeightMotorReq"){ this->pCanShm->CGW_PSeatHeightMotorReq=val;}
	else if(sigName == "CGW_SeatVentLevel_RL_Set"){ this->pCanShm->CGW_SeatVentLevel_RL_Set=val;}
	else if(sigName == "CGW_SeatVentLevel_RR_Set"){ this->pCanShm->CGW_SeatVentLevel_RR_Set=val;}
	else if(sigName == "CGW_ChildSafeLockCmd_L_Door"){ this->pCanShm->CGW_ChildSafeLockCmd_L_Door=val;}
	else if(sigName == "CGW_ChildSafeLockCmd_R_Door"){ this->pCanShm->CGW_ChildSafeLockCmd_R_Door=val;}
	else if(sigName == "CGW_DSCUSeatStopMoveReq"){ this->pCanShm->CGW_DSCUSeatStopMoveReq=val;}
	else if(sigName == "CGW_DSCUPositionCmd"){ this->pCanShm->CGW_DSCUPositionCmd=val;}
	else if(sigName == "CGW_PSCUPositionCmd"){ this->pCanShm->CGW_PSCUPositionCmd=val;}
	else if(sigName == "CGW_TurningLightTime_Ctrl"){ this->pCanShm->CGW_TurningLightTime_Ctrl=val;}
	else if(sigName == "CGW_EffectivePlayReq"){ this->pCanShm->CGW_EffectivePlayReq=val;}
	else if(sigName == "CGW_EasyInOutFunSet_DSCU"){ this->pCanShm->CGW_EasyInOutFunSet_DSCU=val;}
	else if(sigName == "CGW_EasyInOutFunSet_PSCU"){ this->pCanShm->CGW_EasyInOutFunSet_PSCU=val;}
	else if(sigName == "CGW_PLGHeightReq"){ this->pCanShm->CGW_PLGHeightReq=val;}
	else if(sigName == "CGW_PLG_MemoryPositionASet"){ this->pCanShm->CGW_PLG_MemoryPositionASet=val;}
	else if(sigName == "CGW_LeaveCarLockFunSet"){ this->pCanShm->CGW_LeaveCarLockFunSet=val;}
	else if(sigName == "CGW_NearCarUnlockFunSet"){ this->pCanShm->CGW_NearCarUnlockFunSet=val;}
	else if(sigName == "CGW_2_Valid"){ this->pCanShm->CGW_2_Valid=val;}
	else if(sigName == "Checksum_CGW_2"){ this->pCanShm->Checksum_CGW_2=val;}
	else if(sigName == "LiveCounter_CGW_2"){ this->pCanShm->LiveCounter_CGW_2=val;}
	else if(sigName == "CGW_PositionLightSt"){ this->pCanShm->CGW_PositionLightSt=val;}
	else if(sigName == "CGW_OutsideLightFaultRemind"){ this->pCanShm->CGW_OutsideLightFaultRemind=val;}
	else if(sigName == "CGW_HighBeamIndicatorSt"){ this->pCanShm->CGW_HighBeamIndicatorSt=val;}
	else if(sigName == "CGW_HighBeamAutoSt"){ this->pCanShm->CGW_HighBeamAutoSt=val;}
	else if(sigName == "CGW_ExteriorLightInd"){ this->pCanShm->CGW_ExteriorLightInd=val;}
	else if(sigName == "CGW_CamFOV_HeatSt"){ this->pCanShm->CGW_CamFOV_HeatSt=val;}
	else if(sigName == "CGW_WiperRepairPositionInd"){ this->pCanShm->CGW_WiperRepairPositionInd=val;}
	else if(sigName == "CGW_RearMirrorFoldFunctionInd"){ this->pCanShm->CGW_RearMirrorFoldFunctionInd=val;}
	else if(sigName == "CGW_LamplanguageSt"){ this->pCanShm->CGW_LamplanguageSt=val;}
	else if(sigName == "CGW_OutsideRearMirrorHeatSt"){ this->pCanShm->CGW_OutsideRearMirrorHeatSt=val;}
	else if(sigName == "CGW_RLSFlautSt"){ this->pCanShm->CGW_RLSFlautSt=val;}
	else if(sigName == "CGW_CarLockWindowsCloseFunInd"){ this->pCanShm->CGW_CarLockWindowsCloseFunInd=val;}
	else if(sigName == "CGW_FogLight_RearFunctionInd"){ this->pCanShm->CGW_FogLight_RearFunctionInd=val;}
	else if(sigName == "CGW_LogoLightFunctionInd"){ this->pCanShm->CGW_LogoLightFunctionInd=val;}
	else if(sigName == "CGW_AllWin_AutoCloseResultFb"){ this->pCanShm->CGW_AllWin_AutoCloseResultFb=val;}
	else if(sigName == "CGW_WelcomelightFunctionInd"){ this->pCanShm->CGW_WelcomelightFunctionInd=val;}
	else if(sigName == "CGW_ACAutoSelfDryInd"){ this->pCanShm->CGW_ACAutoSelfDryInd=val;}
	else if(sigName == "CGW_MirrorFoldSt_FL"){ this->pCanShm->CGW_MirrorFoldSt_FL=val;}
	else if(sigName == "CGW_MirrorFoldSt_FR"){ this->pCanShm->CGW_MirrorFoldSt_FR=val;}
	else if(sigName == "CGW_MirrorFoldSt_ALL"){ this->pCanShm->CGW_MirrorFoldSt_ALL=val;}
	else if(sigName == "CGW_CenterLockSwitchCtrlResp"){ this->pCanShm->CGW_CenterLockSwitchCtrlResp=val;}
	else if(sigName == "CGW_SteeringWheelHeatSt"){ this->pCanShm->CGW_SteeringWheelHeatSt=val;}
	else if(sigName == "CurrentPosition_SSM_LIN"){ this->pCanShm->CurrentPosition_SSM_LIN=val;}
	else if(sigName == "Brightness_IR_Driver_LIN"){ this->pCanShm->Brightness_IR_Driver_LIN=val;}
	else if(sigName == "Brightness_IR_Passenger_LIN"){ this->pCanShm->Brightness_IR_Passenger_LIN=val;}
	else if(sigName == "Brightness_FW_LIN"){ this->pCanShm->Brightness_FW_LIN=val;}
	else if(sigName == "RainIntensity_LIN"){ this->pCanShm->RainIntensity_LIN=val;}
	else if(sigName == "CGW_LumbarSupportHardButAjTip_D"){ this->pCanShm->CGW_LumbarSupportHardButAjTip_D=val;}
	else if(sigName == "CGW_LumbarSupportHardButAjTip_P"){ this->pCanShm->CGW_LumbarSupportHardButAjTip_P=val;}
	else if(sigName == "SetSpeed_CGW_EWP1_LIN"){ this->pCanShm->SetSpeed_CGW_EWP1_LIN=val;}
	else if(sigName == "CGW_LeaveCarPosCtrlResult_D"){ this->pCanShm->CGW_LeaveCarPosCtrlResult_D=val;}
	else if(sigName == "CGW_LeaveCarPosCtrlResult_P"){ this->pCanShm->CGW_LeaveCarPosCtrlResult_P=val;}
	else if(sigName == "CGW_RearWindowHeatingStatus"){ this->pCanShm->CGW_RearWindowHeatingStatus=val;}
	else if(sigName == "CGW_FrontWindowHeatingStatus"){ this->pCanShm->CGW_FrontWindowHeatingStatus=val;}
	else if(sigName == "CGW_BackLightBrightnessInd"){ this->pCanShm->CGW_BackLightBrightnessInd=val;}
	else if(sigName == "Temperature_LIN"){ this->pCanShm->Temperature_LIN=val;}
	else if(sigName == "CGW_LeaveCarPosTrigConditionSt"){ this->pCanShm->CGW_LeaveCarPosTrigConditionSt=val;}
	else if(sigName == "CGW_MirrorIntPivotOutFunInd_L"){ this->pCanShm->CGW_MirrorIntPivotOutFunInd_L=val;}
	else if(sigName == "CGW_DriverPosTrigConditionSt"){ this->pCanShm->CGW_DriverPosTrigConditionSt=val;}
	else if(sigName == "CGW_DriverPosCtrlResult_D"){ this->pCanShm->CGW_DriverPosCtrlResult_D=val;}
	else if(sigName == "CGW_DriverPosCtrlResult_P"){ this->pCanShm->CGW_DriverPosCtrlResult_P=val;}
	else if(sigName == "CGW_MirrorIntPivotOutFunInd_R"){ this->pCanShm->CGW_MirrorIntPivotOutFunInd_R=val;}
	else if(sigName == "CGW_LockLightSiginalInd"){ this->pCanShm->CGW_LockLightSiginalInd=val;}
	else if(sigName == "CGW_UnLockLightSiginalInd"){ this->pCanShm->CGW_UnLockLightSiginalInd=val;}
	else if(sigName == "CGW_ChargeAVASInd"){ this->pCanShm->CGW_ChargeAVASInd=val;}
	else if(sigName == "MotionSt_SSM_LIN"){ this->pCanShm->MotionSt_SSM_LIN=val;}
	else if(sigName == "SensorMsgCounter_LIN"){ this->pCanShm->SensorMsgCounter_LIN=val;}
	else if(sigName == "LightSignalReady_LIN"){ this->pCanShm->LightSignalReady_LIN=val;}
	else if(sigName == "WiperSpeed_LIN"){ this->pCanShm->WiperSpeed_LIN=val;}
	else if(sigName == "Splash_LIN"){ this->pCanShm->Splash_LIN=val;}
	else if(sigName == "Light_On_LIN"){ this->pCanShm->Light_On_LIN=val;}
	else if(sigName == "Light_On_Invers_LIN"){ this->pCanShm->Light_On_Invers_LIN=val;}
	else if(sigName == "Twilight_On_LIN"){ this->pCanShm->Twilight_On_LIN=val;}
	else if(sigName == "Twilight_On_Invers_LIN"){ this->pCanShm->Twilight_On_Invers_LIN=val;}
	else if(sigName == "RS_Error_LIN"){ this->pCanShm->RS_Error_LIN=val;}
	else if(sigName == "LS_Error_LIN"){ this->pCanShm->LS_Error_LIN=val;}
	else if(sigName == "LIN_Error_LIN"){ this->pCanShm->LIN_Error_LIN=val;}
	else if(sigName == "Calibrationstatus_LIN"){ this->pCanShm->Calibrationstatus_LIN=val;}
	else if(sigName == "CGW_FLSeatComf_Resp"){ this->pCanShm->CGW_FLSeatComf_Resp=val;}
	else if(sigName == "CGW_FRSeatComf_Resp"){ this->pCanShm->CGW_FRSeatComf_Resp=val;}
	else if(sigName == "CGW_CarMode"){ this->pCanShm->CGW_CarMode=val;}
	else if(sigName == "Brightness_IR_Left_LIN"){ this->pCanShm->Brightness_IR_Left_LIN=val;}
	else if(sigName == "CGW_SeatHeatSt_Driver"){ this->pCanShm->CGW_SeatHeatSt_Driver=val;}
	else if(sigName == "CGW_SeatHeatSt_Passenger"){ this->pCanShm->CGW_SeatHeatSt_Passenger=val;}
	else if(sigName == "Status_SSM_LIN"){ this->pCanShm->Status_SSM_LIN=val;}
	else if(sigName == "CGW_SeatVentSt_Driver"){ this->pCanShm->CGW_SeatVentSt_Driver=val;}
	else if(sigName == "CGW_SeatVentSt_Passenger"){ this->pCanShm->CGW_SeatVentSt_Passenger=val;}
	else if(sigName == "ORM_R_PosMemoryCompleted_LIN"){ this->pCanShm->ORM_R_PosMemoryCompleted_LIN=val;}
	else if(sigName == "Brightness_IR_Right_LIN"){ this->pCanShm->Brightness_IR_Right_LIN=val;}
	else if(sigName == "CGW_D_L_HorizontalPos_Fb"){ this->pCanShm->CGW_D_L_HorizontalPos_Fb=val;}
	else if(sigName == "CGW_D_L_VerticalPos_Fb"){ this->pCanShm->CGW_D_L_VerticalPos_Fb=val;}
	else if(sigName == "CGW_D_R_HorizontalPos_Fb"){ this->pCanShm->CGW_D_R_HorizontalPos_Fb=val;}
	else if(sigName == "CGW_D_R_VerticalPos_Fb"){ this->pCanShm->CGW_D_R_VerticalPos_Fb=val;}
	else if(sigName == "CGW_P_L_HorizontalPos_Fb"){ this->pCanShm->CGW_P_L_HorizontalPos_Fb=val;}
	else if(sigName == "CGW_P_L_VerticalPos_Fb"){ this->pCanShm->CGW_P_L_VerticalPos_Fb=val;}
	else if(sigName == "CGW_P_R_HorizontalPos_Fb"){ this->pCanShm->CGW_P_R_HorizontalPos_Fb=val;}
	else if(sigName == "CGW_P_R_VerticalPos_Fb"){ this->pCanShm->CGW_P_R_VerticalPos_Fb=val;}
	else if(sigName == "CGW_D_BlowMode_Fb"){ this->pCanShm->CGW_D_BlowMode_Fb=val;}
	else if(sigName == "CGW_P_BlowMode_Fb"){ this->pCanShm->CGW_P_BlowMode_Fb=val;}
	else if(sigName == "CGW_D_L_OutletOpenCloseSt"){ this->pCanShm->CGW_D_L_OutletOpenCloseSt=val;}
	else if(sigName == "CGW_D_R_OutletOpenCloseSt"){ this->pCanShm->CGW_D_R_OutletOpenCloseSt=val;}
	else if(sigName == "CGW_P_L_OutletOpenCloseSt"){ this->pCanShm->CGW_P_L_OutletOpenCloseSt=val;}
	else if(sigName == "CGW_P_R_OutletOpenCloseSt"){ this->pCanShm->CGW_P_R_OutletOpenCloseSt=val;}
	else if(sigName == "ORM_R_PosWriteCompleted_LIN"){ this->pCanShm->ORM_R_PosWriteCompleted_LIN=val;}
	else if(sigName == "ORM_L_PosWriteCompleted_LIN"){ this->pCanShm->ORM_L_PosWriteCompleted_LIN=val;}
	else if(sigName == "ORM_L_PosMemoryCompleted_LIN"){ this->pCanShm->ORM_L_PosMemoryCompleted_LIN=val;}
	else if(sigName == "ORM_L_HorizontalPosData_LIN"){ this->pCanShm->ORM_L_HorizontalPosData_LIN=val;}
	else if(sigName == "ORM_L_VerticalPositionData_LIN"){ this->pCanShm->ORM_L_VerticalPositionData_LIN=val;}
	else if(sigName == "ORM_R_HorizontalPosData_LIN"){ this->pCanShm->ORM_R_HorizontalPosData_LIN=val;}
	else if(sigName == "ORM_R_VerticalPositionData_LIN"){ this->pCanShm->ORM_R_VerticalPositionData_LIN=val;}
	else if(sigName == "RespDATA1_ECV1_LIN"){ this->pCanShm->RespDATA1_ECV1_LIN=val;}
	else if(sigName == "RespDATA1_ECV2_LIN"){ this->pCanShm->RespDATA1_ECV2_LIN=val;}
	else if(sigName == "Humid_LIN"){ this->pCanShm->Humid_LIN=val;}
	else if(sigName == "DewPointTemperature_LIN"){ this->pCanShm->DewPointTemperature_LIN=val;}
	else if(sigName == "HOD_HandOffDetected_LIN"){ this->pCanShm->HOD_HandOffDetected_LIN=val;}
	else if(sigName == "HOD_HODSystemError_LIN"){ this->pCanShm->HOD_HODSystemError_LIN=val;}
	else if(sigName == "HOD_HODError_LIN"){ this->pCanShm->HOD_HODError_LIN=val;}
	else if(sigName == "HOD_CommunicationError_LIN"){ this->pCanShm->HOD_CommunicationError_LIN=val;}
	else if(sigName == "HOD_UnderVoltageError_LIN"){ this->pCanShm->HOD_UnderVoltageError_LIN=val;}
	else if(sigName == "HOD_OverVoltageError_LIN"){ this->pCanShm->HOD_OverVoltageError_LIN=val;}
	else if(sigName == "HOD_MessageContentError_LIN"){ this->pCanShm->HOD_MessageContentError_LIN=val;}
	else if(sigName == "HOD_HODError2_LIN"){ this->pCanShm->HOD_HODError2_LIN=val;}
	else if(sigName == "Brightness_UP_LIN"){ this->pCanShm->Brightness_UP_LIN=val;}
	else if(sigName == "SystemSt_SSM_LIN"){ this->pCanShm->SystemSt_SSM_LIN=val;}
	else if(sigName == "CGW_3_Valid"){ this->pCanShm->CGW_3_Valid=val;}
	else if(sigName == "Checksum_CGW_3"){ this->pCanShm->Checksum_CGW_3=val;}
	else if(sigName == "LiveCounter_CGW_3"){ this->pCanShm->LiveCounter_CGW_3=val;}
	else if(sigName == "CGW_RemoteStartFailureReason"){ this->pCanShm->CGW_RemoteStartFailureReason=val;}
	else if(sigName == "CGW_ExitRemoteModeReason"){ this->pCanShm->CGW_ExitRemoteModeReason=val;}
	else if(sigName == "CGW_RC_PetModeSet"){ this->pCanShm->CGW_RC_PetModeSet=val;}
	else if(sigName == "CGW_RCF_IGON"){ this->pCanShm->CGW_RCF_IGON=val;}
	else if(sigName == "CGW_RCF_IGOFF"){ this->pCanShm->CGW_RCF_IGOFF=val;}
	else if(sigName == "CGW_RS_ChargeLimitSet"){ this->pCanShm->CGW_RS_ChargeLimitSet=val;}
	else if(sigName == "CGW_RemoteIGOffFailureReason"){ this->pCanShm->CGW_RemoteIGOffFailureReason=val;}
	else if(sigName == "CGW_RC_AllDoorLockReq"){ this->pCanShm->CGW_RC_AllDoorLockReq=val;}
	else if(sigName == "CGW_RC_LuggageDoorLock"){ this->pCanShm->CGW_RC_LuggageDoorLock=val;}
	else if(sigName == "CGW_4_Valid"){ this->pCanShm->CGW_4_Valid=val;}
	else if(sigName == "CGW_VIN1"){ this->pCanShm->CGW_VIN1=val;}
	else if(sigName == "CGW_VIN2"){ this->pCanShm->CGW_VIN2=val;}
	else if(sigName == "CGW_VIN3"){ this->pCanShm->CGW_VIN3=val;}
	else if(sigName == "CGW_5_Valid"){ this->pCanShm->CGW_5_Valid=val;}
	else if(sigName == "Checksum_CGW_5"){ this->pCanShm->Checksum_CGW_5=val;}
	else if(sigName == "LiveCounter_CGW_5"){ this->pCanShm->LiveCounter_CGW_5=val;}
	else if(sigName == "CGW_Rhythmiclight_PWM1"){ this->pCanShm->CGW_Rhythmiclight_PWM1=val;}
	else if(sigName == "CGW_Rhythmiclight_PWM2"){ this->pCanShm->CGW_Rhythmiclight_PWM2=val;}
	else if(sigName == "CGW_Diag_Req_Valid"){ this->pCanShm->CGW_Diag_Req_Valid=val;}
	else if(sigName == "CGW_Phy_Req_Data"){ this->pCanShm->CGW_Phy_Req_Data=val;}
	else if(sigName == "CGW_Diag_Resp_Valid"){ this->pCanShm->CGW_Diag_Resp_Valid=val;}
	else if(sigName == "CGW_Phy_Resp_Data"){ this->pCanShm->CGW_Phy_Resp_Data=val;}
	else if(sigName == "Charger_1_Valid"){ this->pCanShm->Charger_1_Valid=val;}
	else if(sigName == "Checksum_Charger_1"){ this->pCanShm->Checksum_Charger_1=val;}
	else if(sigName == "LiveCounter_Charger_1"){ this->pCanShm->LiveCounter_Charger_1=val;}
	else if(sigName == "Charger_DCVOLTAGE"){ this->pCanShm->Charger_DCVOLTAGE=val;}
	else if(sigName == "Charger_Status"){ this->pCanShm->Charger_Status=val;}
	else if(sigName == "Charger_CPStatus"){ this->pCanShm->Charger_CPStatus=val;}
	else if(sigName == "Charger_DCCURRENT"){ this->pCanShm->Charger_DCCURRENT=val;}
	else if(sigName == "ACChargingPortLockStatus"){ this->pCanShm->ACChargingPortLockStatus=val;}
	else if(sigName == "Charger_ACSupply_Status"){ this->pCanShm->Charger_ACSupply_Status=val;}
	else if(sigName == "Charger_Temperature"){ this->pCanShm->Charger_Temperature=val;}
	else if(sigName == "Charger_MaxOutputDCPower"){ this->pCanShm->Charger_MaxOutputDCPower=val;}
	else if(sigName == "Charger_ACVoltage"){ this->pCanShm->Charger_ACVoltage=val;}
	else if(sigName == "Charger_ACCurrent"){ this->pCanShm->Charger_ACCurrent=val;}
	else if(sigName == "Charger_ACPhase"){ this->pCanShm->Charger_ACPhase=val;}
	else if(sigName == "Charger_ACpower"){ this->pCanShm->Charger_ACpower=val;}
	else if(sigName == "CP_PWMDuty"){ this->pCanShm->CP_PWMDuty=val;}
	else if(sigName == "CP_Frequence"){ this->pCanShm->CP_Frequence=val;}
	else if(sigName == "compressor_1_Valid"){ this->pCanShm->compressor_1_Valid=val;}
	else if(sigName == "SoftwareVersion"){ this->pCanShm->SoftwareVersion=val;}
	else if(sigName == "CompressorVoltage"){ this->pCanShm->CompressorVoltage=val;}
	else if(sigName == "CompressorCurrent"){ this->pCanShm->CompressorCurrent=val;}
	else if(sigName == "CompressorPower"){ this->pCanShm->CompressorPower=val;}
	else if(sigName == "CompressorTemp"){ this->pCanShm->CompressorTemp=val;}
	else if(sigName == "CurrentSensorFault"){ this->pCanShm->CurrentSensorFault=val;}
	else if(sigName == "MotorStartFault"){ this->pCanShm->MotorStartFault=val;}
	else if(sigName == "ShortCircuitFault"){ this->pCanShm->ShortCircuitFault=val;}
	else if(sigName == "OverVoltage"){ this->pCanShm->OverVoltage=val;}
	else if(sigName == "UnderVoltage"){ this->pCanShm->UnderVoltage=val;}
	else if(sigName == "InverterUnderTemp"){ this->pCanShm->InverterUnderTemp=val;}
	else if(sigName == "InverterOverTemp"){ this->pCanShm->InverterOverTemp=val;}
	else if(sigName == "CANCommunicationError"){ this->pCanShm->CANCommunicationError=val;}
	else if(sigName == "MotorCurrentOverCurrent"){ this->pCanShm->MotorCurrentOverCurrent=val;}
	else if(sigName == "CompressorInitialize"){ this->pCanShm->CompressorInitialize=val;}
	else if(sigName == "CompressorStandby"){ this->pCanShm->CompressorStandby=val;}
	else if(sigName == "CompressorOperation"){ this->pCanShm->CompressorOperation=val;}
	else if(sigName == "CompressorWaitFault"){ this->pCanShm->CompressorWaitFault=val;}
	else if(sigName == "CompressorSleepFault"){ this->pCanShm->CompressorSleepFault=val;}
	else if(sigName == "CompressorFault"){ this->pCanShm->CompressorFault=val;}
	else if(sigName == "CompressorSpeed"){ this->pCanShm->CompressorSpeed=val;}
	else if(sigName == "Compressor_Diag_Req_Valid"){ this->pCanShm->Compressor_Diag_Req_Valid=val;}
	else if(sigName == "Compressor_Phy_Req_Data"){ this->pCanShm->Compressor_Phy_Req_Data=val;}
	else if(sigName == "Compressor_Diag_Resp_Valid"){ this->pCanShm->Compressor_Diag_Resp_Valid=val;}
	else if(sigName == "Compressor_Phy_Resp_Data"){ this->pCanShm->Compressor_Phy_Resp_Data=val;}
	else if(sigName == "CSC_1_Valid"){ this->pCanShm->CSC_1_Valid=val;}
	else if(sigName == "CruiseMainSwitch"){ this->pCanShm->CruiseMainSwitch=val;}
	else if(sigName == "CruiseCancelSwitch"){ this->pCanShm->CruiseCancelSwitch=val;}
	else if(sigName == "SetOrDecreaseSpeedSwitch"){ this->pCanShm->SetOrDecreaseSpeedSwitch=val;}
	else if(sigName == "ResumeOIncreaseSpeedSwitch"){ this->pCanShm->ResumeOIncreaseSpeedSwitch=val;}
	else if(sigName == "IncreaseDistanceSwitch"){ this->pCanShm->IncreaseDistanceSwitch=val;}
	else if(sigName == "DecreaseDistanceSwitch"){ this->pCanShm->DecreaseDistanceSwitch=val;}
	else if(sigName == "CruiseSwitchErrorSt"){ this->pCanShm->CruiseSwitchErrorSt=val;}
	else if(sigName == "DCDC_1_Valid"){ this->pCanShm->DCDC_1_Valid=val;}
	else if(sigName == "Checksum_DCDC_1"){ this->pCanShm->Checksum_DCDC_1=val;}
	else if(sigName == "LiveCounter_DCDC_1"){ this->pCanShm->LiveCounter_DCDC_1=val;}
	else if(sigName == "DCDC_OutputCurrent"){ this->pCanShm->DCDC_OutputCurrent=val;}
	else if(sigName == "DCDC_Status"){ this->pCanShm->DCDC_Status=val;}
	else if(sigName == "DCDC_OverCurrentError"){ this->pCanShm->DCDC_OverCurrentError=val;}
	else if(sigName == "DCDC_LowVoltageError"){ this->pCanShm->DCDC_LowVoltageError=val;}
	else if(sigName == "DCDC_OutputVoltage"){ this->pCanShm->DCDC_OutputVoltage=val;}
	else if(sigName == "DCDC_InputCurrent"){ this->pCanShm->DCDC_InputCurrent=val;}
	else if(sigName == "DCDC_Temperature"){ this->pCanShm->DCDC_Temperature=val;}
	else if(sigName == "DCDC_InputVoltage"){ this->pCanShm->DCDC_InputVoltage=val;}
	else if(sigName == "DCDC_DTC"){ this->pCanShm->DCDC_DTC=val;}
	else if(sigName == "Charger_DTC"){ this->pCanShm->Charger_DTC=val;}
	else if(sigName == "DCDC_Diag_Req_Valid"){ this->pCanShm->DCDC_Diag_Req_Valid=val;}
	else if(sigName == "DCDC_Phy_Req_Data"){ this->pCanShm->DCDC_Phy_Req_Data=val;}
	else if(sigName == "DCDC_Diag_Resp_Valid"){ this->pCanShm->DCDC_Diag_Resp_Valid=val;}
	else if(sigName == "DCDC_Phy_Resp_Data"){ this->pCanShm->DCDC_Phy_Resp_Data=val;}
	else if(sigName == "DDCU_1_Valid"){ this->pCanShm->DDCU_1_Valid=val;}
	else if(sigName == "CurrentPosition_FLWin"){ this->pCanShm->CurrentPosition_FLWin=val;}
	else if(sigName == "DoorSt_Driver"){ this->pCanShm->DoorSt_Driver=val;}
	else if(sigName == "DoorLockSt_FL"){ this->pCanShm->DoorLockSt_FL=val;}
	else if(sigName == "DoorLockSt_RL"){ this->pCanShm->DoorLockSt_RL=val;}
	else if(sigName == "CurrentPosition_RLWin"){ this->pCanShm->CurrentPosition_RLWin=val;}
	else if(sigName == "DoorSt_RL"){ this->pCanShm->DoorSt_RL=val;}
	else if(sigName == "DoorWindowWorkingSt_RL"){ this->pCanShm->DoorWindowWorkingSt_RL=val;}
	else if(sigName == "ElectricSuctionDoorFunInd_FL"){ this->pCanShm->ElectricSuctionDoorFunInd_FL=val;}
	else if(sigName == "ElectricSuctionDoorFunInd_RL"){ this->pCanShm->ElectricSuctionDoorFunInd_RL=val;}
	else if(sigName == "DoorWindowWorkingSt_FL"){ this->pCanShm->DoorWindowWorkingSt_FL=val;}
	else if(sigName == "ElectricSuctionDoorLockFaultSt_FL"){ this->pCanShm->ElectricSuctionDoorLockFaultSt_FL=val;}
	else if(sigName == "ElectricSuctionDoorLockFaultSt_RL"){ this->pCanShm->ElectricSuctionDoorLockFaultSt_RL=val;}
	else if(sigName == "DoorLockFaultSt_FL"){ this->pCanShm->DoorLockFaultSt_FL=val;}
	else if(sigName == "DoorLockFaultSt_RL"){ this->pCanShm->DoorLockFaultSt_RL=val;}
	else if(sigName == "WindowProtectedSt_FL"){ this->pCanShm->WindowProtectedSt_FL=val;}
	else if(sigName == "WindowProtectedSt_RL"){ this->pCanShm->WindowProtectedSt_RL=val;}
	else if(sigName == "Diag_Fun_Req_Valid"){ this->pCanShm->Diag_Fun_Req_Valid=val;}
	else if(sigName == "Diag_Fun_Req_Data"){ this->pCanShm->Diag_Fun_Req_Data=val;}
	else if(sigName == "DMS_1_Valid"){ this->pCanShm->DMS_1_Valid=val;}
	else if(sigName == "Checksum_DMS_1"){ this->pCanShm->Checksum_DMS_1=val;}
	else if(sigName == "LiveCounter_DMS_1"){ this->pCanShm->LiveCounter_DMS_1=val;}
	else if(sigName == "DMS_TCUModeChangeCmd"){ this->pCanShm->DMS_TCUModeChangeCmd=val;}
	else if(sigName == "DMS_EMSModeChangeCmd"){ this->pCanShm->DMS_EMSModeChangeCmd=val;}
	else if(sigName == "ShowCarmode"){ this->pCanShm->ShowCarmode=val;}
	else if(sigName == "DMS_ESCModeChangeCmd"){ this->pCanShm->DMS_ESCModeChangeCmd=val;}
	else if(sigName == "DMS_EPSModeChangeCmd"){ this->pCanShm->DMS_EPSModeChangeCmd=val;}
	else if(sigName == "DMS_EPBSwitchCmd"){ this->pCanShm->DMS_EPBSwitchCmd=val;}
	else if(sigName == "BrakePedalModeCmd"){ this->pCanShm->BrakePedalModeCmd=val;}
	else if(sigName == "DMS_TrailerModeReq"){ this->pCanShm->DMS_TrailerModeReq=val;}
	else if(sigName == "DMS_VehicleModeInfo"){ this->pCanShm->DMS_VehicleModeInfo=val;}
	else if(sigName == "DMS_VCUModeChangeCmd"){ this->pCanShm->DMS_VCUModeChangeCmd=val;}
	else if(sigName == "DMS_ErrorStatus"){ this->pCanShm->DMS_ErrorStatus=val;}
	else if(sigName == "DMSndividualMode_EMSTCUESP"){ this->pCanShm->DMSndividualMode_EMSTCUESP=val;}
	else if(sigName == "DMS_ModeChangeInProcess"){ this->pCanShm->DMS_ModeChangeInProcess=val;}
	else if(sigName == "DMS_MainMode"){ this->pCanShm->DMS_MainMode=val;}
	else if(sigName == "DMS_TargetVehicleMode"){ this->pCanShm->DMS_TargetVehicleMode=val;}
	else if(sigName == "DMS_TipInfo"){ this->pCanShm->DMS_TipInfo=val;}
	else if(sigName == "DMSndividualMode_EPS"){ this->pCanShm->DMSndividualMode_EPS=val;}
	else if(sigName == "DMS_HCUIndividualMode_Accel"){ this->pCanShm->DMS_HCUIndividualMode_Accel=val;}
	else if(sigName == "DMS_HCUIndividualMode_SlipEnerRec"){ this->pCanShm->DMS_HCUIndividualMode_SlipEnerRec=val;}
	else if(sigName == "DMS_HCUIndividualModeChangeCmd_Accel"){ this->pCanShm->DMS_HCUIndividualModeChangeCmd_Accel=val;}
	else if(sigName == "DMS_HCUIndividualModeChangeCmd_SlipEnerRec"){ this->pCanShm->DMS_HCUIndividualModeChangeCmd_SlipEnerRec=val;}
	else if(sigName == "CarFuncMode_NOIGOFF"){ this->pCanShm->CarFuncMode_NOIGOFF=val;}
	else if(sigName == "PetMode"){ this->pCanShm->PetMode=val;}
	else if(sigName == "CampingMode"){ this->pCanShm->CampingMode=val;}
	else if(sigName == "WashCarMode"){ this->pCanShm->WashCarMode=val;}
	else if(sigName == "ShortRestMode"){ this->pCanShm->ShortRestMode=val;}
	else if(sigName == "IntelligentSceneMode"){ this->pCanShm->IntelligentSceneMode=val;}
	else if(sigName == "ExtremeEnergySavingMode"){ this->pCanShm->ExtremeEnergySavingMode=val;}
	else if(sigName == "DP_1_Valid"){ this->pCanShm->DP_1_Valid=val;}
	else if(sigName == "EngineISSSwitch"){ this->pCanShm->EngineISSSwitch=val;}
	else if(sigName == "DP_LDWLDPSwitch"){ this->pCanShm->DP_LDWLDPSwitch=val;}
	else if(sigName == "DSCU_1_Valid"){ this->pCanShm->DSCU_1_Valid=val;}
	else if(sigName == "CurrentPosition_DriverSeat_LengthMotor"){ this->pCanShm->CurrentPosition_DriverSeat_LengthMotor=val;}
	else if(sigName == "CurrentPosition_DriverSeat_HeightMotor"){ this->pCanShm->CurrentPosition_DriverSeat_HeightMotor=val;}
	else if(sigName == "CurrentPosition_DriverSeat_ReclineMotor"){ this->pCanShm->CurrentPosition_DriverSeat_ReclineMotor=val;}
	else if(sigName == "CurrentPosition_DriverSeat_CushionMotor"){ this->pCanShm->CurrentPosition_DriverSeat_CushionMotor=val;}
	else if(sigName == "OneClickComfortEnjoy_Hard_D"){ this->pCanShm->OneClickComfortEnjoy_Hard_D=val;}
	else if(sigName == "EasyInOutFunInd_DSCU"){ this->pCanShm->EasyInOutFunInd_DSCU=val;}
	else if(sigName == "ErrorWarning_DSCU"){ this->pCanShm->ErrorWarning_DSCU=val;}
	else if(sigName == "DSCUMemorizePosInd"){ this->pCanShm->DSCUMemorizePosInd=val;}
	else if(sigName == "DSCUPositionSt"){ this->pCanShm->DSCUPositionSt=val;}
	else if(sigName == "LeaveCarPosTrigConditionSt"){ this->pCanShm->LeaveCarPosTrigConditionSt=val;}
	else if(sigName == "DriverPosTrigConditionSt"){ this->pCanShm->DriverPosTrigConditionSt=val;}
	else if(sigName == "DSCUPosUpdateSt"){ this->pCanShm->DSCUPosUpdateSt=val;}
	else if(sigName == "DSCUMovementSt"){ this->pCanShm->DSCUMovementSt=val;}
	else if(sigName == "DSCUEasyInOutPopWin"){ this->pCanShm->DSCUEasyInOutPopWin=val;}
	else if(sigName == "DSCUPosSelectedSt"){ this->pCanShm->DSCUPosSelectedSt=val;}
	else if(sigName == "DSCU_Diag_Req_Valid"){ this->pCanShm->DSCU_Diag_Req_Valid=val;}
	else if(sigName == "DSCU_Phy_Req_Data"){ this->pCanShm->DSCU_Phy_Req_Data=val;}
	else if(sigName == "DSCU_Diag_Resp_Valid"){ this->pCanShm->DSCU_Diag_Resp_Valid=val;}
	else if(sigName == "DSCU_Phy_Resp_Data"){ this->pCanShm->DSCU_Phy_Resp_Data=val;}
	else if(sigName == "EEM_2_Valid"){ this->pCanShm->EEM_2_Valid=val;}
	else if(sigName == "Checksum_EEM_2"){ this->pCanShm->Checksum_EEM_2=val;}
	else if(sigName == "LiveCounter_EEM_2"){ this->pCanShm->LiveCounter_EEM_2=val;}
	else if(sigName == "EEM_DCDCLVOutputVoltageRequest"){ this->pCanShm->EEM_DCDCLVOutputVoltageRequest=val;}
	else if(sigName == "EEM_DCDCLVOutputRequest"){ this->pCanShm->EEM_DCDCLVOutputRequest=val;}
	else if(sigName == "EEM_DCDCStatus"){ this->pCanShm->EEM_DCDCStatus=val;}
	else if(sigName == "EEM_DCDCModeControl"){ this->pCanShm->EEM_DCDCModeControl=val;}
	else if(sigName == "EEM_DCDCLVOutputCurrentLimit"){ this->pCanShm->EEM_DCDCLVOutputCurrentLimit=val;}
	else if(sigName == "EGSM_1_Valid"){ this->pCanShm->EGSM_1_Valid=val;}
	else if(sigName == "Checksum_EGSM_1"){ this->pCanShm->Checksum_EGSM_1=val;}
	else if(sigName == "LiveCounter_EGSM_1"){ this->pCanShm->LiveCounter_EGSM_1=val;}
	else if(sigName == "EGSM_ParkButton"){ this->pCanShm->EGSM_ParkButton=val;}
	else if(sigName == "EGSM_ParkButtonErrorSt"){ this->pCanShm->EGSM_ParkButtonErrorSt=val;}
	else if(sigName == "EGSM_LeverPositionSwErrorSt"){ this->pCanShm->EGSM_LeverPositionSwErrorSt=val;}
	else if(sigName == "EGSM_LeverPosition"){ this->pCanShm->EGSM_LeverPosition=val;}
	else if(sigName == "EGSM_ErrorStatus"){ this->pCanShm->EGSM_ErrorStatus=val;}
	else if(sigName == "EMS_1_Valid"){ this->pCanShm->EMS_1_Valid=val;}
	else if(sigName == "Checksum_EMS_1"){ this->pCanShm->Checksum_EMS_1=val;}
	else if(sigName == "LiveCounter_EMS_1"){ this->pCanShm->LiveCounter_EMS_1=val;}
	else if(sigName == "ActualNetTorq"){ this->pCanShm->ActualNetTorq=val;}
	else if(sigName == "MaximumTorq"){ this->pCanShm->MaximumTorq=val;}
	else if(sigName == "MinimumTorq"){ this->pCanShm->MinimumTorq=val;}
	else if(sigName == "TorqLosses"){ this->pCanShm->TorqLosses=val;}
	else if(sigName == "EngineSpeed"){ this->pCanShm->EngineSpeed=val;}
	else if(sigName == "TargetIdleSpeed"){ this->pCanShm->TargetIdleSpeed=val;}
	else if(sigName == "EngineSt"){ this->pCanShm->EngineSt=val;}
	else if(sigName == "FuelCutoffSt"){ this->pCanShm->FuelCutoffSt=val;}
	else if(sigName == "EMS_2_Valid"){ this->pCanShm->EMS_2_Valid=val;}
	else if(sigName == "Checksum_EMS_2"){ this->pCanShm->Checksum_EMS_2=val;}
	else if(sigName == "LiveCounter_EMS_2"){ this->pCanShm->LiveCounter_EMS_2=val;}
	else if(sigName == "FuelConsumptionInst"){ this->pCanShm->FuelConsumptionInst=val;}
	else if(sigName == "SVSInfo"){ this->pCanShm->SVSInfo=val;}
	else if(sigName == "MILInfo"){ this->pCanShm->MILInfo=val;}
	else if(sigName == "EngineOilPressureWarning"){ this->pCanShm->EngineOilPressureWarning=val;}
	else if(sigName == "RelativeAirCharge"){ this->pCanShm->RelativeAirCharge=val;}
	else if(sigName == "EngineTemp"){ this->pCanShm->EngineTemp=val;}
	else if(sigName == "DrivingCycle"){ this->pCanShm->DrivingCycle=val;}
	else if(sigName == "WarmUpCycle"){ this->pCanShm->WarmUpCycle=val;}
	else if(sigName == "PFCCFlag"){ this->pCanShm->PFCCFlag=val;}
	else if(sigName == "HighpressureTankPortUnlockPermission"){ this->pCanShm->HighpressureTankPortUnlockPermission=val;}
	else if(sigName == "EMS_Diag_Req_Valid"){ this->pCanShm->EMS_Diag_Req_Valid=val;}
	else if(sigName == "EMS_Phy_Req_Data"){ this->pCanShm->EMS_Phy_Req_Data=val;}
	else if(sigName == "EMS_Diag_Resp_Valid"){ this->pCanShm->EMS_Diag_Resp_Valid=val;}
	else if(sigName == "EMS_Phy_Resp_Data"){ this->pCanShm->EMS_Phy_Resp_Data=val;}
	else if(sigName == "EPB_1_Valid"){ this->pCanShm->EPB_1_Valid=val;}
	else if(sigName == "Checksum_EPB_1"){ this->pCanShm->Checksum_EPB_1=val;}
	else if(sigName == "LiveCounter_EPB_1"){ this->pCanShm->LiveCounter_EPB_1=val;}
	else if(sigName == "EPB_Switch"){ this->pCanShm->EPB_Switch=val;}
	else if(sigName == "RWU_Active"){ this->pCanShm->RWU_Active=val;}
	else if(sigName == "SRU_Active"){ this->pCanShm->SRU_Active=val;}
	else if(sigName == "LampCmd_EPB_1"){ this->pCanShm->LampCmd_EPB_1=val;}
	else if(sigName == "ErrorSt_EPB_1"){ this->pCanShm->ErrorSt_EPB_1=val;}
	else if(sigName == "EPBDecelerationRequest"){ this->pCanShm->EPBDecelerationRequest=val;}
	else if(sigName == "StatusEPBDecelerationRequest"){ this->pCanShm->StatusEPBDecelerationRequest=val;}
	else if(sigName == "BrakeLightCtrlCmd_EPB_1"){ this->pCanShm->BrakeLightCtrlCmd_EPB_1=val;}
	else if(sigName == "WorkingSt_EPB_1"){ this->pCanShm->WorkingSt_EPB_1=val;}
	else if(sigName == "EPB_TipInformation"){ this->pCanShm->EPB_TipInformation=val;}
	else if(sigName == "AutoLockFunctionSt_EPB_1"){ this->pCanShm->AutoLockFunctionSt_EPB_1=val;}
	else if(sigName == "EPS_1_Valid"){ this->pCanShm->EPS_1_Valid=val;}
	else if(sigName == "Checksum_EPS_1"){ this->pCanShm->Checksum_EPS_1=val;}
	else if(sigName == "LiveCounter_EPS_1"){ this->pCanShm->LiveCounter_EPS_1=val;}
	else if(sigName == "ActAssistTorque_LateralCtrl"){ this->pCanShm->ActAssistTorque_LateralCtrl=val;}
	else if(sigName == "ActAssistTorqueSign_LateralCtrl"){ this->pCanShm->ActAssistTorqueSign_LateralCtrl=val;}
	else if(sigName == "EPS_ModeChangeEnable"){ this->pCanShm->EPS_ModeChangeEnable=val;}
	else if(sigName == "EPS_WorkingMode"){ this->pCanShm->EPS_WorkingMode=val;}
	else if(sigName == "MaxAllowTorque_LateralCtrl"){ this->pCanShm->MaxAllowTorque_LateralCtrl=val;}
	else if(sigName == "MaxAllowTorqueSign_LateralCtrl"){ this->pCanShm->MaxAllowTorqueSign_LateralCtrl=val;}
	else if(sigName == "MinAllowTorque_LateralCtrl"){ this->pCanShm->MinAllowTorque_LateralCtrl=val;}
	else if(sigName == "MinAllowTorqueSign_LateralCtrl"){ this->pCanShm->MinAllowTorqueSign_LateralCtrl=val;}
	else if(sigName == "SteeringWheelAngle"){ this->pCanShm->SteeringWheelAngle=val;}
	else if(sigName == "SteeringWheelAngleSign"){ this->pCanShm->SteeringWheelAngleSign=val;}
	else if(sigName == "SteeringWheelSpeed"){ this->pCanShm->SteeringWheelSpeed=val;}
	else if(sigName == "SteeringWheelSpeedSign"){ this->pCanShm->SteeringWheelSpeedSign=val;}
	else if(sigName == "SAS_St"){ this->pCanShm->SAS_St=val;}
	else if(sigName == "EPS_2_Valid"){ this->pCanShm->EPS_2_Valid=val;}
	else if(sigName == "Checksum_EPS_2"){ this->pCanShm->Checksum_EPS_2=val;}
	else if(sigName == "LiveCounter_EPS_2"){ this->pCanShm->LiveCounter_EPS_2=val;}
	else if(sigName == "HandSteeringTorque"){ this->pCanShm->HandSteeringTorque=val;}
	else if(sigName == "HandSteeringTorqueSign"){ this->pCanShm->HandSteeringTorqueSign=val;}
	else if(sigName == "ErrorStatus_EPS"){ this->pCanShm->ErrorStatus_EPS=val;}
	else if(sigName == "EPS_SteeringCtrlStatus"){ this->pCanShm->EPS_SteeringCtrlStatus=val;}
	else if(sigName == "EPS_APAAbortFeedback"){ this->pCanShm->EPS_APAAbortFeedback=val;}
	else if(sigName == "EPS_APARequestFeedback"){ this->pCanShm->EPS_APARequestFeedback=val;}
	else if(sigName == "EPS_APAStatus"){ this->pCanShm->EPS_APAStatus=val;}
	else if(sigName == "EPS_Diag_Req_Valid"){ this->pCanShm->EPS_Diag_Req_Valid=val;}
	else if(sigName == "EPS_Phy_Req_Data"){ this->pCanShm->EPS_Phy_Req_Data=val;}
	else if(sigName == "EPS_Diag_Resp_Valid"){ this->pCanShm->EPS_Diag_Resp_Valid=val;}
	else if(sigName == "EPS_Phy_Resp_Data"){ this->pCanShm->EPS_Phy_Resp_Data=val;}
	else if(sigName == "ESP_1_Valid"){ this->pCanShm->ESP_1_Valid=val;}
	else if(sigName == "Checksum_ESP_1"){ this->pCanShm->Checksum_ESP_1=val;}
	else if(sigName == "LiveCounter_ESP_1"){ this->pCanShm->LiveCounter_ESP_1=val;}
	else if(sigName == "WheelSpeed_FL"){ this->pCanShm->WheelSpeed_FL=val;}
	else if(sigName == "WheelSpeed_FR"){ this->pCanShm->WheelSpeed_FR=val;}
	else if(sigName == "WheelSpeed_RL"){ this->pCanShm->WheelSpeed_RL=val;}
	else if(sigName == "WheelSpeed_RR"){ this->pCanShm->WheelSpeed_RR=val;}
	else if(sigName == "VehicleSpeed"){ this->pCanShm->VehicleSpeed=val;}
	else if(sigName == "DrivingDirection"){ this->pCanShm->DrivingDirection=val;}
	else if(sigName == "DrivingDirectionSt"){ this->pCanShm->DrivingDirectionSt=val;}
	else if(sigName == "WheelCyBrakeForce"){ this->pCanShm->WheelCyBrakeForce=val;}
	else if(sigName == "TorqueReductionFast_TCS"){ this->pCanShm->TorqueReductionFast_TCS=val;}
	else if(sigName == "TorqueIncrease_MSR"){ this->pCanShm->TorqueIncrease_MSR=val;}
	else if(sigName == "TorqReductionFastSt_TCS"){ this->pCanShm->TorqReductionFastSt_TCS=val;}
	else if(sigName == "TorqueIncreaseSt_MSR"){ this->pCanShm->TorqueIncreaseSt_MSR=val;}
	else if(sigName == "RegenerationTorqueRequest"){ this->pCanShm->RegenerationTorqueRequest=val;}
	else if(sigName == "ESC_RegenerationTorqueReq_Q"){ this->pCanShm->ESC_RegenerationTorqueReq_Q=val;}
	else if(sigName == "IBC_SimulatorPressure"){ this->pCanShm->IBC_SimulatorPressure=val;}
	else if(sigName == "IBC_SimulatorPressureSt"){ this->pCanShm->IBC_SimulatorPressureSt=val;}
	else if(sigName == "IBC_SystemStatus"){ this->pCanShm->IBC_SystemStatus=val;}
	else if(sigName == "IBC_PlungerPressureSt"){ this->pCanShm->IBC_PlungerPressureSt=val;}
	else if(sigName == "IBC_PlungerPressure"){ this->pCanShm->IBC_PlungerPressure=val;}
	else if(sigName == "IBC_InputRodStroke"){ this->pCanShm->IBC_InputRodStroke=val;}
	else if(sigName == "IBC_InputRodStrokeSt"){ this->pCanShm->IBC_InputRodStrokeSt=val;}
	else if(sigName == "BrakeFluidWarning"){ this->pCanShm->BrakeFluidWarning=val;}
	else if(sigName == "FWAWarning"){ this->pCanShm->FWAWarning=val;}
	else if(sigName == "TwoFootBrakeSt"){ this->pCanShm->TwoFootBrakeSt=val;}
	else if(sigName == "DegradedBBFWarning"){ this->pCanShm->DegradedBBFWarning=val;}
	else if(sigName == "ESP_2_Valid"){ this->pCanShm->ESP_2_Valid=val;}
	else if(sigName == "Checksum_ESP_2"){ this->pCanShm->Checksum_ESP_2=val;}
	else if(sigName == "LiveCounter_ESP_2"){ this->pCanShm->LiveCounter_ESP_2=val;}
	else if(sigName == "WheelPulse_FL"){ this->pCanShm->WheelPulse_FL=val;}
	else if(sigName == "WheelPulse_FR"){ this->pCanShm->WheelPulse_FR=val;}
	else if(sigName == "WheelPulse_RL"){ this->pCanShm->WheelPulse_RL=val;}
	else if(sigName == "WheelPulse_RR"){ this->pCanShm->WheelPulse_RR=val;}
	else if(sigName == "WheelSpeedDirection_FL"){ this->pCanShm->WheelSpeedDirection_FL=val;}
	else if(sigName == "WheelSpeedDirection_FR"){ this->pCanShm->WheelSpeedDirection_FR=val;}
	else if(sigName == "WheelSpeedDirection_RL"){ this->pCanShm->WheelSpeedDirection_RL=val;}
	else if(sigName == "WheelSpeedDirection_RR"){ this->pCanShm->WheelSpeedDirection_RR=val;}
	else if(sigName == "BrakeTorqueOnWheels"){ this->pCanShm->BrakeTorqueOnWheels=val;}
	else if(sigName == "WorkingSt_ESP"){ this->pCanShm->WorkingSt_ESP=val;}
	else if(sigName == "ErrorSt_ESP"){ this->pCanShm->ErrorSt_ESP=val;}
	else if(sigName == "Intervention_ESP"){ this->pCanShm->Intervention_ESP=val;}
	else if(sigName == "ErrorSt_ABS"){ this->pCanShm->ErrorSt_ABS=val;}
	else if(sigName == "Intervention_ABS"){ this->pCanShm->Intervention_ABS=val;}
	else if(sigName == "ESP_Status_RollerBenchMode"){ this->pCanShm->ESP_Status_RollerBenchMode=val;}
	else if(sigName == "Intervention_TCS"){ this->pCanShm->Intervention_TCS=val;}
	else if(sigName == "ErrorSt_EBD"){ this->pCanShm->ErrorSt_EBD=val;}
	else if(sigName == "AvailableSt_CDP"){ this->pCanShm->AvailableSt_CDP=val;}
	else if(sigName == "Intervention_CDP_RWU"){ this->pCanShm->Intervention_CDP_RWU=val;}
	else if(sigName == "AvailableSt_HHC"){ this->pCanShm->AvailableSt_HHC=val;}
	else if(sigName == "Intervention_HHC"){ this->pCanShm->Intervention_HHC=val;}
	else if(sigName == "ErrorSt_AVH"){ this->pCanShm->ErrorSt_AVH=val;}
	else if(sigName == "WorkingSt_AVH"){ this->pCanShm->WorkingSt_AVH=val;}
	else if(sigName == "AvailableSt_CDDS"){ this->pCanShm->AvailableSt_CDDS=val;}
	else if(sigName == "Intervention_CDDS"){ this->pCanShm->Intervention_CDDS=val;}
	else if(sigName == "AvailableSt_AEB"){ this->pCanShm->AvailableSt_AEB=val;}
	else if(sigName == "Intervention_AEB"){ this->pCanShm->Intervention_AEB=val;}
	else if(sigName == "AvailableSt_ABP"){ this->pCanShm->AvailableSt_ABP=val;}
	else if(sigName == "Intervention_ABP"){ this->pCanShm->Intervention_ABP=val;}
	else if(sigName == "AvailableSt_AWB"){ this->pCanShm->AvailableSt_AWB=val;}
	else if(sigName == "Intervention_AWB"){ this->pCanShm->Intervention_AWB=val;}
	else if(sigName == "AvailableSt_HBA"){ this->pCanShm->AvailableSt_HBA=val;}
	else if(sigName == "Intervention_HBA"){ this->pCanShm->Intervention_HBA=val;}
	else if(sigName == "Intervention_EmergencyBrake"){ this->pCanShm->Intervention_EmergencyBrake=val;}
	else if(sigName == "VehicleStandstillSt"){ this->pCanShm->VehicleStandstillSt=val;}
	else if(sigName == "BrakeLightCtrlCmd"){ this->pCanShm->BrakeLightCtrlCmd=val;}
	else if(sigName == "AvailableSt_MSR"){ this->pCanShm->AvailableSt_MSR=val;}
	else if(sigName == "RoughRoadLevel"){ this->pCanShm->RoughRoadLevel=val;}
	else if(sigName == "BrakeOverHeat"){ this->pCanShm->BrakeOverHeat=val;}
	else if(sigName == "BrakePedalModeSt"){ this->pCanShm->BrakePedalModeSt=val;}
	else if(sigName == "EngineTorqueReq_TCH"){ this->pCanShm->EngineTorqueReq_TCH=val;}
	else if(sigName == "EngineTorqueReqSt_TCH"){ this->pCanShm->EngineTorqueReqSt_TCH=val;}
	else if(sigName == "TargetGearRequest_TCH"){ this->pCanShm->TargetGearRequest_TCH=val;}
	else if(sigName == "GearRequestEnable_TCH"){ this->pCanShm->GearRequestEnable_TCH=val;}
	else if(sigName == "APA_LCSt"){ this->pCanShm->APA_LCSt=val;}
	else if(sigName == "APA_LCFailureSt"){ this->pCanShm->APA_LCFailureSt=val;}
	else if(sigName == "APA_LC_available"){ this->pCanShm->APA_LC_available=val;}
	else if(sigName == "WorkingSt_CST"){ this->pCanShm->WorkingSt_CST=val;}
	else if(sigName == "ESP_3_Valid"){ this->pCanShm->ESP_3_Valid=val;}
	else if(sigName == "Checksum_ESP_3"){ this->pCanShm->Checksum_ESP_3=val;}
	else if(sigName == "LiveCounter_ESP_3"){ this->pCanShm->LiveCounter_ESP_3=val;}
	else if(sigName == "YawRate"){ this->pCanShm->YawRate=val;}
	else if(sigName == "YRSSt"){ this->pCanShm->YRSSt=val;}
	else if(sigName == "Accletation_X"){ this->pCanShm->Accletation_X=val;}
	else if(sigName == "Accletation_Y"){ this->pCanShm->Accletation_Y=val;}
	else if(sigName == "ErrorSt_YRS"){ this->pCanShm->ErrorSt_YRS=val;}
	else if(sigName == "ESP_Tyre_Valid"){ this->pCanShm->ESP_Tyre_Valid=val;}
	else if(sigName == "ESP_TPMSSysSt"){ this->pCanShm->ESP_TPMSSysSt=val;}
	else if(sigName == "ESP_TPMSWarningLamp"){ this->pCanShm->ESP_TPMSWarningLamp=val;}
	else if(sigName == "ESP_TPMSResetSt"){ this->pCanShm->ESP_TPMSResetSt=val;}
	else if(sigName == "ProhibitCaliSt"){ this->pCanShm->ProhibitCaliSt=val;}
	else if(sigName == "ITPMS_MajorSWNeedReset"){ this->pCanShm->ITPMS_MajorSWNeedReset=val;}
	else if(sigName == "ESP_PressureStatus_FL"){ this->pCanShm->ESP_PressureStatus_FL=val;}
	else if(sigName == "ESP_PressureStatus_FR"){ this->pCanShm->ESP_PressureStatus_FR=val;}
	else if(sigName == "ESP_PressureStatus_RL"){ this->pCanShm->ESP_PressureStatus_RL=val;}
	else if(sigName == "ESP_PressureStatus_RR"){ this->pCanShm->ESP_PressureStatus_RR=val;}
	else if(sigName == "FL_Diag_Req_Valid"){ this->pCanShm->FL_Diag_Req_Valid=val;}
	else if(sigName == "FL_Phy_Req_Data"){ this->pCanShm->FL_Phy_Req_Data=val;}
	else if(sigName == "FL_Diag_Resp_Valid"){ this->pCanShm->FL_Diag_Resp_Valid=val;}
	else if(sigName == "FL_Phy_Resp_Data"){ this->pCanShm->FL_Phy_Resp_Data=val;}
	else if(sigName == "FR_Diag_Req_Valid"){ this->pCanShm->FR_Diag_Req_Valid=val;}
	else if(sigName == "FR_Phy_Req_Data"){ this->pCanShm->FR_Phy_Req_Data=val;}
	else if(sigName == "FR_Diag_Resp_Valid"){ this->pCanShm->FR_Diag_Resp_Valid=val;}
	else if(sigName == "FR_Phy_Resp_Data"){ this->pCanShm->FR_Phy_Resp_Data=val;}
	else if(sigName == "Fradar_1_Valid"){ this->pCanShm->Fradar_1_Valid=val;}
	else if(sigName == "LiveCounter_Fradar_1"){ this->pCanShm->LiveCounter_Fradar_1=val;}
	else if(sigName == "CalibrationSt_FRadar1"){ this->pCanShm->CalibrationSt_FRadar1=val;}
	else if(sigName == "ErrorSt_FRadar1"){ this->pCanShm->ErrorSt_FRadar1=val;}
	else if(sigName == "FRBliSts"){ this->pCanShm->FRBliSts=val;}
	else if(sigName == "Fradar_Diag_Req_Valid"){ this->pCanShm->Fradar_Diag_Req_Valid=val;}
	else if(sigName == "Fradar_Phy_Req_Data"){ this->pCanShm->Fradar_Phy_Req_Data=val;}
	else if(sigName == "Fradar_Diag_Resp_Valid"){ this->pCanShm->Fradar_Diag_Resp_Valid=val;}
	else if(sigName == "Fradar_Phy_Resp_Data"){ this->pCanShm->Fradar_Phy_Resp_Data=val;}
	else if(sigName == "GCU_Diag_Req_Valid"){ this->pCanShm->GCU_Diag_Req_Valid=val;}
	else if(sigName == "GCU_Phy_Req_Data"){ this->pCanShm->GCU_Phy_Req_Data=val;}
	else if(sigName == "GCU_Diag_Resp_Valid"){ this->pCanShm->GCU_Diag_Resp_Valid=val;}
	else if(sigName == "GCU_Phy_Resp_Data"){ this->pCanShm->GCU_Phy_Resp_Data=val;}
	else if(sigName == "GPS_1_Valid"){ this->pCanShm->GPS_1_Valid=val;}
	else if(sigName == "GPS_Latitude"){ this->pCanShm->GPS_Latitude=val;}
	else if(sigName == "GPS_LatitudeStatus"){ this->pCanShm->GPS_LatitudeStatus=val;}
	else if(sigName == "GPS_Longitude"){ this->pCanShm->GPS_Longitude=val;}
	else if(sigName == "GPS_LongitudeStatus"){ this->pCanShm->GPS_LongitudeStatus=val;}
	else if(sigName == "GPS_DirectionAngle"){ this->pCanShm->GPS_DirectionAngle=val;}
	else if(sigName == "GPS_Altitude"){ this->pCanShm->GPS_Altitude=val;}
	else if(sigName == "GPS_LocationStatus"){ this->pCanShm->GPS_LocationStatus=val;}
	else if(sigName == "GW_indentify_Valid"){ this->pCanShm->GW_indentify_Valid=val;}
	else if(sigName == "MessageType_GW_IVI"){ this->pCanShm->MessageType_GW_IVI=val;}
	else if(sigName == "EncryptionResult_GW_IVI"){ this->pCanShm->EncryptionResult_GW_IVI=val;}
	else if(sigName == "RandomSeed_GW_IVI"){ this->pCanShm->RandomSeed_GW_IVI=val;}
	else if(sigName == "MessageType_GW_ADC"){ this->pCanShm->MessageType_GW_ADC=val;}
	else if(sigName == "EncryptionResult_GW_ADC"){ this->pCanShm->EncryptionResult_GW_ADC=val;}
	else if(sigName == "RandomSeed_GW_ADC"){ this->pCanShm->RandomSeed_GW_ADC=val;}
	else if(sigName == "HCU_EV_1_Valid"){ this->pCanShm->HCU_EV_1_Valid=val;}
	else if(sigName == "Checksum_HCU_EV_1"){ this->pCanShm->Checksum_HCU_EV_1=val;}
	else if(sigName == "LiveCounter_HCU_EV_1"){ this->pCanShm->LiveCounter_HCU_EV_1=val;}
	else if(sigName == "HCU_SpeedRequestToMCU1"){ this->pCanShm->HCU_SpeedRequestToMCU1=val;}
	else if(sigName == "HCU_TMTorqueRequestToMCU1"){ this->pCanShm->HCU_TMTorqueRequestToMCU1=val;}
	else if(sigName == "HCU_StatusTMTorqueRequestToMCU1"){ this->pCanShm->HCU_StatusTMTorqueRequestToMCU1=val;}
	else if(sigName == "HCU_MCU1Enable"){ this->pCanShm->HCU_MCU1Enable=val;}
	else if(sigName == "HCU_RapidDischargeCmdToMCU1"){ this->pCanShm->HCU_RapidDischargeCmdToMCU1=val;}
	else if(sigName == "HCU_AntiJerkDisableCmdToMCU1"){ this->pCanShm->HCU_AntiJerkDisableCmdToMCU1=val;}
	else if(sigName == "HCU_MAMTorqueInSpeedModeToMCU1"){ this->pCanShm->HCU_MAMTorqueInSpeedModeToMCU1=val;}
	else if(sigName == "HCU_MAGTorqueInSpeedModeToMCU1"){ this->pCanShm->HCU_MAGTorqueInSpeedModeToMCU1=val;}
	else if(sigName == "BatteryConfigFault"){ this->pCanShm->BatteryConfigFault=val;}
	else if(sigName == "HCU_EngineTorqueRequestSlow"){ this->pCanShm->HCU_EngineTorqueRequestSlow=val;}
	else if(sigName == "HCU_EngineTorqueRequestFast"){ this->pCanShm->HCU_EngineTorqueRequestFast=val;}
	else if(sigName == "HCU_EngineTorqueRequestFastSt"){ this->pCanShm->HCU_EngineTorqueRequestFastSt=val;}
	else if(sigName == "HCU_InjectRequest"){ this->pCanShm->HCU_InjectRequest=val;}
	else if(sigName == "HCU_EV_2_Valid"){ this->pCanShm->HCU_EV_2_Valid=val;}
	else if(sigName == "Checksum_HCU_EV_2"){ this->pCanShm->Checksum_HCU_EV_2=val;}
	else if(sigName == "LiveCounter_HCU_EV_2"){ this->pCanShm->LiveCounter_HCU_EV_2=val;}
	else if(sigName == "HCU_MCUCoolingTemperature"){ this->pCanShm->HCU_MCUCoolingTemperature=val;}
	else if(sigName == "ChargingHeatSt"){ this->pCanShm->ChargingHeatSt=val;}
	else if(sigName == "HCU_MCUCoolingTemperature2"){ this->pCanShm->HCU_MCUCoolingTemperature2=val;}
	else if(sigName == "HCU_PT_1_Valid"){ this->pCanShm->HCU_PT_1_Valid=val;}
	else if(sigName == "Checksum_HCU_PT_1"){ this->pCanShm->Checksum_HCU_PT_1=val;}
	else if(sigName == "LiveCounter_HCU_PT_1"){ this->pCanShm->LiveCounter_HCU_PT_1=val;}
	else if(sigName == "HCU_MCU1ActWheelTorque"){ this->pCanShm->HCU_MCU1ActWheelTorque=val;}
	else if(sigName == "HCU_MCU1MAMWheelTorque"){ this->pCanShm->HCU_MCU1MAMWheelTorque=val;}
	else if(sigName == "HCU_MCU1MAGWheelTorque"){ this->pCanShm->HCU_MCU1MAGWheelTorque=val;}
	else if(sigName == "HCU_LeverReq"){ this->pCanShm->HCU_LeverReq=val;}
	else if(sigName == "HCU_toBCM_slope"){ this->pCanShm->HCU_toBCM_slope=val;}
	else if(sigName == "AccelerationPedalPosition"){ this->pCanShm->AccelerationPedalPosition=val;}
	else if(sigName == "CalcAccelerationPedalPosition"){ this->pCanShm->CalcAccelerationPedalPosition=val;}
	else if(sigName == "AccelerationPedalOverride"){ this->pCanShm->AccelerationPedalOverride=val;}
	else if(sigName == "HCU_KickdownReq"){ this->pCanShm->HCU_KickdownReq=val;}
	else if(sigName == "HCU_ParkRequest"){ this->pCanShm->HCU_ParkRequest=val;}
	else if(sigName == "HCU_BrakePedalSt"){ this->pCanShm->HCU_BrakePedalSt=val;}
	else if(sigName == "FanpwmFeedback"){ this->pCanShm->FanpwmFeedback=val;}
	else if(sigName == "ConditionACON"){ this->pCanShm->ConditionACON=val;}
	else if(sigName == "RemoteConditionACOn"){ this->pCanShm->RemoteConditionACOn=val;}
	else if(sigName == "HCU_BrakeLightCtrlCmd"){ this->pCanShm->HCU_BrakeLightCtrlCmd=val;}
	else if(sigName == "IndicatedDriverTorq_FrontAxle"){ this->pCanShm->IndicatedDriverTorq_FrontAxle=val;}
	else if(sigName == "WorkingMode"){ this->pCanShm->WorkingMode=val;}
	else if(sigName == "HCU_VehicleOperatingMode"){ this->pCanShm->HCU_VehicleOperatingMode=val;}
	else if(sigName == "HCU_EVReady"){ this->pCanShm->HCU_EVReady=val;}
	else if(sigName == "HCU_HVReady"){ this->pCanShm->HCU_HVReady=val;}
	else if(sigName == "HCU_MCU1TMSpeed"){ this->pCanShm->HCU_MCU1TMSpeed=val;}
	else if(sigName == "HCU_FrontWheelActTorque"){ this->pCanShm->HCU_FrontWheelActTorque=val;}
	else if(sigName == "HCU_FrontWheelActTorqueSt"){ this->pCanShm->HCU_FrontWheelActTorqueSt=val;}
	else if(sigName == "HCU_FrontWheelMaxDriveTorque"){ this->pCanShm->HCU_FrontWheelMaxDriveTorque=val;}
	else if(sigName == "HCU_FrontWheelMaxDriveTorqueSt"){ this->pCanShm->HCU_FrontWheelMaxDriveTorqueSt=val;}
	else if(sigName == "HCU_FrontWheelMaxBrakeRegTorque"){ this->pCanShm->HCU_FrontWheelMaxBrakeRegTorque=val;}
	else if(sigName == "HCU_FrWheelMaxBrakeRegTorqueSt"){ this->pCanShm->HCU_FrWheelMaxBrakeRegTorqueSt=val;}
	else if(sigName == "ActualGear"){ this->pCanShm->ActualGear=val;}
	else if(sigName == "TargetGear"){ this->pCanShm->TargetGear=val;}
	else if(sigName == "HCU_FrontWheelBrakeRegTorque"){ this->pCanShm->HCU_FrontWheelBrakeRegTorque=val;}
	else if(sigName == "HCU_FrontWheelBrakeRegTorqueSt"){ this->pCanShm->HCU_FrontWheelBrakeRegTorqueSt=val;}
	else if(sigName == "Status_D_EWP_ActualSpeed"){ this->pCanShm->Status_D_EWP_ActualSpeed=val;}
	else if(sigName == "Status_E_EWP_ActualSpeed"){ this->pCanShm->Status_E_EWP_ActualSpeed=val;}
	else if(sigName == "BCMV1PosRes"){ this->pCanShm->BCMV1PosRes=val;}
	else if(sigName == "HctvStsVlvPosn"){ this->pCanShm->HctvStsVlvPosn=val;}
	else if(sigName == "AGM1_ActualPosition"){ this->pCanShm->AGM1_ActualPosition=val;}
	else if(sigName == "AGM2_ActualPosition"){ this->pCanShm->AGM2_ActualPosition=val;}
	else if(sigName == "HCU_PT_2_Valid"){ this->pCanShm->HCU_PT_2_Valid=val;}
	else if(sigName == "Checksum_HCU_PT_2"){ this->pCanShm->Checksum_HCU_PT_2=val;}
	else if(sigName == "LiveCounter_HCU_PT_2"){ this->pCanShm->LiveCounter_HCU_PT_2=val;}
	else if(sigName == "HCU_DriverTorq_FrontWheel"){ this->pCanShm->HCU_DriverTorq_FrontWheel=val;}
	else if(sigName == "ACCTorqueResponseSt"){ this->pCanShm->ACCTorqueResponseSt=val;}
	else if(sigName == "CruiseControlSt"){ this->pCanShm->CruiseControlSt=val;}
	else if(sigName == "HCU_GradientAccelerationPedal"){ this->pCanShm->HCU_GradientAccelerationPedal=val;}
	else if(sigName == "HCU_ShiftTipInfo"){ this->pCanShm->HCU_ShiftTipInfo=val;}
	else if(sigName == "LeverIntervention_ACM"){ this->pCanShm->LeverIntervention_ACM=val;}
	else if(sigName == "ACM_ResponseAPA"){ this->pCanShm->ACM_ResponseAPA=val;}
	else if(sigName == "HCU_PT_3_Valid"){ this->pCanShm->HCU_PT_3_Valid=val;}
	else if(sigName == "Checksum_HCU_PT_3"){ this->pCanShm->Checksum_HCU_PT_3=val;}
	else if(sigName == "LiveCounter_HCU_PT_3"){ this->pCanShm->LiveCounter_HCU_PT_3=val;}
	else if(sigName == "CruiseSpeedSetting"){ this->pCanShm->CruiseSpeedSetting=val;}
	else if(sigName == "RemoteConditionACOn_Tips"){ this->pCanShm->RemoteConditionACOn_Tips=val;}
	else if(sigName == "HCU_FactoryMode"){ this->pCanShm->HCU_FactoryMode=val;}
	else if(sigName == "ChargerStatus"){ this->pCanShm->ChargerStatus=val;}
	else if(sigName == "ChargeConnectStatus"){ this->pCanShm->ChargeConnectStatus=val;}
	else if(sigName == "RemainingDriveDistance"){ this->pCanShm->RemainingDriveDistance=val;}
	else if(sigName == "HCU_Status"){ this->pCanShm->HCU_Status=val;}
	else if(sigName == "InterlockSystemFault"){ this->pCanShm->InterlockSystemFault=val;}
	else if(sigName == "extremeEnergySavingSt"){ this->pCanShm->extremeEnergySavingSt=val;}
	else if(sigName == "HCU_BatteryPackCoolStatus"){ this->pCanShm->HCU_BatteryPackCoolStatus=val;}
	else if(sigName == "HCU_PreheatOrCoolRequest"){ this->pCanShm->HCU_PreheatOrCoolRequest=val;}
	else if(sigName == "RemainingDriveDistanceSetResult"){ this->pCanShm->RemainingDriveDistanceSetResult=val;}
	else if(sigName == "HCU_HybridMode"){ this->pCanShm->HCU_HybridMode=val;}
	else if(sigName == "HCU_EngineParkingChargeSt"){ this->pCanShm->HCU_EngineParkingChargeSt=val;}
	else if(sigName == "HCU_EngyRecovAvailableSt"){ this->pCanShm->HCU_EngyRecovAvailableSt=val;}
	else if(sigName == "OutputPowerPercent"){ this->pCanShm->OutputPowerPercent=val;}
	else if(sigName == "HCU_BatteryHeatingStatus"){ this->pCanShm->HCU_BatteryHeatingStatus=val;}
	else if(sigName == "BatteryPackCoolRequest"){ this->pCanShm->BatteryPackCoolRequest=val;}
	else if(sigName == "HCU_OutputPower"){ this->pCanShm->HCU_OutputPower=val;}
	else if(sigName == "HCU_VehicleStartLimitStatus"){ this->pCanShm->HCU_VehicleStartLimitStatus=val;}
	else if(sigName == "HCU_PowerSystemFaultWarning"){ this->pCanShm->HCU_PowerSystemFaultWarning=val;}
	else if(sigName == "HCU_ChargeSystemError"){ this->pCanShm->HCU_ChargeSystemError=val;}
	else if(sigName == "HCU_EVReadyOperateTip"){ this->pCanShm->HCU_EVReadyOperateTip=val;}
	else if(sigName == "BatteryPackErrorStatus"){ this->pCanShm->BatteryPackErrorStatus=val;}
	else if(sigName == "TMErrorStatus"){ this->pCanShm->TMErrorStatus=val;}
	else if(sigName == "TMTemperatureWarning"){ this->pCanShm->TMTemperatureWarning=val;}
	else if(sigName == "NoReachLimitContinueChargeSt"){ this->pCanShm->NoReachLimitContinueChargeSt=val;}
	else if(sigName == "BatterySOCWarning"){ this->pCanShm->BatterySOCWarning=val;}
	else if(sigName == "BatteryPackTemperatureWarning"){ this->pCanShm->BatteryPackTemperatureWarning=val;}
	else if(sigName == "SmallBatChgReqFeedback"){ this->pCanShm->SmallBatChgReqFeedback=val;}
	else if(sigName == "DrivePowerLimitWarning"){ this->pCanShm->DrivePowerLimitWarning=val;}
	else if(sigName == "IGOFFTimingChargingTip"){ this->pCanShm->IGOFFTimingChargingTip=val;}
	else if(sigName == "InstantPower"){ this->pCanShm->InstantPower=val;}
	else if(sigName == "AveragePower"){ this->pCanShm->AveragePower=val;}
	else if(sigName == "HCU_PTC1HeatRequest"){ this->pCanShm->HCU_PTC1HeatRequest=val;}
	else if(sigName == "AC_PTCPowerRequest"){ this->pCanShm->AC_PTCPowerRequest=val;}
	else if(sigName == "HU_EngyRecovGradeState"){ this->pCanShm->HU_EngyRecovGradeState=val;}
	else if(sigName == "HU_CreepingSwitchState"){ this->pCanShm->HU_CreepingSwitchState=val;}
	else if(sigName == "VCU_TrailerModeState"){ this->pCanShm->VCU_TrailerModeState=val;}
	else if(sigName == "HCU_TargetBatterySOC"){ this->pCanShm->HCU_TargetBatterySOC=val;}
	else if(sigName == "EnergyFlowEngineToWheel"){ this->pCanShm->EnergyFlowEngineToWheel=val;}
	else if(sigName == "EnergyFlowEngineToBattery"){ this->pCanShm->EnergyFlowEngineToBattery=val;}
	else if(sigName == "EnergyFlowTm1ToBattery"){ this->pCanShm->EnergyFlowTm1ToBattery=val;}
	else if(sigName == "TMHeatSt"){ this->pCanShm->TMHeatSt=val;}
	else if(sigName == "RemainingEVDriveDistance"){ this->pCanShm->RemainingEVDriveDistance=val;}
	else if(sigName == "ActualTMHeatPower"){ this->pCanShm->ActualTMHeatPower=val;}
	else if(sigName == "DischargingLimit"){ this->pCanShm->DischargingLimit=val;}
	else if(sigName == "ChargingLimit"){ this->pCanShm->ChargingLimit=val;}
	else if(sigName == "HU_1_Valid"){ this->pCanShm->HU_1_Valid=val;}
	else if(sigName == "Checksum_HU_1"){ this->pCanShm->Checksum_HU_1=val;}
	else if(sigName == "LiveCounter_HU_1"){ this->pCanShm->LiveCounter_HU_1=val;}
	else if(sigName == "LockLightSignalSet"){ this->pCanShm->LockLightSignalSet=val;}
	else if(sigName == "FCWFunctionReq"){ this->pCanShm->FCWFunctionReq=val;}
	else if(sigName == "FCWSensitivitySet"){ this->pCanShm->FCWSensitivitySet=val;}
	else if(sigName == "AEBFunctionReq"){ this->pCanShm->AEBFunctionReq=val;}
	else if(sigName == "RCTAFunctionReq"){ this->pCanShm->RCTAFunctionReq=val;}
	else if(sigName == "LDWSensitivitySet"){ this->pCanShm->LDWSensitivitySet=val;}
	else if(sigName == "LDW_LDPModeSet"){ this->pCanShm->LDW_LDPModeSet=val;}
	else if(sigName == "HDCFunctionReq"){ this->pCanShm->HDCFunctionReq=val;}
	else if(sigName == "ISAFunctionReq"){ this->pCanShm->ISAFunctionReq=val;}
	else if(sigName == "LCWFunctionReq"){ this->pCanShm->LCWFunctionReq=val;}
	else if(sigName == "DOWFunctionReq"){ this->pCanShm->DOWFunctionReq=val;}
	else if(sigName == "RCWFunctionReq"){ this->pCanShm->RCWFunctionReq=val;}
	else if(sigName == "PDCFunctionReq"){ this->pCanShm->PDCFunctionReq=val;}
	else if(sigName == "InsideLightEnableReq"){ this->pCanShm->InsideLightEnableReq=val;}
	else if(sigName == "FragranceIndividualSet"){ this->pCanShm->FragranceIndividualSet=val;}
	else if(sigName == "DOWSpeechSoundsFunctionReq"){ this->pCanShm->DOWSpeechSoundsFunctionReq=val;}
	else if(sigName == "EPBAutoLockFunctionReq"){ this->pCanShm->EPBAutoLockFunctionReq=val;}
	else if(sigName == "ESCFunctionReq"){ this->pCanShm->ESCFunctionReq=val;}
	else if(sigName == "MirrorIntPivotOutFuncSet_L"){ this->pCanShm->MirrorIntPivotOutFuncSet_L=val;}
	else if(sigName == "DoorswitchinsidelightSet"){ this->pCanShm->DoorswitchinsidelightSet=val;}
	else if(sigName == "RearMirrorFoldFunctionSet"){ this->pCanShm->RearMirrorFoldFunctionSet=val;}
	else if(sigName == "PLGFunctionReq"){ this->pCanShm->PLGFunctionReq=val;}
	else if(sigName == "NearCarUnlockFunSet"){ this->pCanShm->NearCarUnlockFunSet=val;}
	else if(sigName == "LeaveCarLockFunSet"){ this->pCanShm->LeaveCarLockFunSet=val;}
	else if(sigName == "WelcomelightSet"){ this->pCanShm->WelcomelightSet=val;}
	else if(sigName == "LeaveCarItemRemindSet"){ this->pCanShm->LeaveCarItemRemindSet=val;}
	else if(sigName == "SteeringWheelHeatReq"){ this->pCanShm->SteeringWheelHeatReq=val;}
	else if(sigName == "AutoDefogSet"){ this->pCanShm->AutoDefogSet=val;}
	else if(sigName == "VehUnlkNVentilationSet"){ this->pCanShm->VehUnlkNVentilationSet=val;}
	else if(sigName == "VentilationFuncByRMKeySet"){ this->pCanShm->VentilationFuncByRMKeySet=val;}
	else if(sigName == "ACSelfDryingSet"){ this->pCanShm->ACSelfDryingSet=val;}
	else if(sigName == "AVSFunctionReq"){ this->pCanShm->AVSFunctionReq=val;}
	else if(sigName == "TiredRemindSet"){ this->pCanShm->TiredRemindSet=val;}
	else if(sigName == "TiredSensitivitySet"){ this->pCanShm->TiredSensitivitySet=val;}
	else if(sigName == "TirePressureReset"){ this->pCanShm->TirePressureReset=val;}
	else if(sigName == "LeftMirrorPivotOutPosConfirm"){ this->pCanShm->LeftMirrorPivotOutPosConfirm=val;}
	else if(sigName == "LeavehomeFunctionSet"){ this->pCanShm->LeavehomeFunctionSet=val;}
	else if(sigName == "RightMirrorPivotOutPosConfirm"){ this->pCanShm->RightMirrorPivotOutPosConfirm=val;}
	else if(sigName == "UnlockEntryModeSet"){ this->pCanShm->UnlockEntryModeSet=val;}
	else if(sigName == "RearBeltWarningFunctionSet"){ this->pCanShm->RearBeltWarningFunctionSet=val;}
	else if(sigName == "ECOModeSwitch"){ this->pCanShm->ECOModeSwitch=val;}
	else if(sigName == "ControlVehicleKeyIDSet"){ this->pCanShm->ControlVehicleKeyIDSet=val;}
	else if(sigName == "AutoUnlockModeSet"){ this->pCanShm->AutoUnlockModeSet=val;}
	else if(sigName == "HU_EngineParkingChargeReq"){ this->pCanShm->HU_EngineParkingChargeReq=val;}
	else if(sigName == "CarLockWindowsCloseFunSet"){ this->pCanShm->CarLockWindowsCloseFunSet=val;}
	else if(sigName == "CenterLockSwitchReq"){ this->pCanShm->CenterLockSwitchReq=val;}
	else if(sigName == "ACAutoFunctionReq"){ this->pCanShm->ACAutoFunctionReq=val;}
	else if(sigName == "ACPowerReq"){ this->pCanShm->ACPowerReq=val;}
	else if(sigName == "TempAdjReq_Left"){ this->pCanShm->TempAdjReq_Left=val;}
	else if(sigName == "TempAdjReq_Right"){ this->pCanShm->TempAdjReq_Right=val;}
	else if(sigName == "ACCompressorFunctionReq"){ this->pCanShm->ACCompressorFunctionReq=val;}
	else if(sigName == "ACDefFunctionReq"){ this->pCanShm->ACDefFunctionReq=val;}
	else if(sigName == "BlowLevelFunctionSet"){ this->pCanShm->BlowLevelFunctionSet=val;}
	else if(sigName == "ACSYNCFunctionReq"){ this->pCanShm->ACSYNCFunctionReq=val;}
	else if(sigName == "FRSRECSwitchReq"){ this->pCanShm->FRSRECSwitchReq=val;}
	else if(sigName == "RearWshldHeatSwitchReq"){ this->pCanShm->RearWshldHeatSwitchReq=val;}
	else if(sigName == "FrontWshldHeatSwitchReq"){ this->pCanShm->FrontWshldHeatSwitchReq=val;}
	else if(sigName == "ACIntPurFuncReq"){ this->pCanShm->ACIntPurFuncReq=val;}
	else if(sigName == "ExtremeColdReq"){ this->pCanShm->ExtremeColdReq=val;}
	else if(sigName == "ExtremeHotReq"){ this->pCanShm->ExtremeHotReq=val;}
	else if(sigName == "ACEcoModeReq"){ this->pCanShm->ACEcoModeReq=val;}
	else if(sigName == "BlowModeSwitchReq"){ this->pCanShm->BlowModeSwitchReq=val;}
	else if(sigName == "ClockSynSet"){ this->pCanShm->ClockSynSet=val;}
	else if(sigName == "ClockDisplayFormatSet"){ this->pCanShm->ClockDisplayFormatSet=val;}
	else if(sigName == "ACFilterReplacementReset"){ this->pCanShm->ACFilterReplacementReset=val;}
	else if(sigName == "Li8LevelAdjCmd_HU"){ this->pCanShm->Li8LevelAdjCmd_HU=val;}
	else if(sigName == "SounderVolume"){ this->pCanShm->SounderVolume=val;}
	else if(sigName == "PreviousICMode"){ this->pCanShm->PreviousICMode=val;}
	else if(sigName == "NextICMode"){ this->pCanShm->NextICMode=val;}
	else if(sigName == "TPMSResetRequest"){ this->pCanShm->TPMSResetRequest=val;}
	else if(sigName == "PowerSt_HU"){ this->pCanShm->PowerSt_HU=val;}
	else if(sigName == "CDCModeSet"){ this->pCanShm->CDCModeSet=val;}
	else if(sigName == "LuggageAutoUnlockFunSet"){ this->pCanShm->LuggageAutoUnlockFunSet=val;}
	else if(sigName == "HU_HighpressureTankPortOpenReq"){ this->pCanShm->HU_HighpressureTankPortOpenReq=val;}
	else if(sigName == "ComfortParkFuncReq"){ this->pCanShm->ComfortParkFuncReq=val;}
	else if(sigName == "IntelligentAirOutletSet"){ this->pCanShm->IntelligentAirOutletSet=val;}
	else if(sigName == "EasyInOutFunSet_DSCU"){ this->pCanShm->EasyInOutFunSet_DSCU=val;}
	else if(sigName == "AutoACModeFunSet"){ this->pCanShm->AutoACModeFunSet=val;}
	else if(sigName == "SSMSlidePositionReq"){ this->pCanShm->SSMSlidePositionReq=val;}
	else if(sigName == "UnlockLightSignalSet"){ this->pCanShm->UnlockLightSignalSet=val;}
	else if(sigName == "SSMSlideCloseButton"){ this->pCanShm->SSMSlideCloseButton=val;}
	else if(sigName == "RetrieveUserConfigCmd1"){ this->pCanShm->RetrieveUserConfigCmd1=val;}
	else if(sigName == "HourInfo_SubscribeStart1"){ this->pCanShm->HourInfo_SubscribeStart1=val;}
	else if(sigName == "AtmLightModeSet"){ this->pCanShm->AtmLightModeSet=val;}
	else if(sigName == "MinuteInfo_SubscribeStart1"){ this->pCanShm->MinuteInfo_SubscribeStart1=val;}
	else if(sigName == "HourInfo_SubscribeStop1"){ this->pCanShm->HourInfo_SubscribeStop1=val;}
	else if(sigName == "SDWFunctionReq"){ this->pCanShm->SDWFunctionReq=val;}
	else if(sigName == "AtmLightFlashFrequencySet"){ this->pCanShm->AtmLightFlashFrequencySet=val;}
	else if(sigName == "MinuteInfo_SubscribeStop1"){ this->pCanShm->MinuteInfo_SubscribeStop1=val;}
	else if(sigName == "SACCFunSet"){ this->pCanShm->SACCFunSet=val;}
	else if(sigName == "APAFunctionReq"){ this->pCanShm->APAFunctionReq=val;}
	else if(sigName == "PSCFunctionReq"){ this->pCanShm->PSCFunctionReq=val;}
	else if(sigName == "APAConfirm"){ this->pCanShm->APAConfirm=val;}
	else if(sigName == "APASwitchSt"){ this->pCanShm->APASwitchSt=val;}
	else if(sigName == "PDCAutoActiveReq"){ this->pCanShm->PDCAutoActiveReq=val;}
	else if(sigName == "VehicleModuleInvisible"){ this->pCanShm->VehicleModuleInvisible=val;}
	else if(sigName == "HWAFunctionReq"){ this->pCanShm->HWAFunctionReq=val;}
	else if(sigName == "ELKreFunctionReq"){ this->pCanShm->ELKreFunctionReq=val;}
	else if(sigName == "ASLFunctionReq"){ this->pCanShm->ASLFunctionReq=val;}
	else if(sigName == "TSRFunctionReq"){ this->pCanShm->TSRFunctionReq=val;}
	else if(sigName == "FCTAFunctionReq"){ this->pCanShm->FCTAFunctionReq=val;}
	else if(sigName == "PDC_AVM_Button"){ this->pCanShm->PDC_AVM_Button=val;}
	else if(sigName == "AtmLightFunctionReq_HU"){ this->pCanShm->AtmLightFunctionReq_HU=val;}
	else if(sigName == "AtmLightAutoOffFuncSet"){ this->pCanShm->AtmLightAutoOffFuncSet=val;}
	else if(sigName == "AtmLightIndividualSet"){ this->pCanShm->AtmLightIndividualSet=val;}
	else if(sigName == "AtmLightBrightnessAdj_HU"){ this->pCanShm->AtmLightBrightnessAdj_HU=val;}
	else if(sigName == "AtmLightColorSet_HU_R"){ this->pCanShm->AtmLightColorSet_HU_R=val;}
	else if(sigName == "AtmLightColorSet_HU_G"){ this->pCanShm->AtmLightColorSet_HU_G=val;}
	else if(sigName == "AtmLightColorSet_HU_B"){ this->pCanShm->AtmLightColorSet_HU_B=val;}
	else if(sigName == "VehicleBackLightBrightness"){ this->pCanShm->VehicleBackLightBrightness=val;}
	else if(sigName == "BrightnessAdj_SLEL"){ this->pCanShm->BrightnessAdj_SLEL=val;}
	else if(sigName == "LEDsCmd_SLEL"){ this->pCanShm->LEDsCmd_SLEL=val;}
	else if(sigName == "FogLight_RearFunctionReq"){ this->pCanShm->FogLight_RearFunctionReq=val;}
	else if(sigName == "LCDBackLightBrightness"){ this->pCanShm->LCDBackLightBrightness=val;}
	else if(sigName == "IVI_OTAcontrol"){ this->pCanShm->IVI_OTAcontrol=val;}
	else if(sigName == "ExteriorLightSwitchReq"){ this->pCanShm->ExteriorLightSwitchReq=val;}
	else if(sigName == "ExteriorLightAutoReq"){ this->pCanShm->ExteriorLightAutoReq=val;}
	else if(sigName == "ExteriorLightOffReq"){ this->pCanShm->ExteriorLightOffReq=val;}
	else if(sigName == "FrontCarStartAlertFunSet"){ this->pCanShm->FrontCarStartAlertFunSet=val;}
	else if(sigName == "AtmLightFrontStripReq"){ this->pCanShm->AtmLightFrontStripReq=val;}
	else if(sigName == "LogoLightReq"){ this->pCanShm->LogoLightReq=val;}
	else if(sigName == "EasyInOutFunSet_PSCU"){ this->pCanShm->EasyInOutFunSet_PSCU=val;}
	else if(sigName == "OMS_PassengerSeatOccupySt"){ this->pCanShm->OMS_PassengerSeatOccupySt=val;}
	else if(sigName == "HU_TargetBatterySOCSet"){ this->pCanShm->HU_TargetBatterySOCSet=val;}
	else if(sigName == "OMS_SeatOccupySt_RL"){ this->pCanShm->OMS_SeatOccupySt_RL=val;}
	else if(sigName == "OMS_SeatOccupySt_RM"){ this->pCanShm->OMS_SeatOccupySt_RM=val;}
	else if(sigName == "OMS_SeatOccupySt_RR"){ this->pCanShm->OMS_SeatOccupySt_RR=val;}
	else if(sigName == "HU_FindLightReq"){ this->pCanShm->HU_FindLightReq=val;}
	else if(sigName == "HU_StealthLightReq"){ this->pCanShm->HU_StealthLightReq=val;}
	else if(sigName == "OMS_DriverSeatOccupySt"){ this->pCanShm->OMS_DriverSeatOccupySt=val;}
	else if(sigName == "WorkingSt_OMS"){ this->pCanShm->WorkingSt_OMS=val;}
	else if(sigName == "IVI_SoCTemp"){ this->pCanShm->IVI_SoCTemp=val;}
	else if(sigName == "IVI_PMICTemp"){ this->pCanShm->IVI_PMICTemp=val;}
	else if(sigName == "IVI_DDRTemp"){ this->pCanShm->IVI_DDRTemp=val;}
	else if(sigName == "IVI_UFSTemp"){ this->pCanShm->IVI_UFSTemp=val;}
	else if(sigName == "OMS_ChildLeft"){ this->pCanShm->OMS_ChildLeft=val;}
	else if(sigName == "ChargeAVASSet"){ this->pCanShm->ChargeAVASSet=val;}
	else if(sigName == "MirrorIntPivotOutFuncSet_R"){ this->pCanShm->MirrorIntPivotOutFuncSet_R=val;}
	else if(sigName == "IVI_InnerAmplifierTemp"){ this->pCanShm->IVI_InnerAmplifierTemp=val;}
	else if(sigName == "OMS_ErrorStatus"){ this->pCanShm->OMS_ErrorStatus=val;}
	else if(sigName == "OMS_SeatBeltWarning_Driver"){ this->pCanShm->OMS_SeatBeltWarning_Driver=val;}
	else if(sigName == "OMS_SeatBeltWarning_Passenger"){ this->pCanShm->OMS_SeatBeltWarning_Passenger=val;}
	else if(sigName == "OMS_SeatBeltWarning_RL"){ this->pCanShm->OMS_SeatBeltWarning_RL=val;}
	else if(sigName == "OMS_SeatBeltWarning_RM"){ this->pCanShm->OMS_SeatBeltWarning_RM=val;}
	else if(sigName == "OMS_SeatBeltWarning_RR"){ this->pCanShm->OMS_SeatBeltWarning_RR=val;}
	else if(sigName == "OMS_ItemLeft"){ this->pCanShm->OMS_ItemLeft=val;}
	else if(sigName == "OMS_PetLeft"){ this->pCanShm->OMS_PetLeft=val;}
	else if(sigName == "ChildSafeLockCmd_L_Door"){ this->pCanShm->ChildSafeLockCmd_L_Door=val;}
	else if(sigName == "ChildSafeLockCmd_R_Door"){ this->pCanShm->ChildSafeLockCmd_R_Door=val;}
	else if(sigName == "ChildSafeLockFunSet_L_Win"){ this->pCanShm->ChildSafeLockFunSet_L_Win=val;}
	else if(sigName == "ChildSafeLockFunSet_R_Win"){ this->pCanShm->ChildSafeLockFunSet_R_Win=val;}
	else if(sigName == "PLG_MemoryPositionSet"){ this->pCanShm->PLG_MemoryPositionSet=val;}
	else if(sigName == "HU_FLWinPosReq"){ this->pCanShm->HU_FLWinPosReq=val;}
	else if(sigName == "HU_FRWinPosReq"){ this->pCanShm->HU_FRWinPosReq=val;}
	else if(sigName == "HU_RLWinPosReq"){ this->pCanShm->HU_RLWinPosReq=val;}
	else if(sigName == "IncognitoMode"){ this->pCanShm->IncognitoMode=val;}
	else if(sigName == "HU_RRWinPosReq"){ this->pCanShm->HU_RRWinPosReq=val;}
	else if(sigName == "HU_2_Valid"){ this->pCanShm->HU_2_Valid=val;}
	else if(sigName == "Checksum_HU_2"){ this->pCanShm->Checksum_HU_2=val;}
	else if(sigName == "LiveCounter_HU_2"){ this->pCanShm->LiveCounter_HU_2=val;}
	else if(sigName == "WarningCmd_Tired"){ this->pCanShm->WarningCmd_Tired=val;}
	else if(sigName == "WarningCmd_Smoking"){ this->pCanShm->WarningCmd_Smoking=val;}
	else if(sigName == "WarningCmd_Phone"){ this->pCanShm->WarningCmd_Phone=val;}
	else if(sigName == "DSM_MovementCmd"){ this->pCanShm->DSM_MovementCmd=val;}
	else if(sigName == "WorkingSt_DSM"){ this->pCanShm->WorkingSt_DSM=val;}
	else if(sigName == "ErrorSt_DSM"){ this->pCanShm->ErrorSt_DSM=val;}
	else if(sigName == "WarningCmd_Distraction"){ this->pCanShm->WarningCmd_Distraction=val;}
	else if(sigName == "ORM_HorizontalPositionDataSet"){ this->pCanShm->ORM_HorizontalPositionDataSet=val;}
	else if(sigName == "ORM_VerticalPositionDataSet"){ this->pCanShm->ORM_VerticalPositionDataSet=val;}
	else if(sigName == "HU_HCUIndividualModeSet_Accel"){ this->pCanShm->HU_HCUIndividualModeSet_Accel=val;}
	else if(sigName == "HU_HCUIndividualModeSet_SlipEnerRec"){ this->pCanShm->HU_HCUIndividualModeSet_SlipEnerRec=val;}
	else if(sigName == "RemainingDriveDistanceSet"){ this->pCanShm->RemainingDriveDistanceSet=val;}
	else if(sigName == "CruiseSpeedSettingC"){ this->pCanShm->CruiseSpeedSettingC=val;}
	else if(sigName == "SpeedLimitSet"){ this->pCanShm->SpeedLimitSet=val;}
	else if(sigName == "HU_ChargingCmd"){ this->pCanShm->HU_ChargingCmd=val;}
	else if(sigName == "NoReachLimitContinueChargeSet"){ this->pCanShm->NoReachLimitContinueChargeSet=val;}
	else if(sigName == "ChargingHeatSet"){ this->pCanShm->ChargingHeatSet=val;}
	else if(sigName == "ACChargingPortUnlockRequest_HU"){ this->pCanShm->ACChargingPortUnlockRequest_HU=val;}
	else if(sigName == "TempControlButtom"){ this->pCanShm->TempControlButtom=val;}
	else if(sigName == "HU_EngyRecovGradeCmd"){ this->pCanShm->HU_EngyRecovGradeCmd=val;}
	else if(sigName == "HU_EngyRecovFuncReq"){ this->pCanShm->HU_EngyRecovFuncReq=val;}
	else if(sigName == "HU_AirbagReq_Passenger"){ this->pCanShm->HU_AirbagReq_Passenger=val;}
	else if(sigName == "HU_CreepModeCmd"){ this->pCanShm->HU_CreepModeCmd=val;}
	else if(sigName == "HU_HybridModeSet"){ this->pCanShm->HU_HybridModeSet=val;}
	else if(sigName == "NS_SwitchSet"){ this->pCanShm->NS_SwitchSet=val;}
	else if(sigName == "HU_NoiseSimulationFuncReq"){ this->pCanShm->HU_NoiseSimulationFuncReq=val;}
	else if(sigName == "HU_AVHFunctionReq"){ this->pCanShm->HU_AVHFunctionReq=val;}
	else if(sigName == "InstrumentLightSet"){ this->pCanShm->InstrumentLightSet=val;}
	else if(sigName == "InstrucmentModeSwitch"){ this->pCanShm->InstrucmentModeSwitch=val;}
	else if(sigName == "NavChargestationSwitch"){ this->pCanShm->NavChargestationSwitch=val;}
	else if(sigName == "NavCurrRoadType"){ this->pCanShm->NavCurrRoadType=val;}
	else if(sigName == "NavCountryCode"){ this->pCanShm->NavCountryCode=val;}
	else if(sigName == "NavSpeedLimit"){ this->pCanShm->NavSpeedLimit=val;}
	else if(sigName == "NavSpeedLimitStatus"){ this->pCanShm->NavSpeedLimitStatus=val;}
	else if(sigName == "NavSpeedLimitUnits"){ this->pCanShm->NavSpeedLimitUnits=val;}
	else if(sigName == "LanguageSet"){ this->pCanShm->LanguageSet=val;}
	else if(sigName == "PLGHeightReq"){ this->pCanShm->PLGHeightReq=val;}
	else if(sigName == "ScreenPressPosition_X"){ this->pCanShm->ScreenPressPosition_X=val;}
	else if(sigName == "PositionIndividualWriteSet"){ this->pCanShm->PositionIndividualWriteSet=val;}
	else if(sigName == "ORMPositionWriteSet"){ this->pCanShm->ORMPositionWriteSet=val;}
	else if(sigName == "ScreenPressPosition_Y"){ this->pCanShm->ScreenPressPosition_Y=val;}
	else if(sigName == "AVS_TouchEventType"){ this->pCanShm->AVS_TouchEventType=val;}
	else if(sigName == "AVSSt"){ this->pCanShm->AVSSt=val;}
	else if(sigName == "AVSViewtype"){ this->pCanShm->AVSViewtype=val;}
	else if(sigName == "AVSViewMode"){ this->pCanShm->AVSViewMode=val;}
	else if(sigName == "LanguageTypeSt_AVS"){ this->pCanShm->LanguageTypeSt_AVS=val;}
	else if(sigName == "AVSErrorSt"){ this->pCanShm->AVSErrorSt=val;}
	else if(sigName == "AVSCameraErrorSt_Front"){ this->pCanShm->AVSCameraErrorSt_Front=val;}
	else if(sigName == "AVSCameraErrorSt_Rear"){ this->pCanShm->AVSCameraErrorSt_Rear=val;}
	else if(sigName == "AVSCameraErrorSt_Left"){ this->pCanShm->AVSCameraErrorSt_Left=val;}
	else if(sigName == "AVSCameraErrorSt_Right"){ this->pCanShm->AVSCameraErrorSt_Right=val;}
	else if(sigName == "DynamicPGSSt_AVS"){ this->pCanShm->DynamicPGSSt_AVS=val;}
	else if(sigName == "MODSt_AVS"){ this->pCanShm->MODSt_AVS=val;}
	else if(sigName == "MODWarning_Front"){ this->pCanShm->MODWarning_Front=val;}
	else if(sigName == "MODWarning_Rear"){ this->pCanShm->MODWarning_Rear=val;}
	else if(sigName == "AVSTurnLightFollowupFunctionSt"){ this->pCanShm->AVSTurnLightFollowupFunctionSt=val;}
	else if(sigName == "SwitchScreenRequest_AVS"){ this->pCanShm->SwitchScreenRequest_AVS=val;}
	else if(sigName == "AVSCameraBlockageSt_Front"){ this->pCanShm->AVSCameraBlockageSt_Front=val;}
	else if(sigName == "AVSCameraBlockageSt_Rear"){ this->pCanShm->AVSCameraBlockageSt_Rear=val;}
	else if(sigName == "AVSCameraBlockageSt_Left"){ this->pCanShm->AVSCameraBlockageSt_Left=val;}
	else if(sigName == "AVSCameraBlockageSt_Right"){ this->pCanShm->AVSCameraBlockageSt_Right=val;}
	else if(sigName == "BlindSpotFilledFunctionInd"){ this->pCanShm->BlindSpotFilledFunctionInd=val;}
	else if(sigName == "FoundSlotBuzzerTip"){ this->pCanShm->FoundSlotBuzzerTip=val;}
	else if(sigName == "AVS_PDWarning_Front"){ this->pCanShm->AVS_PDWarning_Front=val;}
	else if(sigName == "AVS_PDWarning_Rear"){ this->pCanShm->AVS_PDWarning_Rear=val;}
	else if(sigName == "AVS_AbnormalTip"){ this->pCanShm->AVS_AbnormalTip=val;}
	else if(sigName == "OverspeedAlarmValueSet"){ this->pCanShm->OverspeedAlarmValueSet=val;}
	else if(sigName == "OutsideRearMirrorPosReq"){ this->pCanShm->OutsideRearMirrorPosReq=val;}
	else if(sigName == "IgnitionOffButton"){ this->pCanShm->IgnitionOffButton=val;}
	else if(sigName == "HU_FLseatHeatLevelSet"){ this->pCanShm->HU_FLseatHeatLevelSet=val;}
	else if(sigName == "OutsideRearMirrorSelect"){ this->pCanShm->OutsideRearMirrorSelect=val;}
	else if(sigName == "HU_FRseatHeatLevelSet"){ this->pCanShm->HU_FRseatHeatLevelSet=val;}
	else if(sigName == "ECALLconfirmReq"){ this->pCanShm->ECALLconfirmReq=val;}
	else if(sigName == "HU_FLseatVentLevelSet"){ this->pCanShm->HU_FLseatVentLevelSet=val;}
	else if(sigName == "HU_FRseatVentLevelSet"){ this->pCanShm->HU_FRseatVentLevelSet=val;}
	else if(sigName == "BlueToothPhoneSt"){ this->pCanShm->BlueToothPhoneSt=val;}
	else if(sigName == "BlueToothPhoneACReduceSet"){ this->pCanShm->BlueToothPhoneACReduceSet=val;}
	else if(sigName == "AntiTheftTrigger"){ this->pCanShm->AntiTheftTrigger=val;}
	else if(sigName == "OutsideRearMirrorHeatReq"){ this->pCanShm->OutsideRearMirrorHeatReq=val;}
	else if(sigName == "OutsideRearMirrorFoldReq"){ this->pCanShm->OutsideRearMirrorFoldReq=val;}
	else if(sigName == "RepairWiperFunctionReq"){ this->pCanShm->RepairWiperFunctionReq=val;}
	else if(sigName == "DriveDistanceReset"){ this->pCanShm->DriveDistanceReset=val;}
	else if(sigName == "Assign_Ctrl"){ this->pCanShm->Assign_Ctrl=val;}
	else if(sigName == "DaytimeRunningLi8FuncReq"){ this->pCanShm->DaytimeRunningLi8FuncReq=val;}
	else if(sigName == "CountIDSelect"){ this->pCanShm->CountIDSelect=val;}
	else if(sigName == "NavDistancetoCharge"){ this->pCanShm->NavDistancetoCharge=val;}
	else if(sigName == "FRSeatSmartHeatSet"){ this->pCanShm->FRSeatSmartHeatSet=val;}
	else if(sigName == "FLSeatUserDefinePosMemorizeSet"){ this->pCanShm->FLSeatUserDefinePosMemorizeSet=val;}
	else if(sigName == "FRSeatUserDefinePosMemorizeSet"){ this->pCanShm->FRSeatUserDefinePosMemorizeSet=val;}
	else if(sigName == "HU_RLseatHeatLevelSet"){ this->pCanShm->HU_RLseatHeatLevelSet=val;}
	else if(sigName == "HU_RRseatHeatLevelSet"){ this->pCanShm->HU_RRseatHeatLevelSet=val;}
	else if(sigName == "LeaveCarPosTriggerConditionSet"){ this->pCanShm->LeaveCarPosTriggerConditionSet=val;}
	else if(sigName == "HU_RLseatVentLevelSet"){ this->pCanShm->HU_RLseatVentLevelSet=val;}
	else if(sigName == "HU_RRseatVentLevelSet"){ this->pCanShm->HU_RRseatVentLevelSet=val;}
	else if(sigName == "PSCUCountIDSelect"){ this->pCanShm->PSCUCountIDSelect=val;}
	else if(sigName == "ElectricSuctionDoorFunSet_FL"){ this->pCanShm->ElectricSuctionDoorFunSet_FL=val;}
	else if(sigName == "ElectricSuctionDoorFunSet_RL"){ this->pCanShm->ElectricSuctionDoorFunSet_RL=val;}
	else if(sigName == "ElectricSuctionDoorFunSet_FR"){ this->pCanShm->ElectricSuctionDoorFunSet_FR=val;}
	else if(sigName == "ElectricSuctionDoorFunSet_RR"){ this->pCanShm->ElectricSuctionDoorFunSet_RR=val;}
	else if(sigName == "CurPosDriverSeatLengthMotorSet"){ this->pCanShm->CurPosDriverSeatLengthMotorSet=val;}
	else if(sigName == "DriverSeatLumbarUpReq"){ this->pCanShm->DriverSeatLumbarUpReq=val;}
	else if(sigName == "CurPosDriverSeatHeightMotorSet"){ this->pCanShm->CurPosDriverSeatHeightMotorSet=val;}
	else if(sigName == "DriverSeatLumbarDownReq"){ this->pCanShm->DriverSeatLumbarDownReq=val;}
	else if(sigName == "CurPosDriverSeatReclineMotorSet"){ this->pCanShm->CurPosDriverSeatReclineMotorSet=val;}
	else if(sigName == "DriverSeatLumbarForwardReq"){ this->pCanShm->DriverSeatLumbarForwardReq=val;}
	else if(sigName == "CurPosDriverSeatCushionMotorSet"){ this->pCanShm->CurPosDriverSeatCushionMotorSet=val;}
	else if(sigName == "DriverSeatLumbarBackwardReq"){ this->pCanShm->DriverSeatLumbarBackwardReq=val;}
	else if(sigName == "DriverSeatLengthMotorPosWrite"){ this->pCanShm->DriverSeatLengthMotorPosWrite=val;}
	else if(sigName == "DriverSeatHeigthMotorPosWrite"){ this->pCanShm->DriverSeatHeigthMotorPosWrite=val;}
	else if(sigName == "CurPosPassengerSeatLengthMotorSet"){ this->pCanShm->CurPosPassengerSeatLengthMotorSet=val;}
	else if(sigName == "PassengerSeatLumbarUpReq"){ this->pCanShm->PassengerSeatLumbarUpReq=val;}
	else if(sigName == "CurPosPassengerSeatHeightMotorSet"){ this->pCanShm->CurPosPassengerSeatHeightMotorSet=val;}
	else if(sigName == "PassengerSeatLumbarDownReq"){ this->pCanShm->PassengerSeatLumbarDownReq=val;}
	else if(sigName == "CurPosPassengerSeatReclineMotorSet"){ this->pCanShm->CurPosPassengerSeatReclineMotorSet=val;}
	else if(sigName == "PassengerSeatLumbarForwardReq"){ this->pCanShm->PassengerSeatLumbarForwardReq=val;}
	else if(sigName == "CurPosPassengerSeatLegUpDownMotorSet"){ this->pCanShm->CurPosPassengerSeatLegUpDownMotorSet=val;}
	else if(sigName == "PassengerSeatLumbarBackwardReq"){ this->pCanShm->PassengerSeatLumbarBackwardReq=val;}
	else if(sigName == "DSCUPosUpdateReq"){ this->pCanShm->DSCUPosUpdateReq=val;}
	else if(sigName == "DSCUMemorizePosSet"){ this->pCanShm->DSCUMemorizePosSet=val;}
	else if(sigName == "PSCUMemorizePosSet"){ this->pCanShm->PSCUMemorizePosSet=val;}
	else if(sigName == "DriverPosTriggerConditionSet"){ this->pCanShm->DriverPosTriggerConditionSet=val;}
	else if(sigName == "DSCUPositionReq"){ this->pCanShm->DSCUPositionReq=val;}
	else if(sigName == "PSCUPositionReq"){ this->pCanShm->PSCUPositionReq=val;}
	else if(sigName == "HU_DischargeLimitSet"){ this->pCanShm->HU_DischargeLimitSet=val;}
	else if(sigName == "HU_ChargeLimitSet"){ this->pCanShm->HU_ChargeLimitSet=val;}
	else if(sigName == "HU_3_Valid"){ this->pCanShm->HU_3_Valid=val;}
	else if(sigName == "Checksum_HU_3"){ this->pCanShm->Checksum_HU_3=val;}
	else if(sigName == "LiveCounter_HU_3"){ this->pCanShm->LiveCounter_HU_3=val;}
	else if(sigName == "Driver_L_HorizontalPos_Req"){ this->pCanShm->Driver_L_HorizontalPos_Req=val;}
	else if(sigName == "Driver_L_VerticalPos_Req"){ this->pCanShm->Driver_L_VerticalPos_Req=val;}
	else if(sigName == "Driver_R_HorizontalPos_Req"){ this->pCanShm->Driver_R_HorizontalPos_Req=val;}
	else if(sigName == "Driver_R_VerticalPos_Req"){ this->pCanShm->Driver_R_VerticalPos_Req=val;}
	else if(sigName == "Passenger_L_HorizontalPos_Req"){ this->pCanShm->Passenger_L_HorizontalPos_Req=val;}
	else if(sigName == "Passenger_L_VerticalPos_Req"){ this->pCanShm->Passenger_L_VerticalPos_Req=val;}
	else if(sigName == "Passenger_R_HorizontalPos_Req"){ this->pCanShm->Passenger_R_HorizontalPos_Req=val;}
	else if(sigName == "Passenger_R_VerticalPos_Req"){ this->pCanShm->Passenger_R_VerticalPos_Req=val;}
	else if(sigName == "Driver_BlowMode_Req"){ this->pCanShm->Driver_BlowMode_Req=val;}
	else if(sigName == "Passenger_BlowMode_Req"){ this->pCanShm->Passenger_BlowMode_Req=val;}
	else if(sigName == "Driver_L_OutletOpenCloseReq"){ this->pCanShm->Driver_L_OutletOpenCloseReq=val;}
	else if(sigName == "Driver_R_OutletOpenCloseReq"){ this->pCanShm->Driver_R_OutletOpenCloseReq=val;}
	else if(sigName == "Passenger_L_OutletOpenCloseReq"){ this->pCanShm->Passenger_L_OutletOpenCloseReq=val;}
	else if(sigName == "Passenger_R_OutletOpenCloseReq"){ this->pCanShm->Passenger_R_OutletOpenCloseReq=val;}
	else if(sigName == "IVI_TotalPowerConsumption"){ this->pCanShm->IVI_TotalPowerConsumption=val;}
	else if(sigName == "IBC_Diag_Req_Valid"){ this->pCanShm->IBC_Diag_Req_Valid=val;}
	else if(sigName == "IBC_Phy_Req_Data"){ this->pCanShm->IBC_Phy_Req_Data=val;}
	else if(sigName == "IBC_Diag_Resp_Valid"){ this->pCanShm->IBC_Diag_Resp_Valid=val;}
	else if(sigName == "IBC_Phy_Resp_Data"){ this->pCanShm->IBC_Phy_Resp_Data=val;}
	else if(sigName == "IC_1_Valid"){ this->pCanShm->IC_1_Valid=val;}
	else if(sigName == "Checksum_IC_1"){ this->pCanShm->Checksum_IC_1=val;}
	else if(sigName == "LiveCounter_IC_1"){ this->pCanShm->LiveCounter_IC_1=val;}
	else if(sigName == "FuelValue"){ this->pCanShm->FuelValue=val;}
	else if(sigName == "FuelValue_unfiler"){ this->pCanShm->FuelValue_unfiler=val;}
	else if(sigName == "FuelValue_ShortGrould_ErrorSt"){ this->pCanShm->FuelValue_ShortGrould_ErrorSt=val;}
	else if(sigName == "FuelValue_ShortPower_ErrorSt"){ this->pCanShm->FuelValue_ShortPower_ErrorSt=val;}
	else if(sigName == "FuelValue_OverRange_ErrorSt"){ this->pCanShm->FuelValue_OverRange_ErrorSt=val;}
	else if(sigName == "FuelLevelWarning"){ this->pCanShm->FuelLevelWarning=val;}
	else if(sigName == "FuelLevel"){ this->pCanShm->FuelLevel=val;}
	else if(sigName == "LongTimeFuelConsumption"){ this->pCanShm->LongTimeFuelConsumption=val;}
	else if(sigName == "TimingChargeRequest"){ this->pCanShm->TimingChargeRequest=val;}
	else if(sigName == "ShortTimeFuelConsumption"){ this->pCanShm->ShortTimeFuelConsumption=val;}
	else if(sigName == "OverspeedAlarmValueSt"){ this->pCanShm->OverspeedAlarmValueSt=val;}
	else if(sigName == "System_ErrorSt"){ this->pCanShm->System_ErrorSt=val;}
	else if(sigName == "ClockDisplayFormatSt"){ this->pCanShm->ClockDisplayFormatSt=val;}
	else if(sigName == "ClockSynSt"){ this->pCanShm->ClockSynSt=val;}
	else if(sigName == "Check_ACCmessage"){ this->pCanShm->Check_ACCmessage=val;}
	else if(sigName == "HandParkingBrakeSt"){ this->pCanShm->HandParkingBrakeSt=val;}
	else if(sigName == "Response_ASLdriver"){ this->pCanShm->Response_ASLdriver=val;}
	else if(sigName == "OdometerValue"){ this->pCanShm->OdometerValue=val;}
	else if(sigName == "AverageSpeed"){ this->pCanShm->AverageSpeed=val;}
	else if(sigName == "RemainOdometer"){ this->pCanShm->RemainOdometer=val;}
	else if(sigName == "MaintenanceOdometer"){ this->pCanShm->MaintenanceOdometer=val;}
	else if(sigName == "MaintainceIndication"){ this->pCanShm->MaintainceIndication=val;}
	else if(sigName == "EngineCoolantOverTempWarning"){ this->pCanShm->EngineCoolantOverTempWarning=val;}
	else if(sigName == "EngineOilPressure"){ this->pCanShm->EngineOilPressure=val;}
	else if(sigName == "BrakeLiquidWarning"){ this->pCanShm->BrakeLiquidWarning=val;}
	else if(sigName == "LeaveCarItemRemindInd"){ this->pCanShm->LeaveCarItemRemindInd=val;}
	else if(sigName == "Preemptive_Ctrl"){ this->pCanShm->Preemptive_Ctrl=val;}
	else if(sigName == "RearBeltWarningFunctionSt"){ this->pCanShm->RearBeltWarningFunctionSt=val;}
	else if(sigName == "OdometerValue_HEV"){ this->pCanShm->OdometerValue_HEV=val;}
	else if(sigName == "IC_2_Valid"){ this->pCanShm->IC_2_Valid=val;}
	else if(sigName == "Checksum_IC_2"){ this->pCanShm->Checksum_IC_2=val;}
	else if(sigName == "LiveCounter_IC_2"){ this->pCanShm->LiveCounter_IC_2=val;}
	else if(sigName == "AverageSpeedA"){ this->pCanShm->AverageSpeedA=val;}
	else if(sigName == "AverageSpeedB"){ this->pCanShm->AverageSpeedB=val;}
	else if(sigName == "AverageSpeedC"){ this->pCanShm->AverageSpeedC=val;}
	else if(sigName == "ShortPowerConsumption"){ this->pCanShm->ShortPowerConsumption=val;}
	else if(sigName == "ShortOdometerA"){ this->pCanShm->ShortOdometerA=val;}
	else if(sigName == "ShortOdometerB"){ this->pCanShm->ShortOdometerB=val;}
	else if(sigName == "IC_AveragePowerConsumptionD"){ this->pCanShm->IC_AveragePowerConsumptionD=val;}
	else if(sigName == "IC_AveragePowerConsumptionA"){ this->pCanShm->IC_AveragePowerConsumptionA=val;}
	else if(sigName == "IC_AveragePowerConsumptionB"){ this->pCanShm->IC_AveragePowerConsumptionB=val;}
	else if(sigName == "IC_AveragePowerConsumptionC"){ this->pCanShm->IC_AveragePowerConsumptionC=val;}
	else if(sigName == "DriveTimeA"){ this->pCanShm->DriveTimeA=val;}
	else if(sigName == "DriveTimeB"){ this->pCanShm->DriveTimeB=val;}
	else if(sigName == "SubscribeTimingCharSetResult1"){ this->pCanShm->SubscribeTimingCharSetResult1=val;}
	else if(sigName == "SubscribeTimingCharSet1_IC"){ this->pCanShm->SubscribeTimingCharSet1_IC=val;}
	else if(sigName == "HourInfo_SubscribeStart1_IC"){ this->pCanShm->HourInfo_SubscribeStart1_IC=val;}
	else if(sigName == "MinuteInfo_SubscribeStart1_IC"){ this->pCanShm->MinuteInfo_SubscribeStart1_IC=val;}
	else if(sigName == "HourInfo_SubscribeStop1_IC"){ this->pCanShm->HourInfo_SubscribeStop1_IC=val;}
	else if(sigName == "MinuteInfo_SubscribeStop1_IC"){ this->pCanShm->MinuteInfo_SubscribeStop1_IC=val;}
	else if(sigName == "LCDBackLightModeSt"){ this->pCanShm->LCDBackLightModeSt=val;}
	else if(sigName == "LCDBackLightBrightnessSt"){ this->pCanShm->LCDBackLightBrightnessSt=val;}
	else if(sigName == "SoundSwitchReq_IC"){ this->pCanShm->SoundSwitchReq_IC=val;}
	else if(sigName == "AverageSpeedD"){ this->pCanShm->AverageSpeedD=val;}
	else if(sigName == "DriveTimeD"){ this->pCanShm->DriveTimeD=val;}
	else if(sigName == "ShortOdometerD"){ this->pCanShm->ShortOdometerD=val;}
	else if(sigName == "DriveTimeC"){ this->pCanShm->DriveTimeC=val;}
	else if(sigName == "ShortOdometerC"){ this->pCanShm->ShortOdometerC=val;}
	else if(sigName == "IC_AverageFuelConsumptionA"){ this->pCanShm->IC_AverageFuelConsumptionA=val;}
	else if(sigName == "IC_AverageFuelConsumptionB"){ this->pCanShm->IC_AverageFuelConsumptionB=val;}
	else if(sigName == "IC_AverageFuelConsumptionC"){ this->pCanShm->IC_AverageFuelConsumptionC=val;}
	else if(sigName == "IC_AverageFuelConsumptionD"){ this->pCanShm->IC_AverageFuelConsumptionD=val;}
	else if(sigName == "IC_3_Valid"){ this->pCanShm->IC_3_Valid=val;}
	else if(sigName == "YearInfo"){ this->pCanShm->YearInfo=val;}
	else if(sigName == "MonthInfo"){ this->pCanShm->MonthInfo=val;}
	else if(sigName == "DayInfo"){ this->pCanShm->DayInfo=val;}
	else if(sigName == "HourInfo"){ this->pCanShm->HourInfo=val;}
	else if(sigName == "MinuteInfo"){ this->pCanShm->MinuteInfo=val;}
	else if(sigName == "SecondInfo"){ this->pCanShm->SecondInfo=val;}
	else if(sigName == "IC_DrivePowerConsumptionA"){ this->pCanShm->IC_DrivePowerConsumptionA=val;}
	else if(sigName == "IC_DrivePowerConsumptionB"){ this->pCanShm->IC_DrivePowerConsumptionB=val;}
	else if(sigName == "IC_DrivePowerConsumptionC"){ this->pCanShm->IC_DrivePowerConsumptionC=val;}
	else if(sigName == "IC_ACPowerConsumptionA"){ this->pCanShm->IC_ACPowerConsumptionA=val;}
	else if(sigName == "IC_ACPowerConsumptionB"){ this->pCanShm->IC_ACPowerConsumptionB=val;}
	else if(sigName == "IC_ACPowerConsumptionC"){ this->pCanShm->IC_ACPowerConsumptionC=val;}
	else if(sigName == "IC_DischargePowerConsumptionA"){ this->pCanShm->IC_DischargePowerConsumptionA=val;}
	else if(sigName == "IC_DischargePowerConsumptionB"){ this->pCanShm->IC_DischargePowerConsumptionB=val;}
	else if(sigName == "IC_DischargePowerConsumptionC"){ this->pCanShm->IC_DischargePowerConsumptionC=val;}
	else if(sigName == "IC_OtherPowerConsumptionA"){ this->pCanShm->IC_OtherPowerConsumptionA=val;}
	else if(sigName == "IC_OtherPowerConsumptionB"){ this->pCanShm->IC_OtherPowerConsumptionB=val;}
	else if(sigName == "IC_OtherPowerConsumptionC"){ this->pCanShm->IC_OtherPowerConsumptionC=val;}
	else if(sigName == "IC_4_Valid"){ this->pCanShm->IC_4_Valid=val;}
	else if(sigName == "Checksum_IC_4"){ this->pCanShm->Checksum_IC_4=val;}
	else if(sigName == "LiveCounter_IC_4"){ this->pCanShm->LiveCounter_IC_4=val;}
	else if(sigName == "IndicationSpeedIC"){ this->pCanShm->IndicationSpeedIC=val;}
	else if(sigName == "IFC_Diag_Req_Valid"){ this->pCanShm->IFC_Diag_Req_Valid=val;}
	else if(sigName == "IFC_Phy_Req_Data"){ this->pCanShm->IFC_Phy_Req_Data=val;}
	else if(sigName == "IFC_Diag_Resp_Valid"){ this->pCanShm->IFC_Diag_Resp_Valid=val;}
	else if(sigName == "IFC_Phy_Resp_Data"){ this->pCanShm->IFC_Phy_Resp_Data=val;}
	else if(sigName == "IVI_Diag_Req_Valid"){ this->pCanShm->IVI_Diag_Req_Valid=val;}
	else if(sigName == "IVI_Phy_Req_Data"){ this->pCanShm->IVI_Phy_Req_Data=val;}
	else if(sigName == "IVI_Diag_Resp_Valid"){ this->pCanShm->IVI_Diag_Resp_Valid=val;}
	else if(sigName == "IVI_Phy_Resp_Data"){ this->pCanShm->IVI_Phy_Resp_Data=val;}
	else if(sigName == "IVI_indentify_Valid"){ this->pCanShm->IVI_indentify_Valid=val;}
	else if(sigName == "MessageType_IVI_GW"){ this->pCanShm->MessageType_IVI_GW=val;}
	else if(sigName == "IdentifyReq_IVI_GW"){ this->pCanShm->IdentifyReq_IVI_GW=val;}
	else if(sigName == "Key_IVI_GW"){ this->pCanShm->Key_IVI_GW=val;}
	else if(sigName == "LCDA_1_Valid"){ this->pCanShm->LCDA_1_Valid=val;}
	else if(sigName == "WorkingSt_LCDA"){ this->pCanShm->WorkingSt_LCDA=val;}
	else if(sigName == "ErrorSt_LCDA"){ this->pCanShm->ErrorSt_LCDA=val;}
	else if(sigName == "WarningCmd_LCDA_Left"){ this->pCanShm->WarningCmd_LCDA_Left=val;}
	else if(sigName == "WarningCmd_LCDA_Right"){ this->pCanShm->WarningCmd_LCDA_Right=val;}
	else if(sigName == "RCTA_st"){ this->pCanShm->RCTA_st=val;}
	else if(sigName == "RCW_st"){ this->pCanShm->RCW_st=val;}
	else if(sigName == "WarningCmd_RCTA_left"){ this->pCanShm->WarningCmd_RCTA_left=val;}
	else if(sigName == "BuzzerCmd_RCTA_Left"){ this->pCanShm->BuzzerCmd_RCTA_Left=val;}
	else if(sigName == "WarningCmd_RCTA_Right"){ this->pCanShm->WarningCmd_RCTA_Right=val;}
	else if(sigName == "BuzzerCmd_RCTA_Right"){ this->pCanShm->BuzzerCmd_RCTA_Right=val;}
	else if(sigName == "CollisionWarningCmd_Rear"){ this->pCanShm->CollisionWarningCmd_Rear=val;}
	else if(sigName == "WarningLightBrightnessLevel"){ this->pCanShm->WarningLightBrightnessLevel=val;}
	else if(sigName == "WarningCmd_DOW_Left"){ this->pCanShm->WarningCmd_DOW_Left=val;}
	else if(sigName == "WarningCmd_DOW_Right"){ this->pCanShm->WarningCmd_DOW_Right=val;}
	else if(sigName == "DOW_St"){ this->pCanShm->DOW_St=val;}
	else if(sigName == "BuzzerCmd_DOW_FL"){ this->pCanShm->BuzzerCmd_DOW_FL=val;}
	else if(sigName == "BuzzerCmd_DOW_FR"){ this->pCanShm->BuzzerCmd_DOW_FR=val;}
	else if(sigName == "BuzzerCmd_DOW_RL"){ this->pCanShm->BuzzerCmd_DOW_RL=val;}
	else if(sigName == "BuzzerCmd_DOW_RR"){ this->pCanShm->BuzzerCmd_DOW_RR=val;}
	else if(sigName == "BuzzerSpeechSoundsCmd_DOW_FL"){ this->pCanShm->BuzzerSpeechSoundsCmd_DOW_FL=val;}
	else if(sigName == "BuzzerSpeechSoundsCmd_DOW_FR"){ this->pCanShm->BuzzerSpeechSoundsCmd_DOW_FR=val;}
	else if(sigName == "BuzzerSpeechSoundsCmd_DOW_RL"){ this->pCanShm->BuzzerSpeechSoundsCmd_DOW_RL=val;}
	else if(sigName == "BuzzerSpeechSoundsCmd_DOW_RR"){ this->pCanShm->BuzzerSpeechSoundsCmd_DOW_RR=val;}
	else if(sigName == "DOWSpeechSounds_St"){ this->pCanShm->DOWSpeechSounds_St=val;}
	else if(sigName == "LCDABliSts"){ this->pCanShm->LCDABliSts=val;}
	else if(sigName == "CalibrationSt_LCDA"){ this->pCanShm->CalibrationSt_LCDA=val;}
	else if(sigName == "LCDASBliSts_LCDA"){ this->pCanShm->LCDASBliSts_LCDA=val;}
	else if(sigName == "CalibrationSt_LCDAS_LCDA"){ this->pCanShm->CalibrationSt_LCDAS_LCDA=val;}
	else if(sigName == "LCW_BSD_St"){ this->pCanShm->LCW_BSD_St=val;}
	else if(sigName == "WarningCmd_RCTB_Left"){ this->pCanShm->WarningCmd_RCTB_Left=val;}
	else if(sigName == "BuzzerCmd_RCTB_Left"){ this->pCanShm->BuzzerCmd_RCTB_Left=val;}
	else if(sigName == "WarningCmd_RCTB_Right"){ this->pCanShm->WarningCmd_RCTB_Right=val;}
	else if(sigName == "BuzzerCmd_RCTB_Right"){ this->pCanShm->BuzzerCmd_RCTB_Right=val;}
	else if(sigName == "LCDAM_Diag_Req_Valid"){ this->pCanShm->LCDAM_Diag_Req_Valid=val;}
	else if(sigName == "LCDAM_Phy_Req_Data"){ this->pCanShm->LCDAM_Phy_Req_Data=val;}
	else if(sigName == "LCDAM_Diag_Resp_Valid"){ this->pCanShm->LCDAM_Diag_Resp_Valid=val;}
	else if(sigName == "LCDAM_Phy_Resp_Data"){ this->pCanShm->LCDAM_Phy_Resp_Data=val;}
	else if(sigName == "LCDAS_Diag_Req_Valid"){ this->pCanShm->LCDAS_Diag_Req_Valid=val;}
	else if(sigName == "LCDAS_Phy_Req_Data"){ this->pCanShm->LCDAS_Phy_Req_Data=val;}
	else if(sigName == "LCDAS_Diag_Resp_Valid"){ this->pCanShm->LCDAS_Diag_Resp_Valid=val;}
	else if(sigName == "LCDAS_Phy_Resp_Data"){ this->pCanShm->LCDAS_Phy_Resp_Data=val;}
	else if(sigName == "MCU1_1_Valid"){ this->pCanShm->MCU1_1_Valid=val;}
	else if(sigName == "Checksum_MCU_1"){ this->pCanShm->Checksum_MCU_1=val;}
	else if(sigName == "LiveCounter_MCU_1"){ this->pCanShm->LiveCounter_MCU_1=val;}
	else if(sigName == "MCU1_TMSpeed"){ this->pCanShm->MCU1_TMSpeed=val;}
	else if(sigName == "MCU1_ActTMTorque"){ this->pCanShm->MCU1_ActTMTorque=val;}
	else if(sigName == "MCU1_TMCapacitanceVoltage"){ this->pCanShm->MCU1_TMCapacitanceVoltage=val;}
	else if(sigName == "MCU1_TMStatus"){ this->pCanShm->MCU1_TMStatus=val;}
	else if(sigName == "MCU1_TMErrorStatus"){ this->pCanShm->MCU1_TMErrorStatus=val;}
	else if(sigName == "MCU1_RapidDischargeAllow"){ this->pCanShm->MCU1_RapidDischargeAllow=val;}
	else if(sigName == "MCU1_TMShutdownAllow"){ this->pCanShm->MCU1_TMShutdownAllow=val;}
	else if(sigName == "MCU1_PWM_TM"){ this->pCanShm->MCU1_PWM_TM=val;}
	else if(sigName == "MCU1_TM_MAMTorque"){ this->pCanShm->MCU1_TM_MAMTorque=val;}
	else if(sigName == "MCU1_TM_MAGTorque"){ this->pCanShm->MCU1_TM_MAGTorque=val;}
	else if(sigName == "MCU1_RefTMTorque"){ this->pCanShm->MCU1_RefTMTorque=val;}
	else if(sigName == "MCU1_2_Valid"){ this->pCanShm->MCU1_2_Valid=val;}
	else if(sigName == "MCU1_InverterTemperature"){ this->pCanShm->MCU1_InverterTemperature=val;}
	else if(sigName == "MCU1_TMTemperature"){ this->pCanShm->MCU1_TMTemperature=val;}
	else if(sigName == "MCU1_3_Valid"){ this->pCanShm->MCU1_3_Valid=val;}
	else if(sigName == "MCU3_PhaseOvercurrentFault"){ this->pCanShm->MCU3_PhaseOvercurrentFault=val;}
	else if(sigName == "MCU_Diag_Req_Valid"){ this->pCanShm->MCU_Diag_Req_Valid=val;}
	else if(sigName == "MCU_Phy_Req_Data"){ this->pCanShm->MCU_Phy_Req_Data=val;}
	else if(sigName == "MCU_Diag_Resp_Valid"){ this->pCanShm->MCU_Diag_Resp_Valid=val;}
	else if(sigName == "MCU_Phy_Resp_Data"){ this->pCanShm->MCU_Phy_Resp_Data=val;}
	else if(sigName == "NM_ADC_Valid"){ this->pCanShm->NM_ADC_Valid=val;}
	else if(sigName == "ADC_SourceNodeIdentifier"){ this->pCanShm->ADC_SourceNodeIdentifier=val;}
	else if(sigName == "ADC_ControlBitVector"){ this->pCanShm->ADC_ControlBitVector=val;}
	else if(sigName == "ADC_WakeUpReason"){ this->pCanShm->ADC_WakeUpReason=val;}
	else if(sigName == "ADC_StayAwakeReason"){ this->pCanShm->ADC_StayAwakeReason=val;}
	else if(sigName == "NM_AMP_Valid"){ this->pCanShm->NM_AMP_Valid=val;}
	else if(sigName == "AMP_SourceNodeIdentifie"){ this->pCanShm->AMP_SourceNodeIdentifie=val;}
	else if(sigName == "AMP_ControlBitVector"){ this->pCanShm->AMP_ControlBitVector=val;}
	else if(sigName == "AMP_WakeUpReason"){ this->pCanShm->AMP_WakeUpReason=val;}
	else if(sigName == "AMP_StayAwakeReason"){ this->pCanShm->AMP_StayAwakeReason=val;}
	else if(sigName == "NM_BCM_Valid"){ this->pCanShm->NM_BCM_Valid=val;}
	else if(sigName == "BCM_SourceNodeIdentifie"){ this->pCanShm->BCM_SourceNodeIdentifie=val;}
	else if(sigName == "BCM_ControlBitVector"){ this->pCanShm->BCM_ControlBitVector=val;}
	else if(sigName == "BCM_WakeUpReason"){ this->pCanShm->BCM_WakeUpReason=val;}
	else if(sigName == "BCM_StayAwakeReason"){ this->pCanShm->BCM_StayAwakeReason=val;}
	else if(sigName == "NM_BLE_Valid"){ this->pCanShm->NM_BLE_Valid=val;}
	else if(sigName == "BLE_SourceNodeIdentifie"){ this->pCanShm->BLE_SourceNodeIdentifie=val;}
	else if(sigName == "BLE_ControlBitVector"){ this->pCanShm->BLE_ControlBitVector=val;}
	else if(sigName == "BLE_WakeUpReason"){ this->pCanShm->BLE_WakeUpReason=val;}
	else if(sigName == "BLE_StayAwakeReason"){ this->pCanShm->BLE_StayAwakeReason=val;}
	else if(sigName == "NM_BMS_Valid"){ this->pCanShm->NM_BMS_Valid=val;}
	else if(sigName == "BMS_SourceNodeIdentifier"){ this->pCanShm->BMS_SourceNodeIdentifier=val;}
	else if(sigName == "BMS_ControlBitVector"){ this->pCanShm->BMS_ControlBitVector=val;}
	else if(sigName == "BMS_WakeUpReason"){ this->pCanShm->BMS_WakeUpReason=val;}
	else if(sigName == "BMS_StayAwakeReason"){ this->pCanShm->BMS_StayAwakeReason=val;}
	else if(sigName == "NM_CR_RL_Valid"){ this->pCanShm->NM_CR_RL_Valid=val;}
	else if(sigName == "CR_RL_SourceNodeIdentifie"){ this->pCanShm->CR_RL_SourceNodeIdentifie=val;}
	else if(sigName == "CR_RL_ControlBitVector"){ this->pCanShm->CR_RL_ControlBitVector=val;}
	else if(sigName == "CR_RL_WakeUpReason"){ this->pCanShm->CR_RL_WakeUpReason=val;}
	else if(sigName == "CR_RL_StayAwakeReason"){ this->pCanShm->CR_RL_StayAwakeReason=val;}
	else if(sigName == "NM_CR_RR_Valid"){ this->pCanShm->NM_CR_RR_Valid=val;}
	else if(sigName == "CR_RR_SourceNodeIdentifie"){ this->pCanShm->CR_RR_SourceNodeIdentifie=val;}
	else if(sigName == "CR_RR_ControlBitVector"){ this->pCanShm->CR_RR_ControlBitVector=val;}
	else if(sigName == "CR_RR_WakeUpReason"){ this->pCanShm->CR_RR_WakeUpReason=val;}
	else if(sigName == "CR_RR_StayAwakeReason"){ this->pCanShm->CR_RR_StayAwakeReason=val;}
	else if(sigName == "NM_DCDC_Valid"){ this->pCanShm->NM_DCDC_Valid=val;}
	else if(sigName == "DCDC_SourceNodeIdentifier"){ this->pCanShm->DCDC_SourceNodeIdentifier=val;}
	else if(sigName == "DCDC_ControlBitVector"){ this->pCanShm->DCDC_ControlBitVector=val;}
	else if(sigName == "DCDC_WakeUpReason"){ this->pCanShm->DCDC_WakeUpReason=val;}
	else if(sigName == "DCDC_StayAwakeReason"){ this->pCanShm->DCDC_StayAwakeReason=val;}
	else if(sigName == "NM_DSCU_Valid"){ this->pCanShm->NM_DSCU_Valid=val;}
	else if(sigName == "DSCU_SourceNodeIdentifie"){ this->pCanShm->DSCU_SourceNodeIdentifie=val;}
	else if(sigName == "DSCU_ControlBitVector"){ this->pCanShm->DSCU_ControlBitVector=val;}
	else if(sigName == "DSCU_WakeUpReason"){ this->pCanShm->DSCU_WakeUpReason=val;}
	else if(sigName == "DSCU_StayAwakeReason"){ this->pCanShm->DSCU_StayAwakeReason=val;}
	else if(sigName == "NM_EMS_Valid"){ this->pCanShm->NM_EMS_Valid=val;}
	else if(sigName == "EMS_SourceNodeIdentifier"){ this->pCanShm->EMS_SourceNodeIdentifier=val;}
	else if(sigName == "EMS_ControlBitVector"){ this->pCanShm->EMS_ControlBitVector=val;}
	else if(sigName == "EMS_WakeUpReason"){ this->pCanShm->EMS_WakeUpReason=val;}
	else if(sigName == "EMS_StayAwakeReason"){ this->pCanShm->EMS_StayAwakeReason=val;}
	else if(sigName == "NM_EPB_Valid"){ this->pCanShm->NM_EPB_Valid=val;}
	else if(sigName == "EPB_SourceNodeIdentifier"){ this->pCanShm->EPB_SourceNodeIdentifier=val;}
	else if(sigName == "EPB_ControlBitVector"){ this->pCanShm->EPB_ControlBitVector=val;}
	else if(sigName == "EPB_WakeUpReason"){ this->pCanShm->EPB_WakeUpReason=val;}
	else if(sigName == "EPB_StayAwakeReason"){ this->pCanShm->EPB_StayAwakeReason=val;}
	else if(sigName == "NM_GCU_Valid"){ this->pCanShm->NM_GCU_Valid=val;}
	else if(sigName == "GCU_SourceNodeIdentifier"){ this->pCanShm->GCU_SourceNodeIdentifier=val;}
	else if(sigName == "GCU_ControlBitVector"){ this->pCanShm->GCU_ControlBitVector=val;}
	else if(sigName == "GCU_WakeUpReason"){ this->pCanShm->GCU_WakeUpReason=val;}
	else if(sigName == "GCU_StayAwakeReason"){ this->pCanShm->GCU_StayAwakeReason=val;}
	else if(sigName == "NM_GW_Valid"){ this->pCanShm->NM_GW_Valid=val;}
	else if(sigName == "GW_SourceNodeIdentifier"){ this->pCanShm->GW_SourceNodeIdentifier=val;}
	else if(sigName == "GW_ControlBitVector"){ this->pCanShm->GW_ControlBitVector=val;}
	else if(sigName == "GW_WakeUpReason"){ this->pCanShm->GW_WakeUpReason=val;}
	else if(sigName == "GW_StayAwakeReason"){ this->pCanShm->GW_StayAwakeReason=val;}
	else if(sigName == "IdentificationSt_IVI"){ this->pCanShm->IdentificationSt_IVI=val;}
	else if(sigName == "IdentificationSt_ADC"){ this->pCanShm->IdentificationSt_ADC=val;}
	else if(sigName == "NM_IBC_Valid"){ this->pCanShm->NM_IBC_Valid=val;}
	else if(sigName == "IBC_SourceNodeIdentifier"){ this->pCanShm->IBC_SourceNodeIdentifier=val;}
	else if(sigName == "IBC_ControlBitVector"){ this->pCanShm->IBC_ControlBitVector=val;}
	else if(sigName == "IBC_WakeUpReason"){ this->pCanShm->IBC_WakeUpReason=val;}
	else if(sigName == "IBC_StayAwakeReason"){ this->pCanShm->IBC_StayAwakeReason=val;}
	else if(sigName == "NM_IVI_Valid"){ this->pCanShm->NM_IVI_Valid=val;}
	else if(sigName == "IVI_SourceNodeIdentifie"){ this->pCanShm->IVI_SourceNodeIdentifie=val;}
	else if(sigName == "IVI_ControlBitVector"){ this->pCanShm->IVI_ControlBitVector=val;}
	else if(sigName == "IVI_WakeUpReason"){ this->pCanShm->IVI_WakeUpReason=val;}
	else if(sigName == "IVI_StayAwakeReason"){ this->pCanShm->IVI_StayAwakeReason=val;}
	else if(sigName == "NM_MCU1_Valid"){ this->pCanShm->NM_MCU1_Valid=val;}
	else if(sigName == "MCU1_SourceNodeIdentifier"){ this->pCanShm->MCU1_SourceNodeIdentifier=val;}
	else if(sigName == "MCU1_ControlBitVector"){ this->pCanShm->MCU1_ControlBitVector=val;}
	else if(sigName == "MCU1_WakeUpReason"){ this->pCanShm->MCU1_WakeUpReason=val;}
	else if(sigName == "MCU1_StayAwakeReason"){ this->pCanShm->MCU1_StayAwakeReason=val;}
	else if(sigName == "NM_PLG_Valid"){ this->pCanShm->NM_PLG_Valid=val;}
	else if(sigName == "PLG_SourceNodeIdentifie"){ this->pCanShm->PLG_SourceNodeIdentifie=val;}
	else if(sigName == "PLG_ControlBitVector"){ this->pCanShm->PLG_ControlBitVector=val;}
	else if(sigName == "PLG_WakeUpReason"){ this->pCanShm->PLG_WakeUpReason=val;}
	else if(sigName == "PLG_StayAwakeReason"){ this->pCanShm->PLG_StayAwakeReason=val;}
	else if(sigName == "NM_PSCU_Valid"){ this->pCanShm->NM_PSCU_Valid=val;}
	else if(sigName == "PSCU_SourceNodeIdentifie"){ this->pCanShm->PSCU_SourceNodeIdentifie=val;}
	else if(sigName == "PSCU_ControlBitVector"){ this->pCanShm->PSCU_ControlBitVector=val;}
	else if(sigName == "PSCU_WakeUpReason"){ this->pCanShm->PSCU_WakeUpReason=val;}
	else if(sigName == "PSCU_StayAwakeReason"){ this->pCanShm->PSCU_StayAwakeReason=val;}
	else if(sigName == "NM_SCS_Valid"){ this->pCanShm->NM_SCS_Valid=val;}
	else if(sigName == "SCS_SourceNodeIdentifier"){ this->pCanShm->SCS_SourceNodeIdentifier=val;}
	else if(sigName == "SCS_ControlBitVector"){ this->pCanShm->SCS_ControlBitVector=val;}
	else if(sigName == "SCS_WakeUpReason"){ this->pCanShm->SCS_WakeUpReason=val;}
	else if(sigName == "SCS_StayAwakeReason"){ this->pCanShm->SCS_StayAwakeReason=val;}
	else if(sigName == "NM_VCU_Valid"){ this->pCanShm->NM_VCU_Valid=val;}
	else if(sigName == "VCU_SourceNodeIdentifier"){ this->pCanShm->VCU_SourceNodeIdentifier=val;}
	else if(sigName == "VCU_ControlBitVector"){ this->pCanShm->VCU_ControlBitVector=val;}
	else if(sigName == "VCU_WakeUpReason"){ this->pCanShm->VCU_WakeUpReason=val;}
	else if(sigName == "VCU_StayAwakeReason"){ this->pCanShm->VCU_StayAwakeReason=val;}
	else if(sigName == "NM_WCM_Valid"){ this->pCanShm->NM_WCM_Valid=val;}
	else if(sigName == "WCM_SourceNodeIdentifie"){ this->pCanShm->WCM_SourceNodeIdentifie=val;}
	else if(sigName == "WCM_ControlBitVector"){ this->pCanShm->WCM_ControlBitVector=val;}
	else if(sigName == "WCM_WakeUpReason"){ this->pCanShm->WCM_WakeUpReason=val;}
	else if(sigName == "WCM_StayAwakeReason"){ this->pCanShm->WCM_StayAwakeReason=val;}
	else if(sigName == "PDC_1_Valid"){ this->pCanShm->PDC_1_Valid=val;}
	else if(sigName == "SysSt_PDC"){ this->pCanShm->SysSt_PDC=val;}
	else if(sigName == "ErrorSt_PAS"){ this->pCanShm->ErrorSt_PAS=val;}
	else if(sigName == "SysSt_PAS"){ this->pCanShm->SysSt_PAS=val;}
	else if(sigName == "SysSt_PSL"){ this->pCanShm->SysSt_PSL=val;}
	else if(sigName == "DisplayReq_PAS"){ this->pCanShm->DisplayReq_PAS=val;}
	else if(sigName == "MinObjectRange"){ this->pCanShm->MinObjectRange=val;}
	else if(sigName == "ObjectRange_RR"){ this->pCanShm->ObjectRange_RR=val;}
	else if(sigName == "ObjectRange_RRM"){ this->pCanShm->ObjectRange_RRM=val;}
	else if(sigName == "ObjectRange_RLM"){ this->pCanShm->ObjectRange_RLM=val;}
	else if(sigName == "ObjectRange_RL"){ this->pCanShm->ObjectRange_RL=val;}
	else if(sigName == "ObjectRange_RLS"){ this->pCanShm->ObjectRange_RLS=val;}
	else if(sigName == "ObjectRange_RRS"){ this->pCanShm->ObjectRange_RRS=val;}
	else if(sigName == "ObjectRange_RLD"){ this->pCanShm->ObjectRange_RLD=val;}
	else if(sigName == "ObjectRange_RRD"){ this->pCanShm->ObjectRange_RRD=val;}
	else if(sigName == "ObjectRange_FR"){ this->pCanShm->ObjectRange_FR=val;}
	else if(sigName == "ObjectRange_FRM"){ this->pCanShm->ObjectRange_FRM=val;}
	else if(sigName == "ObjectRange_FLM"){ this->pCanShm->ObjectRange_FLM=val;}
	else if(sigName == "ObjectRange_FL"){ this->pCanShm->ObjectRange_FL=val;}
	else if(sigName == "ObjectRange_FLS"){ this->pCanShm->ObjectRange_FLS=val;}
	else if(sigName == "ObjectRange_FRS"){ this->pCanShm->ObjectRange_FRS=val;}
	else if(sigName == "ObjectRange_FLD"){ this->pCanShm->ObjectRange_FLD=val;}
	else if(sigName == "ObjectRange_FRD"){ this->pCanShm->ObjectRange_FRD=val;}
	else if(sigName == "Distance_RRC"){ this->pCanShm->Distance_RRC=val;}
	else if(sigName == "Distance_RLC"){ this->pCanShm->Distance_RLC=val;}
	else if(sigName == "Distance_RRM"){ this->pCanShm->Distance_RRM=val;}
	else if(sigName == "Distance_RLM"){ this->pCanShm->Distance_RLM=val;}
	else if(sigName == "Distance_RRS"){ this->pCanShm->Distance_RRS=val;}
	else if(sigName == "Distance_RLS"){ this->pCanShm->Distance_RLS=val;}
	else if(sigName == "Distance_FRC"){ this->pCanShm->Distance_FRC=val;}
	else if(sigName == "Distance_FLC"){ this->pCanShm->Distance_FLC=val;}
	else if(sigName == "Distance_FRS"){ this->pCanShm->Distance_FRS=val;}
	else if(sigName == "Distance_FLS"){ this->pCanShm->Distance_FLS=val;}
	else if(sigName == "Distance_FRM"){ this->pCanShm->Distance_FRM=val;}
	else if(sigName == "Distance_FLM"){ this->pCanShm->Distance_FLM=val;}
	else if(sigName == "ErrorSt_Radar_S1"){ this->pCanShm->ErrorSt_Radar_S1=val;}
	else if(sigName == "ErrorSt_Radar_S2"){ this->pCanShm->ErrorSt_Radar_S2=val;}
	else if(sigName == "ErrorSt_Radar_S3"){ this->pCanShm->ErrorSt_Radar_S3=val;}
	else if(sigName == "ErrorSt_Radar_S4"){ this->pCanShm->ErrorSt_Radar_S4=val;}
	else if(sigName == "ErrorSt_Radar_S5"){ this->pCanShm->ErrorSt_Radar_S5=val;}
	else if(sigName == "ErrorSt_Radar_S6"){ this->pCanShm->ErrorSt_Radar_S6=val;}
	else if(sigName == "ErrorSt_Radar_S7"){ this->pCanShm->ErrorSt_Radar_S7=val;}
	else if(sigName == "ErrorSt_Radar_S8"){ this->pCanShm->ErrorSt_Radar_S8=val;}
	else if(sigName == "ErrorSt_Radar_S9"){ this->pCanShm->ErrorSt_Radar_S9=val;}
	else if(sigName == "ErrorSt_Radar_S10"){ this->pCanShm->ErrorSt_Radar_S10=val;}
	else if(sigName == "ErrorSt_Radar_S11"){ this->pCanShm->ErrorSt_Radar_S11=val;}
	else if(sigName == "ErrorSt_Radar_S12"){ this->pCanShm->ErrorSt_Radar_S12=val;}
	else if(sigName == "LeftMinDistance"){ this->pCanShm->LeftMinDistance=val;}
	else if(sigName == "RightMinDistance"){ this->pCanShm->RightMinDistance=val;}
	else if(sigName == "RearMinDistance"){ this->pCanShm->RearMinDistance=val;}
	else if(sigName == "FrontMinDistance"){ this->pCanShm->FrontMinDistance=val;}
	else if(sigName == "PDC_Diag_Req_Valid"){ this->pCanShm->PDC_Diag_Req_Valid=val;}
	else if(sigName == "PDC_Phy_Req_Data"){ this->pCanShm->PDC_Phy_Req_Data=val;}
	else if(sigName == "PDC_Diag_Resp_Valid"){ this->pCanShm->PDC_Diag_Resp_Valid=val;}
	else if(sigName == "PDC_Phy_Resp_Data"){ this->pCanShm->PDC_Phy_Resp_Data=val;}
	else if(sigName == "PDCU_1_Valid"){ this->pCanShm->PDCU_1_Valid=val;}
	else if(sigName == "CurrentPosition_FRWin"){ this->pCanShm->CurrentPosition_FRWin=val;}
	else if(sigName == "DoorSt_Passenger"){ this->pCanShm->DoorSt_Passenger=val;}
	else if(sigName == "DoorLockSt_FR"){ this->pCanShm->DoorLockSt_FR=val;}
	else if(sigName == "DoorSt_RR"){ this->pCanShm->DoorSt_RR=val;}
	else if(sigName == "CurrentPosition_RRWin"){ this->pCanShm->CurrentPosition_RRWin=val;}
	else if(sigName == "DoorLockSt_RR"){ this->pCanShm->DoorLockSt_RR=val;}
	else if(sigName == "DoorWindowWorkingSt_RR"){ this->pCanShm->DoorWindowWorkingSt_RR=val;}
	else if(sigName == "ElectricSuctionDoorFunInd_FR"){ this->pCanShm->ElectricSuctionDoorFunInd_FR=val;}
	else if(sigName == "ElectricSuctionDoorFunInd_RR"){ this->pCanShm->ElectricSuctionDoorFunInd_RR=val;}
	else if(sigName == "DoorWindowWorkingSt_FR"){ this->pCanShm->DoorWindowWorkingSt_FR=val;}
	else if(sigName == "ElectricSuctionDoorLockFaultSt_FR"){ this->pCanShm->ElectricSuctionDoorLockFaultSt_FR=val;}
	else if(sigName == "ElectricSuctionDoorLockFaultSt_RR"){ this->pCanShm->ElectricSuctionDoorLockFaultSt_RR=val;}
	else if(sigName == "DoorLockFaultSt_FR"){ this->pCanShm->DoorLockFaultSt_FR=val;}
	else if(sigName == "DoorLockFaultSt_RR"){ this->pCanShm->DoorLockFaultSt_RR=val;}
	else if(sigName == "WindowProtectedSt_FR"){ this->pCanShm->WindowProtectedSt_FR=val;}
	else if(sigName == "WindowProtectedSt_RR"){ this->pCanShm->WindowProtectedSt_RR=val;}
	else if(sigName == "PLG_1_Valid"){ this->pCanShm->PLG_1_Valid=val;}
	else if(sigName == "LuggageDoorWorkingSt"){ this->pCanShm->LuggageDoorWorkingSt=val;}
	else if(sigName == "LuggageDoorLockCinchSt"){ this->pCanShm->LuggageDoorLockCinchSt=val;}
	else if(sigName == "LuggageSwitch_inside"){ this->pCanShm->LuggageSwitch_inside=val;}
	else if(sigName == "LuggageDoorPreviousMovement"){ this->pCanShm->LuggageDoorPreviousMovement=val;}
	else if(sigName == "PLG_AntiPlayProtectionSt"){ this->pCanShm->PLG_AntiPlayProtectionSt=val;}
	else if(sigName == "PLG_HazardRemind"){ this->pCanShm->PLG_HazardRemind=val;}
	else if(sigName == "LuggageDoorInitSt"){ this->pCanShm->LuggageDoorInitSt=val;}
	else if(sigName == "PLG_LatchForkboltSW"){ this->pCanShm->PLG_LatchForkboltSW=val;}
	else if(sigName == "PLG_LatchResetSW"){ this->pCanShm->PLG_LatchResetSW=val;}
	else if(sigName == "PLG_LatchDetentSW"){ this->pCanShm->PLG_LatchDetentSW=val;}
	else if(sigName == "PLG_OpenValue"){ this->pCanShm->PLG_OpenValue=val;}
	else if(sigName == "PLG_MotorOverTempProtection"){ this->pCanShm->PLG_MotorOverTempProtection=val;}
	else if(sigName == "PLG_MemoryPosition"){ this->pCanShm->PLG_MemoryPosition=val;}
	else if(sigName == "PLG_Diag_Req_Valid"){ this->pCanShm->PLG_Diag_Req_Valid=val;}
	else if(sigName == "PLG_Phy_Req_Data"){ this->pCanShm->PLG_Phy_Req_Data=val;}
	else if(sigName == "PLG_Diag_Resp_Valid"){ this->pCanShm->PLG_Diag_Resp_Valid=val;}
	else if(sigName == "PLG_Phy_Resp_Data"){ this->pCanShm->PLG_Phy_Resp_Data=val;}
	else if(sigName == "PSCU_1_Valid"){ this->pCanShm->PSCU_1_Valid=val;}
	else if(sigName == "CurrentPosition_PassengerSeat_LengthMotor"){ this->pCanShm->CurrentPosition_PassengerSeat_LengthMotor=val;}
	else if(sigName == "CurrentPosition_PassengerSeat_HeightMotor"){ this->pCanShm->CurrentPosition_PassengerSeat_HeightMotor=val;}
	else if(sigName == "CurrentPosition_PassengerSeat_ReclineMotor"){ this->pCanShm->CurrentPosition_PassengerSeat_ReclineMotor=val;}
	else if(sigName == "OneClickComfortEnjoy_Hard_P"){ this->pCanShm->OneClickComfortEnjoy_Hard_P=val;}
	else if(sigName == "EasyInOutFunInd_PSCU"){ this->pCanShm->EasyInOutFunInd_PSCU=val;}
	else if(sigName == "ErrorWarning_PSCU"){ this->pCanShm->ErrorWarning_PSCU=val;}
	else if(sigName == "CurrentPosition_PassengerSeat_LegrestMotor"){ this->pCanShm->CurrentPosition_PassengerSeat_LegrestMotor=val;}
	else if(sigName == "PSCUMemorizePosInd"){ this->pCanShm->PSCUMemorizePosInd=val;}
	else if(sigName == "PSCUPositionSt"){ this->pCanShm->PSCUPositionSt=val;}
	else if(sigName == "PSCUMovementSt"){ this->pCanShm->PSCUMovementSt=val;}
	else if(sigName == "PSCUEasyInOutPopWin"){ this->pCanShm->PSCUEasyInOutPopWin=val;}
	else if(sigName == "PSCUPosSelectedSt"){ this->pCanShm->PSCUPosSelectedSt=val;}
	else if(sigName == "PSCU_Diag_Req_Valid"){ this->pCanShm->PSCU_Diag_Req_Valid=val;}
	else if(sigName == "PSCU_Phy_Req_Data"){ this->pCanShm->PSCU_Phy_Req_Data=val;}
	else if(sigName == "PSCU_Diag_Resp_Valid"){ this->pCanShm->PSCU_Diag_Resp_Valid=val;}
	else if(sigName == "PSCU_Phy_Resp_Data"){ this->pCanShm->PSCU_Phy_Resp_Data=val;}
	else if(sigName == "SCS_1_Valid"){ this->pCanShm->SCS_1_Valid=val;}
	else if(sigName == "FrontWiperTip"){ this->pCanShm->FrontWiperTip=val;}
	else if(sigName == "HighBeamSwitch"){ this->pCanShm->HighBeamSwitch=val;}
	else if(sigName == "LaneChangeTurnLightSwitch"){ this->pCanShm->LaneChangeTurnLightSwitch=val;}
	else if(sigName == "WiperSwitch_Front"){ this->pCanShm->WiperSwitch_Front=val;}
	else if(sigName == "WashSwitch_Front"){ this->pCanShm->WashSwitch_Front=val;}
	else if(sigName == "WiperSwitch_Rear"){ this->pCanShm->WiperSwitch_Rear=val;}
	else if(sigName == "VolumeupSwitch"){ this->pCanShm->VolumeupSwitch=val;}
	else if(sigName == "VolumedownSwitch"){ this->pCanShm->VolumedownSwitch=val;}
	else if(sigName == "PreviousSongSwitch"){ this->pCanShm->PreviousSongSwitch=val;}
	else if(sigName == "NextSongSwitch"){ this->pCanShm->NextSongSwitch=val;}
	else if(sigName == "MuteSwitch"){ this->pCanShm->MuteSwitch=val;}
	else if(sigName == "Custom_Key"){ this->pCanShm->Custom_Key=val;}
	else if(sigName == "SCS_Diag_Req_Valid"){ this->pCanShm->SCS_Diag_Req_Valid=val;}
	else if(sigName == "SCS_Phy_Req_Data"){ this->pCanShm->SCS_Phy_Req_Data=val;}
	else if(sigName == "SCS_Diag_Resp_Valid"){ this->pCanShm->SCS_Diag_Resp_Valid=val;}
	else if(sigName == "SCS_Phy_Resp_Data"){ this->pCanShm->SCS_Phy_Resp_Data=val;}
	else if(sigName == "TBOX_1_Valid"){ this->pCanShm->TBOX_1_Valid=val;}
	else if(sigName == "Checksum_TBOX_1"){ this->pCanShm->Checksum_TBOX_1=val;}
	else if(sigName == "LiveCounter_TBOX_1"){ this->pCanShm->LiveCounter_TBOX_1=val;}
	else if(sigName == "OTAMode"){ this->pCanShm->OTAMode=val;}
	else if(sigName == "GPSModuleError"){ this->pCanShm->GPSModuleError=val;}
	else if(sigName == "LowBatteryLevelAlarm"){ this->pCanShm->LowBatteryLevelAlarm=val;}
	else if(sigName == "TBOX_ChargeRequest_Remote"){ this->pCanShm->TBOX_ChargeRequest_Remote=val;}
	else if(sigName == "TBOX_Status"){ this->pCanShm->TBOX_Status=val;}
	else if(sigName == "TBOX_SOCLimitValue_Charging"){ this->pCanShm->TBOX_SOCLimitValue_Charging=val;}
	else if(sigName == "TBOX_SOCLimitValue_Discharging"){ this->pCanShm->TBOX_SOCLimitValue_Discharging=val;}
	else if(sigName == "BatteryVoltage"){ this->pCanShm->BatteryVoltage=val;}
	else if(sigName == "TBOX_TimingChargeRequest"){ this->pCanShm->TBOX_TimingChargeRequest=val;}
	else if(sigName == "TBOX_BatteryHeatReq_Remote"){ this->pCanShm->TBOX_BatteryHeatReq_Remote=val;}
	else if(sigName == "TBOX_BatteryHeatTime_Remote"){ this->pCanShm->TBOX_BatteryHeatTime_Remote=val;}
	else if(sigName == "Time_Hour"){ this->pCanShm->Time_Hour=val;}
	else if(sigName == "Time_Minute"){ this->pCanShm->Time_Minute=val;}
	else if(sigName == "Time_Second"){ this->pCanShm->Time_Second=val;}
	else if(sigName == "Time_Year"){ this->pCanShm->Time_Year=val;}
	else if(sigName == "Time_Month"){ this->pCanShm->Time_Month=val;}
	else if(sigName == "Time_Day"){ this->pCanShm->Time_Day=val;}
	else if(sigName == "RC_PowermodeRequest"){ this->pCanShm->RC_PowermodeRequest=val;}
	else if(sigName == "RemoteIGONTimeRequest"){ this->pCanShm->RemoteIGONTimeRequest=val;}
	else if(sigName == "CurrentNetworkStength"){ this->pCanShm->CurrentNetworkStength=val;}
	else if(sigName == "CurrentServiceMode"){ this->pCanShm->CurrentServiceMode=val;}
	else if(sigName == "TBOXSystemStatus"){ this->pCanShm->TBOXSystemStatus=val;}
	else if(sigName == "TBOXCellularServiceStatus"){ this->pCanShm->TBOXCellularServiceStatus=val;}
	else if(sigName == "LocationAuthSwitchStatus"){ this->pCanShm->LocationAuthSwitchStatus=val;}
	else if(sigName == "DirveAuthSwitchStatus"){ this->pCanShm->DirveAuthSwitchStatus=val;}
	else if(sigName == "TBOX_MCU_Version"){ this->pCanShm->TBOX_MCU_Version=val;}
	else if(sigName == "TBOX_OS_Version"){ this->pCanShm->TBOX_OS_Version=val;}
	else if(sigName == "TPMS_1_Valid"){ this->pCanShm->TPMS_1_Valid=val;}
	else if(sigName == "SysWarning_TPMS"){ this->pCanShm->SysWarning_TPMS=val;}
	else if(sigName == "FLTPSensorLearnSt"){ this->pCanShm->FLTPSensorLearnSt=val;}
	else if(sigName == "FRTPSensorLearnSt"){ this->pCanShm->FRTPSensorLearnSt=val;}
	else if(sigName == "RLTPSensorLearnSt"){ this->pCanShm->RLTPSensorLearnSt=val;}
	else if(sigName == "RRTPSensorLearnSt"){ this->pCanShm->RRTPSensorLearnSt=val;}
	else if(sigName == "FLTPSensorInitSt"){ this->pCanShm->FLTPSensorInitSt=val;}
	else if(sigName == "FRTPSensorInitSt"){ this->pCanShm->FRTPSensorInitSt=val;}
	else if(sigName == "RLTPSensorInitSt"){ this->pCanShm->RLTPSensorInitSt=val;}
	else if(sigName == "RRTPSensorInitSt"){ this->pCanShm->RRTPSensorInitSt=val;}
	else if(sigName == "FLTPSensorLostSt"){ this->pCanShm->FLTPSensorLostSt=val;}
	else if(sigName == "FRTPSensorLostSt"){ this->pCanShm->FRTPSensorLostSt=val;}
	else if(sigName == "RLTPSensorLostSt"){ this->pCanShm->RLTPSensorLostSt=val;}
	else if(sigName == "RRTPSensorLostSt"){ this->pCanShm->RRTPSensorLostSt=val;}
	else if(sigName == "FLTPSensorBatterySt"){ this->pCanShm->FLTPSensorBatterySt=val;}
	else if(sigName == "FRTPSensorBatterySt"){ this->pCanShm->FRTPSensorBatterySt=val;}
	else if(sigName == "RLTPSensorBatterySt"){ this->pCanShm->RLTPSensorBatterySt=val;}
	else if(sigName == "RRTPSensorBatterySt"){ this->pCanShm->RRTPSensorBatterySt=val;}
	else if(sigName == "FLTPSensorLowPressure"){ this->pCanShm->FLTPSensorLowPressure=val;}
	else if(sigName == "FRTPSensorLowPressure"){ this->pCanShm->FRTPSensorLowPressure=val;}
	else if(sigName == "RLTPSensorLowPressure"){ this->pCanShm->RLTPSensorLowPressure=val;}
	else if(sigName == "RRTPSensorLowPressure"){ this->pCanShm->RRTPSensorLowPressure=val;}
	else if(sigName == "TyrePressureValue_FL"){ this->pCanShm->TyrePressureValue_FL=val;}
	else if(sigName == "TyrePressureValue_FR"){ this->pCanShm->TyrePressureValue_FR=val;}
	else if(sigName == "TyrePressureValue_RL"){ this->pCanShm->TyrePressureValue_RL=val;}
	else if(sigName == "TyrePressureValue_RR"){ this->pCanShm->TyrePressureValue_RR=val;}
	else if(sigName == "FLtyreTemperatureValue"){ this->pCanShm->FLtyreTemperatureValue=val;}
	else if(sigName == "FRtyreTemperatureValue"){ this->pCanShm->FRtyreTemperatureValue=val;}
	else if(sigName == "RLtyreTemperatureValue"){ this->pCanShm->RLtyreTemperatureValue=val;}
	else if(sigName == "RRtyreTemperatureValue"){ this->pCanShm->RRtyreTemperatureValue=val;}
	else if(sigName == "VCU_Diag_Req_Valid"){ this->pCanShm->VCU_Diag_Req_Valid=val;}
	else if(sigName == "VCU_Phy_Req_Data"){ this->pCanShm->VCU_Phy_Req_Data=val;}
	else if(sigName == "VCU_Diag_Resp_Valid"){ this->pCanShm->VCU_Diag_Resp_Valid=val;}
	else if(sigName == "VCU_Phy_Resp_Data"){ this->pCanShm->VCU_Phy_Resp_Data=val;}
	else if(sigName == "VHRmessage_BLE_Valid"){ this->pCanShm->VHRmessage_BLE_Valid=val;}
	else if(sigName == "Reserve_message"){ this->pCanShm->Reserve_message=val;}
	else if(sigName == "WCM_1_Valid"){ this->pCanShm->WCM_1_Valid=val;}
	else if(sigName == "ForgetPhoneTip_WCM"){ this->pCanShm->ForgetPhoneTip_WCM=val;}
	else if(sigName == "ChargeStatus_WCM"){ this->pCanShm->ChargeStatus_WCM=val;}
	else if(sigName == "FailureStatus_WCM"){ this->pCanShm->FailureStatus_WCM=val;}
	else if(sigName == "WorkStatus_WCM"){ this->pCanShm->WorkStatus_WCM=val;}
	else if(sigName == "WCMOccupySt"){ this->pCanShm->WCMOccupySt=val;}
	else if(sigName == "WCM_Diag_Req_Valid"){ this->pCanShm->WCM_Diag_Req_Valid=val;}
	else if(sigName == "WCM_Phy_Req_Data"){ this->pCanShm->WCM_Phy_Req_Data=val;}
	else if(sigName == "WCM_Diag_Resp_Valid"){ this->pCanShm->WCM_Diag_Resp_Valid=val;}
	else if(sigName == "WCM_Phy_Resp_Data"){ this->pCanShm->WCM_Phy_Resp_Data=val;}
	else if(sigName == "XCP_3_Valid"){ this->pCanShm->XCP_3_Valid=val;}
	else if(sigName == "XCP_Data3"){ this->pCanShm->XCP_Data3=val;}
	else if(sigName == "XCP_4_Valid"){ this->pCanShm->XCP_4_Valid=val;}
	else if(sigName == "XCP_Data4"){ this->pCanShm->XCP_Data4=val;}
	else if(sigName == "YAW_1_Valid"){ this->pCanShm->YAW_1_Valid=val;}
	else if(sigName == "Checksum_YAW_1"){ this->pCanShm->Checksum_YAW_1=val;}
	else if(sigName == "LiveCounter_YAW_1"){ this->pCanShm->LiveCounter_YAW_1=val;}
	else if(sigName == "Acceleration_X_ACU"){ this->pCanShm->Acceleration_X_ACU=val;}
	else if(sigName == "Acceleration_Y_ACU"){ this->pCanShm->Acceleration_Y_ACU=val;}
	else if(sigName == "SeatBeltSt_Driver"){ this->pCanShm->SeatBeltSt_Driver=val;}
	else if(sigName == "YawRate_ACU"){ this->pCanShm->YawRate_ACU=val;}
	else if(sigName == "LatSensorSt"){ this->pCanShm->LatSensorSt=val;}
	else if(sigName == "LgtSensorSt"){ this->pCanShm->LgtSensorSt=val;}
	else if(sigName == "YRSCalibrateSt_ACU"){ this->pCanShm->YRSCalibrateSt_ACU=val;}
	else if(sigName == "YRSSt_ACU"){ this->pCanShm->YRSSt_ACU=val;}
	//setCanInfoBySigName end
	//LIN info
	//LIN flushCanBySigname start
	else if(sigName == "RLS_1_Valid"){ this->pCanShm->RLS_1_Valid=val;}
	else if(sigName == "LightSignalReady"){ this->pCanShm->LightSignalReady=val;}
	else if(sigName == "WiperSpeed"){ this->pCanShm->WiperSpeed=val;}
	else if(sigName == "Splash"){ this->pCanShm->Splash=val;}
	else if(sigName == "Light_On"){ this->pCanShm->Light_On=val;}
	else if(sigName == "Light_On_Invers"){ this->pCanShm->Light_On_Invers=val;}
	else if(sigName == "Twilight_On"){ this->pCanShm->Twilight_On=val;}
	else if(sigName == "Twilight_On_Invers"){ this->pCanShm->Twilight_On_Invers=val;}
	else if(sigName == "RS_Error"){ this->pCanShm->RS_Error=val;}
	else if(sigName == "LS_Error"){ this->pCanShm->LS_Error=val;}
	else if(sigName == "LIN_Error"){ this->pCanShm->LIN_Error=val;}
	else if(sigName == "Calibrationstatus"){ this->pCanShm->Calibrationstatus=val;}
	else if(sigName == "Brightness_IR_Left"){ this->pCanShm->Brightness_IR_Left=val;}
	else if(sigName == "Brightness_FW"){ this->pCanShm->Brightness_FW=val;}
	else if(sigName == "RainIntensity"){ this->pCanShm->RainIntensity=val;}
	else if(sigName == "Brightness_IR_Right"){ this->pCanShm->Brightness_IR_Right=val;}
	else if(sigName == "SSM_1_Valid"){ this->pCanShm->SSM_1_Valid=val;}
	else if(sigName == "Status_SSM"){ this->pCanShm->Status_SSM=val;}
	else if(sigName == "SystemSt_SSM"){ this->pCanShm->SystemSt_SSM=val;}
	else if(sigName == "CurrentPosition_SSM"){ this->pCanShm->CurrentPosition_SSM=val;}
	else if(sigName == "RLS_2_Valid"){ this->pCanShm->RLS_2_Valid=val;}
	else if(sigName == "Brightness_UP"){ this->pCanShm->Brightness_UP=val;}
	else if(sigName == "Temperature"){ this->pCanShm->Temperature=val;}
	else if(sigName == "Humid"){ this->pCanShm->Humid=val;}
	else if(sigName == "DewPointTemperature"){ this->pCanShm->DewPointTemperature=val;}
	//LIN flushCanBySigname end
	//LIN3 info
	//LIN3 flushCanBySigname start
	else if(sigName == "MasssageChair_D_1_Valid"){ this->pCanShm->MasssageChair_D_1_Valid=val;}
	else if(sigName == "MassageIntensityLevelSt_D"){ this->pCanShm->MassageIntensityLevelSt_D=val;}
	else if(sigName == "MassageModeSt_D"){ this->pCanShm->MassageModeSt_D=val;}
	else if(sigName == "MasssageChair_P_1_Valid"){ this->pCanShm->MasssageChair_P_1_Valid=val;}
	else if(sigName == "MassageIntensityLevelSt_P"){ this->pCanShm->MassageIntensityLevelSt_P=val;}
	else if(sigName == "MassageModeSt_P"){ this->pCanShm->MassageModeSt_P=val;}
	else if(sigName == "MassageChair_RL_1_Valid"){ this->pCanShm->MassageChair_RL_1_Valid=val;}
	else if(sigName == "MassageIntensityLevelSt_RL"){ this->pCanShm->MassageIntensityLevelSt_RL=val;}
	else if(sigName == "MassageModeSt_RL"){ this->pCanShm->MassageModeSt_RL=val;}
	else if(sigName == "MassageChair_RR_1_Valid"){ this->pCanShm->MassageChair_RR_1_Valid=val;}
	else if(sigName == "MassageIntensityLevelSt_RR"){ this->pCanShm->MassageIntensityLevelSt_RR=val;}
	else if(sigName == "MassageModeSt_RR"){ this->pCanShm->MassageModeSt_RR=val;}
	else if(sigName == "LumbarSupport_D_1_Valid"){ this->pCanShm->LumbarSupport_D_1_Valid=val;}
	else if(sigName == "BackSoothingWorkMode_D"){ this->pCanShm->BackSoothingWorkMode_D=val;}
	else if(sigName == "LS_ComfOptionalButton_D"){ this->pCanShm->LS_ComfOptionalButton_D=val;}
	else if(sigName == "LumbarSupport_P_1_Valid"){ this->pCanShm->LumbarSupport_P_1_Valid=val;}
	else if(sigName == "BackSoothingWorkMode_P"){ this->pCanShm->BackSoothingWorkMode_P=val;}
	else if(sigName == "LS_ComfOptionalButton_P"){ this->pCanShm->LS_ComfOptionalButton_P=val;}
	//LIN3 flushCanBySigname end
	else printf("sigName error\n");
}
#if 0
void ConfMMapClass::flushCGWCanBuff(int can_id, BYTE can_data[])
{
	return;
	CanIdNum id = (CanIdNum)can_id;
	uint8_t length = std::get<1>(mmCanSignal[id]); //mmCanValidLen[id];
	BYTE* shmData = getCGWCanBuffPos(id);
    if (nullptr != shmData && length > 0) {
        //std::thread tCGWStorageCanInfo([=]() {
            LOG_Dbg("flushCGWCanInfo start %d \n",id);
            //sem_wait(&pCGWCanBuff->semaphore);

            memset(shmData, 0, length);
            memcpy(shmData, can_data, length);

            //sem_post(&pCGWCanBuff->semaphore);
            LOG_Dbg("flushCGWCanInfo end %d",id);
        //});
        //tCGWStorageCanInfo.detach();
    } else {
		LOG_Err("flushCGWCanBuff nullptr == shmData can_id:%d \n",can_id);
	}
}

RETVAL  ConfMMapClass::getCGWCanBuffStruct(CanIdNum can_id,TboxCGWCanBuff_s &caninfo)
{
	return RET_ERROR;
	LOG_Dbg("getCGWCanBuffStruct start \n");
	CanIdNum id = can_id;
	uint8_t length = std::get<1>(mmCanSignal[id]); //mmCanValidLen[id];
	BYTE* shmData = getCGWCanBuffPos(id);
	if(nullptr == shmData || length <= 0){
		LOG_Err("nullptr ==shmData can_id:%d \n",can_id);
		return RET_ERROR;
	}
	memset(caninfo.data,0,sizeof(caninfo.data));
	//sem_wait(&pCGWCanBuff->semaphore);
	memcpy(caninfo.data, shmData, length);
	caninfo.channel = std::get<0>(mmCanSignal[id]);//mmCanTransmitter[id];
	caninfo.len	  = length;
	caninfo.canid = id;
	//sem_post(&pCGWCanBuff->semaphore);
	LOG_Dbg("getCGWCanBuffStruct end \n");
	return RET_OK;
}
#endif
void ConfMMapClass::initSignalInitial()
{
	if(NULL == pCanInfo || NULL == pCanShm){
		LOG_Err("initSignalInitial failed %d %d\n",NULL == pCanInfo, NULL == pCanShm);
		return;
	}

    int iMMapFlag = access(CANINFO_INIT_PATH, F_OK);
    if (0 != iMMapFlag) {
        std::string cmd = "rm -f " + std::string(CANINFO_INIT_PATH);
        int sysResult = system(cmd.c_str());
        cmd = "touch " + std::string(CANINFO_INIT_PATH);
        sysResult = system(cmd.c_str());
        sysResult = system("sync");

        memset(pCanShm, 0, sizeof(CanInfo_s));
		writeSignalInitial();
		
		writeBCMInfoInitial();
        (void)sysResult;
		LOG_Info("initSignalInitial success \n");
    } else {
		LOG_Info("CANINFO_INIT_PATH already exist \n");
	}
}

void ConfMMapClass::writeBCMInfoInitial()
{
	memset(pBCMFieldShm, 0, sizeof(Ipcf2_MsgM2A_Bcm));
	pBCMFieldShm->CGW_RemoteStartFailureReason = 0xff;
	pBCMFieldShm->CGW_ExitRemoteModeReason = 0xff;
	pBCMFieldShm->RCF_IGOn = 0xff;
	pBCMFieldShm->RCF_IGOff = 0xff;
	pBCMFieldShm->RemoteIGOffFailReason = 0xff;
	pBCMFieldShm->LightLevelAdj = 0xff;
	pBCMFieldShm->ExteriorLightInd = 0xff;
	pBCMFieldShm->LowBeamCmd = 0xff;
	pBCMFieldShm->FogBeamCmd = 0xff;
	pBCMFieldShm->FrontPositionLight = 0xff;
	pBCMFieldShm->Carmod = 0xff;
	pBCMFieldShm->RLSLINCommunicationErr = 0xff;
	pBCMFieldShm->CFG_WiperType = 0xff;
	pBCMFieldShm->FrntWiprWashEnaSts = 0xff;
	pBCMFieldShm->FrntWiprEnaSts = 0xff;
	pBCMFieldShm->CarLockWindowsCloseFunInd = 0xff;
	pBCMFieldShm->RemPwrOnTiSetFb = 0xff;
	pBCMFieldShm->CGW_AllWin_AutoCloseResultFb = 0xff;
}

void ConfMMapClass::writeSignalInitial()
{
	//START writeSignalInitial
	pCanShm->SysSt_ACU = 0x1;
	pCanShm->Ver = 0x1;
	pCanShm->SmArbitOper = 0x3f;
	pCanShm->SmArbitRes = 0x1;
	pCanShm->SmOpType = 0x3f;
	pCanShm->APA_Process_bar = 0x7f;
	pCanShm->MaxTorqueReq_LateralControl = 0x3fe;
	pCanShm->MinTorqueReq_LateralControl = 0x3fe;
	pCanShm->DecelerationRequest = 0x3fe;
	pCanShm->WorkingSt_AEB = 0x1;
	pCanShm->TorqueRequest_ACC = 0xffe;
	pCanShm->WorkingSt_FCW = 0x1;
	pCanShm->SensitivityInd_FCW = pCanInfo->SensitivityInd_FCW;
	pCanShm->WorkingSt_LDP = pCanInfo->WorkingSt_LDP;
	pCanShm->WorkingSt_ELK = 0x1;
	pCanShm->WarningCmd_Line = pCanInfo->WarningCmd_Line;
	pCanShm->WorkingSt_SACC = pCanInfo->WorkingSt_SACC;
	pCanShm->ACCTargetAcceleration = 0xfe;
	pCanShm->TargetA_UpLimit = 0x7e;
	pCanShm->TargetA_DownLimit = 0x7e;
	pCanShm->TargetAGradient_MaxLimit = 0x7e;
	pCanShm->TargetAGradient_MinLimit = 0x7e;
	pCanShm->LimitedVehicleSpeed_ISA = 0xfe;
	pCanShm->WorkingSt_ISA = pCanInfo->WorkingSt_ISA;
	pCanShm->CruiseSpeedSetting_ACC = 0xfe;
	pCanShm->TimeGapSetting = 0x3;
	pCanShm->WorkingSt_FCW_IBC = 0x1;
	pCanShm->WorkingSt_LDW = pCanInfo->WorkingSt_LDW;
	pCanShm->SensitivityInd_LDW = pCanInfo->SensitivityInd_LDW;
	pCanShm->LDWLDP_Response = pCanInfo->LDWLDP_Response;
	pCanShm->WorkingSt_ASL = pCanInfo->WorkingSt_ASL;
	pCanShm->ADAS_FrntTar1X_ACC = 0xfe;
	pCanShm->ADAS_FrntTar1Y_ACC = 0x1e;
	pCanShm->ADAS_FrntTar2X_ACC = 0xfe;
	pCanShm->ADAS_FrntTar2Y_ACC = 0x1e;
	pCanShm->ADAS_LeFrntTarX_ACC = 0xfe;
	pCanShm->ADAS_LeFrntTarY_ACC = 0x1e;
	pCanShm->ADAS_RiFrntTarX_ACC = 0xfe;
	pCanShm->ADAS_RiFrntTarY_ACC = 0x1e;
	pCanShm->ATC_BlowerPower = 0xfe;
	pCanShm->AC_PTCCurrentValue = 0x3fe;
	pCanShm->ExpectTemp_Left = pCanInfo->ExpectTemp_Left;
	pCanShm->WorkingSt_AC = pCanInfo->WorkingSt_AC;
	pCanShm->AutoMode = pCanInfo->AutoMode;
	pCanShm->ExpectTemp_Right = pCanInfo->ExpectTemp_Right;
	pCanShm->SYNCMode = pCanInfo->SYNCMode;
	pCanShm->DEFMode = pCanInfo->DEFMode;
	pCanShm->BlowLevel = pCanInfo->BlowLevel;
	pCanShm->BlowMode = pCanInfo->BlowMode;
	pCanShm->AmbientTemp = 0xfe;
	pCanShm->FRSRECMode = pCanInfo->FRSRECMode;
	pCanShm->CompressorDisplay = pCanInfo->CompressorDisplay;
	pCanShm->ADSFunctionInd = pCanInfo->ADSFunctionInd;
	pCanShm->ACFanpwmreq = 0x7e;
	pCanShm->ATC_AGMPositionRequest = 0x7e;
	pCanShm->AutoACModeFunInd = pCanInfo->AutoACModeFunInd;
	pCanShm->VentilationFunctionByRMKeyInd = pCanInfo->VentilationFunctionByRMKeyInd;
	pCanShm->VehUnlockandVentilationFunInd = pCanInfo->VehUnlockandVentilationFunInd;
	pCanShm->SelfDryingFunctionInd = pCanInfo->SelfDryingFunctionInd;
	pCanShm->ACFilterRpmNotifSt = pCanInfo->ACFilterRpmNotifSt;
	pCanShm->SmartPurificationFunctionInd = pCanInfo->SmartPurificationFunctionInd;
	pCanShm->ExtremeColdInd = pCanInfo->ExtremeColdInd;
	pCanShm->ExtremeHotInd = pCanInfo->ExtremeHotInd;
	pCanShm->ACEcoModeInd = pCanInfo->ACEcoModeInd;
	pCanShm->AutoDefogInd = pCanInfo->AutoDefogInd;
	pCanShm->BlueToothPhoneACReduceInd = pCanInfo->BlueToothPhoneACReduceInd;
	pCanShm->VehicleInsideTemp = 0xfe;
	pCanShm->ACTempLevelStatus = pCanInfo->ACTempLevelStatus;
	pCanShm->AmbientTemp_backup = 0xfe;
	pCanShm->AC_CompressorDispalcementDuty = 0xfe;
	pCanShm->AC_InternalTemp = 0xfe;
	pCanShm->AC_FanDutyRequest = 0xfe;
	pCanShm->ACFilterUsageLevel = 0xe;
	pCanShm->VelocityAdjustModuleVoltage = 0xfe;
	pCanShm->EvaporatorTemperature = 0x7fe;
	pCanShm->CompressorOutletTemperature = 0x7fe;
	pCanShm->CompressorOutletPressure = 0xffe;
	pCanShm->CompressorInletTemperature = 0x7fe;
	pCanShm->CompressorInletPressure = 0xffe;
	pCanShm->IndoorTemperature = 0x7fe;
	pCanShm->EnvironmentTemperature = 0x7fe;
	pCanShm->LCCWaterTemperature = 0x7fe;
	pCanShm->LCCRefrigeratingFluidTemperature = 0x7fe;
	pCanShm->PTCEffluentTemperature = 0x7fe;
	pCanShm->ModeDamperMotorVoltage = 0x1fe;
	pCanShm->DriverTemperatureDamperMotorVol = 0x1fe;
	pCanShm->PassengerTemperatureDamperMotorVol = 0x1fe;
	pCanShm->InternalCirculationMotorVol = 0x1fe;
	pCanShm->EvaporatorOutTemperature = 0x7fe;
	pCanShm->DriverTemperatureDamperMotor = 0xfe;
	pCanShm->PassengerTemperatureDamperMotor = 0xfe;
	pCanShm->InternalCirculationMotor = 0xfe;
	pCanShm->BlowerMotorVoltage = 0xfe;
	pCanShm->WarmAirPumpPosition = 0xfe;
	pCanShm->WindWarmPTCLevel = pCanInfo->WindWarmPTCLevel;
	pCanShm->DamperMotorMode = pCanInfo->DamperMotorMode;
	pCanShm->UnlockEntryFunctionInd = pCanInfo->UnlockEntryFunctionInd;
	pCanShm->NearCarUnlockFunInd = pCanInfo->NearCarUnlockFunInd;
	pCanShm->LeaveCarLockFunInd = pCanInfo->LeaveCarLockFunInd;
	pCanShm->BCMSystemMode = 0x1;
	pCanShm->WindowsCtrlByPEInd = pCanInfo->WindowsCtrlByPEInd;
	pCanShm->BCM_PLGHeightReq = 0x7e;
	pCanShm->ChildSafeLockSt_L_Door = pCanInfo->ChildSafeLockSt_L_Door;
	pCanShm->ChildSafeLockSt_R_Door = pCanInfo->ChildSafeLockSt_R_Door;
	pCanShm->ChildSafeLockFunSt_L_Win = pCanInfo->ChildSafeLockFunSt_L_Win;
	pCanShm->ChildSafeLockFunSt_R_Win = pCanInfo->ChildSafeLockFunSt_R_Win;
	pCanShm->SteeringWheelNTCTemperature = 0xfe;
	pCanShm->BMS_BatteryPackVoltage = 0x3fe;
	pCanShm->BMS_BatteryPackCurrent = 0x7ffe;
	pCanShm->BMS_BatteryPackStatus = 0xe;
	pCanShm->BMS_BatChgPowerAvailable_Con = 0x1ffe;
	pCanShm->BMS_BatDischgPowerAvailable_Con = 0x1ffe;
	pCanShm->BMS_BatChgPowerAvailable_Ins = 0x1ffe;
	pCanShm->BMS_BatDischgPowerAvailable_Ins = 0x1ffe;
	pCanShm->BMS_BatChgCurAvailable_Ins = 0x7ffe;
	pCanShm->BMS_BatDisChgCurAvailable_Ins = 0x7ffe;
	pCanShm->BatteryMAXTemperatureLocation = 0xfe;
	pCanShm->BatteryMAXTemperature = 0xfe;
	pCanShm->BatteryMINTemperatureLocation = 0xfe;
	pCanShm->BatteryMINTemperature = 0xfe;
	pCanShm->BatteryInletWaterTemperature = 0xfe;
	pCanShm->BatteryOutletWaterTemperature = 0xfe;
	pCanShm->BMS_BatteryPackTemperature = 0xfe;
	pCanShm->BatteryTemperatureProbeCounts = 0xfe;
	pCanShm->BatteryMAXCellVoltageLocation = 0xfe;
	pCanShm->BatteryMAXCellVoltage = 0xfffe;
	pCanShm->BatteryMINCellVoltageLocation = 0xfe;
	pCanShm->BatteryMINCellVoltage = 0xfffe;
	pCanShm->BatteryAvgCellVoltage = 0xfffe;
	pCanShm->BMS_ChgStaOutputCur = 0x3fe;
	pCanShm->BMS_ChgStaOutputV = 0x3fe;
	pCanShm->BMS_InstantPowerConsumption = 0xffe;
	pCanShm->BMS_RemaingChargeTime = 0x3fe;
	pCanShm->BMS_BatteryPackSOH = 0xfe;
	pCanShm->BMS_BatteryPackSOC = 0x3fe;
	pCanShm->BMS_RemainingEnergyRatio = 0x3fe;
	pCanShm->BMS_BatteryPackSOC_Display = 0x3fe;
	pCanShm->BMS_RemaingHeatTime = 0x1e;
	pCanShm->BMS_BatteryChargedEnergy = 0xfe;
	pCanShm->BMS_BatteryDischargedEnergy = 0xfe;
	pCanShm->BMS_WorkingMode = 0xe;
	pCanShm->BMS_CellPara_01 = 0x3fe;
	pCanShm->BMS_CellPara_02 = 0x3fe;
	pCanShm->BMS_CellPara_03 = 0x3fe;
	pCanShm->InsulationResistor = 0xfffe;
	pCanShm->BatteryCellTempValue_01 = 0xfe;
	pCanShm->BatteryCellTempValue_02 = 0xfe;
	pCanShm->BatteryCellTempValue_03 = 0xfe;
	pCanShm->BatteryCellTempValue_04 = 0xfe;
	pCanShm->BatteryCellTempValue_05 = 0xfe;
	pCanShm->BatteryCellTempValue_06 = 0xfe;
	pCanShm->BatteryCellTempValue_07 = 0xfe;
	pCanShm->BatteryCellTempValue_08 = 0xfe;
	pCanShm->BatteryCellTempValue_09 = 0xfe;
	pCanShm->BatteryCellTempValue_10 = 0xfe;
	pCanShm->BatteryCellTempValue_11 = 0xfe;
	pCanShm->BatteryCellTempValue_12 = 0xfe;
	pCanShm->BatteryCellTempValue_13 = 0xfe;
	pCanShm->BatteryCellTempValue_14 = 0xfe;
	pCanShm->BatteryCellTempValue_15 = 0xfe;
	pCanShm->BatteryCellTempValue_16 = 0xfe;
	pCanShm->BatteryCellTempValue_17 = 0xfe;
	pCanShm->BatteryCellTempValue_18 = 0xfe;
	pCanShm->BatteryCellTempValue_19 = 0xfe;
	pCanShm->BatteryCellTempValue_20 = 0xfe;
	pCanShm->BatteryCellTempValue_21 = 0xfe;
	pCanShm->BatteryCellTempValue_22 = 0xfe;
	pCanShm->BatteryCellTempValue_23 = 0xfe;
	pCanShm->BatteryCellTempValue_24 = 0xfe;
	pCanShm->BatteryCellTempValue_25 = 0xfe;
	pCanShm->BatteryCellTempValue_26 = 0xfe;
	pCanShm->BatteryCellTempValue_27 = 0xfe;
	pCanShm->BatteryCellTempValue_28 = 0xfe;
	pCanShm->BatteryCellTempValue_29 = 0xfe;
	pCanShm->BatteryCellTempValue_30 = 0xfe;
	pCanShm->BatteryCellTempValue_31 = 0xfe;
	pCanShm->BatteryCellTempValue_32 = 0xfe;
	pCanShm->BatteryCellTempValue_33 = 0xfe;
	pCanShm->BatteryCellTempValue_34 = 0xfe;
	pCanShm->BatteryCellTempValue_35 = 0xfe;
	pCanShm->BatteryCellTempValue_36 = 0xfe;
	pCanShm->BatteryCellTempValue_37 = 0xfe;
	pCanShm->BatteryCellTempValue_38 = 0xfe;
	pCanShm->BatteryCellTempValue_39 = 0xfe;
	pCanShm->BatteryCellTempValue_40 = 0xfe;
	pCanShm->BatteryCellTempValue_41 = 0xfe;
	pCanShm->BatteryCellTempValue_42 = 0xfe;
	pCanShm->BatteryCellTempValue_43 = 0xfe;
	pCanShm->BatteryCellTempValue_44 = 0xfe;
	pCanShm->BatteryCellTempValue_45 = 0xfe;
	pCanShm->BatteryCellTempValue_46 = 0xfe;
	pCanShm->BatteryCellTempValue_47 = 0xfe;
	pCanShm->BatteryCellTempValue_48 = 0xfe;
	pCanShm->BatteryCellVoltageValue_01 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_02 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_03 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_04 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_05 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_06 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_07 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_08 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_09 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_10 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_11 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_12 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_13 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_14 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_15 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_16 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_17 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_18 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_19 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_20 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_21 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_22 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_23 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_24 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_25 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_26 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_27 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_28 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_29 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_30 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_31 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_32 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_33 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_34 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_35 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_36 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_37 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_38 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_39 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_40 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_41 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_42 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_43 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_44 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_45 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_46 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_47 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_48 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_49 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_50 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_51 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_52 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_53 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_54 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_55 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_56 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_57 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_58 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_59 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_60 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_61 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_62 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_63 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_64 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_65 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_66 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_67 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_68 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_69 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_70 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_71 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_72 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_73 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_74 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_75 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_76 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_77 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_78 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_79 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_80 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_81 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_82 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_83 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_84 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_85 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_86 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_87 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_88 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_89 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_90 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_91 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_92 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_93 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_94 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_95 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_96 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_97 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_98 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_99 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_100 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_101 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_102 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_103 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_104 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_105 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_106 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_107 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_108 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_109 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_110 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_111 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_112 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_113 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_114 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_115 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_116 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_117 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_118 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_119 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_120 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_121 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_122 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_123 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_124 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_125 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_126 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_127 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_128 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_129 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_130 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_131 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_132 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_133 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_134 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_135 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_136 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_137 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_138 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_139 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_140 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_141 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_142 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_143 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_144 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_145 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_146 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_147 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_148 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_149 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_150 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_151 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_152 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_153 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_154 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_155 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_156 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_157 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_158 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_159 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_160 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_161 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_162 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_163 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_164 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_165 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_166 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_167 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_168 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_169 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_170 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_171 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_172 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_173 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_174 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_175 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_176 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_177 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_178 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_179 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_180 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_181 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_182 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_183 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_184 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_185 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_186 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_187 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_188 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_189 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_190 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_191 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_192 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_193 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_194 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_195 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_196 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_197 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_198 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_199 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_200 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_201 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_202 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_203 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_204 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_205 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_206 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_207 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_208 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_209 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_210 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_211 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_212 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_213 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_214 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_215 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_216 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_217 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_218 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_219 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_220 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_221 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_222 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_223 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_224 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_225 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_226 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_227 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_228 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_229 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_230 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_231 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_232 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_233 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_234 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_235 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_236 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_237 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_238 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_239 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_240 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_241 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_242 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_243 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_244 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_245 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_246 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_247 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_248 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_249 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_250 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_251 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_252 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_253 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_254 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_255 = 0x3fe;
	pCanShm->BatteryCellVoltageValue_256 = 0x3fe;
	pCanShm->BCL_VoltageNeed_BMS = 0xfffe;
	pCanShm->BCL_CurrentNeed_BMS = 0xfffe;
	pCanShm->CCS_OuputVoltage = 0xfffe;
	pCanShm->CCS_OuputCurrent = 0xfffe;
	pCanShm->CCS_ChargingTime = 0xfffe;
	pCanShm->BST_SuspendReason = 0xfe;
	pCanShm->BST_SuspendReason_Fault = 0xfffe;
	pCanShm->BST_SuspendReason_Error = 0xfe;
	pCanShm->CST_SuspendReason = 0xfe;
	pCanShm->CST_SuspendReason_Fault = 0xfffe;
	pCanShm->CST_SuspendReason_Error = 0xfe;
	pCanShm->BCP_MaxVoltageAllow_SingleCell = 0xfffe;
	pCanShm->BCP_MaxCurrentAllow = 0xfffe;
	pCanShm->BCP_MaxTempAllow = 0xfe;
	pCanShm->BRO_BMSReady = 0xfe;
	pCanShm->CRO_ChargeStationReady = 0xfe;
	pCanShm->CML_MaxOutputV_ChargeStation = 0xfffe;
	pCanShm->CML_MinOutputV_ChargeStation = 0xfffe;
	pCanShm->CML_MaxOutputCur_ChargeStation = 0xfffe;
	pCanShm->CML_MinOutputCur_ChargeStation = 0xfffe;
	pCanShm->CHM_ProtocolVersion = 0xfffffe;
	pCanShm->BHM_MaxChargeVoltage = 0xfffe;
	pCanShm->CRM_ChargeStationAreaCode = 0xfffffe;
	pCanShm->CRM_identification = 0xfe;
	pCanShm->CSD_OutputPower_ChargeStation = 0xfffe;
	pCanShm->CGW_LightLevelAdj = pCanInfo->CGW_LightLevelAdj;
	pCanShm->CGW_Req_FLWindow = 0x7e;
	pCanShm->CGW_Req_FRWindow = 0x7e;
	pCanShm->CGW_Req_RLWindow = 0x7e;
	pCanShm->CGW_Req_RRWindow = 0x7e;
	pCanShm->CGW_HornHonkDutyCyc = 0x7e;
	pCanShm->CGW_BackLightBrightnessCmd = 0xfe;
	pCanShm->CGW_HornHonkCycle = 0xfe;
	pCanShm->CGW_DSeatReclineMotorReq = 0x7e;
	pCanShm->CGW_DSeatCushionMotorReq = 0x7e;
	pCanShm->CGW_DSeatLengthMotorReq = 0x7e;
	pCanShm->CGW_DSeatHeightMotorReq = 0x7e;
	pCanShm->CGW_PSeatReclineMotorReq = 0x7e;
	pCanShm->CGW_PSeatLegrestMotorReq = 0x7e;
	pCanShm->CGW_PSeatLengthMotorReq = 0x7e;
	pCanShm->CGW_PSeatHeightMotorReq = 0x7e;
	pCanShm->CGW_PLGHeightReq = 0x7e;
	pCanShm->CGW_PLG_MemoryPositionASet = 0x7e;
	pCanShm->CGW_CarLockWindowsCloseFunInd = pCanInfo->CGW_CarLockWindowsCloseFunInd;
	pCanShm->CGW_FogLight_RearFunctionInd = pCanInfo->CGW_FogLight_RearFunctionInd;
	pCanShm->CGW_LogoLightFunctionInd = pCanInfo->CGW_LogoLightFunctionInd;
	pCanShm->CGW_WelcomelightFunctionInd = pCanInfo->CGW_WelcomelightFunctionInd;
	pCanShm->CGW_ACAutoSelfDryInd = pCanInfo->CGW_ACAutoSelfDryInd;
	pCanShm->CurrentPosition_SSM_LIN = 0x7e;
	pCanShm->Brightness_IR_Driver_LIN = 0xfe;
	pCanShm->Brightness_IR_Passenger_LIN = 0xfe;
	pCanShm->Brightness_FW_LIN = 0x3fe;
	pCanShm->RainIntensity_LIN = 0xe;
	pCanShm->CGW_LumbarSupportHardButAjTip_D = pCanInfo->CGW_LumbarSupportHardButAjTip_D;
	pCanShm->CGW_LumbarSupportHardButAjTip_P = pCanInfo->CGW_LumbarSupportHardButAjTip_P;
	pCanShm->CGW_BackLightBrightnessInd = 0x7e;
	pCanShm->Temperature_LIN = 0x82;
	pCanShm->CGW_MirrorIntPivotOutFunInd_L = pCanInfo->CGW_MirrorIntPivotOutFunInd_L;
	pCanShm->CGW_MirrorIntPivotOutFunInd_R = pCanInfo->CGW_MirrorIntPivotOutFunInd_R;
	pCanShm->Brightness_IR_Left_LIN = 0xfe;
	pCanShm->CGW_SeatHeatSt_Driver = pCanInfo->CGW_SeatHeatSt_Driver;
	pCanShm->CGW_SeatHeatSt_Passenger = pCanInfo->CGW_SeatHeatSt_Passenger;
	pCanShm->CGW_SeatVentSt_Driver = pCanInfo->CGW_SeatVentSt_Driver;
	pCanShm->CGW_SeatVentSt_Passenger = pCanInfo->CGW_SeatVentSt_Passenger;
	pCanShm->Brightness_IR_Right_LIN = 0xfe;
	pCanShm->CGW_D_L_HorizontalPos_Fb = 0xfe;
	pCanShm->CGW_D_L_VerticalPos_Fb = 0xfe;
	pCanShm->CGW_D_R_HorizontalPos_Fb = 0xfe;
	pCanShm->CGW_D_R_VerticalPos_Fb = 0xfe;
	pCanShm->CGW_P_L_HorizontalPos_Fb = 0xfe;
	pCanShm->CGW_P_L_VerticalPos_Fb = 0xfe;
	pCanShm->CGW_P_R_HorizontalPos_Fb = 0xfe;
	pCanShm->CGW_P_R_VerticalPos_Fb = 0xfe;
	pCanShm->ORM_L_HorizontalPosData_LIN = 0xfe;
	pCanShm->ORM_L_VerticalPositionData_LIN = 0xfe;
	pCanShm->ORM_R_HorizontalPosData_LIN = 0xfe;
	pCanShm->ORM_R_VerticalPositionData_LIN = 0xfe;
	pCanShm->Humid_LIN = 0x64;
	pCanShm->HOD_HandOffDetected_LIN = 0x3;
	pCanShm->Brightness_UP_LIN = 0x3fe;
	pCanShm->CGW_RS_ChargeLimitSet = 0x64;
	pCanShm->Charger_DCVOLTAGE = 0x3fe;
	pCanShm->Charger_DCCURRENT = 0x3fe;
	pCanShm->Charger_Temperature = 0xfe;
	pCanShm->Charger_MaxOutputDCPower = 0xfe;
	pCanShm->Charger_ACVoltage = 0x3fe;
	pCanShm->Charger_ACCurrent = 0x3fe;
	pCanShm->Charger_ACpower = 0xfe;
	pCanShm->CP_PWMDuty = 0xfe;
	pCanShm->CP_Frequence = 0xfe;
	pCanShm->DCDC_OutputCurrent = 0x3fe;
	pCanShm->DCDC_OutputVoltage = 0xfe;
	pCanShm->DCDC_InputCurrent = 0xfe;
	pCanShm->DCDC_Temperature = 0xfe;
	pCanShm->DCDC_InputVoltage = 0x3fe;
	pCanShm->CurrentPosition_FLWin = 0x7e;
	pCanShm->CurrentPosition_RLWin = 0x7e;
	pCanShm->DMSndividualMode_EMSTCUESP = pCanInfo->DMSndividualMode_EMSTCUESP;
	pCanShm->DMS_MainMode = pCanInfo->DMS_MainMode;
	pCanShm->DMSndividualMode_EPS = pCanInfo->DMSndividualMode_EPS;
	pCanShm->CurrentPosition_DriverSeat_LengthMotor = 0x7e;
	pCanShm->CurrentPosition_DriverSeat_HeightMotor = 0x7e;
	pCanShm->CurrentPosition_DriverSeat_ReclineMotor = 0x7e;
	pCanShm->CurrentPosition_DriverSeat_CushionMotor = 0x7e;
	pCanShm->EasyInOutFunInd_DSCU = pCanInfo->EasyInOutFunInd_DSCU;
	pCanShm->DSCUPosSelectedSt = pCanInfo->DSCUPosSelectedSt;
	pCanShm->EEM_DCDCLVOutputVoltageRequest = 0xfe;
	pCanShm->EEM_DCDCLVOutputCurrentLimit = 0x1fe;
	pCanShm->ActualNetTorq = 0xffe;
	pCanShm->MaximumTorq = 0xffe;
	pCanShm->MinimumTorq = 0xffe;
	pCanShm->TorqLosses = 0x3fe;
	pCanShm->EngineSpeed = 0xfffe;
	pCanShm->TargetIdleSpeed = 0xfe;
	pCanShm->FuelConsumptionInst = 0xfffe;
	pCanShm->RelativeAirCharge = 0xfe;
	pCanShm->EngineTemp = 0xfe;
	pCanShm->EPBDecelerationRequest = 0xffe;
	pCanShm->AutoLockFunctionSt_EPB_1 = pCanInfo->AutoLockFunctionSt_EPB_1;
	pCanShm->ActAssistTorque_LateralCtrl = 0x3fe;
	pCanShm->EPS_WorkingMode = pCanInfo->EPS_WorkingMode;
	pCanShm->MaxAllowTorque_LateralCtrl = 0x3fe;
	pCanShm->MinAllowTorque_LateralCtrl = 0x3fe;
	pCanShm->HandSteeringTorque = 0x3fe;
	pCanShm->WheelSpeed_FL = 0x7ffe;
	pCanShm->WheelSpeed_FR = 0x7ffe;
	pCanShm->WheelSpeed_RL = 0x7ffe;
	pCanShm->WheelSpeed_RR = 0x7ffe;
	pCanShm->VehicleSpeed = 0x7ffe;
	pCanShm->TorqueReductionFast_TCS = 0xffe;
	pCanShm->TorqueIncrease_MSR = 0x1ffe;
	pCanShm->RegenerationTorqueRequest = 0xffe;
	pCanShm->IBC_SimulatorPressure = 0x3fe;
	pCanShm->IBC_PlungerPressure = 0x3fe;
	pCanShm->IBC_InputRodStroke = 0x3fe;
	pCanShm->WheelPulse_FL = 0xfe;
	pCanShm->WheelPulse_FR = 0xfe;
	pCanShm->WheelPulse_RL = 0xfe;
	pCanShm->WheelPulse_RR = 0xfe;
	pCanShm->WorkingSt_ESP = 0x1;
	pCanShm->AvailableSt_HBA = 0x1;
	pCanShm->EngineTorqueReq_TCH = 0xffe;
	pCanShm->YawRate = 0xffe;
	pCanShm->Accletation_X = 0x7fe;
	pCanShm->Accletation_Y = 0x7fe;
	pCanShm->CalibrationSt_FRadar1 = 0x1;
	pCanShm->ErrorSt_FRadar1 = pCanInfo->ErrorSt_FRadar1;
	pCanShm->GPS_Latitude = pCanInfo->GPS_Latitude;
	pCanShm->GPS_LatitudeStatus = pCanInfo->GPS_LatitudeStatus;
	pCanShm->GPS_Longitude = pCanInfo->GPS_Longitude;
	pCanShm->GPS_LongitudeStatus = pCanInfo->GPS_LongitudeStatus;
	pCanShm->GPS_DirectionAngle = pCanInfo->GPS_DirectionAngle;
	pCanShm->GPS_Altitude = pCanInfo->GPS_Altitude;
	pCanShm->HCU_SpeedRequestToMCU1 = 0xfffe;
	pCanShm->HCU_TMTorqueRequestToMCU1 = 0x3ffe;
	pCanShm->HCU_MAMTorqueInSpeedModeToMCU1 = 0x3ffe;
	pCanShm->HCU_MAGTorqueInSpeedModeToMCU1 = 0x3ffe;
	pCanShm->HCU_EngineTorqueRequestSlow = 0xffe;
	pCanShm->HCU_EngineTorqueRequestFast = 0xffe;
	pCanShm->HCU_MCUCoolingTemperature = 0xfe;
	pCanShm->HCU_MCUCoolingTemperature2 = 0xfe;
	pCanShm->HCU_MCU1ActWheelTorque = 0x3fffe;
	pCanShm->HCU_MCU1MAMWheelTorque = 0x1fffe;
	pCanShm->HCU_MCU1MAGWheelTorque = 0x1fffe;
	pCanShm->HCU_toBCM_slope = 0xfe;
	pCanShm->AccelerationPedalPosition = 0xfe;
	pCanShm->CalcAccelerationPedalPosition = 0xfe;
	pCanShm->FanpwmFeedback = 0x7e;
	pCanShm->IndicatedDriverTorq_FrontAxle = 0xffe;
	pCanShm->WorkingMode = pCanInfo->WorkingMode;
	pCanShm->HCU_MCU1TMSpeed = 0xfffe;
	pCanShm->HCU_FrontWheelActTorque = 0x3ffe;
	pCanShm->HCU_FrontWheelMaxDriveTorque = 0x1ffe;
	pCanShm->HCU_FrontWheelMaxBrakeRegTorque = 0x1ffe;
	pCanShm->TargetGear = 0xe;
	pCanShm->HCU_FrontWheelBrakeRegTorque = 0xffe;
	pCanShm->HCU_DriverTorq_FrontWheel = 0xfffe;
	pCanShm->HCU_GradientAccelerationPedal = 0xfe;
	pCanShm->CruiseSpeedSetting = 0xfe;
	pCanShm->HCU_FactoryMode = pCanInfo->HCU_FactoryMode;
	pCanShm->RemainingDriveDistance = 0xffe;
	pCanShm->OutputPowerPercent = 0xfe;
	pCanShm->HCU_OutputPower = 0x7fe;
	pCanShm->InstantPower = 0x1ffe;
	pCanShm->AveragePower = 0x1ffe;
	pCanShm->HU_EngyRecovGradeState = pCanInfo->HU_EngyRecovGradeState;
	pCanShm->HU_CreepingSwitchState = pCanInfo->HU_CreepingSwitchState;
	pCanShm->VCU_TrailerModeState = pCanInfo->VCU_TrailerModeState;
	pCanShm->HCU_TargetBatterySOC = 0xfe;
	pCanShm->RemainingEVDriveDistance = 0xfe;
	pCanShm->DischargingLimit = 0x7e;
	pCanShm->ChargingLimit = 0x7e;
	pCanShm->TempAdjReq_Left = 0x3e;
	pCanShm->TempAdjReq_Right = 0x3e;
	pCanShm->SounderVolume = pCanInfo->SounderVolume;
	pCanShm->SSMSlidePositionReq = 0x7e;
	pCanShm->HourInfo_SubscribeStart1 = 0x1f;
	pCanShm->MinuteInfo_SubscribeStart1 = 0x3f;
	pCanShm->HourInfo_SubscribeStop1 = 0x1f;
	pCanShm->MinuteInfo_SubscribeStop1 = 0x3f;
	pCanShm->VehicleModuleInvisible = 0xfe;
	pCanShm->AtmLightFunctionReq_HU = 0x1;
	pCanShm->AtmLightBrightnessAdj_HU = 0x32;
	pCanShm->AtmLightColorSet_HU_R = 0xff;
	pCanShm->AtmLightColorSet_HU_G = 0xff;
	pCanShm->AtmLightColorSet_HU_B = 0xff;
	pCanShm->VehicleBackLightBrightness = 0xfe;
	pCanShm->BrightnessAdj_SLEL = 0xfe;
	pCanShm->LCDBackLightBrightness = 0xfe;
	pCanShm->HU_TargetBatterySOCSet = 0xfe;
	pCanShm->HU_FindLightReq = pCanInfo->HU_FindLightReq;
	pCanShm->HU_StealthLightReq = pCanInfo->HU_StealthLightReq;
	pCanShm->IVI_SoCTemp = 0x7fe;
	pCanShm->IVI_PMICTemp = 0x7fe;
	pCanShm->IVI_DDRTemp = 0x7fe;
	pCanShm->IVI_UFSTemp = 0x7fe;
	pCanShm->IVI_InnerAmplifierTemp = 0x7fe;
	pCanShm->PLG_MemoryPositionSet = 0x7e;
	pCanShm->HU_FLWinPosReq = 0x7e;
	pCanShm->HU_FRWinPosReq = 0x7e;
	pCanShm->HU_RLWinPosReq = 0x7e;
	pCanShm->HU_RRWinPosReq = 0x7e;
	pCanShm->ORM_HorizontalPositionDataSet = 0xfe;
	pCanShm->ORM_VerticalPositionDataSet = 0xfe;
	pCanShm->CruiseSpeedSettingC = 0xfe;
	pCanShm->SpeedLimitSet = 0xa;
	pCanShm->NavCountryCode = 0xfe;
	pCanShm->NavSpeedLimit = 0xfe;
	pCanShm->PLGHeightReq = 0x7e;
	pCanShm->ScreenPressPosition_X = 0x7fe;
	pCanShm->ScreenPressPosition_Y = 0x7fe;
	pCanShm->LanguageTypeSt_AVS = pCanInfo->LanguageTypeSt_AVS;
	pCanShm->DynamicPGSSt_AVS = pCanInfo->DynamicPGSSt_AVS;
	pCanShm->MODSt_AVS = pCanInfo->MODSt_AVS;
	pCanShm->AVSTurnLightFollowupFunctionSt = pCanInfo->AVSTurnLightFollowupFunctionSt;
	pCanShm->OverspeedAlarmValueSet = 0x1e;
	pCanShm->PSCUCountIDSelect = 0x1;
	pCanShm->CurPosDriverSeatLengthMotorSet = 0x7e;
	pCanShm->CurPosDriverSeatHeightMotorSet = 0x7e;
	pCanShm->CurPosDriverSeatReclineMotorSet = 0x7e;
	pCanShm->CurPosDriverSeatCushionMotorSet = 0x7e;
	pCanShm->DriverSeatLengthMotorPosWrite = 0x7e;
	pCanShm->DriverSeatHeigthMotorPosWrite = 0x7e;
	pCanShm->CurPosPassengerSeatLengthMotorSet = 0x7e;
	pCanShm->CurPosPassengerSeatHeightMotorSet = 0x7e;
	pCanShm->CurPosPassengerSeatReclineMotorSet = 0x7e;
	pCanShm->CurPosPassengerSeatLegUpDownMotorSet = 0x7e;
	pCanShm->HU_DischargeLimitSet = 0x7e;
	pCanShm->HU_ChargeLimitSet = 0x7e;
	pCanShm->Driver_L_HorizontalPos_Req = 0xfe;
	pCanShm->Driver_L_VerticalPos_Req = 0xfe;
	pCanShm->Driver_R_HorizontalPos_Req = 0xfe;
	pCanShm->Driver_R_VerticalPos_Req = 0xfe;
	pCanShm->Passenger_L_HorizontalPos_Req = 0xfe;
	pCanShm->Passenger_L_VerticalPos_Req = 0xfe;
	pCanShm->Passenger_R_HorizontalPos_Req = 0xfe;
	pCanShm->Passenger_R_VerticalPos_Req = 0xfe;
	pCanShm->IVI_TotalPowerConsumption = 0xffffff;
	pCanShm->FuelValue = 0xff;
	pCanShm->FuelValue_unfiler = 0xfe;
	pCanShm->LongTimeFuelConsumption = 0x1fe;
	pCanShm->TimingChargeRequest = 0x3;
	pCanShm->ShortTimeFuelConsumption = 0x1fe;
	pCanShm->OverspeedAlarmValueSt = 0x1e;
	pCanShm->ClockDisplayFormatSt = pCanInfo->ClockDisplayFormatSt;
	pCanShm->ClockSynSt = pCanInfo->ClockSynSt;
	pCanShm->OdometerValue = pCanInfo->OdometerValue;
	pCanShm->AverageSpeed = 0xfe;
	pCanShm->RemainOdometer = pCanInfo->RemainOdometer;
	pCanShm->MaintenanceOdometer = 0x3ffe;
	pCanShm->LeaveCarItemRemindInd = pCanInfo->LeaveCarItemRemindInd;
	pCanShm->Preemptive_Ctrl = pCanInfo->Preemptive_Ctrl;
	pCanShm->OdometerValue_HEV = pCanInfo->OdometerValue_HEV;
	pCanShm->AverageSpeedA = 0xfe;
	pCanShm->AverageSpeedB = pCanInfo->AverageSpeedB;
	pCanShm->AverageSpeedC = pCanInfo->AverageSpeedC;
	pCanShm->ShortPowerConsumption = 0x3ffe;
	pCanShm->ShortOdometerB = pCanInfo->ShortOdometerB;
	pCanShm->IC_AveragePowerConsumptionD = pCanInfo->IC_AveragePowerConsumptionD;
	pCanShm->IC_AveragePowerConsumptionA = 0x7fe;
	pCanShm->IC_AveragePowerConsumptionB = pCanInfo->IC_AveragePowerConsumptionB;
	pCanShm->IC_AveragePowerConsumptionC = pCanInfo->IC_AveragePowerConsumptionC;
	pCanShm->DriveTimeB = pCanInfo->DriveTimeB;
	pCanShm->HourInfo_SubscribeStart1_IC = 0x1f;
	pCanShm->MinuteInfo_SubscribeStart1_IC = 0x3f;
	pCanShm->HourInfo_SubscribeStop1_IC = 0x1f;
	pCanShm->MinuteInfo_SubscribeStop1_IC = 0x3f;
	pCanShm->LCDBackLightBrightnessSt = 0xfe;
	pCanShm->SoundSwitchReq_IC = pCanInfo->SoundSwitchReq_IC;
	pCanShm->AverageSpeedD = 0xfe;
	pCanShm->DriveTimeD = pCanInfo->DriveTimeD;
	pCanShm->DriveTimeC = pCanInfo->DriveTimeC;
	pCanShm->ShortOdometerC = pCanInfo->ShortOdometerC;
	pCanShm->IC_AverageFuelConsumptionA = 0xfe;
	pCanShm->IC_AverageFuelConsumptionB = pCanInfo->IC_AverageFuelConsumptionB;
	pCanShm->IC_AverageFuelConsumptionC = pCanInfo->IC_AverageFuelConsumptionC;
	pCanShm->IC_AverageFuelConsumptionD = pCanInfo->IC_AverageFuelConsumptionD;
	pCanShm->YearInfo = 0x7e;
	pCanShm->MonthInfo = 0xe;
	pCanShm->DayInfo = 0x7e;
	pCanShm->HourInfo = 0x1e;
	pCanShm->MinuteInfo = 0x3e;
	pCanShm->SecondInfo = 0x3e;
	pCanShm->IC_DrivePowerConsumptionA = 0x1fffe;
	pCanShm->IC_DrivePowerConsumptionB = pCanInfo->IC_DrivePowerConsumptionB;
	pCanShm->IC_DrivePowerConsumptionC = pCanInfo->IC_DrivePowerConsumptionC;
	pCanShm->IC_ACPowerConsumptionA = 0x1fffe;
	pCanShm->IC_ACPowerConsumptionB = pCanInfo->IC_ACPowerConsumptionB;
	pCanShm->IC_ACPowerConsumptionC = pCanInfo->IC_ACPowerConsumptionC;
	pCanShm->IC_DischargePowerConsumptionA = 0x1fffe;
	pCanShm->IC_DischargePowerConsumptionB = pCanInfo->IC_DischargePowerConsumptionB;
	pCanShm->IC_DischargePowerConsumptionC = pCanInfo->IC_DischargePowerConsumptionC;
	pCanShm->IC_OtherPowerConsumptionA = 0x1fffe;
	pCanShm->IC_OtherPowerConsumptionB = pCanInfo->IC_OtherPowerConsumptionB;
	pCanShm->IC_OtherPowerConsumptionC = pCanInfo->IC_OtherPowerConsumptionC;
	pCanShm->IndicationSpeedIC = 0xfe;
	pCanShm->WorkingSt_LCDA = 0x1;
	pCanShm->WarningLightBrightnessLevel = 0x1e;
	pCanShm->CalibrationSt_LCDA = 0x1;
	pCanShm->CalibrationSt_LCDAS_LCDA = 0x1;
	pCanShm->MCU1_TMSpeed = 0xfffe;
	pCanShm->MCU1_ActTMTorque = 0x3ffe;
	pCanShm->MCU1_TMCapacitanceVoltage = 0x3fe;
	pCanShm->MCU1_PWM_TM = 0x1;
	pCanShm->MCU1_TM_MAMTorque = 0x1ffe;
	pCanShm->MCU1_TM_MAGTorque = 0x1ffe;
	pCanShm->MCU1_RefTMTorque = 0x3ffe;
	pCanShm->MCU1_InverterTemperature = 0xfe;
	pCanShm->MCU1_TMTemperature = 0xfe;
	pCanShm->Distance_RRC = 0xfe;
	pCanShm->Distance_RLC = 0xfe;
	pCanShm->Distance_RRM = 0xfe;
	pCanShm->Distance_RLM = 0xfe;
	pCanShm->Distance_RRS = 0xfe;
	pCanShm->Distance_RLS = 0xfe;
	pCanShm->Distance_FRC = 0xfe;
	pCanShm->Distance_FLC = 0xfe;
	pCanShm->Distance_FRS = 0xfe;
	pCanShm->Distance_FLS = 0xfe;
	pCanShm->Distance_FRM = 0xfe;
	pCanShm->Distance_FLM = 0xfe;
	pCanShm->LeftMinDistance = 0xfe;
	pCanShm->RightMinDistance = 0xfe;
	pCanShm->RearMinDistance = 0xfe;
	pCanShm->FrontMinDistance = 0xfe;
	pCanShm->CurrentPosition_FRWin = 0x7e;
	pCanShm->CurrentPosition_RRWin = 0x7e;
	pCanShm->PLG_OpenValue = 0x65;
	pCanShm->PLG_MemoryPosition = 0x7e;
	pCanShm->CurrentPosition_PassengerSeat_LengthMotor = 0x7e;
	pCanShm->CurrentPosition_PassengerSeat_HeightMotor = 0x7e;
	pCanShm->CurrentPosition_PassengerSeat_ReclineMotor = 0x7e;
	pCanShm->EasyInOutFunInd_PSCU = pCanInfo->EasyInOutFunInd_PSCU;
	pCanShm->CurrentPosition_PassengerSeat_LegrestMotor = 0x7e;
	pCanShm->PSCUPosSelectedSt = pCanInfo->PSCUPosSelectedSt;
	pCanShm->TBOX_SOCLimitValue_Charging = 0x7e;
	pCanShm->TBOX_SOCLimitValue_Discharging = 0x7e;
	pCanShm->BatteryVoltage = 0x3fff;
	pCanShm->Time_Hour = 0x1e;
	pCanShm->Time_Minute = 0x3e;
	pCanShm->Time_Second = 0x3e;
	pCanShm->Time_Year = 0x7e;
	pCanShm->Time_Month = 0xe;
	pCanShm->Time_Day = 0x7e;
	pCanShm->TyrePressureValue_FL = 0xfe;
	pCanShm->TyrePressureValue_FR = 0xfe;
	pCanShm->TyrePressureValue_RL = 0xfe;
	pCanShm->TyrePressureValue_RR = 0xfe;
	pCanShm->FLtyreTemperatureValue = 0xfe;
	pCanShm->FRtyreTemperatureValue = 0xfe;
	pCanShm->RLtyreTemperatureValue = 0xfe;
	pCanShm->RRtyreTemperatureValue = 0xfe;
	pCanShm->WorkStatus_WCM = pCanInfo->WorkStatus_WCM;
	pCanShm->Acceleration_X_ACU = 0x7d0;
	pCanShm->Acceleration_Y_ACU = 0x7d0;
	pCanShm->YawRate_ACU = 0x4650;
	//END writeSignalInitial
}

int ConfMMapClass::getSOAConfig(string mem) const
{
	if(this->soaConfigMap.find(mem) != soaConfigMap.end()){
		return *soaConfigMap.at(mem);
	} else {
		LOG_Err("mem not found in soaConfigMap \n");
		return -1;
	}
}

int ConfMMapClass::setSOAConfig(string mem, int val)
{
	mprotect(pActiveInfo, sizeof(TboxActiveInfo_s), PROT_READ | PROT_WRITE);
	if(this->soaConfigMap.find(mem) != soaConfigMap.end()){
		*soaConfigMap.at(mem) = val;
	} else {
		LOG_Err("mem not found in soaConfigMap \n");
	}

	if(msync(pActiveInfo, sizeof(TboxActiveInfo_s), MS_SYNC | MS_INVALIDATE) == 0) {
		LOG_Dbg("TboxActiveInfo_s msync success \n");
		mprotect(pActiveInfo, sizeof(TboxActiveInfo_s), PROT_READ);
		return 0;
	} else {
		LOG_Err("TboxActiveInfo_s msync failure \n");
		mprotect(pActiveInfo, sizeof(TboxActiveInfo_s), PROT_READ);
		return -1;
	}
}

bool ConfMMapClass::readValueFromFile(const std::string& filePath, int& value) {
    std::ifstream fileStream(filePath);
    if (!fileStream.is_open()) {
        return false;
    }

    std::string fileContent;
    std::getline(fileStream, fileContent);
    fileStream.close();


    if (fileContent.empty()) {
        std::cerr << "File is empty or failed to read content." << std::endl;
        return false;
    }

    try {
        value = std::stoull(fileContent, nullptr, 0);
    } catch (const std::invalid_argument& e) {
        std::cerr << "Invalid argument: Failed to convert string to LLWORD: " << e.what() << std::endl;
        return false;
    } catch (const std::out_of_range& e) {
        std::cerr << "Out of range: Value in file is too large for LLWORD: " << e.what() << std::endl;
        return false;
    }

    return true;
}

int ConfMMapClass::getSeatCmftFullEnumBits(const std::string& fieldName) const {
    if (this->pSeatCmftFull == NULL) {
        LOG_Err("getSeatCmftFullEnumBits pSeatCmftFull is NULL\n");
        return -1;
    }

    if (fieldName == "drvr_heat_onoff") {
        return this->pSeatCmftFull->drvr_heat_onoff;
    } else if (fieldName == "drvr_heat_level") {
        return this->pSeatCmftFull->drvr_heat_level;
    } else if (fieldName == "drvr_vent_onoff") {
        return this->pSeatCmftFull->drvr_vent_onoff;
    } else if (fieldName == "drvr_vent_level") {
        return this->pSeatCmftFull->drvr_vent_level;
    } else if (fieldName == "drvr_back_sooth_onoff") {
        return this->pSeatCmftFull->drvr_back_sooth_onoff;
    } else if (fieldName == "drvr_back_sooth_mode") {
        return this->pSeatCmftFull->drvr_back_sooth_mode;
    } else if (fieldName == "drvr_massg_onoff") {
        return this->pSeatCmftFull->drvr_massg_onoff;
    } else if (fieldName == "drvr_massg_str") {
        return this->pSeatCmftFull->drvr_massg_str;
    } else if (fieldName == "drvr_massg_mode") {
        return this->pSeatCmftFull->drvr_massg_mode;
    } else if (fieldName == "pass_heat_onoff") {
        return this->pSeatCmftFull->pass_heat_onoff;
    } else if (fieldName == "pass_heat_level") {
        return this->pSeatCmftFull->pass_heat_level;
    } else if (fieldName == "pass_vent_onoff") {
        return this->pSeatCmftFull->pass_vent_onoff;
    } else if (fieldName == "pass_vent_level") {
        return this->pSeatCmftFull->pass_vent_level;
    } else if (fieldName == "pass_back_sooth_onoff") {
        return this->pSeatCmftFull->pass_back_sooth_onoff;
    } else if (fieldName == "pass_back_sooth_mode") {
        return this->pSeatCmftFull->pass_back_sooth_mode;
    } else if (fieldName == "pass_massg_onoff") {
        return this->pSeatCmftFull->pass_massg_onoff;
    } else if (fieldName == "pass_massg_str") {
        return this->pSeatCmftFull->pass_massg_str;
    } else if (fieldName == "pass_massg_mode") {
        return this->pSeatCmftFull->pass_massg_mode;
    } else if (fieldName == "reserved") {
        return this->pSeatCmftFull->reserved;
    } else {
        return -1;
    }
    return -1;
}

int ConfMMapClass::setSeatCmftFullEnumBits(const std::string& fieldName, int value)
{
    if (this->pSeatCmftFull == NULL) {
        LOG_Err("setSeatCmftFullEnumBits pSeatCmftFull is NULL\n");
        return -1;
    }
	mprotect(pSeatCmftFull, sizeof(SeatCmftFullEnumBits), PROT_READ | PROT_WRITE);
    if (fieldName == "drvr_heat_onoff") {
        this->pSeatCmftFull->drvr_heat_onoff = value;
    } else if (fieldName == "drvr_heat_level") {
        this->pSeatCmftFull->drvr_heat_level = value;
    } else if (fieldName == "drvr_vent_onoff") {
        this->pSeatCmftFull->drvr_vent_onoff = value;
    } else if (fieldName == "drvr_vent_level") {
        this->pSeatCmftFull->drvr_vent_level = value;
    } else if (fieldName == "drvr_back_sooth_onoff") {
        this->pSeatCmftFull->drvr_back_sooth_onoff = value;
    } else if (fieldName == "drvr_back_sooth_mode") {
        this->pSeatCmftFull->drvr_back_sooth_mode = value;
    } else if (fieldName == "drvr_massg_onoff") {
        this->pSeatCmftFull->drvr_massg_onoff = value;
    } else if (fieldName == "drvr_massg_str") {
        this->pSeatCmftFull->drvr_massg_str = value;
    } else if (fieldName == "drvr_massg_mode") {
        this->pSeatCmftFull->drvr_massg_mode = value;
    } else if (fieldName == "pass_heat_onoff") {
        this->pSeatCmftFull->pass_heat_onoff = value;
    } else if (fieldName == "pass_heat_level") {
        this->pSeatCmftFull->pass_heat_level = value;
    } else if (fieldName == "pass_vent_onoff") {
        this->pSeatCmftFull->pass_vent_onoff = value;
    } else if (fieldName == "pass_vent_level") {
        this->pSeatCmftFull->pass_vent_level = value;
    } else if (fieldName == "pass_back_sooth_onoff") {
        this->pSeatCmftFull->pass_back_sooth_onoff = value;
    } else if (fieldName == "pass_back_sooth_mode") {
        this->pSeatCmftFull->pass_back_sooth_mode = value;
    } else if (fieldName == "pass_massg_onoff") {
        this->pSeatCmftFull->pass_massg_onoff = value;
    } else if (fieldName == "pass_massg_str") {
        this->pSeatCmftFull->pass_massg_str = value;
    } else if (fieldName == "pass_massg_mode") {
        this->pSeatCmftFull->pass_massg_mode = value;
    } else {
        LOG_Err("Invalid field name: %s\n", fieldName.c_str());
    }

    // 同步内存映射
    if (msync(pSeatCmftFull, sizeof(SeatCmftFullEnumBits), MS_SYNC | MS_INVALIDATE) == 0) {
        LOG_Dbg("pSeatCmftFull msync success \n");
		mprotect(pSeatCmftFull, sizeof(SeatCmftFullEnumBits), PROT_READ);
        return 0;
    } else {
        LOG_Err("pSeatCmftFull msync failure \n");
		mprotect(pSeatCmftFull, sizeof(SeatCmftFullEnumBits), PROT_READ);
        return -1;
    }
}

bool ConfMMapClass::flushBCMInfo(EM_MsgM2A_BcmField bcmField, uint8_t value)
{
	bool ret = true;
    switch (bcmField) {
    case FIELD_M2A_CGW_RemoteStartFailureReason: {
        pBCMFieldShm->CGW_RemoteStartFailureReason = value;
    } break;
    case FIELD_M2A_CGW_ExitRemoteModeReason: {
        pBCMFieldShm->CGW_ExitRemoteModeReason = value;
    } break;
    case FIELD_M2A_RCF_IGOn: {
        pBCMFieldShm->RCF_IGOn = value;
    } break;
    case FIELD_M2A_RCF_IGOff: {
        pBCMFieldShm->RCF_IGOff = value;
    } break;
    case FIELD_M2A_RemoteIGOffFailReason: {
        pBCMFieldShm->RemoteIGOffFailReason = value;
    } break;
    case FIELD_M2A_LightLevelAdj: {
        pBCMFieldShm->LightLevelAdj = value;
    } break;
    case FIELD_M2A_ExteriorLightInd: {
        pBCMFieldShm->ExteriorLightInd = value;
    } break;
    case FIELD_M2A_LowBeamCmd: {
        pBCMFieldShm->LowBeamCmd = value;
    } break;
    case FIELD_M2A_FogBeamCmd: {
        pBCMFieldShm->FogBeamCmd = value;
    } break;
    case FIELD_M2A_FrontPositionLight: {
        pBCMFieldShm->FrontPositionLight = value;
    } break;
    case FIELD_M2A_Carmod: {
        pBCMFieldShm->Carmod = value;
    } break;
    case FIELD_M2A_RLSLINCommunicationErr: {
        pBCMFieldShm->RLSLINCommunicationErr = value;
    } break;
    case FIELD_M2A_CFG_WiperType: {
        pBCMFieldShm->CFG_WiperType = value;
    } break;
    case FIELD_M2A_FrntWiprWashEnaSts: {
        pBCMFieldShm->FrntWiprWashEnaSts = value;
    } break;
    case FIELD_M2A_FrntWiprEnaSts: {
        pBCMFieldShm->FrntWiprEnaSts = value;
    } break;
    case FIELD_M2A_CarLockWindowsCloseFunInd: {
        pBCMFieldShm->CarLockWindowsCloseFunInd = value;
    } break;
    case FIELD_M2A_RemPwrOnTiSetFb: {
        pBCMFieldShm->RemPwrOnTiSetFb = value;
    } break;
    case FIELD_M2A_CGW_AllWin_AutoCloseResultFb: {
        pBCMFieldShm->CGW_AllWin_AutoCloseResultFb = value;
    } break;
    default:
		ret = false;
        break;
    }
	return ret;
}

Ipcf2_MsgM2A_Bcm ConfMMapClass::getBCMInfo() const
{
	Ipcf2_MsgM2A_Bcm tmp = {0};
    memcpy(&tmp, this->pBCMFieldShm, sizeof (Ipcf2_MsgM2A_Bcm));
    return tmp;
}

}//namespace confMMap
