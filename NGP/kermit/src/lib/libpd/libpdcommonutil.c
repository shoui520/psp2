/*
 * NGP/kermit/src/lib/libpd/libpdcommonutil.c
 *
 * Common factory utilities: hardware type detection, power lock management,
 * Micro-USB and suspend/resume callback dispatchers, screen capture thread,
 * filelist writer, eMMC / userext formatting, and IDStorage leaf permissions.
 */

#include "libpd.h"

#define MAX_CALLBACK_SLOTS          5
#define SCREEN_CAP_BUF_SIZE         0x200000u
#define FORMAT_WORK_BUF_SIZE        0x40000u
#define FORMAT_WORK_BUF_ALIGN       4096u
#define PD_ERR_NO_MEM_EMMC          ((int)0x800F000C)
#define PD_ERR_UNKNOWN_PART         ((int)0x800F0016)

typedef struct UmountEntry {
	const char *mountName;
	SceUInt32   mountId;
	int         force;
	int         flag2;
	int         flag3;
} UmountEntry;

typedef struct EmmcPartSpec {
	SceUInt8  partId;
	SceUInt8  partType;
	SceUInt8  activeFlag;
	SceUInt32 clusterSize;
	SceUInt8  formatNormal;
	SceUInt8  skipIfMissing;
	SceUInt8  formatMode1;
} EmmcPartSpec;

static const UmountEntry s_umountTable[] = {
	{ "vs0", 0x300u, 1, 0, 0 },
	{ "vd0", 0x400u, 1, 0, 0 },
	{ "tm0", 0x500u, 1, 0, 0 },
	{ "ur0", 0x600u, 1, 0, 0 },
	{ "ud0", 0x700u, 1, 0, 0 },
	{ "sa0", 0xB00u, 1, 0, 0 },
	{ "pd0", 0xC00u, 1, 0, 0 },
};

static const EmmcPartSpec s_emmcParts[] = {
	{ 0x01, 0xDA, 0, 0x0000u, 0, 0, 0 }, /* idstor  */
	{ 0x02, 0xDA, 1, 0x0000u, 0, 0, 0 }, /* sloader act */
	{ 0x02, 0xDA, 0, 0x0000u, 0, 0, 0 }, /* sloader ina */
	{ 0x03, 0x06, 1, 0x1000u, 0, 0, 0 }, /* os act  */
	{ 0x03, 0x06, 0, 0x1000u, 0, 0, 0 }, /* os ina  */
	{ 0x0C, 0x06, 0, 0x4000u, 0, 0, 0 }, /* sysdata */
	{ 0x06, 0x06, 0, 0x1000u, 1, 0, 1 }, /* vtrm    */
	{ 0x04, 0x06, 0, 0x1000u, 1, 0, 0 }, /* vsh     */
	{ 0x05, 0x06, 0, 0x1000u, 1, 0, 1 }, /* vshdata */
	{ 0x0B, 0x06, 0, 0x4000u, 1, 0, 1 }, /* updater */
	{ 0x0E, 0x07, 0, 0x4000u, 0, 0, 0 }, /* pidata  */
	{ 0x07, 0x07, 0, 0x8000u, 1, 0, 1 }, /* user    */
	{ 0x08, 0x07, 0, 0x8000u, 0, 1, 0 }, /* userext */
};

static SceUInt32 s_hwType = 0;
static int       s_powerLocked = 0;
static int       s_usePdPowerLock = 0;
static SceUID    s_commonMutex = -1;

static SceUID s_microUsbThread = -1;
static SceUID s_microUsbEvent = -1;
static SceUID s_microUsbCallbacks[MAX_CALLBACK_SLOTS] = { -1, -1, -1, -1, -1 };

static SceUID s_susResThread = -1;
static SceUID s_susResCallbacks[MAX_CALLBACK_SLOTS] = { -1, -1, -1, -1, -1 };

static SceUID s_screenCapThread = -1;
static SceUID s_screenCapEvent = -1;
static SceUID s_screenCapMemUid = -1;
static void  *s_screenCapMemBase = SCE_NULL;
static char   s_screenCapPrefix[64];

static int micro_usb_monitor_thread(SceSize args, void *argp)
{
	int lastState = 0;
	int curState = 0;
	SceUInt outBits = 0;
	int ret;

	(void)args;
	(void)argp;

	ret = ScePdSyscon_96F943D0(&curState);
	if (ret < 0)
		PD_LOG_ERR("libpdcommonutil.c", 673, "scePdSysconGetMicroUsbInfo(), ret=0x%08x\n", ret);

	for (;;) {
		int uartBusy = ScePdUart_7041E9BB();
		if (curState != lastState && uartBusy != 1) {
			int i;
			for (i = 0; i < MAX_CALLBACK_SLOTS; ++i) {
				if (s_microUsbCallbacks[i] == -1)
					break;
				sceKernelNotifyCallback(s_microUsbCallbacks[i], curState);
			}
			lastState = curState;
		}

		ret = sceKernelPollEventFlag(s_microUsbEvent, 1u,
		                             SCE_KERNEL_EVF_WAITMODE_OR | SCE_KERNEL_EVF_WAITMODE_CLEAR_PAT,
		                             &outBits);
		if (ret == 0 && (outBits & 1u) != 0)
			return sceKernelExitThread(0);
		if (ret < 0 && ret != SCE_PD_ERROR_EVF_COND)
			PD_LOG_ERR("libpdcommonutil.c", 706, "sceKernelPollEventFlag() ret=0x%x\n", ret);

		sceKernelDelayThread(1000);
		ret = ScePdSyscon_96F943D0(&curState);
		if (ret < 0)
			PD_LOG_ERR("libpdcommonutil.c", 673, "scePdSysconGetMicroUsbInfo(), ret=0x%08x\n", ret);
	}
}

static int sus_res_monitor_thread(SceSize args, void *argp)
{
	int lastWakeup = 0;
	(void)args;
	(void)argp;

	for (;;) {
		int wakeup = 0;
		int ret = ScePdPower_6F214E15(&wakeup);
		if (ret >= 0 && wakeup != lastWakeup) {
			int i;
			for (i = 0; i < MAX_CALLBACK_SLOTS; ++i) {
				if (s_susResCallbacks[i] == -1)
					break;
				sceKernelNotifyCallback(s_susResCallbacks[i], wakeup);
			}
			lastWakeup = wakeup;
		}
		sceKernelDelayThreadCB(100000);
	}
	return 0;
}

static int screen_capture_thread(SceSize args, void *argp)
{
	SceUInt outBits = 0;
	int capIndex = 0;
	(void)args;
	(void)argp;

	for (;;) {
		int ret = sceKernelPollEventFlag(s_screenCapEvent, 1u,
		                                 SCE_KERNEL_EVF_WAITMODE_OR | SCE_KERNEL_EVF_WAITMODE_CLEAR_PAT,
		                                 &outBits);
		if (ret == 0 && (outBits & 1u) != 0)
			break;

		SceCtrlData pad;
		memset(&pad, 0, sizeof(pad));
		if (sceCtrlPeekBufferPositive(0, &pad, 1) >= 0) {
			if ((pad.buttons & (SCE_CTRL_PSBUTTON | SCE_CTRL_START)) ==
			    (SCE_CTRL_PSBUTTON | SCE_CTRL_START)) {
				SceDisplayFrameBuf fb;
				memset(&fb, 0, sizeof(fb));
				fb.size = sizeof(fb);
				if (sceDisplayGetFrameBuf(&fb, SCE_DISPLAY_SETBUF_IMMEDIATE) >= 0 &&
				    fb.base != SCE_NULL && s_screenCapMemBase != SCE_NULL) {
					char path[128];
					SceSize copySize = fb.pitch * fb.height * 4;
					if (copySize > SCREEN_CAP_BUF_SIZE)
						copySize = SCREEN_CAP_BUF_SIZE;
					memcpy(s_screenCapMemBase, fb.base, copySize);
					snprintf(path, sizeof(path), "ux0:%s%03d.raw",
					         s_screenCapPrefix[0] ? s_screenCapPrefix : "cap_", capIndex++);
					SceUID fd = sceIoOpen(path, SCE_O_WRONLY | SCE_O_CREAT | SCE_O_TRUNC, 0606);
					if (fd >= 0) {
						sceIoWrite(fd, s_screenCapMemBase, copySize);
						sceIoClose(fd);
					}
				}
				sceKernelDelayThread(500000);
			}
		}
		sceKernelDelayThread(50000);
	}

	return sceKernelExitThread(0);
}

int pdLibCommonGetPartDevicePath(SceUInt32 partId, SceUInt8 activeFlag, char *outPath)
{
	const char *prefix = "sdstor0:int-lp-";
	const char *act = (activeFlag & 1u) ? "act-" : "ina-";
	const char *name;

	if (outPath == SCE_NULL)
		return PD_ERR_UNKNOWN_PART;

	memset(outPath, 0, 256);

	switch (partId) {
	case 0x01: act = "ign-"; name = "idstor";  break;
	case 0x02:               name = "sloader"; break;
	case 0x03:               name = "os";      break;
	case 0x04: act = "ign-"; name = "vsh";     break;
	case 0x05: act = "ign-"; name = "vshdata"; break;
	case 0x06: act = "ign-"; name = "vtrm";    break;
	case 0x07: act = "ign-"; name = "user";    break;
	case 0x08: prefix = "sdstor0:xmc-lp-"; act = "ign-"; name = "userext"; break;
	case 0x09: prefix = "sdstor0:gcd-lp-"; act = "ign-"; name = "gamero";  break;
	case 0x0A: prefix = "sdstor0:gcd-lp-"; act = "ign-"; name = "gamerw";  break;
	case 0x0B: act = "ign-"; name = "updater"; break;
	case 0x0C: act = "ign-"; name = "sysdata"; break;
	case 0x0E: act = "ign-"; name = "pidata";  break;
	case 0xFF:               name = "entire";  break;
	default:
		return PD_ERR_UNKNOWN_PART;
	}

	snprintf(outPath, 255, "%s%s%s", prefix, act, name);
	PD_LOG_DBG("libpdcommonutil.c", 1950, "[INFO]path = %s\n", outPath);
	return SCE_OK;
}

int pdLibCommonInit(void)
{
	SceUInt32 hwInfo = 0;
	int ret;

	ret = vshSysconGetHardwareInfoWrapper(&hwInfo);
	if (ret < 0) {
		PD_LOG_ERR("libpdcommonutil.c", 273, "vshSysconGetHardwareInfo() fail (%08x)\n", ret);
		s_hwType = 0;
		PD_LOG_ERR("libpdcommonutil.c", 231, "ret=0x%08x\n", ret);
		return ret;
	}

	PD_LOG_DBG("libpdcommonutil.c", 277, "hwInfo: 0x%08x\n", hwInfo);
	switch (hwInfo & 0x00FF0000u) {
	case 0x00100000u: s_hwType = PD_HW_TYPE_CEM;        break;
	case 0x00300000u:
	case 0x00400000u: s_hwType = PD_HW_TYPE_IRT_WIFI;   break;
	case 0x00600000u: s_hwType = PD_HW_TYPE_IRS;        break;
	case 0x00800000u: s_hwType = PD_HW_TYPE_USS_WIFI;   break;
	case 0x00820000u: s_hwType = PD_HW_TYPE_USS_REV2;   break;
	case 0x00310000u:
	case 0x00410000u: s_hwType = PD_HW_TYPE_IRT_3G;     break;
	case 0x00700000u: s_hwType = PD_HW_TYPE_DOLCE;      break;
	case 0x00720000u: s_hwType = PD_HW_TYPE_DOLCE_REV2; break;
	default: break;
	}

	PD_LOG_DBG("libpdcommonutil.c", 305, "hwType: 0x%08x\n", s_hwType);
	if (s_commonMutex == -1) {
		SceUID mid = sceKernelCreateMutex("pdLibCommonPowerLockMutex", 0x2000u, 0, SCE_NULL);
		if (mid < 0) {
			PD_LOG_ERR("libpdcommonutil.c", 238, "sceKernelCreateMutex() failed (%08x)\n", mid);
			return mid;
		}
		s_commonMutex = mid;
	}
	return SCE_OK;
}

int pdLibCommonGetHwType(void)
{
	return (int)s_hwType;
}

int pdLibCommonPowerLock(void)
{
	SceUInt timeout = 1000000u;
	int ret;

	if (s_commonMutex == -1) {
		PD_LOG_ERR("libpdcommonutil.c", 345, "pdLibCommonUtilLibrary is not initialized.\n");
		return PD_COMMON_ERROR_NOT_INITIALIZED;
	}

	ret = sceKernelLockMutex(s_commonMutex, 1, &timeout);
	if (ret < 0) {
		PD_LOG_ERR("libpdcommonutil.c", 351, "sceKernelLockMutex() failed (%08x)\n", ret);
		return ret;
	}

	if (s_usePdPowerLock != 0) {
		int pRet = ScePdPower_EE949C3B();
		PD_LOG_ERR("libpdcommonutil.c", 365, "scePdPowerSetPowerLock() : 0x%08x\n", pRet);
	} else if (s_powerLocked == 0) {
		s_powerLocked = 1;
		sceKernelPowerLock(0);
	}

	ret = sceKernelUnlockMutex(s_commonMutex, 1);
	if (ret < 0)
		PD_LOG_ERR("libpdcommonutil.c", 370, "sceKernelUnlockMutex() failed (%08x)\n", ret);
	return ret;
}

int pdLibCommonPowerUnlock(void)
{
	SceUInt timeout = 1000000u;
	int ret;

	if (s_commonMutex == -1) {
		PD_LOG_ERR("libpdcommonutil.c", 386, "pdLibCommonUtilLibrary is not initialized.\n");
		return PD_COMMON_ERROR_NOT_INITIALIZED;
	}

	ret = sceKernelLockMutex(s_commonMutex, 1, &timeout);
	if (ret < 0) {
		PD_LOG_ERR("libpdcommonutil.c", 392, "sceKernelLockMutex() failed (%08x)\n", ret);
		return ret;
	}

	if (s_usePdPowerLock != 0) {
		int pRet = ScePdPower_D30F0D03();
		PD_LOG_ERR("libpdcommonutil.c", 407, "scePdPowerSetPowerUnlock() : 0x%08x\n", pRet);
	} else if (s_powerLocked == 1) {
		s_powerLocked = 0;
		scePowerCancelRequest();
		sceKernelPowerUnlock(0);
	}

	ret = sceKernelUnlockMutex(s_commonMutex, 1);
	if (ret < 0)
		PD_LOG_ERR("libpdcommonutil.c", 412, "sceKernelUnlockMutex() failed (%08x)\n", ret);
	return ret;
}

int pdLibCommonSetPowerLockMode(int usePdDriver)
{
	s_usePdPowerLock = usePdDriver;
	return SCE_OK;
}

int pdLibCommonGetPowerlockStatus(void)
{
	return s_powerLocked;
}

int pdLibCommonStartCheckMicroUsb(void)
{
	SceUID ev, th;
	int ret;

	if (s_microUsbEvent != -1 || s_microUsbThread != -1) {
		PD_LOG_ERR("libpdcommonutil.c", 463, "Already started\n");
		return PD_COMMON_ERROR_ALREADY_STARTED;
	}

	ev = sceKernelCreateEventFlag("pdLibCommonMicroUsbEvent", 0, 0, SCE_NULL);
	if (ev < 0) {
		PD_LOG_ERR("libpdcommonutil.c", 472, "sceKernelCreateEventFlag() ret=0x%x\n", ev);
		return ev;
	}
	s_microUsbEvent = ev;

	th = sceKernelCreateThread("pdLibCommonMicroUsbThread", micro_usb_monitor_thread,
	                           0x100000E1, 0x40000u, 0, 0x70000, SCE_NULL);
	if (th < 0) {
		PD_LOG_ERR("libpdcommonutil.c", 484, "sceKernelCreateThread() ret=0x%x\n", th);
		return th;
	}
	s_microUsbThread = th;

	ret = sceKernelStartThread(th, 0, SCE_NULL);
	if (ret < 0)
		PD_LOG_ERR("libpdcommonutil.c", 492, "sceKernelStartThread() ret=0x%x\n", ret);
	return ret;
}

int pdLibCommonStopCheckMicroUsb(void)
{
	int ret = 0;

	if (s_microUsbThread != -1) {
		if (s_microUsbEvent != -1) {
			SceUInt timeout = 10000000u;
			int r = sceKernelSetEventFlag(s_microUsbEvent, 1u);
			if (r < 0) {
				PD_LOG_ERR("libpdcommonutil.c", 513, "sceKernelSetEventFlag(), ret=0x%08x\n", r);
				ret = r;
			}
			r = sceKernelWaitThreadEnd(s_microUsbThread, SCE_NULL, &timeout);
			if (r < 0) {
				PD_LOG_ERR("libpdcommonutil.c", 521, "sceKernelWaitThreadEnd(), ret=0x%08x\n", r);
				if (ret == 0)
					ret = r;
			}
		}
		int dr = sceKernelDeleteThread(s_microUsbThread);
		if (dr < 0) {
			if (ret == 0)
				ret = dr;
			PD_LOG_ERR("libpdcommonutil.c", 530, "sceKernelDeleteThread() ret=0x%x\n", dr);
		} else {
			s_microUsbThread = -1;
		}
	}

	if (s_microUsbEvent != -1) {
		int dr = sceKernelDeleteEventFlag(s_microUsbEvent);
		if (dr < 0) {
			if (ret == 0)
				ret = dr;
			PD_LOG_ERR("libpdcommonutil.c", 541, "sceKernelDeleteEventFlag(), ret=0x%08x\n", dr);
		} else {
			s_microUsbEvent = -1;
		}
	}
	return ret;
}

static int add_callback_slot(SceUID slots[MAX_CALLBACK_SLOTS], SceUID cbid)
{
	int i;
	for (i = 0; i < MAX_CALLBACK_SLOTS; ++i) {
		if (slots[i] == cbid)
			return SCE_PD_ERROR_INVALID_ID;
		if (slots[i] == -1) {
			slots[i] = cbid;
			return i;
		}
	}
	return PD_COMMON_ERROR_CALLBACK_FULL;
}

static int del_callback_slot(SceUID slots[MAX_CALLBACK_SLOTS], SceUID cbid)
{
	int i;
	for (i = 0; i < MAX_CALLBACK_SLOTS; ++i) {
		if (slots[i] == cbid) {
			int j;
			for (j = i; j < MAX_CALLBACK_SLOTS - 1; ++j)
				slots[j] = slots[j + 1];
			slots[MAX_CALLBACK_SLOTS - 1] = -1;
			return SCE_OK;
		}
	}
	return SCE_PD_ERROR_INVALID_ID;
}

int pdLibCommonAddMicroUsbCallback(SceUID cbid)
{
	int slot = add_callback_slot(s_microUsbCallbacks, cbid);
	int info = 0;
	int ret;

	if (slot < 0)
		return slot;

	ret = ScePdSyscon_96F943D0(&info);
	if (ret < 0) {
		PD_LOG_ERR("libpdcommonutil.c", 593, "scePdSysconGetMicroUsbInfo(), ret=0x%08x\n", ret);
		return ret;
	}
	if (info != 0)
		sceKernelNotifyCallback(s_microUsbCallbacks[slot], info);
	return SCE_OK;
}

int pdLibCommonDeleteMicroUsbCallback(SceUID cbid)
{
	return del_callback_slot(s_microUsbCallbacks, cbid);
}

int pdLibCommonStartCheckSusRes(void)
{
	SceUID th;
	int ret;

	if (s_susResThread != -1) {
		PD_LOG_ERR("libpdcommonutil.c", 726, "Already started\n");
		return PD_COMMON_ERROR_ALREADY_STARTED;
	}

	th = sceKernelCreateThread("pdLibCommonSusResThread", sus_res_monitor_thread,
	                           0x100000E1, 0x40000u, 0, 0x70000, SCE_NULL);
	if (th < 0) {
		PD_LOG_ERR("libpdcommonutil.c", 738, "sceKernelCreateThread() ret=0x%x\n", th);
		return th;
	}
	s_susResThread = th;

	ret = sceKernelStartThread(th, 0, SCE_NULL);
	if (ret < 0)
		PD_LOG_ERR("libpdcommonutil.c", 746, "sceKernelStartThread() ret=0x%x\n", ret);
	return ret;
}

int pdLibCommonAddSusResCallback(SceUID cbid)
{
	int slot = add_callback_slot(s_susResCallbacks, cbid);
	return (slot < 0) ? slot : SCE_OK;
}

int pdLibCommonDeleteSusResCallback(SceUID cbid)
{
	return del_callback_slot(s_susResCallbacks, cbid);
}

int pdLibCommonAddResumeCallback(SceUID cbid)
{
	return pdLibCommonAddSusResCallback(cbid);
}

int pdLibCommonDeleteResumeCallback(SceUID cbid)
{
	return pdLibCommonDeleteSusResCallback(cbid);
}

int pdLibPowerKeyLock(void)
{
	return pdLibCommonPowerLock();
}

int pdLibPowerKeyUnlock(void)
{
	return pdLibCommonPowerUnlock();
}

SceUInt32 pdLibGetHwModel(void)
{
	return (SceUInt32)pdLibCommonGetHwType();
}

int pdLibCommonOutputFilelist(const char *listPath, const char *entryPath)
{
	char lineBuf[256];
	SceUID fd;
	int ret;
	SceSize totalLen, written;

	if (listPath == SCE_NULL) {
		PD_LOG_ERR("libpdcommonutil.c", 898, "ret=0x%08x\n", SCE_PD_ERROR_INVALID_ARG);
		return SCE_PD_ERROR_INVALID_ARG;
	}
	if (entryPath == SCE_NULL) {
		PD_LOG_ERR("libpdcommonutil.c", 903, "ret=0x%08x\n", SCE_PD_ERROR_INVALID_ARG);
		return SCE_PD_ERROR_INVALID_ARG;
	}

	PD_LOG_DBG("libpdcommonutil.c", 907, "%s(%s, %s) called\n",
	           "pdLibCommonOutputFilelist", listPath, entryPath);

	if (strlen(entryPath) > 253) {
		PD_LOG_ERR("libpdcommonutil.c", 910, "outputpath is too long! ret=0x%08x\n",
		           SCE_PD_ERROR_INVALID_ARG);
		return SCE_PD_ERROR_INVALID_ARG;
	}

	fd = sceIoOpen(listPath, SCE_O_WRONLY | SCE_O_CREAT | SCE_O_APPEND, 0606);
	if (fd == SCE_PD_ERROR_ALREADY_EXISTS) {
		PD_LOG_DBG("libpdcommonutil.c", 918, "file already exits\n");
	} else if (fd < 0) {
		PD_LOG_ERR("libpdcommonutil.c", 920, "ret=0x%x\n", fd);
		return fd;
	}

	ret = snprintf(lineBuf, sizeof(lineBuf), "%s\n", entryPath);
	if (ret < 0) {
		PD_LOG_ERR("libpdcommonutil.c", 928, "ret=0x%08x\n", ret);
	} else {
		totalLen = (SceSize)strlen(lineBuf);
		written = 0;
		while (written < totalLen) {
			int w = sceIoWrite(fd, lineBuf + written, totalLen - written);
			ret = w;
			if (w < 0) {
				PD_LOG_ERR("libpdcommonutil.c", 938, "ret=0x%x\n", w);
				break;
			}
			written += (SceSize)w;
		}
	}

	if (fd >= 0)
		sceIoClose(fd);
	return ret;
}

int pdLibCommonStartScreenCapture(const char *prefix, size_t prefixLen)
{
	SceUID memUid, evUid, thUid;
	int ret;

	if (s_screenCapThread >= 0 || s_screenCapEvent >= 0 || s_screenCapMemUid >= 0) {
		PD_LOG_ERR("libpdcommonutil.c", 1127, "ret=0x%08x\n", PD_COMMON_ERROR_ALREADY_STARTED);
		return PD_COMMON_ERROR_ALREADY_STARTED;
	}

	memUid = sceKernelAllocMemBlock("cameraCaptureBuffer",
	                                SCE_KERNEL_MEMBLOCK_TYPE_USER_RW_UNCACHE,
	                                SCREEN_CAP_BUF_SIZE, SCE_NULL);
	if (memUid < 0) {
		PD_LOG_ERR("libpdcommonutil.c", 1568, "ret=0x%08x\n", memUid);
		return memUid;
	}
	s_screenCapMemUid = memUid;

	ret = sceKernelGetMemBlockBase(memUid, &s_screenCapMemBase);
	if (ret < 0) {
		PD_LOG_ERR("libpdcommonutil.c", 1144, "ret=0x%08x\n", ret);
		return ret;
	}

	evUid = sceKernelCreateEventFlag("pdLibCommonScreenCaptureEvt", 0, 0, SCE_NULL);
	if (evUid < 0) {
		PD_LOG_ERR("libpdcommonutil.c", 1151, "ret=0x%x\n", evUid);
		return evUid;
	}
	s_screenCapEvent = evUid;

	memset(s_screenCapPrefix, 0, sizeof(s_screenCapPrefix));
	if (prefix != SCE_NULL && prefixLen > 0 && prefixLen < sizeof(s_screenCapPrefix))
		strncpy(s_screenCapPrefix, prefix, prefixLen);

	thUid = sceKernelCreateThread("pdLibCommonScreenCaptureThread", screen_capture_thread,
	                              0x10000100, 0x40000u, 0, 0x70000, SCE_NULL);
	if (thUid < 0) {
		PD_LOG_ERR("libpdcommonutil.c", 1176, "ret=0x%x\n", thUid);
		return thUid;
	}
	s_screenCapThread = thUid;

	ret = sceKernelStartThread(thUid, 0, SCE_NULL);
	if (ret < 0)
		PD_LOG_ERR("libpdcommonutil.c", 1184, "ret=0x%x\n", ret);
	return ret;
}

int pdLibCommonStopScreenCapture(void)
{
	int ret = 0;
	int status = 0;
	SceUInt timeout = 3000000u;

	if (s_screenCapEvent >= 0) {
		int r = sceKernelSetEventFlag(s_screenCapEvent, 1u);
		if (r < 0) {
			PD_LOG_ERR("libpdcommonutil.c", 1221, "res=0x%x\n", r);
			ret = r;
		}
	}

	if (s_screenCapThread >= 0) {
		int r = sceKernelWaitThreadEnd(s_screenCapThread, &status, &timeout);
		if (r < 0) {
			PD_LOG_ERR("libpdcommonutil.c", 1232, "res=0x%x\n", r);
			if (ret == 0)
				ret = r;
		}
		r = sceKernelDeleteThread(s_screenCapThread);
		if (r < 0) {
			if (ret == 0)
				ret = r;
			PD_LOG_ERR("libpdcommonutil.c", 1241, "res=0x%x\n", r);
		} else {
			s_screenCapThread = -1;
		}
	}

	if (s_screenCapEvent >= 0) {
		int r = sceKernelDeleteEventFlag(s_screenCapEvent);
		if (r < 0) {
			if (ret == 0)
				ret = r;
			PD_LOG_ERR("libpdcommonutil.c", 1256, "res=0x%x\n", r);
		} else {
			s_screenCapEvent = -1;
		}
	}

	if (s_screenCapMemUid >= 0) {
		int r = pdLibCommonFreeMemBlock(&s_screenCapMemUid);
		if (r < 0 && ret == 0)
			ret = r;
	}
	return ret;
}

int pdLibCommonFreeMemBlock(SceUID *uid)
{
	int ret;

	if (uid == SCE_NULL) {
		PD_LOG_ERR("libpdcommonutil.c", 1608, "ret=0x%08x\n", PD_COMMON_ERROR_INVALID_PARAM);
		return PD_COMMON_ERROR_INVALID_PARAM;
	}
	if (*uid < 0)
		return PD_COMMON_ERROR_INVALID_PARAM;

	ret = sceKernelFreeMemBlock(*uid);
	if (ret < 0)
		PD_LOG_ERR("libpdcommonutil.c", 1616, "ret=0x%08x\n", ret);
	else
		*uid = -1;
	return ret;
}

int pdLibCommonForceUmountAll(void)
{
	size_t i;

	for (i = 0; i < sizeof(s_umountTable) / sizeof(s_umountTable[0]); ++i) {
		const UmountEntry *e = &s_umountTable[i];
		int ret = vshIoUmount((int)e->mountId, e->force, e->flag2, e->flag3);
		if (ret != 0)
			PD_LOG_ERR("libpdcommonutil.c", 1992, "[INFO]force umount %s error = 0x%x\n",
			           e->mountName, ret);
		else
			PD_LOG_DBG("libpdcommonutil.c", 1994, "[INFO]force umount %s sucess\n",
			           e->mountName);
	}
	return SCE_OK;
}

int pdLibCommonFormatUserExt(void)
{
	void *workBuf;
	SceDateTime now;
	PdFatFormatParams params;
	int ret;

	workBuf = memalign(FORMAT_WORK_BUF_ALIGN, FORMAT_WORK_BUF_SIZE);
	if (workBuf == SCE_NULL) {
		PD_LOG_ERR("libpdcommonutil.c", 1638, "[ERROR]memalign() failure\n");
		return PD_COMMON_ERROR_NO_MEMORY;
	}

	memset(&now, 0, sizeof(now));
	sceRtcGetCurrentClockLocalTime(&now);

	memset(&params, 0, sizeof(params));
	params.blockDeviceName = "sdstor0:int-lp-ign-userext";
	params.workBuffer = workBuf;
	params.workBufferSize = FORMAT_WORK_BUF_SIZE;
	params.clusterSize = 0x8000u;
	params.volumeId = sceFsUtilDateTimeToFat(&now);
	params.fsType = 4u; /* exFAT */

	ret = sceFsUtilFatFormat(&params);
	if (ret < 0)
		PD_LOG_ERR("libpdcommonutil.c", 1663, "FatFormat() failed. (%08x)\n", ret);
	else
		PD_LOG_DBG("libpdcommonutil.c", 1666, "FatFormat() OK\n");

	free(workBuf);
	return ret;
}

int pdLibCommonFormatMCEmu(void)
{
	return pdLibCommonFormatUserExt();
}

int pdLibCommonValidationMCEmu(int mode)
{
	SceUInt8 flag = 0;
	int ret;

	ret = vshSblSsGetNvsDataWrapper(5, &flag, 1);
	if (ret < 0) {
		PD_LOG_ERR("libpdcommonutil.c", 1683, "vshSblSsGetNvsData() : 0x%08x\n", ret);
		return ret;
	}

	if (mode == 1) {
		flag &= (SceUInt8)~1u;
	} else if (mode == 0) {
		flag = 0xFFu;
	} else {
		PD_LOG_ERR("libpdcommonutil.c", 1696, "Parameter Error : 0x%08x\n", mode);
		return PD_COMMON_ERROR_INVALID_PARAM;
	}

	ret = vshSblSsSetNvsDataWrapper(5, &flag, 1);
	if (ret < 0)
		PD_LOG_ERR("libpdcommonutil.c", 1704, "vshSblSsSetNvsData() : 0x%08x\n", ret);
	return ret;
}

int pdLibCommonFormatForShipment(int mode)
{
	return pdLibCommonFormatEmmc(mode);
}

int pdLibCommonFormatEmmc(int mode)
{
	void *workBuf;
	size_t i;
	int ret = SCE_OK;

	workBuf = memalign(FORMAT_WORK_BUF_ALIGN, FORMAT_WORK_BUF_SIZE);
	if (workBuf == SCE_NULL) {
		PD_LOG_ERR("libpdcommonutil.c", 1731, "[ERROR]memalign() failure\n");
		return PD_ERR_NO_MEM_EMMC;
	}

	pdLibCommonForceUmountAll();

	for (i = 0; i < sizeof(s_emmcParts) / sizeof(s_emmcParts[0]); ++i) {
		const EmmcPartSpec *p = &s_emmcParts[i];
		SceDateTime tStart, tEnd, tVol;
		PdFatFormatParams params;
		char devName[256];
		SceUID fd;

		memset(&tStart, 0, sizeof(tStart));
		memset(&tEnd, 0, sizeof(tEnd));
		sceRtcGetCurrentClockLocalTime(&tStart);

		if (p->partType != 0x06 && p->partType != 0x07 && p->partType != 0x0B)
			continue;
		if ((mode == 1 ? p->formatMode1 : p->formatNormal) == 0)
			continue;

		PD_LOG_DBG("libpdcommonutil.c", 1762, "[INFO]format part_id = 0x%x, part_type = 0x%x\n",
		           p->partId, p->partType);

		ret = pdLibCommonGetPartDevicePath(p->partId, p->activeFlag, devName);
		if (ret != 0) {
			PD_LOG_ERR("libpdcommonutil.c", 1768, "[ERROR]unknow partition type\n");
			break;
		}
		PD_LOG_DBG("libpdcommonutil.c", 1771, "[INFO]dev_name = %s\n", devName);

		fd = sceIoOpen(devName, SCE_O_RDWR, 0);
		if (fd < 0) {
			PD_LOG_ERR("libpdcommonutil.c", 1971, "[ERROR]sceIoOpen() failure\n");
			if (p->skipIfMissing) {
				PD_LOG_DBG("libpdcommonutil.c", 1776, "[INFO]dev_name = %s not found, skipped\n",
				           devName);
				continue;
			}
		} else {
			sceIoClose(fd);
		}

		memset(&tVol, 0, sizeof(tVol));
		sceRtcGetCurrentClockLocalTime(&tVol);

		memset(&params, 0, sizeof(params));
		params.blockDeviceName = devName;
		params.workBuffer = workBuf;
		params.workBufferSize = FORMAT_WORK_BUF_SIZE;
		params.clusterSize = p->clusterSize;
		params.volumeId = sceFsUtilDateTimeToFat(&tVol);
		if (p->partType == 0x0B)
			params.fsType = 3u; /* FAT32 */
		else if (p->partType == 0x06)
			params.fsType = 2u; /* FAT16 */
		else
			params.fsType = 4u; /* exFAT */

		ret = sceFsUtilFatFormat(&params);
		if (ret < 0) {
			PD_LOG_ERR("libpdcommonutil.c", 1821, "[ERROR]FatFormat() FAILURE(ret = 0x%x)\n", ret);
			break;
		}

		sceIoSync(devName, 0);
		PD_LOG_DBG("libpdcommonutil.c", 1826, "[INFO]FatFormat() SUCCESS\n");

		sceRtcGetCurrentClockLocalTime(&tEnd);
		if (tEnd.microsecond >= tStart.microsecond) {
			PD_LOG_DBG("libpdcommonutil.c", 1837, "Format Time : %02d.%06d\n",
			           (int)(tEnd.second - tStart.second),
			           (int)(tEnd.microsecond - tStart.microsecond));
		} else {
			PD_LOG_DBG("libpdcommonutil.c", 1832, "Format Time : %02d.%06d\n",
			           (int)(tEnd.second - tStart.second - 1),
			           (int)(tStart.microsecond - tEnd.microsecond));
		}
	}

	free(workBuf);
	return ret;
}

int pdLibCommonUnmount(void)
{
	static const int kUmountIds[] = {
		0x200, 0x300, 0x400, 0x500, 0x600, 0x700, 0x800, 0xA00, 0xB00, 0xC00, 0xD00
	};
	int i;
	for (i = 0; i < (int)(sizeof(kUmountIds) / sizeof(kUmountIds[0])); ++i)
		vshIoUmount(kUmountIds[i], 0, 0, 0);
	return SCE_OK;
}

int pdLibCommonGetLeafPermission(int leafId, SceUInt8 outPerm[3])
{
	if (outPerm == SCE_NULL)
		return PD_COMMON_ERROR_INVALID_PARAM;

	switch (leafId) {
	case 0x100: case 0x101: case 0x102: case 0x104:
	case 0x10B: case 0x10F: case 0x110: case 0x111:
		outPerm[0] = 0xFF;
		outPerm[1] = 0x07;
		outPerm[2] = 0x00;
		return SCE_OK;
	case 0x103: case 0x106: case 0x108: case 0x10A:
	case 0x10D: case 0x10E:
		outPerm[0] = 0xFF;
		outPerm[1] = 0x1F;
		outPerm[2] = 0x00;
		return SCE_OK;
	case 0x105: case 0x107: case 0x109: case 0x10C:
		outPerm[0] = 0xFF;
		outPerm[1] = 0x1F;
		outPerm[2] = 0x01;
		return SCE_OK;
	default:
		PD_LOG_ERR("libpdcommonutil.c", 2061, "ret = 0x%08x\n", PD_COMMON_ERROR_INVALID_LEAF);
		return PD_COMMON_ERROR_INVALID_LEAF;
	}
}
