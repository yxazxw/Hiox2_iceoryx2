/**
 ** 作者： 黄涌涛 <huangyongtao@hangsheng.com.cn>
 **
 ** 文件： ConfMMapClass.h
 ** 描述：共享内存读写
 ** 日期: 2019-10-24

** 作者： 高伟 <gaowei@hangsheng.com.cn>
**
** 文件： ConfMMapClass.h
** 描述： 根据 一汽奔腾E541要求进行了相关修改
		增加了获取can数据的方法:  printCaninfoByCanid getCanValByStartBit
** 日期: 2025-02-06
**/

#ifndef CONFMMAPCLASS_H
#define CONFMMAPCLASS_H

#include <stdint.h>
#include <string>
#include <memory.h>
#include <vector>
#include <array>
#include "IntelCanUtil.h"
#include <sstream>
#include <map>
#include <semaphore.h>
#include <thread>
#include <tuple>
#include <functional>

using namespace std;


class ICanUtil;
namespace confMMap {

typedef uint8_t BYTE;
typedef uint16_t WORD;
typedef uint32_t DWORD;
typedef uint64_t LLWORD;

//需要的一些数据的长度 VIN IMEI ...
constexpr int VIN_CODE_LEN 	= 17;
constexpr int ICCID_LEN 	= 20;
constexpr int IMEI_LEN 		= 32;
constexpr int IMSI_LEN 		= 16;
constexpr int TBOX_SN_LEN 	= 26;
constexpr int TBOX_MCU_VERSION_LEN 			= 32;
constexpr int TBOX_HARDWARE_VERSION_LEN 	= 10;
constexpr int MAX_CAN_SIZE  =64;
constexpr int PHONE_NUMBER  =82;
constexpr int SYSTEM_CONFIG  =8;
constexpr int PACKBAR_CODE  =24;

using LogCallback = std::function<void(string)>;

/*CAN 矩阵信息*/
/*  
	ACU_1 0x152 8   消息名  消息值 消息长度
	BYTE Checksum_ACU_1:8; // (1, 0)  [0,255] 0|8
	类型BYTE 信号名Checksum_ACU_1 所占位数8; (系数，偏移量)(1, 0) 
	最小值，最大值 [0,255]   起始位0|长度8
*/
#pragma pack(push, 1)


typedef struct caninfo
{
	// ACU_1 0x152 8
	BYTE ACU_1_Valid:1;
	BYTE Checksum_ACU_1:8; // (1, 0)  [0,255] 0|8
	BYTE LiveCounter_ACU_1:4; // (1, 0)  [0,15] 8|4
	BYTE CrashInfo:1; // (1, 0)  [0,1] 16|1
	BYTE SysSt_ACU:2; // (1, 0)  [0,3] 17|2
	BYTE SeatbeltWarningCmd_Driver:2; // (1, 0)  [0,3] 19|2
	BYTE SeatbeltWarningCmd_Passenger:2; // (1, 0)  [0,3] 21|2
	BYTE SeatbeltWarningCmd_RL:3; // (1, 0)  [0,7] 26|3
	BYTE SeatbeltWarningCmd_RM:3; // (1, 0)  [0,7] 29|3
	BYTE SeatbeltWarningCmd_RR:3; // (1, 0)  [0,7] 32|3
	BYTE PassengerSeatOccupySt:1; // (1, 0)  [0,1] 36|1
	BYTE SeatOccupySt_RL:1; // (1, 0)  [0,1] 37|1
	BYTE SeatOccupySt_RM:1; // (1, 0)  [0,1] 38|1
	BYTE SeatOccupySt_RR:1; // (1, 0)  [0,1] 39|1
	BYTE SeatBeltSt_RL:1; // (1, 0)  [0,1] 40|1
	BYTE SeatBeltSt_RM:1; // (1, 0)  [0,1] 41|1
	BYTE SeatBeltSt_RR:1; // (1, 0)  [0,1] 42|1
	BYTE SeatBeltSt_Passenger:2; // (1, 0)  [0,3] 48|2
      
	// ACU_Diag_Req 0x7f1 64
	BYTE ACU_Diag_Req_Valid:1;
	BYTE ACU_Phy_Req_Data:8; // (1, 0)  [0,255] 504|8
      
	// ACU_Diag_Resp 0x7f9 64
	BYTE ACU_Diag_Resp_Valid:1;
	BYTE ACU_Phy_Resp_Data:8; // (1, 0)  [0,255] 504|8
      
	// ADC_1 0x216 16
	BYTE ADC_1_Valid:1;
	BYTE Checksum_ADC_1:8; // (1, 0)  [0,255] 0|8
	BYTE LiveCounter_ADC_1:4; // (1, 0)  [0,15] 8|4
	BYTE ADC_CoolingFlowReq:8; // (0.25, 0)  [0,12] 16|8
	BYTE ADC_CoolingFlowReqSt:1; // (1, 0)  [0,1] 24|1
      
	// ADC_2 0x29b 64
	BYTE ADC_2_Valid:1;
	BYTE PktType:8; // (1, 0)  [0,127] 0|8
	BYTE RunMode:2; // (1, 0)  [0,3] 8|2
	BYTE Ver:6; // (1, 0)  [0,63] 10|6
	BYTE DmStatus0:8; // (1, 0)  [0,254] 16|8
	BYTE DmStatus1:8; // (1, 0)  [0,254] 24|8
	BYTE DmStatus2:8; // (1, 0)  [0,254] 32|8
	BYTE DmStatus3:8; // (1, 0)  [0,254] 40|8
	BYTE DmStatus4:8; // (1, 0)  [0,254] 48|8
	BYTE DmStatus5:8; // (1, 0)  [0,254] 56|8
	BYTE SubSys3RstReason:8; // (1, 0)  [0,254] 64|8
	BYTE LogicFsmState:8; // (1, 0)  [0,254] 72|8
	BYTE SubSys1HeartStatus:1; // (1, 0)  [0,1] 80|1
	BYTE SubSys2HeartStatus:1; // (1, 0)  [0,1] 81|1
	BYTE VoltEnv:1; // (1, 0)  [0,1] 82|1
	BYTE TempEnv:1; // (1, 0)  [0,1] 83|1
	BYTE DmLogicEnv:1; // (1, 0)  [0,1] 84|1
	BYTE DmPwrCntEnv:1; // (1, 0)  [0,1] 85|1
	BYTE EnvResv:2; // (1, 0)  [0,0] 86|2
	WORD Volt0Val:16; // (1, 0)  [0,40] 88|16
	WORD Volt1Val:16; // (1, 0)  [0,40] 104|16
	WORD DomainTemp1H:16; // (1, 0)  [0,96] 120|16
	WORD DomainTemp1L:16; // (1, 0)  [0,96] 136|16
	WORD DomainTemp2H:16; // (1, 0)  [0,96] 152|16
	WORD DomainTemp2L:16; // (1, 0)  [0,96] 168|16
	WORD DomainTemp3H:16; // (1, 0)  [0,96] 184|16
	WORD DomainTemp3L:16; // (1, 0)  [0,96] 200|16
	BYTE Power0Status:4; // (1, 0)  [0,15] 216|4
	BYTE Power1Status:4; // (1, 0)  [0,15] 220|4
	BYTE IOPowerStatus:4; // (1, 0)  [0,15] 224|4
	BYTE CtrlPowerStatus:4; // (1, 0)  [0,15] 228|4
	BYTE DmAccEnSignal:1; // (1, 0)  [0,1] 232|1
	BYTE DmPwr1EnSignal0:1; // (1, 0)  [0,1] 233|1
	BYTE DmPwr1EnSignal1:1; // (1, 0)  [0,1] 234|1
	BYTE DmPwr2EnSignal:1; // (1, 0)  [0,1] 235|1
	BYTE DmEnSignalResv:4; // (1, 0)  [0,0] 236|4
	BYTE DmPwr1FaultSignal0:1; // (1, 0)  [0,1] 240|1
	BYTE DmPwr1FaultSignal1:1; // (1, 0)  [0,1] 241|1
	BYTE DmPmu1FaultSignal0:1; // (1, 0)  [0,1] 242|1
	BYTE DmPmu1FaultSignal1:1; // (1, 0)  [0,1] 243|1
	BYTE DmPmu2FaultSignal0:1; // (1, 0)  [0,1] 244|1
	BYTE DmPmu2FaultSignal1:1; // (1, 0)  [0,1] 245|1
	BYTE DmFaultSignalResv:2; // (1, 0)  [0,0] 246|2
	BYTE DmPwr1AdcState0:1; // (1, 0)  [0,1] 248|1
	BYTE DmPwr1AdcState1:1; // (1, 0)  [0,1] 249|1
	BYTE DmPwr2AdcState0:1; // (1, 0)  [0,1] 250|1
	BYTE DmPwr2AdcState1:1; // (1, 0)  [0,1] 251|1
	BYTE Pmu1VoltAdcState0:1; // (1, 0)  [0,1] 252|1
	BYTE Pmu1VoltAdcState1:1; // (1, 0)  [0,1] 253|1
	BYTE Pmu2VoltAdcState0:1; // (1, 0)  [0,1] 254|1
	BYTE Pmu2VoltAdcState1:1; // (1, 0)  [0,1] 255|1
	BYTE LSubSysPwrOnReason:3; // (1, 0)  [0,7] 256|3
	BYTE LNmState:1; // (1, 0)  [0,1] 259|1
	BYTE LRecoveryState:1; // (1, 0)  [0,1] 260|1
	BYTE LLogicSlpState:1; // (1, 0)  [0,1] 261|1
	BYTE LPwrOnMonEnable:1; // (1, 0)  [0,1] 262|1
	BYTE LRsvBit:1; // (1, 0)  [0,0] 263|1
	BYTE LSysMonitorState:4; // (1, 0)  [0,15] 264|4
	BYTE Lreserved:4; // (1, 0)  [0,0] 268|4
	BYTE LPwrOnTimeOutCnt:4; // (1, 0)  [0,15] 272|4
	BYTE LWakeUpTimeoutCnt:4; // (1, 0)  [0,15] 276|4
	BYTE LSleepTimeoutCnt:4; // (1, 0)  [0,15] 280|4
	BYTE LSleepSubSys2_TOC:4; // (1, 0)  [0,15] 284|4
	BYTE LPowerOnCnt:4; // (1, 0)  [0,15] 288|4
	BYTE LWakeUpCnt:4; // (1, 0)  [0,15] 292|4
	BYTE LSleepCnt:4; // (1, 0)  [0,15] 296|4
	BYTE LSubSys2SleepCnt:4; // (1, 0)  [0,15] 300|4
	BYTE LPowerOnAbortCnt:4; // (1, 0)  [0,15] 304|4
	BYTE LWakeUpAbortCnt:4; // (1, 0)  [0,15] 308|4
	BYTE LSleepAbortCnt:4; // (1, 0)  [0,15] 312|4
	BYTE LSys2SleepAbortCnt:4; // (1, 0)  [0,15] 316|4
	WORD LpmReservedByte:16; // (1, 0)  [0,65535] 320|16
	BYTE SmHssState:8; // (1, 0)  [0,255] 336|8
	BYTE SmArbitOper:6; // (1, 0)  [0,63] 344|6
	BYTE SmArbitRes:2; // (1, 0)  [0,3] 350|2
	BYTE SmAutoPowerOnSoc:1; // (1, 0)  [0,1] 352|1
	BYTE SmFmEnableA:1; // (1, 0)  [0,1] 353|1
	BYTE SmSwitchLoaderEnb:1; // (1, 0)  [0,1] 354|1
	BYTE SmEnableSwtchSt:1; // (1, 0)  [0,1] 355|1
	BYTE SmfwUpg:1; // (1, 0)  [0,1] 356|1
	BYTE SmUpgradeFlag:1; // (1, 0)  [0,1] 357|1
	BYTE SmOfflineMode:1; // (1, 0)  [0,1] 358|1
	BYTE SmCommCtlMode:1; // (1, 0)  [0,1] 359|1
	BYTE SmRsvBits:6; // (1, 0)  [0,0] 360|6
	BYTE SmProdlineMode:1; // (1, 0)  [0,1] 366|1
	BYTE SmFbdSocPwrOn:1; // (1, 0)  [0,1] 367|1
	BYTE SmOpType:6; // (1, 0)  [0,63] 368|6
	BYTE SmRsvBit:1; // (1, 0)  [0,0] 374|1
	BYTE SmFmEnableB:1; // (1, 0)  [0,1] 375|1
	BYTE SmOpReason:8; // (1, 0)  [0,255] 376|8
	BYTE SmOpResult:3; // (1, 0)  [0,7] 384|3
	BYTE SmHbeatRxState:1; // (1, 0)  [0,1] 387|1
	BYTE SmPsmDisableBit:4; // (1, 0)  [0,15] 388|4
	BYTE SmHeartBeatContent:4; // (1, 0)  [0,15] 392|4
	BYTE SmHeartbeatSocMap:4; // (1, 0)  [0,15] 396|4
	BYTE TIME_MONTH:4; // (1, 0)  [0,15] 400|4
	WORD TIME_YEAR:12; // (1, 0)  [0,4095] 404|12
	BYTE TIME_DAY:8; // (1, 0)  [0,255] 416|8
	BYTE TIME_Hour:8; // (1, 0)  [0,255] 424|8
	BYTE TIME_Minute:8; // (1, 0)  [0,255] 432|8
	BYTE TIME_Second:8; // (1, 0)  [0,255] 440|8
	BYTE StartUpCnt:8; // (1, 0)  [0,255] 448|8
	BYTE SsStatus0:8; // (1, 0)  [0,255] 456|8
	BYTE SsStatus1:8; // (1, 0)  [0,255] 464|8
	BYTE SsStatus2:8; // (1, 0)  [0,255] 472|8
	BYTE SsStatus3:8; // (1, 0)  [0,255] 480|8
	BYTE SsStatus4:8; // (1, 0)  [0,255] 488|8
	BYTE SsStatus5:8; // (1, 0)  [0,255] 496|8
	BYTE SsStatus6:8; // (1, 0)  [0,255] 504|8
      
	// ADC_3 0x29c 64
	BYTE ADC_3_Valid:1;
	BYTE AlarmPktType:8; // (1, 0)  [0,255] 0|8
	BYTE AlarmPktCount:8; // (1, 0)  [0,255] 8|8
	BYTE AlarmNum:8; // (1, 0)  [0,255] 16|8
	WORD AlarmFaultId0:16; // (1, 0)  [0,65535] 24|16
	WORD AlarmKeyPara0:16; // (1, 0)  [0,65535] 40|16
	WORD AlarmFaultId1:16; // (1, 0)  [0,65535] 56|16
	WORD AlarmKeyPara1:16; // (1, 0)  [0,65535] 72|16
	WORD AlarmFaultId2:16; // (1, 0)  [0,65535] 88|16
	WORD AlarmKeyPara2:16; // (1, 0)  [0,65535] 104|16
	WORD AlarmFaultId3:16; // (1, 0)  [0,65535] 120|16
	WORD AlarmKeyPara3:16; // (1, 0)  [0,65535] 136|16
	WORD AlarmFaultId4:16; // (1, 0)  [0,65535] 152|16
	WORD AlarmKeyPara4:16; // (1, 0)  [0,65535] 168|16
	WORD AlarmFaultId5:16; // (1, 0)  [0,65535] 184|16
	WORD AlarmKeyPara5:16; // (1, 0)  [0,65535] 200|16
	WORD AlarmFaultId6:16; // (1, 0)  [0,65535] 216|16
	WORD AlarmKeyPara6:16; // (1, 0)  [0,65535] 232|16
	WORD AlarmFaultId7:16; // (1, 0)  [0,65535] 248|16
	WORD AlarmKeyPara7:16; // (1, 0)  [0,65535] 264|16
	WORD AlarmFaultId8:16; // (1, 0)  [0,65535] 280|16
	WORD AlarmKeyPara8:16; // (1, 0)  [0,65535] 296|16
	WORD AlarmFaultId9:16; // (1, 0)  [0,65535] 312|16
	WORD AlarmKeyPara9:16; // (1, 0)  [0,65535] 328|16
	WORD AlarmFaultId10:16; // (1, 0)  [0,65535] 344|16
	WORD AlarmKeyPara10:16; // (1, 0)  [0,65535] 360|16
	WORD AlarmFaultId11:16; // (1, 0)  [0,65535] 376|16
	WORD AlarmKeyPara11:16; // (1, 0)  [0,65535] 392|16
	WORD AlarmFaultId12:16; // (1, 0)  [0,65535] 408|16
	WORD AlarmKeyPara12:16; // (1, 0)  [0,65535] 424|16
	WORD AlarmFaultId13:16; // (1, 0)  [0,65535] 440|16
	WORD AlarmKeyPara13:16; // (1, 0)  [0,65535] 456|16
	WORD AlarmFaultId14:16; // (1, 0)  [0,65535] 472|16
	WORD AlarmKeyPara14:16; // (1, 0)  [0,65535] 488|16
	BYTE AlarmRsv:8; // (1, 0)  [0,255] 504|8
      
	// ADC_4 0x29d 64
	BYTE ADC_4_Valid:1;
	BYTE EventType:8; // (1, 0)  [0,255] 0|8
	BYTE EventSubModule:8; // (1, 0)  [0,255] 8|8
	BYTE EventInfo0:8; // (1, 0)  [0,255] 16|8
	BYTE EventInfo1:8; // (1, 0)  [0,255] 24|8
	BYTE EventInfo2:8; // (1, 0)  [0,255] 32|8
	BYTE EventInfo3:8; // (1, 0)  [0,255] 40|8
	BYTE EventInfo4:8; // (1, 0)  [0,255] 48|8
	BYTE EventInfo5:8; // (1, 0)  [0,255] 56|8
	BYTE EventInfo6:8; // (1, 0)  [0,255] 64|8
	BYTE EventInfo7:8; // (1, 0)  [0,255] 72|8
	BYTE EventInfo8:8; // (1, 0)  [0,255] 80|8
	BYTE EventInfo9:8; // (1, 0)  [0,255] 88|8
	BYTE EventInfo10:8; // (1, 0)  [0,255] 96|8
	BYTE EventInfo11:8; // (1, 0)  [0,255] 104|8
	BYTE EventInfo12:8; // (1, 0)  [0,255] 112|8
	BYTE EventInfo13:8; // (1, 0)  [0,255] 120|8
	BYTE EventInfo14:8; // (1, 0)  [0,255] 128|8
	BYTE EventInfo15:8; // (1, 0)  [0,255] 136|8
	BYTE EventInfo16:8; // (1, 0)  [0,255] 144|8
	BYTE EventInfo17:8; // (1, 0)  [0,255] 152|8
	BYTE EventInfo18:8; // (1, 0)  [0,255] 160|8
	BYTE EventInfo19:8; // (1, 0)  [0,255] 168|8
	BYTE EventInfo20:8; // (1, 0)  [0,255] 176|8
	BYTE EventInfo21:8; // (1, 0)  [0,255] 184|8
	BYTE EventInfo22:8; // (1, 0)  [0,255] 192|8
	BYTE EventInfo23:8; // (1, 0)  [0,255] 200|8
	BYTE EventInfo24:8; // (1, 0)  [0,255] 208|8
	BYTE EventInfo25:8; // (1, 0)  [0,255] 216|8
	BYTE EventInfo26:8; // (1, 0)  [0,255] 224|8
	BYTE EventInfo27:8; // (1, 0)  [0,255] 232|8
	BYTE EventInfo28:8; // (1, 0)  [0,255] 240|8
	BYTE EventInfo29:8; // (1, 0)  [0,255] 248|8
	BYTE EventInfo30:8; // (1, 0)  [0,255] 256|8
	BYTE EventInfo31:8; // (1, 0)  [0,255] 264|8
	BYTE EventInfo32:8; // (1, 0)  [0,255] 272|8
	BYTE EventInfo33:8; // (1, 0)  [0,255] 280|8
	BYTE EventInfo34:8; // (1, 0)  [0,255] 288|8
	BYTE EventInfo35:8; // (1, 0)  [0,255] 296|8
	BYTE EventInfo36:8; // (1, 0)  [0,255] 304|8
	BYTE EventInfo37:8; // (1, 0)  [0,255] 312|8
	BYTE EventInfo38:8; // (1, 0)  [0,255] 320|8
	BYTE EventInfo39:8; // (1, 0)  [0,255] 328|8
	BYTE EventInfo40:8; // (1, 0)  [0,255] 336|8
	BYTE EventInfo41:8; // (1, 0)  [0,255] 344|8
	BYTE EventInfo42:8; // (1, 0)  [0,255] 352|8
	BYTE EventInfo43:8; // (1, 0)  [0,255] 360|8
	BYTE EventInfo44:8; // (1, 0)  [0,255] 368|8
	BYTE EventInfo45:8; // (1, 0)  [0,255] 376|8
	BYTE EventInfo46:8; // (1, 0)  [0,255] 384|8
	BYTE EventInfo47:8; // (1, 0)  [0,255] 392|8
	BYTE EventInfo48:8; // (1, 0)  [0,255] 400|8
	BYTE EventInfo49:8; // (1, 0)  [0,255] 408|8
	BYTE EventInfo50:8; // (1, 0)  [0,255] 416|8
	BYTE EventInfo51:8; // (1, 0)  [0,255] 424|8
	BYTE EventInfo52:8; // (1, 0)  [0,255] 432|8
	BYTE EventInfo53:8; // (1, 0)  [0,255] 440|8
	BYTE EventInfo54:8; // (1, 0)  [0,255] 448|8
	BYTE EventInfo55:8; // (1, 0)  [0,255] 456|8
	BYTE EventInfo56:8; // (1, 0)  [0,255] 464|8
	BYTE EventInfo57:8; // (1, 0)  [0,255] 472|8
	BYTE EventInfo58:8; // (1, 0)  [0,255] 480|8
	BYTE EventInfo59:8; // (1, 0)  [0,255] 488|8
	BYTE EventInfo60:8; // (1, 0)  [0,255] 496|8
	BYTE EventInfo61:8; // (1, 0)  [0,255] 504|8
      
	// ADC_Diag_Req 0x7a5 64
	BYTE ADC_Diag_Req_Valid:1;
	BYTE ADC_Phy_Req_Data:8; // (1, 0)  [0,255] 504|8
      
	// ADC_Diag_Resp 0x7ad 64
	BYTE ADC_Diag_Resp_Valid:1;
	BYTE ADC_Phy_Resp_Data:8; // (1, 0)  [0,255] 504|8
      
	// ADC_indentify 0x73 16
	BYTE ADC_indentify_Valid:1;
	BYTE MessageType_ADC_GW:3; // (1, 0)  [0,7] 0|3
	BYTE IdentifyReq_ADC_GW:1; // (1, 0)  [0,1] 3|1
	LLWORD Key_ADC_GW:64; // (1, 0)  [0,0] 8|64
      
	// AMP_Diag_Req 0x746 64
	BYTE AMP_Diag_Req_Valid:1;
	BYTE AMP_Phy_Req_Data:8; // (1, 0)  [0,255] 504|8
      
	// AMP_Diag_Resp 0x74e 64
	BYTE AMP_Diag_Resp_Valid:1;
	BYTE AMP_Phy_Resp_Data:8; // (1, 0)  [0,255] 504|8
      
	// APA_1 0x122 16
	BYTE APA_1_Valid:1;
	BYTE Checksum_APA_1:8; // (1, 0)  [0,255] 0|8
	BYTE LiveCounter_APA_1:4; // (1, 0)  [0,15] 8|4
	WORD StopDistance:12; // (1, 0)  [0,4095] 16|12
	BYTE APA_RCP_EPASt:4; // (1, 0)  [0,15] 28|4
	BYTE SpeedLimitation:6; // (0.1, 0)  [0,6.3] 32|6
	BYTE APABrakeModeSt:3; // (1, 0)  [0,7] 40|3
	BYTE FailureBrakeMode:2; // (1, 0)  [0,3] 43|2
	BYTE TargetGearRequest_PSC:3; // (1, 0)  [0,7] 45|3
	WORD SteeringWAngleReq_APA:13; // (0.1, 0)  [0,780] 48|13
	BYTE SteeringWAngleSignReq_APA:1; // (1, 0)  [0,1] 61|1
	BYTE EPSControlRequest:2; // (1, 0)  [0,3] 62|2
	BYTE BrakeFunctionMode:4; // (1, 0)  [0,15] 64|4
	BYTE APA_FunctionIndication:4; // (1, 0)  [0,15] 68|4
	BYTE APA_Parkingspace_Type_Current:2; // (1, 0)  [0,3] 72|2
	BYTE APA_Parkingspace_Type_Last:2; // (1, 0)  [0,3] 74|2
      
	// APA_2 0x173 16
	BYTE APA_2_Valid:1;
	BYTE Checksum_APA_2:8; // (1, 0)  [0,255] 0|8
	BYTE LiveCounter_APA_2:4; // (1, 0)  [0,15] 8|4
	BYTE APA_Quit_Indication:5; // (1, 0)  [0,31] 16|5
	BYTE APA_Recover_INT_Indication:3; // (1, 0)  [0,7] 21|3
	BYTE APA_ButtonSt:1; // (1, 0)  [0,1] 24|1
	BYTE APA_Parkslot_State:2; // (1, 0)  [0,3] 28|2
	BYTE RearMirrorFoldReq:2; // (1, 0)  [0,3] 30|2
	BYTE APA_Process_bar:7; // (1, 0)  [0,100] 32|7
	BYTE SysTextinfo_APA:7; // (1, 0)  [0,127] 40|7
	BYTE APA_SelectedSide:4; // (1, 0)  [0,15] 48|4
	BYTE LightHornReq:2; // (1, 0)  [0,3] 60|2
      
	// APC_1 0x90 8
	BYTE APC_1_Valid:1;
	BYTE Checksum_APC_1:8; // (1, 0)  [0,255] 0|8
	BYTE LiveCounter_APC_1:4; // (1, 0)  [0,15] 8|4
	WORD SteeringWheelAngleReq_LateralControl:15; // (0.04375, 0)  [0,1433.51] 16|15
	BYTE SteeringWheelAngleReqSign_LateralControl:1; // (1, 0)  [0,1] 31|1
	WORD MaxTorqueReq_LateralControl:10; // (0.01, 0)  [0,10] 32|10
	BYTE MaxTorqueReqSign_LateralControl:1; // (1, 0)  [0,1] 42|1
	BYTE SteeringWheelAngleReqSt_LateralControl:1; // (1, 0)  [0,1] 43|1
	WORD MinTorqueReq_LateralControl:10; // (0.01, 0)  [0,10] 48|10
	BYTE MinTorqueReqSign_LateralControl:1; // (1, 0)  [0,1] 58|1
      
	// APC_2 0x11f 24
	BYTE APC_2_Valid:1;
	BYTE Checksum_APC_2:8; // (1, 0)  [0,255] 0|8
	BYTE LiveCounter_APC_2:4; // (1, 0)  [0,15] 8|4
	WORD DecelerationRequest:10; // (0.01, -10.21)  [-10.21,0] 16|10
	BYTE DecelerationRequestSt:2; // (1, 0)  [0,3] 26|2
	BYTE WorkingSt_AEB:2; // (1, 0)  [0,3] 28|2
	BYTE ErrorSt_AEB:1; // (1, 0)  [0,1] 30|1
	BYTE ErrorSt_ACC:1; // (1, 0)  [0,1] 31|1
	WORD TorqueRequest_ACC:12; // (2.5, 0)  [0,10232.5] 32|12
	BYTE TorqueRequestSt_ACC:1; // (1, 0)  [0,1] 44|1
	BYTE WorkingSt_ACC:3; // (1, 0)  [0,7] 45|3
	BYTE StandstillRequest_ACC:1; // (1, 0)  [0,1] 48|1
	BYTE ABPReq:1; // (1, 0)  [0,1] 49|1
	BYTE AWBReq:1; // (1, 0)  [0,1] 50|1
	BYTE AWBlevel:3; // (1, 0)  [0,7] 51|3
	BYTE ABAReq:1; // (1, 0)  [0,1] 54|1
	BYTE ACCFunctionLimitSt:1; // (1, 0)  [0,1] 55|1
	BYTE ABAlevel:3; // (1, 0)  [0,7] 56|3
	BYTE Mode_AEB:3; // (1, 0)  [0,7] 59|3
	BYTE WorkingSt_FCW:2; // (1, 0)  [0,3] 62|2
	BYTE ErrorSt_FCW:1; // (1, 0)  [0,1] 64|1
	BYTE WarningCmd_FCW:2; // (1, 0)  [0,3] 65|2
	BYTE SensitivityInd_FCW:2; // (1, 0)  [0,3] 67|2
	BYTE Intervention_LDP:2; // (1, 0)  [0,3] 72|2
	BYTE WorkingSt_LDP:2; // (1, 0)  [0,3] 74|2
	BYTE ErrorSt_LDP:1; // (1, 0)  [0,1] 76|1
	BYTE TakeOverTip_LCK:1; // (1, 0)  [0,1] 77|1
	BYTE HandsOffTip_LatCtrl:2; // (1, 0)  [0,3] 78|2
	BYTE Mode_ELK_Intervention:2; // (1, 0)  [0,3] 80|2
	BYTE WorkingSt_ELK:3; // (1, 0)  [0,7] 83|3
	BYTE ErrorSt_ELK:1; // (1, 0)  [0,1] 86|1
	BYTE Intervention_ELK:2; // (1, 0)  [0,3] 88|2
	BYTE WarningCmd_Line:3; // (1, 0)  [0,7] 90|3
	BYTE ErrorSt_SACC:1; // (1, 0)  [0,1] 93|1
	BYTE WorkingSt_SACC:3; // (1, 0)  [0,7] 96|3
	BYTE ACCTargetAcceleration:8; // (0.05, -5)  [-5,7.65] 104|8
	BYTE TargetA_UpLimit:7; // (0.05, 0)  [0,6.25] 112|7
	BYTE TargetA_UpLimitReq:1; // (1, 0)  [0,1] 119|1
	BYTE TargetA_DownLimit:7; // (0.05, 0)  [0,6.25] 120|7
	BYTE TargetAGradient_MaxLimit:7; // (0.1, 0)  [0,12.5] 128|7
	BYTE TargetAGradient_MinLimit:7; // (0.1, -12.5)  [-12.5,0] 136|7
	BYTE ShutdownMode:2; // (1, 0)  [0,3] 144|2
	BYTE ACCMode_ESP:3; // (1, 0)  [0,7] 146|3
	BYTE BrakePreferReq:1; // (1, 0)  [0,1] 149|1
	BYTE DriveAwayReq:1; // (1, 0)  [0,1] 151|1
	BYTE DecToStopReq:1; // (1, 0)  [0,1] 152|1
	BYTE ACCMode_IC:3; // (1, 0)  [0,7] 153|3
	BYTE WorkingSt_SGW:2; // (1, 0)  [0,3] 156|2
	BYTE WarningCmd_SGW_Car:1; // (1, 0)  [0,1] 158|1
	BYTE WarningCmd_SGW_Trafficlights:1; // (1, 0)  [0,1] 159|1
      
	// APC_3 0x120 48
	BYTE APC_3_Valid:1;
	WORD Le_Line_latDistanceZero:12; // (0.015625, -32)  [-32,31.9844] 16|12
	WORD Le_Line_latDistanceFirst:13; // (0.000488281, -1.6)  [-1.6,1.59971] 28|13
	WORD Le_Line_latDistanceSecond:13; // (3.8147e-06, -0.015625)  [-0.015625,0.0156212] 41|13
	WORD Le_Line_latDistanceThird:12; // (3.8147e-06, -0.0078125)  [-0.0078125,0.0078087] 54|12
	WORD Le_Line_longDistanceToend:13; // (0.25, 0)  [0,255.75] 66|13
	WORD NeLe_Line_latDistanceZero:12; // (0.015625, -32)  [-32,31.9844] 80|12
	WORD NeLe_Line_latDistanceFirst:13; // (0.000488281, -1.6)  [-1.6,1.59971] 92|13
	WORD NeLe_Line_latDistanceSecond:13; // (3.8147e-06, -0.015625)  [-0.015625,0.0156212] 105|13
	WORD NeLe_Line_latDistanceThird:12; // (3.8147e-06, -0.0078125)  [-0.0078125,0.0078087] 118|12
	WORD NeLe_Line_longDistanceToend:13; // (0.25, 0)  [0,255.75] 130|13
	WORD Ri_Line_latDistanceZero:12; // (0.015625, -32)  [-32,31.9844] 144|12
	WORD Ri_Line_latDistanceFirst:13; // (0.000488281, -1.6)  [-1.6,1.59971] 156|13
	WORD Ri_Line_latDistanceSecond:13; // (3.8147e-06, -0.015625)  [-0.015625,0.0156212] 169|13
	WORD Ri_Line_latDistanceThird:12; // (3.8147e-06, -0.0078125)  [-0.0078125,0.0078087] 182|12
	WORD Ri_Line_longDistanceToend:13; // (0.25, 0)  [0,255.75] 194|13
	WORD NeRi_Line_latDistanceZero:12; // (0.015625, -32)  [-32,31.9844] 208|12
	WORD NeRi_Line_latDistanceFirst:13; // (0.000488281, -1.6)  [-1.6,1.59971] 220|13
	WORD NeRi_Line_latDistanceSecond:13; // (3.8147e-06, -0.015625)  [-0.015625,0.0156212] 233|13
	WORD NeRi_Line_latDistanceThird:12; // (3.8147e-06, -0.0078125)  [-0.0078125,0.0078087] 246|12
	WORD NeRi_Line_longDistanceToend:13; // (0.25, 0)  [0,255.75] 258|13
	WORD Le_Line_LaneStartPoint_x:13; // (0.025, 0)  [0,204.775] 272|13
	WORD NeLe_Line_LaneStartPoint_x:13; // (0.025, 0)  [0,204.775] 285|13
	WORD Ri_Line_LaneStartPoint_x:13; // (0.025, 0)  [0,204.775] 298|13
	WORD NeRi_Line_LaneStartPoint_x:13; // (0.025, 0)  [0,204.775] 311|13
	BYTE Le_Line_Type:2; // (1, 0)  [0,3] 324|2
	BYTE Ri_Line_Type:2; // (1, 0)  [0,3] 326|2
	BYTE NeLe_Line_Type:2; // (1, 0)  [0,3] 328|2
	BYTE NeRi_Line_Type:2; // (1, 0)  [0,3] 330|2
      
	// APC_4 0x176 8
	BYTE APC_4_Valid:1;
	BYTE LimitedVehicleSpeed_ISA:8; // (1, 0)  [0,253] 16|8
	BYTE WorkingSt_ISA:2; // (1, 0)  [0,3] 24|2
	BYTE WarningCmd_ISA:2; // (1, 0)  [0,3] 26|2
	BYTE ErrorSt_ISA:1; // (1, 0)  [0,1] 28|1
	BYTE SysTextinfo_IFC:3; // (1, 0)  [0,7] 29|3
	BYTE ErrorSt_IHC:1; // (1, 0)  [0,1] 38|1
	BYTE HighbeamReq_IHC:1; // (1, 0)  [0,1] 39|1
	BYTE Speed_limitation_board_type:2; // (1, 0)  [0,3] 40|2
	BYTE MPCBliSts:1; // (1, 0)  [0,1] 42|1
	BYTE SysTextinfo_MPC:3; // (1, 0)  [0,7] 43|3
      
	// APC_6 0x218 24
	BYTE APC_6_Valid:1;
	BYTE Checksum_APC_6:8; // (1, 0)  [0,255] 0|8
	BYTE LiveCounter_APC_6:4; // (1, 0)  [0,15] 8|4
	BYTE CruiseSpeedSetting_ACC:8; // (1, 0)  [0,253] 16|8
	BYTE TimeGapSetting:3; // (1, 0)  [0,7] 24|3
	BYTE ObjectSelect:1; // (1, 0)  [0,1] 27|1
	BYTE SysTextinfo:4; // (1, 0)  [0,15] 28|4
	BYTE CruiseStatus_SACC:1; // (1, 0)  [0,1] 32|1
	BYTE ExtremeEngySaveTip_ACC:1; // (1, 0)  [0,1] 33|1
	BYTE TakeOverReq:1; // (1, 0)  [0,1] 35|1
	BYTE WorkingSt_FCW_IBC:2; // (1, 0)  [0,3] 36|2
	BYTE ErrorSt_FCW_IBC:1; // (1, 0)  [0,1] 38|1
	BYTE WorkingSt_LDW:2; // (1, 0)  [0,3] 40|2
	BYTE WarningCmd_LDW:2; // (1, 0)  [0,3] 42|2
	BYTE LaneDetectSt:2; // (1, 0)  [0,3] 44|2
	BYTE SensitivityInd_LDW:2; // (1, 0)  [0,3] 46|2
	BYTE ErrorSt_LDW:1; // (1, 0)  [0,1] 48|1
	BYTE ADC_SWupgradeSt:2; // (1, 0)  [0,3] 49|2
	BYTE ADC_CamFOV_HeatReq:1; // (1, 0)  [0,1] 51|1
	BYTE LDWLDP_Response:2; // (1, 0)  [0,3] 58|2
	BYTE WorkingSt_ASL:2; // (1, 0)  [0,3] 60|2
	BYTE ErrorSt_ASL:1; // (1, 0)  [0,1] 62|1
	BYTE ASLReq:1; // (1, 0)  [0,1] 63|1
	BYTE ADAS_FrntTar1X_ACC:8; // (1, 0)  [0,255] 64|8
	BYTE ADAS_FrntTar1Y_ACC:5; // (0.5, -7)  [-7,7] 72|5
	BYTE ADAS_FrntTar1Typ_ACC:3; // (1, 0)  [0,7] 77|3
	BYTE ADAS_FrntTar2X_ACC:8; // (1, 0)  [0,255] 80|8
	BYTE ADAS_FrntTar2Y_ACC:5; // (0.5, -7)  [-7,7] 88|5
	BYTE ADAS_LeFrntTarX_ACC:8; // (1, 0)  [0,255] 96|8
	BYTE ADAS_LeFrntTarY_ACC:5; // (0.5, -7)  [-7,7] 104|5
	BYTE ADAS_LeFrntTarTyp_ACC:3; // (1, 0)  [0,7] 109|3
	BYTE ADAS_RiFrntTarX_ACC:8; // (1, 0)  [0,255] 112|8
	BYTE ADAS_RiFrntTarY_ACC:5; // (0.5, -7)  [-7,7] 120|5
	BYTE ADAS_RiFrntTarTyp_ACC:3; // (1, 0)  [0,7] 125|3
      
	// ATC_1 0x22a 48
	BYTE ATC_1_Valid:1;
	BYTE Checksum_ATC_1:8; // (1, 0)  [0,255] 0|8
	BYTE LiveCounter_ATC_1:4; // (1, 0)  [0,15] 8|4
	BYTE ATC_BlowerPower:8; // (10, 0)  [0,2530] 16|8
	WORD AC_PTCCurrentValue:10; // (0.1, 0)  [0,40] 24|10
	BYTE ATC_AGMRequest:1; // (1, 0)  [0,1] 37|1
	BYTE AC_DeiceRunIndication:2; // (1, 0)  [0,3] 38|2
	WORD PTCActualPower:10; // (20, 0)  [0,7000] 40|10
	BYTE ATC_ShutdownEnable_H:1; // (1, 0)  [0,1] 53|1
	BYTE AC_FanRequest:2; // (1, 0)  [0,3] 54|2
	WORD ATC_PowerConsumption_H:9; // (25, 0)  [0,12750] 56|9
	BYTE AC_EngineReq:2; // (1, 0)  [0,3] 65|2
	BYTE AC_Status:2; // (1, 0)  [0,3] 69|2
	BYTE BatteryHeat_RequsetHeatTip:1; // (1, 0)  [0,1] 71|1
	BYTE ExpectTemp_Left:6; // (0.5, 15)  [15,35] 72|6
	BYTE WorkingSt_AC:1; // (1, 0)  [0,1] 78|1
	BYTE AutoMode:1; // (1, 0)  [0,1] 79|1
	BYTE ExpectTemp_Right:6; // (0.5, 15)  [15,35] 80|6
	BYTE SYNCMode:1; // (1, 0)  [0,1] 86|1
	BYTE DEFMode:1; // (1, 0)  [0,1] 87|1
	BYTE BlowLevel:4; // (1, 0)  [0,15] 88|4
	BYTE BlowMode:3; // (1, 0)  [0,7] 92|3
	BYTE Coldingmode_ATC:1; // (1, 0)  [0,1] 95|1
	BYTE AmbientTemp:8; // (0.5, -40)  [-40,86.5] 96|8
	BYTE IntelligentAirOutletInd:1; // (1, 0)  [0,1] 105|1
	BYTE FRSRECMode:2; // (1, 0)  [0,3] 106|2
	BYTE CompressorDisplay:2; // (1, 0)  [0,3] 108|2
	BYTE WindowHeatReq_Rear:1; // (1, 0)  [0,1] 110|1
	BYTE ColdcatalystWarning:1; // (1, 0)  [0,1] 111|1
	BYTE AC_TMHeatLevelReq:3; // (1, 0)  [0,7] 112|3
	BYTE FailureState_ATC:2; // (1, 0)  [0,3] 124|2
	BYTE heatingmode_ATC:2; // (1, 0)  [0,3] 126|2
	BYTE ADSFunctionInd:1; // (1, 0)  [0,1] 132|1
	BYTE ACFanpwmreq:7; // (1, 0)  [0,100] 136|7
	BYTE ATC_AGMPositionRequest:7; // (1, 0)  [0,100] 160|7
	BYTE RCF_ACPower:3; // (1, 0)  [0,7] 192|3
	BYTE RCF_DEF:3; // (1, 0)  [0,7] 195|3
	BYTE RCF_BlowLevelSet:2; // (1, 0)  [0,3] 203|2
	BYTE Auto_RCF:3; // (1, 0)  [0,7] 205|3
	BYTE RCF_BLWModeSet:4; // (1, 0)  [0,15] 208|4
	BYTE RCF_TempSet:2; // (1, 0)  [0,3] 216|2
	BYTE FRSREC_RemoteControlFeedback:3; // (1, 0)  [0,7] 224|3
	BYTE Compressor_RemoteControlFeedback:3; // (1, 0)  [0,7] 227|3
	WORD AC_D_EWP_Setspeed:13; // (28, 0)  [0,7000] 232|13
	BYTE AC_D_EWP_Post_running_mode:3; // (1, 0)  [0,7] 245|3
	WORD AC_B_EWP_Setspeed:13; // (28, 0)  [0,7000] 248|13
	BYTE AC_B_EWP_Post_running_mode:3; // (1, 0)  [0,7] 261|3
	BYTE AC_VCU_CMV1PosSetReq:8; // (1, 0)  [0,255] 264|8
	BYTE AutoACModeFunInd:4; // (1, 0)  [0,15] 280|4
	WORD AC_VCU_HctvCmdVlvPosn:10; // (0.1, 0)  [0,100] 304|10
      
	// ATC_2 0x22b 24
	BYTE ATC_2_Valid:1;
	BYTE Checksum_ATC_2:8; // (1, 0)  [0,255] 0|8
	BYTE LiveCounter_ATC_2:4; // (1, 0)  [0,15] 8|4
	BYTE VentilationFunctionByRMKeyInd:1; // (1, 0)  [0,1] 16|1
	BYTE VehUnlockandVentilationFunInd:1; // (1, 0)  [0,1] 17|1
	BYTE SelfDryingFunctionInd:1; // (1, 0)  [0,1] 18|1
	BYTE ACFilterRpmNotifSt:1; // (1, 0)  [0,1] 21|1
	BYTE ACFilterReplacementResetFeedback:2; // (1, 0)  [0,3] 22|2
	BYTE SmartPurificationFunctionInd:1; // (1, 0)  [0,1] 24|1
	BYTE PopSmartPurificaionStart:1; // (1, 0)  [0,1] 25|1
	BYTE ExtremeColdInd:1; // (1, 0)  [0,1] 26|1
	BYTE ExtremeHotInd:1; // (1, 0)  [0,1] 27|1
	BYTE ACEcoModeInd:1; // (1, 0)  [0,1] 28|1
	BYTE AutoDefogInd:1; // (1, 0)  [0,1] 29|1
	BYTE BlueToothPhoneACReduceInd:1; // (1, 0)  [0,1] 30|1
	BYTE VehicleInsideTemp:8; // (0.5, -40)  [-40,70] 32|8
	BYTE ACTempLevelStatus:5; // (1, 0)  [0,31] 40|5
	BYTE AmbientTemp_backup:8; // (0.5, -40)  [-40,86.5] 48|8
	BYTE AC_CompressorDispalcementDuty:8; // (1, 0)  [0,100] 56|8
	BYTE AC_InternalTemp:8; // (0.5, -40)  [-40,86.5] 64|8
	BYTE AC_FanDutyRequest:8; // (1, 0)  [0,100] 72|8
	WORD TargetSpeed:16; // (1, 0)  [0,65534] 80|16
	BYTE CompressorPermission:1; // (1, 0)  [0,1] 96|1
	BYTE ResetRequest:1; // (1, 0)  [0,1] 97|1
	BYTE ACFilterUsageLevel:4; // (10, 0)  [0,100] 98|4
      
	// ATC_3 0x22d 48
	BYTE ATC_3_Valid:1;
	BYTE Checksum_ATC_3:8; // (1, 0)  [0,255] 0|8
	BYTE LiveCounter_ATC_3:4; // (1, 0)  [0,15] 8|4
	BYTE VelocityAdjustModuleVoltage:8; // (0.1, 0)  [0,16] 16|8
	WORD EvaporatorTemperature:11; // (0.1, -40)  [-40,85] 24|11
	WORD CompressorOutletTemperature:11; // (0.1, -20)  [-20,150] 40|11
	WORD CompressorOutletPressure:12; // (0.001, 0)  [0,4] 56|12
	WORD CompressorInletTemperature:11; // (0.1, -20)  [-20,150] 72|11
	WORD CompressorInletPressure:12; // (0.001, 0)  [0,4] 88|12
	WORD IndoorTemperature:11; // (0.1, -40)  [-40,85] 104|11
	WORD EnvironmentTemperature:11; // (0.1, -40)  [-40,85] 120|11
	WORD LCCWaterTemperature:11; // (0.1, -40)  [-40,120] 136|11
	WORD LCCRefrigeratingFluidTemperature:11; // (0.1, -40)  [-40,120] 152|11
	WORD PTCEffluentTemperature:11; // (0.1, -40)  [-40,120] 168|11
	WORD ModeDamperMotorVoltage:9; // (0.01, 0)  [0,5] 184|9
	WORD DriverTemperatureDamperMotorVol:9; // (0.01, 0)  [0,5] 200|9
	WORD PassengerTemperatureDamperMotorVol:9; // (0.01, 0)  [0,5] 216|9
	WORD InternalCirculationMotorVol:9; // (0.01, 0)  [0,5] 232|9
	WORD EvaporatorOutTemperature:11; // (0.1, -20)  [-20,150] 248|11
	BYTE WarmAirPumpWarning:1; // (1, 0)  [0,1] 264|1
	BYTE ACEvaporatorTempSensorFaultSt:2; // (1, 0)  [0,3] 265|2
	BYTE ACAmbientTempSensorFaultSt:2; // (1, 0)  [0,3] 267|2
	BYTE ACInCarTempSensorFaultSt:2; // (1, 0)  [0,3] 269|2
	BYTE LCCOutWaterTempSensorLVFaultSt:1; // (1, 0)  [0,1] 271|1
	BYTE LCCOutWaterTempSensorHVFaultSt:1; // (1, 0)  [0,1] 272|1
	BYTE LCCCoolingTempSensorLVFaultSt:1; // (1, 0)  [0,1] 273|1
	BYTE LCCCoolingTempSensorHVFaultSt:1; // (1, 0)  [0,1] 274|1
	BYTE PColdWarmMotorOutCtrlFaultSt:1; // (1, 0)  [0,1] 275|1
	BYTE PColdWarmMotorFbHVFaultSt:1; // (1, 0)  [0,1] 276|1
	BYTE PColdWarmMotorFbLVFaultSt:1; // (1, 0)  [0,1] 277|1
	BYTE AirOutCoolPressSensorLVFaultSt:1; // (1, 0)  [0,1] 278|1
	BYTE AirOutCoolPressSensorHVFaultSt:1; // (1, 0)  [0,1] 279|1
	BYTE AmbientTempSensorLVFaultSt:1; // (1, 0)  [0,1] 280|1
	BYTE AmbientTempSensorHVFaultSt:1; // (1, 0)  [0,1] 281|1
	BYTE EvaporatorTempSensorLVFaultSt:1; // (1, 0)  [0,1] 282|1
	BYTE EvaporatorTempSensorHVFaultSt:1; // (1, 0)  [0,1] 283|1
	BYTE InCarTempSensorLVFaultSt:1; // (1, 0)  [0,1] 284|1
	BYTE InCarTempSensorHVFaultSt:1; // (1, 0)  [0,1] 285|1
	BYTE PTCOutWaterTempSensorLVFaultSt:1; // (1, 0)  [0,1] 286|1
	BYTE PTCOutWaterTempSensorHVFaultSt:1; // (1, 0)  [0,1] 287|1
	BYTE AirOutTempSensorLVFaultSt:1; // (1, 0)  [0,1] 288|1
	BYTE AirOutTempSensorHVFaultSt:1; // (1, 0)  [0,1] 289|1
	BYTE InhalePressSensorLVFaultSt:1; // (1, 0)  [0,1] 290|1
	BYTE InhalePressSensorHVFaultSt:1; // (1, 0)  [0,1] 291|1
	BYTE InhaleTempSensorLVFaultSt:1; // (1, 0)  [0,1] 292|1
	BYTE InhaleTempSensorHVFaultSt:1; // (1, 0)  [0,1] 293|1
	BYTE DTempMotorOutCtrlFaultSt:1; // (1, 0)  [0,1] 294|1
	BYTE DTempMotorFbLVFaultSt:1; // (1, 0)  [0,1] 295|1
	BYTE DTempMotorFbHVFaultSt:1; // (1, 0)  [0,1] 296|1
	BYTE ModeMotorOutCtrlFaultSt:1; // (1, 0)  [0,1] 297|1
	BYTE ModeMotorFbLVFaultSt:1; // (1, 0)  [0,1] 298|1
	BYTE ModeMotorFbHVFaultSt:1; // (1, 0)  [0,1] 299|1
	BYTE CycleMotorOutCtrlFaultSt:1; // (1, 0)  [0,1] 300|1
	BYTE CycleMotorFbLVFaultSt:1; // (1, 0)  [0,1] 301|1
	BYTE CycleMotorFbHVFaultSt:1; // (1, 0)  [0,1] 302|1
      
	// ATC_4 0x22e 16
	BYTE ATC_4_Valid:1;
	BYTE Checksum_ATC_4:8; // (1, 0)  [0,255] 0|8
	BYTE LiveCounter_ATC_4:4; // (1, 0)  [0,15] 8|4
	BYTE DriverTemperatureDamperMotor:8; // (1, 0)  [0,100] 16|8
	BYTE PassengerTemperatureDamperMotor:8; // (1, 0)  [0,100] 24|8
	BYTE InternalCirculationMotor:8; // (1, 0)  [0,100] 32|8
	BYTE BlowerMotorVoltage:8; // (0.1, 0)  [0,16] 40|8
	BYTE WarmAirPumpPosition:8; // (1, 0)  [0,100] 48|8
	BYTE WindWarmPTCLevel:3; // (1, 0)  [0,7] 56|3
	BYTE DamperMotorMode:3; // (1, 0)  [0,7] 59|3
	BYTE CutoffExpansionValve:1; // (1, 0)  [0,1] 62|1
	BYTE BlowerRelay:1; // (1, 0)  [0,1] 63|1
	BYTE AirConditionRelay:1; // (1, 0)  [0,1] 64|1
	BYTE MotorCoolSysToolStatus:1; // (1, 0)  [0,1] 65|1
      
	// BCM_1 0x184 64
	BYTE BCM_1_Valid:1;
	BYTE Checksum_BCM_1:8; // (1, 0)  [0,255] 0|8
	BYTE LiveCounter_BCM_1:4; // (1, 0)  [0,15] 8|4
	BYTE PositionLightFaultSt_front:1; // (1, 0)  [0,1] 16|1
	BYTE PositionLightFaultSt_rear:1; // (1, 0)  [0,1] 17|1
	BYTE ElectricReleaseDoorFaultSt_FL:1; // (1, 0)  [0,1] 18|1
	BYTE LowBeamErrorSt_Left:1; // (1, 0)  [0,1] 19|1
	BYTE LowBeamErrorSt_Right:1; // (1, 0)  [0,1] 20|1
	BYTE ElectricReleaseDoorFaultSt_FR:1; // (1, 0)  [0,1] 21|1
	BYTE HighBeamErrorSt_Left:1; // (1, 0)  [0,1] 22|1
	BYTE HighBeamErrorSt_Right:1; // (1, 0)  [0,1] 23|1
	BYTE AntiTheftStInner:3; // (1, 0)  [0,7] 24|3
	BYTE DayRunningLightFalutSt_L:1; // (1, 0)  [0,1] 28|1
	BYTE DayRunningLightFalutSt_R:1; // (1, 0)  [0,1] 29|1
	BYTE FrontWiperParkPositon:1; // (1, 0)  [0,1] 30|1
	BYTE ElectricReleaseDoorFaultSt_RL:1; // (1, 0)  [0,1] 31|1
	BYTE TurningSWSt_Left:1; // (1, 0)  [0,1] 32|1
	BYTE TurningSWSt_right:1; // (1, 0)  [0,1] 33|1
	BYTE TurningWorkSt_Left:1; // (1, 0)  [0,1] 34|1
	BYTE TurningWorkSt_Right:1; // (1, 0)  [0,1] 35|1
	BYTE TurningLightInd_Left:1; // (1, 0)  [0,1] 36|1
	BYTE TurningLightInd_Right:1; // (1, 0)  [0,1] 37|1
	BYTE TurningLightFaultSt_Left:1; // (1, 0)  [0,1] 38|1
	BYTE TurningLightFaultSt_Right:1; // (1, 0)  [0,1] 39|1
	BYTE WiperSt_Front:3; // (1, 0)  [0,7] 40|3
	BYTE SeatHeatFaultSt_Driver:1; // (1, 0)  [0,1] 43|1
	BYTE SeatHeatFaultSt_Passenger:1; // (1, 0)  [0,1] 44|1
	BYTE SeatVentFaultSt_Driver:1; // (1, 0)  [0,1] 45|1
	BYTE SeatVentFaultSt_Passenger:1; // (1, 0)  [0,1] 46|1
	BYTE LogoLightFaultSt:1; // (1, 0)  [0,1] 48|1
	BYTE BLEFindCarFeedBack:2; // (1, 0)  [0,3] 49|2
	BYTE RearFogLightFaultSt:1; // (1, 0)  [0,1] 51|1
	BYTE ElectricReleaseDoorFaultSt_RR:1; // (1, 0)  [0,1] 52|1
	BYTE WashSysSt_Front:1; // (1, 0)  [0,1] 53|1
	BYTE SteeringWheelFaultSt:1; // (1, 0)  [0,1] 54|1
	BYTE SteeringWheelNTCFaultSt:1; // (1, 0)  [0,1] 55|1
	BYTE HazardWarningSt:1; // (1, 0)  [0,1] 56|1
	BYTE SeatHeatNTCFaultSt_Driver:1; // (1, 0)  [0,1] 57|1
	BYTE SeatHeatNTCFaultSt_Passenger:1; // (1, 0)  [0,1] 58|1
	BYTE BrakeLightFaultSt_highPos:1; // (1, 0)  [0,1] 59|1
	BYTE BrakeLightFaultSt_L:1; // (1, 0)  [0,1] 60|1
	BYTE BrakeLightFaultSt_R:1; // (1, 0)  [0,1] 61|1
	BYTE BackupLightFaultSt:1; // (1, 0)  [0,1] 62|1
	BYTE BCM_ExitRemoteOnReason:3; // (1, 0)  [0,7] 63|3
	BYTE LuggageDoorSt:2; // (1, 0)  [0,3] 66|2
	BYTE LuggageAutoUnlockFunInd:1; // (1, 0)  [0,1] 68|1
	BYTE DoorSwitchInsidelightInd:1; // (1, 0)  [0,1] 69|1
	BYTE DoorSwitchInsidelightSt:1; // (1, 0)  [0,1] 70|1
	BYTE EngineHoodSt:1; // (1, 0)  [0,1] 71|1
	BYTE RemoteUnlockSouce:1; // (1, 0)  [0,1] 72|1
	BYTE UnlockEntryFunctionInd:1; // (1, 0)  [0,1] 73|1
	BYTE NearCarUnlockFunInd:1; // (1, 0)  [0,1] 74|1
	BYTE BCM_LuggageDoorCtrCmd:2; // (1, 0)  [0,3] 75|2
	BYTE InsideLightSt:1; // (1, 0)  [0,1] 77|1
	BYTE DoorLockSource:4; // (1, 0)  [0,15] 78|4
	BYTE DoorUnlockSource:4; // (1, 0)  [0,15] 82|4
	BYTE LeaveCarLockFunInd:1; // (1, 0)  [0,1] 86|1
	BYTE PButtonPressTip:1; // (1, 0)  [0,1] 87|1
	BYTE FLWindowFaultSt:1; // (1, 0)  [0,1] 88|1
	BYTE FRWindowFaultSt:1; // (1, 0)  [0,1] 89|1
	BYTE RLWindowFaultSt:1; // (1, 0)  [0,1] 90|1
	BYTE RRWindowFaultSt:1; // (1, 0)  [0,1] 91|1
	BYTE BCMSystemMode:1; // (1, 0)  [0,1] 92|1
	BYTE WindowsCtrlByPEInd:1; // (1, 0)  [0,1] 95|1
	BYTE SysSt_PEPS:2; // (1, 0)  [0,3] 96|2
	BYTE NotFindCIDAlert_PEPS:2; // (1, 0)  [0,3] 98|2
	BYTE FindCIDAlert_PEPS:2; // (1, 0)  [0,3] 100|2
	BYTE LockDoorNotCloseAlert_PEPS:1; // (1, 0)  [0,1] 102|1
	BYTE ReverseLightSt:1; // (1, 0)  [0,1] 103|1
	BYTE WinOpenClsReqByRKEKey:2; // (1, 0)  [0,3] 110|2
	BYTE IGONReason:3; // (1, 0)  [0,7] 121|3
	BYTE PowerMode:4; // (1, 0)  [0,15] 124|4
	BYTE ShiftingAllow:1; // (1, 0)  [0,1] 128|1
	BYTE WiperFaultSt:1; // (1, 0)  [0,1] 129|1
	BYTE RMKeyBatterySt:1; // (1, 0)  [0,1] 130|1
	BYTE RMKeyButtonSt:2; // (1, 0)  [0,3] 131|2
	BYTE ExternalUnlockAndLockReq:2; // (1, 0)  [0,3] 133|2
	BYTE SecurityVerificationError_BCM:1; // (1, 0)  [0,1] 135|1
	BYTE ExternalLockSt:1; // (1, 0)  [0,1] 136|1
	BYTE AntiTheftSt:3; // (1, 0)  [0,7] 140|3
	BYTE ACChargingPortUnlockRequest_BCM:1; // (1, 0)  [0,1] 143|1
	BYTE WirelessChargeFunctionReq:2; // (1, 0)  [0,3] 156|2
	BYTE BLE_DoorUnLock:2; // (1, 0)  [0,3] 158|2
	BYTE BLE_DoorLock:2; // (1, 0)  [0,3] 160|2
	BYTE ExternalLockUnlockSuccess:2; // (1, 0)  [0,3] 162|2
	BYTE BCM_PLGHeightReq:7; // (1, 0)  [0,100] 184|7
	BYTE EntityID0:8; // (1, 0)  [0,255] 216|8
	BYTE EntityID1:8; // (1, 0)  [0,255] 224|8
	BYTE EntityID2:8; // (1, 0)  [0,255] 232|8
	BYTE EntityID3:8; // (1, 0)  [0,255] 240|8
	BYTE EntityID4:8; // (1, 0)  [0,255] 248|8
	BYTE EntityID5:8; // (1, 0)  [0,255] 256|8
	BYTE EntityID6:8; // (1, 0)  [0,255] 264|8
	BYTE EntityID7:8; // (1, 0)  [0,255] 272|8
	BYTE EntityID8:8; // (1, 0)  [0,255] 280|8
	BYTE EntityID9:8; // (1, 0)  [0,255] 288|8
	BYTE SeatVentFaultSt_RL:1; // (1, 0)  [0,1] 296|1
	BYTE SeatVentFaultSt_RR:1; // (1, 0)  [0,1] 297|1
	BYTE HighpressureTankPortUnlockReq:1; // (1, 0)  [0,1] 300|1
	BYTE BCM_HighpressureTankPortTipInfo:2; // (1, 0)  [0,3] 301|2
	BYTE HornHonkEnaSt:1; // (1, 0)  [0,1] 338|1
	BYTE LuggageDoorUnlockEnableSt:1; // (1, 0)  [0,1] 339|1
	BYTE ChildSafeLockSt_L_Door:1; // (1, 0)  [0,1] 340|1
	BYTE ChildSafeLockSt_R_Door:1; // (1, 0)  [0,1] 341|1
	BYTE ChildSafeLockFunSt_L_Win:1; // (1, 0)  [0,1] 342|1
	BYTE ChildSafeLockFunSt_R_Win:1; // (1, 0)  [0,1] 343|1
	BYTE EntityID10:8; // (1, 0)  [0,255] 344|8
	BYTE EntityID11:8; // (1, 0)  [0,255] 352|8
	BYTE EntityID12:8; // (1, 0)  [0,255] 360|8
	BYTE EntityID13:8; // (1, 0)  [0,255] 368|8
	BYTE EntityID14:8; // (1, 0)  [0,255] 376|8
	BYTE EntityID15:8; // (1, 0)  [0,255] 384|8
	BYTE SteeringWheelNTCTemperature:8; // (1, -40)  [-40,215] 392|8
	BYTE RKEKeyLocation1:4; // (1, 0)  [0,15] 400|4
	BYTE RKEKeyLocation2:4; // (1, 0)  [0,15] 404|4
	BYTE Lock:4; // (1, 0)  [0,15] 408|4
	BYTE Unlock:4; // (1, 0)  [0,15] 412|4
      
	// BCM_Diag_Req 0x750 64
	BYTE BCM_Diag_Req_Valid:1;
	BYTE BCM_Phy_Req_Data:8; // (1, 0)  [0,255] 504|8
      
	// BCM_Diag_Resp 0x758 64
	BYTE BCM_Diag_Resp_Valid:1;
	BYTE BCM_Phy_Resp_Data:8; // (1, 0)  [0,255] 504|8
      
	// BCM_test_IDS 0x3c5 16
	BYTE BCM_test_IDS_Valid:1;
	LLWORD IDS_Req_IVI:64; // (1, 0)  [0,0] 0|64
	LLWORD IDS_Rsp_BCM:64; // (1, 0)  [0,0] 64|64
      
	// BLE_1 0x180 32
	BYTE BLE_1_Valid:1;
	BYTE BLEAntRSSI_FL:8; // (1, 0)  [0,255] 32|8
	BYTE BLEAntRSSI_FR:8; // (1, 0)  [0,255] 40|8
	BYTE BLEAntRSSI_Tail:8; // (1, 0)  [0,255] 48|8
	BYTE BluetoothKeyLocation:4; // (1, 0)  [0,15] 64|4
	BYTE BluetoothDoorLockCmd:3; // (1, 0)  [0,7] 68|3
	BYTE BluetoothLuggageCmd:3; // (1, 0)  [0,7] 72|3
	BYTE BluetoothWindowCmd:3; // (1, 0)  [0,7] 75|3
	BYTE BluetoothFindCarModeCmd:3; // (1, 0)  [0,7] 80|3
	BYTE BluetoothKeyID1:8; // (1, 0)  [0,255] 88|8
	BYTE BluetoothKeyID2:8; // (1, 0)  [0,255] 96|8
	BYTE BluetoothKeyID3:8; // (1, 0)  [0,255] 104|8
	BYTE BluetoothKeyID4:8; // (1, 0)  [0,255] 112|8
	BYTE BluetoothKeyID5:8; // (1, 0)  [0,255] 120|8
	BYTE BluetoothKeyID6:8; // (1, 0)  [0,255] 128|8
	BYTE BluetoothKeyID7:8; // (1, 0)  [0,255] 136|8
	BYTE BluetoothKeyID8:8; // (1, 0)  [0,255] 144|8
	BYTE BluetoothKeyID9:8; // (1, 0)  [0,255] 152|8
	BYTE BluetoothKeyID10:8; // (1, 0)  [0,255] 160|8
	BYTE BluetoothKeyID11:8; // (1, 0)  [0,255] 168|8
	BYTE BluetoothKeyID12:8; // (1, 0)  [0,255] 176|8
	BYTE BluetoothKeyID13:8; // (1, 0)  [0,255] 184|8
	BYTE BluetoothKeyID14:8; // (1, 0)  [0,255] 192|8
      
	// BLE_Diag_Req 0x767 64
	BYTE BLE_Diag_Req_Valid:1;
	BYTE BLE_Phy_Req_Data:8; // (1, 0)  [0,255] 504|8
      
	// BLE_Diag_Resp 0x76f 64
	BYTE BLE_Diag_Resp_Valid:1;
	BYTE BLE_Phy_Resp_Data:8; // (1, 0)  [0,255] 504|8
      
	// BMS_1 0x80 32
	BYTE BMS_1_Valid:1;
	BYTE Checksum_BMS_1:8; // (1, 0)  [0,255] 0|8
	BYTE LiveCounter_BMS_1:4; // (1, 0)  [0,15] 8|4
	WORD BMS_BatteryPackVoltage:10; // (1, 0)  [0,1000] 16|10
	BYTE BatteryCorrectTip:1; // (1, 0)  [0,1] 26|1
	BYTE BMS_highVoltagePowerDownTip:1; // (1, 0)  [0,1] 27|1
	WORD BMS_BatteryPackCurrent:15; // (0.1, -1600)  [-1600,1600] 32|15
	BYTE BMS_ChargeStatus:2; // (1, 0)  [0,3] 49|2
	BYTE BMS_BatteryPackStatus:4; // (1, 0)  [0,15] 52|4
	BYTE BMS_HeatingRequest:1; // (1, 0)  [0,1] 56|1
	BYTE BMS_MainPlusContactorCoilState:1; // (1, 0)  [0,1] 62|1
	BYTE BMS_PrechargeContactorCoilState:1; // (1, 0)  [0,1] 64|1
	BYTE BMS_MainPlusContactorCoilFault:2; // (1, 0)  [0,3] 68|2
	BYTE BMS_MainMinusContactorCoilFault:2; // (1, 0)  [0,3] 70|2
	BYTE BMS_PrechargeContactorCoilFault:2; // (1, 0)  [0,3] 72|2
	BYTE BMS_ChargePlusContactorCoilFault:2; // (1, 0)  [0,3] 74|2
	BYTE BMS_ChgMinusContactorCoilFault:2; // (1, 0)  [0,3] 76|2
	BYTE BMS_MainPlusContactorFault:2; // (1, 0)  [0,3] 82|2
	BYTE BMS_MainMinusContactorFault:2; // (1, 0)  [0,3] 84|2
	BYTE BMS_ChargePlusContactorFault:2; // (1, 0)  [0,3] 86|2
	BYTE BMS_ChargeMinusContactorFault:2; // (1, 0)  [0,3] 88|2
	WORD BMS_BatChgPowerAvailable_Con:13; // (0.1, 0)  [0,600] 96|13
	WORD BMS_BatDischgPowerAvailable_Con:13; // (0.1, 0)  [0,600] 112|13
	WORD BMS_BatChgPowerAvailable_Ins:13; // (0.1, 0)  [0,600] 128|13
	WORD BMS_BatDischgPowerAvailable_Ins:13; // (0.1, 0)  [0,600] 144|13
	WORD BMS_BatChgCurAvailable_Ins:15; // (0.1, -1600)  [-1600,1600] 160|15
	WORD BMS_BatDisChgCurAvailable_Ins:15; // (0.1, -1600)  [-1600,1600] 176|15
      
	// BMS_2 0x164 16
	BYTE BMS_2_Valid:1;
	BYTE Checksum_BMS_2:8; // (1, 0)  [0,255] 0|8
	BYTE LiveCounter_BMS_2:4; // (1, 0)  [0,15] 8|4
	BYTE BMS_SWVersionByte1:8; // (1, 0)  [0,254] 56|8
	BYTE BMS_SWVersionByte2:8; // (1, 0)  [0,254] 64|8
	BYTE BMS_SWVersionByte3:8; // (1, 0)  [0,254] 72|8
	BYTE BMS_SWVersionByte4:8; // (1, 0)  [0,254] 80|8
      
	// BMS_3 0x165 64
	BYTE BMS_3_Valid:1;
	BYTE Checksum_BMS_3:8; // (1, 0)  [0,255] 0|8
	BYTE LiveCounter_BMS_3:4; // (1, 0)  [0,15] 8|4
	BYTE BatteryMAXTemperatureLocation:8; // (1, 1)  [1,254] 16|8
	BYTE BatteryMAXTemperature:8; // (1, -40)  [-40,210] 24|8
	BYTE BatteryMINTemperatureLocation:8; // (1, 1)  [1,254] 32|8
	BYTE BatteryMINTemperature:8; // (1, -40)  [-40,210] 40|8
	BYTE BatteryInletWaterTemperature:8; // (1, -40)  [-40,210] 48|8
	BYTE BatteryOutletWaterTemperature:8; // (1, -40)  [-40,210] 56|8
	BYTE BMS_BatteryPackTemperature:8; // (1, -40)  [-40,210] 64|8
	BYTE BatteryTemperatureProbeCounts:8; // (1, 1)  [1,254] 72|8
	BYTE BatteryMAXCellVoltageLocation:8; // (1, 1)  [1,254] 80|8
	WORD BatteryMAXCellVoltage:16; // (0.0001, 0)  [0,5] 88|16
	BYTE BatteryMINCellVoltageLocation:8; // (1, 1)  [1,254] 104|8
	WORD BatteryMINCellVoltage:16; // (0.0001, 0)  [0,5] 112|16
	WORD BatteryAvgCellVoltage:16; // (0.0001, 0)  [0,5] 128|16
	WORD BMS_ChgStaOutputCur:10; // (1, 0)  [0,1000] 144|10
	WORD BMS_ChgStaOutputV:10; // (1, 0)  [0,1000] 154|10
	WORD BMS_InstantPowerConsumption:12; // (0.5, -600)  [-600,600] 164|12
	BYTE InsulationMonitorWarning:2; // (1, 0)  [0,3] 178|2
	BYTE BMS_ChgStaParameterConfigSt:2; // (1, 0)  [0,3] 180|2
	BYTE BMS_ChargeStationStatus:2; // (1, 0)  [0,3] 182|2
	WORD BMS_RemaingChargeTime:10; // (5, 0)  [0,1440] 184|10
	BYTE BMS_ChargeStationHandShakeSt:2; // (1, 0)  [0,3] 194|2
	BYTE BMS_BatteryPackSOH:8; // (1, 0)  [0,100] 200|8
	WORD BMS_BatteryPackSOC:10; // (0.1, 0)  [0,100] 208|10
	WORD BMS_RemainingEnergyRatio:10; // (0.1, 0)  [0,100] 218|10
	WORD BMS_BatteryPackSOC_Display:10; // (0.1, 0)  [0,100] 229|10
	BYTE BMS_RemaingHeatTime:5; // (5, 0)  [0,120] 240|5
	BYTE BMS_BatteryChargedEnergy:8; // (1, 0)  [0,200] 248|8
	BYTE BMS_BatteryDischargedEnergy:8; // (1, 0)  [0,200] 256|8
	BYTE BMS_WorkingMode:4; // (1, 0)  [0,15] 264|4
	BYTE BMS_CellPara_04:1; // (1, 0)  [0,1] 348|1
	BYTE BMS_CellPara_05:1; // (1, 0)  [0,1] 349|1
	BYTE BMS_CellPara_06:2; // (1, 0)  [0,3] 350|2
	BYTE BMS_CellPara_07:8; // (1, 0)  [0,255] 352|8
      
	// BMS_4 0x258 32
	BYTE BMS_4_Valid:1;
	BYTE Checksum_BMS_4:8; // (1, 0)  [0,255] 0|8
	BYTE LiveCounter_BMS_4:4; // (1, 0)  [0,15] 8|4
	BYTE CellBalanceFlg:1; // (1, 0)  [0,1] 61|1
	BYTE BMS_InitialSOCJumpFlag:1; // (1, 0)  [0,1] 71|1
	BYTE BMS_ChargeCorrectSOCFlag:1; // (1, 0)  [0,1] 79|1
	WORD BMS_CellPara_01:10; // (0.1, 0)  [0,102.3] 80|10
	WORD BMS_CellPara_02:10; // (0.1, 0)  [0,102.3] 90|10
	WORD BMS_CellPara_03:10; // (0.1, 0)  [0,102.3] 100|10
	BYTE BMS_CellPara_08:2; // (1, 0)  [0,1] 110|2
	WORD InsulationResistor:16; // (1, 0)  [0,65533] 112|16
	BYTE BMS_CellPara_09:8; // (1, 0)  [0,255] 128|8
	WORD BMS_CellPara_10:10; // (1, 0)  [0,1000] 136|10
      
	// BMS_CellTemp 0x25f 64
	BYTE BMS_CellTemp_Valid:1;
	BYTE BatteryCellTempValue_01:8; // (1, -40)  [-40,210] 0|8
	BYTE BatteryCellTempValue_02:8; // (1, -40)  [-40,210] 8|8
	BYTE BatteryCellTempValue_03:8; // (1, -40)  [-40,210] 16|8
	BYTE BatteryCellTempValue_04:8; // (1, -40)  [-40,210] 24|8
	BYTE BatteryCellTempValue_05:8; // (1, -40)  [-40,210] 32|8
	BYTE BatteryCellTempValue_06:8; // (1, -40)  [-40,210] 40|8
	BYTE BatteryCellTempValue_07:8; // (1, -40)  [-40,210] 48|8
	BYTE BatteryCellTempValue_08:8; // (1, -40)  [-40,210] 56|8
	BYTE BatteryCellTempValue_09:8; // (1, -40)  [-40,210] 64|8
	BYTE BatteryCellTempValue_10:8; // (1, -40)  [-40,210] 72|8
	BYTE BatteryCellTempValue_11:8; // (1, -40)  [-40,210] 80|8
	BYTE BatteryCellTempValue_12:8; // (1, -40)  [-40,210] 88|8
	BYTE BatteryCellTempValue_13:8; // (1, -40)  [-40,210] 96|8
	BYTE BatteryCellTempValue_14:8; // (1, -40)  [-40,210] 104|8
	BYTE BatteryCellTempValue_15:8; // (1, -40)  [-40,210] 112|8
	BYTE BatteryCellTempValue_16:8; // (1, -40)  [-40,210] 120|8
	BYTE BatteryCellTempValue_17:8; // (1, -40)  [-40,210] 128|8
	BYTE BatteryCellTempValue_18:8; // (1, -40)  [-40,210] 136|8
	BYTE BatteryCellTempValue_19:8; // (1, -40)  [-40,210] 144|8
	BYTE BatteryCellTempValue_20:8; // (1, -40)  [-40,210] 152|8
	BYTE BatteryCellTempValue_21:8; // (1, -40)  [-40,210] 160|8
	BYTE BatteryCellTempValue_22:8; // (1, -40)  [-40,210] 168|8
	BYTE BatteryCellTempValue_23:8; // (1, -40)  [-40,210] 176|8
	BYTE BatteryCellTempValue_24:8; // (1, -40)  [-40,210] 184|8
	BYTE BatteryCellTempValue_25:8; // (1, -40)  [-40,210] 192|8
	BYTE BatteryCellTempValue_26:8; // (1, -40)  [-40,210] 200|8
	BYTE BatteryCellTempValue_27:8; // (1, -40)  [-40,210] 208|8
	BYTE BatteryCellTempValue_28:8; // (1, -40)  [-40,210] 216|8
	BYTE BatteryCellTempValue_29:8; // (1, -40)  [-40,210] 224|8
	BYTE BatteryCellTempValue_30:8; // (1, -40)  [-40,210] 232|8
	BYTE BatteryCellTempValue_31:8; // (1, -40)  [-40,210] 240|8
	BYTE BatteryCellTempValue_32:8; // (1, -40)  [-40,210] 248|8
	BYTE BatteryCellTempValue_33:8; // (1, -40)  [-40,210] 256|8
	BYTE BatteryCellTempValue_34:8; // (1, -40)  [-40,210] 264|8
	BYTE BatteryCellTempValue_35:8; // (1, -40)  [-40,210] 272|8
	BYTE BatteryCellTempValue_36:8; // (1, -40)  [-40,210] 280|8
	BYTE BatteryCellTempValue_37:8; // (1, -40)  [-40,210] 288|8
	BYTE BatteryCellTempValue_38:8; // (1, -40)  [-40,210] 296|8
	BYTE BatteryCellTempValue_39:8; // (1, -40)  [-40,210] 304|8
	BYTE BatteryCellTempValue_40:8; // (1, -40)  [-40,210] 312|8
	BYTE BatteryCellTempValue_41:8; // (1, -40)  [-40,210] 320|8
	BYTE BatteryCellTempValue_42:8; // (1, -40)  [-40,210] 328|8
	BYTE BatteryCellTempValue_43:8; // (1, -40)  [-40,210] 336|8
	BYTE BatteryCellTempValue_44:8; // (1, -40)  [-40,210] 344|8
	BYTE BatteryCellTempValue_45:8; // (1, -40)  [-40,210] 352|8
	BYTE BatteryCellTempValue_46:8; // (1, -40)  [-40,210] 360|8
	BYTE BatteryCellTempValue_47:8; // (1, -40)  [-40,210] 368|8
	BYTE BatteryCellTempValue_48:8; // (1, -40)  [-40,210] 376|8
      
	// BMS_CellVoltage1 0x260 64
	BYTE BMS_CellVoltage1_Valid:1;
	WORD BatteryCellVoltageValue_01:14; // (0.001, 0)  [0,16.382] 8|14
	WORD BatteryCellVoltageValue_02:14; // (0.001, 0)  [0,16.382] 22|14
	WORD BatteryCellVoltageValue_03:14; // (0.001, 0)  [0,16.382] 36|14
	WORD BatteryCellVoltageValue_04:14; // (0.001, 0)  [0,16.382] 50|14
	WORD BatteryCellVoltageValue_05:14; // (0.001, 0)  [0,16.382] 72|14
	WORD BatteryCellVoltageValue_06:14; // (0.001, 0)  [0,16.382] 86|14
	WORD BatteryCellVoltageValue_07:14; // (0.001, 0)  [0,16.382] 100|14
	WORD BatteryCellVoltageValue_08:14; // (0.001, 0)  [0,16.382] 114|14
	WORD BatteryCellVoltageValue_09:14; // (0.001, 0)  [0,16.382] 136|14
	WORD BatteryCellVoltageValue_10:14; // (0.001, 0)  [0,16.382] 150|14
	WORD BatteryCellVoltageValue_11:14; // (0.001, 0)  [0,16.382] 164|14
	WORD BatteryCellVoltageValue_12:14; // (0.001, 0)  [0,16.382] 178|14
	WORD BatteryCellVoltageValue_13:14; // (0.001, 0)  [0,16.382] 200|14
	WORD BatteryCellVoltageValue_14:14; // (0.001, 0)  [0,16.382] 214|14
	WORD BatteryCellVoltageValue_15:14; // (0.001, 0)  [0,16.382] 228|14
	WORD BatteryCellVoltageValue_16:14; // (0.001, 0)  [0,16.382] 242|14
	WORD BatteryCellVoltageValue_17:14; // (0.001, 0)  [0,16.382] 264|14
	WORD BatteryCellVoltageValue_18:14; // (0.001, 0)  [0,16.382] 278|14
	WORD BatteryCellVoltageValue_19:14; // (0.001, 0)  [0,16.382] 292|14
	WORD BatteryCellVoltageValue_20:14; // (0.001, 0)  [0,16.382] 306|14
	WORD BatteryCellVoltageValue_21:14; // (0.001, 0)  [0,16.382] 328|14
	WORD BatteryCellVoltageValue_22:14; // (0.001, 0)  [0,16.382] 342|14
	WORD BatteryCellVoltageValue_23:14; // (0.001, 0)  [0,16.382] 356|14
	WORD BatteryCellVoltageValue_24:14; // (0.001, 0)  [0,16.382] 370|14
	WORD BatteryCellVoltageValue_25:14; // (0.001, 0)  [0,16.382] 392|14
	WORD BatteryCellVoltageValue_26:14; // (0.001, 0)  [0,16.382] 406|14
	WORD BatteryCellVoltageValue_27:14; // (0.001, 0)  [0,16.382] 420|14
	WORD BatteryCellVoltageValue_28:14; // (0.001, 0)  [0,16.382] 434|14
	WORD BatteryCellVoltageValue_29:14; // (0.001, 0)  [0,16.382] 456|14
	WORD BatteryCellVoltageValue_30:14; // (0.001, 0)  [0,16.382] 470|14
	WORD BatteryCellVoltageValue_31:14; // (0.001, 0)  [0,16.382] 484|14
	WORD BatteryCellVoltageValue_32:14; // (0.001, 0)  [0,16.382] 498|14
      
	// BMS_CellVoltage2 0x261 64
	BYTE BMS_CellVoltage2_Valid:1;
	WORD BatteryCellVoltageValue_33:14; // (0.001, 0)  [0,16.382] 8|14
	WORD BatteryCellVoltageValue_34:14; // (0.001, 0)  [0,16.382] 22|14
	WORD BatteryCellVoltageValue_35:14; // (0.001, 0)  [0,16.382] 36|14
	WORD BatteryCellVoltageValue_36:14; // (0.001, 0)  [0,16.382] 50|14
	WORD BatteryCellVoltageValue_37:14; // (0.001, 0)  [0,16.382] 72|14
	WORD BatteryCellVoltageValue_38:14; // (0.001, 0)  [0,16.382] 86|14
	WORD BatteryCellVoltageValue_39:14; // (0.001, 0)  [0,16.382] 100|14
	WORD BatteryCellVoltageValue_40:14; // (0.001, 0)  [0,16.382] 114|14
	WORD BatteryCellVoltageValue_41:14; // (0.001, 0)  [0,16.382] 136|14
	WORD BatteryCellVoltageValue_42:14; // (0.001, 0)  [0,16.382] 150|14
	WORD BatteryCellVoltageValue_43:14; // (0.001, 0)  [0,16.382] 164|14
	WORD BatteryCellVoltageValue_44:14; // (0.001, 0)  [0,16.382] 178|14
	WORD BatteryCellVoltageValue_45:14; // (0.001, 0)  [0,16.382] 200|14
	WORD BatteryCellVoltageValue_46:14; // (0.001, 0)  [0,16.382] 214|14
	WORD BatteryCellVoltageValue_47:14; // (0.001, 0)  [0,16.382] 228|14
	WORD BatteryCellVoltageValue_48:14; // (0.001, 0)  [0,16.382] 242|14
	WORD BatteryCellVoltageValue_49:14; // (0.001, 0)  [0,16.382] 264|14
	WORD BatteryCellVoltageValue_50:14; // (0.001, 0)  [0,16.382] 278|14
	WORD BatteryCellVoltageValue_51:14; // (0.001, 0)  [0,16.382] 292|14
	WORD BatteryCellVoltageValue_52:14; // (0.001, 0)  [0,16.382] 306|14
	WORD BatteryCellVoltageValue_53:14; // (0.001, 0)  [0,16.382] 328|14
	WORD BatteryCellVoltageValue_54:14; // (0.001, 0)  [0,16.382] 342|14
	WORD BatteryCellVoltageValue_55:14; // (0.001, 0)  [0,16.382] 356|14
	WORD BatteryCellVoltageValue_56:14; // (0.001, 0)  [0,16.382] 370|14
	WORD BatteryCellVoltageValue_57:14; // (0.001, 0)  [0,16.382] 392|14
	WORD BatteryCellVoltageValue_58:14; // (0.001, 0)  [0,16.382] 406|14
	WORD BatteryCellVoltageValue_59:14; // (0.001, 0)  [0,16.382] 420|14
	WORD BatteryCellVoltageValue_60:14; // (0.001, 0)  [0,16.382] 434|14
	WORD BatteryCellVoltageValue_61:14; // (0.001, 0)  [0,16.382] 456|14
	WORD BatteryCellVoltageValue_62:14; // (0.001, 0)  [0,16.382] 470|14
	WORD BatteryCellVoltageValue_63:14; // (0.001, 0)  [0,16.382] 484|14
	WORD BatteryCellVoltageValue_64:14; // (0.001, 0)  [0,16.382] 498|14
      
	// BMS_CellVoltage3 0x262 64
	BYTE BMS_CellVoltage3_Valid:1;
	WORD BatteryCellVoltageValue_65:14; // (0.001, 0)  [0,16.382] 8|14
	WORD BatteryCellVoltageValue_66:14; // (0.001, 0)  [0,16.382] 22|14
	WORD BatteryCellVoltageValue_67:14; // (0.001, 0)  [0,16.382] 36|14
	WORD BatteryCellVoltageValue_68:14; // (0.001, 0)  [0,16.382] 50|14
	WORD BatteryCellVoltageValue_69:14; // (0.001, 0)  [0,16.382] 72|14
	WORD BatteryCellVoltageValue_70:14; // (0.001, 0)  [0,16.382] 86|14
	WORD BatteryCellVoltageValue_71:14; // (0.001, 0)  [0,16.382] 100|14
	WORD BatteryCellVoltageValue_72:14; // (0.001, 0)  [0,16.382] 114|14
	WORD BatteryCellVoltageValue_73:14; // (0.001, 0)  [0,16.382] 136|14
	WORD BatteryCellVoltageValue_74:14; // (0.001, 0)  [0,16.382] 150|14
	WORD BatteryCellVoltageValue_75:14; // (0.001, 0)  [0,16.382] 164|14
	WORD BatteryCellVoltageValue_76:14; // (0.001, 0)  [0,16.382] 178|14
	WORD BatteryCellVoltageValue_77:14; // (0.001, 0)  [0,16.382] 200|14
	WORD BatteryCellVoltageValue_78:14; // (0.001, 0)  [0,16.382] 214|14
	WORD BatteryCellVoltageValue_79:14; // (0.001, 0)  [0,16.382] 228|14
	WORD BatteryCellVoltageValue_80:14; // (0.001, 0)  [0,16.382] 242|14
	WORD BatteryCellVoltageValue_81:14; // (0.001, 0)  [0,16.382] 264|14
	WORD BatteryCellVoltageValue_82:14; // (0.001, 0)  [0,16.382] 278|14
	WORD BatteryCellVoltageValue_83:14; // (0.001, 0)  [0,16.382] 292|14
	WORD BatteryCellVoltageValue_84:14; // (0.001, 0)  [0,16.382] 306|14
	WORD BatteryCellVoltageValue_85:14; // (0.001, 0)  [0,16.382] 328|14
	WORD BatteryCellVoltageValue_86:14; // (0.001, 0)  [0,16.382] 342|14
	WORD BatteryCellVoltageValue_87:14; // (0.001, 0)  [0,16.382] 356|14
	WORD BatteryCellVoltageValue_88:14; // (0.001, 0)  [0,16.382] 370|14
	WORD BatteryCellVoltageValue_89:14; // (0.001, 0)  [0,16.382] 392|14
	WORD BatteryCellVoltageValue_90:14; // (0.001, 0)  [0,16.382] 406|14
	WORD BatteryCellVoltageValue_91:14; // (0.001, 0)  [0,16.382] 420|14
	WORD BatteryCellVoltageValue_92:14; // (0.001, 0)  [0,16.382] 434|14
	WORD BatteryCellVoltageValue_93:14; // (0.001, 0)  [0,16.382] 456|14
	WORD BatteryCellVoltageValue_94:14; // (0.001, 0)  [0,16.382] 470|14
	WORD BatteryCellVoltageValue_95:14; // (0.001, 0)  [0,16.382] 484|14
	WORD BatteryCellVoltageValue_96:14; // (0.001, 0)  [0,16.382] 498|14
      
	// BMS_CellVoltage4 0x263 64
	BYTE BMS_CellVoltage4_Valid:1;
	WORD BatteryCellVoltageValue_97:14; // (0.001, 0)  [0,16.382] 8|14
	WORD BatteryCellVoltageValue_98:14; // (0.001, 0)  [0,16.382] 22|14
	WORD BatteryCellVoltageValue_99:14; // (0.001, 0)  [0,16.382] 36|14
	WORD BatteryCellVoltageValue_100:14; // (0.001, 0)  [0,16.382] 50|14
	WORD BatteryCellVoltageValue_101:14; // (0.001, 0)  [0,16.382] 72|14
	WORD BatteryCellVoltageValue_102:14; // (0.001, 0)  [0,16.382] 86|14
	WORD BatteryCellVoltageValue_103:14; // (0.001, 0)  [0,16.382] 100|14
	WORD BatteryCellVoltageValue_104:14; // (0.001, 0)  [0,16.382] 114|14
	WORD BatteryCellVoltageValue_105:14; // (0.001, 0)  [0,16.382] 136|14
	WORD BatteryCellVoltageValue_106:14; // (0.001, 0)  [0,16.382] 150|14
	WORD BatteryCellVoltageValue_107:14; // (0.001, 0)  [0,16.382] 164|14
	WORD BatteryCellVoltageValue_108:14; // (0.001, 0)  [0,16.382] 178|14
	WORD BatteryCellVoltageValue_109:14; // (0.001, 0)  [0,16.382] 200|14
	WORD BatteryCellVoltageValue_110:14; // (0.001, 0)  [0,16.382] 214|14
	WORD BatteryCellVoltageValue_111:14; // (0.001, 0)  [0,16.382] 228|14
	WORD BatteryCellVoltageValue_112:14; // (0.001, 0)  [0,16.382] 242|14
	WORD BatteryCellVoltageValue_113:14; // (0.001, 0)  [0,16.382] 264|14
	WORD BatteryCellVoltageValue_114:14; // (0.001, 0)  [0,16.382] 278|14
	WORD BatteryCellVoltageValue_115:14; // (0.001, 0)  [0,16.382] 292|14
	WORD BatteryCellVoltageValue_116:14; // (0.001, 0)  [0,16.382] 306|14
	WORD BatteryCellVoltageValue_117:14; // (0.001, 0)  [0,16.382] 328|14
	WORD BatteryCellVoltageValue_118:14; // (0.001, 0)  [0,16.382] 342|14
	WORD BatteryCellVoltageValue_119:14; // (0.001, 0)  [0,16.382] 356|14
	WORD BatteryCellVoltageValue_120:14; // (0.001, 0)  [0,16.382] 370|14
	WORD BatteryCellVoltageValue_121:14; // (0.001, 0)  [0,16.382] 392|14
	WORD BatteryCellVoltageValue_122:14; // (0.001, 0)  [0,16.382] 406|14
	WORD BatteryCellVoltageValue_123:14; // (0.001, 0)  [0,16.382] 420|14
	WORD BatteryCellVoltageValue_124:14; // (0.001, 0)  [0,16.382] 434|14
	WORD BatteryCellVoltageValue_125:14; // (0.001, 0)  [0,16.382] 456|14
	WORD BatteryCellVoltageValue_126:14; // (0.001, 0)  [0,16.382] 470|14
	WORD BatteryCellVoltageValue_127:14; // (0.001, 0)  [0,16.382] 484|14
	WORD BatteryCellVoltageValue_128:14; // (0.001, 0)  [0,16.382] 498|14
      
	// BMS_CellVoltage5 0x264 64
	BYTE BMS_CellVoltage5_Valid:1;
	WORD BatteryCellVoltageValue_129:14; // (0.001, 0)  [0,16.382] 8|14
	WORD BatteryCellVoltageValue_130:14; // (0.001, 0)  [0,16.382] 22|14
	WORD BatteryCellVoltageValue_131:14; // (0.001, 0)  [0,16.382] 36|14
	WORD BatteryCellVoltageValue_132:14; // (0.001, 0)  [0,16.382] 50|14
	WORD BatteryCellVoltageValue_133:14; // (0.001, 0)  [0,16.382] 72|14
	WORD BatteryCellVoltageValue_134:14; // (0.001, 0)  [0,16.382] 86|14
	WORD BatteryCellVoltageValue_135:14; // (0.001, 0)  [0,16.382] 100|14
	WORD BatteryCellVoltageValue_136:14; // (0.001, 0)  [0,16.382] 114|14
	WORD BatteryCellVoltageValue_137:14; // (0.001, 0)  [0,16.382] 136|14
	WORD BatteryCellVoltageValue_138:14; // (0.001, 0)  [0,16.382] 150|14
	WORD BatteryCellVoltageValue_139:14; // (0.001, 0)  [0,16.382] 164|14
	WORD BatteryCellVoltageValue_140:14; // (0.001, 0)  [0,16.382] 178|14
	WORD BatteryCellVoltageValue_141:14; // (0.001, 0)  [0,16.382] 200|14
	WORD BatteryCellVoltageValue_142:14; // (0.001, 0)  [0,16.382] 214|14
	WORD BatteryCellVoltageValue_143:14; // (0.001, 0)  [0,16.382] 228|14
	WORD BatteryCellVoltageValue_144:14; // (0.001, 0)  [0,16.382] 242|14
	WORD BatteryCellVoltageValue_145:14; // (0.001, 0)  [0,16.382] 264|14
	WORD BatteryCellVoltageValue_146:14; // (0.001, 0)  [0,16.382] 278|14
	WORD BatteryCellVoltageValue_147:14; // (0.001, 0)  [0,16.382] 292|14
	WORD BatteryCellVoltageValue_148:14; // (0.001, 0)  [0,16.382] 306|14
	WORD BatteryCellVoltageValue_149:14; // (0.001, 0)  [0,16.382] 328|14
	WORD BatteryCellVoltageValue_150:14; // (0.001, 0)  [0,16.382] 342|14
	WORD BatteryCellVoltageValue_151:14; // (0.001, 0)  [0,16.382] 356|14
	WORD BatteryCellVoltageValue_152:14; // (0.001, 0)  [0,16.382] 370|14
	WORD BatteryCellVoltageValue_153:14; // (0.001, 0)  [0,16.382] 392|14
	WORD BatteryCellVoltageValue_154:14; // (0.001, 0)  [0,16.382] 406|14
	WORD BatteryCellVoltageValue_155:14; // (0.001, 0)  [0,16.382] 420|14
	WORD BatteryCellVoltageValue_156:14; // (0.001, 0)  [0,16.382] 434|14
	WORD BatteryCellVoltageValue_157:14; // (0.001, 0)  [0,16.382] 456|14
	WORD BatteryCellVoltageValue_158:14; // (0.001, 0)  [0,16.382] 470|14
	WORD BatteryCellVoltageValue_159:14; // (0.001, 0)  [0,16.382] 484|14
	WORD BatteryCellVoltageValue_160:14; // (0.001, 0)  [0,16.382] 498|14
      
	// BMS_CellVoltage6 0x268 64
	BYTE BMS_CellVoltage6_Valid:1;
	WORD BatteryCellVoltageValue_161:14; // (0.001, 0)  [0,16.382] 8|14
	WORD BatteryCellVoltageValue_162:14; // (0.001, 0)  [0,16.382] 22|14
	WORD BatteryCellVoltageValue_163:14; // (0.001, 0)  [0,16.382] 36|14
	WORD BatteryCellVoltageValue_164:14; // (0.001, 0)  [0,16.382] 50|14
	WORD BatteryCellVoltageValue_165:14; // (0.001, 0)  [0,16.382] 72|14
	WORD BatteryCellVoltageValue_166:14; // (0.001, 0)  [0,16.382] 86|14
	WORD BatteryCellVoltageValue_167:14; // (0.001, 0)  [0,16.382] 100|14
	WORD BatteryCellVoltageValue_168:14; // (0.001, 0)  [0,16.382] 114|14
	WORD BatteryCellVoltageValue_169:14; // (0.001, 0)  [0,16.382] 136|14
	WORD BatteryCellVoltageValue_170:14; // (0.001, 0)  [0,16.382] 150|14
	WORD BatteryCellVoltageValue_171:14; // (0.001, 0)  [0,16.382] 164|14
	WORD BatteryCellVoltageValue_172:14; // (0.001, 0)  [0,16.382] 178|14
	WORD BatteryCellVoltageValue_173:14; // (0.001, 0)  [0,16.382] 200|14
	WORD BatteryCellVoltageValue_174:14; // (0.001, 0)  [0,16.382] 214|14
	WORD BatteryCellVoltageValue_175:14; // (0.001, 0)  [0,16.382] 228|14
	WORD BatteryCellVoltageValue_176:14; // (0.001, 0)  [0,16.382] 242|14
	WORD BatteryCellVoltageValue_177:14; // (0.001, 0)  [0,16.382] 264|14
	WORD BatteryCellVoltageValue_178:14; // (0.001, 0)  [0,16.382] 278|14
	WORD BatteryCellVoltageValue_179:14; // (0.001, 0)  [0,16.382] 292|14
	WORD BatteryCellVoltageValue_180:14; // (0.001, 0)  [0,16.382] 306|14
	WORD BatteryCellVoltageValue_181:14; // (0.001, 0)  [0,16.382] 328|14
	WORD BatteryCellVoltageValue_182:14; // (0.001, 0)  [0,16.382] 342|14
	WORD BatteryCellVoltageValue_183:14; // (0.001, 0)  [0,16.382] 356|14
	WORD BatteryCellVoltageValue_184:14; // (0.001, 0)  [0,16.382] 370|14
	WORD BatteryCellVoltageValue_185:14; // (0.001, 0)  [0,16.382] 392|14
	WORD BatteryCellVoltageValue_186:14; // (0.001, 0)  [0,16.382] 406|14
	WORD BatteryCellVoltageValue_187:14; // (0.001, 0)  [0,16.382] 420|14
	WORD BatteryCellVoltageValue_188:14; // (0.001, 0)  [0,16.382] 434|14
	WORD BatteryCellVoltageValue_189:14; // (0.001, 0)  [0,16.382] 456|14
	WORD BatteryCellVoltageValue_190:14; // (0.001, 0)  [0,16.382] 470|14
	WORD BatteryCellVoltageValue_191:14; // (0.001, 0)  [0,16.382] 484|14
	WORD BatteryCellVoltageValue_192:14; // (0.001, 0)  [0,16.382] 498|14
      
	// BMS_CellVoltage7 0x269 64
	BYTE BMS_CellVoltage7_Valid:1;
	WORD BatteryCellVoltageValue_193:14; // (0.001, 0)  [0,16.382] 8|14
	WORD BatteryCellVoltageValue_194:14; // (0.001, 0)  [0,16.382] 22|14
	WORD BatteryCellVoltageValue_195:14; // (0.001, 0)  [0,16.382] 36|14
	WORD BatteryCellVoltageValue_196:14; // (0.001, 0)  [0,16.382] 50|14
	WORD BatteryCellVoltageValue_197:14; // (0.001, 0)  [0,16.382] 72|14
	WORD BatteryCellVoltageValue_198:14; // (0.001, 0)  [0,16.382] 86|14
	WORD BatteryCellVoltageValue_199:14; // (0.001, 0)  [0,16.382] 100|14
	WORD BatteryCellVoltageValue_200:14; // (0.001, 0)  [0,16.382] 114|14
	WORD BatteryCellVoltageValue_201:14; // (0.001, 0)  [0,16.382] 136|14
	WORD BatteryCellVoltageValue_202:14; // (0.001, 0)  [0,16.382] 150|14
	WORD BatteryCellVoltageValue_203:14; // (0.001, 0)  [0,16.382] 164|14
	WORD BatteryCellVoltageValue_204:14; // (0.001, 0)  [0,16.382] 178|14
	WORD BatteryCellVoltageValue_205:14; // (0.001, 0)  [0,16.382] 200|14
	WORD BatteryCellVoltageValue_206:14; // (0.001, 0)  [0,16.382] 214|14
	WORD BatteryCellVoltageValue_207:14; // (0.001, 0)  [0,16.382] 228|14
	WORD BatteryCellVoltageValue_208:14; // (0.001, 0)  [0,16.382] 242|14
	WORD BatteryCellVoltageValue_209:14; // (0.001, 0)  [0,16.382] 264|14
	WORD BatteryCellVoltageValue_210:14; // (0.001, 0)  [0,16.382] 278|14
	WORD BatteryCellVoltageValue_211:14; // (0.001, 0)  [0,16.382] 292|14
	WORD BatteryCellVoltageValue_212:14; // (0.001, 0)  [0,16.382] 306|14
	WORD BatteryCellVoltageValue_213:14; // (0.001, 0)  [0,16.382] 328|14
	WORD BatteryCellVoltageValue_214:14; // (0.001, 0)  [0,16.382] 342|14
	WORD BatteryCellVoltageValue_215:14; // (0.001, 0)  [0,16.382] 356|14
	WORD BatteryCellVoltageValue_216:14; // (0.001, 0)  [0,16.382] 370|14
	WORD BatteryCellVoltageValue_217:14; // (0.001, 0)  [0,16.382] 392|14
	WORD BatteryCellVoltageValue_218:14; // (0.001, 0)  [0,16.382] 406|14
	WORD BatteryCellVoltageValue_219:14; // (0.001, 0)  [0,16.382] 420|14
	WORD BatteryCellVoltageValue_220:14; // (0.001, 0)  [0,16.382] 434|14
	WORD BatteryCellVoltageValue_221:14; // (0.001, 0)  [0,16.382] 456|14
	WORD BatteryCellVoltageValue_222:14; // (0.001, 0)  [0,16.382] 470|14
	WORD BatteryCellVoltageValue_223:14; // (0.001, 0)  [0,16.382] 484|14
	WORD BatteryCellVoltageValue_224:14; // (0.001, 0)  [0,16.382] 498|14
      
	// BMS_CellVoltage8 0x26a 64
	BYTE BMS_CellVoltage8_Valid:1;
	WORD BatteryCellVoltageValue_225:14; // (0.001, 0)  [0,16.382] 8|14
	WORD BatteryCellVoltageValue_226:14; // (0.001, 0)  [0,16.382] 22|14
	WORD BatteryCellVoltageValue_227:14; // (0.001, 0)  [0,16.382] 36|14
	WORD BatteryCellVoltageValue_228:14; // (0.001, 0)  [0,16.382] 50|14
	WORD BatteryCellVoltageValue_229:14; // (0.001, 0)  [0,16.382] 72|14
	WORD BatteryCellVoltageValue_230:14; // (0.001, 0)  [0,16.382] 86|14
	WORD BatteryCellVoltageValue_231:14; // (0.001, 0)  [0,16.382] 100|14
	WORD BatteryCellVoltageValue_232:14; // (0.001, 0)  [0,16.382] 114|14
	WORD BatteryCellVoltageValue_233:14; // (0.001, 0)  [0,16.382] 136|14
	WORD BatteryCellVoltageValue_234:14; // (0.001, 0)  [0,16.382] 150|14
	WORD BatteryCellVoltageValue_235:14; // (0.001, 0)  [0,16.382] 164|14
	WORD BatteryCellVoltageValue_236:14; // (0.001, 0)  [0,16.382] 178|14
	WORD BatteryCellVoltageValue_237:14; // (0.001, 0)  [0,16.382] 200|14
	WORD BatteryCellVoltageValue_238:14; // (0.001, 0)  [0,16.382] 214|14
	WORD BatteryCellVoltageValue_239:14; // (0.001, 0)  [0,16.382] 228|14
	WORD BatteryCellVoltageValue_240:14; // (0.001, 0)  [0,16.382] 242|14
	WORD BatteryCellVoltageValue_241:14; // (0.001, 0)  [0,16.382] 264|14
	WORD BatteryCellVoltageValue_242:14; // (0.001, 0)  [0,16.382] 278|14
	WORD BatteryCellVoltageValue_243:14; // (0.001, 0)  [0,16.382] 292|14
	WORD BatteryCellVoltageValue_244:14; // (0.001, 0)  [0,16.382] 306|14
	WORD BatteryCellVoltageValue_245:14; // (0.001, 0)  [0,16.382] 328|14
	WORD BatteryCellVoltageValue_246:14; // (0.001, 0)  [0,16.382] 342|14
	WORD BatteryCellVoltageValue_247:14; // (0.001, 0)  [0,16.382] 356|14
	WORD BatteryCellVoltageValue_248:14; // (0.001, 0)  [0,16.382] 370|14
	WORD BatteryCellVoltageValue_249:14; // (0.001, 0)  [0,16.382] 392|14
	WORD BatteryCellVoltageValue_250:14; // (0.001, 0)  [0,16.382] 406|14
	WORD BatteryCellVoltageValue_251:14; // (0.001, 0)  [0,16.382] 420|14
	WORD BatteryCellVoltageValue_252:14; // (0.001, 0)  [0,16.382] 434|14
	WORD BatteryCellVoltageValue_253:14; // (0.001, 0)  [0,16.382] 456|14
	WORD BatteryCellVoltageValue_254:14; // (0.001, 0)  [0,16.382] 470|14
	WORD BatteryCellVoltageValue_255:14; // (0.001, 0)  [0,16.382] 484|14
	WORD BatteryCellVoltageValue_256:14; // (0.001, 0)  [0,16.382] 498|14
      
	// BMS_Charging_1 0x257 32
	BYTE BMS_Charging_1_Valid:1;
	WORD BCL_VoltageNeed_BMS:16; // (1, 0)  [0,1000] 0|16
	WORD BCL_CurrentNeed_BMS:16; // (1, -1600)  [-1600,0] 16|16
	BYTE BMS_ChargerMode:8; // (1, 0)  [0,255] 32|8
	BYTE BSM_BatteryVoltageAbnormal:2; // (1, 0)  [0,3] 40|2
	BYTE BSM_SOCAbnormal:2; // (1, 0)  [0,3] 42|2
	BYTE BSM_OverCurrentError:2; // (1, 0)  [0,3] 44|2
	BYTE BSM_OverTempError:2; // (1, 0)  [0,3] 46|2
	BYTE BSM_BatteryInsulationError:2; // (1, 0)  [0,3] 48|2
	BYTE BSM_ConnectSt:2; // (1, 0)  [0,3] 50|2
	BYTE BMS_ChargePermission:2; // (1, 0)  [0,3] 52|2
	WORD CCS_OuputVoltage:16; // (1, 0)  [0,1000] 64|16
	WORD CCS_OuputCurrent:16; // (1, -1600)  [-1600,0] 80|16
	WORD CCS_ChargingTime:16; // (1, 0)  [0,600] 96|16
	BYTE CCS_ChargePermission:2; // (1, 0)  [0,3] 112|2
	BYTE BST_SuspendReason:8; // (1, 0)  [0,252] 120|8
	WORD BST_SuspendReason_Fault:16; // (1, 0)  [0,65532] 128|16
	BYTE BST_SuspendReason_Error:8; // (1, 0)  [0,252] 144|8
	BYTE CST_SuspendReason:8; // (1, 0)  [0,252] 152|8
	WORD CST_SuspendReason_Fault:16; // (1, 0)  [0,65532] 160|16
	BYTE CST_SuspendReason_Error:8; // (1, 0)  [0,252] 176|8
      
	// BMS_Config 0x25d 32
	BYTE BMS_Config_Valid:1;
	WORD BCP_MaxVoltageAllow_SingleCell:16; // (0.01, 0)  [0,10] 0|16
	WORD BCP_MaxCurrentAllow:16; // (1, -1600)  [-1600,0] 16|16
	BYTE BCP_MaxTempAllow:8; // (1, -50)  [-50,200] 32|8
	BYTE BRO_BMSReady:8; // (1, 0)  [0,255] 40|8
	BYTE CRO_ChargeStationReady:8; // (1, 0)  [0,255] 48|8
	WORD CML_MaxOutputV_ChargeStation:16; // (1, 0)  [0,1000] 56|16
	WORD CML_MinOutputV_ChargeStation:16; // (1, 0)  [0,1000] 72|16
	WORD CML_MaxOutputCur_ChargeStation:16; // (1, -1600)  [-1600,0] 88|16
	WORD CML_MinOutputCur_ChargeStation:16; // (1, -1600)  [-1600,0] 104|16
	DWORD CHM_ProtocolVersion:24; // (1, 0)  [0,1.67772e+07] 120|24
	WORD BHM_MaxChargeVoltage:16; // (1, 0)  [0,65532] 144|16
	DWORD CRM_ChargeStationNumber:32; // (1, 0)  [0,0] 160|32
	DWORD CRM_ChargeStationAreaCode:24; // (1, 0)  [0,1.67772e+07] 192|24
	BYTE CRM_identification:8; // (1, 0)  [0,255] 216|8
      
	// BMS_Diag 0x267 32
	BYTE BMS_Diag_Valid:1;
	BYTE Checksum_BMS_Diag:8; // (1, 0)  [0,255] 0|8
	BYTE LiveCounter_BMS_Diag:4; // (1, 0)  [0,15] 8|4
	BYTE F_TemLow:1; // (1, 0)  [0,1] 14|1
	BYTE BMS_F_TherRunaway:1; // (1, 0)  [0,1] 22|1
	BYTE F_CellVolLow:2; // (1, 0)  [0,3] 24|2
	BYTE F_CellVolHigh:2; // (1, 0)  [0,3] 26|2
	BYTE F_SOCHigh:2; // (1, 0)  [0,3] 28|2
	BYTE F_CMCChain:2; // (1, 0)  [0,3] 30|2
	BYTE F_SOCLowCritical:1; // (1, 0)  [0,1] 32|1
	BYTE F_IVTSensor:1; // (1, 0)  [0,1] 33|1
	BYTE F_DCChgCurHigh:1; // (1, 0)  [0,1] 35|1
	BYTE F_OverCharge:2; // (1, 0)  [0,3] 36|2
	BYTE F_SOHLow:1; // (1, 0)  [0,1] 38|1
	BYTE F_DischgCurHigh:1; // (1, 0)  [0,1] 39|1
	BYTE F_ChgCurHigh:1; // (1, 0)  [0,1] 40|1
	BYTE F_BalanceCircuit:1; // (1, 0)  [0,1] 41|1
	BYTE F_CurSensor:1; // (1, 0)  [0,1] 42|1
	BYTE F_InletTempSensor:1; // (1, 0)  [0,1] 43|1
	BYTE F_OutletTempSensor:1; // (1, 0)  [0,1] 44|1
	BYTE F_EEPRead:1; // (1, 0)  [0,1] 45|1
	BYTE F_LVBattVol:1; // (1, 0)  [0,1] 46|1
	BYTE F_Airbag:1; // (1, 0)  [0,1] 47|1
	BYTE F_CellVolSam:1; // (1, 0)  [0,1] 48|1
	BYTE F_ModTempSam:1; // (1, 0)  [0,1] 49|1
	BYTE F_ChgPow:1; // (1, 0)  [0,1] 50|1
	BYTE F_DischgPow:1; // (1, 0)  [0,1] 51|1
	BYTE F_ACDCCur:1; // (1, 0)  [0,1] 52|1
	BYTE F_TherRunaway:1; // (1, 0)  [0,1] 53|1
	BYTE F_CANFail:1; // (1, 0)  [0,1] 54|1
	BYTE F_DCTimeout:1; // (1, 0)  [0,1] 55|1
	BYTE F_HCUMsg:1; // (1, 0)  [0,1] 56|1
	BYTE F_TemHigh:2; // (1, 0)  [0,3] 120|2
	BYTE F_HVBatSysVolLow:2; // (1, 0)  [0,3] 122|2
	BYTE F_HVBatSysVolHigh:2; // (1, 0)  [0,3] 124|2
	BYTE F_CellDevHigh:2; // (1, 0)  [0,3] 126|2
	BYTE F_SOCJump:2; // (1, 0)  [0,3] 128|2
	BYTE F_SOCLow:2; // (1, 0)  [0,3] 130|2
	BYTE F_TempDevHigh:2; // (1, 0)  [0,3] 132|2
      
	// BMS_Diag_Req 0x7e5 64
	BYTE BMS_Diag_Req_Valid:1;
	BYTE BMS_Phy_Req_Data:8; // (1, 0)  [0,255] 504|8
      
	// BMS_Diag_Resp 0x7ed 64
	BYTE BMS_Diag_Resp_Valid:1;
	BYTE BMS_Phy_Resp_Data:8; // (1, 0)  [0,255] 504|8
      
	// BMS_Finish 0x266 24
	BYTE BMS_Finish_Valid:1;
	WORD CSD_OutputPower_ChargeStation:16; // (1, 0)  [0,255] 0|16
	BYTE BEM_00Timeout:2; // (1, 0)  [0,3] 16|2
	BYTE BEM_AATimeout:2; // (1, 0)  [0,3] 18|2
	BYTE BEM_CTSCMLTimeout:2; // (1, 0)  [0,3] 20|2
	BYTE BEM_CROTimeout:2; // (1, 0)  [0,3] 22|2
	BYTE BEM_CCSTimeout:2; // (1, 0)  [0,3] 24|2
	BYTE BEM_CSDTimeout:2; // (1, 0)  [0,3] 26|2
	BYTE CEM_BRMTimeout:2; // (1, 0)  [0,3] 28|2
	BYTE CEM_BCPTimeout:2; // (1, 0)  [0,3] 30|2
	BYTE CEM_BROTimeout:2; // (1, 0)  [0,3] 32|2
	BYTE CEM_BCSTimeout:2; // (1, 0)  [0,3] 34|2
	BYTE CEM_BCLTimeout:2; // (1, 0)  [0,3] 36|2
	BYTE CEM_BSTTimeout:2; // (1, 0)  [0,3] 38|2
	BYTE CEM_BSDTimeout:2; // (1, 0)  [0,3] 40|2
	BYTE BEM_CSTTimeout:2; // (1, 0)  [0,3] 42|2
      
	// CGW_1 0x18e 64
	BYTE CGW_1_Valid:1;
	BYTE Checksum_CGW_1:8; // (1, 0)  [0,255] 0|8
	BYTE LiveCounter_CGW_1:4; // (1, 0)  [0,15] 8|4
	BYTE CGW_WindowHeatReq_Rear:1; // (1, 0)  [0,1] 17|1
	BYTE CGW_CamFOV_HeatReq:1; // (1, 0)  [0,1] 18|1
	BYTE CGW_LowBeamCmd:1; // (1, 0)  [0,1] 19|1
	BYTE CGW_KeyLocateReq:1; // (1, 0)  [0,1] 20|1
	BYTE CGW_DayRunningLightCmd:1; // (1, 0)  [0,1] 21|1
	BYTE CGW_LogoLightCmd:1; // (1, 0)  [0,1] 22|1
	BYTE CGW_FogBeamCmd:1; // (1, 0)  [0,1] 23|1
	BYTE CGW_LightLevelAdj:3; // (1, 0)  [0,7] 24|3
	BYTE CGW_LuggageDoorCtrCmd:2; // (1, 0)  [0,3] 27|2
	BYTE CGW_WindowHeatReq_Front:1; // (1, 0)  [0,1] 29|1
	BYTE CGW_SteeringWheelHeatReq:2; // (1, 0)  [0,3] 30|2
	BYTE CGW_AllDoorLockReq:2; // (1, 0)  [0,3] 32|2
	BYTE CGW_WiperSwitchCmd_Front:3; // (1, 0)  [0,7] 34|3
	BYTE CGW_WashSwitchCmd_Front:1; // (1, 0)  [0,1] 37|1
	BYTE CGW_HornHonkEnaReq:2; // (1, 0)  [0,3] 38|2
	BYTE CGW_RemoteFindCarCmd:3; // (1, 0)  [0,7] 40|3
	BYTE CGW_TurnLiLongOnOffReq:2; // (1, 0)  [0,3] 43|2
	BYTE CGW_TurningLightFrequency_Ctrl:3; // (1, 0)  [0,7] 45|3
	BYTE CGW_Req_FLWindow:7; // (1, 0)  [0,100] 48|7
	BYTE CGW_Req_FRWindow:7; // (1, 0)  [0,100] 56|7
	BYTE CGW_Req_RLWindow:7; // (1, 0)  [0,100] 64|7
	BYTE CGW_Req_RRWindow:7; // (1, 0)  [0,100] 72|7
	BYTE CGW_FLDoorLockReq:2; // (1, 0)  [0,3] 80|2
	BYTE CGW_FRDoorLockReq:2; // (1, 0)  [0,3] 82|2
	BYTE CGW_RLDoorLockReq:2; // (1, 0)  [0,3] 84|2
	BYTE CGW_RRDoorLockReq:2; // (1, 0)  [0,3] 86|2
	BYTE CGW_FLDoorLockElecReleaseReq:1; // (1, 0)  [0,1] 88|1
	BYTE CGW_FRDoorLockElecReleaseReq:1; // (1, 0)  [0,1] 89|1
	BYTE CGW_RLDoorLockElecReleaseReq:1; // (1, 0)  [0,1] 90|1
	BYTE CGW_RRDoorLockElecReleaseReq:1; // (1, 0)  [0,1] 91|1
	BYTE CGW_FrontPositionLightCmd:1; // (1, 0)  [0,1] 97|1
	BYTE CGW_RearPositionLightCmd:1; // (1, 0)  [0,1] 98|1
	BYTE CGW_ChildSafeLockFunSet_L_Win:2; // (1, 0)  [0,3] 100|2
	BYTE CGW_ChildSafeLockFunSet_R_Win:2; // (1, 0)  [0,3] 102|2
	BYTE CGW_DoorswitchinsidelightSet:2; // (1, 0)  [0,3] 104|2
	BYTE CGW_HornSoundgReq:2; // (1, 0)  [0,3] 107|2
	BYTE CGW_HighBeamCmd:2; // (1, 0)  [0,3] 109|2
	BYTE CGW_HornHonkDutyCyc:7; // (1, 0)  [0,100] 112|7
	BYTE CGW_SeatHeatLevel_RL_Set:3; // (1, 0)  [0,7] 121|3
	BYTE CGW_SeatHeatLevel_RR_Set:3; // (1, 0)  [0,7] 124|3
	BYTE CGW_BackLightBrightnessCmd:8; // (1, 0)  [0,100] 128|8
	BYTE RemoteMode:1; // (1, 0)  [0,1] 136|1
	BYTE CGW_VehicleBackLightCmd:1; // (1, 0)  [0,1] 137|1
	BYTE CGW_SeatHeatLevel_Driver_Set:3; // (1, 0)  [0,7] 138|3
	BYTE CGW_SeatHeatLevel_Passenger_Set:3; // (1, 0)  [0,7] 141|3
	BYTE CGW_SeatVentLevel_Driver_Set:3; // (1, 0)  [0,7] 144|3
	BYTE CGW_SeatVentLevel_Passenger_Set:3; // (1, 0)  [0,7] 147|3
	BYTE CGW_PSCUSeatStopMoveReq:1; // (1, 0)  [0,1] 150|1
	BYTE CGW_HornHonkCycle:8; // (50, 0)  [0,2000] 152|8
	BYTE CGW_DSeatReclineMotorReq:7; // (1, 0)  [0,110] 160|7
	BYTE CGW_HornHonkTime:8; // (1, 0)  [0,255] 168|8
	BYTE CGW_DSeatCushionMotorReq:7; // (1, 0)  [0,110] 176|7
	BYTE CGW_DSeatLengthMotorReq:7; // (1, 0)  [0,110] 184|7
	BYTE CGW_DSeatHeightMotorReq:7; // (1, 0)  [0,110] 192|7
	BYTE CGW_PSeatReclineMotorReq:7; // (1, 0)  [0,110] 200|7
	BYTE CGW_PSeatLegrestMotorReq:7; // (1, 0)  [0,110] 208|7
	BYTE CGW_PSeatLengthMotorReq:7; // (1, 0)  [0,110] 216|7
	BYTE CGW_PSeatHeightMotorReq:7; // (1, 0)  [0,110] 224|7
	BYTE CGW_SeatVentLevel_RL_Set:3; // (1, 0)  [0,7] 232|3
	BYTE CGW_SeatVentLevel_RR_Set:3; // (1, 0)  [0,7] 235|3
	BYTE CGW_ChildSafeLockCmd_L_Door:2; // (1, 0)  [0,3] 240|2
	BYTE CGW_ChildSafeLockCmd_R_Door:2; // (1, 0)  [0,3] 242|2
	BYTE CGW_DSCUSeatStopMoveReq:1; // (1, 0)  [0,1] 244|1
	BYTE CGW_DSCUPositionCmd:3; // (1, 0)  [0,7] 248|3
	BYTE CGW_PSCUPositionCmd:3; // (1, 0)  [0,7] 251|3
	BYTE CGW_TurningLightTime_Ctrl:8; // (1, 0)  [0,254] 256|8
	BYTE CGW_EffectivePlayReq:3; // (1, 0)  [0,7] 264|3
	BYTE CGW_EasyInOutFunSet_DSCU:2; // (1, 0)  [0,3] 267|2
	BYTE CGW_EasyInOutFunSet_PSCU:2; // (1, 0)  [0,3] 269|2
	BYTE CGW_PLGHeightReq:7; // (1, 0)  [0,100] 272|7
	BYTE CGW_PLG_MemoryPositionASet:7; // (1, 0)  [60,100] 280|7
	BYTE CGW_LeaveCarLockFunSet:2; // (1, 0)  [0,3] 288|2
	BYTE CGW_NearCarUnlockFunSet:2; // (1, 0)  [0,3] 290|2
      
	// CGW_2 0x191 64
	BYTE CGW_2_Valid:1;
	BYTE Checksum_CGW_2:8; // (1, 0)  [0,255] 0|8
	BYTE LiveCounter_CGW_2:4; // (1, 0)  [0,15] 8|4
	BYTE CGW_PositionLightSt:1; // (1, 0)  [0,1] 16|1
	BYTE CGW_OutsideLightFaultRemind:1; // (1, 0)  [0,1] 18|1
	BYTE CGW_HighBeamIndicatorSt:3; // (1, 0)  [0,7] 20|3
	BYTE CGW_HighBeamAutoSt:1; // (1, 0)  [0,1] 23|1
	BYTE CGW_ExteriorLightInd:3; // (1, 0)  [0,7] 24|3
	BYTE CGW_CamFOV_HeatSt:1; // (1, 0)  [0,1] 27|1
	BYTE CGW_WiperRepairPositionInd:2; // (1, 0)  [0,3] 31|2
	BYTE CGW_RearMirrorFoldFunctionInd:1; // (1, 0)  [0,1] 33|1
	BYTE CGW_LamplanguageSt:1; // (1, 0)  [0,1] 34|1
	BYTE CGW_OutsideRearMirrorHeatSt:1; // (1, 0)  [0,1] 35|1
	BYTE CGW_RLSFlautSt:1; // (1, 0)  [0,1] 39|1
	BYTE CGW_CarLockWindowsCloseFunInd:1; // (1, 0)  [0,1] 41|1
	BYTE CGW_FogLight_RearFunctionInd:1; // (1, 0)  [0,1] 42|1
	BYTE CGW_LogoLightFunctionInd:1; // (1, 0)  [0,1] 43|1
	BYTE CGW_AllWin_AutoCloseResultFb:2; // (1, 0)  [0,3] 44|2
	BYTE CGW_WelcomelightFunctionInd:1; // (1, 0)  [0,1] 46|1
	BYTE CGW_ACAutoSelfDryInd:1; // (1, 0)  [0,1] 47|1
	BYTE CGW_MirrorFoldSt_FL:3; // (1, 0)  [0,7] 48|3
	BYTE CGW_MirrorFoldSt_FR:3; // (1, 0)  [0,7] 51|3
	BYTE CGW_MirrorFoldSt_ALL:3; // (1, 0)  [0,7] 58|3
	BYTE CGW_CenterLockSwitchCtrlResp:2; // (1, 0)  [0,3] 61|2
	BYTE CGW_SteeringWheelHeatSt:1; // (1, 0)  [0,1] 63|1
	BYTE CurrentPosition_SSM_LIN:7; // (1, 0)  [0,100] 64|7
	BYTE Brightness_IR_Driver_LIN:8; // (4, 0)  [0,1012] 72|8
	BYTE Brightness_IR_Passenger_LIN:8; // (4, 0)  [0,1012] 80|8
	WORD Brightness_FW_LIN:10; // (6, 0)  [0,6126] 88|10
	BYTE RainIntensity_LIN:4; // (10, 0)  [0,100] 98|4
	BYTE CGW_LumbarSupportHardButAjTip_D:1; // (1, 0)  [0,1] 110|1
	BYTE CGW_LumbarSupportHardButAjTip_P:1; // (1, 0)  [0,1] 111|1
	BYTE SetSpeed_CGW_EWP1_LIN:8; // (28, 0)  [0,7000] 112|8
	BYTE CGW_LeaveCarPosCtrlResult_D:2; // (1, 0)  [0,3] 122|2
	BYTE CGW_LeaveCarPosCtrlResult_P:2; // (1, 0)  [0,3] 124|2
	BYTE CGW_RearWindowHeatingStatus:1; // (1, 0)  [0,1] 126|1
	BYTE CGW_FrontWindowHeatingStatus:1; // (1, 0)  [0,1] 127|1
	BYTE CGW_BackLightBrightnessInd:7; // (1, 0)  [0,100] 128|7
	WORD Temperature_LIN:9; // (0.5, -40)  [-40,90] 135|9
	BYTE CGW_LeaveCarPosTrigConditionSt:1; // (1, 0)  [0,1] 144|1
	BYTE CGW_MirrorIntPivotOutFunInd_L:1; // (1, 0)  [0,1] 145|1
	BYTE CGW_DriverPosTrigConditionSt:1; // (1, 0)  [0,1] 146|1
	BYTE CGW_DriverPosCtrlResult_D:2; // (1, 0)  [0,3] 147|2
	BYTE CGW_DriverPosCtrlResult_P:2; // (1, 0)  [0,3] 149|2
	BYTE CGW_MirrorIntPivotOutFunInd_R:1; // (1, 0)  [0,1] 151|1
	BYTE CGW_LockLightSiginalInd:2; // (1, 0)  [0,3] 160|2
	BYTE CGW_UnLockLightSiginalInd:2; // (1, 0)  [0,3] 162|2
	BYTE CGW_ChargeAVASInd:1; // (1, 0)  [0,1] 164|1
	BYTE MotionSt_SSM_LIN:1; // (1, 0)  [0,1] 165|1
	BYTE SensorMsgCounter_LIN:4; // (1, 0)  [0,15] 168|4
	BYTE LightSignalReady_LIN:1; // (1, 0)  [0,1] 172|1
	BYTE WiperSpeed_LIN:3; // (1, 0)  [0,7] 173|3
	BYTE Splash_LIN:1; // (1, 0)  [0,1] 176|1
	BYTE Light_On_LIN:1; // (1, 0)  [0,1] 177|1
	BYTE Light_On_Invers_LIN:1; // (1, 0)  [0,1] 178|1
	BYTE Twilight_On_LIN:1; // (1, 0)  [0,1] 179|1
	BYTE Twilight_On_Invers_LIN:1; // (1, 0)  [0,1] 180|1
	BYTE RS_Error_LIN:1; // (1, 0)  [0,1] 181|1
	BYTE LS_Error_LIN:1; // (1, 0)  [0,1] 182|1
	BYTE LIN_Error_LIN:1; // (1, 0)  [0,1] 183|1
	BYTE Calibrationstatus_LIN:2; // (1, 0)  [0,3] 184|2
	BYTE CGW_FLSeatComf_Resp:2; // (1, 0)  [0,3] 186|2
	BYTE CGW_FRSeatComf_Resp:2; // (1, 0)  [0,3] 188|2
	BYTE CGW_CarMode:2; // (1, 0)  [0,3] 190|2
	BYTE Brightness_IR_Left_LIN:8; // (4, 0)  [0,1012] 192|8
	BYTE CGW_SeatHeatSt_Driver:3; // (1, 0)  [0,7] 200|3
	BYTE CGW_SeatHeatSt_Passenger:3; // (1, 0)  [0,7] 203|3
	BYTE Status_SSM_LIN:2; // (1, 0)  [0,3] 206|2
	BYTE CGW_SeatVentSt_Driver:3; // (1, 0)  [0,7] 208|3
	BYTE CGW_SeatVentSt_Passenger:3; // (1, 0)  [0,7] 211|3
	BYTE ORM_R_PosMemoryCompleted_LIN:2; // (1, 0)  [0,3] 214|2
	BYTE Brightness_IR_Right_LIN:8; // (4, 0)  [0,1012] 216|8
	BYTE CGW_D_L_HorizontalPos_Fb:8; // (1, 0)  [0,100] 224|8
	BYTE CGW_D_L_VerticalPos_Fb:8; // (1, 0)  [0,100] 232|8
	BYTE CGW_D_R_HorizontalPos_Fb:8; // (1, 0)  [0,100] 240|8
	BYTE CGW_D_R_VerticalPos_Fb:8; // (1, 0)  [0,100] 248|8
	BYTE CGW_P_L_HorizontalPos_Fb:8; // (1, 0)  [0,100] 256|8
	BYTE CGW_P_L_VerticalPos_Fb:8; // (1, 0)  [0,100] 264|8
	BYTE CGW_P_R_HorizontalPos_Fb:8; // (1, 0)  [0,100] 272|8
	BYTE CGW_P_R_VerticalPos_Fb:8; // (1, 0)  [0,100] 280|8
	BYTE CGW_D_BlowMode_Fb:3; // (1, 0)  [0,7] 288|3
	BYTE CGW_P_BlowMode_Fb:3; // (1, 0)  [0,7] 291|3
	BYTE CGW_D_L_OutletOpenCloseSt:1; // (1, 0)  [0,1] 294|1
	BYTE CGW_D_R_OutletOpenCloseSt:1; // (1, 0)  [0,1] 295|1
	BYTE CGW_P_L_OutletOpenCloseSt:1; // (1, 0)  [0,1] 296|1
	BYTE CGW_P_R_OutletOpenCloseSt:1; // (1, 0)  [0,1] 297|1
	BYTE ORM_R_PosWriteCompleted_LIN:2; // (1, 0)  [0,3] 298|2
	BYTE ORM_L_PosWriteCompleted_LIN:2; // (1, 0)  [0,3] 300|2
	BYTE ORM_L_PosMemoryCompleted_LIN:2; // (1, 0)  [0,3] 302|2
	BYTE ORM_L_HorizontalPosData_LIN:8; // (1, 0)  [0,100] 304|8
	BYTE ORM_L_VerticalPositionData_LIN:8; // (1, 0)  [0,100] 312|8
	BYTE ORM_R_HorizontalPosData_LIN:8; // (1, 0)  [0,100] 320|8
	BYTE ORM_R_VerticalPositionData_LIN:8; // (1, 0)  [0,100] 328|8
	BYTE RespDATA1_ECV1_LIN:8; // (0.392, 0)  [0,99.96] 336|8
	BYTE RespDATA1_ECV2_LIN:8; // (0.392, 0)  [0,99.96] 344|8
	BYTE Humid_LIN:8; // (0.5, 0)  [0,100] 352|8
	WORD DewPointTemperature_LIN:11; // (0.1, -39.5)  [-39.5,60.4] 360|11
	BYTE HOD_HandOffDetected_LIN:2; // (1, 0)  [0,3] 372|2
	BYTE HOD_HODSystemError_LIN:1; // (1, 0)  [0,1] 374|1
	BYTE HOD_HODError_LIN:1; // (1, 0)  [0,1] 375|1
	BYTE HOD_CommunicationError_LIN:1; // (1, 0)  [0,1] 376|1
	BYTE HOD_UnderVoltageError_LIN:1; // (1, 0)  [0,1] 377|1
	BYTE HOD_OverVoltageError_LIN:1; // (1, 0)  [0,1] 378|1
	BYTE HOD_MessageContentError_LIN:1; // (1, 0)  [0,1] 379|1
	BYTE HOD_HODError2_LIN:1; // (1, 0)  [0,1] 380|1
	WORD Brightness_UP_LIN:10; // (6, 0)  [0,6126] 391|10
	BYTE SystemSt_SSM_LIN:1; // (1, 0)  [0,1] 401|1
      
	// CGW_3 0x192 32
	BYTE CGW_3_Valid:1;
	BYTE Checksum_CGW_3:8; // (1, 0)  [0,255] 0|8
	BYTE LiveCounter_CGW_3:4; // (1, 0)  [0,15] 8|4
	BYTE CGW_RemoteStartFailureReason:4; // (1, 0)  [0,15] 184|4
	BYTE CGW_ExitRemoteModeReason:4; // (1, 0)  [0,15] 188|4
	BYTE CGW_RC_PetModeSet:2; // (1, 0)  [0,3] 194|2
	BYTE CGW_RCF_IGON:2; // (1, 0)  [0,3] 196|2
	BYTE CGW_RCF_IGOFF:2; // (1, 0)  [0,3] 198|2
	BYTE CGW_RS_ChargeLimitSet:7; // (1, 0)  [0,100] 200|7
	BYTE CGW_RemoteIGOffFailureReason:2; // (1, 0)  [0,3] 208|2
	BYTE CGW_RC_AllDoorLockReq:2; // (1, 0)  [0,3] 214|2
	BYTE CGW_RC_LuggageDoorLock:2; // (1, 0)  [0,3] 216|2
      
	// CGW_4 0x193 32
	BYTE CGW_4_Valid:1;
	LLWORD CGW_VIN1:64; // (1, 0)  [0,0] 0|64
	LLWORD CGW_VIN2:64; // (1, 0)  [0,0] 64|64
	BYTE CGW_VIN3:8; // (1, 0)  [0,0] 128|8
      
	// CGW_5 0x194 32
	BYTE CGW_5_Valid:1;
	BYTE Checksum_CGW_5:8; // (1, 0)  [0,255] 0|8
	BYTE LiveCounter_CGW_5:4; // (1, 0)  [0,15] 8|4
	BYTE CGW_Rhythmiclight_PWM1:3; // (1, 0)  [0,7] 16|3
	BYTE CGW_Rhythmiclight_PWM2:3; // (1, 0)  [0,7] 19|3
      
	// CGW_Diag_Req 0x780 64
	BYTE CGW_Diag_Req_Valid:1;
	BYTE CGW_Phy_Req_Data:8; // (1, 0)  [0,255] 504|8
      
	// CGW_Diag_Resp 0x788 64
	BYTE CGW_Diag_Resp_Valid:1;
	BYTE CGW_Phy_Resp_Data:8; // (1, 0)  [0,255] 504|8
      
	// Charger_1 0x166 24
	BYTE Charger_1_Valid:1;
	BYTE Checksum_Charger_1:8; // (1, 0)  [0,255] 0|8
	BYTE LiveCounter_Charger_1:4; // (1, 0)  [0,15] 8|4
	WORD Charger_DCVOLTAGE:10; // (1, 0)  [0,750] 16|10
	BYTE Charger_Status:3; // (1, 0)  [0,7] 26|3
	BYTE Charger_CPStatus:2; // (1, 0)  [0,3] 30|2
	WORD Charger_DCCURRENT:10; // (0.1, 0)  [0,100] 32|10
	BYTE ACChargingPortLockStatus:1; // (1, 0)  [0,1] 42|1
	BYTE Charger_ACSupply_Status:2; // (1, 0)  [0,3] 44|2
	BYTE Charger_Temperature:8; // (1, -40)  [-40,210] 48|8
	BYTE Charger_MaxOutputDCPower:8; // (0.1, 0)  [0,20] 56|8
	WORD Charger_ACVoltage:10; // (1, 0)  [0,750] 68|10
	WORD Charger_ACCurrent:10; // (0.1, 0)  [0,100] 80|10
	BYTE Charger_ACPhase:1; // (1, 0)  [0,1] 95|1
	BYTE Charger_ACpower:8; // (0.1, 0)  [0,20] 96|8
	BYTE CP_PWMDuty:8; // (1, 0)  [0,100] 104|8
	BYTE CP_Frequence:8; // (10, 0)  [0,1200] 112|8
      
	// compressor_1 0x16a 16
	BYTE compressor_1_Valid:1;
	WORD SoftwareVersion:16; // (1, 0)  [0,65535] 0|16
	WORD CompressorVoltage:16; // (0.1, 0)  [0,6553.4] 16|16
	WORD CompressorCurrent:16; // (0.1, 0)  [0,6553.4] 32|16
	WORD CompressorPower:16; // (1, 0)  [0,65534] 48|16
	BYTE CompressorTemp:8; // (1, -40)  [-40,214] 64|8
	BYTE CurrentSensorFault:1; // (1, 0)  [0,1] 72|1
	BYTE MotorStartFault:1; // (1, 0)  [0,1] 73|1
	BYTE ShortCircuitFault:1; // (1, 0)  [0,1] 74|1
	BYTE OverVoltage:1; // (1, 0)  [0,1] 80|1
	BYTE UnderVoltage:1; // (1, 0)  [0,1] 81|1
	BYTE InverterUnderTemp:1; // (1, 0)  [0,1] 82|1
	BYTE InverterOverTemp:1; // (1, 0)  [0,1] 83|1
	BYTE CANCommunicationError:1; // (1, 0)  [0,1] 84|1
	BYTE MotorCurrentOverCurrent:1; // (1, 0)  [0,1] 85|1
	BYTE CompressorInitialize:1; // (1, 0)  [0,1] 88|1
	BYTE CompressorStandby:1; // (1, 0)  [0,1] 89|1
	BYTE CompressorOperation:1; // (1, 0)  [0,1] 90|1
	BYTE CompressorWaitFault:1; // (1, 0)  [0,1] 91|1
	BYTE CompressorSleepFault:1; // (1, 0)  [0,1] 92|1
	BYTE CompressorFault:1; // (1, 0)  [0,1] 93|1
	WORD CompressorSpeed:16; // (1, 0)  [0,65534] 96|16
      
	// Compressor_Diag_Req 0x741 64
	BYTE Compressor_Diag_Req_Valid:1;
	BYTE Compressor_Phy_Req_Data:8; // (1, 0)  [0,255] 504|8
      
	// Compressor_Diag_Resp 0x749 64
	BYTE Compressor_Diag_Resp_Valid:1;
	BYTE Compressor_Phy_Resp_Data:8; // (1, 0)  [0,255] 504|8
      
	// CSC_1 0x104 8
	BYTE CSC_1_Valid:1;
	BYTE CruiseMainSwitch:1; // (1, 0)  [0,1] 16|1
	BYTE CruiseCancelSwitch:1; // (1, 0)  [0,1] 17|1
	BYTE SetOrDecreaseSpeedSwitch:1; // (1, 0)  [0,1] 18|1
	BYTE ResumeOIncreaseSpeedSwitch:1; // (1, 0)  [0,1] 19|1
	BYTE IncreaseDistanceSwitch:1; // (1, 0)  [0,1] 20|1
	BYTE DecreaseDistanceSwitch:1; // (1, 0)  [0,1] 21|1
	BYTE CruiseSwitchErrorSt:1; // (1, 0)  [0,1] 23|1
      
	// DCDC_1 0x82 16
	BYTE DCDC_1_Valid:1;
	BYTE Checksum_DCDC_1:8; // (1, 0)  [0,255] 0|8
	BYTE LiveCounter_DCDC_1:4; // (1, 0)  [0,15] 8|4
	WORD DCDC_OutputCurrent:10; // (1, 0)  [0,400] 16|10
	BYTE DCDC_Status:2; // (1, 0)  [0,3] 26|2
	BYTE DCDC_OverCurrentError:1; // (1, 0)  [0,1] 28|1
	BYTE DCDC_LowVoltageError:1; // (1, 0)  [0,1] 29|1
	BYTE DCDC_OutputVoltage:8; // (0.1, 0)  [0,20] 32|8
	BYTE DCDC_InputCurrent:8; // (0.1, 0)  [0,20] 40|8
	BYTE DCDC_Temperature:8; // (1, -40)  [-40,210] 48|8
	WORD DCDC_InputVoltage:10; // (1, 0)  [0,750] 56|10
	BYTE DCDC_DTC:8; // (1, 0)  [0,255] 72|8
	BYTE Charger_DTC:8; // (1, 0)  [0,255] 80|8
      
	// DCDC_Diag_Req 0x7c1 64
	BYTE DCDC_Diag_Req_Valid:1;
	BYTE DCDC_Phy_Req_Data:8; // (1, 0)  [0,255] 504|8
      
	// DCDC_Diag_Resp 0x7c9 64
	BYTE DCDC_Diag_Resp_Valid:1;
	BYTE DCDC_Phy_Resp_Data:8; // (1, 0)  [0,255] 504|8
      
	// DDCU_1 0x187 16
	BYTE DDCU_1_Valid:1;
	BYTE CurrentPosition_FLWin:7; // (1, 0)  [0,100] 16|7
	BYTE DoorSt_Driver:1; // (1, 0)  [0,1] 23|1
	BYTE DoorLockSt_FL:2; // (1, 0)  [0,3] 24|2
	BYTE DoorLockSt_RL:2; // (1, 0)  [0,3] 38|2
	BYTE CurrentPosition_RLWin:7; // (1, 0)  [0,100] 40|7
	BYTE DoorSt_RL:1; // (1, 0)  [0,1] 47|1
	BYTE DoorWindowWorkingSt_RL:3; // (1, 0)  [0,7] 52|3
	BYTE ElectricSuctionDoorFunInd_FL:1; // (1, 0)  [0,1] 56|1
	BYTE ElectricSuctionDoorFunInd_RL:1; // (1, 0)  [0,1] 57|1
	BYTE DoorWindowWorkingSt_FL:3; // (1, 0)  [0,7] 58|3
	BYTE ElectricSuctionDoorLockFaultSt_FL:1; // (1, 0)  [0,1] 61|1
	BYTE ElectricSuctionDoorLockFaultSt_RL:1; // (1, 0)  [0,1] 62|1
	BYTE DoorLockFaultSt_FL:1; // (1, 0)  [0,1] 63|1
	BYTE DoorLockFaultSt_RL:1; // (1, 0)  [0,1] 64|1
	BYTE WindowProtectedSt_FL:1; // (1, 0)  [0,1] 65|1
	BYTE WindowProtectedSt_RL:1; // (1, 0)  [0,1] 66|1
      
	// Diag_Fun_Req 0x7df 64
	BYTE Diag_Fun_Req_Valid:1;
	BYTE Diag_Fun_Req_Data:8; // (1, 0)  [0,255] 504|8
      
	// DMS_1 0x17e 16
	BYTE DMS_1_Valid:1;
	BYTE Checksum_DMS_1:8; // (1, 0)  [0,255] 0|8
	BYTE LiveCounter_DMS_1:4; // (1, 0)  [0,15] 8|4
	BYTE DMS_TCUModeChangeCmd:4; // (1, 0)  [0,15] 16|4
	BYTE DMS_EMSModeChangeCmd:3; // (1, 0)  [0,7] 20|3
	BYTE ShowCarmode:1; // (1, 0)  [0,1] 23|1
	BYTE DMS_ESCModeChangeCmd:4; // (1, 0)  [0,15] 24|4
	BYTE DMS_EPSModeChangeCmd:2; // (1, 0)  [0,3] 28|2
	BYTE DMS_EPBSwitchCmd:2; // (1, 0)  [0,3] 30|2
	BYTE BrakePedalModeCmd:2; // (1, 0)  [0,3] 32|2
	BYTE DMS_TrailerModeReq:2; // (1, 0)  [0,3] 34|2
	BYTE DMS_VehicleModeInfo:4; // (1, 0)  [0,15] 36|4
	BYTE DMS_VCUModeChangeCmd:3; // (1, 0)  [0,7] 40|3
	BYTE DMS_ErrorStatus:1; // (1, 0)  [0,1] 43|1
	BYTE DMSndividualMode_EMSTCUESP:3; // (1, 0)  [0,7] 44|3
	BYTE DMS_ModeChangeInProcess:1; // (1, 0)  [0,1] 47|1
	BYTE DMS_MainMode:4; // (1, 0)  [0,15] 48|4
	BYTE DMS_TargetVehicleMode:4; // (1, 0)  [0,15] 52|4
	BYTE DMS_TipInfo:4; // (1, 0)  [0,15] 56|4
	BYTE DMSndividualMode_EPS:2; // (1, 0)  [0,3] 60|2
	BYTE DMS_HCUIndividualMode_Accel:3; // (1, 0)  [0,7] 64|3
	BYTE DMS_HCUIndividualMode_SlipEnerRec:3; // (1, 0)  [0,7] 67|3
	BYTE DMS_HCUIndividualModeChangeCmd_Accel:3; // (1, 0)  [0,7] 72|3
	BYTE DMS_HCUIndividualModeChangeCmd_SlipEnerRec:3; // (1, 0)  [0,7] 75|3
	BYTE CarFuncMode_NOIGOFF:1; // (1, 0)  [0,1] 78|1
	BYTE PetMode:1; // (1, 0)  [0,1] 80|1
	BYTE CampingMode:1; // (1, 0)  [0,1] 81|1
	BYTE WashCarMode:1; // (1, 0)  [0,1] 82|1
	BYTE ShortRestMode:1; // (1, 0)  [0,1] 83|1
	BYTE IntelligentSceneMode:1; // (1, 0)  [0,1] 84|1
	BYTE ExtremeEnergySavingMode:1; // (1, 0)  [0,1] 85|1
      
	// DP_1 0x129 8
	BYTE DP_1_Valid:1;
	BYTE EngineISSSwitch:1; // (1, 0)  [0,1] 16|1
	BYTE DP_LDWLDPSwitch:2; // (1, 0)  [0,3] 17|2
      
	// DSCU_1 0x188 32
	BYTE DSCU_1_Valid:1;
	BYTE CurrentPosition_DriverSeat_LengthMotor:7; // (1, 0)  [0,100] 16|7
	BYTE CurrentPosition_DriverSeat_HeightMotor:7; // (1, 0)  [0,100] 24|7
	BYTE CurrentPosition_DriverSeat_ReclineMotor:7; // (1, 0)  [0,100] 32|7
	BYTE CurrentPosition_DriverSeat_CushionMotor:7; // (1, 0)  [0,100] 40|7
	BYTE OneClickComfortEnjoy_Hard_D:2; // (1, 0)  [0,3] 70|2
	BYTE EasyInOutFunInd_DSCU:1; // (1, 0)  [0,1] 111|1
	BYTE ErrorWarning_DSCU:1; // (1, 0)  [0,1] 119|1
	BYTE DSCUMemorizePosInd:3; // (1, 0)  [0,7] 160|3
	BYTE DSCUPositionSt:3; // (1, 0)  [0,7] 163|3
	BYTE LeaveCarPosTrigConditionSt:1; // (1, 0)  [0,1] 166|1
	BYTE DriverPosTrigConditionSt:1; // (1, 0)  [0,1] 167|1
	BYTE DSCUPosUpdateSt:3; // (1, 0)  [0,7] 168|3
	BYTE DSCUMovementSt:2; // (1, 0)  [0,3] 174|2
	BYTE DSCUEasyInOutPopWin:1; // (1, 0)  [0,1] 176|1
	BYTE DSCUPosSelectedSt:3; // (1, 0)  [0,7] 177|3
      
	// DSCU_Diag_Req 0x760 64
	BYTE DSCU_Diag_Req_Valid:1;
	BYTE DSCU_Phy_Req_Data:8; // (1, 0)  [0,255] 504|8
      
	// DSCU_Diag_Resp 0x768 64
	BYTE DSCU_Diag_Resp_Valid:1;
	BYTE DSCU_Phy_Resp_Data:8; // (1, 0)  [0,255] 504|8
      
	// EEM_2 0x9a 8
	BYTE EEM_2_Valid:1;
	BYTE Checksum_EEM_2:8; // (1, 0)  [0,255] 0|8
	BYTE LiveCounter_EEM_2:4; // (1, 0)  [0,15] 8|4
	BYTE EEM_DCDCLVOutputVoltageRequest:8; // (0.1, 0)  [0,20] 16|8
	BYTE EEM_DCDCLVOutputRequest:1; // (1, 0)  [0,1] 24|1
	BYTE EEM_DCDCStatus:3; // (1, 0)  [0,7] 25|3
	BYTE EEM_DCDCModeControl:2; // (1, 0)  [0,3] 28|2
	WORD EEM_DCDCLVOutputCurrentLimit:9; // (1, 0)  [0,400] 32|9
      
	// EGSM_1 0x103 8
	BYTE EGSM_1_Valid:1;
	BYTE Checksum_EGSM_1:8; // (1, 0)  [0,255] 0|8
	BYTE LiveCounter_EGSM_1:4; // (1, 0)  [0,15] 8|4
	BYTE EGSM_ParkButton:1; // (1, 0)  [0,1] 16|1
	BYTE EGSM_ParkButtonErrorSt:1; // (1, 0)  [0,1] 17|1
	BYTE EGSM_LeverPositionSwErrorSt:1; // (1, 0)  [0,1] 23|1
	BYTE EGSM_LeverPosition:3; // (1, 0)  [0,7] 24|3
	BYTE EGSM_ErrorStatus:1; // (1, 0)  [0,1] 27|1
      
	// EMS_1 0x84 32
	BYTE EMS_1_Valid:1;
	BYTE Checksum_EMS_1:8; // (1, 0)  [0,255] 0|8
	BYTE LiveCounter_EMS_1:4; // (1, 0)  [0,15] 8|4
	WORD ActualNetTorq:12; // (0.25, -350)  [-350,673.25] 12|12
	WORD MaximumTorq:12; // (0.25, -350)  [-350,673.25] 24|12
	WORD MinimumTorq:12; // (0.25, -350)  [-350,673.25] 36|12
	WORD TorqLosses:10; // (0.25, 0)  [0,255.25] 48|10
	WORD EngineSpeed:16; // (0.25, 0)  [0,16383.2] 88|16
	BYTE TargetIdleSpeed:8; // (10, 0)  [0,2530] 104|8
	BYTE EngineSt:3; // (1, 0)  [0,7] 112|3
	BYTE FuelCutoffSt:1; // (1, 0)  [0,1] 126|1
      
	// EMS_2 0x16b 32
	BYTE EMS_2_Valid:1;
	BYTE Checksum_EMS_2:8; // (1, 0)  [0,255] 0|8
	BYTE LiveCounter_EMS_2:4; // (1, 0)  [0,15] 8|4
	WORD FuelConsumptionInst:16; // (5.96e-05, 0)  [0,3.90577] 16|16
	BYTE SVSInfo:1; // (1, 0)  [0,1] 32|1
	BYTE MILInfo:1; // (1, 0)  [0,1] 33|1
	BYTE EngineOilPressureWarning:1; // (1, 0)  [0,1] 36|1
	BYTE RelativeAirCharge:8; // (0.4, 0)  [0,100] 40|8
	BYTE EngineTemp:8; // (0.75, -48)  [-48,141.75] 48|8
	BYTE DrivingCycle:1; // (1, 0)  [0,1] 68|1
	BYTE WarmUpCycle:1; // (1, 0)  [0,1] 80|1
	BYTE PFCCFlag:1; // (1, 0)  [0,1] 81|1
	BYTE HighpressureTankPortUnlockPermission:1; // (1, 0)  [0,1] 99|1
      
	// EMS_Diag_Req 0x7e0 64
	BYTE EMS_Diag_Req_Valid:1;
	BYTE EMS_Phy_Req_Data:8; // (1, 0)  [0,255] 504|8
      
	// EMS_Diag_Resp 0x7e8 64
	BYTE EMS_Diag_Resp_Valid:1;
	BYTE EMS_Phy_Resp_Data:8; // (1, 0)  [0,255] 504|8
      
	// EPB_1 0x8d 16
	BYTE EPB_1_Valid:1;
	BYTE Checksum_EPB_1:8; // (1, 0)  [0,255] 0|8
	BYTE LiveCounter_EPB_1:4; // (1, 0)  [0,15] 8|4
	BYTE EPB_Switch:2; // (1, 0)  [0,3] 12|2
	BYTE RWU_Active:1; // (1, 0)  [0,1] 14|1
	BYTE SRU_Active:1; // (1, 0)  [0,1] 15|1
	BYTE LampCmd_EPB_1:2; // (1, 0)  [0,3] 18|2
	BYTE ErrorSt_EPB_1:2; // (1, 0)  [0,3] 20|2
	WORD EPBDecelerationRequest:12; // (0.01, -20.47)  [-20.47,20.46] 24|12
	BYTE StatusEPBDecelerationRequest:1; // (1, 0)  [0,1] 36|1
	BYTE BrakeLightCtrlCmd_EPB_1:1; // (1, 0)  [0,1] 47|1
	BYTE WorkingSt_EPB_1:3; // (1, 0)  [0,7] 48|3
	BYTE EPB_TipInformation:4; // (1, 0)  [0,15] 53|4
	BYTE AutoLockFunctionSt_EPB_1:1; // (1, 0)  [0,1] 57|1
      
	// EPS_1 0x8e 32
	BYTE EPS_1_Valid:1;
	BYTE Checksum_EPS_1:8; // (1, 0)  [0,255] 0|8
	BYTE LiveCounter_EPS_1:4; // (1, 0)  [0,15] 8|4
	WORD ActAssistTorque_LateralCtrl:10; // (0.01, 0)  [0,10] 16|10
	BYTE ActAssistTorqueSign_LateralCtrl:1; // (1, 0)  [0,1] 26|1
	BYTE EPS_ModeChangeEnable:1; // (1, 0)  [0,1] 27|1
	BYTE EPS_WorkingMode:4; // (1, 0)  [0,15] 28|4
	WORD MaxAllowTorque_LateralCtrl:10; // (0.01, 0)  [0,10] 32|10
	BYTE MaxAllowTorqueSign_LateralCtrl:1; // (1, 0)  [0,1] 42|1
	WORD MinAllowTorque_LateralCtrl:10; // (0.01, 0)  [0,10] 48|10
	BYTE MinAllowTorqueSign_LateralCtrl:1; // (1, 0)  [0,1] 58|1
	WORD SteeringWheelAngle:15; // (0.04375, 0)  [0,1433.51] 59|15
	BYTE SteeringWheelAngleSign:1; // (1, 0)  [0,1] 74|1
	WORD SteeringWheelSpeed:15; // (0.04375, 0)  [0,1433.51] 80|15
	BYTE SteeringWheelSpeedSign:1; // (1, 0)  [0,1] 95|1
	BYTE SAS_St:2; // (1, 0)  [0,3] 96|2
      
	// EPS_2 0x10c 16
	BYTE EPS_2_Valid:1;
	BYTE Checksum_EPS_2:8; // (1, 0)  [0,255] 0|8
	BYTE LiveCounter_EPS_2:4; // (1, 0)  [0,15] 8|4
	WORD HandSteeringTorque:10; // (0.01, 0)  [0,10] 16|10
	BYTE HandSteeringTorqueSign:1; // (1, 0)  [0,1] 26|1
	BYTE ErrorStatus_EPS:2; // (1, 0)  [0,3] 27|2
	BYTE EPS_SteeringCtrlStatus:3; // (1, 0)  [0,7] 29|3
	BYTE EPS_APAAbortFeedback:5; // (1, 0)  [0,31] 32|5
	BYTE EPS_APARequestFeedback:1; // (1, 0)  [0,1] 37|1
	BYTE EPS_APAStatus:1; // (1, 0)  [0,1] 38|1
      
	// EPS_Diag_Req 0x7a2 64
	BYTE EPS_Diag_Req_Valid:1;
	BYTE EPS_Phy_Req_Data:8; // (1, 0)  [0,255] 504|8
      
	// EPS_Diag_Resp 0x7aa 64
	BYTE EPS_Diag_Resp_Valid:1;
	BYTE EPS_Phy_Resp_Data:8; // (1, 0)  [0,255] 504|8
      
	// ESP_1 0x8c 32
	BYTE ESP_1_Valid:1;
	BYTE Checksum_ESP_1:8; // (1, 0)  [0,255] 0|8
	BYTE LiveCounter_ESP_1:4; // (1, 0)  [0,15] 8|4
	WORD WheelSpeed_FL:15; // (0.01, 0)  [0,327.65] 16|15
	WORD WheelSpeed_FR:15; // (0.01, 0)  [0,327.65] 32|15
	WORD WheelSpeed_RL:15; // (0.01, 0)  [0,327.65] 48|15
	WORD WheelSpeed_RR:15; // (0.01, 0)  [0,327.65] 64|15
	WORD VehicleSpeed:15; // (0.01, 0)  [0,327.65] 80|15
	BYTE DrivingDirection:2; // (1, 0)  [0,3] 96|2
	BYTE DrivingDirectionSt:1; // (1, 0)  [0,1] 98|1
	BYTE WheelCyBrakeForce:1; // (1, 0)  [0,1] 110|1
	WORD TorqueReductionFast_TCS:12; // (1, 0)  [0,4000] 112|12
	WORD TorqueIncrease_MSR:13; // (1, -4000)  [-4000,4000] 128|13
	BYTE TorqReductionFastSt_TCS:1; // (1, 0)  [0,1] 141|1
	BYTE TorqueIncreaseSt_MSR:1; // (1, 0)  [0,1] 142|1
	WORD RegenerationTorqueRequest:12; // (1, -4000)  [-4000,0] 144|12
	BYTE ESC_RegenerationTorqueReq_Q:2; // (1, 0)  [0,3] 156|2
	WORD IBC_SimulatorPressure:10; // (0.3, -5)  [-5,301.3] 158|10
	BYTE IBC_SimulatorPressureSt:1; // (1, 0)  [0,1] 168|1
	BYTE IBC_SystemStatus:3; // (1, 0)  [0,7] 170|3
	BYTE IBC_PlungerPressureSt:1; // (1, 0)  [0,1] 173|1
	WORD IBC_PlungerPressure:10; // (0.3, -5)  [-5,301.3] 174|10
	WORD IBC_InputRodStroke:10; // (0.05, -5)  [-5,46.05] 184|10
	BYTE IBC_InputRodStrokeSt:1; // (1, 0)  [0,1] 194|1
	BYTE BrakeFluidWarning:2; // (1, 0)  [0,3] 196|2
	BYTE FWAWarning:2; // (1, 0)  [0,3] 200|2
	BYTE TwoFootBrakeSt:1; // (1, 0)  [0,1] 202|1
	BYTE DegradedBBFWarning:1; // (1, 0)  [0,1] 203|1
      
	// ESP_2 0x10a 32
	BYTE ESP_2_Valid:1;
	BYTE Checksum_ESP_2:8; // (1, 0)  [0,255] 0|8
	BYTE LiveCounter_ESP_2:4; // (1, 0)  [0,15] 8|4
	BYTE WheelPulse_FL:8; // (1, 0)  [0,253] 16|8
	BYTE WheelPulse_FR:8; // (1, 0)  [0,253] 24|8
	BYTE WheelPulse_RL:8; // (1, 0)  [0,253] 32|8
	BYTE WheelPulse_RR:8; // (1, 0)  [0,253] 40|8
	BYTE WheelSpeedDirection_FL:2; // (1, 0)  [0,3] 48|2
	BYTE WheelSpeedDirection_FR:2; // (1, 0)  [0,3] 50|2
	BYTE WheelSpeedDirection_RL:2; // (1, 0)  [0,3] 52|2
	BYTE WheelSpeedDirection_RR:2; // (1, 0)  [0,3] 54|2
	WORD BrakeTorqueOnWheels:12; // (2, 0)  [0,8188] 56|12
	BYTE WorkingSt_ESP:1; // (1, 0)  [0,1] 68|1
	BYTE ErrorSt_ESP:1; // (1, 0)  [0,1] 69|1
	BYTE Intervention_ESP:1; // (1, 0)  [0,1] 70|1
	BYTE ErrorSt_ABS:1; // (1, 0)  [0,1] 71|1
	BYTE Intervention_ABS:1; // (1, 0)  [0,1] 72|1
	BYTE ESP_Status_RollerBenchMode:1; // (1, 0)  [0,1] 73|1
	BYTE Intervention_TCS:1; // (1, 0)  [0,1] 74|1
	BYTE ErrorSt_EBD:1; // (1, 0)  [0,1] 75|1
	BYTE AvailableSt_CDP:1; // (1, 0)  [0,1] 76|1
	BYTE Intervention_CDP_RWU:1; // (1, 0)  [0,1] 77|1
	BYTE AvailableSt_HHC:1; // (1, 0)  [0,1] 78|1
	BYTE Intervention_HHC:1; // (1, 0)  [0,1] 79|1
	BYTE ErrorSt_AVH:1; // (1, 0)  [0,1] 83|1
	BYTE WorkingSt_AVH:2; // (1, 0)  [0,3] 84|2
	BYTE AvailableSt_CDDS:1; // (1, 0)  [0,1] 86|1
	BYTE Intervention_CDDS:1; // (1, 0)  [0,1] 87|1
	BYTE AvailableSt_AEB:1; // (1, 0)  [0,1] 88|1
	BYTE Intervention_AEB:1; // (1, 0)  [0,1] 89|1
	BYTE AvailableSt_ABP:1; // (1, 0)  [0,1] 90|1
	BYTE Intervention_ABP:1; // (1, 0)  [0,1] 91|1
	BYTE AvailableSt_AWB:1; // (1, 0)  [0,1] 92|1
	BYTE Intervention_AWB:1; // (1, 0)  [0,1] 93|1
	BYTE AvailableSt_HBA:1; // (1, 0)  [0,1] 94|1
	BYTE Intervention_HBA:1; // (1, 0)  [0,1] 95|1
	BYTE Intervention_EmergencyBrake:1; // (1, 0)  [0,1] 96|1
	BYTE VehicleStandstillSt:1; // (1, 0)  [0,1] 97|1
	BYTE BrakeLightCtrlCmd:1; // (1, 0)  [0,1] 98|1
	BYTE AvailableSt_MSR:2; // (1, 0)  [0,3] 99|2
	BYTE RoughRoadLevel:3; // (1, 0)  [0,7] 101|3
	BYTE BrakeOverHeat:1; // (1, 0)  [0,1] 104|1
	BYTE BrakePedalModeSt:2; // (1, 0)  [0,3] 105|2
	WORD EngineTorqueReq_TCH:12; // (0.25, 0)  [0,1023.25] 108|12
	BYTE EngineTorqueReqSt_TCH:1; // (1, 0)  [0,1] 120|1
	BYTE TargetGearRequest_TCH:3; // (1, 0)  [0,7] 121|3
	BYTE GearRequestEnable_TCH:1; // (1, 0)  [0,1] 124|1
	BYTE APA_LCSt:3; // (1, 0)  [0,7] 125|3
	BYTE APA_LCFailureSt:3; // (1, 0)  [0,7] 128|3
	BYTE APA_LC_available:3; // (1, 0)  [0,7] 132|3
	BYTE WorkingSt_CST:2; // (1, 0)  [0,3] 136|2
      
	// ESP_3 0x10b 8
	BYTE ESP_3_Valid:1;
	BYTE Checksum_ESP_3:8; // (1, 0)  [0,255] 0|8
	BYTE LiveCounter_ESP_3:4; // (1, 0)  [0,15] 8|4
	WORD YawRate:12; // (0.05, -100)  [-100,100] 16|12
	BYTE YRSSt:1; // (1, 0)  [0,1] 28|1
	WORD Accletation_X:11; // (0.027127, -21.593)  [-21.593,21.593] 29|11
	WORD Accletation_Y:11; // (0.027127, -21.593)  [-21.593,21.593] 48|11
	BYTE ErrorSt_YRS:1; // (1, 0)  [0,1] 59|1
      
	// ESP_Tyre 0x201 8
	BYTE ESP_Tyre_Valid:1;
	BYTE ESP_TPMSSysSt:1; // (1, 0)  [0,1] 16|1
	BYTE ESP_TPMSWarningLamp:1; // (1, 0)  [0,1] 17|1
	BYTE ESP_TPMSResetSt:3; // (1, 0)  [0,7] 18|3
	BYTE ProhibitCaliSt:2; // (1, 0)  [0,3] 21|2
	BYTE ITPMS_MajorSWNeedReset:1; // (1, 0)  [0,1] 23|1
	BYTE ESP_PressureStatus_FL:2; // (1, 0)  [0,3] 24|2
	BYTE ESP_PressureStatus_FR:2; // (1, 0)  [0,3] 26|2
	BYTE ESP_PressureStatus_RL:2; // (1, 0)  [0,3] 28|2
	BYTE ESP_PressureStatus_RR:2; // (1, 0)  [0,3] 30|2
      
	// FL_Diag_Req 0x712 64
	BYTE FL_Diag_Req_Valid:1;
	BYTE FL_Phy_Req_Data:8; // (1, 0)  [0,255] 504|8
      
	// FL_Diag_Resp 0x71a 64
	BYTE FL_Diag_Resp_Valid:1;
	BYTE FL_Phy_Resp_Data:8; // (1, 0)  [0,255] 504|8
      
	// FR_Diag_Req 0x713 64
	BYTE FR_Diag_Req_Valid:1;
	BYTE FR_Phy_Req_Data:8; // (1, 0)  [0,255] 504|8
      
	// FR_Diag_Resp 0x71b 64
	BYTE FR_Diag_Resp_Valid:1;
	BYTE FR_Phy_Resp_Data:8; // (1, 0)  [0,255] 504|8
      
	// Fradar_1 0x121 8
	BYTE Fradar_1_Valid:1;
	BYTE LiveCounter_Fradar_1:4; // (1, 0)  [0,15] 8|4
	BYTE CalibrationSt_FRadar1:2; // (1, 0)  [0,3] 16|2
	BYTE ErrorSt_FRadar1:2; // (1, 0)  [0,3] 18|2
	BYTE FRBliSts:1; // (1, 0)  [0,1] 20|1
      
	// Fradar_Diag_Req 0x711 64
	BYTE Fradar_Diag_Req_Valid:1;
	BYTE Fradar_Phy_Req_Data:8; // (1, 0)  [0,255] 504|8
      
	// Fradar_Diag_Resp 0x719 64
	BYTE Fradar_Diag_Resp_Valid:1;
	BYTE Fradar_Phy_Resp_Data:8; // (1, 0)  [0,255] 504|8
      
	// GCU_Diag_Req 0x7c7 64
	BYTE GCU_Diag_Req_Valid:1;
	BYTE GCU_Phy_Req_Data:8; // (1, 0)  [0,255] 504|8
      
	// GCU_Diag_Resp 0x7cf 64
	BYTE GCU_Diag_Resp_Valid:1;
	BYTE GCU_Phy_Resp_Data:8; // (1, 0)  [0,255] 504|8
      
	// GPS_1 0x18f 24
	BYTE GPS_1_Valid:1;
	DWORD GPS_Latitude:29; // (1e-06, 0)  [0,90] 16|29
	BYTE GPS_LatitudeStatus:2; // (1, 0)  [0,3] 45|2
	DWORD GPS_Longitude:29; // (1e-06, 0)  [0,180] 48|29
	BYTE GPS_LongitudeStatus:2; // (1, 0)  [0,3] 80|2
	WORD GPS_DirectionAngle:9; // (1, 0)  [0,359] 88|9
	WORD GPS_Altitude:14; // (1, -413)  [-413,8848] 104|14
	BYTE GPS_LocationStatus:2; // (1, 0)  [0,3] 120|2
      
	// GW_indentify 0x74 16
	BYTE GW_indentify_Valid:1;
	BYTE MessageType_GW_IVI:3; // (1, 0)  [0,7] 0|3
	BYTE EncryptionResult_GW_IVI:3; // (1, 0)  [0,7] 3|3
	DWORD RandomSeed_GW_IVI:32; // (1, 0)  [0,0] 8|32
	BYTE MessageType_GW_ADC:3; // (1, 0)  [0,7] 40|3
	BYTE EncryptionResult_GW_ADC:3; // (1, 0)  [0,7] 43|3
	DWORD RandomSeed_GW_ADC:32; // (1, 0)  [0,0] 48|32
      
	// HCU_EV_1 0x87 32
	BYTE HCU_EV_1_Valid:1;
	BYTE Checksum_HCU_EV_1:8; // (1, 0)  [0,255] 0|8
	BYTE LiveCounter_HCU_EV_1:4; // (1, 0)  [0,15] 8|4
	WORD HCU_SpeedRequestToMCU1:16; // (1, -30000)  [-30000,30000] 16|16
	WORD HCU_TMTorqueRequestToMCU1:14; // (0.1, -800)  [-800,800] 32|14
	BYTE HCU_StatusTMTorqueRequestToMCU1:2; // (1, 0)  [0,3] 48|2
	BYTE HCU_MCU1Enable:1; // (1, 0)  [0,1] 50|1
	BYTE HCU_RapidDischargeCmdToMCU1:1; // (1, 0)  [0,1] 51|1
	BYTE HCU_AntiJerkDisableCmdToMCU1:1; // (1, 0)  [0,1] 52|1
	WORD HCU_MAMTorqueInSpeedModeToMCU1:14; // (0.1, -800)  [-800,800] 56|14
	WORD HCU_MAGTorqueInSpeedModeToMCU1:14; // (0.1, -800)  [-800,800] 72|14
	BYTE BatteryConfigFault:1; // (1, 0)  [0,1] 114|1
	WORD HCU_EngineTorqueRequestSlow:12; // (0.25, -350)  [-350,673.25] 136|12
	WORD HCU_EngineTorqueRequestFast:12; // (0.25, -350)  [-350,673.25] 148|12
	BYTE HCU_EngineTorqueRequestFastSt:1; // (1, 0)  [0,1] 214|1
	BYTE HCU_InjectRequest:1; // (1, 0)  [0,1] 215|1
      
	// HCU_EV_2 0x167 16
	BYTE HCU_EV_2_Valid:1;
	BYTE Checksum_HCU_EV_2:8; // (1, 0)  [0,255] 0|8
	BYTE LiveCounter_HCU_EV_2:4; // (1, 0)  [0,15] 8|4
	BYTE HCU_MCUCoolingTemperature:8; // (1, -40)  [-40,210] 24|8
	BYTE ChargingHeatSt:1; // (1, 0)  [0,1] 55|1
	BYTE HCU_MCUCoolingTemperature2:8; // (1, -40)  [-40,210] 72|8
      
	// HCU_PT_1 0x86 48
	BYTE HCU_PT_1_Valid:1;
	BYTE Checksum_HCU_PT_1:8; // (1, 0)  [0,255] 0|8
	BYTE LiveCounter_HCU_PT_1:4; // (1, 0)  [0,15] 8|4
	DWORD HCU_MCU1ActWheelTorque:18; // (0.1, -13000)  [-13000,13000] 16|18
	DWORD HCU_MCU1MAMWheelTorque:17; // (0.1, 0)  [0,13000] 34|17
	DWORD HCU_MCU1MAGWheelTorque:17; // (0.1, -13000)  [-13000,0] 51|17
	BYTE HCU_LeverReq:3; // (1, 0)  [0,7] 72|3
	BYTE HCU_toBCM_slope:8; // (1, 0)  [0,200] 80|8
	BYTE AccelerationPedalPosition:8; // (0.4, 0)  [0,100] 104|8
	BYTE CalcAccelerationPedalPosition:8; // (0.4, 0)  [0,100] 112|8
	BYTE AccelerationPedalOverride:1; // (1, 0)  [0,1] 120|1
	BYTE HCU_KickdownReq:1; // (1, 0)  [0,1] 121|1
	BYTE HCU_ParkRequest:2; // (1, 0)  [0,3] 124|2
	BYTE HCU_BrakePedalSt:2; // (1, 0)  [0,3] 126|2
	BYTE FanpwmFeedback:7; // (1, 0)  [0,100] 128|7
	BYTE ConditionACON:1; // (1, 0)  [0,1] 136|1
	BYTE RemoteConditionACOn:2; // (1, 0)  [0,3] 142|2
	BYTE HCU_BrakeLightCtrlCmd:1; // (1, 0)  [0,1] 144|1
	WORD IndicatedDriverTorq_FrontAxle:12; // (0.25, 0)  [0,1023.25] 148|12
	BYTE WorkingMode:3; // (1, 0)  [0,7] 160|3
	BYTE HCU_VehicleOperatingMode:4; // (1, 0)  [0,15] 168|4
	BYTE HCU_EVReady:2; // (1, 0)  [0,3] 172|2
	BYTE HCU_HVReady:2; // (1, 0)  [0,3] 174|2
	WORD HCU_MCU1TMSpeed:16; // (1, -30000)  [-30000,30000] 184|16
	WORD HCU_FrontWheelActTorque:14; // (1, -8000)  [-8000,8000] 200|14
	BYTE HCU_FrontWheelActTorqueSt:1; // (1, 0)  [0,1] 214|1
	WORD HCU_FrontWheelMaxDriveTorque:13; // (1, 0)  [0,8000] 216|13
	BYTE HCU_FrontWheelMaxDriveTorqueSt:1; // (1, 0)  [0,1] 229|1
	WORD HCU_FrontWheelMaxBrakeRegTorque:13; // (1, -8000)  [-8000,0] 232|13
	BYTE HCU_FrWheelMaxBrakeRegTorqueSt:1; // (1, 0)  [0,1] 245|1
	BYTE ActualGear:4; // (1, 0)  [0,15] 248|4
	BYTE TargetGear:4; // (1, 0)  [0,15] 256|4
	WORD HCU_FrontWheelBrakeRegTorque:12; // (1, -4000)  [-4000,0] 260|12
	BYTE HCU_FrontWheelBrakeRegTorqueSt:1; // (1, 0)  [0,1] 272|1
	BYTE Status_D_EWP_ActualSpeed:8; // (28, 0)  [0,7000] 280|8
	BYTE Status_E_EWP_ActualSpeed:8; // (28, 0)  [0,7000] 288|8
	BYTE BCMV1PosRes:8; // (1, 0)  [0,255] 296|8
	WORD HctvStsVlvPosn:10; // (0.1, 0)  [0,100] 304|10
	BYTE AGM1_ActualPosition:8; // (1, 0)  [0,100] 320|8
	BYTE AGM2_ActualPosition:8; // (1, 0)  [0,100] 328|8
      
	// HCU_PT_2 0x100 16
	BYTE HCU_PT_2_Valid:1;
	BYTE Checksum_HCU_PT_2:8; // (1, 0)  [0,255] 0|8
	BYTE LiveCounter_HCU_PT_2:4; // (1, 0)  [0,15] 8|4
	WORD HCU_DriverTorq_FrontWheel:16; // (1, -3000)  [-3000,13000] 16|16
	BYTE ACCTorqueResponseSt:1; // (1, 0)  [0,1] 32|1
	BYTE CruiseControlSt:2; // (1, 0)  [0,3] 34|2
	BYTE HCU_GradientAccelerationPedal:8; // (2, -253)  [-253,253] 40|8
	BYTE HCU_ShiftTipInfo:4; // (1, 0)  [0,15] 52|4
	BYTE LeverIntervention_ACM:1; // (1, 0)  [0,1] 61|1
	BYTE ACM_ResponseAPA:1; // (1, 0)  [0,1] 72|1
      
	// HCU_PT_3 0x150 32
	BYTE HCU_PT_3_Valid:1;
	BYTE Checksum_HCU_PT_3:8; // (1, 0)  [0,255] 0|8
	BYTE LiveCounter_HCU_PT_3:4; // (1, 0)  [0,15] 8|4
	BYTE CruiseSpeedSetting:8; // (1, 0)  [0,253] 16|8
	BYTE RemoteConditionACOn_Tips:3; // (1, 0)  [0,7] 24|3
	BYTE HCU_FactoryMode:1; // (1, 0)  [0,1] 27|1
	BYTE ChargerStatus:4; // (1, 0)  [0,15] 28|4
	BYTE ChargeConnectStatus:4; // (1, 0)  [0,15] 32|4
	WORD RemainingDriveDistance:12; // (1, 0)  [0,2000] 36|12
	BYTE HCU_Status:2; // (1, 0)  [0,3] 48|2
	BYTE InterlockSystemFault:1; // (1, 0)  [0,1] 50|1
	BYTE extremeEnergySavingSt:1; // (1, 0)  [0,1] 51|1
	BYTE HCU_BatteryPackCoolStatus:1; // (1, 0)  [0,1] 52|1
	BYTE HCU_PreheatOrCoolRequest:3; // (1, 0)  [0,7] 53|3
	BYTE RemainingDriveDistanceSetResult:1; // (1, 0)  [0,1] 56|1
	BYTE HCU_HybridMode:2; // (1, 0)  [0,3] 57|2
	BYTE HCU_EngineParkingChargeSt:2; // (1, 0)  [0,3] 60|2
	BYTE HCU_EngyRecovAvailableSt:1; // (1, 0)  [0,1] 62|1
	BYTE OutputPowerPercent:8; // (1, -90)  [-90,100] 64|8
	BYTE HCU_BatteryHeatingStatus:2; // (1, 0)  [0,3] 72|2
	BYTE BatteryPackCoolRequest:2; // (1, 0)  [0,3] 74|2
	WORD HCU_OutputPower:11; // (1, -600)  [-600,600] 77|11
	BYTE HCU_VehicleStartLimitStatus:1; // (1, 0)  [0,1] 98|1
	BYTE HCU_PowerSystemFaultWarning:4; // (1, 0)  [0,15] 100|4
	BYTE HCU_ChargeSystemError:1; // (1, 0)  [0,1] 104|1
	BYTE HCU_EVReadyOperateTip:2; // (1, 0)  [0,3] 106|2
	BYTE BatteryPackErrorStatus:1; // (1, 0)  [0,1] 110|1
	BYTE TMErrorStatus:1; // (1, 0)  [0,1] 111|1
	BYTE TMTemperatureWarning:1; // (1, 0)  [0,1] 112|1
	BYTE NoReachLimitContinueChargeSt:1; // (1, 0)  [0,1] 113|1
	BYTE BatterySOCWarning:2; // (1, 0)  [0,3] 124|2
	BYTE BatteryPackTemperatureWarning:1; // (1, 0)  [0,1] 126|1
	BYTE SmallBatChgReqFeedback:3; // (1, 0)  [0,7] 128|3
	BYTE DrivePowerLimitWarning:1; // (1, 0)  [0,1] 131|1
	BYTE IGOFFTimingChargingTip:1; // (1, 0)  [0,1] 132|1
	WORD InstantPower:13; // (0.1, -200)  [-200,400] 136|13
	WORD AveragePower:13; // (0.1, -200)  [-200,400] 149|13
	BYTE HCU_PTC1HeatRequest:1; // (1, 0)  [0,1] 162|1
	WORD AC_PTCPowerRequest:13; // (1, 0)  [0,7000] 163|13
	BYTE HU_EngyRecovGradeState:3; // (1, 0)  [0,7] 176|3
	BYTE HU_CreepingSwitchState:1; // (1, 0)  [0,1] 180|1
	BYTE VCU_TrailerModeState:1; // (1, 0)  [0,1] 181|1
	BYTE HCU_TargetBatterySOC:8; // (1, 0)  [0,100] 184|8
	BYTE EnergyFlowEngineToWheel:1; // (1, 0)  [0,1] 192|1
	BYTE EnergyFlowEngineToBattery:2; // (1, 0)  [0,3] 193|2
	BYTE EnergyFlowTm1ToBattery:2; // (1, 0)  [0,3] 195|2
	BYTE TMHeatSt:1; // (1, 0)  [0,1] 197|1
	BYTE RemainingEVDriveDistance:8; // (1, 0)  [0,253] 200|8
	BYTE ActualTMHeatPower:8; // (0.1, 0)  [0,25.5] 208|8
	BYTE DischargingLimit:7; // (1, 0)  [0,100] 216|7
	BYTE ChargingLimit:7; // (1, 0)  [0,100] 224|7
      
	// HU_1 0x17b 64
	BYTE HU_1_Valid:1;
	BYTE Checksum_HU_1:8; // (1, 0)  [0,255] 0|8
	BYTE LiveCounter_HU_1:4; // (1, 0)  [0,15] 8|4
	BYTE LockLightSignalSet:3; // (1, 0)  [0,7] 13|3
	BYTE FCWFunctionReq:2; // (1, 0)  [0,3] 16|2
	BYTE FCWSensitivitySet:2; // (1, 0)  [0,3] 18|2
	BYTE AEBFunctionReq:2; // (1, 0)  [0,3] 20|2
	BYTE RCTAFunctionReq:2; // (1, 0)  [0,3] 22|2
	BYTE LDWSensitivitySet:2; // (1, 0)  [0,3] 24|2
	BYTE LDW_LDPModeSet:2; // (1, 0)  [0,3] 26|2
	BYTE HDCFunctionReq:2; // (1, 0)  [0,3] 28|2
	BYTE ISAFunctionReq:2; // (1, 0)  [0,3] 30|2
	BYTE LCWFunctionReq:2; // (1, 0)  [0,3] 32|2
	BYTE DOWFunctionReq:2; // (1, 0)  [0,3] 34|2
	BYTE RCWFunctionReq:2; // (1, 0)  [0,3] 36|2
	BYTE PDCFunctionReq:2; // (1, 0)  [0,3] 38|2
	BYTE InsideLightEnableReq:2; // (1, 0)  [0,3] 40|2
	BYTE FragranceIndividualSet:2; // (1, 0)  [0,3] 44|2
	BYTE DOWSpeechSoundsFunctionReq:2; // (1, 0)  [0,3] 46|2
	BYTE EPBAutoLockFunctionReq:2; // (1, 0)  [0,3] 48|2
	BYTE ESCFunctionReq:2; // (1, 0)  [0,3] 50|2
	BYTE MirrorIntPivotOutFuncSet_L:2; // (1, 0)  [0,3] 54|2
	BYTE DoorswitchinsidelightSet:2; // (1, 0)  [0,3] 58|2
	BYTE RearMirrorFoldFunctionSet:2; // (1, 0)  [0,3] 60|2
	BYTE PLGFunctionReq:2; // (1, 0)  [0,3] 62|2
	BYTE NearCarUnlockFunSet:2; // (1, 0)  [0,3] 64|2
	BYTE LeaveCarLockFunSet:2; // (1, 0)  [0,3] 66|2
	BYTE WelcomelightSet:2; // (1, 0)  [0,3] 70|2
	BYTE LeaveCarItemRemindSet:2; // (1, 0)  [0,3] 72|2
	BYTE SteeringWheelHeatReq:2; // (1, 0)  [0,3] 74|2
	BYTE AutoDefogSet:2; // (1, 0)  [0,3] 76|2
	BYTE VehUnlkNVentilationSet:2; // (1, 0)  [0,3] 78|2
	BYTE VentilationFuncByRMKeySet:2; // (1, 0)  [0,3] 80|2
	BYTE ACSelfDryingSet:2; // (1, 0)  [0,3] 82|2
	BYTE AVSFunctionReq:2; // (1, 0)  [0,3] 84|2
	BYTE TiredRemindSet:2; // (1, 0)  [0,3] 88|2
	BYTE TiredSensitivitySet:2; // (1, 0)  [0,3] 90|2
	BYTE TirePressureReset:1; // (1, 0)  [0,1] 92|1
	BYTE LeftMirrorPivotOutPosConfirm:1; // (1, 0)  [0,1] 96|1
	BYTE LeavehomeFunctionSet:3; // (1, 0)  [0,7] 97|3
	BYTE RightMirrorPivotOutPosConfirm:1; // (1, 0)  [0,1] 100|1
	BYTE UnlockEntryModeSet:2; // (1, 0)  [0,3] 104|2
	BYTE RearBeltWarningFunctionSet:2; // (1, 0)  [0,3] 106|2
	BYTE ECOModeSwitch:1; // (1, 0)  [0,1] 108|1
	BYTE ControlVehicleKeyIDSet:3; // (1, 0)  [0,7] 109|3
	BYTE AutoUnlockModeSet:2; // (1, 0)  [0,3] 112|2
	BYTE HU_EngineParkingChargeReq:2; // (1, 0)  [0,3] 114|2
	BYTE CarLockWindowsCloseFunSet:2; // (1, 0)  [0,3] 116|2
	BYTE CenterLockSwitchReq:2; // (1, 0)  [0,3] 118|2
	BYTE ACAutoFunctionReq:1; // (1, 0)  [0,1] 120|1
	BYTE ACPowerReq:1; // (1, 0)  [0,1] 121|1
	BYTE TempAdjReq_Left:6; // (0.5, 15)  [15,35] 122|6
	BYTE TempAdjReq_Right:6; // (0.5, 15)  [15,35] 128|6
	BYTE ACCompressorFunctionReq:1; // (1, 0)  [0,1] 134|1
	BYTE ACDefFunctionReq:1; // (1, 0)  [0,1] 135|1
	BYTE BlowLevelFunctionSet:4; // (1, 0)  [0,15] 136|4
	BYTE ACSYNCFunctionReq:1; // (1, 0)  [0,1] 140|1
	BYTE FRSRECSwitchReq:1; // (1, 0)  [0,1] 141|1
	BYTE RearWshldHeatSwitchReq:1; // (1, 0)  [0,1] 142|1
	BYTE FrontWshldHeatSwitchReq:1; // (1, 0)  [0,1] 143|1
	BYTE ACIntPurFuncReq:2; // (1, 0)  [0,3] 144|2
	BYTE ExtremeColdReq:1; // (1, 0)  [0,1] 146|1
	BYTE ExtremeHotReq:1; // (1, 0)  [0,1] 147|1
	BYTE ACEcoModeReq:1; // (1, 0)  [0,1] 148|1
	BYTE BlowModeSwitchReq:3; // (1, 0)  [0,7] 149|3
	BYTE ClockSynSet:2; // (1, 0)  [0,3] 152|2
	BYTE ClockDisplayFormatSet:2; // (1, 0)  [0,3] 154|2
	BYTE ACFilterReplacementReset:1; // (1, 0)  [0,1] 156|1
	BYTE Li8LevelAdjCmd_HU:3; // (1, 0)  [0,7] 157|3
	BYTE SounderVolume:6; // (1, 0)  [0,62] 160|6
	BYTE PreviousICMode:1; // (1, 0)  [0,1] 166|1
	BYTE NextICMode:1; // (1, 0)  [0,1] 167|1
	BYTE TPMSResetRequest:1; // (1, 0)  [0,1] 168|1
	BYTE PowerSt_HU:1; // (1, 0)  [0,1] 169|1
	BYTE CDCModeSet:3; // (1, 0)  [0,7] 170|3
	BYTE LuggageAutoUnlockFunSet:2; // (1, 0)  [0,3] 173|2
	BYTE HU_HighpressureTankPortOpenReq:1; // (1, 0)  [0,1] 175|1
	BYTE ComfortParkFuncReq:2; // (1, 0)  [0,3] 176|2
	BYTE IntelligentAirOutletSet:2; // (1, 0)  [0,3] 182|2
	BYTE EasyInOutFunSet_DSCU:2; // (1, 0)  [0,3] 184|2
	BYTE AutoACModeFunSet:4; // (1, 0)  [0,15] 186|4
	BYTE SSMSlidePositionReq:7; // (1, 0)  [0,100] 190|7
	BYTE UnlockLightSignalSet:3; // (1, 0)  [0,7] 209|3
	BYTE SSMSlideCloseButton:1; // (1, 0)  [0,1] 213|1
	BYTE RetrieveUserConfigCmd1:1; // (1, 0)  [0,1] 214|1
	BYTE HourInfo_SubscribeStart1:5; // (1, 0)  [0,23] 216|5
	BYTE AtmLightModeSet:3; // (1, 0)  [0,7] 221|3
	BYTE MinuteInfo_SubscribeStart1:6; // (1, 0)  [0,59] 224|6
	BYTE HourInfo_SubscribeStop1:5; // (1, 0)  [0,23] 232|5
	BYTE SDWFunctionReq:2; // (1, 0)  [0,3] 237|2
	BYTE AtmLightFlashFrequencySet:1; // (1, 0)  [0,1] 239|1
	BYTE MinuteInfo_SubscribeStop1:6; // (1, 0)  [0,59] 240|6
	BYTE SACCFunSet:2; // (1, 0)  [0,3] 246|2
	BYTE APAFunctionReq:2; // (1, 0)  [0,3] 248|2
	BYTE PSCFunctionReq:2; // (1, 0)  [0,3] 250|2
	BYTE APAConfirm:2; // (1, 0)  [0,3] 252|2
	BYTE APASwitchSt:1; // (1, 0)  [0,1] 254|1
	BYTE PDCAutoActiveReq:1; // (1, 0)  [0,1] 255|1
	BYTE VehicleModuleInvisible:8; // (1, 0)  [0,100] 256|8
	BYTE HWAFunctionReq:2; // (1, 0)  [0,3] 264|2
	BYTE ELKreFunctionReq:2; // (1, 0)  [0,3] 266|2
	BYTE ASLFunctionReq:2; // (1, 0)  [0,3] 268|2
	BYTE TSRFunctionReq:2; // (1, 0)  [0,3] 270|2
	BYTE FCTAFunctionReq:2; // (1, 0)  [0,3] 272|2
	BYTE PDC_AVM_Button:1; // (1, 0)  [0,1] 274|1
	BYTE AtmLightFunctionReq_HU:1; // (1, 0)  [0,1] 275|1
	BYTE AtmLightAutoOffFuncSet:2; // (1, 0)  [0,3] 276|2
	BYTE AtmLightIndividualSet:2; // (1, 0)  [0,3] 278|2
	BYTE AtmLightBrightnessAdj_HU:8; // (1, 0)  [0,100] 280|8
	BYTE AtmLightColorSet_HU_R:8; // (1, 0)  [0,255] 288|8
	BYTE AtmLightColorSet_HU_G:8; // (1, 0)  [0,255] 296|8
	BYTE AtmLightColorSet_HU_B:8; // (1, 0)  [0,255] 304|8
	BYTE VehicleBackLightBrightness:8; // (1, 0)  [0,100] 312|8
	BYTE BrightnessAdj_SLEL:8; // (1, 0)  [0,100] 320|8
	BYTE LEDsCmd_SLEL:2; // (1, 0)  [0,3] 328|2
	BYTE FogLight_RearFunctionReq:2; // (1, 0)  [0,3] 332|2
	BYTE LCDBackLightBrightness:8; // (1, 0)  [0,100] 336|8
	BYTE IVI_OTAcontrol:1; // (1, 0)  [0,1] 344|1
	BYTE ExteriorLightSwitchReq:3; // (1, 0)  [0,7] 345|3
	BYTE ExteriorLightAutoReq:1; // (1, 0)  [0,1] 348|1
	BYTE ExteriorLightOffReq:1; // (1, 0)  [0,1] 349|1
	BYTE FrontCarStartAlertFunSet:2; // (1, 0)  [0,3] 350|2
	BYTE AtmLightFrontStripReq:2; // (1, 0)  [0,3] 352|2
	BYTE LogoLightReq:2; // (1, 0)  [0,3] 354|2
	BYTE EasyInOutFunSet_PSCU:2; // (1, 0)  [0,3] 356|2
	BYTE OMS_PassengerSeatOccupySt:2; // (1, 0)  [0,3] 358|2
	BYTE HU_TargetBatterySOCSet:8; // (1, 0)  [0,100] 360|8
	BYTE OMS_SeatOccupySt_RL:2; // (1, 0)  [0,3] 368|2
	BYTE OMS_SeatOccupySt_RM:2; // (1, 0)  [0,3] 370|2
	BYTE OMS_SeatOccupySt_RR:2; // (1, 0)  [0,3] 372|2
	BYTE HU_FindLightReq:2; // (1, 0)  [0,3] 374|2
	BYTE HU_StealthLightReq:2; // (1, 0)  [0,3] 376|2
	BYTE OMS_DriverSeatOccupySt:2; // (1, 0)  [0,3] 378|2
	BYTE WorkingSt_OMS:1; // (1, 0)  [0,1] 380|1
	WORD IVI_SoCTemp:11; // (0.1, -40)  [-40,120] 381|11
	WORD IVI_PMICTemp:11; // (0.1, -40)  [-40,120] 392|11
	WORD IVI_DDRTemp:11; // (0.1, -40)  [-40,110] 408|11
	WORD IVI_UFSTemp:11; // (0.1, -40)  [-40,110] 424|11
	BYTE OMS_ChildLeft:1; // (1, 0)  [0,1] 435|1
	BYTE ChargeAVASSet:2; // (1, 0)  [0,3] 436|2
	BYTE MirrorIntPivotOutFuncSet_R:2; // (1, 0)  [0,3] 438|2
	WORD IVI_InnerAmplifierTemp:11; // (0.1, -40)  [-40,150] 440|11
	BYTE OMS_ErrorStatus:1; // (1, 0)  [0,1] 451|1
	BYTE OMS_SeatBeltWarning_Driver:2; // (1, 0)  [0,3] 452|2
	BYTE OMS_SeatBeltWarning_Passenger:2; // (1, 0)  [0,3] 454|2
	BYTE OMS_SeatBeltWarning_RL:2; // (1, 0)  [0,3] 456|2
	BYTE OMS_SeatBeltWarning_RM:2; // (1, 0)  [0,3] 458|2
	BYTE OMS_SeatBeltWarning_RR:2; // (1, 0)  [0,3] 460|2
	BYTE OMS_ItemLeft:1; // (1, 0)  [0,1] 462|1
	BYTE OMS_PetLeft:1; // (1, 0)  [0,1] 463|1
	BYTE ChildSafeLockCmd_L_Door:2; // (1, 0)  [0,3] 464|2
	BYTE ChildSafeLockCmd_R_Door:2; // (1, 0)  [0,3] 466|2
	BYTE ChildSafeLockFunSet_L_Win:2; // (1, 0)  [0,3] 468|2
	BYTE ChildSafeLockFunSet_R_Win:2; // (1, 0)  [0,3] 470|2
	BYTE PLG_MemoryPositionSet:7; // (1, 0)  [60,100] 472|7
	BYTE HU_FLWinPosReq:7; // (1, 0)  [0,100] 480|7
	BYTE HU_FRWinPosReq:7; // (1, 0)  [0,100] 488|7
	BYTE HU_RLWinPosReq:7; // (1, 0)  [0,100] 496|7
	BYTE IncognitoMode:1; // (1, 0)  [0,1] 503|1
	BYTE HU_RRWinPosReq:7; // (1, 0)  [0,100] 504|7
      
	// HU_2 0x17c 64
	BYTE HU_2_Valid:1;
	BYTE Checksum_HU_2:8; // (1, 0)  [0,255] 0|8
	BYTE LiveCounter_HU_2:4; // (1, 0)  [0,15] 8|4
	BYTE WarningCmd_Tired:2; // (1, 0)  [0,3] 16|2
	BYTE WarningCmd_Smoking:1; // (1, 0)  [0,1] 19|1
	BYTE WarningCmd_Phone:1; // (1, 0)  [0,1] 20|1
	BYTE DSM_MovementCmd:3; // (1, 0)  [0,7] 21|3
	BYTE WorkingSt_DSM:1; // (1, 0)  [0,1] 24|1
	BYTE ErrorSt_DSM:1; // (1, 0)  [0,1] 25|1
	BYTE WarningCmd_Distraction:2; // (1, 0)  [0,3] 30|2
	BYTE ORM_HorizontalPositionDataSet:8; // (1, 0)  [0,100] 32|8
	BYTE ORM_VerticalPositionDataSet:8; // (1, 0)  [0,100] 40|8
	BYTE HU_HCUIndividualModeSet_Accel:3; // (1, 0)  [0,7] 80|3
	BYTE HU_HCUIndividualModeSet_SlipEnerRec:3; // (1, 0)  [0,7] 83|3
	BYTE RemainingDriveDistanceSet:2; // (1, 0)  [0,3] 86|2
	BYTE CruiseSpeedSettingC:8; // (1, 0)  [0,253] 88|8
	BYTE SpeedLimitSet:4; // (10, 0)  [0,100] 96|4
	BYTE HU_ChargingCmd:2; // (1, 0)  [0,3] 108|2
	BYTE NoReachLimitContinueChargeSet:1; // (1, 0)  [0,1] 110|1
	BYTE ChargingHeatSet:1; // (1, 0)  [0,1] 111|1
	BYTE ACChargingPortUnlockRequest_HU:1; // (1, 0)  [0,1] 112|1
	BYTE TempControlButtom:1; // (1, 0)  [0,1] 116|1
	BYTE HU_EngyRecovGradeCmd:3; // (1, 0)  [0,7] 117|3
	BYTE HU_EngyRecovFuncReq:2; // (1, 0)  [0,3] 120|2
	BYTE HU_AirbagReq_Passenger:2; // (1, 0)  [0,3] 122|2
	BYTE HU_CreepModeCmd:1; // (1, 0)  [0,1] 124|1
	BYTE HU_HybridModeSet:3; // (1, 0)  [0,7] 125|3
	BYTE NS_SwitchSet:2; // (1, 0)  [0,3] 128|2
	BYTE HU_NoiseSimulationFuncReq:2; // (1, 0)  [0,3] 130|2
	BYTE HU_AVHFunctionReq:2; // (1, 0)  [0,3] 132|2
	BYTE InstrumentLightSet:2; // (1, 0)  [0,3] 134|2
	BYTE InstrucmentModeSwitch:3; // (1, 0)  [0,7] 136|3
	BYTE NavChargestationSwitch:1; // (1, 0)  [0,1] 139|1
	BYTE NavCurrRoadType:4; // (1, 0)  [0,15] 140|4
	BYTE NavCountryCode:8; // (1, 0)  [0,253] 152|8
	BYTE NavSpeedLimit:8; // (1, 0)  [0,253] 160|8
	BYTE NavSpeedLimitStatus:2; // (1, 0)  [0,3] 168|2
	BYTE NavSpeedLimitUnits:2; // (1, 0)  [0,3] 170|2
	BYTE LanguageSet:4; // (1, 0)  [0,15] 172|4
	BYTE PLGHeightReq:7; // (1, 0)  [0,100] 176|7
	WORD ScreenPressPosition_X:11; // (1, 0)  [0,1920] 184|11
	BYTE PositionIndividualWriteSet:1; // (1, 0)  [0,1] 195|1
	BYTE ORMPositionWriteSet:3; // (1, 0)  [0,7] 196|3
	WORD ScreenPressPosition_Y:11; // (1, 0)  [0,1920] 200|11
	BYTE AVS_TouchEventType:2; // (1, 0)  [0,3] 211|2
	BYTE AVSSt:1; // (1, 0)  [0,1] 213|1
	BYTE AVSViewtype:2; // (1, 0)  [0,3] 214|2
	BYTE AVSViewMode:4; // (1, 0)  [0,15] 216|4
	BYTE LanguageTypeSt_AVS:4; // (1, 0)  [0,15] 220|4
	BYTE AVSErrorSt:1; // (1, 0)  [0,1] 224|1
	BYTE AVSCameraErrorSt_Front:1; // (1, 0)  [0,1] 225|1
	BYTE AVSCameraErrorSt_Rear:1; // (1, 0)  [0,1] 226|1
	BYTE AVSCameraErrorSt_Left:1; // (1, 0)  [0,1] 227|1
	BYTE AVSCameraErrorSt_Right:1; // (1, 0)  [0,1] 228|1
	BYTE DynamicPGSSt_AVS:1; // (1, 0)  [0,1] 229|1
	BYTE MODSt_AVS:1; // (1, 0)  [0,1] 230|1
	BYTE MODWarning_Front:1; // (1, 0)  [0,1] 231|1
	BYTE MODWarning_Rear:1; // (1, 0)  [0,1] 232|1
	BYTE AVSTurnLightFollowupFunctionSt:1; // (1, 0)  [0,1] 233|1
	BYTE SwitchScreenRequest_AVS:2; // (1, 0)  [0,3] 234|2
	BYTE AVSCameraBlockageSt_Front:1; // (1, 0)  [0,1] 236|1
	BYTE AVSCameraBlockageSt_Rear:1; // (1, 0)  [0,1] 237|1
	BYTE AVSCameraBlockageSt_Left:1; // (1, 0)  [0,1] 238|1
	BYTE AVSCameraBlockageSt_Right:1; // (1, 0)  [0,1] 239|1
	BYTE BlindSpotFilledFunctionInd:1; // (1, 0)  [0,1] 240|1
	BYTE FoundSlotBuzzerTip:1; // (1, 0)  [0,1] 241|1
	BYTE AVS_PDWarning_Front:1; // (1, 0)  [0,1] 242|1
	BYTE AVS_PDWarning_Rear:1; // (1, 0)  [0,1] 243|1
	BYTE AVS_AbnormalTip:3; // (1, 0)  [0,7] 244|3
	BYTE OverspeedAlarmValueSet:5; // (5, 30)  [30,175] 248|5
	BYTE OutsideRearMirrorPosReq:3; // (1, 0)  [0,7] 253|3
	BYTE IgnitionOffButton:1; // (1, 0)  [0,1] 256|1
	BYTE HU_FLseatHeatLevelSet:3; // (1, 0)  [0,7] 257|3
	BYTE OutsideRearMirrorSelect:1; // (1, 0)  [0,1] 260|1
	BYTE HU_FRseatHeatLevelSet:3; // (1, 0)  [0,7] 261|3
	BYTE ECALLconfirmReq:2; // (1, 0)  [0,3] 264|2
	BYTE HU_FLseatVentLevelSet:3; // (1, 0)  [0,7] 266|3
	BYTE HU_FRseatVentLevelSet:3; // (1, 0)  [0,7] 269|3
	BYTE BlueToothPhoneSt:1; // (1, 0)  [0,1] 272|1
	BYTE BlueToothPhoneACReduceSet:2; // (1, 0)  [0,3] 273|2
	BYTE AntiTheftTrigger:1; // (1, 0)  [0,1] 275|1
	BYTE OutsideRearMirrorHeatReq:2; // (1, 0)  [0,3] 276|2
	BYTE OutsideRearMirrorFoldReq:2; // (1, 0)  [0,3] 278|2
	BYTE RepairWiperFunctionReq:2; // (1, 0)  [0,3] 286|2
	BYTE DriveDistanceReset:1; // (1, 0)  [0,1] 288|1
	BYTE Assign_Ctrl:1; // (1, 0)  [0,1] 289|1
	BYTE DaytimeRunningLi8FuncReq:1; // (1, 0)  [0,1] 290|1
	BYTE CountIDSelect:3; // (1, 0)  [0,7] 293|3
	WORD NavDistancetoCharge:16; // (0.1, 0)  [0,6553.4] 296|16
	BYTE FRSeatSmartHeatSet:2; // (1, 0)  [0,3] 316|2
	BYTE FLSeatUserDefinePosMemorizeSet:1; // (1, 0)  [0,1] 318|1
	BYTE FRSeatUserDefinePosMemorizeSet:1; // (1, 0)  [0,1] 319|1
	BYTE HU_RLseatHeatLevelSet:3; // (1, 0)  [0,7] 320|3
	BYTE HU_RRseatHeatLevelSet:3; // (1, 0)  [0,7] 323|3
	BYTE LeaveCarPosTriggerConditionSet:2; // (1, 0)  [0,3] 326|2
	BYTE HU_RLseatVentLevelSet:3; // (1, 0)  [0,7] 328|3
	BYTE HU_RRseatVentLevelSet:3; // (1, 0)  [0,7] 331|3
	BYTE PSCUCountIDSelect:2; // (1, 0)  [0,3] 334|2
	BYTE ElectricSuctionDoorFunSet_FL:2; // (1, 0)  [0,3] 336|2
	BYTE ElectricSuctionDoorFunSet_RL:2; // (1, 0)  [0,3] 338|2
	BYTE ElectricSuctionDoorFunSet_FR:2; // (1, 0)  [0,3] 340|2
	BYTE ElectricSuctionDoorFunSet_RR:2; // (1, 0)  [0,3] 342|2
	BYTE CurPosDriverSeatLengthMotorSet:7; // (1, 0)  [0,110] 368|7
	BYTE DriverSeatLumbarUpReq:1; // (1, 0)  [0,1] 375|1
	BYTE CurPosDriverSeatHeightMotorSet:7; // (1, 0)  [0,110] 376|7
	BYTE DriverSeatLumbarDownReq:1; // (1, 0)  [0,1] 383|1
	BYTE CurPosDriverSeatReclineMotorSet:7; // (1, 0)  [0,110] 384|7
	BYTE DriverSeatLumbarForwardReq:1; // (1, 0)  [0,1] 391|1
	BYTE CurPosDriverSeatCushionMotorSet:7; // (1, 0)  [0,110] 392|7
	BYTE DriverSeatLumbarBackwardReq:1; // (1, 0)  [0,1] 399|1
	BYTE DriverSeatLengthMotorPosWrite:7; // (1, 0)  [0,100] 400|7
	BYTE DriverSeatHeigthMotorPosWrite:7; // (1, 0)  [0,100] 408|7
	BYTE CurPosPassengerSeatLengthMotorSet:7; // (1, 0)  [0,110] 416|7
	BYTE PassengerSeatLumbarUpReq:1; // (1, 0)  [0,1] 423|1
	BYTE CurPosPassengerSeatHeightMotorSet:7; // (1, 0)  [0,110] 424|7
	BYTE PassengerSeatLumbarDownReq:1; // (1, 0)  [0,1] 431|1
	BYTE CurPosPassengerSeatReclineMotorSet:7; // (1, 0)  [0,110] 432|7
	BYTE PassengerSeatLumbarForwardReq:1; // (1, 0)  [0,1] 439|1
	BYTE CurPosPassengerSeatLegUpDownMotorSet:7; // (1, 0)  [0,110] 456|7
	BYTE PassengerSeatLumbarBackwardReq:1; // (1, 0)  [0,1] 463|1
	BYTE DSCUPosUpdateReq:3; // (1, 0)  [0,7] 465|3
	BYTE DSCUMemorizePosSet:3; // (1, 0)  [0,7] 468|3
	BYTE PSCUMemorizePosSet:3; // (1, 0)  [0,7] 471|3
	BYTE DriverPosTriggerConditionSet:2; // (1, 0)  [0,3] 474|2
	BYTE DSCUPositionReq:3; // (1, 0)  [0,7] 476|3
	BYTE PSCUPositionReq:3; // (1, 0)  [0,7] 479|3
	BYTE HU_DischargeLimitSet:7; // (1, 0)  [0,100] 496|7
	BYTE HU_ChargeLimitSet:7; // (1, 0)  [0,100] 504|7
      
	// HU_3 0x17d 24
	BYTE HU_3_Valid:1;
	BYTE Checksum_HU_3:8; // (1, 0)  [0,255] 0|8
	BYTE LiveCounter_HU_3:4; // (1, 0)  [0,15] 8|4
	BYTE Driver_L_HorizontalPos_Req:8; // (1, 0)  [0,100] 16|8
	BYTE Driver_L_VerticalPos_Req:8; // (1, 0)  [0,100] 24|8
	BYTE Driver_R_HorizontalPos_Req:8; // (1, 0)  [0,100] 32|8
	BYTE Driver_R_VerticalPos_Req:8; // (1, 0)  [0,100] 40|8
	BYTE Passenger_L_HorizontalPos_Req:8; // (1, 0)  [0,100] 48|8
	BYTE Passenger_L_VerticalPos_Req:8; // (1, 0)  [0,100] 56|8
	BYTE Passenger_R_HorizontalPos_Req:8; // (1, 0)  [0,100] 64|8
	BYTE Passenger_R_VerticalPos_Req:8; // (1, 0)  [0,100] 72|8
	BYTE Driver_BlowMode_Req:3; // (1, 0)  [0,7] 80|3
	BYTE Passenger_BlowMode_Req:3; // (1, 0)  [0,7] 83|3
	BYTE Driver_L_OutletOpenCloseReq:2; // (1, 0)  [0,3] 100|2
	BYTE Driver_R_OutletOpenCloseReq:2; // (1, 0)  [0,3] 102|2
	BYTE Passenger_L_OutletOpenCloseReq:2; // (1, 0)  [0,3] 104|2
	BYTE Passenger_R_OutletOpenCloseReq:2; // (1, 0)  [0,3] 106|2
	DWORD IVI_TotalPowerConsumption:24; // (0.1, -600000)  [-600000,600000] 128|24
      
	// IBC_Diag_Req 0x7a4 64
	BYTE IBC_Diag_Req_Valid:1;
	BYTE IBC_Phy_Req_Data:8; // (1, 0)  [0,255] 504|8
      
	// IBC_Diag_Resp 0x7ac 64
	BYTE IBC_Diag_Resp_Valid:1;
	BYTE IBC_Phy_Resp_Data:8; // (1, 0)  [0,255] 504|8
      
	// IC_1 0x179 32
	BYTE IC_1_Valid:1;
	BYTE Checksum_IC_1:8; // (1, 0)  [0,255] 0|8
	BYTE LiveCounter_IC_1:4; // (1, 0)  [0,15] 8|4
	BYTE FuelValue:8; // (1, 0)  [0,253] 16|8
	BYTE FuelValue_unfiler:8; // (0.5, 0)  [0,126.5] 24|8
	BYTE FuelValue_ShortGrould_ErrorSt:1; // (1, 0)  [0,1] 32|1
	BYTE FuelValue_ShortPower_ErrorSt:1; // (1, 0)  [0,1] 33|1
	BYTE FuelValue_OverRange_ErrorSt:1; // (1, 0)  [0,1] 34|1
	BYTE FuelLevelWarning:1; // (1, 0)  [0,1] 35|1
	BYTE FuelLevel:4; // (1, 0)  [0,15] 36|4
	WORD LongTimeFuelConsumption:9; // (0.1, 0)  [0,49.9] 40|9
	BYTE TimingChargeRequest:3; // (1, 0)  [0,7] 49|3
	WORD ShortTimeFuelConsumption:9; // (0.1, 0)  [0,49.9] 56|9
	BYTE OverspeedAlarmValueSt:5; // (5, 30)  [30,175] 65|5
	BYTE System_ErrorSt:1; // (1, 0)  [0,1] 71|1
	BYTE ClockDisplayFormatSt:1; // (1, 0)  [0,1] 72|1
	BYTE ClockSynSt:1; // (1, 0)  [0,1] 73|1
	BYTE Check_ACCmessage:1; // (1, 0)  [0,1] 74|1
	BYTE HandParkingBrakeSt:2; // (1, 0)  [0,3] 75|2
	BYTE Response_ASLdriver:2; // (1, 0)  [0,3] 77|2
	DWORD OdometerValue:25; // (0.1, 0)  [0,3.35544e+06] 79|25
	BYTE AverageSpeed:8; // (1, 0)  [0,254] 104|8
	WORD RemainOdometer:14; // (0.1, 0)  [0,1638.2] 120|14
	WORD MaintenanceOdometer:14; // (1, 0)  [0,16381] 136|14
	BYTE MaintainceIndication:1; // (1, 0)  [0,1] 152|1
	BYTE EngineCoolantOverTempWarning:1; // (1, 0)  [0,1] 153|1
	BYTE EngineOilPressure:1; // (1, 0)  [0,1] 154|1
	BYTE BrakeLiquidWarning:1; // (1, 0)  [0,1] 155|1
	BYTE LeaveCarItemRemindInd:1; // (1, 0)  [0,1] 156|1
	BYTE Preemptive_Ctrl:1; // (1, 0)  [0,1] 157|1
	BYTE RearBeltWarningFunctionSt:2; // (1, 0)  [0,3] 158|2
	DWORD OdometerValue_HEV:25; // (0.1, 0)  [0,3.35544e+06] 175|25
      
	// IC_2 0x17a 48
	BYTE IC_2_Valid:1;
	BYTE Checksum_IC_2:8; // (1, 0)  [0,255] 0|8
	BYTE LiveCounter_IC_2:4; // (1, 0)  [0,15] 8|4
	BYTE AverageSpeedA:8; // (1, 0)  [0,254] 16|8
	BYTE AverageSpeedB:8; // (1, 0)  [0,254] 24|8
	BYTE AverageSpeedC:8; // (1, 0)  [0,254] 32|8
	WORD ShortPowerConsumption:14; // (0.1, -600)  [-600,600] 40|14
	DWORD ShortOdometerA:17; // (0.1, 0)  [0,13107] 54|17
	DWORD ShortOdometerB:17; // (0.1, 0)  [0,13107] 72|17
	WORD IC_AveragePowerConsumptionD:11; // (0.1, -60)  [-60,60] 93|11
	WORD IC_AveragePowerConsumptionA:11; // (0.1, -60)  [-60,60] 104|11
	WORD IC_AveragePowerConsumptionB:11; // (0.1, -60)  [-60,60] 117|11
	WORD IC_AveragePowerConsumptionC:11; // (0.1, -60)  [-60,60] 128|11
	WORD DriveTimeA:16; // (1, 0)  [0,65534] 160|16
	WORD DriveTimeB:16; // (1, 0)  [0,65534] 176|16
	BYTE SubscribeTimingCharSetResult1:2; // (1, 0)  [0,3] 200|2
	BYTE SubscribeTimingCharSet1_IC:1; // (1, 0)  [0,1] 202|1
	BYTE HourInfo_SubscribeStart1_IC:5; // (1, 0)  [0,23] 203|5
	BYTE MinuteInfo_SubscribeStart1_IC:6; // (1, 0)  [0,59] 208|6
	BYTE HourInfo_SubscribeStop1_IC:5; // (1, 0)  [0,23] 216|5
	BYTE MinuteInfo_SubscribeStop1_IC:6; // (1, 0)  [0,59] 224|6
	BYTE LCDBackLightModeSt:2; // (1, 0)  [0,3] 230|2
	BYTE LCDBackLightBrightnessSt:8; // (1, 0)  [0,100] 232|8
	BYTE SoundSwitchReq_IC:4; // (1, 0)  [0,15] 240|4
	BYTE AverageSpeedD:8; // (1, 0)  [0,254] 248|8
	WORD DriveTimeD:16; // (1, 0)  [0,65534] 256|16
	DWORD ShortOdometerD:17; // (0.1, 0)  [0,13107] 272|17
	WORD DriveTimeC:16; // (1, 0)  [0,65534] 296|16
	DWORD ShortOdometerC:17; // (0.1, 0)  [0,13107] 312|17
	BYTE IC_AverageFuelConsumptionA:8; // (0.1, 0)  [0,20] 336|8
	BYTE IC_AverageFuelConsumptionB:8; // (0.1, 0)  [0,20] 344|8
	BYTE IC_AverageFuelConsumptionC:8; // (0.1, 0)  [0,20] 352|8
	BYTE IC_AverageFuelConsumptionD:8; // (0.1, 0)  [0,20] 360|8
      
	// IC_3 0x2a3 64
	BYTE IC_3_Valid:1;
	BYTE YearInfo:7; // (1, 2011)  [2011,2136] 16|7
	BYTE MonthInfo:4; // (1, 1)  [1,12] 23|4
	BYTE DayInfo:7; // (1, 1)  [1,31] 27|7
	BYTE HourInfo:5; // (1, 0)  [0,23] 34|5
	BYTE MinuteInfo:6; // (1, 0)  [0,59] 39|6
	BYTE SecondInfo:6; // (1, 0)  [0,59] 45|6
	DWORD IC_DrivePowerConsumptionA:17; // (1, -60000)  [-60000,60000] 55|17
	DWORD IC_DrivePowerConsumptionB:17; // (1, -60000)  [-60000,60000] 78|17
	DWORD IC_DrivePowerConsumptionC:17; // (1, -60000)  [-60000,60000] 95|17
	DWORD IC_ACPowerConsumptionA:17; // (1, -60000)  [-60000,60000] 112|17
	DWORD IC_ACPowerConsumptionB:17; // (1, -60000)  [-60000,60000] 135|17
	DWORD IC_ACPowerConsumptionC:17; // (1, -60000)  [-60000,60000] 152|17
	DWORD IC_DischargePowerConsumptionA:17; // (1, -60000)  [-60000,60000] 172|17
	DWORD IC_DischargePowerConsumptionB:17; // (1, -60000)  [-60000,60000] 192|17
	DWORD IC_DischargePowerConsumptionC:17; // (1, -60000)  [-60000,60000] 209|17
	DWORD IC_OtherPowerConsumptionA:17; // (1, -60000)  [-60000,60000] 228|17
	DWORD IC_OtherPowerConsumptionB:17; // (1, -60000)  [-60000,60000] 247|17
	DWORD IC_OtherPowerConsumptionC:17; // (1, -60000)  [-60000,60000] 264|17
      
	// IC_4 0x2a4 16
	BYTE IC_4_Valid:1;
	BYTE Checksum_IC_4:8; // (1, 0)  [0,255] 0|8
	BYTE LiveCounter_IC_4:4; // (1, 0)  [0,15] 8|4
	BYTE IndicationSpeedIC:8; // (1, 0)  [0,253] 16|8
      
	// IFC_Diag_Req 0x722 64
	BYTE IFC_Diag_Req_Valid:1;
	BYTE IFC_Phy_Req_Data:8; // (1, 0)  [0,255] 504|8
      
	// IFC_Diag_Resp 0x72a 64
	BYTE IFC_Diag_Resp_Valid:1;
	BYTE IFC_Phy_Resp_Data:8; // (1, 0)  [0,255] 504|8
      
	// IVI_Diag_Req 0x771 64
	BYTE IVI_Diag_Req_Valid:1;
	BYTE IVI_Phy_Req_Data:8; // (1, 0)  [0,255] 504|8
      
	// IVI_Diag_Resp 0x779 64
	BYTE IVI_Diag_Resp_Valid:1;
	BYTE IVI_Phy_Resp_Data:8; // (1, 0)  [0,255] 504|8
      
	// IVI_indentify 0x72 16
	BYTE IVI_indentify_Valid:1;
	BYTE MessageType_IVI_GW:3; // (1, 0)  [0,7] 0|3
	BYTE IdentifyReq_IVI_GW:1; // (1, 0)  [0,1] 3|1
	LLWORD Key_IVI_GW:64; // (1, 0)  [0,0] 8|64
      
	// LCDA_1 0x171 16
	BYTE LCDA_1_Valid:1;
	BYTE WorkingSt_LCDA:1; // (1, 0)  [0,1] 16|1
	BYTE ErrorSt_LCDA:1; // (1, 0)  [0,1] 17|1
	BYTE WarningCmd_LCDA_Left:2; // (1, 0)  [0,3] 18|2
	BYTE WarningCmd_LCDA_Right:2; // (1, 0)  [0,3] 20|2
	BYTE RCTA_st:1; // (1, 0)  [0,1] 22|1
	BYTE RCW_st:1; // (1, 0)  [0,1] 23|1
	BYTE WarningCmd_RCTA_left:1; // (1, 0)  [0,1] 24|1
	BYTE BuzzerCmd_RCTA_Left:1; // (1, 0)  [0,1] 25|1
	BYTE WarningCmd_RCTA_Right:1; // (1, 0)  [0,1] 26|1
	BYTE BuzzerCmd_RCTA_Right:1; // (1, 0)  [0,1] 27|1
	BYTE CollisionWarningCmd_Rear:1; // (1, 0)  [0,1] 28|1
	BYTE WarningLightBrightnessLevel:5; // (5, 0)  [0,100] 32|5
	BYTE WarningCmd_DOW_Left:2; // (1, 0)  [0,3] 40|2
	BYTE WarningCmd_DOW_Right:2; // (1, 0)  [0,3] 42|2
	BYTE DOW_St:1; // (1, 0)  [0,1] 44|1
	BYTE BuzzerCmd_DOW_FL:1; // (1, 0)  [0,1] 45|1
	BYTE BuzzerCmd_DOW_FR:1; // (1, 0)  [0,1] 46|1
	BYTE BuzzerCmd_DOW_RL:1; // (1, 0)  [0,1] 47|1
	BYTE BuzzerCmd_DOW_RR:1; // (1, 0)  [0,1] 48|1
	BYTE BuzzerSpeechSoundsCmd_DOW_FL:1; // (1, 0)  [0,1] 49|1
	BYTE BuzzerSpeechSoundsCmd_DOW_FR:1; // (1, 0)  [0,1] 50|1
	BYTE BuzzerSpeechSoundsCmd_DOW_RL:1; // (1, 0)  [0,1] 51|1
	BYTE BuzzerSpeechSoundsCmd_DOW_RR:1; // (1, 0)  [0,1] 52|1
	BYTE DOWSpeechSounds_St:1; // (1, 0)  [0,1] 53|1
	BYTE LCDABliSts:1; // (1, 0)  [0,1] 54|1
	BYTE CalibrationSt_LCDA:2; // (1, 0)  [0,3] 56|2
	BYTE LCDASBliSts_LCDA:1; // (1, 0)  [0,1] 58|1
	BYTE CalibrationSt_LCDAS_LCDA:2; // (1, 0)  [0,3] 59|2
	BYTE LCW_BSD_St:1; // (1, 0)  [0,1] 61|1
	BYTE WarningCmd_RCTB_Left:1; // (1, 0)  [0,1] 63|1
	BYTE BuzzerCmd_RCTB_Left:1; // (1, 0)  [0,1] 64|1
	BYTE WarningCmd_RCTB_Right:1; // (1, 0)  [0,1] 66|1
	BYTE BuzzerCmd_RCTB_Right:1; // (1, 0)  [0,1] 67|1
      
	// LCDAM_Diag_Req 0x714 64
	BYTE LCDAM_Diag_Req_Valid:1;
	BYTE LCDAM_Phy_Req_Data:8; // (1, 0)  [0,255] 504|8
      
	// LCDAM_Diag_Resp 0x71c 64
	BYTE LCDAM_Diag_Resp_Valid:1;
	BYTE LCDAM_Phy_Resp_Data:8; // (1, 0)  [0,255] 504|8
      
	// LCDAS_Diag_Req 0x715 64
	BYTE LCDAS_Diag_Req_Valid:1;
	BYTE LCDAS_Phy_Req_Data:8; // (1, 0)  [0,255] 504|8
      
	// LCDAS_Diag_Resp 0x71d 64
	BYTE LCDAS_Diag_Resp_Valid:1;
	BYTE LCDAS_Phy_Resp_Data:8; // (1, 0)  [0,255] 504|8
      
	// MCU1_1 0x81 16
	BYTE MCU1_1_Valid:1;
	BYTE Checksum_MCU_1:8; // (1, 0)  [0,255] 0|8
	BYTE LiveCounter_MCU_1:4; // (1, 0)  [0,15] 8|4
	WORD MCU1_TMSpeed:16; // (1, -30000)  [-30000,30000] 16|16
	WORD MCU1_ActTMTorque:14; // (0.1, -800)  [-800,800] 32|14
	WORD MCU1_TMCapacitanceVoltage:10; // (1, 0)  [0,1000] 48|10
	BYTE MCU1_TMStatus:3; // (1, 0)  [0,7] 58|3
	BYTE MCU1_TMErrorStatus:3; // (1, 0)  [0,7] 61|3
	BYTE MCU1_RapidDischargeAllow:1; // (1, 0)  [0,1] 64|1
	BYTE MCU1_TMShutdownAllow:1; // (1, 0)  [0,1] 65|1
	BYTE MCU1_PWM_TM:2; // (1, 0)  [0,3] 66|2
	WORD MCU1_TM_MAMTorque:13; // (0.1, 0)  [0,800] 72|13
	WORD MCU1_TM_MAGTorque:13; // (0.1, -800)  [-800,0] 88|13
	WORD MCU1_RefTMTorque:14; // (0.1, -800)  [-800,800] 104|14
      
	// MCU1_2 0x168 16
	BYTE MCU1_2_Valid:1;
	BYTE MCU1_InverterTemperature:8; // (1, -40)  [-40,210] 8|8
	BYTE MCU1_TMTemperature:8; // (1, -40)  [-40,210] 16|8
      
	// MCU1_3 0x16c 64
	BYTE MCU1_3_Valid:1;
	BYTE MCU3_PhaseOvercurrentFault:1; // (1, 0)  [0,1] 39|1
      
	// MCU_Diag_Req 0x7e6 64
	BYTE MCU_Diag_Req_Valid:1;
	BYTE MCU_Phy_Req_Data:8; // (1, 0)  [0,255] 504|8
      
	// MCU_Diag_Resp 0x7ee 64
	BYTE MCU_Diag_Resp_Valid:1;
	BYTE MCU_Phy_Resp_Data:8; // (1, 0)  [0,255] 504|8
      
	// NM_ADC 0x598 8
	BYTE NM_ADC_Valid:1;
	BYTE ADC_SourceNodeIdentifier:8; // (1, 0)  [0,255] 0|8
	BYTE ADC_ControlBitVector:8; // (1, 0)  [0,255] 8|8
	BYTE ADC_WakeUpReason:3; // (1, 0)  [0,7] 16|3
	BYTE ADC_StayAwakeReason:3; // (1, 0)  [0,7] 24|3
      
	// NM_AMP 0x5b7 8
	BYTE NM_AMP_Valid:1;
	BYTE AMP_SourceNodeIdentifie:8; // (1, 0)  [0,255] 0|8
	BYTE AMP_ControlBitVector:8; // (1, 0)  [0,255] 8|8
	BYTE AMP_WakeUpReason:3; // (1, 0)  [0,7] 16|3
	BYTE AMP_StayAwakeReason:3; // (1, 0)  [0,7] 24|3
      
	// NM_BCM 0x5ab 8
	BYTE NM_BCM_Valid:1;
	BYTE BCM_SourceNodeIdentifie:8; // (1, 0)  [0,255] 0|8
	BYTE BCM_ControlBitVector:8; // (1, 0)  [0,255] 8|8
	BYTE BCM_WakeUpReason:3; // (1, 0)  [0,7] 16|3
	BYTE BCM_StayAwakeReason:3; // (1, 0)  [0,7] 24|3
      
	// NM_BLE 0x5b8 8
	BYTE NM_BLE_Valid:1;
	BYTE BLE_SourceNodeIdentifie:8; // (1, 0)  [0,255] 0|8
	BYTE BLE_ControlBitVector:8; // (1, 0)  [0,255] 8|8
	BYTE BLE_WakeUpReason:3; // (1, 0)  [0,7] 16|3
	BYTE BLE_StayAwakeReason:3; // (1, 0)  [0,7] 24|3
      
	// NM_BMS 0x586 8
	BYTE NM_BMS_Valid:1;
	BYTE BMS_SourceNodeIdentifier:8; // (1, 0)  [0,255] 0|8
	BYTE BMS_ControlBitVector:8; // (1, 0)  [0,255] 8|8
	BYTE BMS_WakeUpReason:3; // (1, 0)  [0,7] 16|3
	BYTE BMS_StayAwakeReason:3; // (1, 0)  [0,7] 24|3
      
	// NM_CR_RL 0x591 8
	BYTE NM_CR_RL_Valid:1;
	BYTE CR_RL_SourceNodeIdentifie:8; // (1, 0)  [0,255] 0|8
	BYTE CR_RL_ControlBitVector:8; // (1, 0)  [0,255] 8|8
	BYTE CR_RL_WakeUpReason:3; // (1, 0)  [0,7] 16|3
	BYTE CR_RL_StayAwakeReason:3; // (1, 0)  [0,7] 24|3
      
	// NM_CR_RR 0x592 8
	BYTE NM_CR_RR_Valid:1;
	BYTE CR_RR_SourceNodeIdentifie:8; // (1, 0)  [0,255] 0|8
	BYTE CR_RR_ControlBitVector:8; // (1, 0)  [0,255] 8|8
	BYTE CR_RR_WakeUpReason:3; // (1, 0)  [0,7] 16|3
	BYTE CR_RR_StayAwakeReason:3; // (1, 0)  [0,7] 24|3
      
	// NM_DCDC 0x585 8
	BYTE NM_DCDC_Valid:1;
	BYTE DCDC_SourceNodeIdentifier:8; // (1, 0)  [0,255] 0|8
	BYTE DCDC_ControlBitVector:8; // (1, 0)  [0,255] 8|8
	BYTE DCDC_WakeUpReason:3; // (1, 0)  [0,7] 16|3
	BYTE DCDC_StayAwakeReason:3; // (1, 0)  [0,7] 24|3
      
	// NM_DSCU 0x5a7 8
	BYTE NM_DSCU_Valid:1;
	BYTE DSCU_SourceNodeIdentifie:8; // (1, 0)  [0,255] 0|8
	BYTE DSCU_ControlBitVector:8; // (1, 0)  [0,255] 8|8
	BYTE DSCU_WakeUpReason:3; // (1, 0)  [0,7] 16|3
	BYTE DSCU_StayAwakeReason:3; // (1, 0)  [0,7] 24|3
      
	// NM_EMS 0x582 8
	BYTE NM_EMS_Valid:1;
	BYTE EMS_SourceNodeIdentifier:8; // (1, 0)  [0,255] 0|8
	BYTE EMS_ControlBitVector:8; // (1, 0)  [0,255] 8|8
	BYTE EMS_WakeUpReason:3; // (1, 0)  [0,7] 16|3
	BYTE EMS_StayAwakeReason:3; // (1, 0)  [0,7] 24|3
      
	// NM_EPB 0x5c1 8
	BYTE NM_EPB_Valid:1;
	BYTE EPB_SourceNodeIdentifier:8; // (1, 0)  [0,255] 0|8
	BYTE EPB_ControlBitVector:8; // (1, 0)  [0,255] 8|8
	BYTE EPB_WakeUpReason:3; // (1, 0)  [0,7] 16|3
	BYTE EPB_StayAwakeReason:3; // (1, 0)  [0,7] 24|3
      
	// NM_GCU 0x5e9 8
	BYTE NM_GCU_Valid:1;
	BYTE GCU_SourceNodeIdentifier:8; // (1, 0)  [0,255] 0|8
	BYTE GCU_ControlBitVector:8; // (1, 0)  [0,255] 8|8
	BYTE GCU_WakeUpReason:3; // (1, 0)  [0,7] 16|3
	BYTE GCU_StayAwakeReason:3; // (1, 0)  [0,7] 24|3
      
	// NM_GW 0x580 8
	BYTE NM_GW_Valid:1;
	BYTE GW_SourceNodeIdentifier:8; // (1, 0)  [0,255] 0|8
	BYTE GW_ControlBitVector:8; // (1, 0)  [0,255] 8|8
	BYTE GW_WakeUpReason:3; // (1, 0)  [0,7] 16|3
	BYTE GW_StayAwakeReason:3; // (1, 0)  [0,7] 24|3
	BYTE IdentificationSt_IVI:1; // (1, 0)  [0,1] 33|1
	BYTE IdentificationSt_ADC:1; // (1, 0)  [0,1] 34|1
      
	// NM_IBC 0x588 8
	BYTE NM_IBC_Valid:1;
	BYTE IBC_SourceNodeIdentifier:8; // (1, 0)  [0,255] 0|8
	BYTE IBC_ControlBitVector:8; // (1, 0)  [0,255] 8|8
	BYTE IBC_WakeUpReason:3; // (1, 0)  [0,7] 16|3
	BYTE IBC_StayAwakeReason:3; // (1, 0)  [0,7] 24|3
      
	// NM_IVI 0x5af 8
	BYTE NM_IVI_Valid:1;
	BYTE IVI_SourceNodeIdentifie:8; // (1, 0)  [0,255] 0|8
	BYTE IVI_ControlBitVector:8; // (1, 0)  [0,255] 8|8
	BYTE IVI_WakeUpReason:3; // (1, 0)  [0,7] 16|3
	BYTE IVI_StayAwakeReason:3; // (1, 0)  [0,7] 24|3
      
	// NM_MCU1 0x583 8
	BYTE NM_MCU1_Valid:1;
	BYTE MCU1_SourceNodeIdentifier:8; // (1, 0)  [0,255] 0|8
	BYTE MCU1_ControlBitVector:8; // (1, 0)  [0,255] 8|8
	BYTE MCU1_WakeUpReason:3; // (1, 0)  [0,7] 16|3
	BYTE MCU1_StayAwakeReason:3; // (1, 0)  [0,7] 24|3
      
	// NM_PLG 0x5b4 8
	BYTE NM_PLG_Valid:1;
	BYTE PLG_SourceNodeIdentifie:8; // (1, 0)  [0,255] 0|8
	BYTE PLG_ControlBitVector:8; // (1, 0)  [0,255] 8|8
	BYTE PLG_WakeUpReason:3; // (1, 0)  [0,7] 16|3
	BYTE PLG_StayAwakeReason:3; // (1, 0)  [0,7] 24|3
      
	// NM_PSCU 0x5a8 8
	BYTE NM_PSCU_Valid:1;
	BYTE PSCU_SourceNodeIdentifie:8; // (1, 0)  [0,255] 0|8
	BYTE PSCU_ControlBitVector:8; // (1, 0)  [0,255] 8|8
	BYTE PSCU_WakeUpReason:3; // (1, 0)  [0,7] 16|3
	BYTE PSCU_StayAwakeReason:3; // (1, 0)  [0,7] 24|3
      
	// NM_SCS 0x596 8
	BYTE NM_SCS_Valid:1;
	BYTE SCS_SourceNodeIdentifier:8; // (1, 0)  [0,255] 0|8
	BYTE SCS_ControlBitVector:8; // (1, 0)  [0,255] 8|8
	BYTE SCS_WakeUpReason:3; // (1, 0)  [0,7] 16|3
	BYTE SCS_StayAwakeReason:3; // (1, 0)  [0,7] 24|3
      
	// NM_VCU 0x581 8
	BYTE NM_VCU_Valid:1;
	BYTE VCU_SourceNodeIdentifier:8; // (1, 0)  [0,255] 0|8
	BYTE VCU_ControlBitVector:8; // (1, 0)  [0,255] 8|8
	BYTE VCU_WakeUpReason:3; // (1, 0)  [0,7] 16|3
	BYTE VCU_StayAwakeReason:3; // (1, 0)  [0,7] 24|3
      
	// NM_WCM 0x593 8
	BYTE NM_WCM_Valid:1;
	BYTE WCM_SourceNodeIdentifie:8; // (1, 0)  [0,255] 0|8
	BYTE WCM_ControlBitVector:8; // (1, 0)  [0,255] 8|8
	BYTE WCM_WakeUpReason:3; // (1, 0)  [0,7] 16|3
	BYTE WCM_StayAwakeReason:3; // (1, 0)  [0,7] 24|3
      
	// PDC_1 0x174 32
	BYTE PDC_1_Valid:1;
	BYTE SysSt_PDC:1; // (1, 0)  [0,1] 16|1
	BYTE ErrorSt_PAS:1; // (1, 0)  [0,1] 17|1
	BYTE SysSt_PAS:3; // (1, 0)  [0,7] 18|3
	BYTE SysSt_PSL:1; // (1, 0)  [0,1] 21|1
	BYTE DisplayReq_PAS:1; // (1, 0)  [0,1] 22|1
	BYTE MinObjectRange:5; // (1, 0)  [0,31] 24|5
	BYTE ObjectRange_RR:3; // (1, 0)  [0,7] 32|3
	BYTE ObjectRange_RRM:3; // (1, 0)  [0,7] 36|3
	BYTE ObjectRange_RLM:3; // (1, 0)  [0,7] 40|3
	BYTE ObjectRange_RL:3; // (1, 0)  [0,7] 44|3
	BYTE ObjectRange_RLS:3; // (1, 0)  [0,7] 48|3
	BYTE ObjectRange_RRS:3; // (1, 0)  [0,7] 52|3
	BYTE ObjectRange_RLD:3; // (1, 0)  [0,7] 56|3
	BYTE ObjectRange_RRD:3; // (1, 0)  [0,7] 60|3
	BYTE ObjectRange_FR:3; // (1, 0)  [0,7] 64|3
	BYTE ObjectRange_FRM:3; // (1, 0)  [0,7] 68|3
	BYTE ObjectRange_FLM:3; // (1, 0)  [0,7] 72|3
	BYTE ObjectRange_FL:3; // (1, 0)  [0,7] 76|3
	BYTE ObjectRange_FLS:3; // (1, 0)  [0,7] 80|3
	BYTE ObjectRange_FRS:3; // (1, 0)  [0,7] 84|3
	BYTE ObjectRange_FLD:3; // (1, 0)  [0,7] 88|3
	BYTE ObjectRange_FRD:3; // (1, 0)  [0,7] 92|3
	BYTE Distance_RRC:8; // (1, 35)  [35,289] 96|8
	BYTE Distance_RLC:8; // (1, 35)  [35,289] 104|8
	BYTE Distance_RRM:8; // (1, 35)  [35,289] 112|8
	BYTE Distance_RLM:8; // (1, 35)  [35,289] 120|8
	BYTE Distance_RRS:8; // (1, 35)  [35,289] 128|8
	BYTE Distance_RLS:8; // (1, 35)  [35,289] 136|8
	BYTE Distance_FRC:8; // (1, 35)  [35,289] 144|8
	BYTE Distance_FLC:8; // (1, 35)  [35,289] 152|8
	BYTE Distance_FRS:8; // (1, 35)  [35,289] 160|8
	BYTE Distance_FLS:8; // (1, 35)  [35,289] 168|8
	BYTE Distance_FRM:8; // (1, 35)  [35,289] 176|8
	BYTE Distance_FLM:8; // (1, 35)  [35,289] 184|8
	BYTE ErrorSt_Radar_S1:1; // (1, 0)  [0,1] 192|1
	BYTE ErrorSt_Radar_S2:1; // (1, 0)  [0,1] 193|1
	BYTE ErrorSt_Radar_S3:1; // (1, 0)  [0,1] 194|1
	BYTE ErrorSt_Radar_S4:1; // (1, 0)  [0,1] 195|1
	BYTE ErrorSt_Radar_S5:1; // (1, 0)  [0,1] 196|1
	BYTE ErrorSt_Radar_S6:1; // (1, 0)  [0,1] 197|1
	BYTE ErrorSt_Radar_S7:1; // (1, 0)  [0,1] 198|1
	BYTE ErrorSt_Radar_S8:1; // (1, 0)  [0,1] 199|1
	BYTE ErrorSt_Radar_S9:1; // (1, 0)  [0,1] 200|1
	BYTE ErrorSt_Radar_S10:1; // (1, 0)  [0,1] 201|1
	BYTE ErrorSt_Radar_S11:1; // (1, 0)  [0,1] 202|1
	BYTE ErrorSt_Radar_S12:1; // (1, 0)  [0,1] 203|1
	BYTE LeftMinDistance:8; // (1, 35)  [35,289] 208|8
	BYTE RightMinDistance:8; // (1, 35)  [35,289] 216|8
	BYTE RearMinDistance:8; // (1, 35)  [35,289] 224|8
	BYTE FrontMinDistance:8; // (1, 35)  [35,289] 232|8
      
	// PDC_Diag_Req 0x725 64
	BYTE PDC_Diag_Req_Valid:1;
	BYTE PDC_Phy_Req_Data:8; // (1, 0)  [0,255] 504|8
      
	// PDC_Diag_Resp 0x72d 64
	BYTE PDC_Diag_Resp_Valid:1;
	BYTE PDC_Phy_Resp_Data:8; // (1, 0)  [0,255] 504|8
      
	// PDCU_1 0x186 16
	BYTE PDCU_1_Valid:1;
	BYTE CurrentPosition_FRWin:7; // (1, 0)  [0,100] 16|7
	BYTE DoorSt_Passenger:1; // (1, 0)  [0,1] 23|1
	BYTE DoorLockSt_FR:2; // (1, 0)  [0,3] 28|2
	BYTE DoorSt_RR:1; // (1, 0)  [0,1] 31|1
	BYTE CurrentPosition_RRWin:7; // (1, 0)  [0,100] 32|7
	BYTE DoorLockSt_RR:2; // (1, 0)  [0,3] 44|2
	BYTE DoorWindowWorkingSt_RR:3; // (1, 0)  [0,7] 52|3
	BYTE ElectricSuctionDoorFunInd_FR:1; // (1, 0)  [0,1] 56|1
	BYTE ElectricSuctionDoorFunInd_RR:1; // (1, 0)  [0,1] 57|1
	BYTE DoorWindowWorkingSt_FR:3; // (1, 0)  [0,7] 58|3
	BYTE ElectricSuctionDoorLockFaultSt_FR:1; // (1, 0)  [0,1] 61|1
	BYTE ElectricSuctionDoorLockFaultSt_RR:1; // (1, 0)  [0,1] 62|1
	BYTE DoorLockFaultSt_FR:1; // (1, 0)  [0,1] 63|1
	BYTE DoorLockFaultSt_RR:1; // (1, 0)  [0,1] 64|1
	BYTE WindowProtectedSt_FR:1; // (1, 0)  [0,1] 65|1
	BYTE WindowProtectedSt_RR:1; // (1, 0)  [0,1] 66|1
      
	// PLG_1 0x183 16
	BYTE PLG_1_Valid:1;
	BYTE LuggageDoorWorkingSt:3; // (1, 0)  [0,7] 16|3
	BYTE LuggageDoorLockCinchSt:2; // (1, 0)  [0,3] 19|2
	BYTE LuggageSwitch_inside:1; // (1, 0)  [0,1] 21|1
	BYTE LuggageDoorPreviousMovement:2; // (1, 0)  [0,3] 22|2
	BYTE PLG_AntiPlayProtectionSt:1; // (1, 0)  [0,1] 31|1
	BYTE PLG_HazardRemind:3; // (1, 0)  [0,7] 32|3
	BYTE LuggageDoorInitSt:1; // (1, 0)  [0,1] 35|1
	BYTE PLG_LatchForkboltSW:1; // (1, 0)  [0,1] 36|1
	BYTE PLG_LatchResetSW:1; // (1, 0)  [0,1] 37|1
	BYTE PLG_LatchDetentSW:1; // (1, 0)  [0,1] 38|1
	BYTE PLG_OpenValue:7; // (1, 0)  [0,100] 40|7
	BYTE PLG_MotorOverTempProtection:1; // (1, 0)  [0,1] 47|1
	BYTE PLG_MemoryPosition:7; // (1, 0)  [60,100] 48|7
      
	// PLG_Diag_Req 0x764 64
	BYTE PLG_Diag_Req_Valid:1;
	BYTE PLG_Phy_Req_Data:8; // (1, 0)  [0,255] 504|8
      
	// PLG_Diag_Resp 0x76c 64
	BYTE PLG_Diag_Resp_Valid:1;
	BYTE PLG_Phy_Resp_Data:8; // (1, 0)  [0,255] 504|8
      
	// PSCU_1 0x189 32
	BYTE PSCU_1_Valid:1;
	BYTE CurrentPosition_PassengerSeat_LengthMotor:7; // (1, 0)  [0,100] 16|7
	BYTE CurrentPosition_PassengerSeat_HeightMotor:7; // (1, 0)  [0,100] 24|7
	BYTE CurrentPosition_PassengerSeat_ReclineMotor:7; // (1, 0)  [0,100] 40|7
	BYTE OneClickComfortEnjoy_Hard_P:2; // (1, 0)  [0,3] 70|2
	BYTE EasyInOutFunInd_PSCU:1; // (1, 0)  [0,1] 111|1
	BYTE ErrorWarning_PSCU:1; // (1, 0)  [0,1] 119|1
	BYTE CurrentPosition_PassengerSeat_LegrestMotor:7; // (1, 0)  [0,100] 128|7
	BYTE PSCUMemorizePosInd:3; // (1, 0)  [0,7] 168|3
	BYTE PSCUPositionSt:3; // (1, 0)  [0,7] 171|3
	BYTE PSCUMovementSt:2; // (1, 0)  [0,3] 174|2
	BYTE PSCUEasyInOutPopWin:1; // (1, 0)  [0,1] 176|1
	BYTE PSCUPosSelectedSt:3; // (1, 0)  [0,7] 177|3
      
	// PSCU_Diag_Req 0x763 64
	BYTE PSCU_Diag_Req_Valid:1;
	BYTE PSCU_Phy_Req_Data:8; // (1, 0)  [0,255] 504|8
      
	// PSCU_Diag_Resp 0x76b 64
	BYTE PSCU_Diag_Resp_Valid:1;
	BYTE PSCU_Phy_Resp_Data:8; // (1, 0)  [0,255] 504|8
      
	// SCS_1 0x102 8
	BYTE SCS_1_Valid:1;
	BYTE FrontWiperTip:1; // (1, 0)  [0,1] 23|1
	BYTE HighBeamSwitch:2; // (1, 0)  [0,3] 24|2
	BYTE LaneChangeTurnLightSwitch:3; // (1, 0)  [0,7] 26|3
	BYTE WiperSwitch_Front:3; // (1, 0)  [0,7] 29|3
	BYTE WashSwitch_Front:1; // (1, 0)  [0,1] 32|1
	BYTE WiperSwitch_Rear:2; // (1, 0)  [0,3] 33|2
	BYTE VolumeupSwitch:1; // (1, 0)  [0,1] 35|1
	BYTE VolumedownSwitch:1; // (1, 0)  [0,1] 36|1
	BYTE PreviousSongSwitch:1; // (1, 0)  [0,1] 37|1
	BYTE NextSongSwitch:1; // (1, 0)  [0,1] 38|1
	BYTE MuteSwitch:1; // (1, 0)  [0,1] 40|1
	BYTE Custom_Key:1; // (1, 0)  [0,1] 41|1
      
	// SCS_Diag_Req 0x752 64
	BYTE SCS_Diag_Req_Valid:1;
	BYTE SCS_Phy_Req_Data:8; // (1, 0)  [0,255] 504|8
      
	// SCS_Diag_Resp 0x75a 64
	BYTE SCS_Diag_Resp_Valid:1;
	BYTE SCS_Phy_Resp_Data:8; // (1, 0)  [0,255] 504|8
      
	// TBOX_1 0x18d 32
	BYTE TBOX_1_Valid:1;
	BYTE Checksum_TBOX_1:8; // (1, 0)  [0,255] 0|8
	BYTE LiveCounter_TBOX_1:4; // (1, 0)  [0,15] 8|4
	BYTE OTAMode:1; // (1, 0)  [0,1] 16|1
	BYTE GPSModuleError:1; // (1, 0)  [0,1] 18|1
	BYTE LowBatteryLevelAlarm:1; // (1, 0)  [0,1] 19|1
	BYTE TBOX_ChargeRequest_Remote:2; // (1, 0)  [0,3] 20|2
	BYTE TBOX_Status:3; // (1, 0)  [0,7] 24|3
	BYTE TBOX_SOCLimitValue_Charging:7; // (1, 0)  [0,100] 32|7
	BYTE TBOX_SOCLimitValue_Discharging:7; // (1, 0)  [0,100] 40|7
	WORD BatteryVoltage:14; // (0.000976562, 3)  [3,18] 48|14
	BYTE TBOX_TimingChargeRequest:2; // (1, 0)  [0,3] 78|2
	BYTE TBOX_BatteryHeatReq_Remote:1; // (1, 0)  [0,1] 80|1
	BYTE TBOX_BatteryHeatTime_Remote:6; // (1, 0)  [0,61] 81|6
	BYTE Time_Hour:5; // (1, 0)  [0,23] 96|5
	BYTE Time_Minute:6; // (1, 0)  [0,59] 104|6
	BYTE Time_Second:6; // (1, 0)  [0,59] 112|6
	BYTE Time_Year:7; // (1, 2011)  [2011,2136] 120|7
	BYTE Time_Month:4; // (1, 1)  [1,12] 128|4
	BYTE Time_Day:7; // (1, 1)  [1,31] 136|7
	BYTE RC_PowermodeRequest:2; // (1, 0)  [0,3] 144|2
	BYTE RemoteIGONTimeRequest:8; // (1, 0)  [0,255] 152|8
	BYTE CurrentNetworkStength:8; // (1, 0)  [0,255] 160|8
	BYTE CurrentServiceMode:3; // (1, 0)  [0,7] 168|3
	BYTE TBOXSystemStatus:3; // (1, 0)  [0,7] 171|3
	BYTE TBOXCellularServiceStatus:1; // (1, 0)  [0,1] 174|1
	BYTE LocationAuthSwitchStatus:1; // (1, 0)  [0,1] 176|1
	BYTE DirveAuthSwitchStatus:1; // (1, 0)  [0,1] 177|1
	DWORD TBOX_MCU_Version:32; // (1, 0)  [0,0] 184|32
	DWORD TBOX_OS_Version:32; // (1, 0)  [0,0] 216|32
      
	// TPMS_1 0x18c 16
	BYTE TPMS_1_Valid:1;
	BYTE SysWarning_TPMS:1; // (1, 0)  [0,1] 16|1
	BYTE FLTPSensorLearnSt:1; // (1, 0)  [0,1] 17|1
	BYTE FRTPSensorLearnSt:1; // (1, 0)  [0,1] 18|1
	BYTE RLTPSensorLearnSt:1; // (1, 0)  [0,1] 19|1
	BYTE RRTPSensorLearnSt:1; // (1, 0)  [0,1] 20|1
	BYTE FLTPSensorInitSt:1; // (1, 0)  [0,1] 21|1
	BYTE FRTPSensorInitSt:1; // (1, 0)  [0,1] 22|1
	BYTE RLTPSensorInitSt:1; // (1, 0)  [0,1] 23|1
	BYTE RRTPSensorInitSt:1; // (1, 0)  [0,1] 24|1
	BYTE FLTPSensorLostSt:1; // (1, 0)  [0,1] 25|1
	BYTE FRTPSensorLostSt:1; // (1, 0)  [0,1] 26|1
	BYTE RLTPSensorLostSt:1; // (1, 0)  [0,1] 27|1
	BYTE RRTPSensorLostSt:1; // (1, 0)  [0,1] 28|1
	BYTE FLTPSensorBatterySt:1; // (1, 0)  [0,1] 29|1
	BYTE FRTPSensorBatterySt:1; // (1, 0)  [0,1] 30|1
	BYTE RLTPSensorBatterySt:1; // (1, 0)  [0,1] 31|1
	BYTE RRTPSensorBatterySt:1; // (1, 0)  [0,1] 32|1
	BYTE FLTPSensorLowPressure:1; // (1, 0)  [0,1] 33|1
	BYTE FRTPSensorLowPressure:1; // (1, 0)  [0,1] 34|1
	BYTE RLTPSensorLowPressure:1; // (1, 0)  [0,1] 35|1
	BYTE RRTPSensorLowPressure:1; // (1, 0)  [0,1] 36|1
	BYTE TyrePressureValue_FL:8; // (2.75, 0)  [0,695.75] 40|8
	BYTE TyrePressureValue_FR:8; // (2.75, 0)  [0,695.75] 48|8
	BYTE TyrePressureValue_RL:8; // (2.75, 0)  [0,695.75] 56|8
	BYTE TyrePressureValue_RR:8; // (2.75, 0)  [0,695.75] 64|8
	BYTE FLtyreTemperatureValue:8; // (1, -40)  [-40,125] 72|8
	BYTE FRtyreTemperatureValue:8; // (1, -40)  [-40,125] 80|8
	BYTE RLtyreTemperatureValue:8; // (1, -40)  [-40,125] 88|8
	BYTE RRtyreTemperatureValue:8; // (1, -40)  [-40,125] 96|8
      
	// VCU_Diag_Req 0x7e3 64
	BYTE VCU_Diag_Req_Valid:1;
	BYTE VCU_Phy_Req_Data:8; // (1, 0)  [0,255] 504|8
      
	// VCU_Diag_Resp 0x7eb 64
	BYTE VCU_Diag_Resp_Valid:1;
	BYTE VCU_Phy_Resp_Data:8; // (1, 0)  [0,255] 504|8
      
	// VHRmessage_BLE 0x7c 8
	BYTE VHRmessage_BLE_Valid:1;
	LLWORD Reserve_message:64; // (1, 0)  [0,0] 0|64
      
	// WCM_1 0x181 16
	BYTE WCM_1_Valid:1;
	BYTE ForgetPhoneTip_WCM:1; // (1, 0)  [0,1] 16|1
	BYTE ChargeStatus_WCM:3; // (1, 0)  [0,7] 17|3
	BYTE FailureStatus_WCM:4; // (1, 0)  [0,15] 20|4
	BYTE WorkStatus_WCM:3; // (1, 0)  [0,7] 24|3
	BYTE WCMOccupySt:1; // (1, 0)  [0,1] 28|1
      
	// WCM_Diag_Req 0x797 64
	BYTE WCM_Diag_Req_Valid:1;
	BYTE WCM_Phy_Req_Data:8; // (1, 0)  [0,255] 504|8
      
	// WCM_Diag_Resp 0x79f 64
	BYTE WCM_Diag_Resp_Valid:1;
	BYTE WCM_Phy_Resp_Data:8; // (1, 0)  [0,255] 504|8
      
	// XCP_3 0x2b9 16
	BYTE XCP_3_Valid:1;
	LLWORD XCP_Data3:64; // (1, 0)  [0,0] 0|64
      
	// XCP_4 0x2ba 16
	BYTE XCP_4_Valid:1;
	LLWORD XCP_Data4:64; // (1, 0)  [0,0] 0|64
      
	// YAW_1 0x101 8
	BYTE YAW_1_Valid:1;
	BYTE Checksum_YAW_1:8; // (1, 0)  [0,255] 0|8
	BYTE LiveCounter_YAW_1:4; // (1, 0)  [0,15] 8|4
	WORD Acceleration_X_ACU:12; // (0.001, -2)  [-2,2] 12|12
	WORD Acceleration_Y_ACU:12; // (0.001, -2)  [-2,2] 24|12
	BYTE SeatBeltSt_Driver:2; // (1, 0)  [0,3] 38|2
	WORD YawRate_ACU:16; // (0.01, -180)  [-180,180] 40|16
	BYTE LatSensorSt:2; // (1, 0)  [0,3] 56|2
	BYTE LgtSensorSt:2; // (1, 0)  [0,3] 58|2
	BYTE YRSCalibrateSt_ACU:1; // (1, 0)  [0,1] 60|1
	BYTE YRSSt_ACU:2; // (1, 0)  [0,3] 61|2
      
	//caninfo
	//LIN caninfo start
	// RLS_1 0x23 8
	BYTE RLS_1_Valid:1;
	BYTE LightSignalReady:1;  //4|1
	BYTE WiperSpeed:3;  //5|3
	BYTE Splash:1;  //8|1
	BYTE Light_On:1;  //11|1
	BYTE Light_On_Invers:1;  //12|1
	BYTE Twilight_On:1;  //14|1
	BYTE Twilight_On_Invers:1;  //15|1
	BYTE RS_Error:1;  //17|1
	BYTE LS_Error:1;  //18|1
	BYTE LIN_Error:1;  //19|1
	BYTE Calibrationstatus:2;  //20|2
	BYTE Brightness_IR_Left:8;  //24|8
	WORD Brightness_FW:10;  //32|10
	BYTE RainIntensity:4;  //44|4
	BYTE Brightness_IR_Right:8;  //48|8
	// SSM_1 0x26 8
	BYTE SSM_1_Valid:1;
	BYTE Status_SSM:2;  //0|2
	BYTE SystemSt_SSM:1;  //2|1
	BYTE CurrentPosition_SSM:7;  //16|7
	// RLS_2 0x29 8
	BYTE RLS_2_Valid:1;
	WORD Brightness_UP:10;  //0|10
	WORD Temperature:9;  //16|9
	BYTE Humid:8;  //32|8
	WORD DewPointTemperature:11;  //40|11
	//LIN caninfo end
	//LIN3 caninfo start
	// MasssageChair_D_1 0x15 8
	BYTE MasssageChair_D_1_Valid:1;
	BYTE MassageIntensityLevelSt_D:2;  //2|2
	BYTE MassageModeSt_D:3;  //4|3
	// MasssageChair_P_1 0x16 8
	BYTE MasssageChair_P_1_Valid:1;
	BYTE MassageIntensityLevelSt_P:2;  //2|2
	BYTE MassageModeSt_P:3;  //4|3
	// MassageChair_RL_1 0x28 8
	BYTE MassageChair_RL_1_Valid:1;
	BYTE MassageIntensityLevelSt_RL:2;  //2|2
	BYTE MassageModeSt_RL:3;  //4|3
	// MassageChair_RR_1 0x2d 8
	BYTE MassageChair_RR_1_Valid:1;
	BYTE MassageIntensityLevelSt_RR:2;  //2|2
	BYTE MassageModeSt_RR:3;  //4|3
	// LumbarSupport_D_1 0x34 8
	BYTE LumbarSupport_D_1_Valid:1;
	BYTE BackSoothingWorkMode_D:3;  //1|3
	BYTE LS_ComfOptionalButton_D:1;  //6|1
	// LumbarSupport_P_1 0x35 8
	BYTE LumbarSupport_P_1_Valid:1;
	BYTE BackSoothingWorkMode_P:3;  //1|3
	BYTE LS_ComfOptionalButton_P:1;  //6|1
	//LIN3 caninfo end
}CanInfo_s;

#pragma pack(pop)

/*TBOX 激活相关的信息*/
typedef struct TboxActiveInfo {
	char vincode[VIN_CODE_LEN + 1] 	={0};
	char iccid[ICCID_LEN + 1] 		={0};
    char imei[IMEI_LEN + 1] 		={0};
    char imsi[IMSI_LEN + 1] 		={0};
	char sn[TBOX_SN_LEN + 1] 		={0};
    char mcu_version[TBOX_MCU_VERSION_LEN + 1] 				={0};
    char hardware_version[TBOX_HARDWARE_VERSION_LEN + 1] 	={0};
	char SystemConfig[SYSTEM_CONFIG + 1] 			={0};
	char PackBarCode[PACKBAR_CODE + 1] 				={0};
	int  onlineMode 				= 0;
	int  otaModeState 				= 0;
	int  printCanID					= 0;
	int  logLevel					= 0;
	char phone_number[PHONE_NUMBER+1] = {0};
	bool highConfiguration 			= false;
	bool safeMode 					= false;
	bool OTAEnable					= false;
	//SOA
	int  ExtrMirrAutoHeatEnaSts= 0; // (0-1)
	int  BackSoothingModeSt_D= 0; //(0-3)
	int  BackSoothingModeSt_P= 0; //(0-3)
	int  MassageModeSt_D= 0; //(0-4)
	int  MassageModeSt_P= 0; //(0-4)
	int  MassageIntensityLevelSt_D= 0; //(0-2)
	int  MassageIntensityLevelSt_P= 0; //(0-2)	
	int  ExitLtgTiSet=0; //(0-3)

} TboxActiveInfo_s, TboxActiveInfoT;

typedef struct {
    // ==================== 主驾座椅（14位）====================
    uint32_t drvr_heat_onoff    : 1;    // 主驾加热开闭（1位）
    uint32_t drvr_heat_level    : 2;    // 主驾加热挡位（2位）
    uint32_t drvr_vent_onoff    : 1;    // 主驾通风开闭（1位）
    uint32_t drvr_vent_level    : 2;    // 主驾通风挡位（2位）
    uint32_t drvr_back_sooth_onoff : 1; // 主驾背部舒缓开闭（1位）
    uint32_t drvr_back_sooth_mode  : 2; // 主驾背部舒缓模式（2位）
    uint32_t drvr_massg_onoff   : 1;    // 主驾按摩开闭（1位）
    uint32_t drvr_massg_str     : 1;    // 主驾按摩强度（1位）
    uint32_t drvr_massg_mode    : 3;    // 主驾按摩模式（3位）

    // ==================== 副驾座椅（14位）====================
    uint32_t pass_heat_onoff    : 1;    // 副驾加热开闭（1位）
    uint32_t pass_heat_level    : 2;    // 副驾加热挡位（2位）
    uint32_t pass_vent_onoff    : 1;    // 副驾通风开闭（1位）
    uint32_t pass_vent_level    : 2;    // 副驾通风挡位（2位）
    uint32_t pass_back_sooth_onoff : 1; // 副驾背部舒缓开闭（1位）
    uint32_t pass_back_sooth_mode  : 2; // 副驾背部舒缓模式（2位）
    uint32_t pass_massg_onoff   : 1;    // 副驾按摩开闭（1位）
    uint32_t pass_massg_str     : 1;    // 副驾按摩强度（1位）
    uint32_t pass_massg_mode    : 3;    // 副驾按摩模式（3位）

    // ==================== 预留位（4位）====================
    uint32_t reserved           : 4;    // 预留扩展位（4位）
} SeatCmftFullEnumBits;

enum TboxConfigMem{
	ONLINE_MODE,
	OTA_MODE_STATE,
	E541_LOG_LEVEL,
	PRINT_CAN_ID,
};

enum TboxBoolConfigMem{
	HIGH_CONFIGURATION, SAFE_MODE,
	OTAEnable,
};

enum RETVAL
{
	RET_ERROR = 0,
	RET_OK,
	CANID_ERROR,
	STARTBIT_ERROR,
	ENDBIT_ERROR,
	STARTBIT_GREATER_ENDBIT,
	CANINFO_INVALID,
	SROTRAGEFLAG_ERROR,
};

enum CanIdNum : WORD {
	ACU_1 = 0x152,
	ACU_Diag_Req = 0x7f1,
	ACU_Diag_Resp = 0x7f9,
	ADC_1 = 0x216,
	ADC_2 = 0x29b,
	ADC_3 = 0x29c,
	ADC_4 = 0x29d,
	ADC_Diag_Req = 0x7a5,
	ADC_Diag_Resp = 0x7ad,
	ADC_indentify = 0x73,
	AMP_Diag_Req = 0x746,
	AMP_Diag_Resp = 0x74e,
	APA_1 = 0x122,
	APA_2 = 0x173,
	APC_1 = 0x90,
	APC_2 = 0x11f,
	APC_3 = 0x120,
	APC_4 = 0x176,
	APC_6 = 0x218,
	ATC_1 = 0x22a,
	ATC_2 = 0x22b,
	ATC_3 = 0x22d,
	ATC_4 = 0x22e,
	BCM_1 = 0x184,
	BCM_Diag_Req = 0x750,
	BCM_Diag_Resp = 0x758,
	BCM_test_IDS = 0x3c5,
	BLE_1 = 0x180,
	BLE_Diag_Req = 0x767,
	BLE_Diag_Resp = 0x76f,
	BMS_1 = 0x80,
	BMS_2 = 0x164,
	BMS_3 = 0x165,
	BMS_4 = 0x258,
	BMS_CellTemp = 0x25f,
	BMS_CellVoltage1 = 0x260,
	BMS_CellVoltage2 = 0x261,
	BMS_CellVoltage3 = 0x262,
	BMS_CellVoltage4 = 0x263,
	BMS_CellVoltage5 = 0x264,
	BMS_CellVoltage6 = 0x268,
	BMS_CellVoltage7 = 0x269,
	BMS_CellVoltage8 = 0x26a,
	BMS_Charging_1 = 0x257,
	BMS_Config = 0x25d,
	BMS_Diag = 0x267,
	BMS_Diag_Req = 0x7e5,
	BMS_Diag_Resp = 0x7ed,
	BMS_Finish = 0x266,
	CGW_1 = 0x18e,
	CGW_2 = 0x191,
	CGW_3 = 0x192,
	CGW_4 = 0x193,
	CGW_5 = 0x194,
	CGW_Diag_Req = 0x780,
	CGW_Diag_Resp = 0x788,
	Charger_1 = 0x166,
	compressor_1 = 0x16a,
	Compressor_Diag_Req = 0x741,
	Compressor_Diag_Resp = 0x749,
	CSC_1 = 0x104,
	DCDC_1 = 0x82,
	DCDC_Diag_Req = 0x7c1,
	DCDC_Diag_Resp = 0x7c9,
	DDCU_1 = 0x187,
	Diag_Fun_Req = 0x7df,
	DMS_1 = 0x17e,
	DP_1 = 0x129,
	DSCU_1 = 0x188,
	DSCU_Diag_Req = 0x760,
	DSCU_Diag_Resp = 0x768,
	EEM_2 = 0x9a,
	EGSM_1 = 0x103,
	EMS_1 = 0x84,
	EMS_2 = 0x16b,
	EMS_Diag_Req = 0x7e0,
	EMS_Diag_Resp = 0x7e8,
	EPB_1 = 0x8d,
	EPS_1 = 0x8e,
	EPS_2 = 0x10c,
	EPS_Diag_Req = 0x7a2,
	EPS_Diag_Resp = 0x7aa,
	ESP_1 = 0x8c,
	ESP_2 = 0x10a,
	ESP_3 = 0x10b,
	ESP_Tyre = 0x201,
	FL_Diag_Req = 0x712,
	FL_Diag_Resp = 0x71a,
	FR_Diag_Req = 0x713,
	FR_Diag_Resp = 0x71b,
	Fradar_1 = 0x121,
	Fradar_Diag_Req = 0x711,
	Fradar_Diag_Resp = 0x719,
	GCU_Diag_Req = 0x7c7,
	GCU_Diag_Resp = 0x7cf,
	GPS_1 = 0x18f,
	GW_indentify = 0x74,
	HCU_EV_1 = 0x87,
	HCU_EV_2 = 0x167,
	HCU_PT_1 = 0x86,
	HCU_PT_2 = 0x100,
	HCU_PT_3 = 0x150,
	HU_1 = 0x17b,
	HU_2 = 0x17c,
	HU_3 = 0x17d,
	IBC_Diag_Req = 0x7a4,
	IBC_Diag_Resp = 0x7ac,
	IC_1 = 0x179,
	IC_2 = 0x17a,
	IC_3 = 0x2a3,
	IC_4 = 0x2a4,
	IFC_Diag_Req = 0x722,
	IFC_Diag_Resp = 0x72a,
	IVI_Diag_Req = 0x771,
	IVI_Diag_Resp = 0x779,
	IVI_indentify = 0x72,
	LCDA_1 = 0x171,
	LCDAM_Diag_Req = 0x714,
	LCDAM_Diag_Resp = 0x71c,
	LCDAS_Diag_Req = 0x715,
	LCDAS_Diag_Resp = 0x71d,
	MCU1_1 = 0x81,
	MCU1_2 = 0x168,
	MCU1_3 = 0x16c,
	MCU_Diag_Req = 0x7e6,
	MCU_Diag_Resp = 0x7ee,
	NM_ADC = 0x598,
	NM_AMP = 0x5b7,
	NM_BCM = 0x5ab,
	NM_BLE = 0x5b8,
	NM_BMS = 0x586,
	NM_CR_RL = 0x591,
	NM_CR_RR = 0x592,
	NM_DCDC = 0x585,
	NM_DSCU = 0x5a7,
	NM_EMS = 0x582,
	NM_EPB = 0x5c1,
	NM_GCU = 0x5e9,
	NM_GW = 0x580,
	NM_IBC = 0x588,
	NM_IVI = 0x5af,
	NM_MCU1 = 0x583,
	NM_PLG = 0x5b4,
	NM_PSCU = 0x5a8,
	NM_SCS = 0x596,
	NM_VCU = 0x581,
	NM_WCM = 0x593,
	PDC_1 = 0x174,
	PDC_Diag_Req = 0x725,
	PDC_Diag_Resp = 0x72d,
	PDCU_1 = 0x186,
	PLG_1 = 0x183,
	PLG_Diag_Req = 0x764,
	PLG_Diag_Resp = 0x76c,
	PSCU_1 = 0x189,
	PSCU_Diag_Req = 0x763,
	PSCU_Diag_Resp = 0x76b,
	SCS_1 = 0x102,
	SCS_Diag_Req = 0x752,
	SCS_Diag_Resp = 0x75a,
	TBOX_1 = 0x18d,
	TPMS_1 = 0x18c,
	VCU_Diag_Req = 0x7e3,
	VCU_Diag_Resp = 0x7eb,
	VHRmessage_BLE = 0x7c,
	WCM_1 = 0x181,
	WCM_Diag_Req = 0x797,
	WCM_Diag_Resp = 0x79f,
	XCP_3 = 0x2b9,
	XCP_4 = 0x2ba,
	YAW_1 = 0x101,
	//CanIdNum
	//LIN CanIdNum start
	RLS_1 = 0x23,
	SSM_1 = 0x26,
	RLS_2 = 0x29,
	//LIN CanIdNum end
	//LIN3 CanIdNum start
	MasssageChair_D_1 = 0x15,
	MasssageChair_P_1 = 0x16,
	MassageChair_RL_1 = 0x28,
	MassageChair_RR_1 = 0x2d,
	LumbarSupport_D_1 = 0x34,
	LumbarSupport_P_1 = 0x35,
	//LIN3 CanIdNum end
};

enum CanTransmitter{
	ComfCAN = 1,
	EVandPTCAN,
	ChassisandADASCAN,
	InfoCAN,
	DiagCAN,
	CGW, //TX CAN
};

/*TBOX 激活相关的信息*/
typedef struct TboxOTAStorageCanInfo {
	sem_t 			semaphore;
	//OTA Write
	bool	 		storageFlag 		= false;
	CanIdNum 		storageCanId 		= ACU_1;
	//CANFlush Write
	RETVAL   		ret 				= CANINFO_INVALID; //can数据无效 -> 记录canID错误、 未刷写can数据
	BYTE 		can_data[MAX_CAN_SIZE] 	= {0}; //最大64位
} TboxOTAStorageCanInfo_s;

typedef struct TboxOTAStorageCanInfo_g {
	CanIdNum 		canid 				= ACU_1;
	CanTransmitter 	channel 			= ComfCAN;
	uint8_t			len					= 0;
	BYTE 			data[MAX_CAN_SIZE] 	= {0}; //最大64位
}TboxCGWCanBuff_s;

struct CGWCanBuff {
	//CGWCanBuff start
	sem_t 	semaphore;
	BYTE	bACU_1[8];
	BYTE	bADC_1[16];
	BYTE	bAPA_1[16];
	BYTE	bAPA_2[16];
	BYTE	bAPC_1[8];
	BYTE	bAPC_2[24];
	BYTE	bAPC_3[48];
	BYTE	bAPC_4[8];
	BYTE	bAPC_5[8];
	BYTE	bAPC_6[24];
	BYTE	bATC_3[48];
	BYTE	bBCM_1[64];
	BYTE	bBCM_test_IDS[16];
	BYTE	bBLE_1[32];
	BYTE	bBMS_1[32];
	BYTE	bBMS_2[16];
	BYTE	bBMS_3[64];
	BYTE	bBMS_4[32];
	BYTE	bBMS_CellTemp[64];
	BYTE	bBMS_CellVoltage1[64];
	BYTE	bBMS_CellVoltage2[64];
	BYTE	bBMS_CellVoltage3[64];
	BYTE	bBMS_CellVoltage4[64];
	BYTE	bBMS_CellVoltage5[64];
	BYTE	bBMS_CellVoltage6[64];
	BYTE	bBMS_CellVoltage7[64];
	BYTE	bBMS_CellVoltage8[64];
	BYTE	bBMS_Charging_1[32];
	BYTE	bBMS_Config[32];
	BYTE	bBMS_Diag[32];
	BYTE	bBMS_Finish[24];
	BYTE	bCDC_1[8];
	BYTE	bCGW_Diag_Resp[64];
	BYTE	bCharger_1[24];
	BYTE	bcompressor_1[16];
	BYTE	bCSC_1[8];
	BYTE	bDCDC_1[16];
	BYTE	bDDCU_1[16];
	BYTE	bDMS_1[16];
	BYTE	bDP_1[8];
	BYTE	bDSCU_1[32];
	BYTE	bEGSM_1[8];
	BYTE	bEMS_1[32];
	BYTE	bEMS_2[32];
	BYTE	bEPB_1[16];
	BYTE	bEPS_1[32];
	BYTE	bEPS_2[16];
	BYTE	bESP_1[32];
	BYTE	bESP_2[32];
	BYTE	bESP_3[8];
	BYTE	bFCTAL_1[16];
	BYTE	bFCTAR_1[16];
	BYTE	bFradar_1[8];
	BYTE	bHCU_EV_1[32];
	BYTE	bHCU_EV_2[16];
	BYTE	bHCU_PT_1[48];
	BYTE	bHCU_PT_2[16];
	BYTE	bHCU_PT_3[32];
	BYTE	bHU_1[64];
	BYTE	bHU_2[64];
	BYTE	bHU_3[24];
	BYTE	bHU_4[8];
	BYTE	bHU_Speech_1[64];
	BYTE	bIC_1[32];
	BYTE	bIC_2[48];
	BYTE	bIC_3[64];
	BYTE	bIC_4[16];
	BYTE	bIC_7[16];
	BYTE	bLCDA_1[16];
	BYTE	bMCU1_1[16];
	BYTE	bMCU1_2[16];
	BYTE	bNM_ADC[8];
	BYTE	bNM_AMP[8];
	BYTE	bNM_BCM[8];
	BYTE	bNM_BLE[8];
	BYTE	bNM_BMS[8];
	BYTE	bNM_CR_RL[8];
	BYTE	bNM_CR_RR[8];
	BYTE	bNM_DCDC[8];
	BYTE	bNM_DSCU[8];
	BYTE	bNM_EMS[8];
	BYTE	bNM_EPB[8];
	BYTE	bNM_GCU[8];
	BYTE	bNM_IBC[8];
	BYTE	bNM_IVI[8];
	BYTE	bNM_MCU1[8];
	BYTE	bNM_PLG[8];
	BYTE	bNM_PSCU[8];
	BYTE	bNM_SCS[8];
	BYTE	bNM_VCU[8];
	BYTE	bNM_WCM[8];
	BYTE	bPDC_1[32];
	BYTE	bPDCU_1[16];
	BYTE	bPDU_1[16];
	BYTE	bPLG_1[16];
	BYTE	bPSCU_1[32];
	BYTE	bSCS_1[8];
	BYTE	bSoftAndHardwareNumber_ACU[16];
	BYTE	bSoftAndHardwareNumber_ADC[16];
	BYTE	bSoftAndHardwareNumber_AMP[16];
	BYTE	bSoftAndHardwareNumber_BCM[16];
	BYTE	bSoftAndHardwareNumber_BLE[16];
	BYTE	bSoftAndHardwareNumber_BMS[16];
	BYTE	bSoftAndHardwareNumber_Compressor[16];
	BYTE	bSoftAndHardwareNumber_CR_FL[16];
	BYTE	bSoftAndHardwareNumber_CR_FR[16];
	BYTE	bSoftAndHardwareNumber_CR_RL[16];
	BYTE	bSoftAndHardwareNumber_CR_RR[16];
	BYTE	bSoftAndHardwareNumber_DCDC[16];
	BYTE	bSoftAndHardwareNumber_DSCU[16];
	BYTE	bSoftAndHardwareNumber_EMS[16];
	BYTE	bSoftAndHardwareNumber_EPB[16];
	BYTE	bSoftAndHardwareNumber_EPS[16];
	BYTE	bSoftAndHardwareNumber_FR[16];
	BYTE	bSoftAndHardwareNumber_GCU[16];
	BYTE	bSoftAndHardwareNumber_IBC[16];
	BYTE	bSoftAndHardwareNumber_IFC[16];
	BYTE	bSoftAndHardwareNumber_IVI[16];
	BYTE	bSoftAndHardwareNumber_MCU1[16];
	BYTE	bSoftAndHardwareNumber_PDC[16];
	BYTE	bSoftAndHardwareNumber_PLG[16];
	BYTE	bSoftAndHardwareNumber_PSCU[16];
	BYTE	bSoftAndHardwareNumber_SCS[16];
	BYTE	bSoftAndHardwareNumber_VCU[16];
	BYTE	bSoftAndHardwareNumber_WCM[16];
	BYTE	bTPMS_1[16];
	BYTE	bVHRmessage_BLE[8];
	BYTE	bWCM_1[16];
	BYTE	bYAW_1[8];
	}; //CGWCanBuff end

enum VehicleConditionCanIdNum : DWORD {
	Notifier_SubscribeEventSettingSts = 0x10401002,
	Notifier_PetMode = 0x106C1001,
	Notifier_SentryModSts = 0x101F1001,
	Notifier_WashCarMode = 0x10771001,
	Notifier_CampingMode = 0x10761001,
	Notification_XCALLTelcoStsAndCALLTYPE = 0x10027001,
	Notification_XCALLInfoPushAndActSrc = 0x10027003,
	Notification_RemLuggageUnCloseFb = 0x2036700B,
	Notification_SentryModAlarmSts = 0x101F7003,
	Notifier_ACFilerRpmNotifSt = 0x10621006,
	Notifier_CampingModeWarnSts = 0x10761002,
	Notifier_PetModeWarnSts = 0x106C1002,
	Notifier_RemLuggageDoorUnlockEnableSts = 0x20361001,
};

struct VehicleConditionSig{
	//0x10401002 Notifier_SubscribeEventSettingSts
	BYTE ChargeOnOffSts; //0|7 使能状态
	BYTE ChargeStartTime_Hr; //8|15 开始时间_小时
	BYTE ChargeStartTime_Min; //16|23 开始时间_分钟
	BYTE ChargeStopTime_Hr; //24|31 结束时间_小时
	BYTE ChargeStopTime_Min; //32|39 结束时间_分钟
	BYTE ChargeReptModSet; //40|47 重复模式设置
	BYTE ChargeMonReptSet; //48|55 周一重复设置
	BYTE ChargeTuesReptSet; //56|63 周二重复设置
	BYTE ChargeWedReptSet; //64|71 周三重复设置
	BYTE ChargeThurReptSet; //72|79 周四重复设置
	BYTE ChargeFriReptSet; //80|87 周五重复设置
	BYTE ChargeSatReptSet; //88|95 周六重复设置
	BYTE ChargeSunReptSet; //96|103 周天重复设置
	BYTE OTAOnOffSts; //104|111 使能状态
	BYTE OTAStartTime_Hr; //112|119 开始时间_小时
	BYTE OTAStartTime_Min; //120|127 开始时间_分钟
	BYTE OTAStopTime_Hr; //128|135 结束时间_小时
	BYTE OTAStopTime_Min; //136|143 结束时间_分钟
	BYTE OTARcptModSet; //144|151 重复模式设置
	BYTE OTAMonRcptSet; //152|159 周一重复设置
	BYTE OTATuesRcptSet; //160|167 周二重复设置
	BYTE OTAWedRcptSet; //168|175 周三重复设置
	BYTE OTATHurRcptSet; //176|183 周四重复设置
	BYTE OTAFriRcptSet; //184|191 周五重复设置
	BYTE OTASatRcptSet; //192|199 周六重复设置
	BYTE OTASunRcptSet; //200|207 周天重复设置
	//0x106C1001 Notifier_PetMode
	BYTE PetModeSts; //0|7 宠物模式状态
	//0x101F1001 Notifier_SentryModSts
	BYTE OnOffSts_1; //0|7 哨兵模式开关状态
	//0x10771001 Notifier_WashCarMode
	BYTE WashCarMode; //0|7 洗车模式状态
	//0x10761001 Notifier_CampingMode
	BYTE CampModeSts; //0|7 露营模式状态
	//0x10027001 Notification_XCALLTelcoStsAndCALLTYPE
	BYTE TelcoSts; //0|7 通话状态
	BYTE CALLType; //8|15 CALL类型
	//0x10027003 Notification_XCALLInfoPushAndActSrc
	BYTE CALLActSrc; //0|7 CALL触发源
	BYTE XCALLVehStsInfoPush; //8|15 CALL触发类型
	BYTE XCallDirection; //16|23 通话方向
	//0x2036700B Notification_RemLuggageUnCloseFb
	BYTE ActvSts_1; //0|7 尾门未关提醒
	//0x101F7003 Notification_SentryModAlarmSts
	BYTE SentryModeAlarmSts; //0|7 哨兵模式触发提醒
	//0x10621006 Notifier_ACFilerRpmNotifSt
	BYTE OnOffSts_2; //0|7 空调滤芯更换提醒
	//0x10761002 Notifier_CampingModeWarnSts
	BYTE ActvSts_2; //0|7 露营模式异常状态
	//0x106C1002 Notifier_PetModeWarnSts
	BYTE PetModWarnSts; //0|7 宠物模式报警状态
	//0x20361001 Notifier_RemLuggageDoorUnlockEnableSts
	BYTE EnaSts4; //0|7 尾门锁使能状态
};

enum EM_MsgM2A_BcmField {
    FIELD_M2A_UNKNOWN = 0,
    FIELD_M2A_CGW_RemoteStartFailureReason = 1,
    FIELD_M2A_CGW_ExitRemoteModeReason = 2,
    FIELD_M2A_RCF_IGOn = 3,
    FIELD_M2A_RCF_IGOff = 4,
    FIELD_M2A_RemoteIGOffFailReason = 5,
    FIELD_M2A_LightLevelAdj = 6,
    FIELD_M2A_ExteriorLightInd = 7,
    FIELD_M2A_LowBeamCmd = 8,
    FIELD_M2A_FogBeamCmd = 9,
    FIELD_M2A_FrontPositionLight = 10,
    FIELD_M2A_Carmod = 11,
    FIELD_M2A_RLSLINCommunicationErr = 12,
    FIELD_M2A_CFG_WiperType = 13,
    FIELD_M2A_FrntWiprWashEnaSts = 14,
    FIELD_M2A_FrntWiprEnaSts = 15,
    FIELD_M2A_CarLockWindowsCloseFunInd = 16,
    FIELD_M2A_RemPwrOnTiSetFb = 17,
    FIELD_M2A_CGW_AllWin_AutoCloseResultFb = 18,
};

typedef struct _Ipcf2_MsgM2A_Bcm {    
	uint8_t CGW_RemoteStartFailureReason; /* 远程启动失败原因到Tbox端 */
    uint8_t CGW_ExitRemoteModeReason; /* 远程启动退出原因到Tbox端 */
    uint8_t RCF_IGOn; /* 远程启动结果到Tbox端 */
    uint8_t RCF_IGOff; /* 远程下电结果到Tbox端 */
    uint8_t RemoteIGOffFailReason; /* 远程下电失败原因到Tbox端 */
    uint8_t LightLevelAdj; /* 近光灯高度状态 */
    uint8_t ExteriorLightInd; /* 灯光挡位状态 */
    uint8_t LowBeamCmd; /* 近光灯状态 */
    uint8_t FogBeamCmd; /* 后雾灯状态 */
    uint8_t FrontPositionLight; /* 位置灯状态 */
    uint8_t Carmod; /* 整车模式状态 */
    uint8_t RLSLINCommunicationErr; /* 判断RLS LIN是否存在通信丢失故障 */
    uint8_t CFG_WiperType; /* 雨刮配置--RLS:有自动雨刮 */
    uint8_t FrntWiprWashEnaSts; /* 前雨刮洗涤使能状态 */
    uint8_t FrntWiprEnaSts; /* 前雨刮使能状态 */
    uint8_t CarLockWindowsCloseFunInd; /* 锁车升窗通知 */
    uint8_t RemPwrOnTiSetFb; /* BCM反馈的远程上电时间设置结果  0:无效 1:成功 2:失败 */
    uint8_t CGW_AllWin_AutoCloseResultFb; /* 雨天自动关闭所有窗口的结果反馈 0:Inactive 1:Auto close success 2:Auto close failure 3:Reserved */
} Ipcf2_MsgM2A_Bcm;

class ConfMMapClass {
public:
    ConfMMapClass();
    ConfMMapClass(const ConfMMapClass& rhs) = delete ;
    ConfMMapClass &operator=(const ConfMMapClass& rhs) = delete ;
    ~ConfMMapClass();

    int getConfig(TboxActiveInfo_s &out, char* address, int len) const;
    int setConfig(TboxActiveInfo_s &out, char* address, int len);

	int getConfig(TboxConfigMem mem) const;
	int setConfig(TboxConfigMem mem, int val);

	bool getConfig(TboxBoolConfigMem mem) const;
	int setConfig(TboxBoolConfigMem mem, bool val);

	int getSOAConfig(string mem) const;
	int setSOAConfig(string mem, int val);

    int flushCan(int can_id, BYTE can_data[], uint8_t length, bool can_valid = false);

    CanInfo_s getCanInfo() const;

    int syncCanInfo();

    void printCaninfoByCanid(const CanInfo_s &canInfo ,int can_id);

	/**
	 * @brief 根据给定的 CAN ID、起始位和结束位，从配置映射中获取 CAN 数据值。
	 * 
	 * @param can_id CAN ID    目前最大值0xFFF
	 * @param startBit 起始位   最大值 0x200
	 * @param endBit 结束位		最大值 0x200
	 * @param ret 存储从配置映射中获取的 CAN 数据值的引用 uint64_t 类型
	 * @return RETVAL 返回一个枚举值，表示操作状态， 等于RET_OK则获取成功，其余都是错误，详见RETVAL
	 */
	RETVAL getCanValByStartBit(uint16_t can_id, uint16_t startBit, uint16_t endBit, uint64_t &ret);
	RETVAL getCanValByStartBit(uint32_t can_id, uint16_t startBit, uint16_t endBit, uint64_t &ret);
	
	std::string enumToString(RETVAL value);
#if 0
	void  setOTAStorageCanID(CanIdNum, bool);
	RETVAL  getOTAStorageCanInfo(TboxOTAStorageCanInfo_g &caninfo);
#endif
	//DBC_FILE_NAME start
	bool checkConfMMapStructSize(size_t caninfo,size_t activeInfo,size_t otaStorage, const char* filename = "FAW_E541_CGW_CGW_CANFDDBC_V5.4.dbc");
	//DBC_FILE_NAME end
	void setCanInfoBySigName(string sigName,LLWORD val);

	int flushVehCondSig(VehicleConditionSig can_data);
	VehicleConditionSig getVehicleConditionCanInfo() const;

	int setSeatCmftFullEnumBits(const std::string& fieldName, int value);
	int getSeatCmftFullEnumBits(const std::string& fieldName) const;

	bool flushBCMInfo(EM_MsgM2A_BcmField bcmField, uint8_t value);
	Ipcf2_MsgM2A_Bcm getBCMInfo() const;
	

	void registerConfmmapLogFunc(LogCallback printlog) {
        log_info = printlog;
    }
private:
	
    void init();
    //func
    int initMMap(void** addr, const std::string& path, const int size);  //初始化文件映射，管理非易变的属性
    int initShm(void** shmAddr, const void* fileAddr, const std::string& name, const int size, const string& initPath="");   //初始化共享内存，管理易变的属性
    void initTransMap();
	//void flushOTAStorageCanInfo(int can_id, BYTE can_data[]);

#if 0
	BYTE* 	getCGWCanBuffPos(CanIdNum);
	void 	flushCGWCanBuff(int can_id, BYTE can_data[]);
	RETVAL  getCGWCanBuffStruct(CanIdNum, TboxCGWCanBuff_s&);
#endif 

	void 	initSignalInitial();
	void 	writeSignalInitial();
	void    writeBCMInfoInitial();

	bool readValueFromFile(const std::string& filePath, int& value);
	//var
    TboxActiveInfo_s* pActiveInfo = nullptr;   // active info 起始地址
    CanInfo_s* pCanInfo = nullptr;     //can mmap 起始地址
    CanInfo_s* pCanShm = nullptr;  //can共享内存起始地址
    //ICanUtil* pCanParse = nullptr;  //can解析工具类
    IntelCanUtil* pCanParse = nullptr;  //can解析工具类
	TboxOTAStorageCanInfo_s* pOTAStorageCanInfo =nullptr; //OTA记录的can数据

	CGWCanBuff* pCGWCanBuff 	=	nullptr; //记录的所有can数据
	VehicleConditionSig* pVehCondSig	=	nullptr; //记录的车况信号数据

	std::map<RETVAL, std::string> enumStrings = {
			{RET_OK, "RET_OK"},
			{RET_ERROR, "RET_ERROR"},
			{CANID_ERROR, "CANID_ERROR"},
			{STARTBIT_ERROR, "STARTBIT_ERROR"},
			{ENDBIT_ERROR, "ENDBIT_ERROR"},
			{STARTBIT_GREATER_ENDBIT, "STARTBIT_GREATER_ENDBIT"},
			{CANINFO_INVALID, "CANINFO_INVALID"},
			{SROTRAGEFLAG_ERROR, "SROTRAGEFLAG_ERROR"}
	};

	//std::map<CanIdNum, CanTransmitter> mmCanTransmitter;
	//std::map<CanIdNum, uint8_t> 	   mmCanValidLen;
	//通道  有效长度  是否存储  数据是否有效
	std::map<CanIdNum, std::tuple<CanTransmitter,uint8_t,bool,bool>>   mmCanSignal;

	std::map<std::string, int*> soaConfigMap;

	SeatCmftFullEnumBits* pSeatCmftFull = nullptr;

	LogCallback log_info;

	Ipcf2_MsgM2A_Bcm* pBCMFieldShm = nullptr;
};
extern ConfMMapClass confMMapClass_g;

}





#endif //CONFMMAPCLASS_H
