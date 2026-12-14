/*
 * SceCtrl (os0:kd/bootimage/ctrl): its exports and the records they take.
 */
#pragma once

#include <scetypes.h>
#include <driver/ernie/syscon.h>
#include <kernel/sysmem/sysroot.h>
#include <kernel/acmgr.h>

/* SceCtrl / DS3 notification code (passed to SceCtrlForDriver_6E183B9B when slots are full) */
#define SCE_CTRL_ERROR_MAX_CONTROLLERS		(-2144075519)	/* 0x80340101 */

int SceCtrlForDriver_FF9D4DD4(uint32_t mask,
		void (*callback)(uint32_t, uint32_t, void *), void *arg,
		uint32_t *buttons);

/* Notify the registered BD remote callbacks (SceCtrlForDriver NID 6E183B9B). */
int SceCtrlForDriver_6E183B9B(int notification);	/* vitasdk: ksceCtrlNotifyCallBacks */

#include <ctrl.h>

/* a button beyond the SDK's (the PS button is SCE_CTRL_INTERCEPTED); vitasdk's name, no Sony name found */
#define SCE_CTRL_POWER		0x40000000	/* the power button */

/* a port's controller (vitasdk's names, no Sony name found) */
#define SCE_CTRL_TYPE_UNPAIRED	0
#define SCE_CTRL_TYPE_PHY	1	/* the built-in pad */
#define SCE_CTRL_TYPE_VIRT	2	/* the PS TV's virtual controller */
#define SCE_CTRL_TYPE_DS3	4
#define SCE_CTRL_TYPE_DS4	8

/* the controller types of the ports (vitasdk's name) */
typedef struct SceCtrlPortInfo {
	SceUInt8 port[5];		/* SCE_CTRL_TYPE_* */
	SceUInt8 reserved[11];
} SceCtrlPortInfo;

_Static_assert(sizeof(SceCtrlPortInfo) == 0x10, "SceCtrlPortInfo");

/* a vibration: the motors' strengths (vitasdk's name) */
typedef struct SceCtrlActuator {
	SceUInt8 small;
	SceUInt8 large;
	SceUInt8 reserved[6];
} SceCtrlActuator;

_Static_assert(sizeof(SceCtrlActuator) == 8, "SceCtrlActuator");

#include <driver/ctrl_sample.h>

#ifdef __cplusplus
extern "C" {
#endif

/*
 * A virtual controller driver (SceCtrlForDriver_18823EEA): it
 * takes the place of the built-in pads. The original read callback consumes
 * one native sample; the two entries vitasdk leaves unnamed follow their callers.
 */
typedef struct SceCtrlVirtualControllerDriver {
	int (*readButtons)(int port, struct ctrlNativeSample *sample);
	int (*setActuator)(int port, const SceCtrlActuator *pState);
	int (*getBatteryInfo)(int port, SceUInt8 *batt);
	int (*disconnect)(int port);
	int (*setTurnOffInterval)(int port);
	int (*getActiveControllerPort)(void);
	int (*changePortAssign)(int port1, int port2);
	int (*displayOff)(void);		/* SceCtrlForDriver_69E45836: power turned the display off */
	int (*getControllerPortInfo)(SceCtrlPortInfo *info);
	int (*setLightBar)(int port, SceUInt8 r, SceUInt8 g, SceUInt8 b);
	int (*resetLightBar)(int port);
	int (*foregroundChanged)(SceUID pid);	/* SceCtrlForDriver_B26C2231: a new foreground process */
	int (*singleControllerMode)(int port);
} SceCtrlVirtualControllerDriver;

_Static_assert(sizeof(SceCtrlVirtualControllerDriver) == 0x34, "SceCtrlVirtualControllerDriver");

/* vitasdk: ksceCtrlRegisterVirtualControllerDriver */
int SceCtrlForDriver_18823EEA(const SceCtrlVirtualControllerDriver *driver);
int _sceCtrlBdRemoconSendMergedNotify2(uint32_t buttons, uint32_t state,
				    int connected);
int SceCtrlForDriver_AA36F578(uint32_t connected);	/* vitasdk: ksceCtrlSetBdRemoconConnected */

/* vitasdk: ksceCtrlUpdateMaskForNonShell */
int SceCtrlForDriver_03777131(int clearMask, int setMask);
/* vitasdk: ksceCtrlSetAnalogEmulation */
int SceCtrlForDriver_06577FE8(unsigned int port, unsigned char slot, unsigned char userLx, unsigned char userLy, unsigned char userRx, unsigned char userRy, unsigned char kernelLx, unsigned char kernelLy, unsigned char kernelRx, unsigned char kernelRy, unsigned int duration);
int sceCtrlSetButtonIntercept(int intercept);
/* vitasdk: ksceCtrlSetIdleCancelKey */
int SceCtrlForDriver_0A679512(uint32_t key0, uint32_t key1, uint32_t key2, uint32_t key3);
/* vitasdk: ksceCtrlUpdateMaskForAll */
int SceCtrlForDriver_12C13A72(int clearMask, int setMask);
int sceCtrlGetSamplingMode(int *mode);
int sceCtrlPeekBufferNegative(int port, SceCtrlData *samples, int count);
/* vitasdk: ksceCtrlSetButtonEmulation */
int SceCtrlForDriver_1E750326(unsigned int port, unsigned char slot, unsigned int userButtons, unsigned int kernelButtons, unsigned int duration);
/* vitasdk: ksceCtrlGetIdleCancelKey */
int SceCtrlForDriver_30801AE9(uint32_t *key0, uint32_t *key1, uint32_t *key2, uint32_t *key3);
/* vitasdk: ksceCtrlSetIdleCancelThreshold */
int SceCtrlForDriver_345E74FD(int threshold0, int threshold1);
int SceCtrlForDriver_46ABDDE8(uint32_t *mask);	/* vitasdk: ksceCtrlGetMaskForAll */
int SceCtrlForDriver_4CCB2153(unsigned int index);
int SceCtrlForDriver_4D8FE670(uint32_t enabled);	/* vitasdk: ksceCtrlSetVibrationSetting */
int SceCtrlForDriver_53381364(int port1, int port2);	/* vitasdk: ksceCtrlChangePortAssign */
int SceCtrlForDriver_5B708A15(SceUID pid, int mode);
int SceCtrlForDriver_5B849B22(void);	/* vitasdk: ksceCtrlIsBdRemoconConnected */
int SceCtrlForDriver_69E45836(void);
int sceCtrlGetButtonIntercept(int *intercept);
int sceCtrlSetSamplingMode(int mode);
int sceCtrlReadBufferNegative(int port, SceCtrlData *samples, int count);
int sceCtrlReadBufferPositive(int port, SceCtrlData *samples, int count);
int SceCtrlForDriver_9DAB51C4(SceUID callback);	/* vitasdk: ksceCtrlUnregisterNotifyCallBack */
int sceCtrlSetRapidFire(int port, int index, const SceCtrlRapidFireRule *rule);
int SceCtrlForDriver_B25BD8FD(uint32_t *mask);	/* vitasdk: ksceCtrlGetMaskForNonShell */
int SceCtrlForDriver_B26C2231(SceUID pid);
/* vitasdk: ksceCtrlGetIdleCancelThreshold */
int SceCtrlForDriver_B9402CEF(int *threshold0, int *threshold1);
int SceCtrlForDriver_C8CE3E43(int enabled);
int SceCtrlForDriver_DA07E970(SceUID *pid);
int SceCtrlForDriver_E170883E(SceUID callback);	/* vitasdk: ksceCtrlRegisterNotifyCallBack */
int sceCtrlPeekBufferPositive(int port, SceCtrlData *samples, int count);
int sceCtrlClearRapidFire(int port, int index);
int SceCtrlForDriver_ED8F0129(int port);	/* vitasdk: ksceCtrlSetTurnOffInterval */
int sceCtrlGetControllerPortInfo(SceCtrlPortInfo *info);
int SceCtrlForDriver_FA88D837(void);	/* vitasdk: ksceCtrlGetActiveControllerPort */
int sceCtrlClearRapidFireForUser(int port, int index);
int sceCtrlDisconnect(int port);
int sceCtrlGetAnalogStickCheckMode(uint32_t *mode);
int sceCtrlGetAnalogStickCheckTarget(uint32_t *target);
int sceCtrlGetBatteryInfo(int port, uint8_t *battery);
int sceCtrlGetButtonInterceptForUser(int *intercept);
int sceCtrlGetControllerPortInfoForUser(SceCtrlPortInfo *info);
int sceCtrlGetProcessStatus(SceUID pid, int *status);
int sceCtrlGetSamplingModeForUser(int *mode);
int sceCtrlGetSamplingModeExt(int *mode);
int sceCtrlIsMultiControllerSupported(void);
int sceCtrlPeekBufferNegativeForUser(int port, SceCtrlData *samples, int count);
int sceCtrlPeekBufferNegative2(int port, SceCtrlData2 *samples, int count);
int sceCtrlPeekBufferPositiveForUser(int port, SceCtrlData *samples, int count);
int sceCtrlPeekBufferPositive2(int port, SceCtrlData2 *samples, int count);
int sceCtrlPeekBufferPositiveExt(int port, SceCtrlData *samples, int count);
int sceCtrlPeekBufferPositiveExt2(int port, SceCtrlData2 *samples, int count);
int sceCtrlReadBufferNegativeForUser(int port, SceCtrlData *samples, int count);
int sceCtrlReadBufferNegative2(int port, SceCtrlData2 *samples, int count);
int sceCtrlReadBufferPositiveForUser(int port, SceCtrlData *samples, int count);
int sceCtrlReadBufferPositive2(int port, SceCtrlData2 *samples, int count);
int sceCtrlReadBufferPositiveExt(int port, SceCtrlData *samples, int count);
int sceCtrlReadBufferPositiveExt2(int port, SceCtrlData2 *samples, int count);
int sceCtrlRegisterBdRMCCallback(SceUID callback);
int sceCtrlResetLightBar(int port);
int sceCtrlSetActuator(int port, const SceCtrlActuator *state);
int sceCtrlSetAnalogStickCheckMode(uint32_t mode);
int sceCtrlSetAnalogStickCheckTarget(uint32_t target);
int sceCtrlSetButtonInterceptForUser(int intercept);
int sceCtrlSetCtrlpCallback(int (*callback)(SceUInt32 port, struct ctrlNativeSample *sample,
					    int mode));
int sceCtrlSetLightBar(int port, uint8_t red, uint8_t green, uint8_t blue);
int sceCtrlSetRapidFireForUser(int port, int index, const SceCtrlRapidFireRule *rule);
int sceCtrlSetSamplingModeForUser(int mode);
int sceCtrlSetSamplingModeExt(int mode);
int sceCtrlSingleControllerMode(int port);
int sceCtrlUnregisterBdRMCCallback(SceUID callback);

#ifdef __cplusplus
}
#endif
