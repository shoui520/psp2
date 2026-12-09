/*
 * NGP/kermit/src/application/manufacturing_updater/main.c
 *
 * Self-contained Sony manufacturing_updater (manu_updater_peri1, FW 2.000.081)
 * main control flow, IdStorage process/result logging, and SceProcessParam
 * (0x810010f8..0x8100175a).
 */

#include "manufacturing_updater.h"

/* ScePower / SceVshBridge imports used by main.c */
extern int scePowerCancelRequest(void);
extern int vshIdStorageReadLeaf(SceUInt16 leaf, void *buf);
extern int vshIdStorageWriteLeaf(SceUInt16 leaf, const void *buf);
extern int vshIdStorageFlush(void);

/* Exact 2.000.081 SceProcessParam (0x8101d70c) + preloadDisabled (0x8101d48c) */
typedef struct SceProcessParam200 {
	SceSize     size;
	SceUInt32   magic;
	SceUInt32   version;
	SceUInt32   fwVersion;
	const char *userMainThreadName;
	SceInt32    userMainThreadPriority;
	SceUInt32   userMainThreadStackSize;
	SceUInt32   userMainThreadAttribute;
	const char *processName;
	const SceUInt32 *preloadDisabled;
} SceProcessParam200;

static const SceUInt32 s_preloadDisabled = 0x01FB0000u;

const SceProcessParam200 sceProcessParam = {
	sizeof(SceProcessParam200),
	0x32505350u, /* 'PSP2' */
	3u,
	0x02000081u,
	SCE_NULL,
	0,
	0,
	0,
	"SceSafeMode",
	&s_preloadDisabled
};

/* Initialized in .data (0x81022000) */
char g_pupVersionText[20] = "Version 00.000    ";

/* 0x810010f8 (__cxa_pure_virtual) */
void __cxa_pure_virtual(void)
{
	__builtin_trap();
}

/* 0x810010fc */
static void led_blink_forever(SceUInt32 delayUs)
{
	for (;;) {
		sblUsPowerControl(7, 0);
		sblUsPowerControl(5, 0);
		sceKernelDelayThread(delayUs);
		sblUsPowerControl(7, 0);
		sblUsPowerControl(4, 0);
		sceKernelDelayThread(delayUs);
	}
}

/* 0x81001130 */
static int set_process_id(int status)
{
	SceUInt8 buf[512];
	SceUInt8 verifyBuf[512];
	int ret;

	ret = vshIdStorageReadLeaf(0x102u, buf);
	if (ret != 0) {
		sceClibPrintf("[ERROR]sceIdStorageReadLeaf() failure = 0x%x\n", ret);
		return ret;
	}

	buf[0x3E] = 27u; /* 0x1B: manufacturing updater process ID */
	buf[0x3F] = (status != 0) ? 4u : 1u;

	ret = vshIdStorageWriteLeaf(0x102u, buf);
	if (ret != 0) {
		sceClibPrintf("[ERROR]sceIdStorageWriteLeaf() failure = 0x%x\n", ret);
		return ret;
	}

	ret = vshIdStorageFlush();
	if (ret != 0) {
		sceClibPrintf("[ERROR]sceIdStorageFlush()failure = 0x%x\n", ret);
		return ret;
	}

	ret = vshIdStorageReadLeaf(0x102u, verifyBuf);
	if (ret != 0) {
		sceClibPrintf("[ERROR]sceIdStorageReadLeaf() failure = 0x%x\n", ret);
		return ret;
	}

	if (sceClibMemcmp(buf, verifyBuf, sizeof(buf)) != 0) {
		ret = (int)0x80010005u;
		sceClibPrintf("[ERROR]compare IdStorage data failure\n");
	} else {
		sceClibPrintf("[INFO]compare IdStorage data success\n");
	}
	return ret;
}

typedef struct IdStorageResultLeaf104 {
	SceUInt32 reserved0[4];       /* +0x000 */
	SceInt32  tryCount;           /* +0x010 */
	SceInt32  result;             /* +0x014 */
	SceUInt8  reserved1[0x13C];   /* +0x018 */
	SceInt32  detailResult;       /* +0x154 */
	SceUInt8  reserved2[0xA8];    /* +0x158..0x200 */
} IdStorageResultLeaf104;

/* 0x81001220 */
static int set_result(int resultCode, int detailCode)
{
	IdStorageResultLeaf104 leaf;
	SceUInt8 verifyBuf[512];
	SceInt32 prevTry;
	SceInt32 prevRes;
	int ret;

	ret = vshIdStorageReadLeaf(0x104u, &leaf);
	if (ret != 0) {
		sceClibPrintf("[ERROR]sceIdStorageReadLeaf() failure = 0x%x\n", ret);
		return ret;
	}

	if (leaf.tryCount == -1) {
		leaf.tryCount = 0;
		leaf.result = 0;
		prevTry = 0;
		prevRes = 0;
	} else {
		prevTry = leaf.tryCount;
		prevRes = leaf.result;
	}

	sceClibPrintf("[INFO]prev: result_index = 0x%x, try_count = 0x%x, result = 0x%x\n",
	              2, prevTry, prevRes);
	leaf.tryCount++;
	leaf.result = resultCode;
	sceClibPrintf("[INFO]current: result_index = 0x%x, try_count = 0x%x, result = 0x%x\n",
	              2, leaf.tryCount, resultCode);
	leaf.detailResult = detailCode;
	sceClibPrintf("[INFO]current: result_index = 0x%x, detail result = 0x%x\n",
	              2, detailCode);

	ret = vshIdStorageWriteLeaf(0x104u, &leaf);
	if (ret != 0) {
		sceClibPrintf("[ERROR]sceIdStorageWriteLeaf() failure = 0x%x\n", ret);
		return ret;
	}

	ret = vshIdStorageFlush();
	if (ret != 0) {
		sceClibPrintf("[ERROR]sceIdStorageFlush()failure = 0x%x\n", ret);
		return ret;
	}

	ret = vshIdStorageReadLeaf(0x104u, verifyBuf);
	if (ret != 0) {
		sceClibPrintf("[ERROR]sceIdStorageReadLeaf() failure = 0x%x\n", ret);
		return ret;
	}

	if (sceClibMemcmp(&leaf, verifyBuf, sizeof(leaf)) != 0) {
		ret = (int)0x80010005u;
		sceClibPrintf("[ERROR]compare IdStorage data failure\n");
	} else {
		sceClibPrintf("[INFO]compare IdStorage data success\n");
	}
	return ret;
}

typedef struct PupHeaderPrefix {
	SceUInt8  magic[16];
	SceUInt32 imageVersion;
	SceUInt8  rest[108];
} PupHeaderPrefix;

/* 0x81001330 */
int main(int argc, const char **argv)
{
	const char *mainPup = SCE_NULL;
	const char *optPup = SCE_NULL;
	SceIoStat stat;
	PupHeaderPrefix pupHdr;
	SceUInt8 safemodeClear = 0xFFu;
	int detailErr = 0;
	int stage = 0;
	int state = 0;
	int progress = 0;
	int ret;
	int statusRet;
	int i;

	scePowerCancelRequest();
	sblUsPowerControl(2, 1);
	sceClibPrintf("[INFO]%s start\n", "manufacturing_updater");

	ret = sblLibcStubHeapInit(0x1000000u);
	if (ret != 0) {
		sceClibPrintf("[ERROR] heap_init() failure = 0x%x\n", ret);
		return ret;
	}

	disp_init();

	if (argc <= 1) {
		if (sceIoGetstat("sd0:PSP2UPDAT.PUP.manu", &stat) == 0) {
			mainPup = "sd0:PSP2UPDAT.PUP.manu";
		} else if (sceIoGetstat("ux0:PSP2UPDAT.PUP.manu", &stat) == 0) {
			mainPup = "ux0:PSP2UPDAT.PUP.manu";
		} else {
			ret = (int)0x80010040u;
			sceClibPrintf("[ERROR]pup not found\n");
			goto after_update;
		}
		sceClibPrintf("[INFO] PUP : %s\n", mainPup);

		if (sceIoGetstat("sd0:PSP2UPDAT.PUP.preinst", &stat) == 0) {
			optPup = "sd0:PSP2UPDAT.PUP.preinst";
			sceClibPrintf("[INFO] optional PUP : %s\n", optPup);
		} else if (sceIoGetstat("ux0:PSP2UPDAT.PUP.preinst", &stat) == 0) {
			optPup = "ux0:PSP2UPDAT.PUP.preinst";
			sceClibPrintf("[INFO] optional PUP : %s\n", optPup);
		} else {
			optPup = SCE_NULL;
			sceClibPrintf("[INFO] optional pup not found. skipped\n");
		}
	} else {
		for (i = 0; i < argc; i++) {
			sceClibPrintf("[%d] : %s\n", i, argv[i]);
			if (i == 1)
				mainPup = argv[i];
		}
		optPup = SCE_NULL;
	}

	sblUsPowerControl(6, 0);
	sblUsPowerControl(4, 0);

	if (sblVshSetNvsData(4u, &safemodeClear, 1u) != 0)
		sceClibPrintf("[INFO] clean safemode flag failure. skipped\n");
	else
		sceClibPrintf("[INFO] clean safemode flag success\n");

	ret = umount_all();
	if (ret != 0) {
		sceClibPrintf("[ERROR]umount_all() failure = 0x%x\n", ret);
		goto after_update;
	}
	sceClibPrintf("[INFO]umount_all() success\n");

	ret = do_format();
	if (ret != 0) {
		sceClibPrintf("[ERROR]do_format() failure = 0x%x\n", ret);
		goto after_update;
	}
	sceClibPrintf("[INFO]do_format() success\n");

	if (mainPup == SCE_NULL) {
		ret = (int)0x80010002u;
		sceClibPrintf("[ERROR] parse version information failure = 0x%x\n", ret);
		goto after_update;
	}

	{
		SceUID fd = sceIoOpen(mainPup, SCE_O_RDONLY, 0606);
		if (fd < 0) {
			ret = fd;
			sceClibPrintf("[ERROR] open %s failure = 0x%x\n", mainPup, fd);
			sceClibPrintf("[ERROR] parse version information failure = 0x%x\n", ret);
			goto after_update;
		}
		if (sceIoRead(fd, &pupHdr, sizeof(pupHdr)) != (int)sizeof(pupHdr)) {
			ret = (int)0x80010005u;
			sceClibPrintf("[ERROR] read %s failure = 0x%x\n", mainPup, ret);
			sceIoClose(fd);
			sceClibPrintf("[ERROR] parse version information failure = 0x%x\n", ret);
			goto after_update;
		}
		{
			SceUInt32 ver = pupHdr.imageVersion;
			SceUInt32 major = ((ver >> 24) & 0xFu) + 10u * (ver >> 28);
			SceUInt32 minor = ((ver >> 16) & 0xFu) + 10u * ((ver >> 20) & 0xFu);
			sceClibSnprintf(g_pupVersionText, 19u, "Version %d.%02d", major, minor);
			sceClibPrintf("[INFO] version = 0x%x : %s\n", ver, g_pupVersionText);
		}
		sceIoClose(fd);
	}

	ret = do_update(mainPup, optPup);
	if (ret != 0)
		sceClibPrintf("[ERROR]do_update() failure = 0x%x\n", ret);
	else
		sceClibPrintf("[INFO]do_update() success\n");

after_update:
	statusRet = sblUsGetStatus(1, 0, &stage, &detailErr, &state, &progress);
	if (statusRet >= 0)
		sceClibPrintf("[INFO]detail_error = 0x%x\n", detailErr);
	else
		sceClibPrintf("[ERROR]get detail error failure = 0x%x\n", statusRet);

	sceClibPrintf("[INFO]set process id.\n");
	{
		int pidRet = set_process_id(ret);
		if (pidRet != 0) {
			ret = pidRet;
			sceClibPrintf("[ERROR]set process id failure = 0x%x\n", pidRet);
		} else {
			sceClibPrintf("[INFO]set process id done.\n");
		}
	}

	sceClibPrintf("[INFO]set result.\n");
	{
		int resRet = set_result(ret, detailErr);
		if (resRet != 0) {
			ret = resRet;
			sceClibPrintf("[ERROR]set result failure = 0x%x\n", resRet);
			sceClibPrintf("[ERROR]%s done = 0x%x\n", "manufacturing_updater", ret);
			led_blink_forever(200000u);
		}
	}
	sceClibPrintf("[INFO]set result done.\n");

	if (ret != 0) {
		sceClibPrintf("[ERROR]%s done = 0x%x\n", "manufacturing_updater", ret);
		led_blink_forever(200000u);
	}

	disp_term();
	sceClibPrintf("[INFO]finalize\n");
	sblUsPowerControl(3, 1);

	{
		int finRet = sceUpdaterFinalize(1);
		if (finRet != 0)
			sceClibPrintf("[ERROR]finalize failure = 0x%x\n", finRet);
		else
			sceClibPrintf("[INFO]finalize done\n");
	}

	sblUsPowerControl(5, 0);
	sceClibPrintf("[INFO]%s done = 0x%x\n", "manufacturing_updater", 0);
	sblLibcStubHeapTerm();
	return ret;
}
