/*
 * Extended DebugFlags helpers (NPXS10025 0x81006876..0x81007154).
 * Reads/writes debug_param.ini ("DummyMode") under AppDataMount.
 */
#include "near_debug_flags.h"

#include <file/localfile.h>
#include <std/stdlib.h>
#include <std/string.h>

extern "C" {
int vshSblSsIsDevelopmentMode(void);
int vshSblQafMgrIsAllowNearTest(void);
int vshSblAimgrIsCEX(void);
int vshSblAimgrIsDEX(void);
}

namespace near_common {

struct DebugIniAllocContext {
	SceUInt32 reserved[3];
	int allocCount;
	int freeCount;

	DebugIniAllocContext() : allocCount(0), freeCount(0)
	{
		reserved[0] = 0;
		reserved[1] = 0;
		reserved[2] = 0;
	}
};

static void *debugIniAlloc(SceSize size, void *userData)
{
	void *ptr = sce_paf_malloc(size);
	++static_cast<DebugIniAllocContext *>(userData)->allocCount;
	return ptr;
}

static void debugIniFree(void *ptr, void *userData)
{
	if (ptr != NULL)
		++static_cast<DebugIniAllocContext *>(userData)->freeCount;
	sce_paf_free(ptr);
}

static inline int buildDebugParamPath(paf::string *outPath)
{
	int ret = AppDataMount::GetInstance()->GetMountPoint(outPath);
	if (ret != 0)
		return ret;
	*outPath += "debug_param.ini";
	return 0;
}

static int readDummyModeFromIni(const paf::string &path, int *outVal)
{
	IniConfig cfg;
	IniAllocatorOps ops;
	DebugIniAllocContext allocCtx;
	ops.alloc = debugIniAlloc;
	ops.free = debugIniFree;
	cfg.ops = &ops;
	cfg.context = &allocCtx;
	IniFileProcessor ini;

	int val = 0;
	if (paf::LocalFile::Exists(path.c_str())) {
		if (ini.initialize(&cfg) == 0 && ini.open(path.c_str(), "r", 0) == 0) {
			char buf[256];
			if (ini.get("DummyMode", buf, sizeof(buf), 0) == 0) {
				char *end = NULL;
				val = (int)sce_paf_strtol(buf, &end, 10);
				if (end == buf)
					val = 0;
			}
		}
		ini.close();
		ini.terminate();
	} else {
		if (ini.initialize(&cfg) == 0 && ini.create(path.c_str(), "rw", 0) == 0)
			ini.set("DummyMode", "0");
		ini.flush();
		ini.close();
		ini.terminate();
		val = 0;
	}
	*outVal = val;
	return 0;
}

/* 0x81006876 */
int debugFlagsInit(DebugFlags *flags)
{
	flags->useUx0Dummy = false;
	flags->dummyDatabase = false;
	flags->dummyTitle = false;
	flags->dummyGift = false;
	flags->dummyLocation = false;
	flags->dummyServer = false;
	flags->debugMode = false;
	flags->allowNearTest = true;

	int isDev = vshSblSsIsDevelopmentMode();
	int qaf = vshSblQafMgrIsAllowNearTest();
	bool allowNearTest = (qaf > 0);
	int cexRes = vshSblAimgrIsCEX();
	bool isCex = (cexRes == 1);
	if (cexRes < 0)
		isCex = false;
	int dexRes = vshSblAimgrIsDEX();
	bool isDex = (dexRes == 1);
	if (dexRes < 0)
		isDex = false;

	int dummyMode = 0;
	paf::string path;
	if (buildDebugParamPath(&path) == 0)
		readDummyModeFromIni(path, &dummyMode);

	bool allOn = false;
	bool devPartial = false;
	if (isCex) {
		flags->allowNearTest = false;
		if (isDev != 0) {
			allOn = true;
		} else if (allowNearTest) {
			flags->allowNearTest = true;
			allOn = (dummyMode != 0);
		} else {
			flags->allowNearTest = false;
		}
	} else if (isDex) {
		flags->allowNearTest = false;
		if (isDev != 0) {
			allOn = true;
		} else if (allowNearTest) {
			flags->allowNearTest = true;
			allOn = (dummyMode != 0);
		} else {
			flags->allowNearTest = false;
			allOn = true;
		}
	} else if (isDev != 0) {
		if (allowNearTest) {
			flags->allowNearTest = true;
			devPartial = (dummyMode != 0);
		} else {
			flags->allowNearTest = false;
			devPartial = true;
		}
	} else if (allowNearTest) {
		flags->allowNearTest = true;
		allOn = (dummyMode != 0);
	} else {
		flags->allowNearTest = false;
		allOn = true;
	}

	if (allOn) {
		flags->debugMode = true;
		flags->dummyServer = true;
		flags->dummyLocation = true;
		flags->dummyGift = true;
		flags->dummyTitle = true;
		flags->dummyDatabase = true;
		flags->useUx0Dummy = true;
	} else if (devPartial) {
		flags->debugMode = true;
		flags->dummyServer = true;
		flags->dummyLocation = true;
		flags->dummyGift = true;
		flags->dummyTitle = true;
		flags->dummyDatabase = true;
		flags->useUx0Dummy = false;
	} else {
		flags->debugMode = false;
		flags->dummyServer = false;
		flags->dummyLocation = false;
		flags->dummyGift = false;
		flags->dummyTitle = false;
		flags->dummyDatabase = false;
		flags->useUx0Dummy = false;
	}
	return 0;
}

/* 0x81006b86 */
int debugFlagsCopy(const DebugFlags *src, DebugFlags *dst)
{
	if (dst == NULL)
		return -1;
	dst->debugMode = src->debugMode;
	dst->dummyServer = src->dummyServer;
	dst->dummyLocation = src->dummyLocation;
	dst->dummyGift = src->dummyGift;
	dst->dummyTitle = src->dummyTitle;
	dst->dummyDatabase = src->dummyDatabase;
	dst->useUx0Dummy = src->useUx0Dummy;
	dst->allowNearTest = src->allowNearTest;
	return 0;
}

/* 0x81006bb4 */
int debugFlagsWriteDummyMode(DebugFlags *flags, bool enabled)
{
	(void)flags;
	paf::string path;
	if (buildDebugParamPath(&path) != 0)
		return -1;

	IniConfig cfg;
	IniAllocatorOps ops;
	DebugIniAllocContext allocCtx;
	ops.alloc = debugIniAlloc;
	ops.free = debugIniFree;
	cfg.ops = &ops;
	cfg.context = &allocCtx;
	IniFileProcessor ini;

	int ret = 0;
	if (paf::LocalFile::Exists(path.c_str())) {
		ret = ini.initialize(&cfg);
		if (ret == 0) {
			ret = ini.open(path.c_str(), "rw", 0);
			if (ret == 0) {
				char val[2];
				sce_paf_strncpy(val, enabled ? "1" : "0", sizeof(val));
				ret = ini.set("DummyMode", val);
			}
		}
		ini.close();
		ini.terminate();
	}
	return ret;
}

/* 0x81006d44 */
int debugFlagsReadDummyMode(DebugFlags *flags, bool *outEnabled)
{
	(void)flags;
	*outEnabled = false;
	paf::string path;
	int ret = buildDebugParamPath(&path);
	if (ret != 0)
		return ret;

	IniConfig cfg;
	IniAllocatorOps ops;
	DebugIniAllocContext allocCtx;
	ops.alloc = debugIniAlloc;
	ops.free = debugIniFree;
	cfg.ops = &ops;
	cfg.context = &allocCtx;
	IniFileProcessor ini;

	if (paf::LocalFile::Exists(path.c_str())) {
		ret = ini.initialize(&cfg);
		if (ret == 0) {
			ret = ini.open(path.c_str(), "r", 0);
			if (ret == 0) {
				char buf[256];
				ret = ini.get("DummyMode", buf, sizeof(buf), 0);
				if (ret == 0) {
					char *end = NULL;
					long val = sce_paf_strtol(buf, &end, 10);
					*outEnabled = (end != buf && val != 0);
				}
			}
		}
		ini.close();
		ini.terminate();
	}
	return ret;
}

/* 0x81006f4c */
bool debugFlagsGetDummyServer()
{
	return DebugFlags::GetInstance()->dummyServer;
}

/* 0x81006fb4 */
bool debugFlagsGetDummyLocation()
{
	return DebugFlags::GetInstance()->dummyLocation;
}

/* 0x8100701c */
bool debugFlagsGetDummyGift()
{
	return DebugFlags::GetInstance()->dummyGift;
}

/* 0x81007084 */
bool debugFlagsGetDummyTitle()
{
	return DebugFlags::GetInstance()->dummyTitle;
}

/* 0x810070ec */
bool debugFlagsGetAllowNearTest()
{
	return DebugFlags::GetInstance()->allowNearTest;
}

} /* namespace near_common */
