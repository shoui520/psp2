/*
 * NGP/kermit/src/application/factTest/pupUpdate.c
 *
 * Factory auto-PUP firmware updater thread (factPupUpdateThread) triggered
 * during factTest startup if a matching update config & PUP exist on sd0:/ux0:.
 */

#include "factTest.h"

static volatile int s_updateFinished = 1;
static int s_updateHasDisplay = 1;
static int s_updateIsSd0      = 1;

static int _factPupUpdateThread(SceSize args, void *argp)
{
	FactPupUpdateConfig cfg;
	char confPath[128];
	int ret, pct = 0, err = 0;

	(void)args;
	(void)argp;

	memset(&cfg, 0, sizeof(cfg));
	snprintf(confPath, sizeof(confPath), "%sPSP2UPDAT.CFG",
	         s_updateIsSd0 ? "sd0:" : pdFactGetMediaRoot());

	ret = pdTestPupCheckPreCond(confPath, &cfg);
	if (ret <= 0 || !cfg.updateEnabled) {
		/* No auto-update requested or precondition not met */
		s_updateFinished = 1;
		return 0;
	}

	if (s_updateHasDisplay)
		pdTestPupDisplayInit("PUP Auto update");

	ret = pdLibPupUpdateStart(cfg.pupPath[0] ? cfg.pupPath : "sd0:PSP2UPDAT.PUP",
	                          cfg.formatEnabled ? 1 : 0);
	PD_LOG_DBG("pupUpdate.c", 110, "_updateBegin() = %08x\n", ret);
	if (ret < 0) {
		PD_LOG_ERR("pupUpdate.c", 114, "Auto Update Error (%08x)\n", ret);
		if (s_updateHasDisplay)
			pdUpdaterDispSetError(ret, "Auto Update Error", 0);
		s_updateFinished = 1;
		return ret;
	}

	while (pct < 100) {
		pdLibPupUpdateGetProgress(&pct, &err);
		PD_LOG_DBG("pupUpdate.c", 126, "Update Status %d\n", pct);
		if (s_updateHasDisplay)
			pdTestPupDisplayProgress(pct, "Initializing system");
		if (err < 0) {
			PD_LOG_ERR("pupUpdate.c", 132, "Auto Update Error (%08x)\n", err);
			break;
		}
		sceKernelDelayThread(100000);
	}

	if (err >= 0) {
		puts("writing system firmware done\n");
		vshIdStorageFlush();
	}

	s_updateFinished = 1;
	return err;
}

int pdTestUpdateStartThread(int hasDisplay, int isSd0)
{
	SceUID tid;
	int ret;

	s_updateHasDisplay = hasDisplay;
	s_updateIsSd0      = isSd0;
	s_updateFinished   = 0;

	tid = sceKernelCreateThread("factPupUpdateThread", _factPupUpdateThread,
	                            0x70, 0x8000, 0, 0, SCE_NULL);
	if (tid < 0) {
		PD_LOG_ERR("pupUpdate.c", 172, "sceKernelCreateThread() : ret=0x%08x\n", tid);
		s_updateFinished = 1;
		return tid;
	}

	ret = sceKernelStartThread(tid, 0, SCE_NULL);
	if (ret < 0) {
		PD_LOG_ERR("pupUpdate.c", 180, "sceKernelStartThread() : ret=0x%08x\n", ret);
		sceKernelDeleteThread(tid);
		s_updateFinished = 1;
		return ret;
	}
	return 0;
}

int pdTestUpdateIsFinished(void)
{
	return s_updateFinished;
}
