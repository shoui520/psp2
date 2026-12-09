/*
 * NGP/kermit/src/application/manufacturing_updater/main.c
 *
 * Self-contained Sony manufacturing_updater:
 *   - manu_updater_peri1     (FW 2.000.081, 0x810010f8..0x8100175a)
 *   - manu_updater_peri2     (FW 2.600.011, 0x81000dd8..0x81001c9f)
 *   - manu_updater_w_proc_id (FW 2.600.011, 0x81000dd8..0x8100175f)
 *
 * Main control flow, DigitalPad / interactive UI (peri2 & w_proc_id),
 * touch pre-condition verification (peri2), process ID prerequisite checks
 * (w_proc_id), IdStorage process/result logging, LED error indicator, and
 * SceProcessParam.
 */

#include "manufacturing_updater.h"

/* ScePower / SceVshBridge imports used by main.c */
extern int scePowerCancelRequest(void);
extern int vshIdStorageReadLeaf(SceUInt16 leaf, void *buf);
extern int vshIdStorageWriteLeaf(SceUInt16 leaf, const void *buf);
extern int vshIdStorageFlush(void);

#if defined(MANU_UPDATER_W_PROC_ID)
#define MANU_UPDATER_FW_VERSION        0x02600011u
#define MANU_UPDATER_PRELOAD_DISABLED  0x03FB0000u
#define MANU_UPDATER_PROCESS_ID        2u
#define MANU_UPDATER_RESULT_INDEX      0
#elif defined(MANU_UPDATER_PERI2)
#define MANU_UPDATER_FW_VERSION        0x02600011u
#define MANU_UPDATER_PRELOAD_DISABLED  0x03FB0000u
#define MANU_UPDATER_PROCESS_ID        28u
#define MANU_UPDATER_RESULT_INDEX      3
#else
#define MANU_UPDATER_FW_VERSION        0x02000081u
#define MANU_UPDATER_PRELOAD_DISABLED  0x01FB0000u
#define MANU_UPDATER_PROCESS_ID        27u
#define MANU_UPDATER_RESULT_INDEX      2
#endif

#ifdef MANU_UPDATER_INTERACTIVE_UI
#define MANU_UPDATER_ERROR_COMBO       (SCE_CTRL_UP | SCE_CTRL_LTRIGGER | SCE_CTRL_RTRIGGER | \
                                        SCE_CTRL_TRIANGLE | SCE_CTRL_CROSS)
#endif

/* Exact SceProcessParam (0x8101d70c peri1 / 0x8101c990 peri2 / 0x8101c1b8 w_proc_id) */
typedef struct SceProcessParamManu {
	SceSize          size;
	SceUInt32        magic;
	SceUInt32        version;
	SceUInt32        fwVersion;
	const char      *userMainThreadName;
	SceInt32         userMainThreadPriority;
	SceUInt32        userMainThreadStackSize;
	SceUInt32        userMainThreadAttribute;
	const char      *processName;
	const SceUInt32 *preloadDisabled;
} SceProcessParamManu;

static const SceUInt32 s_preloadDisabled = MANU_UPDATER_PRELOAD_DISABLED;

const SceProcessParamManu sceProcessParam = {
	sizeof(SceProcessParamManu),
	0x32505350u, /* 'PSP2' */
	3u,
	MANU_UPDATER_FW_VERSION,
	SCE_NULL,
	0,
	0,
	0,
	"SceSafeMode",
	&s_preloadDisabled
};

/* Initialized in .data (0x81022000 peri1 / 0x81021000 peri2 & w_proc_id) */
char g_pupVersionText[20] = "Version 00.000    ";

#ifdef MANU_UPDATER_INTERACTIVE_UI
static SceUInt32   s_ctrlNewlyPressed = 0;
#ifdef MANU_UPDATER_PERI2
typedef struct TouchPreCondEntry {
	SceUInt32 port;
	SceUInt16 vendorId;
	SceUInt16 firmwareRev;
	SceUInt16 configRev;
	SceUInt8  hwVersion;
	SceUInt8  vendorInfo;
} TouchPreCondEntry;

#define PRE_COND_MAX_ENTRIES   100u
#define PRE_COND_MAX_FILE_SIZE 0x01000000u

static SceUInt32         s_preCondCount = 0;
#endif
static SceUInt32         s_ctrlHeld = 0;
#ifdef MANU_UPDATER_PERI2
static TouchPreCondEntry s_preCondEntries[PRE_COND_MAX_ENTRIES];
#endif
static int               s_ctrlInited = 0;
static SceCtrlData       s_padData;

static const char s_ngAsciiBanner[] =
	"                                \n"
	"       N     N          GGG G   \n"
	"       NN    N         G   GG   \n"
	"       NN    N        G     G   \n"
	"       N N   N       G          \n"
	"       N  N  N       G          \n"
	"       N   N N       G   GGGGG  \n"
	"       N    NN       G      G   \n"
	"       N    NN        G     G   \n"
	"       N     N         G   GG   \n"
	"       N     N          GGG G   \n"
	"                                \n";

/* 0x81000dd8 (peri2 & w_proc_id) */
static int wait_ctrl_buttons(SceUInt32 buttonMask)
{
	SceUInt32 accum = 0;
	SceUInt32 pollCount = 0;
	SceUInt32 prevButtons;
	int ret = 0;

	if (s_ctrlInited == 0)
		return (int)0x80010016u;

	prevButtons = s_padData.buttons;
	do {
		SceUInt32 newlyPressed;

		if ((pollCount % 100u) == 0u)
			sceKernelPowerTick(SCE_KERNEL_POWER_TICK_DEFAULT);

		ret = sceCtrlReadBufferPositive(0, &s_padData, 1);
		if (ret < 0) {
			sceClibPrintf("[ERROR] get ctrl data failure = 0x%x\n", ret);
			return ret;
		}

		newlyPressed = s_padData.buttons & ~prevButtons;
		s_ctrlNewlyPressed = newlyPressed;
		s_ctrlHeld = prevButtons & s_padData.buttons;
		prevButtons = s_padData.buttons;

		if ((pollCount % 10u) == 0u)
			accum = 0;
		pollCount++;

		accum |= newlyPressed;
		if ((accum & buttonMask) == buttonMask)
			return 0;
	} while (s_ctrlInited != 0);

	return ret;
}
#endif

#ifdef MANU_UPDATER_PERI2
/* 0x81000ec0 in manu_updater_peri2.elf */
static int hex_str_to_int(const char *str)
{
	int value = 0;
	int len = 0;
	int idx;
	int mult = 1;

	if (str[0] == '\0')
		return 0;

	while (str[len + 1] != '\0')
		len++;

	for (idx = len; idx >= 0; idx--) {
		unsigned char ch = (unsigned char)str[idx];
		if (ch >= '0' && ch <= '9')
			value += mult * (int)(ch - '0');
		else if (ch >= 'A' && ch <= 'F')
			value += mult * (int)(ch - 'A' + 10);
		else if (ch >= 'a' && ch <= 'f')
			value += mult * (int)(ch - 'a' + 10);
		else
			return value;
		mult *= 16;
	}
	return value;
}
#endif

/* 0x810010f8 (peri1) / 0x81000f28 (peri2) / 0x81000ec0 (w_proc_id) (__cxa_pure_virtual) */
void __cxa_pure_virtual(void)
{
	__builtin_trap();
}

/* 0x810010fc (peri1) / 0x81000f2c (peri2) / 0x81000ec4 (w_proc_id) */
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

#ifdef MANU_UPDATER_INTERACTIVE_UI
/* 0x81000f60 (peri2) / 0x81000ef8 (w_proc_id) */
static int led_thread_entry(SceSize args, void *argp)
{
	(void)args;
	(void)argp;
	led_blink_forever(200000u);
	return 0;
}
#endif

/* IdStorage leaf 0x102: 8-byte header + 32 (processId, state) pairs */
typedef struct IdStorageProcessEntry {
	SceUInt8 id;
	SceUInt8 state;
} IdStorageProcessEntry;

typedef struct IdStorageProcessLeaf102 {
	SceUInt8              header[8];     /* +0x000..+0x008 */
	IdStorageProcessEntry entries[32];   /* +0x008..+0x048 (id 2=+0x0C, 8=+0x18, 27=+0x3E, 28=+0x40, 31=+0x46) */
	SceUInt8              reserved[440]; /* +0x048..+0x200 */
} IdStorageProcessLeaf102;

#ifdef MANU_UPDATER_W_PROC_ID
/* 0x81000f04 in manu_updater_w_proc_id.elf */
static int check_process_id(SceUInt32 procId)
{
	IdStorageProcessLeaf102 leaf;
	int ret;

	if (procId > 0x1Fu)
		return (int)0x800F0016u;

	ret = vshIdStorageReadLeaf(0x102u, &leaf);
	if (ret != 0) {
		sceClibPrintf("[ERROR]sceIdStorageReadLeaf() failure = 0x%x\n", ret);
		return ret;
	}

	if (leaf.entries[procId].id == procId && leaf.entries[procId].state == 1u) {
		sceClibPrintf("[INFO]valid process ID state(id = 0x%x, state = 0x%x)\n",
		              leaf.entries[procId].id, 1u);
		return 0;
	}

	ret = (int)((((SceUInt32)procId & 0xFFu) << 8) | 0x800F0029u);
	sceClibPrintf("[ERROR]invalid process ID state(id = 0x%x, state = 0x%x)\n",
	              procId, leaf.entries[procId].state);
	return ret;
}
#endif

/* 0x81001130 (peri1) / 0x81000f6c (peri2) / 0x81000fa0 (w_proc_id) */
static int set_process_id(int status)
{
	IdStorageProcessLeaf102 leaf;
	SceUInt8 verifyBuf[512];
	int ret;

	ret = vshIdStorageReadLeaf(0x102u, &leaf);
	if (ret != 0) {
		sceClibPrintf("[ERROR]sceIdStorageReadLeaf() failure = 0x%x\n", ret);
		return ret;
	}

	leaf.entries[MANU_UPDATER_PROCESS_ID].id = (SceUInt8)MANU_UPDATER_PROCESS_ID;
	leaf.entries[MANU_UPDATER_PROCESS_ID].state = (status != 0) ? 4u : 1u;

	ret = vshIdStorageWriteLeaf(0x102u, &leaf);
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

	if (sceClibMemcmp(&leaf, verifyBuf, sizeof(leaf)) != 0) {
		ret = (int)0x80010005u;
		sceClibPrintf("[ERROR]compare IdStorage data failure\n");
	} else {
		sceClibPrintf("[INFO]compare IdStorage data success\n");
	}
	return ret;
}

typedef struct IdStorageResultSlot {
	SceInt32 tryCount;
	SceInt32 result;
} IdStorageResultSlot;

typedef struct IdStorageDetailSlot {
	SceInt32 detailResult;
	SceInt32 reserved;
} IdStorageDetailSlot;

typedef struct IdStorageResultLeaf104 {
	IdStorageResultSlot slots[40];    /* +0x000..+0x140 (idx 0=+0x00, idx 2=+0x10, idx 3=+0x18) */
	SceUInt32           reserved0;    /* +0x140 */
	IdStorageDetailSlot details[23];  /* +0x144..+0x1FC (idx 0=+0x144, idx 2=+0x154, idx 3=+0x15C) */
	SceUInt32           reserved1;    /* +0x1FC..+0x200 */
} IdStorageResultLeaf104;

/* 0x81001220 (peri1) / 0x8100105c (peri2) / 0x81001090 (w_proc_id) */
static int set_result(int resultCode, int detailCode)
{
	IdStorageResultLeaf104 leaf;
	SceUInt8 verifyBuf[512];
	IdStorageResultSlot *slot;
	SceInt32 prevTry;
	SceInt32 prevRes;
	int ret;

	ret = vshIdStorageReadLeaf(0x104u, &leaf);
	if (ret != 0) {
		sceClibPrintf("[ERROR]sceIdStorageReadLeaf() failure = 0x%x\n", ret);
		return ret;
	}

	slot = &leaf.slots[MANU_UPDATER_RESULT_INDEX];
	if (slot->tryCount == -1) {
		slot->tryCount = 0;
		slot->result = 0;
		prevTry = 0;
		prevRes = 0;
	} else {
		prevTry = slot->tryCount;
		prevRes = slot->result;
	}

	sceClibPrintf("[INFO]prev: result_index = 0x%x, try_count = 0x%x, result = 0x%x\n",
	              MANU_UPDATER_RESULT_INDEX, prevTry, prevRes);
	slot->tryCount++;
	slot->result = resultCode;
	sceClibPrintf("[INFO]current: result_index = 0x%x, try_count = 0x%x, result = 0x%x\n",
	              MANU_UPDATER_RESULT_INDEX, slot->tryCount, resultCode);
	leaf.details[MANU_UPDATER_RESULT_INDEX].detailResult = detailCode;
	sceClibPrintf("[INFO]current: result_index = 0x%x, detail result = 0x%x\n",
	              MANU_UPDATER_RESULT_INDEX, detailCode);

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

#ifdef MANU_UPDATER_PERI2
/* Inlined pre-condition verifier from manu_updater_peri2.elf main() (0x8100116c) */
static int check_pre_condition(void)
{
	const char *confPath = SCE_NULL;
	SceIoStat probeStat;
	SceIoStat confStat;
	SceSize fileSize;
	char *buf = SCE_NULL;
	SceUID fd;
	SceTouchDeviceInfo touchInfo[2];
	int ret = 0;

	if (sceIoGetstat("sd0:check_pre_cond.conf", &probeStat) == 0) {
		confPath = "sd0:check_pre_cond.conf";
	} else if (sceIoGetstat("ux0:check_pre_cond.conf", &probeStat) == 0) {
		confPath = "ux0:check_pre_cond.conf";
	} else {
		sceClibPrintf("[INFO]check conf not found. skipped\n");
		return 0;
	}

	sceClibPrintf("[INFO]check conf : %s\n", confPath);
	ret = sceIoGetstat(confPath, &confStat);
	if (ret < 0) {
		sceClibPrintf("[ERROR] sceIoGetStat(%s) failure = 0x%x\n", confPath, ret);
		ret = (int)0x80010002u;
		sceClibPrintf("[ERROR] read conf failure = 0x%x\n", ret);
		sceClibPrintf("[ERROR]checking pre condition failure = 0x%x\n", ret);
		return ret;
	}

	if (confStat.st_size > (SceOff)PRE_COND_MAX_FILE_SIZE) {
		ret = (int)0x8001000Cu;
		sceClibPrintf("[ERROR]file size is too large = 0x%x\n", ret);
		sceClibPrintf("[ERROR] read conf failure = 0x%x\n", ret);
		sceClibPrintf("[ERROR]checking pre condition failure = 0x%x\n", ret);
		return ret;
	}

	fileSize = (SceSize)confStat.st_size;
	buf = (char *)sblLibcStubMemalign(0x1000u, fileSize);
	if (buf == SCE_NULL) {
		ret = (int)0x8001000Cu;
		sceClibPrintf("[ERROR]no memory = 0x%x\n", ret);
		sceClibPrintf("[ERROR] read conf failure = 0x%x\n", ret);
		sceClibPrintf("[ERROR]checking pre condition failure = 0x%x\n", ret);
		return ret;
	}

	fd = sceIoOpen(confPath, SCE_O_RDONLY, 0606);
	if (fd < 0) {
		sceClibPrintf("[ERROR] open %s failure = 0x%x\n", confPath, fd);
		ret = fd;
		sceClibPrintf("[ERROR] read conf failure = 0x%x\n", ret);
		goto cleanup;
	}

	if (sceIoRead(fd, buf, fileSize) != (int)fileSize) {
		ret = (int)0x80010005u;
		sceClibPrintf("[ERROR] read %s failure = 0x%x\n", confPath, ret);
		sceIoClose(fd);
		sceClibPrintf("[ERROR] read conf failure = 0x%x\n", ret);
		goto cleanup;
	}
	sceIoClose(fd);
	sceClibPrintf("[INFO] read conf success\n");

	/* Parse check_pre_cond.conf lines into s_preCondEntries[] */
	if (fileSize != 0u) {
		const char *line = buf;
		SceSize consumed = 0u;
		SceSize lastTokLen = 0u;

		while (consumed < fileSize) {
			SceSize lineLen = sceClibStrnlen(line, fileSize - consumed);
			const char *nl = (const char *)sceClibMemchr(line, '\n', lineLen);

			if (nl != SCE_NULL)
				lineLen = (SceSize)(nl - line) + 1u;

			if (*line == '#' || *line == '\n') {
				line += lineLen;
				consumed += lineLen;
				continue;
			}

			{
				const char *tokCursor = line;
				SceSize lineOff = 0u;
				int fieldIdx = 0;
				char token[12];

				while (lineOff < lineLen) {
					if (tokCursor != SCE_NULL) {
						SceSize rem = sceClibStrnlen(tokCursor, lineLen);
						const char *comma = (const char *)sceClibMemchr(tokCursor, ',', rem);
						const char *eol = (const char *)sceClibMemchr(tokCursor, '\n', rem);
						const char *sep = SCE_NULL;
						const char *nextCursor = eol;

						sceClibMemset(token, 0, 11u);
						if (comma != SCE_NULL && (eol == SCE_NULL || comma < eol))
							sep = comma;
						else if (eol != SCE_NULL)
							sep = eol;

						if (sep != SCE_NULL) {
							rem = (SceSize)(sep - tokCursor);
							nextCursor = sep + 1;
						}

						if (rem > 9u) {
							tokCursor = SCE_NULL;
							sceClibPrintf("format error\n");
						} else {
							lastTokLen = rem;
							sceClibMemcpy(token, tokCursor, rem);
							tokCursor = nextCursor;
							if (rem > 0u && token[rem - 1u] == '\n')
								token[rem - 1u] = '\0';
							else
								token[rem] = '\0';
						}
					}

					if (fieldIdx == 0) {
						SceSize tpLen = sceClibStrnlen("TP", 10u);
						if (sceClibStrncmp("TP", token, tpLen) != 0) {
							ret = (int)0x8001002Fu;
							sceClibPrintf("[ERROR] token is invalid\n");
							sceClibPrintf("[ERROR] parse conf failure = 0x%x\n", ret);
							goto cleanup;
						}
					} else if (fieldIdx == 1) {
						SceSize frontLen = sceClibStrnlen("FRONT", 10u);
						if (sceClibStrncmp(token, "FRONT", frontLen) == 0) {
							s_preCondEntries[s_preCondCount].port = SCE_TOUCH_PORT_FRONT;
						} else {
							SceSize rearLen = sceClibStrnlen("REAR", 10u);
							if (sceClibStrncmp(token, "REAR", rearLen) != 0) {
								ret = (int)0x8001002Fu;
								sceClibPrintf("[ERROR] token is invalid\n");
								sceClibPrintf("[ERROR] parse conf failure = 0x%x\n", ret);
								goto cleanup;
							}
							s_preCondEntries[s_preCondCount].port = SCE_TOUCH_PORT_BACK;
						}
					} else if (fieldIdx == 2) {
						s_preCondEntries[s_preCondCount].vendorId = (SceUInt16)hex_str_to_int(token);
					} else if (fieldIdx == 3) {
						s_preCondEntries[s_preCondCount].firmwareRev = (SceUInt16)hex_str_to_int(token);
					} else if (fieldIdx == 4) {
						s_preCondEntries[s_preCondCount].configRev = (SceUInt16)hex_str_to_int(token);
					} else if (fieldIdx == 5) {
						s_preCondEntries[s_preCondCount].hwVersion = (SceUInt8)hex_str_to_int(token);
					} else if (fieldIdx == 6) {
						s_preCondEntries[s_preCondCount].vendorInfo = (SceUInt8)hex_str_to_int(token);
					}

					fieldIdx++;
					lineOff += lastTokLen + 1u;
				}
			}

			s_preCondCount++;
			if (s_preCondCount > PRE_COND_MAX_ENTRIES) {
				ret = (int)0x8001001Bu;
				sceClibPrintf("[ERROR] file is too large\n");
				sceClibPrintf("[ERROR] parse conf failure = 0x%x\n", ret);
				goto cleanup;
			}

			line = (nl != SCE_NULL) ? (nl + 1) : (line + lineLen);
			consumed += lineLen;
		}
		ret = 0;
	}
	sceClibPrintf("[INFO] parse conf success\n");

	/* Query front (0) and rear (1) touch controller device info */
	{
		SceUInt32 port;
		for (port = 0; port < 2u; port++) {
			ret = sceTouchGetDeviceInfo(port, &touchInfo[port]);
			if (ret < 0) {
				sceClibPrintf("[ERROR] sceTouchGetDeviceInfo(%d) failure = 0x%x\n", port, ret);
				sceClibPrintf("[ERROR] get touch info failure = 0x%x\n", ret);
				goto cleanup;
			}
			if (touchInfo[port].hwVersion == 0u)
				touchInfo[port].hwVersion = 100u;
			if (touchInfo[port].vendorInfo == 0u)
				touchInfo[port].vendorInfo = 100u;
			sceClibPrintf("[INFO] %d: vendorID = 0x%x, firmwareRev = 0x%x, configRev = 0x%x, hwVersion = 0x%x, vendorInfo = 0x%x\n",
			              port,
			              touchInfo[port].vendorId,
			              touchInfo[port].firmwareRev,
			              touchInfo[port].configRev,
			              touchInfo[port].hwVersion,
			              touchInfo[port].vendorInfo);
		}
	}
	sceClibPrintf("[INFO] get touch info success\n");
	sceClibPrintf("[INFO] do checking condition(entry = %d)\n", s_preCondCount);

	if (s_preCondCount == 0u) {
		ret = (int)0x80010086u;
	} else {
		int frontErr = (int)0x80010086u;
		int rearErr = (int)0x80010086u;
		SceUInt32 idx;

		for (idx = 0; idx < s_preCondCount; idx++) {
			const TouchPreCondEntry *e = &s_preCondEntries[idx];
			if (e->port == SCE_TOUCH_PORT_FRONT) {
				if (e->vendorId == touchInfo[0].vendorId &&
				    e->firmwareRev == touchInfo[0].firmwareRev &&
				    e->configRev == touchInfo[0].configRev &&
				    e->hwVersion == touchInfo[0].hwVersion &&
				    e->vendorInfo == touchInfo[0].vendorInfo) {
					sceClibPrintf("[INFO] TP front matched\n");
					frontErr = 0;
				}
			} else if (e->port == SCE_TOUCH_PORT_BACK) {
				if (e->vendorId == touchInfo[1].vendorId &&
				    e->firmwareRev == touchInfo[1].firmwareRev &&
				    e->configRev == touchInfo[1].configRev &&
				    e->hwVersion == touchInfo[1].hwVersion &&
				    e->vendorInfo == touchInfo[1].vendorInfo) {
					sceClibPrintf("[INFO] TP rear matched\n");
					rearErr = 0;
				}
			}
		}

		ret = ((frontErr | rearErr) != 0) ? (int)0x80010086u : 0;
	}

cleanup:
	sblLibcStubFree(buf);
	if (ret != 0) {
		sceClibPrintf("[ERROR]checking pre condition failure = 0x%x\n", ret);
		return ret;
	}
	sceClibPrintf("[INFO]checking pre condition success\n");
	return 0;
}
#endif

typedef struct PupHeaderPrefix {
	SceUInt8  magic[16];
	SceUInt32 imageVersion;
	SceUInt8  rest[108];
} PupHeaderPrefix;

/* 0x81001330 (peri1) / 0x8100116c (peri2) / 0x810011a0 (w_proc_id) */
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

#ifdef MANU_UPDATER_INTERACTIVE_UI
	sceClibMemset(&s_padData, 0, sizeof(s_padData));
	{
		int ctrlRet = sceCtrlSetSamplingMode(SCE_CTRL_MODE_DIGITAL);
		if (ctrlRet != 0) {
			sceClibPrintf("[INFO]initialize DigitalPad failure = 0x%x\n", ctrlRet);
		} else {
			sceClibPrintf("[INFO]initialize DigitalPad success\n");
			s_ctrlInited = 1;
		}
	}
#endif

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

#ifdef MANU_UPDATER_PERI2
	ret = check_pre_condition();
	if (ret != 0)
		goto after_update;
#endif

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

#ifdef MANU_UPDATER_W_PROC_ID
	sceClibPrintf("[INFO]check process id for compati test.\n");
	ret = check_process_id(8u);
	if (ret != 0) {
		sceClibPrintf("[ERROR]check process id for compati test failure = 0x%x\n", ret);
		goto after_update;
	}
	sceClibPrintf("[INFO]check process id for compati test done.\n");

	sceClibPrintf("[INFO]check process id for mg autocalib.\n");
	ret = check_process_id(0x1Fu);
	if (ret != 0) {
		sceClibPrintf("[ERROR]check process id for mg autocalib failure = 0x%x\n", ret);
		goto after_update;
	}
	sceClibPrintf("[INFO]check process id for mg autocalib done.\n");
#endif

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
#ifdef MANU_UPDATER_INTERACTIVE_UI
			goto handle_error;
#else
			sceClibPrintf("[ERROR]%s done = 0x%x\n", "manufacturing_updater", ret);
			led_blink_forever(200000u);
#endif
		}
	}
	sceClibPrintf("[INFO]set result done.\n");

	if (ret != 0) {
#ifdef MANU_UPDATER_INTERACTIVE_UI
handle_error:
		sceClibPrintf("[ERROR]%s done = 0x%x\n", "manufacturing_updater", ret);
		disp_draw_error(ret, s_ngAsciiBanner, detailErr);
		{
			SceUID ledThid = sceKernelCreateThread("LED_THREAD", led_thread_entry,
			                                       0, 0x1000u, 0, 0, SCE_NULL);
			if (ledThid < 0) {
				sceClibPrintf("[ERROR] create LED thread failure = 0x%x\n", ledThid);
			} else {
				sceClibPrintf("[INFO] create LED thread success\n");
				if (sceKernelStartThread(ledThid, 0, SCE_NULL) >= 0)
					sceClibPrintf("[INFO] start LED thread success\n");
				else
					sceClibPrintf("[ERROR] start LED thread failure\n");
			}
		}
		if (s_ctrlInited != 0)
			sceClibPrintf("[INFO]press combination button\n");
		if (wait_ctrl_buttons(MANU_UPDATER_ERROR_COMBO) == 0)
			sceClibPrintf("[INFO]combination button pressed\n");
		scePowerCancelRequest();
		sblUsPowerControl(3, 1);
		sblUsPowerControl(1, 1);
		disp_term();
		goto finish_exit;
#else
		sceClibPrintf("[ERROR]%s done = 0x%x\n", "manufacturing_updater", ret);
		led_blink_forever(200000u);
#endif
	}

#ifdef MANU_UPDATER_INTERACTIVE_UI
	disp_set_status(7, 0, "update success\n\npress X button to shutdown\n");
	sblUsPowerControl(5, 0);
	if (s_ctrlInited != 0)
		sceClibPrintf("[INFO]press X button\n");
	if (wait_ctrl_buttons(SCE_CTRL_CROSS) == 0)
		sceClibPrintf("[INFO]X button pressed\n");
	scePowerCancelRequest();
#endif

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

#ifdef MANU_UPDATER_INTERACTIVE_UI
finish_exit:
#endif
	sblUsPowerControl(5, 0);
	sceClibPrintf("[INFO]%s done = 0x%x\n", "manufacturing_updater", ret);
	sblLibcStubHeapTerm();
	return ret;
}
