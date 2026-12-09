/*
 * NGP/kermit/src/application/factTest/factTest.h
 *
 * Shared application header for Sony's SDK 4.00 PlayStation Vita factory
 * diagnostic application (NGP/kermit/src/application/factTest).
 */

#ifndef NGP_KERMIT_FACTTEST_H
#define NGP_KERMIT_FACTTEST_H

#include "libpd.h"
#include "shaders.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Hardware type bitmasks from pdLibCommonGetHwType() */
#define FACT_HW_PORTABLE_MASK   0x0000011Fu
#define FACT_HW_DOLCE_MASK      0x00030000u
#define FACT_HW_MICROUSB_MASK   0x00000018u

/* FactTestInfo::flags */
#define FACT_FLAG_HEADLESS      0x00000001u
#define FACT_FLAG_DEFAULT_VITA  0x00000002u
#define FACT_FLAG_DEFAULT_DOLCE 0x00000010u

/* Jig communication interface IDs */
#define FACT_IF_NONE            0
#define FACT_IF_UART            1
#define FACT_IF_USB             2
#define FACT_IF_ETHER           3
#define FACT_IF_AUTO            4

/* Authentic Sony factTest error codes (0x80EE84xx) */
#define FACT_ERR_INVALID_ARG                ((int)0x80EE8401)
#define FACT_ERR_CANCELED                   ((int)0x80EE8402)
#define FACT_ERR_MIC_STATE_MISMATCH         ((int)0x80EE8450)
#define FACT_ERR_HP_STATE_MISMATCH          ((int)0x80EE8451)
#define FACT_ERR_INVALID_CMD                ((int)0x80EE8470)
#define FACT_ERR_INVALID_IF                 ((int)0x80EE8471)
#define FACT_ERR_CMD_LIST_EMPTY             ((int)0x80EE8473)
#define FACT_ERR_CMD_LIST_NOMEM             ((int)0x80EE8474)
#define FACT_ERR_LED_BLINK_ALREADY_STARTED  ((int)0x80EE84A1)
#define FACT_ERR_LED_BLINK_ALREADY_STOPPED  ((int)0x80EE84A2)
#define FACT_ERR_DISPLAY_RETRY_OVER         ((int)0x80EE84A4)
#define FACT_ERR_PWR_TICK_ALREADY_STARTED   ((int)0x80EE84F1)
#define FACT_ERR_PWR_TICK_ALREADY_STOPPED   ((int)0x80EE84F2)
#define FACT_ERR_UART_OBS_ALREADY_STARTED   ((int)0x80EE84F3)
#define FACT_ERR_UART_OBS_ALREADY_STOPPED   ((int)0x80EE84F4)
#define FACT_ERR_KEY_STBY_ALREADY_STARTED   ((int)0x80EE84F5)
#define FACT_ERR_KEY_STBY_ALREADY_STOPPED   ((int)0x80EE84F6)
#define FACT_ERR_USB_DISP_ALREADY_STARTED   ((int)0x80EE84F7)
#define FACT_ERR_USB_DISP_ALREADY_STOPPED   ((int)0x80EE84F8)
#define FACT_ERR_THREAD_STATE               ((int)0x80010018)
#define SCE_KERNEL_ERROR_EVF_COND           ((int)0x80028023)

/* Authentic Sony thread priority & affinity constants */
#define FACT_THREAD_PRIO_LOW    0x10000100 /* 268435712 */
#define FACT_THREAD_PRIO_NORM   0x100000E1 /* 268435681 */
#define FACT_CPU_AFFINITY_ALL   0x00070000 /* 458752 */

/* Linked-list node for FactTestInfo command list (mirrors 12-byte node at 0x818F0A14/0x818F0A18) */
typedef struct FactCmdNode {
	struct FactCmdNode *next;
	SceUInt32           reserved;
	SceUInt8            cmdId;
	SceUInt8            pad[3];
} FactCmdNode;

typedef struct FactCmdList {
	FactCmdNode *head;
	FactCmdNode *tail;
} FactCmdList;

/* Global FactTest runtime configuration & state (mirrors 0x818F09E0, size 0x9C) */
typedef struct FactTestInfo {
	SceUInt8     cmdList[44];              /* +0x00: legacy/config command IDs */
	SceUInt8     current_interface;        /* +0x2C */
	SceUInt8     next_interface;           /* +0x2D */
	SceUInt16    reserved2e;               /* +0x2E */
	SceInt32     cmdIndex;                 /* +0x30 */
	FactCmdNode *cmdHead;                  /* +0x34 (0x818F0A14) */
	FactCmdNode *cmdTail;                  /* +0x38 (0x818F0A18) */
	SceUInt32    reserved3c;               /* +0x3C (0x818F0A1C) */
	SceInt32     cmdCount;                 /* +0x40 (0x818F0A20) */
	SceUInt32    flags;                    /* +0x44 (0x818F0A24) */
	SceUInt32    reserved48;               /* +0x48 */
	SceUInt32    reserved4c;               /* +0x4C */
	SceInt32     anadev_threshold;         /* +0x50: default 6144 */
	SceInt32     camera_display;           /* +0x54 */
	SceInt32     camera_autotest_pass;     /* +0x58 */
	SceInt32     tp_probe_range_left_front;/* +0x5C: default -1 */
	SceInt32     tp_probe_range_right_front;/* +0x60: default -1 */
	SceInt32     tp_probe_range_left_rear; /* +0x64: default -1 */
	SceInt32     tp_probe_range_right_rear;/* +0x68: default -1 */
	SceInt32     tp_probe_time;            /* +0x6C: default -1 */
	SceUInt32    wlan_scan_time_ms;        /* +0x70 */
	SceUInt32    wlan_scan_wait_ms;        /* +0x74 */
	SceUInt8     wlan_ave_num;             /* +0x78 */
	SceUInt8     wlan_timeout_sec;         /* +0x79 */
	SceInt16     wlan_rssi_max;            /* +0x7A */
	SceInt16     wlan_rssi_min;            /* +0x7C */
	SceUInt8     bt_retry_cnt;             /* +0x7E */
	SceUInt8     bt_timeout_sec;           /* +0x7F */
	SceUInt8     wlan_max_count;           /* +0x80 */
	SceUInt8     reserved81[3];            /* +0x81 */
	SceInt32     ifReopenFlag;             /* +0x84 (0x818F0A64) */
	SceUInt32    microUsbInfo;             /* +0x88 (0x818F0A68) */
	SceInt32     cmdMode;                  /* +0x8C (0x818F0A6C) */
	SceUInt32    audio_hpJack_cnt;         /* +0x90: default 19 */
	SceUInt32    audio_micDetect_cnt;      /* +0x94: default 2 */
	SceUInt32    audio_micDetect_wait_cnt; /* +0x98: default 1 */
	SceInt32     jigPacketIfType;          /* active Jig packet IF (0=USB,1=UART,2=Ether,3=WLAN) */
} FactTestInfo;

typedef int  (*FactPreFunc)(void);
typedef void (*FactJigFunc)(SceUInt32 modeArg, SceInt32 *outErr, SceUInt16 *outDetail);

typedef struct FactCommandEntry {
	SceUInt8    id;
	SceUInt8    mode;
	SceUInt16   pad;
	FactPreFunc preFunc;
	FactJigFunc jigFunc;
	SceUInt32   arg;
} FactCommandEntry;

/* Global state shared across factTest TUs */
extern FactTestInfo       g_factInfo;
extern SceUID             g_factCurrentIfMutex;
extern SceUID             g_factChangingIfMutex;
extern SceUID             g_factFbMemUid[2];
extern SceDisplayFrameBuf g_factFbParam[2];
extern volatile int       g_factJigStopFlag;

/* factTest.c */
const char *pdFactGetMediaRoot(void);
int pdFactStopPowerSaveTimerStart(void);
int pdFactStopPowerSaveTimerStop(void);
int pdFactCheckMultiCnStart(void);
int pdFactCheckMultiCnStop(void);
int pdFactDisplayMicroUsbStateStart(void);
int pdFactDisplayMicroUsbStateStop(void);
int pdFactGetCurrentInterface(void);
int pdFactSetCurrentInterface(SceUInt8 iface);
int pdFactCheckI2cBus(void);
int pdFactSetNextInterface(SceUInt8 iface);
int pdFactSetIfReopenFlag(void);

/* config.c */
int pdTestLoadConfig(void);
int pdTestGetConfigParamCount(void);
int pdTestCheckConfigParamWlanBt(void);

/* display.c */
int displayBringBackNormalDisp(void);
int displayClearScreen(SceUInt32 argb);

/* utilTest.c */
int pdTestSetCurrentFrameBuffer(void *fbBase);
void *pdTestGetCurrentFrameBuffer(void);
int pdTestFlipFrameBuf(void);
int pdTestClearMainFb(void);
int pdTestInitCommandList(void);
int pdTestLoadCommandList(void);
int pdTestGetCommandFromList(SceUInt8 *outCmdId);
int pdTestAdvanceCommandList(void);
int insertCommandList(FactCmdList *list, SceUInt8 cmdId);
int addCommandList(SceUInt8 cmdId);
int pdTestValidateCommandId(SceUInt32 cmdId);
int pdTestValidateInterfaceId(int iface);
int pdTestDisplayMessage(const char *title, const char *msg);
int pdTestDisplayStartTitle(const char *title);
int pdTestDisplayStartTitleWait(const char *title);
int pdTestDisplayStartTitleWithCtrl(const char *title, SceUInt8 ctrlMask);
int pdTestDisplayConfirmCancel(const char *title);
int pdTestDisplayResultWait(const char *title, int resultCode);
int pdTestDisplayResultWithCtrl(const char *title, int resultCode, SceUInt8 ctrlMask);
int pdTestDisplayErrorWait(void);
int pdTestDisplayMicroUsbState(SceUInt32 microUsbInfo);
int pdTestReopenPrompt(void);
int pdTestWaitKeyCtrlNum(SceUInt8 ctrlMask, int crossCount, int leftCount);
int pdTestWaitKeyCtrlNum2(SceUInt8 ctrlMask, int crossCount, int leftCount);
int pdTestWaitKeyCtrlDefault(SceUInt8 ctrlMask);
int pdTestWaitKeyRetry(void);
int pdTestWaitCircleOrCrossKey(SceUInt32 *outKey);
int pdTestWaitKeyRelease(void);
int pdTestCheckUart0Nvs(void);
int pdTestPingHost(void);
char *pdTestGetStatusTextBuf(void);
int pdTestStartSetFramebufThread(void);
int pdTestStopSetFramebufThread(void);
int pdTestSetSuspendTrigger(void);
int pdTestSetColdResetTrigger(void);
int pdTestPostCmdExecTrigger(void);
int pdTestKeyInputStandbyStart(void);
int pdTestKeyInputStandbyStop(void);
int pdTestSetAutoResetMode(int mode);

/* displayTest.c */
int pdTestDisplayBlack(void);
int pdTestDisplayBlackEx(int mode, int opt);
int pdTestDisplayWhiteEx(int mode, int opt);
int pdTestDisplayColorbarEx(int mode, int opt);
int pdTestDisplaySweep2(void);
int pdTestDisplaySweep2Ex(int mode, int opt);
int pdTestDisplayCheckerEx(int mode, int opt);
int pdTestDisplayBorderMute(void);
int pdTestDisplayGradationLeft(void);
int pdTestDisplayCameraCaptures(int unused, int opt);
int pdTestDisplayLoop(int hdmiMode);
int pdTestDisplayLoopMain(void);
int pdTestDisplayManualCycle(void);
int pdTestDisplayPattern(int patternId);
int pdTestDisplayColorCheck(void);
int pdTestLedBlinkStart(SceUID *outTid);
int pdTestLedBlinkStop(SceUID *tid);
int pdTestDisplayBlankCmd(SceUInt8 *prmBuf, SceUInt32 *prmLen);
int pdTestDisplayJigCmd(SceUInt16 cmd, const SceUInt8 *inBuf, SceSize inLen,
                        SceUInt8 *outBuf, SceSize *outLen);

/* audioTest.c */
int pdTestAudioSetHpDetectParam(const SceUInt32 *hpDetectParams);
int pdTestAudioInit(const SceUInt32 *hpDetectParams);
int pdTestAudioEnd(void);
int pdTestAudioSpeakerStart(SceInt16 mode);
int pdTestAudioSpeakerStop(void);
int pdTestAudioGetMicroUsbAutoCtrl(void);
int pdTestAudioHeadphoneCheck(void);
int pdTestAudioMicLoopback(int durationMs);
int pdTestAudioCmdStart(SceUInt8 *prmBuf, SceUInt32 *prmLen);
int pdTestAudioCmdSinOutStop(SceUInt8 *prmBuf, SceUInt32 *prmLen);
int pdTestAudioCmdSinOutLR(SceUInt8 *prmBuf, SceUInt32 *prmLen);
int pdTestAudioCmdSinOutL(SceUInt8 *prmBuf, SceUInt32 *prmLen);
int pdTestAudioCmdSinOutR(SceUInt8 *prmBuf, SceUInt32 *prmLen);
int pdTestAudioCmdOutSelectHp(SceUInt8 *prmBuf, SceUInt32 *prmLen);
int pdTestAudioCmdOutSelectExt(SceUInt8 *prmBuf, SceUInt32 *prmLen);
int pdTestAudioCmdOutSelectSpk(SceUInt8 *prmBuf, SceUInt32 *prmLen);
int pdTestAudioCmdOutSelectLine(SceUInt8 *prmBuf, SceUInt32 *prmLen);
int pdTestAudioCmdLoopbackStop(SceUInt8 *prmBuf, SceUInt32 *prmLen);
int pdTestAudioCmdLoopbackMic(SceUInt8 *prmBuf, SceUInt32 *prmLen);
int pdTestAudioCmdLoopbackLine(SceUInt8 *prmBuf, SceUInt32 *prmLen);
int pdTestAudioCmdLoopbackInt(SceUInt8 *prmBuf, SceUInt32 *prmLen);
int pdTestAudioCmdLoopbackExt(SceUInt8 *prmBuf, SceUInt32 *prmLen);
int pdTestAudioCmdCheckHp(SceUInt8 *prmBuf, SceUInt32 *prmLen);
int pdTestAudioCmdCheckMic(SceUInt8 *prmBuf, SceUInt32 *prmLen);
int pdTestAudioCmdStop(SceUInt8 *prmBuf, SceUInt32 *prmLen);
int pdTestAudioCmdSetMicroUsbAutoCtrl(SceUInt8 *prmBuf, SceUInt32 *prmLen);
int pdTestAudioCmdGetLoopbackDbgTime(SceUInt8 *prmBuf, SceUInt32 *prmLen);
int pdTestAudioJigCmd(SceUInt16 cmd, const SceUInt8 *inBuf, SceSize inLen,
                      SceUInt8 *outBuf, SceSize *outLen);

/* touchTest.c */
int pdTestTouchFrontGrid(void);
int pdTestTouchProbeTest(void);
int pdTestTouchSelfTest(int port);
int pdTestTouchPanelDraw(int port);
int pdTestTouchFwUpdate(int port, const char *path);
int pdTestTouchConfigUpdate(int port, const char *path);
int pdTestTouchCmdGetDeviceInfo(SceUInt8 *prmBuf, SceUInt32 *prmLen);
int pdTestTouchCmdConfigUpdate(SceUInt8 *prmBuf, SceUInt32 *prmLen);
int pdTestTouchCmdMultiStart(SceUInt8 *prmBuf, SceUInt32 *prmLen);
int pdTestTouchCmdMultiStop(SceUInt8 *prmBuf, SceUInt32 *prmLen);
int pdTestTouchCmdMultiStatus(SceUInt8 *prmBuf, SceUInt32 *prmLen);
int pdTestTouchCmdFirmUpdate(SceUInt8 *prmBuf, SceUInt32 *prmLen);
int pdTestTouchCmdUnsupported(SceUInt8 *prmBuf, SceUInt32 *prmLen);
int pdTestTouchCmdTestStop(SceUInt8 *prmBuf, SceUInt32 *prmLen);
int pdTestTouchCmdGetPanelInfo(SceUInt8 *prmBuf, SceUInt32 *prmLen);
int pdTestTouchCmdJigStart(SceUInt8 *prmBuf, SceUInt32 *prmLen);
int pdTestTouchCmdJigStop(SceUInt8 *prmBuf, SceUInt32 *prmLen);
int pdTestTouchCmdJigGetData(SceUInt8 *prmBuf, SceUInt32 *prmLen);
int pdTestTouchCmdExecSelfTest(SceUInt8 *prmBuf, SceUInt32 *prmLen);
int pdTestTouchCmdExecSelfTest2(SceUInt8 *prmBuf, SceUInt32 *prmLen, int modeFlag);
int pdTestTouchCmdSelfTest4Start(SceUInt8 *prmBuf, SceUInt32 *prmLen);
int pdTestTouchCmdSelfTest4State(SceUInt8 *prmBuf, SceUInt32 *prmLen);
int pdTestTouchCmdSelfTest4Result(SceUInt8 *prmBuf, SceUInt32 *prmLen);
int pdTestTouchCmdReadReg(SceUInt8 *prmBuf, SceUInt32 *prmLen);
int pdTestTouchCmdWriteReg(SceUInt8 *prmBuf, SceUInt32 *prmLen);
int pdTestTouchCmdResetPort(SceUInt8 *prmBuf, SceUInt32 *prmLen);
int pdTestTouchCmdGetSelfTest3(SceUInt8 *prmBuf, SceUInt32 *prmLen);
int pdTestTouchCmdRefDataStart11(SceUInt8 *prmBuf, SceUInt32 *prmLen);
int pdTestTouchCmdRefDataResult11(SceUInt8 *prmBuf, SceUInt32 *prmLen);
int pdTestTouchCmdRefDataState11(SceUInt8 *prmBuf, SceUInt32 *prmLen);
int pdTestTouchCmdRefDataStart10(SceUInt8 *prmBuf, SceUInt32 *prmLen);
int pdTestTouchCmdRefDataResult10(SceUInt8 *prmBuf, SceUInt32 *prmLen);
int pdTestTouchCmdRefDataState10(SceUInt8 *prmBuf, SceUInt32 *prmLen);
int pdTestTouchCmdIntPinCheck(SceUInt8 *prmBuf, SceUInt32 *prmLen);
int pdTestTouchMapErrorCode(int errCode);
int pdTestTouchJigCmd(SceUInt16 cmd, const SceUInt8 *inBuf, SceSize inLen,
                      SceUInt8 *outBuf, SceSize *outLen);

/* cameraTest.c */
int pdTestCameraInit(void);
int pdTestCameraTerm(void);
int cameraTestGetCaptureNum(int *outNum);
int cameraTestGetCaptureInfo(int index, void *dstFb, SceUInt32 pitch);
int pdTestCameraPreview(int dev);
int pdTestCameraImgAutoTest(int dev, int testType);
int pdTestCameraJigCmd(SceUInt16 cmd, const SceUInt8 *inBuf, SceSize inLen,
                       SceUInt8 *outBuf, SceSize *outLen);

/* btwlanTest.c */
int pdTestBtWlan(void);
int pdTestBtTargetDevice(void);
int pdTestWlanScan(int *outCount, int *outAvgRssi);
int pdTestBtInquiry(int *outCount);
int pdTestBtWlanCmdSetRssiRange(SceUInt8 *prmBuf, SceUInt32 *prmLen);
int pdTestBtWlanCmdSetTargetBdAddr(SceUInt8 *prmBuf, SceUInt32 *prmLen);
int pdTestBtWlanCmdGetTargetBdAddr(SceUInt8 *prmBuf, SceUInt32 *prmLen);
int pdTestBtWlanCmdWlanStart(SceUInt8 *prmBuf, SceUInt32 *prmLen);
int pdTestBtWlanCmdWlanStop(SceUInt8 *prmBuf, SceUInt32 *prmLen);
int pdTestBtWlanCmdWlanState(SceUInt8 *prmBuf, SceUInt32 *prmLen);
int pdTestBtWlanCmdBtStart(SceUInt8 *prmBuf, SceUInt32 *prmLen);
int pdTestBtWlanCmdBtStop(SceUInt8 *prmBuf, SceUInt32 *prmLen);
int pdTestBtWlanCmdBtState(SceUInt8 *prmBuf, SceUInt32 *prmLen);
int pdTestBtWlanCmdUnsupported(SceUInt8 *prmBuf, SceUInt32 *prmLen);
int pdTestBtWlanJigCmd(SceUInt16 cmd, const SceUInt8 *inBuf, SceSize inLen,
                       SceUInt8 *outBuf, SceSize *outLen);

/* usbTest.c */
int pdTestUsbDeviceCheck(void);
int pdTestUsbJigCmd(SceUInt16 cmd, const SceUInt8 *inBuf, SceSize inLen,
                    SceUInt8 *outBuf, SceSize *outLen);

/* gpuTest.c */
int pdTestGpuRun(int mode, int frames);
int pdTestGpuJigCmd(SceUInt16 cmd, const SceUInt8 *inBuf, SceSize inLen,
                    SceUInt8 *outBuf, SceSize *outLen);

/* hdmiTest.c */
int pdTestHdmiStartSpdif(void);
int pdTestHdmiRun(void);
int pdTestHdmiJigCmd(SceUInt16 cmd, const SceUInt8 *inBuf, SceSize inLen,
                     SceUInt8 *outBuf, SceSize *outLen);

/* jigTest.c */
int pdTestPacketOpen(SceUInt8 iface);
int pdTestPacketClose(void);
int pdTestDisplayInterfaceState(int state);
int pdTestJigPreSmt(void);
int pdTestJigPreFatp(void);
int pdTestJigPreIdWrite(void);
int pdTestJigPreAging(void);
int pdTestJigPreRf(void);
int pdTestJigPreCamera(void);
int pdTestJigPreTouchAudio(void);
int pdTestJigPreProcess(void);
int pdTestJigPreDolce1(void);
int pdTestJigPreDolce2(void);
int pdTestJigPreIntg(void);
int pdTestJigPreNoop(void);
void pdTestJigCmdLoop(SceUInt32 modeArg, SceInt32 *outErr, SceUInt16 *outDetail);

/* testCommand.c / idWriteCommand.c / processCommand.c / intgCmdTest.c */
int pdTestDispatchTestCmd(SceUInt16 cmd, const SceUInt8 *inBuf, SceSize inLen,
                          SceUInt8 *outBuf, SceSize *outLen);
int pdTestDispatchIdWriteCmd(SceUInt16 cmd, const SceUInt8 *inBuf, SceSize inLen,
                             SceUInt8 *outBuf, SceSize *outLen);
int pdTestDispatchProcessCmd(SceUInt16 cmd, const SceUInt8 *inBuf, SceSize inLen,
                             SceUInt8 *outBuf, SceSize *outLen);
int preCheckFactTest(void);
int pdTestDispatchIntgCmd(SceUInt16 cmd, const SceUInt8 *inBuf, SceSize inLen,
                          SceUInt8 *outBuf, SceSize *outLen);

/* manualTest.c */
int pdTestManualMenu(void);
int pdTestManualFactory(void);
int pdTestManualVisual(void);
int pdTestManualAging(void);
int pdTestManualDisplayCheck(void);

/* power.c */
int pdTestPowerInitArmCoreLoad(void);
int pdTestPowerStartArmCoreLoad(int coreMask, int level);
int pdTestPowerStopArmCoreLoad(void);
int pdTestPowerGetArmCoreLoadStatus(int *outActive);
int pdTestPowerGetArmCoreLoadCount(void);
int pdTestPowerCmdChangeGpuClockForce(SceUInt8 *prmBuf, SceUInt32 *prmLen);
int pdTestPowerCmdMeasureVipVnzLoad(SceUInt8 *prmBuf, SceUInt32 *prmLen);
int pdTestPowerCmdMeasureArmCoreLoad(SceUInt8 *prmBuf, SceUInt32 *prmLen);
int pdTestPowerCmdGetArmCoreLoadStatus(SceUInt8 *prmBuf, SceUInt32 *prmLen, int internalFlag);
int powerGetVideoStreamOnMemory(void);
int pdTestPowerPlayVideoStream(void);

/* motionCalib.c / anadevCalib.c / uniqCnTest.c / ctrlTest.c / receivingTest.c / barkleyHaltErrata.c */
int pdTestMotionCalibInit(void);
int pdTestMotionCalibCmdGetDeviceId(SceUInt8 *prmBuf, SceUInt32 *prmLen);
int pdTestMotionCalibCmdGetStatus(SceUInt8 *prmBuf, SceUInt32 *prmLen);
int pdTestMotionCalibCmdSetSeqStatus(SceUInt8 *prmBuf, SceUInt32 *prmLen);
int pdTestMotionCalibCmdStartMeasure(SceUInt8 *prmBuf, SceUInt32 *prmLen);
int pdTestMotionCalibCmdGetResult(SceUInt8 *prmBuf, SceUInt32 *prmLen);
int pdTestMotionCalibCmdReqFlashWrite(SceUInt8 *prmBuf, SceUInt32 *prmLen);
int pdTestMotionCalibCmdReadCalibData(SceUInt8 *prmBuf, SceUInt32 *prmLen);
int pdTestMotionCalibCmdGetRawSamples(SceUInt8 *prmBuf, SceUInt32 *prmLen);
int pdTestMotionCalibCmdEnd(SceUInt8 *prmBuf, SceUInt32 *prmLen);
int pdTestMotionCalibCmdUpdateFuncTest(SceUInt8 *prmBuf, SceUInt32 *prmLen);
int pdTestMotionCalibCmdReadInternalData(SceUInt8 *prmBuf, SceUInt32 *prmLen);
int pdTestMotionCalibRun(int axisMode);
int pdTestMotionCalibJigCmd(SceUInt16 cmd, const SceUInt8 *inBuf, SceSize inLen,
                            SceUInt8 *outBuf, SceSize *outLen);

int pdTestAnadevCalibCmdStart(SceUInt8 *prmBuf, SceUInt32 *prmLen);
int pdTestAnadevCalibCmdStop(SceUInt8 *prmBuf, SceUInt32 *prmLen);
int pdTestAnadevCalibCmdWriteApParam(SceUInt8 *prmBuf, SceUInt32 *prmLen);
int pdTestAnadevCalibCmdReadApParam(SceUInt8 *prmBuf, SceUInt32 *prmLen);
int pdTestAnadevCalibCmdGetApParam(SceUInt8 *prmBuf, SceUInt32 *prmLen);
int pdTestAnadevCalibCmdTestStop(SceUInt8 *prmBuf, SceUInt32 *prmLen);
int pdTestAnadevCalibRun(void);
int pdTestAnadevCalibJigCmd(SceUInt16 cmd, const SceUInt8 *inBuf, SceSize inLen,
                            SceUInt8 *outBuf, SceSize *outLen);

int pdTestUniqCnCmdInit(SceUInt8 *prmBuf, SceUInt32 *prmLen);
int pdTestUniqCnCmdEnd(SceUInt8 *prmBuf, SceUInt32 *prmLen);
int pdTestUniqCnCmdSend(SceUInt8 *prmBuf, SceUInt32 *prmLen);
int pdTestUniqCnRun(void);

int pdTestCtrlPadTest(void);
int pdTestCtrlAnadevTest(void);
int pdTestCtrlAnadevCalib(void);
int pdTestCtrlAnadevCalibInteractive(void);
int pdTestCtrlAnadevCalibCheck(void);
int pdTestCtrlCmdAnadevTestStart(SceUInt8 *prmBuf, SceUInt32 *prmLen);
int pdTestCtrlCmdAnadevTestStop(SceUInt8 *prmBuf, SceUInt32 *prmLen);
int pdTestCtrlCmdAnadevTestGetResult(SceUInt8 *prmBuf, SceUInt32 *prmLen);
int pdTestCtrlCmdAnadevTestReset(SceUInt8 *prmBuf, SceUInt32 *prmLen);
int pdTestCtrlCmdAnadevTestThreshold(SceUInt8 *prmBuf, SceUInt32 *prmLen);
int pdTestCtrlCmdPadTestStart(SceUInt8 *prmBuf, SceUInt32 *prmLen);
int pdTestCtrlCmdPadTestStop(SceUInt8 *prmBuf, SceUInt32 *prmLen);
int pdTestCtrlCmdPadTestGetState(SceUInt8 *prmBuf, SceUInt32 *prmLen);
int pdTestCtrlCmdPadTestReset(SceUInt8 *prmBuf, SceUInt32 *prmLen);
int pdTestCtrlCmdPadTestGetResult(SceUInt8 *prmBuf, SceUInt32 *prmLen);
int pdTestCtrlRun(void);
int pdTestReceivingRun(void);
int pdTestBarkleyErrataInit(void);
int pdTestBarkleyErrataStart(int evalTimeMs, int waitTimeMs);
int pdTestBarkleyErrataGetStatus(int *outLoopCnt, int *outErrCnt);
int pdTestBarkleyErrataCmdStart(SceUInt8 *prmBuf, SceUInt32 *prmLen);
int pdTestBarkleyErrataCmdGetStatus(SceUInt8 *prmBuf, SceUInt32 *prmLen);
int pdTestBarkleyErrataJigCmd(SceUInt16 cmd, const SceUInt8 *inBuf, SceSize inLen,
                              SceUInt8 *outBuf, SceSize *outLen);

/* power.c */
int pdTestPowerInitArmCoreLoad(void);
int pdTestPowerStopArmCoreLoad(void);
int pdTestPowerCmdArmCoreLoadCtrl(SceUInt8 *prmBuf, SceUInt32 *prmLen);
int pdTestPowerCmdArmCoreLoadStatusEx(SceUInt8 *prmBuf, SceUInt32 *prmLen, int detailed);
int pdTestPowerCmdArmCoreLoadStatus(SceUInt8 *prmBuf, SceUInt32 *prmLen);
int pdTestPowerCmdVipVideoCtrl(SceUInt8 *prmBuf, SceUInt32 *prmLen);
int pdTestPowerCmdVnzVipVideoCtrl(SceUInt8 *prmBuf, SceUInt32 *prmLen);
int pdTestPowerCmdSetConfigMode(SceUInt8 *prmBuf, SceUInt32 *prmLen);
int pdTestPowerGetArmCoreLoadLowCount(void);
int powerGetVideoStreamOnMemory(void);

/* test_gxm.c / objectTest.cpp / compassTest.cpp / intgCmdTest.c */
int pdGxmTestStop(void);
int pdTestGxmStart(void);
int pdTestGxmStop(void);
int pdTestGxmCmdStart(SceUInt8 *prmBuf, SceUInt32 *prmLen);
int pdTestGxmCmdStop(SceUInt8 *prmBuf, SceUInt32 *prmLen);
int pdTestObjectMovementRun(void);
int pdTestCompassRun(void);
int pdTestIntgPreCheck(void);
int pdTestIntgCmdLoadControl(SceUInt8 *prmBuf, SceUInt32 *prmLen);

/* receivingTest.c */
int pdTestReceivingStart(void);

/* pupUpdate*.c */
int  pdTestPupUpdateStart(int enableDisp, int useSd0);
int  pdTestPupUpdateIsReady(void);
int  pdTestPupCheckPreCond(const char *confPath);
void pdTestPupConfigReset(void);
int  pdTestPupConfigParseKeyValue(const char *key, char *valStr);
int  pdTestPupConfigEvalAuto(SceUInt8 *outCfg);
int  pdTestPupConfigCheckCurrentProcessId(SceUInt8 procId);
int  pdTestPupConfigCheckTouchPins(void);
int  pdTestPupConfigWriteProcessIds(void);
int  pdTestPupConfigShowError(const char *title, int errCode, int waitFlag);
int  pdTestPupUpdateDisplaySwitch(int toUpdater, int restartMode);
int  pdTestPupUpdateDisplaySetTitle(int isAuto);

#ifdef __cplusplus
}
#endif

#endif /* NGP_KERMIT_FACTTEST_H */
