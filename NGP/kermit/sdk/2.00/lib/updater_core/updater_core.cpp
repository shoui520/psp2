/*
 * NGP/kermit/sdk/2.00/lib/updater_core/updater_core.cpp
 *
 * Self-contained SceUpdaterCore public C API, logging, allocator hooks,
 * and base C++ object lifecycle (0x810027f0..0x81002d36, 0x8101adb8..0x8101adc4).
 */

#include "updater_core_internal.h"

/* Initialized in .data (0x8102201C) */
SceUID g_updaterLogFd = -1;

/* Zero-initialized globals (.bss) */
int                        g_updaterState = 0;
SceUpdaterMallocFunc       g_updaterMalloc = SCE_NULL;
SceUpdaterFreeFunc         g_updaterFree = SCE_NULL;
SceUpdaterMemalignFunc     g_updaterMemalign = SCE_NULL;
UpdateManager             *g_updateManager = SCE_NULL;
SceUInt32                  g_progressIntervalMs = 0;
int                        g_updatePhaseCounter = 0;
SceUpdaterProgressCallback g_progressCallback = SCE_NULL;
void                      *g_channelSentinel = SCE_NULL;
SceUInt32                  g_progressElapsedAccumMs = 0;

/* Custom C++ operator new/delete routing to Sony's registered allocator (0x81002cf0 / 0x81002d00) */
void *operator new(__SIZE_TYPE__ size)
{
	return updaterAlloc((SceSize)size);
}

void operator delete(void *ptr)
{
	updaterFree(ptr);
}

/* 0x81002cf0 */
void *updaterAlloc(SceSize size)
{
	return g_updaterMalloc(size);
}

/* 0x81002d00 */
void updaterFree(void *ptr)
{
	g_updaterFree(ptr);
}

/* 0x81002d10 */
void updaterSyncPreHook(void)
{
}

/* 0x81002d14 */
void updaterSyncPostHook(void)
{
}

/* 0x81002d18 */
const char *updaterGetDefaultPupPath(void)
{
	return "ud0:/PSP2UPDATE/PSP2UPDAT.PUP";
}

/* 0x81002d24 */
const char *updaterGetDefaultSwuPath(void)
{
	return "ud0:/PSP2UPDATE/psp2swu.self";
}

/* 0x8101adb8 / 0x8101adc4 */
UpdaterObjectBase::~UpdaterObjectBase()
{
}

/* 0x8100282c */
unsigned int updaterLog(const char *fmt, ...)
{
	char dst[2048];
	va_list ap;
	SceSize len;

	if (g_updaterLogFd < 0)
		return 0u;

	va_start(ap, fmt);
	len = (SceSize)sceClibVsnprintf(dst, sizeof(dst), fmt, ap);
	va_end(ap);

	return (sceIoWrite(g_updaterLogFd, dst, len) < 0) ? (unsigned int)SCE_UPDATER_ERR_LOG_WRITE : 0u;
}

/* 0x810027f0 */
extern "C" int sceUpdaterSetUpdateMode(int mode)
{
	UpdateModeController ctrl;

	return ctrl.setUpdateMode(mode);
}

/* 0x81002898 */
extern "C" int sceUpdaterVerifyPup(const char *pupPath)
{
	PupVerifier verifier;
	int ret;

	ret = verifier.checkPrerequisites();
	if (ret != 0) {
		updaterLog("ERROR : ");
		updaterLog("0x%08x (%d) : %x\n", UPDATER_LOG_TAG_API, 344, ret);
		return ret;
	}
	if (pupPath == SCE_NULL) {
		updaterLog("ERROR : ");
		updaterLog("0x%08x (%d)\n", UPDATER_LOG_TAG_API, 349);
		return SCE_UPDATER_ERR_INVALID_ARG;
	}
	return verifier.verifyPup(pupPath);
}

/* 0x81002930 */
extern "C" int sceUpdaterGetProgress(SceUpdaterProgressInfo *outInfo)
{
	if ((unsigned int)g_updaterState <= 2u || g_updaterState == 4 || g_updaterState == 6) {
		updaterLog("ERROR : ");
		updaterLog("0x%08x (%d) : %d\n", UPDATER_LOG_TAG_API, 293, g_updaterState);
		return SCE_UPDATER_ERR_INVALID_STATE;
	}
	if (outInfo == SCE_NULL) {
		updaterLog("ERROR : ");
		updaterLog("0x%08x (%d)\n", UPDATER_LOG_TAG_API, 298);
		return SCE_UPDATER_ERR_INVALID_ARG;
	}
	return g_updateManager->getProgress(outInfo);
}

/* 0x810029c0 */
extern "C" int sceUpdaterInspectAllSpackage(const char *pupPath)
{
	int ret;

	if (g_updaterState == 0 || g_updaterState == 2 ||
	    g_updaterState == 3 || g_updaterState == 5) {
		updaterLog("ERROR : ");
		updaterLog("0x%08x (%d) : %d\n", UPDATER_LOG_TAG_API, 238, g_updaterState);
		return SCE_UPDATER_ERR_INVALID_STATE;
	}
	if (pupPath == SCE_NULL) {
		updaterLog("ERROR : ");
		updaterLog("0x%08x (%d)\n", UPDATER_LOG_TAG_API, 243);
		return SCE_UPDATER_ERR_INVALID_ARG;
	}
	g_updaterState = 5;
	ret = g_updateManager->inspectAllSpackage(pupPath);
	g_updaterState = 6;
	return ret;
}

/* 0x81002a58 */
extern "C" int sceUpdaterUpdateAllSpackage(const char *pupPath)
{
	int ret;

	if (g_updaterState == 5 || (unsigned int)g_updaterState <= 3u) {
		updaterLog("ERROR : ");
		updaterLog("0x%08x (%d) : %d\n", UPDATER_LOG_TAG_API, 196, g_updaterState);
		return SCE_UPDATER_ERR_INVALID_STATE;
	}
	if (pupPath == SCE_NULL) {
		updaterLog("ERROR : ");
		updaterLog("0x%08x (%d)\n", UPDATER_LOG_TAG_API, 201);
		return SCE_UPDATER_ERR_INVALID_ARG;
	}
	g_updaterState = 3;
	ret = g_updateManager->updateAllSpackage(pupPath);
	g_updaterState = 4;
	return ret;
}

/* 0x81002aec */
extern "C" int sceUpdaterFinalize(int mode)
{
	UpdateModeController ctrl;

	if (g_updaterState == 2 || g_updaterState == 0) {
		updaterLog("ERROR : ");
		updaterLog("0x%08x (%d) : %d\n", UPDATER_LOG_TAG_API, 147, g_updaterState);
		return SCE_UPDATER_ERR_INVALID_STATE;
	}

	int powerFlags = g_updateManager->getPowerFlags();
	g_updateManager->clearGroups();
	if (g_updateManager != SCE_NULL)
		delete g_updateManager;
	g_updaterState = 2;
	return ctrl.finalizePower((SceUInt32)mode, powerFlags);
}

/* 0x81002b9c */
extern "C" int sceUpdaterInitialize(const SceUpdaterAllocator *alloc)
{
	if (g_updaterState == 1 || g_updaterState == 3 ||
	    g_updaterState == 4 || g_updaterState == 5 || g_updaterState == 6) {
		updaterLog("ERROR : ");
		updaterLog("0x%08x (%d) : %d\n", UPDATER_LOG_TAG_API, 98, g_updaterState);
		return SCE_UPDATER_ERR_INVALID_STATE;
	}
	if (alloc == SCE_NULL) {
		updaterLog("ERROR : ");
		updaterLog("0x%08x (%d)\n", UPDATER_LOG_TAG_API, 103);
		return SCE_UPDATER_ERR_INVALID_ARG;
	}
	if (alloc->mallocFunc == SCE_NULL) {
		updaterLog("ERROR : ");
		updaterLog("0x%08x (%d)\n", UPDATER_LOG_TAG_API, 107);
		return SCE_UPDATER_ERR_INVALID_ARG;
	}
	if (alloc->freeFunc == SCE_NULL) {
		updaterLog("ERROR : ");
		updaterLog("0x%08x (%d)\n", UPDATER_LOG_TAG_API, 111);
		return SCE_UPDATER_ERR_INVALID_ARG;
	}
	if (alloc->memalignFunc == SCE_NULL) {
		updaterLog("ERROR : ");
		updaterLog("0x%08x (%d)\n", UPDATER_LOG_TAG_API, 115);
		return SCE_UPDATER_ERR_INVALID_ARG;
	}

	g_updaterMalloc = alloc->mallocFunc;
	g_updaterFree = alloc->freeFunc;
	g_updaterMemalign = alloc->memalignFunc;
	g_updateManager = new UpdateManager();
	g_updaterState = 1;
	return 0;
}

/* 0x81002cd8 */
extern "C" void sceUpdaterSetProgressCallback(SceUpdaterProgressCallback cb, SceUInt32 intervalMs)
{
	g_progressCallback = cb;
	g_progressIntervalMs = intervalMs;
}
