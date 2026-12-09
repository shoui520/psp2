/*
 * NGP/kermit/src/application/factTest/config.c
 *
 * Factory configuration file parser (factTest.cfg) mapping all 20 Sony
 * configuration keys into FactTestInfo (mirrors 0x818ED688 table).
 */

#include "factTest.h"

#define CFG_TYPE_S32  0
#define CFG_TYPE_U32  1
#define CFG_TYPE_U8   2
#define CFG_TYPE_S16  3

typedef struct FactConfigEntry {
	const char *name;
	void       *dst;
	int         category;
	int         type;
} FactConfigEntry;

static const FactConfigEntry s_configTable[20] = {
	{ "wlan_scan_time_ms",          &g_factInfo.wlan_scan_time_ms,          3, CFG_TYPE_U32 },
	{ "wlan_scan_wait_ms",          &g_factInfo.wlan_scan_wait_ms,          3, CFG_TYPE_U32 },
	{ "wlan_max_count",             &g_factInfo.wlan_max_count,             3, CFG_TYPE_U8  },
	{ "wlan_ave_num",               &g_factInfo.wlan_ave_num,               3, CFG_TYPE_U8  },
	{ "wlan_timeout_sec",           &g_factInfo.wlan_timeout_sec,           3, CFG_TYPE_U8  },
	{ "wlan_rssi_max",              &g_factInfo.wlan_rssi_max,              3, CFG_TYPE_S16 },
	{ "wlan_rssi_min",              &g_factInfo.wlan_rssi_min,              3, CFG_TYPE_S16 },
	{ "bt_retry_cnt",               &g_factInfo.bt_retry_cnt,               3, CFG_TYPE_U8  },
	{ "bt_timeout_sec",             &g_factInfo.bt_timeout_sec,             3, CFG_TYPE_U8  },
	{ "anadev_threshold",           &g_factInfo.anadev_threshold,           0, CFG_TYPE_S32 },
	{ "camera_display",             &g_factInfo.camera_display,             0, CFG_TYPE_S32 },
	{ "camera_autotest_pass",       &g_factInfo.camera_autotest_pass,       0, CFG_TYPE_S32 },
	{ "tp_probe_range_left_front",  &g_factInfo.tp_probe_range_left_front,  1, CFG_TYPE_S32 },
	{ "tp_probe_range_right_front", &g_factInfo.tp_probe_range_right_front, 1, CFG_TYPE_S32 },
	{ "tp_probe_range_left_rear",   &g_factInfo.tp_probe_range_left_rear,   1, CFG_TYPE_S32 },
	{ "tp_probe_range_right_rear",  &g_factInfo.tp_probe_range_right_rear,  1, CFG_TYPE_S32 },
	{ "tp_probe_time",              &g_factInfo.tp_probe_time,              1, CFG_TYPE_S32 },
	{ "audio_hpJack_cnt",           &g_factInfo.audio_hpJack_cnt,           0, CFG_TYPE_U32 },
	{ "audio_micDetect_cnt",        &g_factInfo.audio_micDetect_cnt,        0, CFG_TYPE_U32 },
	{ "audio_micDetect_wait_cnt",   &g_factInfo.audio_micDetect_wait_cnt,   0, CFG_TYPE_U32 }
};

static char *trim_ws(char *s)
{
	char *end;
	while (*s == ' ' || *s == '\t' || *s == '\r' || *s == '\n')
		s++;
	end = s + strlen(s);
	while (end > s && (end[-1] == ' ' || end[-1] == '\t' || end[-1] == '\r' || end[-1] == '\n'))
		*--end = '\0';
	return s;
}

static int apply_config_kv(const char *key, const char *valStr)
{
	int i;
	long val = strtol(valStr, SCE_NULL, 0);

	for (i = 0; i < 20; i++) {
		if (strcmp(s_configTable[i].name, key) == 0) {
			switch (s_configTable[i].type) {
			case CFG_TYPE_S32: *(SceInt32  *)s_configTable[i].dst = (SceInt32)val;  break;
			case CFG_TYPE_U32: *(SceUInt32 *)s_configTable[i].dst = (SceUInt32)val; break;
			case CFG_TYPE_U8:  *(SceUInt8  *)s_configTable[i].dst = (SceUInt8)val;  break;
			case CFG_TYPE_S16: *(SceInt16  *)s_configTable[i].dst = (SceInt16)val;  break;
			}
			PD_LOG_DBG("config.c", 120, "cfg[%s] = %ld\n", key, val);
			return 0;
		}
	}
	return 0;
}

int pdTestGetConfigParamCount(void)
{
	return 20;
}

int pdTestLoadConfig(void)
{
	char path[128];
	char buf[4096];
	SceUID fd;
	int nread;
	char *line, *saveptr = SCE_NULL;

	snprintf(path, sizeof(path), "%sfactTest.cfg", pdFactGetMediaRoot());
	fd = sceIoOpen(path, SCE_O_RDONLY, 0);
	if (fd < 0) {
		/* Missing factTest.cfg is non-fatal: keep factory defaults */
		PD_LOG_DBG("config.c", 160, "config file %s not found, using defaults\n", path);
		return 0;
	}

	memset(buf, 0, sizeof(buf));
	nread = sceIoRead(fd, buf, sizeof(buf) - 1);
	sceIoClose(fd);
	if (nread <= 0)
		return 0;

	buf[nread] = '\0';
	line = strtok_r(buf, "\n", &saveptr);
	while (line != SCE_NULL) {
		char *trimmed = trim_ws(line);
		if (trimmed[0] != '\0' && trimmed[0] != '#' && trimmed[0] != ';') {
			char *eq = strchr(trimmed, '=');
			if (eq != SCE_NULL) {
				*eq = '\0';
				apply_config_kv(trim_ws(trimmed), trim_ws(eq + 1));
			}
		}
		line = strtok_r(SCE_NULL, "\n", &saveptr);
	}
	return 0;
}
