/*
 * NGP/kermit/src/application/manufacturing_updater/update.c
 *
 * Self-contained PUP verification/flashing workflow & progress thread
 * (0x81001e44..0x81002244 in manu_updater_peri1.elf).
 */

#include "manufacturing_updater.h"

static SceUID s_progressMutex = -1;
static int    s_progressStop = 0;
static int    s_progressPercent = 0;

/* 0x81001e44 */
void progress_callback(int eventType, int errorCode, SceUpdaterProgressInfo info)
{
	sceClibPrintf(".");
	disp_set_progress(eventType, errorCode, info.currentPercent);
	sceKernelPowerTick(SCE_KERNEL_POWER_TICK_DEFAULT);
}

/* 0x81001e78 */
int progress_thread(SceSize args, void *argp)
{
	int stop;

	(void)args;
	(void)argp;

	for (;;) {
		sceKernelDelayThread(5000000u);
		sceKernelLockMutex(s_progressMutex, 1, SCE_NULL);
		stop = s_progressStop;
		sceKernelUnlockMutex(s_progressMutex, 1);
		if (stop != 0)
			break;
		sceClibPrintf(".");
		s_progressPercent += 5;
		disp_set_progress(4, 0, s_progressPercent);
		sceKernelPowerTick(SCE_KERNEL_POWER_TICK_DEFAULT);
	}

	sceKernelPowerTick(SCE_KERNEL_POWER_TICK_DEFAULT);
	return sceKernelExitThread(0);
}

/* 0x81001ee8 */
int do_update_pup(const char *pupPath)
{
	SceUpdaterAllocator alloc;
	SceUID thid;
	int ret;

	sceClibPrintf("[INFO]PUP : %s\n", pupPath);
	alloc.mallocFunc = sblLibcStubMalloc;
	alloc.freeFunc = sblLibcStubFree;
	alloc.memalignFunc = sblLibcStubMemalign;

	ret = sceUpdaterInitialize(&alloc);
	if (ret != 0) {
		sceClibPrintf("[ERROR]initialize failure = 0x%x\n", ret);
		goto cleanup;
	}
	sceClibPrintf("[INFO]initialize done\n");
	disp_set_status(3, 0, "");
#ifdef MANU_UPDATER_INTERACTIVE_UI
	sceClibPrintf("[INFO]enable progress notify\n");
#else
	sceClibPrintf("[INFO]enable progress nofity\n");
#endif
	sceUpdaterSetProgressCallback(progress_callback, 5000u);

	s_progressStop = 0;
	s_progressMutex = sceKernelCreateMutex("SceDiagManuUpdaterProgressMutex", 0, 0, SCE_NULL);
	if (s_progressMutex < 0) {
		sceClibPrintf("[ERROR]create mutex failure = 0x%x\n", s_progressMutex);
		ret = s_progressMutex;
		goto cleanup;
	}

	thid = sceKernelCreateThread("SceDiagManuUpdaterProgress",
	                             progress_thread, 0, 0x1000u, 0, 0, SCE_NULL);
	if (thid < 0) {
		ret = thid;
		sceClibPrintf("[ERROR]create thread failure = 0x%x\n", thid);
		goto cleanup;
	}

	sceClibPrintf("[INFO]verify data phase 1...\n");
	ret = sceKernelStartThread(thid, 0, SCE_NULL);
	if (ret < 0) {
		sceClibPrintf("[ERROR]start thread failure = 0x%x\n", ret);
		goto cleanup;
	}

	disp_set_status(4, 0, "verifying data phase 1\n");
	ret = sceUpdaterVerifyPup(pupPath);

	sceKernelLockMutex(s_progressMutex, 1, SCE_NULL);
	s_progressStop = 1;
	sceKernelUnlockMutex(s_progressMutex, 1);

	if (ret != 0) {
		sceClibPrintf("[ERROR]verify data phase 1 failure = 0x%x\n", ret);
		goto cleanup;
	}
	sceClibPrintf("[INFO]verify data phase 1 done\n");
	disp_set_progress(4, 0, 100);

	sceClibPrintf("[INFO]verify data phase 2...\n");
	disp_set_status(5, 0, "verifying data phase 2\n");
	ret = sceUpdaterInspectAllSpackage(pupPath);
	if (ret != 0) {
		sceClibPrintf("[ERROR]verify data phase 2 failure = 0x%x\n", ret);
		goto cleanup;
	}
	sceClibPrintf("[INFO]verify data phase 2 done\n");

	sceClibPrintf("[INFO]writing system firmware...\n");
	disp_set_status(6, 0, "writing system firmware\n");
	ret = sceUpdaterUpdateAllSpackage(pupPath);
	if (ret != 0) {
		sceClibPrintf("[ERROR]writing system firmware failure = 0x%x\n", ret);
		goto cleanup;
	}
	sceClibPrintf("[INFO]writing system firmware done\n");
	disp_set_progress(6, 0, 100);
	disp_set_status(7, 0, "writing system firmware done\n");

cleanup:
	if (s_progressMutex >= 0)
		sceKernelDeleteMutex(s_progressMutex);
	return ret;
}

/* 0x81002148 */
int do_update(const char *mainPup, const char *optPup)
{
	int detailErr = 0;
	int stage = 0;
	int state = 0;
	int progress = 0;
	int statusRet;
	int ret;

	sceClibPrintf("[INFO]initialize\n");
	ret = sceUpdaterSetUpdateMode(48);
	if (ret != 0) {
		sceClibPrintf("[ERROR]initialize failure = 0x%x\n", ret);
		goto error_detail;
	}
	sceClibPrintf("[INFO]initialize done\n");

	ret = do_update_pup(mainPup);
	if (ret != 0)
		goto error_detail;

	if (optPup != SCE_NULL) {
		if (sceUpdaterFinalize(2) != 0)
			sceClibPrintf("[ERROR]prepare install optional PUP failure\n");
		else
			sceClibPrintf("[INFO]prepare install optional PUP done\n");

		ret = do_update_pup(optPup);
		if (ret != 0)
			goto error_detail;
	}

	sceClibPrintf("[INFO]update mode off\n");
	ret = sceUpdaterSetUpdateMode(255);
	if (ret == 0) {
		sceClibPrintf("[INFO]update mode off done.\n");
		return 0;
	}
	sceClibPrintf("[ERROR]update mode off failure = 0x%x\n", ret);

error_detail:
	statusRet = sblUsGetStatus(1, 0, &stage, &detailErr, &state, &progress);
	if (statusRet >= 0)
		sceClibPrintf("[INFO]detail_error = 0x%x\n", detailErr);
	else
		sceClibPrintf("[ERROR]get detail error failure = 0x%x\n", statusRet);
	return ret;
}
