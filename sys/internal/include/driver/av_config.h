/* SceAVConfig's driver interface. */
#pragma once

#include <scetypes.h>
#include <driver/hdmi.h>

#ifdef __cplusplus
extern "C" {
#endif

/* SceAVConfig errors (0x803a01xx; no SDK header names them) */
#define SCE_AVCONFIG_ERROR_INVALID_PARAM	(-2143682303)	/* 0x803a0101 */
#define SCE_AVCONFIG_ERROR_COPY_FAILED		(-2143682302)	/* 0x803a0102 */
#define SCE_AVCONFIG_ERROR_OUT_OF_RANGE		(-2143682301)	/* 0x803a0103 */
#define SCE_AVCONFIG_ERROR_INVALID_VOLUME	(-2143682299)	/* 0x803a0105 */
#define SCE_AVCONFIG_ERROR_HDMI_UNAVAILABLE	(-2143682297)	/* 0x803a0107 */
#define SCE_AVCONFIG_ERROR_NOT_SUPPORTED	(-2143682295)	/* 0x803a0109 */
#define SCE_AVCONFIG_ERROR_NO_MONITOR_INFO	(-2143682294)	/* 0x803a010a */

/*
 * Display requests: a sound-exclusive application asks for the display at a
 * priority (index); its callers pass a fifth argument, which is not read.
 */
int SceAVConfigForDriver_2A2E9042(unsigned int index, unsigned int enabled,
		unsigned int mode, int blanked, int reserved);
int SceAVConfigForDriver_3817CDA1(unsigned int index, unsigned int enabled,
		unsigned int mode);
int SceAVConfigForDriver_91792D6F(unsigned int index);

/* the audio devices connected (a syscall SceAVConfig's user library passes on) */
int sceAVConfigGetConnectedAudioDevice(SceUInt32 *devices);

/* the auto suspend time while an application of the boot runs, and its reset (the shell's) */
int sceAVConfigSetAutoSuspend2(unsigned int interval);
int sceAVConfigClearAutoSuspend2(void);

/*
 * the volume (0 to 30), as the shell's volume keys change it: the output's controls (device: 0
 * none, 1 the speaker or headphones, 2 and 3 Bluetooth (3: the headset's own keys), 4 HDMI;
 * fixed: the volume cannot change; avls: the volume limited), the Bluetooth device's volume, a
 * key passed to the headset (0 released, 1 up, 2 down), the mute, the volume written to the
 * registry, and the callback told of a change (names ours)
 */
int sceAVConfigGetVolCtrlEnable(int *device, int *fixed, int *avls);
int sceAVConfigGetSystemVol(int *volume);
int sceAVConfigSetSystemVol(int volume);
int sceAVConfigWriteRegSystemVol(int volume);
int sceAVConfigGetBtVol(int *device, int *volume);
int sceAVConfigSendVolKey(int key);
/* the master volume set, read, and written to the registry */
int sceAVConfigSetMasterVol(unsigned int volume);
int sceAVConfigGetMasterVol(int *volume);
int sceAVConfigWriteMasterVol(void);
int sceAVConfigMuteOn(void);
int sceAVConfigRegisterCallback(SceUID callback, unsigned int events);
int sceAVConfigUnRegisterCallback(void);

/* the display's brightness, its maximum, the display turned on, and the auto suspend */
int sceAVConfigGetDisplayMaxBrightness(unsigned int *brightness);

/* the connected HDMI monitor: its EDID's product bytes and name, and the video formats it takes */
typedef struct AvConfigMonitorInfo {
	SceSize size;
	SceUInt8 productId[10];
	SceUInt8 blockCount;
	char monitorName[13];
	SceUInt8 reserved[3];
	SceUInt8 padding;
	struct {
		SceUInt32 supported;
		SceUInt32 reserved;
	} videoFormats[4];
} AvConfigMonitorInfo;

#ifndef __cplusplus
_Static_assert(sizeof(AvConfigMonitorInfo) == 64, "monitor information size");
_Static_assert(__builtin_offsetof(AvConfigMonitorInfo, videoFormats) == 32,
	       "monitor video formats");
#endif

int sceAVConfigHdmiGetMonitorInfo(AvConfigMonitorInfo *info);
int sceAVConfigHdmiGetCecInfo(CecStatistics *statistics);
int sceAVConfigHdmiClearCecInfo(void);
int sceAVConfigSetDisplayBrightness(unsigned int brightness);
int sceAVConfigDisplayOn(void);
int sceAVConfigSetAutoSuspend(unsigned int interval);

#ifdef __cplusplus
}
#endif
