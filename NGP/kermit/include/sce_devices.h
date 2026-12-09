#ifndef NGP_KERMIT_SCE_DEVICES_H
#define NGP_KERMIT_SCE_DEVICES_H

#include "kermit_types.h"
#include "sce_kernel.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Controller */
#define SCE_CTRL_SELECT     0x00000001
#define SCE_CTRL_L3         0x00000002
#define SCE_CTRL_R3         0x00000004
#define SCE_CTRL_START      0x00000008
#define SCE_CTRL_UP         0x00000010
#define SCE_CTRL_RIGHT      0x00000020
#define SCE_CTRL_DOWN       0x00000040
#define SCE_CTRL_LEFT       0x00000080
#define SCE_CTRL_LTRIGGER   0x00000100
#define SCE_CTRL_RTRIGGER   0x00000200
#define SCE_CTRL_L1         0x00000400
#define SCE_CTRL_R1         0x00000800
#define SCE_CTRL_TRIANGLE   0x00001000
#define SCE_CTRL_CIRCLE     0x00002000
#define SCE_CTRL_CROSS      0x00004000
#define SCE_CTRL_SQUARE     0x00008000
#define SCE_CTRL_PSBUTTON   0x00010000
#define SCE_CTRL_VOLUP      0x00100000
#define SCE_CTRL_VOLDOWN    0x00200000
#define SCE_CTRL_POWER      0x40000000

#define SCE_CTRL_MODE_DIGITAL      0
#define SCE_CTRL_MODE_ANALOG       1
#define SCE_CTRL_MODE_ANALOG_WIDE  2

typedef struct SceCtrlData {
	SceUInt64 timeStamp;
	SceUInt32 buttons;
	SceUInt8  lx;
	SceUInt8  ly;
	SceUInt8  rx;
	SceUInt8  ry;
	SceUInt8  up;
	SceUInt8  right;
	SceUInt8  down;
	SceUInt8  left;
	SceUInt8  lt;
	SceUInt8  rt;
	SceUInt8  l1;
	SceUInt8  r1;
	SceUInt8  triangle;
	SceUInt8  circle;
	SceUInt8  cross;
	SceUInt8  square;
	SceUInt8  reserved[4];
} SceCtrlData;

int sceCtrlSetSamplingMode(int mode);
int sceCtrlGetSamplingMode(int *pMode);
int sceCtrlPeekBufferPositive(int port, SceCtrlData *pad_data, int count);
int sceCtrlPeekBufferNegative(int port, SceCtrlData *pad_data, int count);
int sceCtrlReadBufferPositive(int port, SceCtrlData *pad_data, int count);
int sceCtrlReadBufferNegative(int port, SceCtrlData *pad_data, int count);

/* Touch */
#define SCE_TOUCH_PORT_FRONT 0
#define SCE_TOUCH_PORT_BACK  1
#define SCE_TOUCH_MAX_REPORT 8

typedef struct SceTouchPanelInfo {
	SceInt16  minAaX;
	SceInt16  minAaY;
	SceInt16  maxAaX;
	SceInt16  maxAaY;
	SceInt16  minDispX;
	SceInt16  minDispY;
	SceInt16  maxDispX;
	SceInt16  maxDispY;
	SceUInt8  minForce;
	SceUInt8  maxForce;
	SceUInt8  reserved[30];
} SceTouchPanelInfo;

typedef struct SceTouchReport {
	SceUInt8  id;
	SceUInt8  force;
	SceInt16  x;
	SceInt16  y;
	SceInt8   reserved[8];
	SceUInt16 info;
} SceTouchReport;

typedef struct SceTouchData {
	SceUInt64      timeStamp;
	SceUInt32      status;
	SceUInt32      reportNum;
	SceTouchReport report[SCE_TOUCH_MAX_REPORT];
} SceTouchData;

typedef struct SceTouchDeviceInfo {
	SceUInt16 vendorId;
	SceUInt16 firmwareRev;
	SceUInt16 configRev;
	SceUInt8  hwVersion;
	SceUInt8  vendorInfo;
} SceTouchDeviceInfo;

int sceTouchGetPanelInfo(SceUInt32 port, SceTouchPanelInfo *pPanelInfo);
int sceTouchGetDeviceInfo(SceUInt32 port, void *pInfo);
int sceTouchSetSamplingState(SceUInt32 port, SceUInt32 state);
int sceTouchGetSamplingState(SceUInt32 port, SceUInt32 *pState);
int sceTouchEnableTouchForce(SceUInt32 port);
int sceTouchDisableTouchForce(SceUInt32 port);
int sceTouchPeek(SceUInt32 port, SceTouchData *pData, SceUInt32 nBufs);
int sceTouchRead(SceUInt32 port, SceTouchData *pData, SceUInt32 nBufs);

/* Motion / MotionDev */
typedef struct SceMotionState {
	SceUInt32      timestamp;
	SceFVector3    acceleration;
	SceFVector3    angularVelocity;
	SceUInt8       reserve1[12];
	SceFQuaternion deviceQuat;
	SceFMatrix4    rotationMatrix;
	SceFMatrix4    nedMatrix;
	SceUInt8       reserve2[4];
	SceFVector3    basicOrientation;
	SceUInt64      hostTimestamp;
	SceUInt8       reserve3[36];
	SceUInt8       magnFieldStability;
	SceUInt8       dataInfo;
	SceUInt8       reserve4[2];
} SceMotionState;

int sceMotionStartSampling(void);
int sceMotionStopSampling(void);
int sceMotionGetState(SceMotionState *state);
int sceMotionGetBasicOrientation(SceFVector3 *basicOrientation);
int sceMotionReset(void);
int sceMotionMagnetometerOn(void);
int sceMotionMagnetometerOff(void);
int sceMotionGetMagnetometerState(void);
int sceMotionSetAngleThreshold(float angle);
int sceMotionSetDeadband(int deadband);
int sceMotionGetDeadband(void);
int sceMotionSetTiltCorrection(int tiltCorrection);
int sceMotionGetTiltCorrection(void);
int sceMotionSetGyroBiasCorrection(int setValue);
int sceMotionGetGyroBiasCorrection(void);

int sceMotionDevRead(void *buf, int count, SceUInt32 *info);
int sceMotionDevRead2(void *buf, int count);
int sceMotionDevSamplingStart(void);
int sceMotionDevSamplingStop(void);
int sceMotionDevMagnSamplingStart(void);
int sceMotionDevSetSamplingMode(SceUInt32 mode);
int sceMotionDevIsReady(void);
int sceMotionDevGetDeviceInfo(void *deviceInfo);
int sceMotionDevGetAccCalibData(void *buf);
int sceMotionDevGetGyroCalibData(void *buf);
int sceMotionDevGetGyroBias(void *buf);
int sceMotionDevGetCurrentMagnStabilityLevel(void);

/* Audio / AudioIn / Audiodec */
int sceAudioOutOpenPort(int type, int len, int freq, int mode);
int sceAudioOutReleasePort(int port);
int sceAudioOutOutput(int port, const void *buf);
int sceAudioOutSetVolume(int port, int flag, int *vol);
int sceAudioOutGetRestSample(int port);

int sceAudioInOpenPortForDiag(int portType, int grain, int freq, int param);
int sceAudioInReleasePort(int port);
int sceAudioInInput(int port, void *destPtr);

int sceAudiodecInitLibrary(SceUInt32 codecType, void *pInitParam);
int sceAudiodecTermLibrary(SceUInt32 codecType);
int sceAudiodecCreateDecoder(void *pCtrl, SceUInt32 codecType);
int sceAudiodecDeleteDecoder(void *pCtrl);
int sceAudiodecDecode(void *pCtrl);
int sceAudiodecGetInternalError(void *pCtrl, int *pInternalError);

/* Camera */
typedef struct SceCameraInfo {
	SceSize   size;
	SceUInt16 priority;
	SceUInt16 format;
	SceUInt16 resolution;
	SceUInt16 framerate;
	SceUInt16 width;
	SceUInt16 height;
	SceUInt16 range;
	SceUInt16 pad;
	SceSize   sizeIBase;
	SceSize   sizeUBase;
	SceSize   sizeVBase;
	void     *pIBase;
	void     *pUBase;
	void     *pVBase;
	SceUInt16 pitch;
	SceUInt16 buffer;
} SceCameraInfo;

typedef struct SceCameraRead {
	SceSize   size;
	int       mode;
	int       pad;
	int       status;
	SceUInt64 frame;
	SceUInt64 timestamp;
	SceSize   sizeIBase;
	SceSize   sizeUBase;
	SceSize   sizeVBase;
	void     *pIBase;
	void     *pUBase;
	void     *pVBase;
} SceCameraRead;

int sceCameraOpen(int devnum, SceCameraInfo *pInfo);
int sceCameraClose(int devnum);
int sceCameraStart(int devnum);
int sceCameraStop(int devnum);
int sceCameraRead(int devnum, SceCameraRead *pRead);
int sceCameraGetSaturation(int devnum, int *pLevel);
int sceCameraSetSaturation(int devnum, int level);
int sceCameraGetBrightness(int devnum, int *pLevel);
int sceCameraSetBrightness(int devnum, int level);
int sceCameraGetContrast(int devnum, int *pLevel);
int sceCameraSetContrast(int devnum, int level);
int sceCameraGetSharpnessOff(int devnum, int *pLevel);
int sceCameraSetSharpnessOff(int devnum, int level);
int sceCameraGetReverse(int devnum, int *pMode);
int sceCameraSetReverse(int devnum, int mode);
int sceCameraGetEffect(int devnum, int *pMode);
int sceCameraSetEffect(int devnum, int mode);
int sceCameraGetEV(int devnum, int *pLevel);
int sceCameraSetEV(int devnum, int level);
int sceCameraGetZoom(int devnum, int *pLevel);
int sceCameraSetZoom(int devnum, int level);
int sceCameraGetAntiFlicker(int devnum, int *pMode);
int sceCameraSetAntiFlicker(int devnum, int mode);
int sceCameraGetISO(int devnum, int *pMode);
int sceCameraSetISO(int devnum, int mode);
int sceCameraGetGain(int devnum, int *pMode);
int sceCameraSetGain(int devnum, int mode);
int sceCameraGetWhiteBalance(int devnum, int *pMode);
int sceCameraSetWhiteBalance(int devnum, int mode);
int sceCameraGetBacklight(int devnum, int *pMode);
int sceCameraSetBacklight(int devnum, int mode);
int sceCameraGetNightmode(int devnum, int *pMode);
int sceCameraSetNightmode(int devnum, int mode);
int sceCameraGetExposureCeiling(int devnum, int *pMode);
int sceCameraSetExposureCeiling(int devnum, int mode);
int sceCameraGetAutoControlHold(int devnum, int *pMode);
int sceCameraSetAutoControlHold(int devnum, int mode);
int sceCameraGetImageQuality(int devnum, int *pLevel);
int sceCameraSetImageQuality(int devnum, int level);
int sceCameraGetNoiseReduction(int devnum, int *pLevel);
int sceCameraSetNoiseReduction(int devnum, int level);
int SceCamera_99B5FB62(int devnum, int arg);

/* CodecEngine / Videodec / Videoenc */
SceUID sceCodecEngineOpenUnmapMemBlock(void *memBlock, SceUInt32 size);
int    sceCodecEngineCloseUnmapMemBlock(SceUID uid);
SceUInt32 sceCodecEngineAllocMemoryFromUnmapMemBlock(SceUID uid, SceUInt32 size, SceUInt32 alignment);
int    sceCodecEngineFreeMemoryFromUnmapMemBlock(SceUID uid, SceUInt32 vaddr);

int sceVideodecInitLibraryInternal(SceUInt32 codecType, const void *pInitInfo);
int sceVideodecTermLibrary(SceUInt32 codecType);
int sceAvcdecQueryDecoderMemSizeInternal(SceUInt32 codecType, const void *pDecoderInfo, void *pMemInfo);
int sceAvcdecCreateDecoderInternal(SceUInt32 codecType, void *pCtrl, const void *pDecoderInfo);
int sceAvcdecDeleteDecoder(void *pCtrl);
int sceAvcdecDecode(const void *pCtrl, const void *pAuInfo, void *pArrayPicture);
int sceAvcdecDecodeStop(const void *pCtrl, void *pArrayPicture);
int sceM4vdecQueryDecoderMemSizeInternal(SceUInt32 codecType, const void *pDecoderInfo, void *pMemInfo);
int sceM4vdecCreateDecoderInternal(SceUInt32 codecType, void *pCtrl, const void *pDecoderInfo);
int sceM4vdecDeleteDecoder(void *pCtrl);
int sceM4vdecDecode(const void *pCtrl, const void *pAuInfo, void *pArrayPicture);
int sceM4vdecDecodeStop(const void *pCtrl, void *pArrayPicture);

int sceVideoencQueryMemSize(SceUInt32 codecType, SceUInt32 opt, const void *pInitParam, SceUInt32 *pMemSize);
int sceVideoencInitLibraryWithUnmapMem(SceUInt32 codecType, const void *pUnmapMem, SceUInt32 opt, const void *pInitParam);
int sceVideoencTermLibrary(SceUInt32 codecType);
int sceAvcencQueryEncoderMemSize(SceUInt32 codecType, const void *pEncInfo, void *pMemInfo);
int sceAvcencCreateEncoder(SceUInt32 codecType, void *pCtrl, const void *pEncInfo);
int sceAvcencDeleteEncoder(void *pCtrl);
int sceAvcencSetAvailablePreset(SceUInt32 codecType, SceUInt32 preset);
int sceAvcencCsc(void *pDst, const void *pSrc);
int sceAvcencEncode(void *pCtrl, const void *pAu, void *pOut);
int sceAvcencEncodeStop(void *pCtrl, void *pOut);
int sceAvcencGetNalUnit(void *pCtrl, SceUInt32 idx, void *pNal);

/* Power / Wlan / Bt / Bbmc / Gps / Usb */
int scePowerRequestColdReset(void);
int scePowerRequestStandby(void);
int scePowerRequestSuspend(void);
int scePowerCancelRequest(void);
int scePowerSetConfigurationMode(int mode);
int scePowerGetBatteryLifePercent(void);

int sceWlanGetConfiguration(void);
int sceWlanSetConfiguration(int configVal);

int sceBtRegisterCallback(SceUID cb, int unused, int flags1, int flags2);
int sceBtUnregisterCallback(SceUID cb);
int sceBtReadEvent(void *events, int numEvents);
int sceBtGetConfiguration(void);
int sceBtSetConfiguration(int cfg);
int sceBtStartInquiry(void);
int sceBtStopInquiry(void);
int sceBtSetInquiryScan(int enable);
int sceBtSetInquiryResultForTest(void *buf);
int sceBtSetStatusForTest(int cmd, const void *buf, SceSize size);
int sceBtGetStatusForTest(int cmd, void *buf, SceSize size);
int sceBtGetDeviceName(SceUInt32 mac0, SceUInt32 mac1, char *name);
int sceBtGetRegisteredInfo(int device, int unk, void *info, SceSize size);
int sceBtDeleteRegisteredInfo(SceUInt32 mac0, SceUInt32 mac1);
int sceBtGetConnectingInfo(SceUInt32 mac0, SceUInt32 mac1);
int sceBtStartConnect(SceUInt32 mac0, SceUInt32 mac1);
int sceBtStartDisconnect(SceUInt32 mac0, SceUInt32 mac1);
int sceBtReplyPinCode(SceUInt32 mac0, SceUInt32 mac1, const void *pin, SceSize len);
int sceBtReplyUserConfirmation(SceUInt32 mac0, SceUInt32 mac1, int accept);

int sceBbmcTurnOn(SceUID subId);
int sceBbmcTurnOff(void);
int sceBbmcSetLPMMode(SceUID subId);
int sceBbmcGetDriverInfo(SceUID subId, void *info);
int sceBbmcGetFailureInfo(void *info);
int sceBbmcGetIdStorageFrom3GModule(void *buf, SceSize size);
int sceBbmcSubscribeFeatureId(int flag, SceUInt32 featureMask, SceUID cb);
int sceBbmcUnsubscribeFeature(SceUID subId);
int sceBbmcResumeSubscriberCallback(SceUID subId);
int sceBbmcClearEvent(SceUID subId, SceUInt32 mask);
int sceBbmcSetupGetValueStart(SceUID subId, int flag, int arg);
int sceBbmcSetupGetValueDone(SceUID subId, int flag, void *buf, SceSize size);
int sceBbmcUsbExtIfStart(void);
int sceBbmcUsbExtIfStop(void);
int sceBbmcUsbExtIfRead(void *buf, SceSize size);
int sceBbmcUsbExtIfWrite(const void *buf, SceSize size);

int _sceGpsOpen(void *arg);
int _sceGpsClose(void);
int _sceGpsStart(void);
int _sceGpsStop(void);
int _sceGpsGetData(void *data);
int _sceGpsGetState(void *state);
int _sceGpsGetDeviceInfo(void *info);
int _sceGpsSelectDevice(int dev);
int _sceGpsIsDevice(int dev);
int _sceGpsIoctl(int cmd, void *inbuf, SceSize inlen, void *outbuf, SceSize outlen);
int _sceGpsResumeCallback(void);

int sceUsbServAccessoryActivate(void);
int sceUsbServAccessoryDeactivate(void);
int SceUdcd_FCD876FB(int arg);

int SceUsbDevSerial_DAE5C362(int mode);
int SceUsbDevSerial_9F497D4E(void);
int SceUsbDevSerial_4437FF2D(const void *buf, SceSize len);
int SceUsbDevSerial_57FBB08C(void *buf, SceSize len);
int SceUsbDevSerial_6F2B3960(void);
int SceUsbDevSerial_918D359E(SceUInt32 cmd, void *arg, SceSize size);
int SceUsbDevSerial_C0FDECAF(void);
int SceUsbDevSerial_F0C3F3D4(void);

/* SceUsbdForUser */
int sceUsbdInit(SceUID *uid);
int sceUsbdEnd(SceUID uid);
int sceUsbdGetDeviceList(SceUID uid, SceSize num, void *list);
int sceUsbdGetDescriptorSize(SceUID uid, SceUInt32 devId);
int sceUsbdGetDescriptor(SceUID uid, SceUInt32 devId, void *buf, SceSize size);
int sceUsbdGetDeviceSpeed(SceUID uid, SceUInt32 devId, SceUInt32 *speed);
int sceUsbdRegisterLdd(SceUID uid, const char *name);
int sceUsbdRegisterCompositeLdd(SceUID uid, const char *name);
int sceUsbdUnregisterLdd(SceUID uid, const char *name);
int sceUsbdAttach(SceUID uid, SceUID driverId, SceUInt32 bus, SceUInt32 device);
int sceUsbdAttachCompositeLdd(SceUID uid, const void *param);
int sceUsbdOpenPipe(SceUID uid, const void *pipeParam);
int sceUsbdOpenDefaultPipe(SceUID uid, SceUInt32 devId);
int sceUsbdClosePipe(SceUID uid, SceUID pipeId);
int sceUsbdTransferData(SceUID uid, void *req);
int sceUsbdIsochTransferData(SceUID uid, SceUID pipeId, void *req);
int sceUsbdReceiveEvent(SceUID uid, void *ev);
int sceUsbdGetTransferStatus(SceUID uid, void *status);
int sceUsbdGetIsochTransferStatus(SceUID uid, void *status);

/* SceSbl* & SceVshBridge */
int sceSblPmMgrGetProductModeForUser(int *mode);
int sceSblPmMgrSetProductModeOffForUser(void);
int sceSblQafMgrIsAllowNonQAPup(int *allow);
int sceSblUtMgrReadUtoken(void *buf, SceSize size);
int sceSblUtMgrUpdateUtoken(const void *buf, SceSize size);

int sceSblUsGetUpdateMode(SceUInt8 *mode);
int sceSblUsSetUpdateMode(SceUInt32 mode);
int sceSblUsVerifyPup(const char *path);
int sceSblUsVerifyPupHeader(const void *hdr, SceSize size);
int sceSblUsVerifyPupSegment(const void *seg, SceSize size, int index);
int sceSblUsVerifyPupSegmentById(int id, const void *seg, SceSize size);
int sceSblUsVerifyPupWatermark(const void *wm, SceSize size);
int sceSblUsVerifyPupAdditionalSign(const void *sig, SceSize size);
int sceSblUsInspectSpackage(int spkgType, void *opt, int flags);
int sceSblUsGetSpkgInfo(int id, void *info);
int sceSblUsExtractSpackage(int spkgType, void *opt, int flags);
int sceSblUsGetExtractSpackage(int spkgType, int subId, void *opt);
int sceSblUsUpdateSpackage(int spkgType, void *opt, int flags);
int sceSblUsAllocateBuffer(SceSize size, void **buf);
int sceSblUsReleaseBuffer(void *buf);
int sceSblUsInformUpdateStarted(void);
int sceSblUsInformUpdateOngoing(int phase);
int sceSblUsInformUpdateFinished(void);
int sceSblUsPowerControl(int mode);
int sceSblUsGetStatus(int mode, int index, void *opt);
int sceSblUsCheckSystemIntegrity(void);
int sceSblUsGetApplicableVersion(SceUInt32 *ver);
int sceSblUsSetSwInfoInt(const char *key, int val);
int sceSblUsSetSwInfoStr(const char *key, const char *val);
int sceSblUsSetSwInfoBin(const char *key, const void *val, SceSize size);

int _vshIoMount(int id, const char *path, int permission, void *buf);
int vshIoUmount(int id, int force, int unk2, int unk3);
int sceMtpIfStopDriver(int flags);
int vshMemoryCardGetCardInsertState(void);
int vshRemovableMemoryGetCardInsertState(void);
int _vshLedSetMode(int led, int mode, const void *cfg);
int vshHdmiEnableCec(int enable);
int vshHdmiCecCmdForcedPollingMsg(void);
int vshPowerRequestHibernate(void);
int _vshRtcSetCurrentTick(const SceRtcTick *tick);
int _vshSblAimgrGetConsoleId(void *cid);
int _vshSblAimgrGetPscode(void *pscode);
int _vshSblAimgrGetPscode2(void *pscode);
int _vshSblAimgrGetVisibleId(void *vid);
int vshSblAimgrIsCEX(void);
int vshSblAimgrIsTool(void);
int vshSblAimgrIsTest(void);
int vshSblSsIsDevelopmentMode(void);
int vshSblPmMgrSetSdModeOff(void);
int _vshSblSsGetNvsData(SceUInt32 offset, void *buf, SceSize size, SceSize *outSize);
int _vshSblSsSetNvsData(SceUInt32 offset, const void *buf, SceSize size, SceSize *outSize);
int vshIdStorageLookup(SceUInt16 leaf, SceUInt32 offset, void *buf, SceSize size);
int vshIdStorageReadLeaf(SceUInt16 leaf, void *buf);
int vshIdStorageWriteLeaf(SceUInt16 leaf, const void *buf);
int vshIdStorageCreateLeaf(SceUInt16 leaf);
int vshIdStorageDeleteLeaf(SceUInt16 leaf);
int vshIdStorageUpdate(SceUInt16 leaf, SceUInt32 offset, const void *buf, SceSize size);
int vshIdStorageFlush(void);
int _vshSysconGetHardwareInfo(void *info);
int _vshSysconGetHardwareInfo2(void *info, SceSize *size);
int _vshSysconGetManualChargeMode(int *mode);
int _vshSysconGetManufacturesStatus(int *status);
int _vshSysconGetUsbDetStatus(int *status);
int vshSysconGetBatteryCalibData(int *vRam, int *vCal, int *cRam, int *cCal);
int vshSysconGetLogInfo(void *info);
int vshSysconLogStart(void);
int vshSysconLogStartWaiting(void);
int vshSysconIsMCEmuCapable(void);
int vshSysconEnableHibernateIO(int enable);
int vshSysconBeginConfigstorageTransaction(void);
int vshSysconCommitConfigstorageTransaction(void);
int vshSysconEndConfigstorageTransaction(void);
int vshSysconLoadConfigstorageScript(SceUInt32 offset, const void *buf, SceSize size);
int vshSysconVerifyConfigstorageScript(SceUInt32 offset, const void *buf, SceSize size);

/* SceNetPsForSyscalls */
int sceNetSyscallSocket(const char *name, int domain, int type, int protocol);
int sceNetSyscallClose(int s);
int sceNetSyscallBind(int s, const void *addr, SceUInt32 addrlen);
int sceNetSyscallConnect(int s, const void *addr, SceUInt32 addrlen);
int sceNetSyscallListen(int s, int backlog);
int sceNetSyscallAccept(int s, void *addr, SceUInt32 *addrlen);
int sceNetSyscallSendto(int s, const void *msg, SceUInt32 len, int flags, const void *to, SceUInt32 tolen);
int sceNetSyscallRecvfrom(int s, void *buf, SceUInt32 len, int flags, void *from, SceUInt32 *fromlen);
int sceNetSyscallSendmsg(int s, const void *msg, int flags);
int sceNetSyscallRecvmsg(int s, void *msg, int flags);
int sceNetSyscallShutdown(int s, int how);
int sceNetSyscallSetsockopt(int s, int level, int optname, const void *optval, SceUInt32 optlen);
int sceNetSyscallGetsockopt(int s, int level, int optname, void *optval, SceUInt32 *optlen);
int sceNetSyscallGetsockname(int s, void *name, SceUInt32 *namelen);
int sceNetSyscallGetpeername(int s, void *name, SceUInt32 *namelen);
int sceNetSyscallSocketAbort(int s, int flags);
int sceNetSyscallEpollCreate(const char *name, int flags);
int sceNetSyscallEpollCtl(int eid, int op, int id, void *ev);
int sceNetSyscallEpollWait(int eid, void *evs, int maxevents, int timeout);
int sceNetSyscallEpollClose(int eid);
int sceNetSyscallEpollAbort(int eid, int flags);
int sceNetSyscallControl(int if_index, int code, void *ptr, int len);
int sceNetSyscallGetIfList(void *list, int n);
int sceNetSyscallGetSockinfo(int s, void *info, int n, int flags);
int sceNetSyscallGetStatisticsInfo(void *info, int flags);
int sceNetSyscallIoctl(int s, SceUInt32 com, void *data);
int sceNetSyscallSysctl(int *name, SceUInt32 namelen, void *oldp, SceUInt32 *oldlenp, const void *newp, SceUInt32 newlen);
int sceNetSyscallDescriptorCreate(const char *name, int flags);
int sceNetSyscallDescriptorCtl(int id, int op, void *arg);
int sceNetSyscallDescriptorClose(int id);
int sceNetSyscallIcmConnect(int s, const void *addr, SceUInt32 addrlen);
int sceNetSyscallDumpCreate(const char *name, int len, int flags);
int sceNetSyscallDumpRead(int id, void *buf, int len, void *pflags);
int sceNetSyscallDumpClose(int id);
int sceNetSyscallDumpAbort(int id, int flags);

#ifdef __cplusplus
}
#endif

#endif /* NGP_KERMIT_SCE_DEVICES_H */
