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

/* Global FactTest runtime configuration & state (mirrors 0x818F09E0, size 0x9C) */
typedef struct FactTestInfo {
	SceUInt8  cmdList[44];              /* +0x00: queued command IDs */
	SceUInt8  current_interface;        /* +0x2C */
	SceUInt8  next_interface;           /* +0x2D */
	SceUInt16 reserved2e;               /* +0x2E */
	SceInt32  cmdIndex;                 /* +0x30 */
	SceUInt32 reserved34;               /* +0x34 */
	SceUInt32 reserved38;               /* +0x38 */
	SceUInt32 reserved3c;               /* +0x3C */
	SceInt32  cmdCount;                 /* +0x40 */
	SceUInt32 flags;                    /* +0x44 */
	SceUInt32 reserved48;               /* +0x48 */
	SceUInt32 reserved4c;               /* +0x4C */
	SceInt32  anadev_threshold;         /* +0x50: default 6144 */
	SceInt32  camera_display;           /* +0x54 */
	SceInt32  camera_autotest_pass;     /* +0x58 */
	SceInt32  tp_probe_range_left_front;/* +0x5C: default -1 */
	SceInt32  tp_probe_range_right_front;/* +0x60: default -1 */
	SceInt32  tp_probe_range_left_rear; /* +0x64: default -1 */
	SceInt32  tp_probe_range_right_rear;/* +0x68: default -1 */
	SceInt32  tp_probe_time;            /* +0x6C: default -1 */
	SceUInt32 wlan_scan_time_ms;        /* +0x70 */
	SceUInt32 wlan_scan_wait_ms;        /* +0x74 */
	SceUInt8  wlan_ave_num;             /* +0x78 */
	SceUInt8  wlan_timeout_sec;         /* +0x79 */
	SceInt16  wlan_rssi_max;            /* +0x7A */
	SceInt16  wlan_rssi_min;            /* +0x7C */
	SceUInt8  bt_retry_cnt;             /* +0x7E */
	SceUInt8  bt_timeout_sec;           /* +0x7F */
	SceUInt8  wlan_max_count;           /* +0x80 */
	SceUInt8  reserved81[3];            /* +0x81 */
	SceInt32  ifReopenFlag;             /* +0x84 */
	SceUInt32 microUsbInfo;             /* +0x88 */
	SceInt32  cmdMode;                  /* +0x8C */
	SceUInt32 audio_hpJack_cnt;         /* +0x90: default 19 */
	SceUInt32 audio_micDetect_cnt;      /* +0x94: default 2 */
	SceUInt32 audio_micDetect_wait_cnt; /* +0x98: default 1 */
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

/* factTest.c */
const char *pdFactGetMediaRoot(void);
int pdFactStopPowerSaveTimerStart(void);
int pdFactCheckMultiCnStart(void);
int pdFactDisplayMicroUsbStateStart(void);
int pdFactCheckI2cBus(void);
int pdFactSetNextInterface(SceUInt8 iface);
int pdFactSetIfReopenFlag(void);

/* config.c */
int pdTestLoadConfig(void);
int pdTestGetConfigParamCount(void);

/* display.c */
int displayBringBackNormalDisp(void);
int displayClearScreen(SceUInt32 argb);

/* utilTest.c */
int pdTestSetCurrentFrameBuffer(void *fbBase);
void *pdTestGetCurrentFrameBuffer(void);
int pdTestInitCommandList(void);
int pdTestLoadCommandList(void);
int pdTestGetCommandFromList(SceUInt8 *outCmdId);
int pdTestAdvanceCommandList(void);
int pdTestDisplayMessage(const char *title, const char *msg);
int pdTestDisplayErrorWait(void);
int pdTestDisplayMicroUsbState(SceUInt32 microUsbInfo);
int pdTestReopenPrompt(void);
int pdTestWaitKeyCtrlNum(SceUInt32 mask, int count);
int pdTestWaitKeyCtrlNum2(SceUInt32 mask, int count);
int pdTestWaitKeyRetry(SceUInt32 okMask, SceUInt32 retryMask);
int pdTestStartSetFramebufThread(void);
int pdTestStopSetFramebufThread(void);

/* displayTest.c */
int pdTestDisplayBlack(void);
int pdTestDisplaySweep2(void);
int pdTestDisplayPattern(int patternId);
int pdTestDisplayColorCheck(void);
int pdTestLedBlinkStart(void);
int pdTestLedBlinkStop(void);
int pdTestDisplayJigCmd(SceUInt16 cmd, const SceUInt8 *inBuf, SceSize inLen,
                        SceUInt8 *outBuf, SceSize *outLen);

/* audioTest.c */
int pdTestAudioInit(const SceUInt32 *hpDetectParams);
int pdTestAudioEnd(void);
int pdTestAudioSpeakerStart(int freqHz, int volume);
int pdTestAudioSpeakerStop(void);
int pdTestAudioHeadphoneCheck(void);
int pdTestAudioMicLoopback(int durationMs);
int pdTestAudioJigCmd(SceUInt16 cmd, const SceUInt8 *inBuf, SceSize inLen,
                      SceUInt8 *outBuf, SceSize *outLen);

/* touchTest.c */
int pdTestTouchSelfTest(int port);
int pdTestTouchPanelDraw(int port);
int pdTestTouchFwUpdate(int port, const char *path);
int pdTestTouchConfigUpdate(int port, const char *path);
int pdTestTouchJigCmd(SceUInt16 cmd, const SceUInt8 *inBuf, SceSize inLen,
                      SceUInt8 *outBuf, SceSize *outLen);

/* cameraTest.c */
int pdTestCameraInit(void);
int pdTestCameraTerm(void);
int pdTestCameraPreview(int dev);
int pdTestCameraImgAutoTest(int dev, int testType);
int pdTestCameraJigCmd(SceUInt16 cmd, const SceUInt8 *inBuf, SceSize inLen,
                       SceUInt8 *outBuf, SceSize *outLen);

/* btwlanTest.c */
int pdTestWlanScan(int *outCount, int *outAvgRssi);
int pdTestBtInquiry(int *outCount);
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
int powerGetVideoStreamOnMemory(void);
int pdTestPowerPlayVideoStream(void);

/* motionCalib.c / anadevCalib.c / uniqCnTest.c / ctrlTest.c / receivingTest.c / barkleyHaltErrata.c */
int pdTestMotionCalibInit(void);
int pdTestMotionCalibRun(int axisMode);
int pdTestMotionCalibJigCmd(SceUInt16 cmd, const SceUInt8 *inBuf, SceSize inLen,
                            SceUInt8 *outBuf, SceSize *outLen);
int pdTestAnadevCalibRun(void);
int pdTestAnadevCalibJigCmd(SceUInt16 cmd, const SceUInt8 *inBuf, SceSize inLen,
                            SceUInt8 *outBuf, SceSize *outLen);
int pdTestUniqCnRun(void);
int pdTestCtrlRun(void);
int pdTestReceivingRun(void);
int pdTestBarkleyErrataInit(void);
int pdTestBarkleyErrataStart(int evalTimeMs, int waitTimeMs);
int pdTestBarkleyErrataGetStatus(int *outLoopCnt, int *outErrCnt);
int pdTestBarkleyErrataJigCmd(SceUInt16 cmd, const SceUInt8 *inBuf, SceSize inLen,
                              SceUInt8 *outBuf, SceSize *outLen);

/* pupUpdate*.c */
typedef struct FactPupUpdateConfig {
	SceUInt32 updateEnabled;
	SceUInt32 formatEnabled;
	SceUInt32 finishAction;
	SceUInt32 restartEnabled;
	SceUInt32 forceUpdate;
	SceUInt32 groupCount;
	SceUInt8  idCheckOffset[8][4];
	SceUInt8  idCheckValue[8][4];
	SceUInt8  idWriteOffset[8][4];
	SceUInt8  idWriteValue[8][4];
	char      pupPath[128];
} FactPupUpdateConfig;

int pdTestUpdateStartThread(int hasDisplay, int isSd0);
int pdTestUpdateIsFinished(void);
int pdTestPupCheckPreCond(const char *confPath, FactPupUpdateConfig *cfg);
int pdTestPupParseConfig(const char *buf, SceSize len, FactPupUpdateConfig *cfg);
int pdTestPupDisplayInit(const char *banner);
int pdTestPupDisplayProgress(int percent, const char *status);

/* test_gxm.c / objectTest.cpp / compassTest.cpp */
int pdTestGxmOriduruRun(int frames);
int pdTestObjectRun(void);
int pdTestCompassRun(void);

#ifdef __cplusplus
}
#endif

#endif /* NGP_KERMIT_FACTTEST_H */
