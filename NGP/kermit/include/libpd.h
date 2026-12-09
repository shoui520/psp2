#ifndef NGP_KERMIT_LIBPD_H
#define NGP_KERMIT_LIBPD_H

#include "kermit_types.h"
#include "sce_kernel.h"
#include "sce_gxm.h"
#include "sce_devices.h"
#include "sce_pd.h"
#include "sce_dbgfont.h"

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
int pdLibCommonGetPowerlockStatus(void);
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
int pdLibCommonFormatMCEmu(void);
int pdLibCommonFormatForShipment(int mode);
int pdLibCommonUnmount(void);
int pdLibCommonValidationMCEmu(int mode);
int pdLibCommonForceUmountAll(void);
int pdLibCommonGetLeafPermission(int leafId, SceUInt8 outPerm[3]);

/* =========================================================================
 * Graphics / GPU Stress Test (libpdgraphicstest.c & gpuTest/gpuTest.cpp)
 * ========================================================================= */
int pdLibGraphicsTestStart(int mode, int param);
int pdLibGraphicsTestReqStart(int mode, int param);
int pdLibGraphicsTestStop(void);
int pdLibGraphicsTestGetCount(int *outState, SceUInt32 *outCount);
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

/* Authentic Sony libpd drawing & font structs (used across factTest & libpd) */
typedef struct PdDrawSurface {
	void      *fb;
	SceUInt32  height;
	SceUInt32  width;
	SceUInt32  pitch;
} PdDrawSurface;

typedef struct PdPoint {
	SceInt32 x;
	SceInt32 y;
} PdPoint;

typedef struct PdFontStyle {
	SceUInt32 sizeOrAlign;
	SceUInt32 fgColor;
	SceUInt32 bgColor;
} PdFontStyle;

void pdLibSetPoint(PdPoint *pt, SceInt32 x, SceInt32 y);
int  pdLibDrawPaint(const PdDrawSurface *surf, SceUInt32 rgb);
int  pdLibDrawLine(const PdDrawSurface *surf, const PdPoint *p0, const PdPoint *p1, SceUInt32 rgb);
int  pdLibDrawRect(const PdDrawSurface *surf, const PdPoint *p0, const PdPoint *p1, SceUInt32 rgb);
int  pdLibDrawRectFill(const PdDrawSurface *surf, const PdPoint *p0, const PdPoint *p1, SceUInt32 rgb);
int  pdLibDrawCircleFill(const PdDrawSurface *surf, const PdPoint *center, SceInt32 radius, SceUInt32 rgb);
int  pdLibDrawColorbar(const PdDrawSurface *surf);
int  pdLibDrawVColorbar(const PdDrawSurface *surf);
int  pdLibDrawChecker(const PdDrawSurface *surf);
int  pdLibDrawBorder(const PdDrawSurface *surf, SceUInt32 fg, SceUInt32 bg);
int  pdLibDrawGradation(const PdDrawSurface *surf);
int  pdLibDrawSweep2(const PdDrawSurface *surf);
int  pdLibDrawTestPattern(const PdDrawSurface *surf);
int  pdLibFontClearFb(void *fb);
int  pdLibFontDraw(const PdDrawSurface *surf, const PdPoint *pt, const char *str, const PdFontStyle *style);
int  pdLibFontDrawCenter(const PdDrawSurface *surf, const PdPoint *pt, const char *str, const PdFontStyle *style);

int  pdDbgPrintDumpFile(void);
int  pdLibCommonAddResumeCallback(SceUID cbid);
int  pdLibCommonDeleteResumeCallback(SceUID cbid);
int  pdLibLedAllOn(void);
int  pdLibLedAllOff(void);
int  pdLibLedSetPsOnOff(int on);
int  pdLibLedSetPowerLedBlink(int mode, int onTime, int offTime);

typedef struct PdAudioSinOutParam {
	SceInt32 port;
	SceInt32 sampleRate;
	SceInt32 sampleRate2;
	SceInt32 volL;
	SceInt32 volR;
	SceInt32 freqHz;
} PdAudioSinOutParam;

typedef struct PdAudioPlayBufParam {
	SceInt32    port;
	SceInt32    sampleRate;
	SceInt32    sampleRate2;
	SceInt32    volL;
	SceInt32    volR;
	SceInt32    flags;
	const void *pcmBuf;
	SceUInt32   pcmSize;
} PdAudioPlayBufParam;

typedef struct PdAudioLoopbackParam {
	SceInt32 port;
	SceInt32 sampleRate;
	SceInt32 inputMode;
	SceInt32 volL;
	SceInt32 volR;
} PdAudioLoopbackParam;

typedef struct PdAudioHpDetectParam {
	SceUInt32 hpJackCnt;
	SceUInt32 micDetectCnt;
	SceUInt32 micDetectWaitCnt;
} PdAudioHpDetectParam;

int  pdLibAudioInit(void);
int  pdLibAudioSinoutStartEx(const PdAudioSinOutParam *param);
int  pdLibAudioSinOutStop(SceUInt32 timeoutMs);
int  pdLibAudioPlayBufStart(const PdAudioPlayBufParam *param);
int  pdLibAudioPlayBufStop(SceUInt32 timeoutMs);
int  pdLibAudioLoopbackStartEx(const PdAudioLoopbackParam *param);
int  pdLibAudioLoopbackStopEx(SceUInt32 timeoutMs);
int  pdLibAudioRecStop(SceUInt32 timeoutMs);
int  pdLibAudioOutputVolumeMixer(int volL, int volR);
int  pdLibAudioGetLoopbackDbgTime(void *outBuf, int count);
int  pdLibAudioDevSetHpDetectParam(const PdAudioHpDetectParam *param);
int  pdLibAudioDevCheckHpStateStart(void);
int  pdLibAudioDevCheckHpStateStop(SceUInt32 timeoutMs);
int  pdLibAudioDevSetOutputVolume(int vol);
int  pdLibAudioDevGetOutputVolume(void);
int  pdLibAudioDevInputSelectEx(int inputMode);
int  pdLibAudioDevGetHpState(void);
int  pdLibAudioDevGetMicStateEx(void);
int  pdLibAudioDevGetChipRev(SceUInt8 *outRev);

int  pdLibCtrlDevWaitInputKey(SceUInt32 *outButtons);
int  pdLibCtrlDevIsKeyReleased(void);
int  pdLibCtrlDevReadMulti(int port, int mode, SceCtrlData *buf, int count);

int  pdLibHdmiStartSpdif(int mode);
int  pdLibHdmiCheckAKSV(void);
int  pdLibPingMain(int argc, char **argv);
int  pdLibJigCmdGetPowerMode(void);
int  pdLibJigCmdPowerSuspendStandbyExec(void);
int  pdLibVnzVipStopAll(void);
int  pdLibVideoEncStop(int mode);
int  pdLibVideoDecStop(void);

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
int pdLibSdDevGetWriteProtect(void);
int pdLibMmcDevGetCard(int slot, void *outCardInfo);
int pdLibMmcDevGetVendorID(int slot, SceUInt8 *outVid);
int pdLibMmcDevGetDeviceHealth(void *outHealth, int slot);
int pdLibMmcDevReadSector(int slot, SceUInt32 sector, void *buf, SceSize size);
int pdLibMmcDevWriteSector(int slot, SceUInt32 sector, const void *buf, SceSize size);
int pdLibMmcDevTsbGetSmart(int slot, void *outBuf);
int pdLibMmcDevSamGetSmart(int slot, void *outBuf);
int pdLibMmcDevSanGetSmart(int slot, void *outBuf);
int pdLibMmcDevGetVersion(int slot, void *outVer6);
int pdLibMmcDevGetVersion2(int slot, void *outVer6, SceUInt8 *outRev);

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
int pdLibCtrlDevApInitParam(int mode);
int pdLibCtrlDevApGetParam(void *param, SceSize size);
int pdLibCtrlDevApParamCheck(void *param, SceSize size);
int pdLibCtrlDevWriteApParam(const void *param);
int pdLibCtrlDevReadApParam(void *param);
int pdLibCtrlDevGetApDataRaw(void *buf, SceSize size);
int pdLibCtrlDevGetApDeviceInfo(void *info);
int pdLibCtrlDevApGetDeviceInfo(void *info);
int pdLibCtrlDevApReadParamNvs(void *buf, SceSize size);
int pdLibCtrlDevReadBufferPositive(int port, int mode, SceCtrlData *buf, int count);
int pdLibCtrlSetSamplingMode(int mode);
int pdLibCtrlReadBufferPositive(int port, int mode, SceCtrlData *buf, int count);
int pdLibCtrlReadPad(SceCtrlData *pad);
int pdLibCtrlWaitButton(SceUInt32 mask, SceUInt32 timeoutMs);

/* =========================================================================
 * Touch (libpdtouch.c, libpdtouchdev.c, cypress.c)
 * ========================================================================= */
int pdLibTouchModuleStart(SceSize args, void *argp);
int pdLibTouchModuleStop(void);
int pdLibTouchGetPanelInfo(SceUInt8 port, SceTouchPanelInfo *info, SceSize size);
int pdLibTouchSetSamplingState(SceUInt8 port, int state);
int pdLibTouchGetSamplingState(SceUInt8 port, SceUInt8 *outState);
int pdLibTouchRead(SceUInt8 port, SceTouchData *buf, int count);
int pdLibTouchUpdateFirm(SceUInt8 port, const void *fwBuf, SceUInt32 fwSize, int *outStatus);
int pdLibTouchSetJigMode(int enable);
int pdLibTouchDevGetDeviceInfo(SceUInt16 outInfo[4]);
int pdLibTouchDevGetDeviceInfoAll(void *outInfo);
int pdLibTouchDevGetConfigVersion(SceUInt8 port, SceUInt32 *outVer);
int pdLibTouchDevGetUniqueId(SceUInt8 port, void *outBuf, SceSize size);
int pdLibTouchDevUpdateConfig(SceUInt8 port, const void *cfgBuf, SceUInt32 cfgSize, int *outStatus);
int pdLibTouchDevExecSelfTest(SceUInt8 port, int *outResult);
int pdLibTouchDevExecSelfTest2(SceUInt8 port, int *outResult, int modeFlag, int extra);
int pdLibTouchDevExecSelfTest4(SceUInt8 port, SceInt32 *outResult, int param0, int param1, SceInt32 *outErrCnt, int param2);
int pdLibTouchDevGetReferenceData(SceUInt8 port, SceUInt8 mode, void *outBuf, int maxItems, SceInt32 *outRows, SceInt32 *outCols);
int pdLibTouchDevExecReferenceValueReport(void);
int pdLibTouchDevReadReg(SceUInt8 port, SceUInt16 reg, SceUInt8 *outVal);
int pdLibTouchDevWriteReg(SceUInt8 port, SceUInt16 reg, const SceUInt8 *val);
int pdLibTouchDevResetPort(SceUInt8 port);
int pdLibTouchDevExecIntPinCheck(SceUInt8 port);
int pdLibTouchCheckIntPin(void);
int pdLibTouchCheckSwPin(void);
int pdLibTouchGetDeviceInfo(int port, void *info);
int pdLibTouchCalibrate(int port);
int pdLibTouchPanelScan(int port, int scanType, void *outBuf, SceSize outSize);
int pdLibTouchUpdateFirmware(int port, const void *fwData, SceSize fwSize);
int pdLibTouchCypressGetVersion(int port, SceUInt32 *version);
int pdLibTouchDevCypStopTouchDataScan(int port);
int pdLibTouchDevCypRestartTouchDataScan(int port);
int pdLibTouchDevCypExecCalibration(int port, int mode);
int pdLibTouchDevCypGetCalibrationData(const void *req, void *resp);
int pdLibTouchDevCypInitPanelScan(int port, int mode);
int pdLibTouchDevCypExecPanelScan(int port, int mode);
int pdLibTouchDevCypGetPanelScanData(void *outBuf, int count, int port, int mode);
int pdLibTouchDevCypExecSelfTest(SceUInt32 *outRes, int port, int testType);

/* =========================================================================
 * Camera & Image Quality (libpdcamera.c, libpdcameradev.c, cameraImgTest/)
 * ========================================================================= */
typedef struct PdCameraImgSurface {
	void      *fb;
	SceUInt32  width;
	SceUInt32  height;
	SceUInt32  pitch;
	SceUInt32  flags;
} PdCameraImgSurface;

int pdLibCameraInitFrameBuf(SceCameraRead *readInfo);
int pdLibCameraOpenStart(int devnum, SceCameraInfo *info);
int pdLibCameraStopClose(int devnum);
int pdLibCameraRead(int devnum, SceCameraRead *readInfo);
int pdLibCameraDevInit(void);
int pdLibCameraInit(int devnum, int resolution, int framerate);
int pdLibCameraTerm(int devnum);
int pdLibCameraStart(int devnum);
int pdLibCameraStop(int devnum);
int pdLibCameraReadFrame(int devnum, SceCameraRead *outRead);
int pdLibCameraDevReadReg(int devnum, SceUInt16 reg, SceUInt16 *val);
int pdLibCameraDevWriteReg(int devnum, SceUInt16 reg, SceUInt16 val);
int pdLibCameraRunImgTest(int testType, const void *imgBuf, int width, int height,
                          const void *param, void *result);
int pdLibCameraImgTestInit(void);
int pdLibCameraImgTestTerm(void);
int pdLibCameraImgTestGetErrPos(SceInt32 *outX, SceInt32 *outY);
int pdLibCameraImgSetWhiteDotParam(const void *param);
int pdLibCameraImgSetWhiteSpotParam(const void *param);
int pdLibCameraImgSetWhiteShadingParam(const void *param);
int pdLibCameraImgGetWhiteDotParam(void *param);
int pdLibCameraImgGetWhiteSpotParam(void *param);
int pdLibCameraImgGetWhiteShadingParam(void *param);
int pdLibCameraImgSetColorSquareParam(const void *param);
int pdLibCameraImgGetColorSquareParam(void *param);
int pdLibCameraImgSetColorFlareParam(const void *param);
int pdLibCameraImgGetColorFlareParam(void *param);
int pdLibCameraImgSetColorResoParam(const void *param);
int pdLibCameraImgGetColorResoParam(void *param);
int pdLibCameraImgSetColorRgbParam(const void *param);
int pdLibCameraImgGetColorRgbParam(void *param);
int pdLibCameraImgSetColorSolariParam(const void *param);
int pdLibCameraImgGetColorSolariParam(void *param);
int pdLibCameraImgGetWhiteResult(void *outBuf, SceUInt32 maxLen);
int pdLibCameraImgGetColorResult(void *outBuf, SceUInt32 maxLen);
int pdLibCameraImgExecWhiteAll(const PdCameraImgSurface *surf);
int pdLibCameraImgExecColorAll(const PdCameraImgSurface *surf);
int pdLibCameraImgExecWhiteDot(const PdCameraImgSurface *surf);
int pdLibCameraImgExecWhiteSpot(const PdCameraImgSurface *surf);
int pdLibCameraImgExecWhiteShading(const PdCameraImgSurface *surf);
int pdLibCameraImgExecColorSquare(const PdCameraImgSurface *surf);
int pdLibCameraImgExecColorFlare(const PdCameraImgSurface *surf);
int pdLibCameraImgExecColorReso(const PdCameraImgSurface *surf);
int pdLibCameraImgExecColorRgb(const PdCameraImgSurface *surf);
int pdLibCameraImgExecColorSolari(const PdCameraImgSurface *surf);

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
int pdLibMotionDevGetDeviceInfo(void *outInfo);
int pdLibMotionDevGetDeviceInfoAll(SceUInt16 *outInfo);
int pdLibMotionDevFrameIO(const void *txBuf, void *rxBuf);
int pdLibMotionDevSysconBlockStorageAvailableBlocks(SceUInt32 *outBlocks);
int pdLibMotionSysconReadCalibData(SceUInt32 blockId, void *buf, SceSize size);
int pdLibMotionSysconWriteCalibData(SceUInt32 blockId, const void *buf, SceSize size);
int pdLibMotionDevUpdateFunctionTest(void);
int pdLibMotionDevBarkleyReadInternalData(SceUInt16 categoryId, SceUInt16 registerId, SceUInt16 *outVal);
int pdLibMotionDevReadRaw(void *buf, int count);
int pdLibMotionDevReadCalib(void *accBuf, void *gyroBuf);
int pdLibMotionDevWriteCalib(const void *accBuf, const void *gyroBuf);
int pdLibMotionDevGetSysconBlockAvail(int *blocks);
int pdLibMotionDevReadSysconBlock(int blockIdx, void *buf, SceSize size);

int pdLibUsbdJigAccInit(void);
int pdLibUsbdJigAccEnd(void);
int pdLibUsbdJigAccGetStatus(int *outStatus);
int pdLibUsbdJigAccRecv(void *buf, SceSize len);
int pdLibUsbdJigAccSend(const void *buf, SceSize len);

/* =========================================================================
 * IDStorage & Leaves (libpdidstorage.c, leaf0103..011c.c)
 * ========================================================================= */
int pdLibIdStorageReadLeaf(SceUInt16 leaf, void *buf);
int pdLibIdStorageWriteLeaf(SceUInt16 leaf, const void *buf);
int pdLibIdStorageCreateLeaf(SceUInt16 leaf);
int pdLibIdStorageGetAreaData(SceUInt16 leaf, void *buf);
int pdLibIdStorageSetAreaData(SceUInt16 leaf, const void *buf);
int pdLibIdStorageWriteData(SceUInt16 leaf, SceUInt32 offset, const void *buf, SceSize size);
int pdLibIdStorageReadData(SceUInt16 leaf, SceUInt32 offset, void *buf, SceSize size);
int pdLibIdStorageIsInitial(SceUInt16 leaf, SceUInt32 offset, SceUInt32 size);
int pdLibIdStorageWriteExecCnt(SceUInt8 cmdId);
int pdLibIdStorageWriteErrorCode(SceUInt8 cmdId, int errCode, SceUInt16 detail);
int pdLibIdStorageReadAnadevCalib(void *buf, SceSize size);
int pdLibIdStorageWriteAnadevCalib(const void *buf, SceSize size);
int pdLibIdStorageReadAnadevCalibData(void *buf, SceSize size);
int pdLibIdStorageWriteAnadevCalibData(const void *buf, SceSize size);
int pdLibIdStorageReadMacAddress(SceUInt8 mac[6]);
int pdLibIdStorageWriteMacAddress(const SceUInt8 mac[6]);
int pdLibIdStorageReadEtherMacAddress(SceUInt8 mac[6]);
int pdLibIdStorageWriteEtherMacAddress(const SceUInt8 mac[6]);
int pdLibIdStorageSetImeiBarcode(const SceUInt8 *buf);
int pdLibIdStorageGetImeiBarcode(SceUInt8 *outBuf);
int pdLibIdStorageSetPartsNoBarcode(const SceUInt8 *buf, SceSize size);
int pdLibIdStorageGetPartsNoBarcode(SceUInt8 *outBuf, SceUInt8 *inOutLen);
int pdLibIdStorageSetBdAddr(const SceUInt8 bdaddr[6]);
int pdLibIdStorageGetBdAddr(SceUInt8 bdaddr[6]);
int pdLibIdStorageWriteWlanBtInfo(const SceUInt8 wlanMac[6], const SceUInt8 btMac[6], SceUInt32 hwRev);
int pdLibIdStorageReadWlanBtInfo(SceUInt8 wlanMac[6], SceUInt8 btMac[6], SceUInt32 *outHwRev);
int pdLibIdStorageSetBatteryCalibVerify(SceUInt16 vCal, SceUInt16 cCal);
int pdLibIdStorageSetWlanTestApInfo(const SceUInt8 *essid, SceUInt8 ch);
int pdLibIdStorageGetWlanRssi(SceUInt16 *outRssi);
int pdLibIdStorageGetWlanRegion(SceUInt8 *outRegion);
int pdLibIdStorageGetKibanId(SceUInt8 *outBuf, SceSize size);
int pdLibIdStorageConfigRead(SceUInt32 offset, void *buf, SceSize size);
int pdLibIdStorageConfigWrite(SceUInt32 offset, const void *buf, SceSize size);
int pdLibIdStorageNvsRead(SceUInt32 offset, void *buf, SceSize size);
int pdLibIdStorageWriteLoadedDeviceData(const SceUInt8 *buf, SceSize size);
int pdLibIdStorageSetComNum(SceUInt8 val);
int pdLibIdStorageGetComNum(SceUInt8 *outVal);
int pdLibIdStorageSetCpNum(SceUInt8 val);
int pdLibIdStorageGetCpNum(SceUInt8 *outVal);
int pdLibIdStorageSetWlanNum(SceUInt8 val);
int pdLibIdStorageGetWlanNum(SceUInt8 *outVal);
int pdLibIdStorageSetBtNum(SceUInt8 val);
int pdLibIdStorageGetBtNum(SceUInt8 *outVal);
int pdLibIdStorageSetBatteryNum(SceUInt8 val);
int pdLibIdStorageGetBatteryNum(SceUInt8 *outVal);
int pdLibIdStorageSetHdmiNum(SceUInt8 val);
int pdLibIdStorageGetHdmiNum(SceUInt8 *outVal);
int pdLibIdStorageSetCameraNum(SceUInt8 side, SceUInt8 val);
int pdLibIdStorageGetCameraNum(SceUInt8 side, SceUInt8 *outVal);
int pdLibIdStorageSetTouchNum(SceUInt8 side, SceUInt8 val);
int pdLibIdStorageGetTouchNum(SceUInt8 side, SceUInt8 *outVal);
int pdLibIdStorageSetSixSenseNum(SceUInt8 val);
int pdLibIdStorageGetSixSenseNum(SceUInt8 *outVal);
int pdLibIdStorageSetEmagNum(SceUInt8 val);
int pdLibIdStorageGetEmagNum(SceUInt8 *outVal);
int pdLibIdStorageSetGpsNum(SceUInt8 val);
int pdLibIdStorageGetGpsNum(SceUInt8 *outVal);
int pdLibIdStorageSetAnadevNum(SceUInt8 val);
int pdLibIdStorageGetAnadevNum(SceUInt8 *outVal);
int pdLibIdStorageSetDisplayNum(SceUInt8 val);
int pdLibIdStorageGetDisplayNum(SceUInt8 *outVal);
int pdLibIdStorageSetSimNum(SceUInt8 val);
int pdLibIdStorageGetSimNum(SceUInt8 *outVal);
int pdLibIdStorageSetSimPackNum(SceUInt8 val);
int pdLibIdStorageGetSimPackNum(SceUInt8 *outVal);
int pdLibIdStorageSetComType(SceUInt8 val);
int pdLibIdStorageGetComType(SceUInt8 *outVal);
int pdLibIdStorageGetDeviceNum(SceUInt8 *outBuf);
int pdLibIdStorageSetDeviceNum(const SceUInt8 *buf);
int pdLibIdStorageGetAudioParam(SceUInt8 *outBuf, SceSize size);
int pdLibIdStorageSetAudioParam(SceUInt8 val, SceSize size);
int pdLibIdStorageGetColorVariation(SceUInt8 *outBuf);
int pdLibIdStorageSetColorVariation(const SceUInt8 *buf);
int pdLibIdStorageGetTemperatureThreshold(SceUInt8 *outBuf);
int pdLibIdStorageSetTemperatureThreshold(const SceUInt8 *buf);
int pdLibIdStorageGetBatteryLotInfo(SceUInt8 *outBuf, SceSize size);
int pdLibIdStorageSetBatteryLotInfo(const SceUInt8 *buf, SceSize size);
int pdLibIdStorageGetWebBrowserParam(SceUInt8 *outBuf, SceSize size);
int pdLibIdStorageGetShutterParam(SceUInt8 *outBuf, SceSize size);
int pdLibIdStorageGetLedInfoParam(SceUInt8 *outBuf, SceSize size);
int pdLibIdStorageSetMtpSerial(const void *buf, SceSize size);
int pdLibIdStorageGetMtpSerial(void *outBuf, SceSize size);
int pdLibIdStorageWriteLaunchOptionData(const void *buf, SceSize size);
int pdLibIdStorageReadLaunchOptionData(void *outBuf, SceSize size);
int pdLibIdStorageReadLaunchOptionFlag(SceUInt8 *outFlag, SceSize size);
int pdLibIdStorageSetErnieHwInfo(SceUInt32 hwInfo);
int pdLibIdStorageGetErnieHwInfo(void *outBuf);
int pdLibIdStorageSetErnieFwVersion(SceUInt32 fwVer);
int pdLibIdStorageGetErnieFwVersion(void *outBuf);
int pdLibIdStorageSetErnieDlVersion(SceUInt32 dlVer);
int pdLibIdStorageGetErnieDlVersion(void *outBuf);
int pdLibIdStorageSetErnieCfgVersion(SceUInt16 cfgVer);
int pdLibIdStorageGetErnieCfgVersion(void *outBuf);
int pdLibIdStorageSetEmmcFwVersion(SceUInt8 vid, const void *fwVer, SceSize size);
int pdLibIdStorageGetEmmcFwVersion(SceUInt8 *outVid, void *outFwVer);
int pdLibIdStorageSetEmmcFwVersion2(SceUInt8 vid, const void *fwVer, SceSize size, SceUInt8 rev);
int pdLibIdStorageGetEmmcFwVersion2(SceUInt8 *outVid, void *outFwVer, SceUInt8 *outRev);
int pdLibIdStorageSetElmoFwVersion(SceUInt16 ver);
int pdLibIdStorageGetElmoFwVersion(void *outBuf);
int pdLibIdStorageSetCookieFwVersion(SceUInt16 ver);
int pdLibIdStorageGetCookieFwVersion(void *outBuf);
int pdLibIdStorageSetTouchpanelFwVersion(SceUInt16 fVid, SceUInt16 fFw, SceUInt16 bVid, SceUInt16 bFw);
int pdLibIdStorageGetTouchpanelFwVersion(SceUInt16 *fVid, SceUInt16 *fFw, SceUInt16 *bVid, SceUInt16 *bFw);
int pdLibIdStorageSetTouchpanelConfigVersion(SceUInt16 fCfg, SceUInt16 bCfg);
int pdLibIdStorageGetTouchpanelConfigVersion(SceUInt16 *fCfg, SceUInt16 *bCfg);
int pdLibIdStorageSetTouchpanelLotInfo(const void *fLot, SceSize fSize, const void *bLot, SceSize bSize);
int pdLibIdStorageGetTouchpanelLotInfo(void *fLot, SceSize fSize, void *bLot, SceSize bSize);
int pdLibIdStorageSetBarkleyFwVersion(SceUInt16 fwVer, SceUInt16 hwInfo);
int pdLibIdStorageGetBarkleyFwVersion(void *outFwVer, void *outHwInfo);
int pdLibIdStorageSetAbbyFwVersion(SceUInt16 hwVer, SceUInt16 fwVer, SceUInt16 dfVer);
int pdLibIdStorageGetAbbyFwVersion(void *outHwVer, void *outFwVer, void *outDfVer);
int pdLibIdStorageSetComHwInfo(SceUInt32 hwInfo);
int pdLibIdStorageSetComFwVersion(const void *buf, SceSize size);
int pdLibIdStorageSetOledLotInfo(const void *buf, SceSize size);
int pdLibIdStorageGetOledLotInfo(void *outBuf, SceSize size);
int pdLibIdStorageSetSubLotInfo(const void *buf, SceSize size);
int pdLibIdStorageGetSubLotInfo(void *outBuf, SceSize size);
int pdLibIdStorageSetLcdModLotInfo(const void *buf, SceSize size);
int pdLibIdStorageGetLcdModLotInfo(void *outBuf, SceSize size);
int pdLibIdStorageGetBatteryCalibration(SceUInt16 *outVCal, SceUInt16 *outCCal);
int pdLibIdStorageSetCustomThemeVersion(const void *buf);
int pdLibIdStorageGetCustomThemeVersion(void *outBuf);
int pdLibIdStorageGetUpdaterErrorInfo(void *outBuf, SceSize size);
int pdLibIdStorageGetUpdaterLogInfo(void *outBuf, SceSize size);
int pdLibIdStorageGetUpdaterDetailError(void *outBuf, SceSize size);
int jigCmdGetSoftVer(SceUInt32 *outVer);
int pdLibJigCmdMmcGetSmart(SceUInt8 *prmBuf, SceUInt32 *prmLen);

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

typedef struct PdJigPacketHdr {
	SceUInt16 magic;
	SceUInt16 cmdId;
	SceUInt32 dataLen;
} PdJigPacketHdr;

typedef struct PdJigPacketObj {
	PdJigPacketHdr *hdr;
	SceUInt8       *dataBuf;
	PdSerialContext *serial;
	int (*open)(struct PdJigPacketObj *self);
	int (*close)(struct PdJigPacketObj *self);
	int (*recv)(struct PdJigPacketObj *self);
	int (*send)(struct PdJigPacketObj *self);
} PdJigPacketObj;

typedef int (*PdJigCmdHandler)(SceUInt8 *prmBuf, SceUInt32 *prmLen);

typedef struct PdJigCmdTableEntry {
	SceUInt32       cmdId;
	PdJigCmdHandler handler;
	SceUInt32       flags;
} PdJigCmdTableEntry;

typedef struct PdJigCommandObj {
	const PdJigCmdTableEntry *table;
	SceUInt32                 count;
	int (*exec)(struct PdJigCommandObj *self, SceUInt16 cmdId, SceUInt8 *prmBuf, SceUInt32 *prmLen, SceUInt32 flags);
} PdJigCommandObj;

typedef struct PdJigNetConfig {
	SceUInt32 serverIp;
	SceUInt16 serverPort;
	SceUInt8  netmaskBit;
	SceUInt8  pad7;
	SceUInt32 defaultGw;
	SceUInt32 clientIp;
	char     *essid;
	SceUInt8  encFormat;
	SceUInt8  pad15[3];
	char     *passPhrase;
} PdJigNetConfig;

extern PdSerialContext *g_pdSerialActiveCtx;

PdJigPacketObj  *pdLibJigPacketNew(int ifType, const PdJigNetConfig *netCfg);
void             pdLibJigPacketDelete(PdJigPacketObj *pkt);
PdJigCommandObj *pdLibJigCommandNew(const PdJigCmdTableEntry *table, SceUInt32 count);
void             pdLibJigCommandDelete(PdJigCommandObj *cmd);
int pdLibJigCmdInit(const PdJigCmdInitParam *param);
int pdLibJigCmdDispatch(SceUInt16 cmdId, const SceUInt8 *req, SceUInt32 reqLen,
                        SceUInt8 *res, SceUInt32 *resLen);
int pdLibJigCmdGetDeviceInfoPortable(SceUInt8 *prmBuf, SceUInt32 *prmLen);
int pdLibJigCmdGetDeviceInfoHeadless(SceUInt8 *prmBuf, SceUInt32 *prmLen);
int pdLibJigCmdGetDeviceInfoDolce(SceUInt8 *prmBuf, SceUInt32 *prmLen);
int pdLibJigCmdPupUpdateWaitStatus(int status, int timeoutSec);
int pdLibJigCmdPupUpdateFinishNotify(int flag);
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
int pdLibNetFinalize(void);
int pdLibNetWlanInit(void);
int pdLibNetWlanGetMacAddress(char *outMacStr, SceSize size);
int pdLibNetEtherGetMacAddress(char *outMacStr, SceSize size);
int pdLibJigCmdWriteWlanRegion(SceUInt8 *prmBuf, SceUInt32 *prmLen);
int pdLibWlanScan(void *outList, int maxCount, SceUInt32 scanTimeMs);
int pdLibNetWlanPassiveScan(const char *essid, SceUInt8 ch, SceUInt32 scanTimeMs, int retries);
int pdLibNetWlanGetScanResult(void *outBuf);
int pdLibNetWlanConnectNoSecurity(const char *essid, int retries);
int pdLibNetWlanDisconnect(void);
int pdLibNetWlanIfUp(const char *ip, const char *mask, const char *gw);
int pdLibNetWlanIfDown(void);
int pdLibNetWlanSetConfig(int type, int val, int retries);
int pdLibNetCalcNetmaskStr(char *outMask, int prefixBits);
int pdLibNetEtherIfUpDhcp(void *outIp);
int pdLibNetEtherIfDownDhcp(void);
int pdLibEtherGetMac(SceUInt8 mac[6]);
int pdLibNetPing(const char *host, int count, SceUInt32 timeoutMs);
int pdLibNetHttpGet(const char *url, void *outBuf, SceSize maxLen, SceSize *outLen);

SceUInt32 sceNetHtonl(SceUInt32 hostlong);
const char *sceNetInetNtop(int af, const void *src, char *dst, SceSize size);
typedef void (*SceNetEventCallback)(int id, int type, SceUInt64 events, void *arg);
int sceNetEventCallbackCreate(int id, SceNetEventCallback cb, void *arg, int flags);
int sceNetEventCallbackDestroy(int id, int flags);
int sceNetEventCallbackWait(SceUInt32 timeoutUs, int a1, int a2);

typedef int (*PdBtErrorCallback)(int errCode);
int pdLibBtInit(void);
int pdLibBtTerm(void);
int pdLibBtInquiry(void *outResults, int maxCount, SceUInt32 timeoutSec);
int pdLibBluetoothInit(PdBtErrorCallback errCb);
int pdLibBluetoothTerm(SceUInt32 timeoutMs);
int pdLibBluetoothOnOff(int on, int mode);
int pdLibBluetoothGetBdAddressTest(SceUInt64 *outAddr);
int pdLibBluetoothPairingTest(SceUInt64 targetAddr, SceUInt32 timeoutMs);
int pdLibBluetoothTargetDeviceTest(int enable);
int pdLibBluetoothGetLastTestBdAddr(SceUInt64 *outAddr);
int pdLibBluetoothGetConnectedDeviceCounterTest(int *outCnt);

int pdLibIdStorageGetNetConfig(int idx, void *outBuf);
int pdLibIdStorageGetWlanTestApInfo(void *outEssid, SceUInt8 *outCh);
int pdLibIdStorageSetWlanRssi(SceUInt16 avgRssi);
int pdLibIdStorageSetTargetBdAddr(const SceUInt8 bdaddr[6]);
int pdLibIdStorageGetTargetBdAddr(SceUInt8 bdaddr[6]);
int pdLibIdStorageWriteTestResult(int testId, int result);
int pdLibIdStorageGetConfigProcessJumpFlag(SceUInt8 *outFlag);
int pdLibIdStorageSetConfigProcessJumpFlag(SceUInt8 flag);
int pdLibIdStorageWriteProcessId(SceUInt8 procId, SceUInt8 state);
int pdLibIdStorageReadProcessId(SceUInt8 procIdVal[2]);
int pdLibJigCmdInitIdStorage(SceUInt8 *prmBuf, SceUInt32 *prmLen);
int pdLibJigCmdGetKervResult(SceUInt8 *prmBuf, SceUInt32 *prmLen);
int pdLibJigCmdWriteProcessId(SceUInt8 *prmBuf, SceUInt32 *prmLen);
int pdLibJigCmdIsSafeMode(SceUInt8 *prmBuf, SceUInt32 *prmLen);
int pdLibJigCmdIsUpdateMode(SceUInt8 *prmBuf, SceUInt32 *prmLen);
int pdLibJigCmdSetLastError(int errCode);
int pdLibVnzVipGetCount(int mode, int *outCnt);
int pdLibFontDrawLeft(const PdDrawSurface *surf, const PdPoint *pt, const char *str, const PdFontStyle *style);

int pdLibComInit(void);
int pdLibComTerm(void);
int pdLibComSendAt(const char *cmd, char *resp, SceSize respSize, SceUInt32 timeoutMs);
int pdLibComCtrlMode(int mode);
int pdLibComStartFtm(int comMode, const void *param);
int pdLibComStopFtm(void);
int pdLibComGetRssi(int comMode, void *param);
int pdLibComGetRevId(void *outBuf, SceSize size);
int pdLibComGetSku(void *outBuf);
int pdLibComGetImsi(void *outBuf, SceSize size);
int pdLibComGetIccId(void *outBuf, SceSize size);
int pdLibComGetState(void *outState);
int pdLibComGetHomeNetwork(void *outInfo);
int pdLibComGetVoiceNumber(void *outBuf, SceSize size);
int pdLibComWriteNv(SceUInt32 nvId, const void *buf);
int pdLibComReadNv(SceUInt32 nvId, void *outBuf);
int pdLibComGetErnieDbgInfo(void *outBuf);
int pdLibComGetBbmcDbgInfo(void *outBuf);
int pdLibComGpsStart(int mode, int param);
int pdLibComGpsStop(void);
int pdLibComGpsGetSatData(void *outBuf);
int pdLibComGpsGetState(SceUInt32 *outState);
int pdLibGpsOpen(void);
int pdLibGpsClose(void);
int pdLibGpsGetData(void *outData);

int pdLibPupUpdateStart(const char *pupPath, int flags);
int pdLibPupUpdateGetProgress(int *percent, int *errCode);
int pdLibPupInit(void);
int pdLibPupSetParam(int fileNo, void *outParam, int isAuto);
int pdLibPupSetAutoStatus(int status);
int pdLibPupSetStatus(int status);
int pdLibPupGetTrigger(int *outFlag);
int pdLibPupGetTriggerParam(SceUInt8 outParam[4]);
int pdLibPupSetMediaSd(int isSd);
int pdLibPupWaitStatus(int status, int timeoutSec);
int pdLibPupThreadInit(void);
int pdLibPupThreadStart(const void *param);
int pdLibPupThreadGetStatus(int *outStatus);
int pdLibPupThreadGetError(int *outErr, SceUInt32 *outDetail);
int pdLibPupThreadFinish(void);
int pdLibPupDispSetTitle(const char *title);
int pdLibPupDispStart(void);
int pdLibPupDispStop(void);
int pdLibPupDispTick(int tick);
int pdLibPupDispStep(int step, const char *msg);
int pdLibPupDispError(int errCode, const char *banner, SceUInt32 detail);
int pdLibPupDispMessage(const char *msg, const char *banner);
int pdLibPupCheckReady(void);
int pdLibPupPrepareArgs(int fileNo, SceUInt32 *outArgs, int isAuto);
int pdLibPupNotifyBeginResult(int result);
int pdLibPupGetRequestState(int *outState);
int pdLibPupGetCommandConfig(SceUInt8 outCfg[4]);
int pdLibPupSetMedia(int useSd0);
int pdLibUpdaterInit(void);
int pdLibUpdaterStartThread(const SceUInt32 *args);
int pdLibUpdaterStopThread(void);
int pdLibUpdaterGetStatus(int *outStatus);
int pdLibUpdaterGetResult(SceUInt32 *outErr, SceUInt32 *outDetail);
int pdLibUpdaterDispInit(void);
int pdLibUpdaterDispTerm(void);
int pdLibUpdaterDispSetTitle(const char *title);
int pdLibUpdaterDispProgress(int phase);
int pdLibUpdaterDispStep(int step, const char *msg);
int pdLibUpdaterDispError(SceUInt32 errCode, const char *banner, SceUInt32 detail);
int pdLibUpdaterDispBanner(const char *msg, const char *banner);
int pdLibPowerKeyLock(void);
int pdLibPowerKeyUnlock(void);
SceUInt32 pdLibGetHwModel(void);
int pdLibSysconCtrlLed(int ledId, int on, int opt);
int pdLibSetLedError(int errCode);
int pdLibCtrlDevReadBuffer(int port, int mode, SceCtrlData *pad, int count);
int sceUpdaterFinalize(int mode);

typedef struct PdVnzVipStartParam {
	SceInt32    mode;
	const char *filePath;
	void       *streamBuf;
	SceInt32    streamSize;
	void       *infoBuf;
	SceInt32    infoSize;
	SceInt32    width;
	SceInt32    height;
	SceInt32    refFrames;
	SceInt32    reserved;
} PdVnzVipStartParam;

int pdLibVnzVipInit(void);
int pdLibVnzVipTerm(void);
int pdLibVnzVipVideoStart(const PdVnzVipStartParam *param);
int pdLibVnzVipVideoStop(void);
int pdLibVnzVipDispOn(void);
int pdLibVnzVipDispOff(void);
int pdLibVnzVipGetFrame(void *dstBuf, SceSize size);
int pdLibVnzVipGetStartCount(void);
int pdLibVnzVipAudioStart(const void *param);
int pdLibVnzVipAudioStop(void);
int pdLibVnzVipStartDecode(const char *filePath, int codecType);
int pdLibVnzVipStopDecode(void);

/* PUP Updater extended API */
int pdLibPupUpdateInit(void);
int pdLibPupUpdateTrigger(void);
int pdLibPupUpdateGetError(int *outErr, int *outDetail);
int pdLibPupUpdateGetStatus(int *outStatus);
int pdLibPupUpdateSetTitle(const char *title);
void pdUpdaterDispSetVersion(const char *verStr);
void pdUpdaterDispSetTitle(const char *titleStr);
void pdUpdaterDispAppendPath(const char *pathStr);

/* =========================================================================
 * Statically Linked SDK Support Libs (src/lib/{fs_util,net,usbd,dbgfont,updater})
 * ========================================================================= */
SceUInt32 sceFsUtilDateTimeToFat(const SceDateTime *dt);
int       sceFsUtilFatFormat(const PdFatFormatParams *params);

int sceNetPrxStart(void);
int sceNetPrxStop(void);
int sceNetShowIfconfig(int ifIdx, void *outInfo, int n);
int sceNetGetSockInfo(int s, void *info, int n, int flags);
int pdLibVshNetGetSockFd(void);
SceUInt32 pdLibVshNetGetClientIp(void);
int pdLibIdStorageIncrementTryCount(int slotIdx);
int pdLibJigCmdHdmiCecPolling(SceUInt8 *prmBuf, SceUInt32 *prmLen);
int pdLibJigCmdPowerHibernateWithWait(SceUInt8 *prmBuf, SceUInt32 *prmLen);
int pdLibJigCmdFormatForShipmentOnly(SceUInt8 *prmBuf, SceUInt32 *prmLen);
int pdLibJigCmdCheckVshFiles(SceUInt8 *prmBuf, SceUInt32 *prmLen);
int pdLibJigCmdInvalidateMCEmu(SceUInt8 *prmBuf, SceUInt32 *prmLen);
int pdLibJigCmdGetManufacturesStatus(SceUInt8 *prmBuf, SceUInt32 *prmLen);
int pdLibJigCmdUsbGetDetStatus(SceUInt8 *prmBuf, SceUInt32 *prmLen);

typedef struct SceNetIfInfo {
	char      ifName[40];
	SceUInt32 ipAddr;
	SceUInt32 pad2C[7];
	SceUInt32 flags;
	SceUInt8  reserved[0x140 - 0x4C];
} SceNetIfInfo;

typedef struct SceNetSockInfo {
	SceUInt8  pad00[0x30];
	SceInt32  sendQueueLen;
	SceUInt8  pad34[0x6C - 0x34];
} SceNetSockInfo;
#define sceDbgFontTerm sceDbgFontExit
int vshLedSetModeWrapper(int led, int mode, const void *cfg);
int vshIoMountWrapper(int id, int arg1, int arg2);
int vshSysconGetHardwareInfoWrapper(SceUInt32 *outHwInfo);
int vshSysconGetManualChargeModeWrapper(SceUInt32 *outMode);
int vshSysconGetUsbDetStatusWrapper(SceUInt32 *outStatus);
int vshSysconGetManufacturesStatusWrapper(SceUInt32 *outStatus);
int sceSblUsGetSpkgInfoWrapper(int spkgType, void *outInfo);
int vshSblSsSetNvsDataWrapper(SceUInt32 offset, const void *buf, SceSize size);
int sceMotionDevGetEvaInfo(void *outInfo);
int sceNetConfigWlanDiagGetDeviceInfo(int id, void *outInfo);
int sceNetConfigWlanDiagGetGpio(int id, int pin, SceUInt32 *outVal);
int sceNetConfigWlanDiagSetGpio(int id, int pin, int val);
int pdInternalGetMotionDeviceInfo(SceUInt32 outInfo[11]);
int vshSblAimgrGetVisibleIdWrapper(SceUInt8 *outId);
int vshSblAimgrGetConsoleIdWrapper(SceUInt8 *outId);
int vshSblAimgrGetPscode2Wrapper(SceUInt8 *outPscode);
int vshSblSsGetNvsDataWrapper(SceUInt32 offset, void *buf, SceSize size);
int vshRtcSetCurrentTickWrapper(const SceRtcTick *tick);
int sceSblUsGetUpdateModeWrapper(SceUInt8 *outMode);
int sceIdpsCheck(const void *certData);

int pdInternalCommonCalcCrc16(const SceUInt8 *data, SceSize len);
SceUInt32 pdInternalCommonCalcCrc32(const SceUInt8 *data, SceSize len);
int pdInternalHexCharToVal(int ch);

#ifdef __cplusplus
}
#endif

#endif /* NGP_KERMIT_LIBPD_H */
