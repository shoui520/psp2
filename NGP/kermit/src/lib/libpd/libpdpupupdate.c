/*
 * NGP/kermit/src/lib/libpd/libpdpupupdate.c
 *
 * Asynchronous manufacturing PUP firmware update worker over SceUpdaterCore,
 * SceSblSsUpdateMgr, SceClibMspace, and updater_disp.
 */

#include "libpd.h"

#define PD_PUP_ERR_NOT_INIT      ((int)0x80EE4102)
#define PD_PUP_ERR_ALREADY_START ((int)0x80EE4103)
#define PD_PUP_ERR_NO_FILE       ((int)0x80EE4104)
#define PD_PUP_ERR_HEAP_CREATE   ((int)0x800F000C)

/* Static SceUpdaterCore / VSH wrapper hooks (implemented in src/lib/updater/ & src/lib/dbgfont/) */
int sceUpdaterSetUpdateMode(SceUInt32 mode);
int sceUpdaterInitialize(void *initOpt);
int sceUpdaterVerifyPup(const char *pupPath, int flags);
int sceUpdaterInspectAllSpackage(const char *pupPath, int flags);
int sceUpdaterUpdateAllSpackage(const char *pupPath, int flags);
int sceUpdaterFinalize(int mode);
int sceUpdaterGetDetailError(int arg0, int arg1, void *out0, int *outDetail, void *out2, SceUInt32 *out3);
int vshSysconCtrlBootModeFlag(int id, void *buf, SceSize size);

typedef struct PupUpdateRequest {
	const char *pupPath[3];
	SceUInt32   formatFlag;
	SceUInt32   reqUpdate;
} PupUpdateRequest;

static int              s_pupInitialized = 0;
static SceUID           s_pupMutex       = -1;
static SceUID           s_pupEvent       = -1;
static SceUID           s_pupThread      = -1;
static int              s_pupStatus      = 0;
static int              s_pupError       = 0;
static int              s_pupDetailError = 0;
static SceUID           s_heapMemUid     = 0;
static SceClibMspace    s_heapMspace     = SCE_NULL;
static PupUpdateRequest s_pupReq;

static void set_update_status(int status)
{
	sceKernelLockMutex(s_pupMutex, 1, SCE_NULL);
	s_pupStatus = status;
	sceKernelUnlockMutex(s_pupMutex, 1);
	PD_LOG_DBG("libpdpupupdate.c", 269, "Update status = %d\n", status);
}

static int _heapInit(void)
{
	void *base = SCE_NULL;
	SceUID uid;
	SceClibMspace ms;
	int ret;

	uid = sceKernelAllocMemBlock("sceSblSsLibcStub", 0x0C20D060u, 0x1000000u, SCE_NULL);
	if (uid < 0)
		return uid;

	ret = sceKernelGetMemBlockBase(uid, &base);
	if (ret < 0)
		return ret;

	ms = sceClibMspaceCreate(base, 0x1000000u);
	if (ms == SCE_NULL)
		return PD_PUP_ERR_HEAP_CREATE;

	s_heapMemUid = uid;
	s_heapMspace = ms;
	return 0;
}

static void _heapTerm(void)
{
	if (s_heapMspace != SCE_NULL && s_heapMemUid != 0 &&
	    sceClibMspaceIsHeapEmpty(s_heapMspace) != 0) {
		sceClibMspaceDestroy(s_heapMspace);
		s_heapMspace = SCE_NULL;
		sceKernelFreeMemBlock(s_heapMemUid);
		s_heapMemUid = 0;
	}
}

static int _updatePupThread(SceSize args, void *argp)
{
	const PupUpdateRequest *req = (const PupUpdateRequest *)argp;
	SceUInt32 hwModel;
	SceUInt8 safeFlag;
	SceUInt8 hdrBuf[128];
	SceIoStat st;
	SceUInt32 initOpt[3];
	SceUInt32 outBits = 0;
	SceUInt32 timeout = 10000000;
	int detailErr = 0;
	SceUInt8 d0[8], d2[8];
	int ret = 0;
	int i;

	if (args != sizeof(PupUpdateRequest) || req == SCE_NULL) {
		PD_LOG_ERR("libpdpupupdate.c", 283, "_updatePupThread() invalid para. ret=0x%08x\n",
		           SCE_PD_ERROR_INVALID_ARG);
		set_update_status(0);
		s_pupError = SCE_PD_ERROR_INVALID_ARG;
		goto on_error;
	}

	PD_LOG_DBG("libpdpupupdate.c", 289, "Update PUP File : %s\n", req->pupPath[0] ? req->pupPath[0] : "");
	PD_LOG_DBG("libpdpupupdate.c", 290, "Update PUP File : %s\n", req->pupPath[1] ? req->pupPath[1] : "");
	PD_LOG_DBG("libpdpupupdate.c", 291, "Update PUP File : %s\n", req->pupPath[2] ? req->pupPath[2] : "");
	PD_LOG_DBG("libpdpupupdate.c", 292, "Update format   : %02X\n", req->formatFlag);
	PD_LOG_DBG("libpdpupupdate.c", 293, "Update reqUpdate: %02X\n", req->reqUpdate);

	set_update_status(3);

	ret = _heapInit();
	if (ret < 0) {
		PD_LOG_ERR("libpdpupupdate.c", 747, "__heapInit() failed. ret = 0x%08x\n", ret);
		s_pupError = ret;
		goto on_error;
	}

	hwModel = pdLibGetHwModel();
	if ((hwModel & 0x11Fu) != 0) {
		ret = vshLedSetModeWrapper(2, 1, SCE_NULL);
		if (ret < 0) {
			PD_LOG_ERR("libpdpupupdate.c", 355, "PS LED ON failure = 0x%x\n", ret);
			s_pupError = ret;
			goto on_error;
		}
	} else if ((hwModel & 0x30000u) != 0) {
		ret = vshLedSetModeWrapper(1, 1, SCE_NULL);
		if (ret < 0) {
			PD_LOG_ERR("libpdpupupdate.c", 361, "GC LED ON failure = 0x%x\n", ret);
			s_pupError = ret;
			goto on_error;
		}
	} else {
		ret = SCE_PD_ERROR_INVALID_ARG;
		s_pupError = ret;
		goto on_error;
	}

	if (req->formatFlag == 1u) {
		ret = pdLibCommonFormatEmmc(0);
		if (ret < 0) {
			PD_LOG_ERR("libpdpupupdate.c", 453, "pdLibCommonFormat() failure = 0x%08x\n", ret);
			s_pupError = ret;
			goto on_error;
		}
		PD_LOG_DBG("libpdpupupdate.c", 455, "pdLibCommonFormat() success\n");
	} else {
		ret = pdLibCommonUnmount();
		PD_LOG_DBG("libpdpupupdate.c", 459, "pdLibCommonUnmount() success\n");
		if (ret < 0) {
			s_pupError = ret;
			goto on_error;
		}
	}

	if (req->reqUpdate == 0u) {
		s_pupError = ret;
		goto on_success;
	}

	safeFlag = 0xFFu;
	ret = vshSysconCtrlBootModeFlag(4, &safeFlag, 1);
	if (ret < 0) {
		PD_LOG_ERR("libpdpupupdate.c", 385, "Safe mode flag clear failure = 0x%x\n", ret);
		s_pupError = ret;
		goto on_error;
	}

	if (req->pupPath[0] == SCE_NULL) {
		ret = (int)0x80010002u;
		PD_LOG_ERR("libpdpupupdate.c", 403, "Not pup path\n");
		s_pupError = ret;
		goto on_error;
	}

	{
		SceUID fd = sceIoOpen(req->pupPath[0], SCE_O_RDONLY, 0606);
		if (fd < 0) {
			PD_LOG_ERR("libpdpupupdate.c", 410, "open %s failure = 0x%08x\n", req->pupPath[0], fd);
			ret = fd;
			s_pupError = ret;
			goto on_error;
		}
		if (sceIoRead(fd, hdrBuf, sizeof(hdrBuf)) != (SceSSize)sizeof(hdrBuf)) {
			ret = (int)0x80010005u;
			PD_LOG_ERR("libpdpupupdate.c", 416, "read %s failure = 0x%08x\n", req->pupPath[0], ret);
			sceIoClose(fd);
			s_pupError = ret;
			goto on_error;
		}
		sceIoClose(fd);

		{
			SceUInt32 ver = (SceUInt32)hdrBuf[0x24] | ((SceUInt32)hdrBuf[0x25] << 8) |
			                ((SceUInt32)hdrBuf[0x26] << 16) | ((SceUInt32)hdrBuf[0x27] << 24);
			char verStr[20];
			SceUInt32 maj = ((ver >> 28) & 0xFu) * 10u + ((ver >> 24) & 0xFu);
			SceUInt32 min = ((ver >> 20) & 0xFu) * 10u + ((ver >> 16) & 0xFu);
			snprintf(verStr, sizeof(verStr), "Version %d.%02d", maj, min);
			pdUpdaterDispSetVersion(verStr);
			PD_LOG_DBG("libpdpupupdate.c", 431, "version = 0x%x : %s\n", ver, verStr);
		}
	}

	ret = sceUpdaterSetUpdateMode(48);
	if (ret < 0) {
		PD_LOG_ERR("libpdpupupdate.c", 558, "set update mode failure 0x%08x(mode:%d)\n", ret, 48);
		PD_LOG_DBG("libpdpupupdate.c", 560, "set update mode success (mode:%d)\n", 48);
		s_pupError = ret;
		goto on_error;
	}
	PD_LOG_DBG("libpdpupupdate.c", 560, "set update mode success (mode:%d)\n", 48);

	for (i = 0; i < 3; ++i) {
		const char *path = req->pupPath[i];
		if (path == SCE_NULL)
			continue;

		if (sceIoGetstat(path, &st) != 0) {
			ret = PD_PUP_ERR_NO_FILE;
			PD_LOG_ERR("libpdpupupdate.c", 494, "sceIoGetstat() failure path=%s ret=0x%08x\n", path, ret);
			break;
		}

		if (i != 0) {
			ret = sceUpdaterFinalize(2);
			if (ret < 0) {
				PD_LOG_ERR("libpdpupupdate.c", 609, "updater finalize failure 0x08%x\n", ret);
				PD_LOG_DBG("libpdpupupdate.c", 611, "updater finalize done\n");
				break;
			}
			PD_LOG_DBG("libpdpupupdate.c", 611, "updater finalize done\n");
		}

		pdUpdaterDispAppendPath(path);

		memset(initOpt, 0, sizeof(initOpt));
		ret = sceUpdaterInitialize(initOpt);
		if (ret < 0) {
			PD_LOG_ERR("libpdpupupdate.c", 627, "updater initialize failure = 0x%08x\n", ret);
			PD_LOG_DBG("libpdpupupdate.c", 629, "updater initialize done\n");
			PD_LOG_ERR("libpdpupupdate.c", 596, "Update Executer failure path=%s ret=0x%08x\n", path, ret);
			break;
		}
		PD_LOG_DBG("libpdpupupdate.c", 629, "updater initialize done\n");

		set_update_status(4);
		ret = sceUpdaterVerifyPup(path, 0);
		if (ret < 0) {
			PD_LOG_ERR("libpdpupupdate.c", 640, "VERIFY1: UpdaterVerifyPup failure 0x%08x\n", ret);
			PD_LOG_DBG("libpdpupupdate.c", 642, "VERIFY1: UpdaterVerifyPup success\n");
			PD_LOG_ERR("libpdpupupdate.c", 596, "Update Executer failure path=%s ret=0x%08x\n", path, ret);
			break;
		}
		PD_LOG_DBG("libpdpupupdate.c", 642, "VERIFY1: UpdaterVerifyPup success\n");

		set_update_status(5);
		ret = sceUpdaterInspectAllSpackage(path, 0);
		if (ret < 0) {
			PD_LOG_ERR("libpdpupupdate.c", 653, "VERIFY2: UpdaterInspectAllSpackage failure 0x%x\n", ret);
			PD_LOG_DBG("libpdpupupdate.c", 655, "VERIFY2: UpdaterInspectAllSpackage success\n");
			PD_LOG_ERR("libpdpupupdate.c", 596, "Update Executer failure path=%s ret=0x%08x\n", path, ret);
			break;
		}
		PD_LOG_DBG("libpdpupupdate.c", 655, "VERIFY2: UpdaterInspectAllSpackage success\n");

		set_update_status(6);
		PD_LOG_DBG("libpdpupupdate.c", 590, "writing system firmware...\n");
		ret = sceUpdaterUpdateAllSpackage(path, 0);
		if (ret < 0) {
			PD_LOG_ERR("libpdpupupdate.c", 666, "WRITING: UpdaterUpdateAllSpackage failure 0x%x\n", ret);
			PD_LOG_ERR("libpdpupupdate.c", 596, "Update Executer failure path=%s ret=0x%08x\n", path, ret);
			break;
		}
		PD_LOG_DBG("libpdpupupdate.c", 669, "WRITING: UpdaterUpdateAllSpackage success\n");
		PD_LOG_DBG("libpdpupupdate.c", 598, "Update Executer done path=%s ret=0x%08x\n", path, ret);
	}

	{
		int mr = sceUpdaterSetUpdateMode(255);
		if (mr < 0)
			PD_LOG_ERR("libpdpupupdate.c", 558, "set update mode failure 0x%08x(mode:%d)\n", mr, 255);
		PD_LOG_DBG("libpdpupupdate.c", 560, "set update mode success (mode:%d)\n", 255);
	}

	s_pupError = ret;
	if (ret >= 0)
		goto on_success;

on_error:
	{
		int dr = sceUpdaterGetDetailError(1, 0, d0, &detailErr, d2, &outBits);
		if (dr < 0)
			PD_LOG_ERR("libpdpupupdate.c", 519, "get detail error failure = 0x%x\n", dr);
		else
			PD_LOG_DBG("libpdpupupdate.c", 521, "detail_error = 0x%x\n", detailErr);
		s_pupDetailError = detailErr;
	}
	set_update_status(2);
	goto done;

on_success:
	s_pupDetailError = 0;
	set_update_status(7);
	PD_LOG_DBG("libpdpupupdate.c", 533, "wait eventflag\n");
	{
		int wr = sceKernelWaitEventFlag(s_pupEvent, 1u, 3u, &outBits, &timeout);
		if (wr < 0)
			PD_LOG_ERR("libpdpupupdate.c", 542, "sceKernelWaitEventFlag() : 0x%08x\n", wr);
	}
	set_update_status(0);

done:
	_heapTerm();
	s_pupThread = -1;
	return sceKernelExitDeleteThread(ret);
}

int pdLibPupUpdateInit(void)
{
	SceUID mid, eid;

	if (s_pupInitialized != 0)
		return 0;

	mid = sceKernelCreateMutex("pdLibPupUpdateMutex", 0, 0, SCE_NULL);
	if (mid < 0) {
		PD_LOG_ERR("libpdpupupdate.c", 125, "sceKernelCreateMutex() : 0x%08x\n", mid);
		return mid;
	}
	s_pupMutex = mid;

	eid = sceKernelCreateEventFlag("pdLibPupUpdateEventFlag", 0, 0, SCE_NULL);
	if (eid < 0) {
		PD_LOG_ERR("libpdpupupdate.c", 134, "sceKernelCreateEventFlag() : 0x%08x\n", eid);
		if (s_pupMutex >= 0) {
			int dr = sceKernelDeleteMutex(s_pupMutex);
			if (dr < 0)
				PD_LOG_ERR("libpdpupupdate.c", 146, "sceKernelDeleteMutex() : 0x%08x\n", dr);
			else
				s_pupMutex = -1;
		}
		return eid;
	}

	s_pupEvent       = eid;
	s_pupInitialized = 1;
	return 0;
}

int pdLibPupUpdateStartReq(const PupUpdateRequest *req)
{
	SceUID th;
	int ret;

	if (s_pupInitialized == 0) {
		PD_LOG_ERR("libpdpupupdate.c", 167, "not initialized\n");
		return PD_PUP_ERR_NOT_INIT;
	}
	if (s_pupThread != -1) {
		PD_LOG_ERR("libpdpupupdate.c", 171, "already started\n");
		return PD_PUP_ERR_ALREADY_START;
	}

	th = sceKernelCreateThread("pdLibPupUpdateThread", _updatePupThread,
	                           0x10000100, 0x40000u, 0, 0x70000, SCE_NULL);
	if (th < 0) {
		PD_LOG_ERR("libpdpupupdate.c", 183, "sceKernelCreateThread() failed. ret=0x%x\n", th);
		return th;
	}

	s_pupThread = th;
	set_update_status(1);
	s_pupReq = *req;

	ret = sceKernelStartThread(th, sizeof(s_pupReq), &s_pupReq);
	if (ret < 0) {
		PD_LOG_ERR("libpdpupupdate.c", 194, "sceKernelStartThread() : ret=0x08%x\n", ret);
		set_update_status(0);
		if (s_pupThread >= 0 && sceKernelDeleteThread(s_pupThread) == 0)
			s_pupThread = -1;
	}
	return ret;
}

int pdLibPupUpdateStart(const char *pupPath, int flags)
{
	PupUpdateRequest req;
	int ret = pdLibPupUpdateInit();

	if (ret < 0)
		return ret;
	memset(&req, 0, sizeof(req));
	req.pupPath[0] = pupPath;
	req.formatFlag = (SceUInt32)flags;
	req.reqUpdate  = 1;
	return pdLibPupUpdateStartReq(&req);
}

int pdLibPupUpdateTrigger(void)
{
	int ret;

	if (s_pupInitialized == 0)
		return PD_PUP_ERR_NOT_INIT;

	ret = sceKernelSetEventFlag(s_pupEvent, 1u);
	if (ret < 0)
		PD_LOG_ERR("libpdpupupdate.c", 224, "sceKernelSetEventFlag() : 0x%08x\n", ret);
	return ret;
}

int pdLibPupUpdateGetError(int *outErr, int *outDetail)
{
	if (outErr != SCE_NULL)
		*outErr = s_pupError;
	if (outDetail != SCE_NULL)
		*outDetail = s_pupDetailError;
	return 0;
}

int pdLibPupUpdateGetStatus(int *outStatus)
{
	if (s_pupInitialized == 0)
		return PD_PUP_ERR_NOT_INIT;

	sceKernelLockMutex(s_pupMutex, 1, SCE_NULL);
	if (outStatus != SCE_NULL)
		*outStatus = s_pupStatus;
	sceKernelUnlockMutex(s_pupMutex, 1);
	return 0;
}

int pdLibPupUpdateSetTitle(const char *title)
{
	pdUpdaterDispSetTitle(title);
	return 0;
}

int pdLibPupUpdateGetProgress(int *percent, int *errCode)
{
	if (percent != SCE_NULL)
		*percent = (s_pupStatus == 7) ? 100 : (s_pupStatus * 15);
	if (errCode != SCE_NULL)
		*errCode = s_pupError;
	return s_pupStatus;
}

/* Authentic pdLibUpdater* wrapper entrypoints (sub_810A3DF4..0x810a426c) */
int pdLibUpdaterInit(void)
{
	return pdLibPupUpdateInit();
}

int pdLibUpdaterStartThread(const SceUInt32 *args)
{
	return pdLibPupUpdateStartReq((const PupUpdateRequest *)args);
}

int pdLibUpdaterStopThread(void)
{
	return pdLibPupUpdateTrigger();
}

int pdLibUpdaterGetStatus(int *outStatus)
{
	return pdLibPupUpdateGetStatus(outStatus);
}

int pdLibUpdaterGetResult(SceUInt32 *outErr, SceUInt32 *outDetail)
{
	int e = 0, d = 0;
	pdLibPupUpdateGetError(&e, &d);
	if (outErr != SCE_NULL)
		*outErr = (SceUInt32)e;
	if (outDetail != SCE_NULL)
		*outDetail = (SceUInt32)d;
	return 0;
}

int pdUpdaterDispUpdatePercent(int unused, int percent);

int pdLibUpdaterDispInit(void)
{
	return pdUpdaterDispInit();
}

int pdLibUpdaterDispTerm(void)
{
	return pdUpdaterDispTerm();
}

int pdLibUpdaterDispSetTitle(const char *title)
{
	return pdLibPupUpdateSetTitle(title);
}

int pdLibUpdaterDispProgress(int phase)
{
	return pdUpdaterDispUpdatePercent(0, phase);
}

int pdLibUpdaterDispStep(int step, const char *msg)
{
	return pdUpdaterDispSetProgress(step, msg);
}

int pdLibUpdaterDispError(SceUInt32 errCode, const char *banner, SceUInt32 detail)
{
	return pdUpdaterDispSetError((int)errCode, banner, (int)detail);
}

int pdLibUpdaterDispBanner(const char *msg, const char *banner)
{
	return pdUpdaterDispSetMessage(msg, banner);
}
