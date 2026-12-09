#ifndef NGP_KERMIT_LIBPD_H
#define NGP_KERMIT_LIBPD_H

#include "kermit_types.h"
#include "sce_kernel.h"
#include "sce_gxm.h"
#include "sce_devices.h"
#include "sce_pd.h"

#ifdef __cplusplus
extern "C" {
#endif

/* =========================================================================
 * Common Error Codes (Sony factory libpd ranges)
 * ========================================================================= */
#define SCE_PD_ERROR_INVALID_ARG               ((int)0x80010016)
#define SCE_PD_ERROR_ALREADY_EXISTS            ((int)0x80010011)
#define SCE_PD_ERROR_INVALID_ID                ((int)0x80010078)
#define SCE_PD_ERROR_EVF_COND                  ((int)0x80028023)

#define PD_COMMON_ERROR_INVALID_PARAM          ((int)0x80EE7501)
#define PD_COMMON_ERROR_NOT_INITIALIZED        ((int)0x80EE7502)
#define PD_COMMON_ERROR_ALREADY_STARTED        ((int)0x80EE7503)
#define PD_COMMON_ERROR_NO_MEMORY              ((int)0x80EE7505)
#define PD_COMMON_ERROR_CALLBACK_FULL          ((int)0x80EE7506)
#define PD_COMMON_ERROR_INVALID_LEAF           ((int)0x80EE7507)

#define PD_GRAPHICS_ERROR_INVALID_MODE         ((int)0x80EE7D01)
#define PD_GRAPHICS_ERROR_ALREADY_RUNNING      ((int)0x80EE7D02)
#define PD_GRAPHICS_ERROR_ALREADY_STOPPED      ((int)0x80EE7D03)

#define PD_DBGPRINT_ERROR_NOT_INITIALIZED      ((int)0x80EE7F01)

#define PD_FACT_ERROR_POWER_TIMER_STARTED      ((int)0x80EE84F1)
#define PD_FACT_ERROR_POWER_TIMER_STOPPED      ((int)0x80EE84F2)
#define PD_FACT_ERROR_UART_OBS_STARTED         ((int)0x80EE84F3)
#define PD_FACT_ERROR_UART_OBS_STOPPED         ((int)0x80EE84F4)
#define PD_FACT_ERROR_MUSB_DISP_STARTED        ((int)0x80EE84F7)
#define PD_FACT_ERROR_MUSB_DISP_STOPPED        ((int)0x80EE84F8)

/* =========================================================================
 * Hardware Type Bitmask (pdLibCommonGetHwType)
 * ========================================================================= */
#define PD_HW_TYPE_CEM                         0x00000001u
#define PD_HW_TYPE_IRT_WIFI                    0x00000002u
#define PD_HW_TYPE_IRS                         0x00000004u
#define PD_HW_TYPE_USS_WIFI                    0x00000008u
#define PD_HW_TYPE_USS_REV2                    0x00000010u
#define PD_HW_TYPE_IRT_3G                      0x00000100u
#define PD_HW_TYPE_PORTABLE_MASK               0x0000011Fu
#define PD_HW_TYPE_MICROUSB_MASK               0x00000018u
#define PD_HW_TYPE_DOLCE                       0x00010000u
#define PD_HW_TYPE_DOLCE_REV2                  0x00020000u
#define PD_HW_TYPE_DOLCE_MASK                  0x00030000u

/* =========================================================================
 * Debug Print Ring Buffer (dbgprint.c)
 * ========================================================================= */
int    pdDbgPrintInit(int fileOutput);
int    pdDbgPrintSetFileOutput(int enable);
size_t pdDbgPrintDumpStdout(void);
int    pdDbgPrintDumpFile(void);
int    pdDbgPrint(const char *fmt, ...);

#define PD_LOG_ERR(file, line, fmt, ...) \
	pdDbgPrint("%s:%d: error: " fmt, (file), (line), ##__VA_ARGS__)
#define PD_LOG_DBG(file, line, fmt, ...) \
	pdDbgPrint("%s:%d: debug: " fmt, (file), (line), ##__VA_ARGS__)

/* =========================================================================
 * Common Utilities (libpdcommonutil.c)
 * ========================================================================= */
typedef struct PdFatFormatParams {
	SceUInt64   volumeSize;
	const char *blockDeviceName;
	void       *workBuffer;
	SceUInt32   workBufferSize;
	SceUInt32   clusterSize;
	SceUInt32   reserved0;
	SceUInt32   reserved1;
	SceUInt32   volumeId;
	SceUInt32   reserved2;
	SceUInt32   phase;
	SceUInt32   fsType;
} PdFatFormatParams;

int pdLibCommonInit(void);
int pdLibCommonGetHwType(void);
int pdLibCommonPowerLock(void);
int pdLibCommonPowerUnlock(void);
int pdLibCommonSetPowerLockMode(int usePdDriver);
int pdLibCommonStartCheckMicroUsb(void);
int pdLibCommonStopCheckMicroUsb(void);
int pdLibCommonAddMicroUsbCallback(SceUID cbid);
int pdLibCommonDeleteMicroUsbCallback(SceUID cbid);
int pdLibCommonStartCheckSusRes(void);
int pdLibCommonAddSusResCallback(SceUID cbid);
int pdLibCommonDeleteSusResCallback(SceUID cbid);
int pdLibCommonOutputFilelist(const char *listPath, const char *entryPath);
int pdLibCommonStartScreenCapture(const char *prefix, size_t prefixLen);
int pdLibCommonStopScreenCapture(void);
int pdLibCommonFreeMemBlock(SceUID *uid);
int pdLibCommonGetPartDevicePath(SceUInt32 partId, SceUInt8 activeFlag, char *outPath);
int pdLibCommonFormatUserExt(void);
int pdLibCommonFormatEmmc(int mode);
int pdLibCommonForceUmountAll(void);
int pdLibCommonGetLeafPermission(int leafId, SceUInt8 outPerm[3]);

/* =========================================================================
 * Graphics / GPU Stress Test (libpdgraphicstest.c & gpuTest/gpuTest.cpp)
 * ========================================================================= */
int pdLibGraphicsTestStart(int mode, int param);
int pdLibGraphicsTestStop(void);
int gpuTest_main(SceUID mutexId, int param);
int gpuTest_setFinFlag(void);

/* =========================================================================
 * Display & Pattern (libpddisp.c, libpdpattern.c, libpdfont.c, updater_disp.c)
 * ========================================================================= */
int pdLibDispModuleStart(SceSize args, void *argp);
int pdLibDispModuleStop(void);
int pdLibDispSetFrameBuf(SceDisplayFrameBuf *param, SceUInt32 size, void *base,
                         SceUInt32 pitch, SceUInt32 pixelFormat);
int pdLibDispEnableHead(int head);
int pdLibDispDisableHead(int head);
int pdLibDispSetBrightness(int level);
int pdLibDispGetBrightness(int *level);
int pdLibDispSetColorSpace(int mode);
int pdLibDispGetDriverInfo(void *outBuf);
int pdLibDispFillColor(void *fb, SceUInt32 width, SceUInt32 height, SceUInt32 pitch, SceUInt32 abgr);
int pdLibPatternDraw(void *fb, int patternId, int subParam);
int pdLibFontDrawString(void *fb, int x, int y, SceUInt32 color, const char *text);

int pdUpdaterDispInit(void);
int pdUpdaterDispTerm(void);
int pdUpdaterDispSetProgress(int percent, const char *message);
int pdUpdaterDispSetError(int errorCode, const char *message, int detailCode);
int pdUpdaterDispSetMessage(const char *footer, const char *header);

/* =========================================================================
 * LED Control (libpdled.c)
 * ========================================================================= */
typedef struct PdLedEntry {
	char      name[16];
	SceUInt32 ledId;
} PdLedEntry;

int pdLibLedSetOn(int ledId);
int pdLibLedSetOff(int ledId);
int pdLibLedSetAllOn(void);
int pdLibLedSetAllOff(void);
int pdLibLedCtrlGpio(int mode);
int pdLibLedSetTable(const PdLedEntry *table, int count);
int pdLibLedRunSequence(int loops);
int pdLibLedStartBlink(int ledId, int intervalMs);
int pdLibLedStopBlink(void);
int pdLibLedSetBlinkHardware(int ledId);
int pdLibLedSetPwmBlink(SceUInt32 pattern);
int pdLibLedGetStatus(void);
int pdLibLedReset(void);
int pdLibLedCtrlBlinkType2(int mode, int onTime, int offTime);

/* =========================================================================
 * SDIF / MMC / SD (libpdsdifdev.c, libpdmmcdev.c, libpdsddev.c)
 * ========================================================================= */
int pdLibSdifModuleStart(SceSize args, void *argp);
int pdLibSdifModuleStop(void);
int pdLibMmcGpioReset(void);
int pdLibMmcGetCid(void *cidBuf, SceSize size);
int pdLibMmcGetCsd(void *csdBuf, SceSize size);
int pdLibMmcGetExtCsd(void *extCsdBuf, SceSize size);
int pdLibMmcReadSector(SceUInt32 sector, SceUInt32 count, void *buf);
int pdLibMmcWriteSector(SceUInt32 sector, SceUInt32 count, const void *buf);
int pdLibSdCheckInsert(int slot, int *inserted);
int pdLibSdReadSector(int slot, SceUInt32 sector, SceUInt32 count, void *buf);
int pdLibSdWriteSector(int slot, SceUInt32 sector, SceUInt32 count, const void *buf);

/* =========================================================================
 * Audio (libpdaudio.c, libpdaudiodev.c, audio/)
 * ========================================================================= */
int pdLibAudioDevInit(void);
int pdLibAudioDevTerm(void);
int pdLibAudioDevOutputSelect(int port, int path);
int pdLibAudioDevInputSelect(int port, int path);
int pdLibAudioDevSetOutputFreq(int freq);
int pdLibAudioDevGetHpJackState(int *plugged);
int pdLibAudioDevGetMicState(int *plugged);
int pdLibAudioSinoutStart(int freqHz, int volume, int channelMask);
int pdLibAudioSinoutStop(void);
int pdLibAudioLoopbackStart(int mode);
int pdLibAudioLoopbackStop(void);
int pdLibAudioPlayFile(const char *path);

/* =========================================================================
 * Controller (libpdctrldev.c, libpdctrl.c)
 * ========================================================================= */
int pdLibCtrlDevInit(void);
int pdLibCtrlDevTerm(void);
int pdLibCtrlDevGetIfConnect(int *connected);
int pdLibCtrlDevApGetParam(void *param);
int pdLibCtrlDevApGetDeviceInfo(void *info);
int pdLibCtrlDevApReadParamNvs(void *buf, SceSize size);
int pdLibCtrlReadPad(SceCtrlData *pad);
int pdLibCtrlWaitButton(SceUInt32 mask, SceUInt32 timeoutMs);

/* =========================================================================
 * Touch (libpdtouch.c, libpdtouchdev.c, cypress.c)
 * ========================================================================= */
int pdLibTouchModuleStart(SceSize args, void *argp);
int pdLibTouchModuleStop(void);
int pdLibTouchGetDeviceInfo(int port, void *info);
int pdLibTouchCalibrate(int port);
int pdLibTouchPanelScan(int port, int scanType, void *outBuf, SceSize outSize);
int pdLibTouchUpdateFirmware(int port, const void *fwData, SceSize fwSize);
int pdLibTouchCypressGetVersion(int port, SceUInt32 *version);

/* =========================================================================
 * Camera & Image Quality (libpdcamera.c, libpdcameradev.c, cameraImgTest/)
 * ========================================================================= */
int pdLibCameraInit(int devnum, int resolution, int framerate);
int pdLibCameraTerm(int devnum);
int pdLibCameraStart(int devnum);
int pdLibCameraStop(int devnum);
int pdLibCameraReadFrame(int devnum, SceCameraRead *outRead);
int pdLibCameraDevReadReg(int devnum, SceUInt16 reg, SceUInt16 *val);
int pdLibCameraDevWriteReg(int devnum, SceUInt16 reg, SceUInt16 val);
int pdLibCameraRunImgTest(int testType, const void *imgBuf, int width, int height,
                          const void *param, void *result);

/* =========================================================================
 * HDMI & Motion (libpdhdmidev.c, libpdmotiondev.c)
 * ========================================================================= */
int pdLibHdmiDevGetDeviceId(SceUInt32 *devId);
int pdLibHdmiDevSetVideoConfig(int mode);
int pdLibHdmiDevSetAudioConfig(int mode);
int pdLibHdmiDevSetHdcpMode(int enable);
int pdLibHdmiDevCheckAksv(void *aksvBuf);

int pdLibMotionDevInit(void);
int pdLibMotionDevTerm(void);
int pdLibMotionDevReadRaw(void *buf, int count);
int pdLibMotionDevReadCalib(void *accBuf, void *gyroBuf);
int pdLibMotionDevWriteCalib(const void *accBuf, const void *gyroBuf);
int pdLibMotionDevGetSysconBlockAvail(int *blocks);
int pdLibMotionDevReadSysconBlock(int blockIdx, void *buf, SceSize size);

/* =========================================================================
 * IDStorage & Leaves (libpdidstorage.c, leaf0103..011c.c)
 * ========================================================================= */
int pdLibIdStorageReadLeaf(SceUInt16 leaf, void *buf);
int pdLibIdStorageWriteLeaf(SceUInt16 leaf, const void *buf);
int pdLibIdStorageWriteExecCnt(SceUInt8 cmdId);
int pdLibIdStorageWriteErrorCode(SceUInt8 cmdId, int errCode, SceUInt16 detail);
int pdLibIdStorageReadAnadevCalib(void *buf, SceSize size);
int pdLibIdStorageWriteAnadevCalib(const void *buf, SceSize size);
int pdLibIdStorageConfigRead(SceUInt32 offset, void *buf, SceSize size);
int pdLibIdStorageConfigWrite(SceUInt32 offset, const void *buf, SceSize size);
int pdLibIdStorageNvsRead(SceUInt32 offset, void *buf, SceSize size);

int pdLibLeaf0103Read(void *buf, SceSize size);
int pdLibLeaf0103Write(const void *buf, SceSize size);
int pdLibLeaf0118Read(void *buf, SceSize size);
int pdLibLeaf0118Write(const void *buf, SceSize size);
int pdLibLeaf011aRead(void *buf, SceSize size);
int pdLibLeaf011bRead(void *buf, SceSize size);
int pdLibLeaf011cRead(void *buf, SceSize size);

/* =========================================================================
 * Jig Command / Serial / Packet / Prod Dispatch
 * ========================================================================= */
typedef struct PdJigCmdInitParam {
	SceUInt32 mode;
	SceUInt32 version;
} PdJigCmdInitParam;

typedef struct PdSerialOps {
	int (*open)(int param);
	int (*close)(void);
	int (*read)(void *buf, SceSize len, SceUInt32 timeoutMs);
	int (*write)(const void *buf, SceSize len);
	int (*flush)(void);
} PdSerialOps;

typedef struct PdSerialContext {
	int          ifType;
	int          isOpen;
	const PdSerialOps *ops;
} PdSerialContext;

extern PdSerialContext *g_pdSerialActiveCtx;

int pdLibJigCmdInit(const PdJigCmdInitParam *param);
int pdLibJigCmdDispatch(SceUInt16 cmdId, const SceUInt8 *req, SceUInt32 reqLen,
                        SceUInt8 *res, SceUInt32 *resLen);
int pdLibJigPacketOpen(int ifType);
int pdLibJigPacketClose(void);
int pdLibJigPacketRecv(SceUInt16 *cmdId, SceUInt8 *buf, SceUInt32 *len, SceUInt32 timeoutMs);
int pdLibJigPacketSend(SceUInt16 cmdId, SceUInt16 status, const SceUInt8 *buf, SceUInt32 len);
int pdLibSerialOpen(int ifType);
int pdLibSerialClose(void);
int pdLibSerialRead(void *buf, SceSize len, SceUInt32 timeoutMs);
int pdLibSerialWrite(const void *buf, SceSize len);

/* =========================================================================
 * Network / Bluetooth / 3G Modem / GPS / PUP Update / VNZ-VIP
 * ========================================================================= */
int pdLibNetInit(void);
int pdLibNetTerm(void);
int pdLibWlanScan(void *outList, int maxCount, SceUInt32 scanTimeMs);
int pdLibEtherGetMac(SceUInt8 mac[6]);
int pdLibNetPing(const char *host, int count, SceUInt32 timeoutMs);
int pdLibNetHttpGet(const char *url, void *outBuf, SceSize maxLen, SceSize *outLen);

int pdLibBtInit(void);
int pdLibBtTerm(void);
int pdLibBtInquiry(void *outResults, int maxCount, SceUInt32 timeoutSec);

int pdLibComInit(void);
int pdLibComTerm(void);
int pdLibComSendAt(const char *cmd, char *resp, SceSize respSize, SceUInt32 timeoutMs);
int pdLibGpsOpen(void);
int pdLibGpsClose(void);
int pdLibGpsGetData(void *outData);

int pdLibPupUpdateStart(const char *pupPath, int flags);
int pdLibPupUpdateGetProgress(int *percent, int *errCode);

int pdLibVnzVipInit(void);
int pdLibVnzVipTerm(void);
int pdLibVnzVipStartDecode(const char *filePath, int codecType);
int pdLibVnzVipStopDecode(void);

/* =========================================================================
 * Statically Linked SDK Support Libs (src/lib/{fs_util,net,usbd,dbgfont,updater})
 * ========================================================================= */
SceUInt32 sceFsUtilDateTimeToFat(const SceDateTime *dt);
int       sceFsUtilFatFormat(const PdFatFormatParams *params);

int sceNetPrxStart(void);
int sceNetPrxStop(void);
int sceDbgFontInit(void *opt);
int sceDbgFontTerm(void);
int sceDbgFontPrint(int x, int y, SceUInt32 color, const char *str);
int sceDbgFontFlush(const void *fbInfo);
int vshLedSetModeWrapper(int led, int mode, const void *cfg);
int vshSysconGetHardwareInfoWrapper(SceUInt32 *outHwInfo);

int pdInternalCommonCalcCrc16(const SceUInt8 *data, SceSize len);
SceUInt32 pdInternalCommonCalcCrc32(const SceUInt8 *data, SceSize len);

#ifdef __cplusplus
}
#endif

#endif /* NGP_KERMIT_LIBPD_H */
