/*
 * NGP/kermit/src/application/battCheck/main.c
 *
 * Self-contained clean C reimplementation of Sony's factory battery-level
 * verification application (battCheck, SDK 3.650.011, SVN rev 10828).
 *
 * Matches battCheck_3.650.011.elf (0x8100030c..0x81000d3c):
 *   - readConfigFile      (0x8100030c)
 *   - _batteryCheckThread (0x810004e0)
 *   - _dispThread         (0x810005f4)
 *   - main                (0x81000b30)
 */

#include "kermit_types.h"
#include "sce_kernel.h"
#include "sce_gxm.h"
#include "sce_devices.h"
#include "sce_dbgfont.h"

/* Display & framebuffer geometry */
#define DISP_WIDTH              960
#define DISP_HEIGHT             544
#define DISP_PITCH              960
#define DISP_FB_SIZE            (DISP_PITCH * DISP_HEIGHT * 4) /* 0x1FE000 */
#define DISP_MEMBLOCK_SIZE      0x400000u

/* Thread configuration */
#define DISP_THREAD_PRIO        0x100000E0
#define BATT_THREAD_PRIO        0x10000100
#define THREAD_STACK_SIZE       0x40000u
#define THREAD_CPU_AFFINITY     0x70000

/* Config & defaults */
#define CONFIG_FILE_PATH        "ux0:battConfig.txt"
#define CONFIG_LINE_MAX         128
#define DEFAULT_MIN_PERCENT     65
#define DEFAULT_MAX_PERCENT     75
#define BATT_POLL_INTERVAL_US   1000000u

/* Colors (A8B8G8R8) */
#define COLOR_WHITE             0x00FFFFFFu
#define COLOR_RED               0x000000FFu

/* Version metadata */
#define MANU_VERSION            0x05096201u
#define BATTCHECK_VERSION_STR   "battCheck: 10828"

#define SCE_KERNEL_POWER_TICK_DEFAULT 0

/* Battery judgment states */
typedef enum BattJudge {
	BATT_JUDGE_DEFAULT  = 0,
	BATT_JUDGE_OK       = 1,
	BATT_JUDGE_NG_UNDER = 2,
	BATT_JUDGE_NG_OVER  = 3,
	BATT_JUDGE_NUM      = 4
} BattJudge;

typedef struct BattJudgeStrEntry {
	SceInt32    judge;
	const char *str;
} BattJudgeStrEntry;

typedef struct BattCheckState {
	SceInt32  judge;
	SceUInt16 batteryPercent;
	SceUInt16 minPercent;
	SceUInt16 maxPercent;
	SceUInt16 pad;
	SceInt32  loopCnt;
	SceInt32  errCnt;
	SceInt32  lastErr;
} BattCheckState;

/* =========================================================================
 * Sony SceProcessParam / SceLibcParam (exported via NID 0x70FBA1E7)
 * ========================================================================= */
typedef struct SceLibcParamExt {
	SceUInt32 size;
	SceUInt32 unk04;
	SceUInt32 reserved[4];
} SceLibcParamExt;

typedef struct SceLibcNewReplace {
	SceUInt32 size;
	SceUInt32 unk04;
	SceUInt32 reserved[8];
} SceLibcNewReplace;

typedef struct SceLibcMallocReplace {
	SceUInt32 size;
	SceUInt32 unk04;
	SceUInt32 reserved[11];
} SceLibcMallocReplace;

typedef struct SceLibcParam {
	SceUInt32                   size;
	SceUInt32                   unk04;
	SceUInt32                  *heapSize;
	SceUInt32                  *heapInitialSize;
	SceUInt32                  *heapExtendedAlloc;
	SceUInt32                  *heapDelayedAlloc;
	SceUInt32                   sdkVersion;
	SceUInt32                   unk1c;
	const SceLibcMallocReplace *mallocReplace;
	const SceLibcNewReplace    *newReplace;
	SceUInt32                   reserved[3];
	const SceLibcParamExt      *paramExt;
} SceLibcParam;

typedef struct SceProcessParam {
	SceUInt32           size;
	SceUInt32           magic;
	SceUInt32           version;
	SceUInt32           fwVersion;
	const char         *userMainThreadName;
	const SceInt32     *userMainThreadPriority;
	const SceUInt32    *userMainThreadStackSize;
	const SceUInt32    *userMainThreadAttribute;
	const char         *processName;
	const SceUInt32    *processPreloadDisabled;
	const SceInt32     *userMainThreadCpuAffinityMask;
	const SceLibcParam *libcParam;
	SceUInt32           unk30;
} SceProcessParam;

static const SceLibcParamExt s_libcParamExt = {
	0x18u, 1u, { 0u }
};

static const SceLibcNewReplace s_libcNewReplace = {
	0x28u, 1u, { 0u }
};

static const SceLibcMallocReplace s_libcMallocReplace = {
	0x34u, 1u, { 0u }
};

static const SceUInt32 s_processPreloadDisabled = 0x03DA0000u;

SceUInt32 sceLibcHeapInitialSize   = 0x00040000u;
SceUInt32 sceLibcHeapExtendedAlloc = 1u;
SceUInt32 sceLibcHeapSize          = 0x02000000u;

static const SceLibcParam s_sceLibcParam = {
	sizeof(SceLibcParam),
	0u,
	&sceLibcHeapSize,
	&sceLibcHeapInitialSize,
	&sceLibcHeapExtendedAlloc,
	SCE_NULL,
	0x03650011u,
	9u,
	&s_libcMallocReplace,
	&s_libcNewReplace,
	{ 0u, 0u, 0u },
	&s_libcParamExt
};

const SceProcessParam sceProcessParam = {
	sizeof(SceProcessParam),
	0x32505350u, /* 'PSP2' */
	6u,
	0x03650011u,
	SCE_NULL,
	SCE_NULL,
	SCE_NULL,
	SCE_NULL,
	SCE_NULL,
	&s_processPreloadDisabled,
	SCE_NULL,
	&s_sceLibcParam,
	0u
};

/* =========================================================================
 * Application State & Lookup Tables
 * ========================================================================= */
static const BattJudgeStrEntry s_judgeTable[BATT_JUDGE_NUM] = {
	{ BATT_JUDGE_DEFAULT,  "DEFAULT"  },
	{ BATT_JUDGE_OK,       "OK"       },
	{ BATT_JUDGE_NG_UNDER, "NG_UNDER" },
	{ BATT_JUDGE_NG_OVER,  "NG_OVER"  }
};

static BattCheckState s_battState;
static SceUInt32      s_prevButtons;
static SceUInt32      s_currButtons;

/* =========================================================================
 * Internal Helpers (inlined by GCC -O2 into readConfigFile / _dispThread)
 * ========================================================================= */
static int readConfigLine(SceUID fd, char *buf, int maxLen)
{
	int count = 0;
	char ch = 0;
	int ret;

	memset(buf, 0, (size_t)maxLen);
	while (1) {
		ret = sceIoRead(fd, &ch, 1u);
		if (ret <= 0) {
			if (ret != 0)
				return ret;
			return (int)strlen(buf);
		}
		if (ch == '\n' || ch == '\r') {
			buf[count] = '\0';
			sceIoRead(fd, &ch, 1u);
			if (ch != '\r' && ch != '\n')
				sceIoLseek(fd, -1, SCE_SEEK_CUR);
			return count + 1;
		}
		buf[count++] = ch;
		if (count == maxLen)
			return count;
	}
}

static void getJudgeString(SceInt32 judge, char *outBuf, size_t outSize)
{
	if ((SceUInt32)judge < BATT_JUDGE_NUM) {
		strncpy(outBuf, s_judgeTable[judge].str, outSize - 1);
		outBuf[outSize - 1] = '\0';
	} else {
		printf("%s:%d: error: Judege Error, judege=%d\n", "main.c", 563, judge);
	}
}

/* =========================================================================
 * 0x8100030c: Config File Parser (ux0:battConfig.txt)
 * ========================================================================= */
static int readConfigFile(void)
{
	SceUID fd;
	char lineBuf[CONFIG_LINE_MAX];
	char tokBuf[CONFIG_LINE_MAX];
	int lineLen;
	char *key;
	char *val;

	fd = sceIoOpen(CONFIG_FILE_PATH, SCE_O_RDONLY, 0);
	if (fd < 0) {
		printf("%s:%d: error: sceIoOpen(), ret=0x%08x, file=%s\n",
		       "main.c", 656, fd, CONFIG_FILE_PATH);
		return fd;
	}

	while (1) {
		memset(lineBuf, 0, sizeof(lineBuf));
		lineLen = readConfigLine(fd, lineBuf, CONFIG_LINE_MAX);
		if (lineLen == CONFIG_LINE_MAX || lineLen <= 0)
			break;
		if (lineBuf[0] == '\0' || lineBuf[0] == '#')
			continue;

		strncpy(tokBuf, lineBuf, sizeof(tokBuf));
		key = strtok(tokBuf, " ");
		if (key == SCE_NULL)
			continue;

		if (strcmp(key, "min") == 0) {
			val = strtok(SCE_NULL, " ");
			if (val != SCE_NULL)
				s_battState.minPercent = (SceUInt16)_Stoul(val, SCE_NULL, 10);
		} else if (strcmp(key, "max") == 0) {
			val = strtok(SCE_NULL, " ");
			if (val != SCE_NULL)
				s_battState.maxPercent = (SceUInt16)_Stoul(val, SCE_NULL, 10);
		}
	}

	sceIoClose(fd);
	return fd;
}

/* =========================================================================
 * 0x810004e0: Battery Polling & Judgment Thread (_batteryCheckThread)
 * ========================================================================= */
static int _batteryCheckThread(SceSize args, void *argp)
{
	SceUInt16 prevPercent = 0;
	SceInt32  prevJudge = BATT_JUDGE_DEFAULT;
	int ret;

	(void)args;
	(void)argp;

	s_battState.judge = BATT_JUDGE_DEFAULT;
	s_battState.batteryPercent = 0;
	s_battState.minPercent = 0;
	s_battState.maxPercent = 0;
	s_battState.loopCnt = 0;
	s_battState.errCnt = 0;
	s_battState.lastErr = 0;

	ret = readConfigFile();
	if (ret < 0) {
		s_battState.minPercent = DEFAULT_MIN_PERCENT;
		s_battState.maxPercent = DEFAULT_MAX_PERCENT;
	}

	while (1) {
		SceUInt16 curPercent;

		ret = scePowerGetBatteryLifePercent();
		if (ret < 0) {
			printf("%s:%d: error: scePowerGetBatteryLifePercent(), ret=0x%08x\n",
			       "main.c", 453, ret);
			s_battState.lastErr = ret;
			s_battState.errCnt++;
		}

		curPercent = (SceUInt16)ret;
		s_battState.batteryPercent = curPercent;

		if (prevPercent != curPercent) {
			if (curPercent < s_battState.minPercent) {
				if (prevJudge != BATT_JUDGE_NG_UNDER) {
					prevJudge = BATT_JUDGE_NG_UNDER;
					s_battState.judge = BATT_JUDGE_NG_UNDER;
				} else {
					prevJudge = s_battState.judge;
				}
			} else if (curPercent <= s_battState.maxPercent) {
				if (prevJudge != BATT_JUDGE_OK) {
					prevJudge = BATT_JUDGE_OK;
					s_battState.judge = BATT_JUDGE_OK;
				} else {
					prevJudge = s_battState.judge;
				}
			} else {
				if (prevJudge != BATT_JUDGE_NG_OVER) {
					prevJudge = BATT_JUDGE_NG_OVER;
					s_battState.judge = BATT_JUDGE_NG_OVER;
				} else {
					prevJudge = s_battState.judge;
				}
			}
			prevPercent = curPercent;
		}

		sceKernelDelayThread(BATT_POLL_INTERVAL_US);
		s_battState.loopCnt++;
	}

	return 0;
}

/* =========================================================================
 * 0x810005f4: Display Rendering & Input Thread (_dispThread)
 * ========================================================================= */
static int _dispThread(SceSize args, void *argp)
{
	SceUID memUid;
	void *fbBase[2];
	SceDbgFontConfig fontCfg;
	SceDbgFontFrameBufInfo dbgFb;
	SceDisplayFrameBuf dispParam;
	SceCtrlData padData;
	char judgeStr[32];
	char lineBuf[64];
	int ret;

	(void)args;
	(void)argp;

	memUid = sceKernelAllocMemBlock("dispFrameBuffer",
	                                SCE_KERNEL_MEMBLOCK_TYPE_USER_CDRAM_RW,
	                                DISP_MEMBLOCK_SIZE,
	                                SCE_NULL);
	if (memUid < 0) {
		printf("%s:%d: error: sceKernelAllocMemBlock(), ret=0x%08x\n",
		       "main.c", 233, memUid);
		memUid = -1;
	} else {
		ret = sceKernelGetMemBlockBase(memUid, &fbBase[0]);
		if (ret < 0) {
			printf("%s:%d: error: sceKernelGetMemBlockBase(), ret=0x%08x\n",
			       "main.c", 240, ret);
		} else {
			fbBase[1] = (char *)fbBase[0] + DISP_FB_SIZE;
			fontCfg.fontSize = SCE_DBGFONT_FONTSIZE_LARGE;
			ret = sceDbgFontInit(&fontCfg);
			if (ret < 0) {
				printf("%s:%d: error: sceDbgFontInit(), ret=0x%08x\n",
				       "main.c", 251, ret);
			} else {
				int standbyRequested = 0;
				int bufIdx = 0;

				dbgFb.base        = SCE_NULL;
				dbgFb.pitch       = DISP_PITCH;
				dbgFb.pixelFormat = SCE_DBGFONT_PIXELFORMAT_A8B8G8R8;
				dbgFb.width       = DISP_WIDTH;
				dbgFb.height      = DISP_HEIGHT;

				dispParam.size        = sizeof(SceDisplayFrameBuf);
				dispParam.base        = SCE_NULL;
				dispParam.pitch       = DISP_PITCH;
				dispParam.pixelformat = SCE_DISPLAY_PIXELFORMAT_A8B8G8R8;
				dispParam.width       = DISP_WIDTH;
				dispParam.height      = DISP_HEIGHT;

				while (1) {
					SceUInt32 textColor;
					SceUInt32 crossPressed;

					sceDisplayWaitVblankStartCB();
					sceKernelPowerTick(SCE_KERNEL_POWER_TICK_DEFAULT);

					if (s_battState.judge == BATT_JUDGE_NG_OVER) {
						textColor = COLOR_RED;
						memset(fbBase[bufIdx], (int)COLOR_WHITE, DISP_FB_SIZE);
					} else {
						textColor = (s_battState.judge == BATT_JUDGE_NG_UNDER)
						            ? COLOR_RED : COLOR_WHITE;
						memset(fbBase[bufIdx], 0, DISP_FB_SIZE);
					}

					sceDbgFontPrint(0, 0, textColor, "[BatteryCheck VSH]");

					getJudgeString(s_battState.judge, judgeStr, sizeof(judgeStr));
					snprintf(lineBuf, sizeof(lineBuf) - 1, " Judge  : %s", judgeStr);
					sceDbgFontPrint(0, 50, textColor, lineBuf);

					snprintf(lineBuf, sizeof(lineBuf) - 1, " Battery: %u%%",
					         (unsigned int)s_battState.batteryPercent);
					sceDbgFontPrint(0, 70, textColor, lineBuf);

					sceDbgFontPrint(0, 120, textColor, "<Config Info>");

					snprintf(lineBuf, sizeof(lineBuf) - 1, " Min    : %u%%",
					         (unsigned int)s_battState.minPercent);
					sceDbgFontPrint(0, 140, textColor, lineBuf);

					snprintf(lineBuf, sizeof(lineBuf) - 1, " Max    : %u%%",
					         (unsigned int)s_battState.maxPercent);
					sceDbgFontPrint(0, 160, textColor, lineBuf);

					sceDbgFontPrint(0, 210, textColor, "<Dbg Info>");

					snprintf(lineBuf, sizeof(lineBuf) - 1, " LoopCnt: %d",
					         s_battState.loopCnt);
					sceDbgFontPrint(0, 230, textColor, lineBuf);

					snprintf(lineBuf, sizeof(lineBuf) - 1, " ErrCnt : %d",
					         s_battState.errCnt);
					sceDbgFontPrint(0, 250, textColor, lineBuf);

					snprintf(lineBuf, sizeof(lineBuf) - 1, " LastErr: 0x%08x",
					         s_battState.lastErr);
					sceDbgFontPrint(0, 270, textColor, lineBuf);

					sceDbgFontPrint(0, 450, textColor, "Standby -> Cross Button");

					snprintf(lineBuf, sizeof(lineBuf) - 1, "manuVer: 0x%08x  %s",
					         MANU_VERSION, BATTCHECK_VERSION_STR);
					sceDbgFontPrint(0, 500, textColor, lineBuf);

					dbgFb.base = fbBase[bufIdx];
					ret = sceDbgFontFlush(&dbgFb);
					if (ret < 0) {
						printf("%s:%d: error: sceDbgFontFlush(), ret=0x%08x\n",
						       "main.c", 345, ret);
					}

					dispParam.base = fbBase[bufIdx];
					ret = sceDisplaySetFrameBuf(&dispParam, SCE_DISPLAY_SETBUF_NEXTFRAME);
					if (ret < 0) {
						printf("%s:%d: error: sceDisplaySetFrameBuf(), ret=0x%08x\n",
						       "main.c", 351, ret);
					}

					bufIdx ^= 1;

					s_prevButtons = s_currButtons;
					sceCtrlReadBufferPositive(0, &padData, 1);
					s_currButtons = padData.buttons;

					crossPressed = (padData.buttons & SCE_CTRL_CROSS) & ~s_prevButtons;
					if (crossPressed != 0 && standbyRequested == 0) {
						scePowerCancelRequest();
						ret = sceKernelPowerUnlock(SCE_KERNEL_POWER_TICK_DEFAULT);
						if (ret < 0) {
							printf("%s:%d: error: sceKernelPowerUnlock(), ret=0x%08x\n",
							       "main.c", 386, ret);
						}
						ret = scePowerRequestStandby();
						standbyRequested = 1;
						if (ret < 0) {
							printf("%s:%d: error: scePowerRequestStandby(), ret=0x%08x\n",
							       "main.c", 392, ret);
						}
					}
				}
			}
		}
	}

	ret = sceDbgFontExit();
	if (ret < 0) {
		printf("%s:%d: error: sceDbgFontExit(), ret=0x%08x\n",
		       "main.c", 405, ret);
	}
	if (memUid != -1) {
		ret = sceKernelFreeMemBlock(memUid);
		if (ret < 0) {
			printf("%s:%d: error: sceKernelFreeMemBlock(), ret=0x%08x\n",
			       "main.c", 410, ret);
		}
	}

	sceKernelExitThread(0);
	return ret;
}

/* =========================================================================
 * 0x81000b30: Entry Point (main)
 * ========================================================================= */
int main(int argc, char *argv[])
{
	SceUID dispThid;
	SceUID battThid;
	int ret;

	(void)argc;
	(void)argv;

	ret = sceKernelPowerLock(SCE_KERNEL_POWER_TICK_DEFAULT);
	if (ret < 0) {
		printf("%s:%d: error: sceKernelPowerLock(), ret=0x%08x\n",
		       "main.c", 137, ret);
		return ret;
	}

	dispThid = sceKernelCreateThread("_dispThread",
	                                 _dispThread,
	                                 DISP_THREAD_PRIO,
	                                 THREAD_STACK_SIZE,
	                                 0u,
	                                 THREAD_CPU_AFFINITY,
	                                 SCE_NULL);
	if (dispThid < 0) {
		printf("%s:%d: error: sceKernelCreateThread(), ret=0x%08x\n",
		       "main.c", 155, dispThid);
		return dispThid;
	}

	ret = sceKernelStartThread(dispThid, 0u, SCE_NULL);
	if (ret < 0) {
		printf("%s:%d: error: sceKernelStartThread(), ret=0x%08x\n",
		       "main.c", 162, ret);
		return ret;
	}

	battThid = sceKernelCreateThread("_batteryCheckThread",
	                                 _batteryCheckThread,
	                                 BATT_THREAD_PRIO,
	                                 THREAD_STACK_SIZE,
	                                 0u,
	                                 THREAD_CPU_AFFINITY,
	                                 SCE_NULL);
	if (battThid < 0) {
		printf("%s:%d: error: sceKernelCreateThread(), ret=0x%08x\n",
		       "main.c", 173, battThid);
		return battThid;
	}

	ret = sceKernelStartThread(battThid, 0u, SCE_NULL);
	if (ret < 0) {
		printf("%s:%d: error: sceKernelStartThread(), ret=0x%08x\n",
		       "main.c", 180, ret);
		return ret;
	}

	ret = sceKernelWaitThreadEnd(dispThid, SCE_NULL, SCE_NULL);
	if (ret < 0) {
		printf("%s:%d: error: sceKernelWaitThreadEnd(), ret=0x%08x\n",
		       "main.c", 187, ret);
		return ret;
	}

	ret = sceKernelWaitThreadEnd(battThid, SCE_NULL, SCE_NULL);
	if (ret < 0) {
		printf("%s:%d: error: sceKernelWaitThreadEnd(), ret=0x%08x\n",
		       "main.c", 192, ret);
		return ret;
	}

	scePowerCancelRequest();
	ret = sceKernelPowerUnlock(SCE_KERNEL_POWER_TICK_DEFAULT);
	if (ret < 0) {
		printf("%s:%d: error: sceKernelPowerUnlock(), ret=0x%08x\n",
		       "main.c", 200, ret);
	}
	return ret;
}
