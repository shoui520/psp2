/*
 * ScePdAudioModule (os0:kd/scePdAudio.skprx, FW 3.650.011 reset image)
 *
 * Factory diagnostic audio & codec bridge wrapping SceAudioForDriver,
 * SceCodecForDriver, SceI2cForDriver, and SceSysconForDriver.
 */

#include "pd_common.h"

typedef struct ScePdCodecReg {
	uint16_t reg;
	uint16_t val;
} ScePdCodecReg;

/* Imported driver functions */
int SceCodecForDriver_23BF8884(uint16_t reg, uint16_t val);
int SceCodecForDriver_4FA36937(uint16_t reg);
int SceCodecForDriver_762BF716(int mask);
int SceCodecForDriver_8932F886(SceUInt32 vol);
int SceCodecForDriver_C1DB7BAF(int mode);
int SceCodecForDriver_CCDE1B04(int a1, int a2, int a3, int a4);
int SceCodecForDriver_CF398D8A(void);
int SceCodecForDriver_E483B663(int a1, int a2, int a3, int a4);

int SceAudioForDriver_134C96C1(int freq);
int SceAudioForDriver_28B3AF10(int a1, int a2, int a3, int freq);
int SceAudioForDriver_75915003(int a1, int a2, int a3, int a4);
int SceAudioForDriver_7E0E1331(int a1, int a2, int a3, int a4);
int SceAudioForDriver_A8C38998(int a1, int a2, int a3, int a4);
int SceAudioForDriver_AC9383D0(int a1, SceUInt32 a2);

int sceI2cMasterTransmit(int bus, int addr, const void *buf, SceSize size);
int SceSysconForDriver_965C68C3(uint8_t *outBuf);

int module_start(SceSize arglen, const void *argp)
{
	return SCE_KERNEL_START_SUCCESS;
}

int ScePdAudio_E8F72377(int a1, SceUInt32 a2)
{
	SceUInt32 state = sceSyscallEnter();
	int ret;

	if (a2 > 1U)
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	else
		ret = SceAudioForDriver_AC9383D0(a1, a2);

	sceSyscallLeave(state);
	return ret;
}

int ScePdAudio_497AECC3(int a1, int a2, int a3, int a4)
{
	SceUInt32 state = sceSyscallEnter();
	int ret = SceAudioForDriver_75915003(a1, a2, a3, a4);

	sceSyscallLeave(state);
	return ret;
}

int ScePdAudio_4AAEAC25(int a1, int a2, int a3, int freq)
{
	SceUInt32 state = sceSyscallEnter();
	int ret;

	if (freq == 44100 || freq == 48000) {
		ret = SceAudioForDriver_134C96C1(freq);
		if (ret >= 0)
			ret = SceAudioForDriver_28B3AF10(a1, a2, a3, freq);
	} else {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdAudio_CEDAF82B(int flags)
{
	SceUInt32 state = sceSyscallEnter();
	int mask = 0;
	int ret;

	if ((flags & 1) != 0)
		mask |= 0x0100;
	if ((flags & 2) != 0)
		mask |= 0x1000;
	if ((flags & 4) != 0)
		mask |= 0x0400;

	ret = SceCodecForDriver_762BF716(mask);
	sceSyscallLeave(state);
	return ret;
}

int ScePdAudio_999FAF7E(SceUInt32 vol)
{
	SceUInt32 state = sceSyscallEnter();
	int ret;

	if (vol > 0x1EU)
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	else
		ret = SceCodecForDriver_8932F886(vol);

	sceSyscallLeave(state);
	return ret;
}

int ScePdAudio_F802726E(int mode)
{
	SceUInt32 state = sceSyscallEnter();
	int ret;

	switch (mode) {
	case 0:
		ret = SceCodecForDriver_C1DB7BAF(0);
		break;
	case 1:
		ret = SceCodecForDriver_C1DB7BAF(1);
		break;
	case 2:
		ret = SceCodecForDriver_C1DB7BAF(2);
		break;
	case 3:
		ret = SceCodecForDriver_C1DB7BAF(-1);
		break;
	default:
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
		break;
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdAudio_EE7A5A3A(int a1, int a2, int a3, int a4)
{
	SceUInt32 state = sceSyscallEnter();
	int ret = SceCodecForDriver_CCDE1B04(a1, a2, a3, a4);

	sceSyscallLeave(state);
	return ret;
}

static int pdAudioReadCodecReg(ScePdCodecReg *reg)
{
	int ret;

	if (reg == NULL)
		return SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	ret = SceCodecForDriver_4FA36937(reg->reg);
	if (ret < 0)
		return ret;
	reg->val = (uint16_t)ret;
	return 0;
}

static int pdAudioWriteCodecReg(const ScePdCodecReg *reg)
{
	if (reg == NULL)
		return SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	return SceCodecForDriver_23BF8884(reg->reg, reg->val);
}

static int pdAudioTransmitCodecI2c(const uint8_t *buf, SceUInt32 len)
{
	uint8_t sysconInfo[20];
	int ret;
	int addr;

	if (buf == NULL || len > 0x12U)
		return SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	ret = SceSysconForDriver_965C68C3(sysconInfo);
	if (ret < 0)
		return ret;
	addr = ((sysconInfo[0] & 0x40U) != 0U) ? 0x66 : 0x34;
	return sceI2cMasterTransmit(0, addr, buf, len);
}

int ScePdAudio_9A2A0EB5(void)
{
	SceUInt32 state = sceSyscallEnter();
	int ret = SceCodecForDriver_CF398D8A();

	if (ret >= 0)
		ret = (ret == 0) ? 1 : 0;

	sceSyscallLeave(state);
	return ret;
}

int ScePdAudio_146F4950(int a1, int a2, int a3, int a4)
{
	SceUInt32 state = sceSyscallEnter();
	int ret = SceCodecForDriver_E483B663(a1, a2, a3, a4);

	sceSyscallLeave(state);
	return ret;
}

int ScePdAudio_842BE82E(int a1, int a2, int a3, int a4)
{
	SceUInt32 state = sceSyscallEnter();
	int ret = SceAudioForDriver_A8C38998(a1, a2, a3, a4);

	sceSyscallLeave(state);
	return ret;
}

int ScePdAudio_553B7F6D(int a1, int a2, int a3, int a4)
{
	SceUInt32 state = sceSyscallEnter();
	int ret = SceAudioForDriver_7E0E1331(a1, a2, a3, a4);

	sceSyscallLeave(state);
	return ret;
}

int ScePdAudio_09A66DCB(ScePdCodecReg *userReg)
{
	SceUInt32 state = sceSyscallEnter();
	ScePdCodecReg reg;
	int ret;

	if (userReg != NULL) {
		ret = sceKernelCopyFromUser(&reg, userReg, sizeof(reg));
		if (ret >= 0) {
			ret = pdAudioReadCodecReg(&reg);
			if (ret >= 0)
				ret = sceKernelCopyToUser(userReg, &reg, sizeof(reg));
		}
	} else {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdAudio_FFF8A76A(const ScePdCodecReg *userReg)
{
	SceUInt32 state = sceSyscallEnter();
	ScePdCodecReg reg;
	int ret;

	if (userReg != NULL) {
		ret = sceKernelCopyFromUser(&reg, userReg, sizeof(reg));
		if (ret >= 0)
			ret = pdAudioWriteCodecReg(&reg);
	} else {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdAudio_BCB5CA88(const void *userBuf, SceUInt32 len)
{
	SceUInt32 state = sceSyscallEnter();
	uint8_t kbuf[20];
	int ret;

	if (userBuf != NULL && len <= 0x12U) {
		ret = sceKernelCopyFromUser(kbuf, userBuf, len);
		if (ret >= 0)
			ret = pdAudioTransmitCodecI2c(kbuf, len);
	} else {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	}

	sceSyscallLeave(state);
	return ret;
}
