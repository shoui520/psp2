/*
 * NGP/kermit/src/application/factTest/config.c
 *
 * Factory config.txt parser, command-list builder, and WLAN/BT parameter
 * validator for Sony's SDK 4.00 PlayStation Vita factory test application.
 */

#include "factTest.h"

#define CFG_ERR_PARAM      ((int)0x80EE8405)
#define CFG_ERR_NOENT      ((int)0x80010002)
#define CFG_ERR_NODEV      ((int)0x80010013)
#define CFG_PARAM_COUNT    20
#define CFG_WLAN_COUNT     9

typedef struct ConfigParamDesc {
	const char *name;
	SceInt32    value;
	SceInt32    isSet;
	SceUInt32   hwMask;   /* 1=portable, 2=dolce, 3=both, 0=optional */
	SceInt32    castType; /* 0=int, 1=uint, 2=uchar, 3=ushort */
	void       *dstPtr;
} ConfigParamDesc;

static ConfigParamDesc s_configParams[CFG_PARAM_COUNT] = {
	{ "wlan_scan_time_ms",          0, 0, 3u, 1, &g_factInfo.wlan_scan_time_ms },
	{ "wlan_scan_wait_ms",          0, 0, 3u, 1, &g_factInfo.wlan_scan_wait_ms },
	{ "wlan_max_count",             0, 0, 3u, 2, &g_factInfo.wlan_max_count },
	{ "wlan_ave_num",               0, 0, 3u, 2, &g_factInfo.wlan_ave_num },
	{ "wlan_timeout_sec",           0, 0, 3u, 2, &g_factInfo.wlan_timeout_sec },
	{ "wlan_rssi_max",              0, 0, 3u, 3, &g_factInfo.wlan_rssi_max },
	{ "wlan_rssi_min",              0, 0, 3u, 3, &g_factInfo.wlan_rssi_min },
	{ "bt_retry_cnt",               0, 0, 3u, 2, &g_factInfo.bt_retry_cnt },
	{ "bt_timeout_sec",             0, 0, 3u, 2, &g_factInfo.bt_timeout_sec },
	{ "anadev_threshold",           0, 0, 0u, 0, &g_factInfo.anadev_threshold },
	{ "camera_display",             0, 0, 0u, 0, &g_factInfo.camera_display },
	{ "camera_autotest_pass",       0, 0, 0u, 0, &g_factInfo.camera_autotest_pass },
	{ "tp_probe_range_left_front",  0, 0, 1u, 0, &g_factInfo.tp_probe_range_left_front },
	{ "tp_probe_range_right_front", 0, 0, 1u, 0, &g_factInfo.tp_probe_range_right_front },
	{ "tp_probe_range_left_rear",   0, 0, 1u, 0, &g_factInfo.tp_probe_range_left_rear },
	{ "tp_probe_range_right_rear",  0, 0, 1u, 0, &g_factInfo.tp_probe_range_right_rear },
	{ "tp_probe_time",              0, 0, 1u, 0, &g_factInfo.tp_probe_time },
	{ "audio_hpJack_cnt",           0, 0, 0u, 1, &g_factInfo.audio_hpJack_cnt },
	{ "audio_micDetect_cnt",        0, 0, 0u, 1, &g_factInfo.audio_micDetect_cnt },
	{ "audio_micDetect_wait_cnt",   0, 0, 0u, 1, &g_factInfo.audio_micDetect_wait_cnt }
};

static const char *const s_wlanParamNames[CFG_WLAN_COUNT] = {
	"wlan_scan_time_ms",
	"wlan_scan_wait_ms",
	"wlan_max_count",
	"wlan_ave_num",
	"wlan_timeout_sec",
	"wlan_rssi_max",
	"wlan_rssi_min",
	"bt_retry_cnt",
	"bt_timeout_sec"
};

static char    s_lineCopy[256];
static int     s_cmdAddedCount = 0;
static int     s_lastParamIdx = 0;

static int _appendDefaultFallbackCmds(SceUInt8 defaultIfCmd, int lineA, int lineB)
{
	int ret = addCommandList(defaultIfCmd);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: appendCommandList() : 0x%08x\n", "config.c", lineA, ret);
		return ret;
	}
	ret = addCommandList(15u);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: appendCommandList() : 0x%08x\n", "config.c", lineB, ret);
		return ret;
	}
	g_factInfo.cmdCount = 2;
	return 0;
}

int pdTestLoadConfig(void)
{
	SceUInt8 defaultIfCmd = ((pdLibCommonGetHwType() & PD_HW_TYPE_DOLCE_MASK) != 0) ? 0x73u : 0x71u;
	char filePath[64];
	char lineBuf[260];
	SceUID fd;
	SceUInt8 jumpFlag = 0xFFu;
	int parseActive;
	int ret = 0;

	snprintf(filePath, sizeof(filePath) - 1u, "%sconfig.txt", pdFactGetMediaRoot());
	fd = sceIoOpen(filePath, 1, 260);
	if (fd < 0) {
		pdDbgPrint("%s:%d: error: sceIoOpen : 0x%08x\n", "config.c", 121, fd);
		if ((g_factInfo.flags & FACT_FLAG_DEFAULT_VITA) == 0u &&
		    (fd == CFG_ERR_NODEV || fd == CFG_ERR_NOENT)) {
			return _appendDefaultFallbackCmds(defaultIfCmd, 137, 143);
		}
		return fd;
	}

	ret = pdLibIdStorageGetConfigProcessJumpFlag(&jumpFlag);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: pdLibIdStorageGetConfigProcessJumpFlag(), ret=0x%08x\n",
		           "config.c", 270, ret);
		goto read_error;
	}
	if (jumpFlag == 0u) {
		ret = pdLibIdStorageSetConfigProcessJumpFlag(0xFFu);
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: pdLibIdStorageSetConfigProcessJumpFlag(), ret=0x%08x\n",
			           "config.c", 277, ret);
			goto read_error;
		}
	}
	parseActive = (jumpFlag == 0xFFu);

	for (;;) {
		int len = 0;
		char ch = 0;
		SceSSize n;
		char *savePtr = SCE_NULL;
		char *key;

		memset(lineBuf, 0, 256u);
		for (;;) {
			n = sceIoRead(fd, &ch, 1u);
			if (n <= 0)
				goto eof_reached;
			if (ch == '\n' || ch == '\r')
				break;
			lineBuf[len++] = ch;
			if (len == 256)
				goto eof_reached;
		}
		lineBuf[len] = '\0';

		n = sceIoRead(fd, &ch, 1u);
		if (n > 0 && ch != '\r' && ch != '\n')
			sceIoLseek(fd, -1, 1);
		if (len == 255)
			break;
		if (lineBuf[0] == '#' || lineBuf[0] == '\0')
			continue;

		{
			SceUInt8 lineDefaultIf = ((pdLibCommonGetHwType() & PD_HW_TYPE_DOLCE_MASK) != 0) ? 0x73u : 0x71u;
			memset(s_lineCopy, 0, sizeof(s_lineCopy));
			strncpy(s_lineCopy, lineBuf, sizeof(s_lineCopy));
			key = strtok_r(s_lineCopy, "=", &savePtr);
			if (key == SCE_NULL)
				continue;

			if (strcmp(key, "boot") == 0 && parseActive) {
				char *tok;
				while ((tok = strtok_r(SCE_NULL, ",", &savePtr)) != SCE_NULL) {
					int val = 0;
					if (s_cmdAddedCount == 0) {
						ret = addCommandList(lineDefaultIf);
						if (ret < 0)
							goto cmdlist_err;
						++s_cmdAddedCount;
					}
					sscanf(tok, "%i", &val);
					ret = pdTestValidateCommandId((SceUInt8)val);
					if (ret < 0) {
						pdDbgPrint("%s:%d: error: undefined command\n", "config.c", 404);
						goto cmdlist_err;
					}
					ret = addCommandList((SceUInt8)val);
					if (ret < 0)
						goto cmdlist_err;
					++s_cmdAddedCount;
				}
				g_factInfo.cmdCount = s_cmdAddedCount;
			} else if (strcmp(key, "if") == 0 && parseActive) {
				if (savePtr != SCE_NULL) {
					int val = 0;
					sscanf(savePtr, "%i", &val);
					ret = pdTestValidateInterfaceId((SceUInt8)val);
					if (ret < 0) {
						pdDbgPrint("%s:%d: error: undefined interface\n", "config.c", 425);
						goto cmdlist_err;
					}
					ret = addCommandList((SceUInt8)((val & 0xFF) | 0x70));
					if (ret < 0)
						goto cmdlist_err;
					++s_cmdAddedCount;
					g_factInfo.cmdCount = s_cmdAddedCount;
				} else {
					parseActive = 1;
					g_factInfo.cmdCount = s_cmdAddedCount;
				}
			} else if (strcmp(key, "REFLG:") == 0) {
				parseActive = 1;
				g_factInfo.cmdCount = s_cmdAddedCount;
			} else {
				int pupRes = pdTestPupConfigParseKeyValue(key, savePtr);
				if (pupRes < 0) {
					ret = pupRes;
					goto cmdlist_err;
				}
				if (pupRes > 0) {
					int i;
					for (i = 0; i < CFG_PARAM_COUNT; ++i) {
						s_lastParamIdx = i;
						if (strcmp(key, s_configParams[i].name) == 0) {
							if (savePtr != SCE_NULL) {
								int val = 0;
								sscanf(savePtr, "%i", &val);
								s_configParams[i].value = val;
								s_configParams[i].isSet = 1;
								pdDbgPrint("%s:%d: debug: %s: %d\n",
								           "config.c", 453, s_configParams[i].name, val);
							}
							break;
						}
					}
					g_factInfo.cmdCount = s_cmdAddedCount;
				}
			}
		}
		continue;

	cmdlist_err:
		pdDbgPrint("%s:%d: error: _pdTestGetCommandList : 0x%08x\n", "config.c", 294, ret);
		goto read_error;
	}

eof_reached:
	{
		SceUInt32 hwBit = ((pdLibCommonGetHwType() & PD_HW_TYPE_DOLCE_MASK) != 0) ? 2u : 1u;
		int i;

		if (g_factInfo.cmdHead == SCE_NULL) {
			pdDbgPrint("%s:%d: error: Check Config Param Error, Empty CommandList! \n", "config.c", 482);
			goto param_err;
		}
		for (i = 0; i < CFG_PARAM_COUNT; ++i) {
			if ((s_configParams[i].hwMask & hwBit) != 0u && s_configParams[i].isSet == 0) {
				pdDbgPrint("%s:%d: error: Check Config Param Error, index=%d\n", "config.c", 490, i);
				goto param_err;
			}
		}
		for (i = 0; i < CFG_PARAM_COUNT; ++i) {
			if (s_configParams[i].isSet != 1)
				continue;
			switch (s_configParams[i].castType) {
			case 0:
				*(SceInt32 *)s_configParams[i].dstPtr = s_configParams[i].value;
				pdDbgPrint("%s:%d: debug: INT:%s = %d\n",
				           "config.c", 504, s_configParams[i].name, s_configParams[i].value);
				break;
			case 1:
				*(SceUInt32 *)s_configParams[i].dstPtr = (SceUInt32)s_configParams[i].value;
				pdDbgPrint("%s:%d: debug: UINT:%s = %d\n",
				           "config.c", 509, s_configParams[i].name, s_configParams[i].value);
				break;
			case 2:
				*(SceUInt8 *)s_configParams[i].dstPtr = (SceUInt8)s_configParams[i].value;
				pdDbgPrint("%s:%d: debug: UCHAR:%s = %d\n",
				           "config.c", 514, s_configParams[i].name, (SceUInt8)s_configParams[i].value);
				break;
			case 3:
				*(SceUInt16 *)s_configParams[i].dstPtr = (SceUInt16)s_configParams[i].value;
				pdDbgPrint("%s:%d: debug: USHORT:%s = %d\n",
				           "config.c", 519, s_configParams[i].name, (SceUInt16)s_configParams[i].value);
				break;
			default:
				pdDbgPrint("%s:%d: error: Cast Type Error, index=%d\n", "config.c", 522, i);
				goto param_err;
			}
		}
		ret = 0;
		goto close_fd;
	}

param_err:
	ret = CFG_ERR_PARAM;
	pdDbgPrint("%s:%d: error: _pdTestConfigParamToFactInfo(), ret=0x%08x\n", "config.c", 303, ret);

read_error:
	pdDbgPrint("%s:%d: error: _pdTestReadConfig : 0x%08x\n", "config.c", 156, ret);
	if ((g_factInfo.flags & FACT_FLAG_DEFAULT_VITA) == 0u &&
	    (ret == CFG_ERR_NODEV || ret == CFG_ERR_NOENT)) {
		int fbRet = _appendDefaultFallbackCmds(defaultIfCmd, 172, 180);
		if (fbRet < 0)
			ret = fbRet;
	}

close_fd:
	sceIoClose(fd);
	return ret;
}

int pdTestCheckConfigParamWlanBt(void)
{
	int wi, ci;

	pdDbgPrint("%s:%d: debug: wlanCntMax=%d, configCntMax=%d\n",
	           "config.c", 224, CFG_WLAN_COUNT, CFG_PARAM_COUNT);
	for (wi = 0; wi < CFG_WLAN_COUNT; ++wi) {
		for (ci = 0; ci < CFG_PARAM_COUNT; ++ci) {
			if (strcmp(s_wlanParamNames[wi], s_configParams[ci].name) == 0)
				break;
		}
		if (ci == CFG_PARAM_COUNT) {
			pdDbgPrint("%s:%d: error: Not Found Wlan Param, wlanIndex=%d\n", "config.c", 245, wi);
			return CFG_ERR_PARAM;
		}
		if (s_configParams[ci].isSet == 0) {
			pdDbgPrint("%s:%d: error: Config Param Read Error, wlanIndex=%d, configIndex=%d\n",
			           "config.c", 233, wi, ci);
			return CFG_ERR_PARAM;
		}
		pdDbgPrint("%s:%d: debug: Config Param Read Ok, wlanIndex=%d, configIndex=%d\n",
		           "config.c", 238, wi, ci);
	}
	return 0;
}

int pdTestGetConfigParamCount(void)
{
	return 0;
}
