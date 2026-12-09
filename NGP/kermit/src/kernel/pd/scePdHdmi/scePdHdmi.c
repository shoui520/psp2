/*
 * scePdHdmiModule (os0:kd/scePdHdmi.skprx, FW 3.650.011 reset image)
 *
 * Factory diagnostic HDMI & CEC bridge module wrapping SceHdmiForDriver.
 */

#include "pd_common.h"

/* Imported SceHdmiForDriver functions */
int SceHdmiForDriver_0686FBD6(int a1, int a2, int a3, int a4);
int SceHdmiForDriver_08AFFB03(int a1, int a2, int a3, int a4);
int sceHdmiCecCmdOneTouchPlay(int enable);
int SceHdmiForDriver_5A212BB3(const void *buf);
int SceHdmiForDriver_6D2D10D8(int a1, int a2, int a3, int a4);
int SceHdmiForDriver_7AD0F6C9(void *outData, SceUInt32 len, uint8_t *outStatus);
int SceHdmiForDriver_854EEB78(const void *buf);
int SceHdmiForDriver_F20529CC(int a1, int a2, int a3, int a4);
int SceHdmiForDriver_FF5546D8(int a1, int a2, int a3, int a4);

int module_start(SceSize arglen, const void *argp)
{
	return SCE_KERNEL_START_SUCCESS;
}

int ScePdHdmiForDriver_0F5CE6CD(const void *buf)
{
	if (buf == NULL)
		return SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	return SceHdmiForDriver_854EEB78(buf);
}

int ScePdHdmiForDriver_C15291ED(int a1, int a2, int a3, int a4)
{
	SceUInt32 state = sceSyscallEnter();
	int ret = SceHdmiForDriver_08AFFB03(a1, a2, a3, a4);

	sceSyscallLeave(state);
	return ret;
}

static int pdHdmiSendBlock(const void *buf)
{
	if (buf == NULL)
		return SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	return SceHdmiForDriver_5A212BB3(buf);
}

int ScePdHdmi_88EAB9B2(int a1, int a2, int a3, int a4)
{
	SceUInt32 state = sceSyscallEnter();
	int ret = SceHdmiForDriver_0686FBD6(a1, a2, a3, a4);

	sceSyscallLeave(state);
	return ret;
}

int ScePdHdmi_2203EBFE(int a1, int a2, int a3, int a4)
{
	SceUInt32 state = sceSyscallEnter();
	int ret = SceHdmiForDriver_F20529CC(a1, a2, a3, a4);

	sceSyscallLeave(state);
	return ret;
}

int ScePdHdmi_BFF0BA43(int a1, int a2, int a3, int a4)
{
	SceUInt32 state = sceSyscallEnter();
	int ret = SceHdmiForDriver_FF5546D8(a1, a2, a3, a4);

	sceSyscallLeave(state);
	return ret;
}

int ScePdHdmi_66E370C4(int a1, int a2, int a3, int a4)
{
	SceUInt32 state = sceSyscallEnter();
	int ret = SceHdmiForDriver_6D2D10D8(a1, a2, a3, a4);

	sceSyscallLeave(state);
	return ret;
}

int ScePdHdmi_D7EC4547(void)
{
	SceUInt32 state = sceSyscallEnter();
	int ret = sceHdmiCecCmdOneTouchPlay(1);

	sceSyscallLeave(state);
	return ret;
}

int ScePdHdmi_CB3A360C(const void *userBuf)
{
	SceUInt32 state = sceSyscallEnter();
	uint8_t kbuf[18];
	int ret;

	if (userBuf != NULL) {
		ret = sceKernelCopyFromUser(kbuf, userBuf, sizeof(kbuf));
		if (ret >= 0)
			ret = ScePdHdmiForDriver_0F5CE6CD(kbuf);
	} else {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdHdmi_C09E075B(const void *userBuf)
{
	SceUInt32 state = sceSyscallEnter();
	uint8_t kbuf[16];
	int ret;

	if (userBuf != NULL) {
		ret = sceKernelCopyFromUser(kbuf, userBuf, sizeof(kbuf));
		if (ret >= 0)
			ret = pdHdmiSendBlock(kbuf);
	} else {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdHdmi_4E59C99B(void *userData, SceUInt32 len, uint8_t *userStatus)
{
	SceUInt32 state = sceSyscallEnter();
	uint8_t data[5] = { 0, 0, 0, 0, 0 };
	uint8_t status = 0;
	int ret;

	if (userData != NULL && len > 4U && userStatus != NULL) {
		ret = SceHdmiForDriver_7AD0F6C9(data, len, &status);
		if (ret >= 0) {
			ret = sceKernelCopyToUser(userData, data, sizeof(data));
			if (ret >= 0)
				ret = sceKernelCopyToUser(userStatus, &status, sizeof(status));
		}
	} else {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	}

	sceSyscallLeave(state);
	return ret;
}
