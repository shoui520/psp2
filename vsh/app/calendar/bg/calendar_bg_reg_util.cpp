/*
 * SceCalendarBg (vs0:app/NPXS10092/eboot.bin): registry date/time format
 * helpers (0x8100384c..0x8100407b).
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <kernel/regmgr.h>
#include <std/string.h>

#include "calendar_bg_internal.h"
#include "cal_tz_const.h"

/* 0x8100384C */
int CalBgGetDateFormat()
{
	RegMgrKeyInfo info;
	sce_paf_memset(&info, 0, sizeof(info));
	info.size = sizeof(info);
	info.name = "date_format";
	info.type = 0;
	info.valueSize = 4;

	if (sceRegMgrGetKeys("/CONFIG/DATE", &info, 1) != 0)
		return -1;
	return info.value;
}

/* 0x810038AC */
int CalBgGetTimeFormat()
{
	RegMgrKeyInfo info;
	sce_paf_memset(&info, 0, sizeof(info));
	info.size = sizeof(info);
	info.name = "time_format";
	info.type = 0;
	info.valueSize = 4;

	if (sceRegMgrGetKeys("/CONFIG/DATE", &info, 1) != 0)
		return -1;
	return info.value;
}

template paf::string &paf::string::append(const char *, paf::string::size_type);
