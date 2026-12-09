/*
 * NGP/kermit/src/lib/libpd/prodUpdate.c
 *
 * Production jig PUP firmware update state machine, media path table,
 * parameter validation, and status polling commands for Sony's SDK 4.00 libpd.
 */

#include "libpd.h"

#define PRODUPD_ERR_INVALID_ARG   ((int)0x80EE7001)
#define PRODUPD_ERR_TIMEOUT       ((int)0x80EE700B)
#define PRODUPD_ERR_NOT_INIT      ((int)0x80EE7070)
#define PRODUPD_ERR_NOT_READY     ((int)0x80EE7071)
#define PRODUPD_ERR_NO_PUP_FILE   ((int)0x80EE7072)
#define PRODUPD_ERR_WAIT_TIMEOUT  ((int)0x80EE4101)

static SceUInt8    s_pupCmdParam[4] = { 0, 1, 1, 0 };
static const char *s_pupPaths[7] = {
	"ux0:PSP2UPDAT.PUP.manu",
	"ux0:PSP2UPDAT.PUP.preinst",
	"ux0:PSP2UPDAT.PUP.preinst2",
	"ux0:PSP2UPDAT.PUP.peri1",
	"ux0:PSP2UPDAT.PUP.peri2",
	"ux0:PSP2UPDAT.PUP.peri3",
	"ux0:PSP2UPDAT.PUP.assy",
};
static SceUID      s_pupCmdEvf = -1;
static SceInt32    s_pupStatus = 0;
static SceInt32    s_pupBeginResult = 0;

int pdLibPupCheckReady(void)
{
	SceUID evf;

	if (s_pupCmdEvf != -1)
		return 0;
	evf = sceKernelCreateEventFlag("pdLibPupUpdateCmdEventFlag", 0, 0, SCE_NULL);
	if (evf < 0) {
		pdDbgPrint("%s:%d: error: sceKernelCreateEventFlag() : 0x%08x\n",
		           "prodUpdate.c", 104, evf);
		return evf;
	}
	s_pupCmdEvf = evf;
	return evf;
}

int pdLibJigCmdPupUpdateInit(void)
{
	return pdLibPupCheckReady();
}

int pdLibPupInit(void)
{
	return pdLibPupCheckReady();
}

int pdLibJigCmdPupUpdateStart(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt outBits = 0;
	SceUInt timeout = 10000000u;
	int ret;

	pdDbgPrint("%s:%d: debug: %s() called\n", "prodUpdate.c", 135, "pdLibJigCmdPupUpdateStart");
	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument(param) ret=0x%08x\n",
		           "prodUpdate.c", 140, PRODUPD_ERR_INVALID_ARG);
		return PRODUPD_ERR_INVALID_ARG;
	}
	if (*prmLen != 4u) {
		pdDbgPrint("%s:%d: error: invalid argument(size) ret=0x%08x *prmLen=%ld\n",
		           "prodUpdate.c", 147, PRODUPD_ERR_INVALID_ARG, (long)*prmLen);
		return PRODUPD_ERR_INVALID_ARG;
	}
	if (s_pupStatus != 0) {
		pdDbgPrint("%s:%d: error: pup update not ready\n", "prodUpdate.c", 153);
		return PRODUPD_ERR_NOT_READY;
	}

	memcpy(s_pupCmdParam, prmBuf, 4u);
	s_pupStatus = 1;
	pdDbgPrint("%s:%d: debug: wait eventflag\n", "prodUpdate.c", 502);
	ret = sceKernelWaitEventFlag(s_pupCmdEvf, 1u,
	                             SCE_KERNEL_EVF_WAITMODE_OR | SCE_KERNEL_EVF_WAITMODE_CLEAR_PAT,
	                             &outBits, &timeout);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: sceKernelWaitEventFlag() : 0x%08x\n",
		           "prodUpdate.c", 511, ret);
		if (timeout == 0u)
			return PRODUPD_ERR_WAIT_TIMEOUT;
	}
	return (s_pupBeginResult < 0) ? (int)s_pupBeginResult : 0;
}

int pdLibJigCmdPupUpdatePolling(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceInt32 st;

	pdDbgPrint("%s:%d: debug: %s() called\n", "prodUpdate.c", 199, "pdLibJigCmdPupUpdatePolling");
	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "prodUpdate.c", 203);
		return PRODUPD_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		pdDbgPrint("%s:%d: error: Param size Error : %ld\n",
		           "prodUpdate.c", 210, (long)*prmLen);
		return PRODUPD_ERR_INVALID_ARG;
	}

	st = s_pupStatus;
	pdDbgPrint("%s:%d: debug: Update Status = 0x%02x\n", "prodUpdate.c", 217, (int)st);
	prmBuf[4] = (SceUInt8)(st & 0xFF);
	if (st == 7)
		s_pupStatus = 8;
	*prmLen = 1;
	return 0;
}

int pdLibPupNotifyBeginResult(int result)
{
	int ret;

	if (s_pupCmdEvf == -1) {
		pdDbgPrint("%s:%d: error: update cmd not initialized\n", "prodUpdate.c", 239);
		return PRODUPD_ERR_NOT_INIT;
	}
	s_pupBeginResult = result;
	ret = sceKernelSetEventFlag(s_pupCmdEvf, 1u);
	if (ret < 0)
		pdDbgPrint("%s:%d: error: sceKernelSetEventFlag() : 0x%08x\n",
		           "prodUpdate.c", 247, ret);
	return ret;
}

int pdLibPupValidateParam(const SceUInt8 param[4])
{
	if (param[1] <= 1u && param[2] <= 2u && param[3] <= 2u)
		return 0;
	pdDbgPrint("%s:%d: error: invalid param: format = %02x, finish = %02x, restart = %02x\n",
	           "prodUpdate.c", 269, param[1], param[2], param[3]);
	return PRODUPD_ERR_INVALID_ARG;
}

int pdLibPupSetStatus(int status)
{
	s_pupStatus = status;
	return 0;
}

int pdLibJigCmdPupUpdateFinishNotify(int status)
{
	return pdLibPupSetStatus(status);
}

int pdLibPupGetRequestState(int *outState)
{
	*outState = (int)s_pupStatus;
	return 0;
}

int pdLibPupWaitStatus(int status, int timeoutSec)
{
	int loops, i;

	if (timeoutSec < 0) {
		while (s_pupStatus != status)
			sceKernelDelayThread(10000u);
		return 0;
	}

	if (timeoutSec != 0) {
		int clamped = (timeoutSec < 21474836) ? timeoutSec : 21474836;
		loops = clamped * 100;
	} else {
		loops = 1;
	}

	for (i = 0; i < loops; ++i) {
		if (s_pupStatus == status)
			return 0;
		sceKernelDelayThread(10000u);
	}

	pdDbgPrint("%s:%d: error: pdLibJigCmdPupUpdateWaitStatus() timeout\n",
	           "prodUpdate.c", 322);
	return PRODUPD_ERR_TIMEOUT;
}

int pdLibJigCmdPupUpdateWaitStatus(int status, int timeoutSec)
{
	return pdLibPupWaitStatus(status, timeoutSec);
}

int pdLibPupGetCommandConfig(SceUInt8 outCfg[4])
{
	memcpy(outCfg, s_pupCmdParam, 4u);
	return 0;
}

int pdLibPupSetMedia(int useSd0)
{
	if (useSd0 != 0) {
		s_pupPaths[0] = "sd0:PSP2UPDAT.PUP.manu";
		s_pupPaths[1] = "sd0:PSP2UPDAT.PUP.preinst";
		s_pupPaths[2] = "sd0:PSP2UPDAT.PUP.preinst2";
		s_pupPaths[3] = "sd0:PSP2UPDAT.PUP.peri1";
		s_pupPaths[4] = "sd0:PSP2UPDAT.PUP.peri2";
		s_pupPaths[5] = "sd0:PSP2UPDAT.PUP.peri3";
		s_pupPaths[6] = "sd0:PSP2UPDAT.PUP.assy";
	} else {
		s_pupPaths[0] = "ux0:PSP2UPDAT.PUP.manu";
		s_pupPaths[1] = "ux0:PSP2UPDAT.PUP.preinst";
		s_pupPaths[2] = "ux0:PSP2UPDAT.PUP.preinst2";
		s_pupPaths[3] = "ux0:PSP2UPDAT.PUP.peri1";
		s_pupPaths[4] = "ux0:PSP2UPDAT.PUP.peri2";
		s_pupPaths[5] = "ux0:PSP2UPDAT.PUP.peri3";
		s_pupPaths[6] = "ux0:PSP2UPDAT.PUP.assy";
	}
	return 0;
}

int pdLibPupPrepareArgs(int fileNo, SceUInt32 *outArgs, int isAuto)
{
	const char **paths = (const char **)outArgs;
	SceIoStat st;
	int i, found = 0;
	int ret = 0;

	paths[0] = SCE_NULL;
	paths[1] = SCE_NULL;
	paths[2] = SCE_NULL;

	if (fileNo == 0) {
		paths[0] = s_pupPaths[0];
		paths[1] = s_pupPaths[1];
		paths[2] = s_pupPaths[2];
		for (i = 0; i < 3; ++i) {
			if (paths[i] != SCE_NULL) {
				if (sceIoGetstat(paths[i], &st) >= 0)
					found = 1;
				else
					paths[i] = SCE_NULL;
			}
		}
	} else if (fileNo == 1) {
		paths[0] = s_pupPaths[3];
		goto check_required;
	} else if (fileNo == 2) {
		paths[0] = s_pupPaths[4];
		goto check_required;
	} else if (fileNo == 3) {
		paths[0] = s_pupPaths[5];
		goto check_required;
	} else if (fileNo == 4) {
		paths[0] = s_pupPaths[6];
		goto check_required;
	} else if (fileNo == 0xFF) {
		if (isAuto != 0) {
			ret = PRODUPD_ERR_INVALID_ARG;
			pdDbgPrint("%s:%d: debug: PUP File: %s, %s, %s\n",
			           "prodUpdate.c", 412, paths[0], paths[1], paths[2]);
			pdDbgPrint("%s:%d: error: PUP update invalid parameter pup=0x%x\n",
			           "prodUpdate.c", 415, fileNo);
			return ret;
		}
		pdDbgPrint("%s:%d: debug: PUP File: %s, %s, %s\n",
		           "prodUpdate.c", 412, paths[0], paths[1], paths[2]);
		return 0;
	} else {
		SceUInt32 mask = ((SceUInt32)fileNo) >> 4;
		if ((mask & 8u) != 0u || mask == 0u) {
			pdDbgPrint("%s:%d: error: PUP update invalid parameter\n", "prodUpdate.c", 439);
			pdDbgPrint("%s:%d: debug: PUP File: %s, %s, %s\n",
			           "prodUpdate.c", 412, paths[0], paths[1], paths[2]);
			pdDbgPrint("%s:%d: error: PUP update invalid parameter pup=0x%x\n",
			           "prodUpdate.c", 415, fileNo);
			return PRODUPD_ERR_INVALID_ARG;
		}
		{
			int outIdx = 0;
			for (i = 0; i < 3 && outIdx < 3; ++i) {
				if ((mask & (1u << i)) != 0u)
					paths[outIdx++] = s_pupPaths[i];
			}
		}
		goto check_required;
	}

	if (!found) {
		ret = PRODUPD_ERR_NO_PUP_FILE;
		pdDbgPrint("%s:%d: error: checking pre PUP file failure = 0x%x\n",
		           "prodUpdate.c", 486, ret);
	}
	pdDbgPrint("%s:%d: debug: PUP File: %s, %s, %s\n",
	           "prodUpdate.c", 412, paths[0], paths[1], paths[2]);
	if (ret < 0)
		pdDbgPrint("%s:%d: error: PUP update invalid parameter pup=0x%x\n",
		           "prodUpdate.c", 415, fileNo);
	return ret;

check_required:
	for (i = 0; i < 3; ++i) {
		if (paths[i] != SCE_NULL) {
			if (sceIoGetstat(paths[i], &st) < 0) {
				ret = PRODUPD_ERR_NO_PUP_FILE;
				pdDbgPrint("%s:%d: error: checking pre PUP file %s failure = 0x%x\n",
				           "prodUpdate.c", 476, paths[i], ret);
				break;
			}
			found = 1;
		}
	}
	if (!found && ret >= 0) {
		ret = PRODUPD_ERR_NO_PUP_FILE;
		pdDbgPrint("%s:%d: error: checking pre PUP file failure = 0x%x\n",
		           "prodUpdate.c", 486, ret);
	}
	pdDbgPrint("%s:%d: debug: PUP File: %s, %s, %s\n",
	           "prodUpdate.c", 412, paths[0], paths[1], paths[2]);
	if (ret < 0)
		pdDbgPrint("%s:%d: error: PUP update invalid parameter pup=0x%x\n",
		           "prodUpdate.c", 415, fileNo);
	return ret;
}
