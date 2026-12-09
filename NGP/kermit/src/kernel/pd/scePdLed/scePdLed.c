/*
 * ScePdLed - Factory peripheral diagnostic LED kernel wrapper (3.65 reset image).
 * Self-contained NGP/kermit implementation.
 */

#include "pd_common.h"

#define SCE_LED_ERROR_INVALID_LED ((int)0x803F0140U)

typedef struct SceLedConfig {
	SceUInt32 data[5];
} SceLedConfig;

extern int sceLedSetMode(SceUInt32 led, int mode, const SceLedConfig *config);
extern int sceSysconCtrlLED(int led, int enable, int mode, int arg3);
extern int SceSysconForDriver_6F586D1A(int arg0, int arg1, int arg2, int arg3);
extern int SceSysconForDriver_BF5CDB61(int cmd, void *buf, SceSize size);
extern int SceSysconForDriver_4E0EB57B(int cmd, const void *buf, SceSize size);

int module_start(SceSize argc, const void *args)
{
	return SCE_KERNEL_START_SUCCESS;
}

int ScePdLed_87530BF0(SceUInt32 led, int mode, const SceLedConfig *userConfig)
{
	SceUInt32 state = sceSyscallEnter();
	SceLedConfig config;
	const SceLedConfig *configPtr = NULL;
	int res;

	if (led > 15U) {
		res = SCE_LED_ERROR_INVALID_LED;
	} else {
		res = 0;
		if (userConfig != NULL) {
			res = sceKernelCopyFromUser(&config, userConfig, sizeof(config));
			if (res >= 0)
				configPtr = &config;
		}
		if (res >= 0)
			res = sceLedSetMode(led, mode, configPtr);
	}

	sceSyscallLeave(state);
	return res;
}

int ScePdLed_998D0253(int led, int enable, int mode, int arg3)
{
	SceUInt32 state = sceSyscallEnter();
	int res = sceSysconCtrlLED(led, enable, mode, arg3);

	sceSyscallLeave(state);
	return res;
}

int ScePdLed_8C4ECB19(int arg0, int arg1, int arg2, int arg3)
{
	SceUInt32 state = sceSyscallEnter();
	int res = SceSysconForDriver_6F586D1A(arg0, arg1, arg2, arg3);

	sceSyscallLeave(state);
	return res;
}

int ScePdLed_F29A00AC(int cmd, void *userBuf, SceUInt32 size)
{
	SceUInt32 state = sceSyscallEnter();
	SceUInt8 buf[32];
	int res;

	if (size > sizeof(buf) || (SceUInt32)(cmd - 50) > 77U) {
		res = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		__builtin_memset(buf, 0, sizeof(buf));
		res = SceSysconForDriver_BF5CDB61(cmd, buf, size);
		if (res >= 0)
			res = sceKernelCopyToUser(userBuf, buf, size);
	}

	sceSyscallLeave(state);
	return res;
}

int ScePdLed_AB33FFDA(int cmd, const void *userBuf, SceUInt32 size)
{
	SceUInt32 state = sceSyscallEnter();
	SceUInt8 buf[32];
	int res;

	if (size > sizeof(buf) || (SceUInt32)(cmd - 50) > 77U) {
		res = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	} else {
		__builtin_memset(buf, 0, sizeof(buf));
		res = sceKernelCopyFromUser(buf, userBuf, size);
		if (res >= 0)
			res = SceSysconForDriver_4E0EB57B(cmd, buf, size);
	}

	sceSyscallLeave(state);
	return res;
}
