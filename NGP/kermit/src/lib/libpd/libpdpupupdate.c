/*
 * NGP/kermit/src/lib/libpd/libpdpupupdate.c
 *
 * Asynchronous manufacturing PUP firmware update worker over SceUpdaterCore
 * and SceSblSsUpdateMgr.
 */

#include "libpd.h"

#define PD_PUP_ERR_NOT_INIT ((int)0x80EE4102)

int sceUpdaterCoreRunPup(const char *pupPath, int formatFlag, int *outProgress);

typedef struct PupUpdateRequest {
	const char *pupPath0;
	const char *pupPath1;
	const char *pupPath2;
	SceUInt32   formatFlag;
	SceUInt32   reqUpdate;
} PupUpdateRequest;

static int              s_pupInitialized = 0;
static SceUID           s_pupMutex = -1;
static SceUID           s_pupEvent = -1;
static SceUID           s_pupThread = -1;
static int              s_pupStatus = 0;
static int              s_pupError = 0;
static int              s_pupProgress = 0;
static PupUpdateRequest s_pupReq;

static void set_update_status(int status)
{
	sceKernelLockMutex(s_pupMutex, 1, SCE_NULL);
	s_pupStatus = status;
	sceKernelUnlockMutex(s_pupMutex, 1);
	PD_LOG_DBG("libpdpupupdate.c", 269, "Update status = %d\n", status);
}

static int pup_update_thread(SceSize args, void *argp)
{
	const PupUpdateRequest *req = (const PupUpdateRequest *)argp;
	int ret;

	(void)args;

	if (req == SCE_NULL || req->pupPath0 == SCE_NULL) {
		PD_LOG_ERR("libpdpupupdate.c", 283, "_updatePupThread() invalid para. ret=0x%08x\n",
		           SCE_PD_ERROR_INVALID_ARG);
		set_update_status(0);
		s_pupError = SCE_PD_ERROR_INVALID_ARG;
		return sceKernelExitThread(s_pupError);
	}

	PD_LOG_DBG("libpdpupupdate.c", 289, "Update PUP File : %s\n", req->pupPath0);
	PD_LOG_DBG("libpdpupupdate.c", 290, "Update PUP File : %s\n", req->pupPath1 ? req->pupPath1 : "");
	PD_LOG_DBG("libpdpupupdate.c", 291, "Update PUP File : %s\n", req->pupPath2 ? req->pupPath2 : "");
	PD_LOG_DBG("libpdpupupdate.c", 292, "Update format   : %02X\n", req->formatFlag);
	PD_LOG_DBG("libpdpupupdate.c", 293, "Update reqUpdate: %02X\n", req->reqUpdate);

	set_update_status(3);
	ret = sceUpdaterCoreRunPup(req->pupPath0, (int)req->formatFlag, &s_pupProgress);
	s_pupError = ret;
	set_update_status(ret < 0 ? 4 : 5);
	return sceKernelExitThread(ret);
}

int pdLibPupUpdateInit(void)
{
	SceUID mid, eid;

	if (s_pupInitialized != 0)
		return SCE_OK;

	mid = sceKernelCreateMutex("pdLibPupUpdateMutex", 0, 0, SCE_NULL);
	if (mid < 0) {
		PD_LOG_ERR("libpdpupupdate.c", 125, "sceKernelCreateMutex() : 0x%08x\n", mid);
		return mid;
	}
	s_pupMutex = mid;

	eid = sceKernelCreateEventFlag("pdLibPupUpdateEventFlag", 0, 0, SCE_NULL);
	if (eid < 0) {
		PD_LOG_ERR("libpdpupupdate.c", 134, "sceKernelCreateEventFlag() : 0x%08x\n", eid);
		sceKernelDeleteMutex(s_pupMutex);
		s_pupMutex = -1;
		return eid;
	}
	s_pupEvent = eid;
	s_pupInitialized = 1;
	return SCE_OK;
}

int pdLibPupUpdateStartReq(const PupUpdateRequest *req)
{
	SceUID th;
	int ret;

	if (s_pupInitialized == 0)
		return PD_PUP_ERR_NOT_INIT;
	if (s_pupThread != -1 || req == SCE_NULL)
		return SCE_PD_ERROR_INVALID_ARG;

	th = sceKernelCreateThread("pdLibPupUpdateThread", pup_update_thread,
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
		PD_LOG_ERR("libpdpupupdate.c", 194, "sceKernelStartThread() : ret=0x%08x\n", ret);
		set_update_status(0);
		sceKernelDeleteThread(s_pupThread);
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
	req.pupPath0   = pupPath;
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

int pdLibPupUpdateGetProgress(int *percent, int *errCode)
{
	if (percent != SCE_NULL) *percent = s_pupProgress;
	if (errCode != SCE_NULL) *errCode = s_pupError;
	return s_pupStatus;
}
