/*
 * scePdEtherModule (os0:kd/scePdEther.skprx, FW 3.650.011 reset image)
 *
 * Factory diagnostic Ethernet / Realtek USB-Ethernet bridge & PHY reset GPIO:
 *  - Wraps SceUsbEtherRtlForDriver register/EEPROM/MAC helpers for userland.
 *  - Controls Ethernet GPIO port 1 pin 2 via SceGpioForDriver.
 */

#include "pd_common.h"

/* Imported driver functions */
int sceGpioSetPortMode(int bus, int port, int mode);
int sceGpioPortSet(int bus, int port);
int sceGpioPortClear(int bus, int port);

int SceUsbEtherRtlForDriver_7473CB10(int a1, int a2, uint32_t *outVal);
int SceUsbEtherRtlForDriver_1E0E3E59(void);
int SceUsbEtherRtlForDriver_BAF95A47(const uint8_t *mac);

int module_start(SceSize arglen, const void *argp)
{
	return SCE_KERNEL_START_SUCCESS;
}

int ScePdEther_FE1CD724(int a1, int a2, uint32_t *userOut)
{
	SceUInt32 state = sceSyscallEnter();
	uint32_t val = 0;
	int ret;

	if (userOut != NULL) {
		ret = SceUsbEtherRtlForDriver_7473CB10(a1, a2, &val);
		if (ret >= 0)
			ret = sceKernelCopyToUser(userOut, &val, sizeof(val));
	} else {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdEther_95F6338D(void)
{
	SceUInt32 state = sceSyscallEnter();
	int ret = SceUsbEtherRtlForDriver_1E0E3E59();

	sceSyscallLeave(state);
	return ret;
}

int ScePdEther_78E3FC70(const void *userMac)
{
	SceUInt32 state = sceSyscallEnter();
	uint8_t mac[6];
	int ret;

	if (userMac != NULL) {
		ret = sceKernelCopyFromUser(mac, userMac, sizeof(mac));
		if (ret >= 0)
			ret = SceUsbEtherRtlForDriver_BAF95A47(mac);
	} else {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdEther_1C0A3D42(void)
{
	SceUInt32 state = sceSyscallEnter();
	int ret = sceGpioSetPortMode(1, 2, 0);

	sceSyscallLeave(state);
	return ret;
}

int ScePdEther_BBB6E7B7(int enable)
{
	SceUInt32 state = sceSyscallEnter();

	if (enable != 0)
		sceGpioPortSet(1, 2);
	else
		sceGpioPortClear(1, 2);

	sceSyscallLeave(state);
	return 0;
}
