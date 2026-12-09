/*
 * scePdMsifModule (os0:kd/scePdMsif.skprx, FW 3.650.011 reset image)
 *
 * Factory diagnostic Memory Stick Interface (MSIF) bridge wrapping
 * SceMsifForDriver and ScePervasiveForDriver.
 */

#include "pd_common.h"

/* Imported driver functions */
int sceMsifSwReset(void);
int SceMsifForDriver_58654AA3(SceUInt32 sector, void *buf, uint16_t count);
int sceMsifWriteSector(SceUInt32 sector, const void *buf, uint16_t count);
int sceMsifFormat(int flags);
int SceMsifForDriver_D0307849(void *infoOut);
int SceMsifForDriver_855E1E38(int a1, int a2, int a3, int a4);
int ScePervasiveForDriver_551EEE82(int a1, int a2, int a3, int a4);

int module_start(SceSize arglen, const void *argp)
{
	return SCE_KERNEL_START_SUCCESS;
}

int ScePdMsif_37362DC5(void)
{
	SceUInt32 state = sceSyscallEnter();
	int ret = sceMsifSwReset();

	sceSyscallLeave(state);
	return ret;
}

int ScePdMsif_4B0B6ECB(SceUInt32 sector, void *userBuf, SceUInt32 count)
{
	SceUInt32 state = sceSyscallEnter();
	int byteLen = (int)(count << 9);
	int ret;

	if (userBuf == NULL || byteLen < 0 || count >= 0x10000U) {
		ret = SCE_ERROR_ERRNO_EINVAL;
	} else {
		SceSize mapSize = scePdUserMapSize(byteLen);
		void *kbase = NULL;
		SceSize mapped = 0;
		SceUInt32 off = 0;
		SceUID uid;

		uid = sceKernelUserMap("ScePdMsifReadSector", 2, userBuf, mapSize,
				       &kbase, &mapped, &off);
		if (uid >= 0) {
			ret = SceMsifForDriver_58654AA3(sector, (uint8_t *)kbase + off,
							(uint16_t)count);
			sceKernelUserUnmap(uid, userBuf, mapSize);
		} else {
			ret = uid;
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdMsif_33BD957D(SceUInt32 sector, const void *userBuf, SceUInt32 count)
{
	SceUInt32 state = sceSyscallEnter();
	int byteLen = (int)(count << 9);
	int ret;

	if (userBuf == NULL || byteLen < 0 || count >= 0x10000U) {
		ret = SCE_ERROR_ERRNO_EINVAL;
	} else {
		SceSize mapSize = scePdUserMapSize(byteLen);
		void *kbase = NULL;
		SceSize mapped = 0;
		SceUInt32 off = 0;
		SceUID uid;

		uid = sceKernelUserMap("ScePdMsifWriteSector", 2, userBuf, mapSize,
				       &kbase, &mapped, &off);
		if (uid >= 0) {
			ret = sceMsifWriteSector(sector, (const uint8_t *)kbase + off,
						 (uint16_t)count);
			sceKernelUserUnmap(uid, userBuf, mapSize);
		} else {
			ret = uid;
		}
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdMsif_7AC7E8ED(void)
{
	SceUInt32 state = sceSyscallEnter();
	int ret = sceMsifFormat(0);

	sceSyscallLeave(state);
	return ret;
}

int ScePdMsif_D1FA6BDE(void *userInfo)
{
	SceUInt32 state = sceSyscallEnter();
	uint8_t info[64];
	int ret;

	if (userInfo != NULL) {
		ret = SceMsifForDriver_D0307849(info);
		if (ret >= 0)
			ret = sceKernelCopyToUser(userInfo, info, sizeof(info));
	} else {
		ret = SCE_ERROR_ERRNO_EINVAL;
	}

	sceSyscallLeave(state);
	return ret;
}

int ScePdMsif_62036254(int a1, int a2, int a3, int a4)
{
	SceUInt32 state = sceSyscallEnter();
	int ret = ScePervasiveForDriver_551EEE82(a1, a2, a3, a4);

	sceSyscallLeave(state);
	return ret;
}

int ScePdMsif_F1FC8EFA(int a1, int a2, int a3, int a4)
{
	SceUInt32 state = sceSyscallEnter();
	int ret = SceMsifForDriver_855E1E38(a1, a2, a3, a4);

	sceSyscallLeave(state);
	return ret;
}
