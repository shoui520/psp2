/*
 * Sony CalendarCore CalendarSystemInfo singleton (0x8102017c..0x81020d60).
 */
#include <string.h>
#include <std/string.h>
#include <std/stdlib.h>
#include <regmgr/regmgr.h>
#include <libkernel/libkernel.h>
extern "C" {
#include <kernel/openpsid.h>
}
#include <libsha1.h>
#include <np/np_manager.h>

#include "calendar_core_types.h"
#include "cal_tz_const.h"

namespace {

static CalendarSystemInfo *s_systemInfo = NULL;
static const char kHexDigitsLower[] = "0123456789abcdef";

} /* namespace */

CalendarSystemInfo::CalendarSystemInfo()
	: m_npEnv("")
	, m_npCountry("")
	, m_npLang("")
	, m_birthYear(0)
	, m_birthMonth(0)
	, m_birthDay(0)
	, m_autoSummerTime(false)
	, m_region(0)
	, m_swVersion()
	, m_langParam(-1)
{
}

CalendarSystemInfo::~CalendarSystemInfo()
{
}

CalendarSystemInfo *CalendarSystemInfo::Instance()
{
	if (s_systemInfo == NULL)
		s_systemInfo = new CalendarSystemInfo();
	return s_systemInfo;
}

void CalendarSystemInfo::Destroy()
{
	if (s_systemInfo != NULL) {
		delete s_systemInfo;
		s_systemInfo = NULL;
	}
}

int CalendarSystemInfo::LoadRegistry()
{
	char envBuf[17];
	memset(envBuf, 0, sizeof(envBuf));
	if (sceRegMgrGetKeyStr("/CONFIG/NP", "env", envBuf, sizeof(envBuf)) != 0)
		sce_paf_printf_dummy();
	m_npEnv.assign(envBuf, sce_paf_strlen(envBuf));

	char countryBuf[3];
	memset(countryBuf, 0, sizeof(countryBuf));
	if (sceRegMgrGetKeyStr("/CONFIG/NP", "country", countryBuf, sizeof(countryBuf)) != 0)
		sce_paf_printf_dummy();
	m_npCountry.assign(countryBuf, sce_paf_strlen(countryBuf));

	char langBuf[6];
	memset(langBuf, 0, sizeof(langBuf));
	if (sceRegMgrGetKeyStr("/CONFIG/NP", "lang", langBuf, sizeof(langBuf)) != 0)
		sce_paf_printf_dummy();
	m_npLang.assign(langBuf, sce_paf_strlen(langBuf));

	int birthVal = 0;
	if (sceRegMgrGetKeyInt("/CONFIG/NP", "yob", &birthVal) != 0)
		sce_paf_printf_dummy();
	m_birthYear = birthVal;

	if (sceRegMgrGetKeyInt("/CONFIG/NP", "mob", &birthVal) != 0)
		sce_paf_printf_dummy();
	m_birthMonth = birthVal;

	if (sceRegMgrGetKeyInt("/CONFIG/NP", "dob", &birthVal) != 0)
		sce_paf_printf_dummy();
	m_birthDay = birthVal;

	int langParam = -1;
	if (sceRegMgrSystemParamGetInt(0x00100591, &langParam) != 0)
		sce_paf_printf_dummy();
	m_langParam = langParam;

	int autoSummer = 0;
	if (sceRegMgrGetKeyInt("/CONFIG/DATE", "auto_summer_time", &autoSummer) != 0)
		sce_paf_printf_dummy();
	m_autoSummerTime = (autoSummer != 0);

	int region = sceRegMgrSrvGetRegion();
	if (region <= 0)
		sce_paf_printf_dummy();
	m_region = region;

	return 1;
}

int CalendarSystemInfo::Initialize()
{
	return LoadRegistry();
}

paf::string CalendarSystemInfo::GetSystemSwVersion()
{
	if (m_swVersion.empty()) {
		SceKernelSystemSwVersion swVer;
		swVer.size = sizeof(swVer);
		if (sceKernelGetSystemSwVersion(&swVer) == 0)
			m_swVersion.assign(swVer.versionString, sce_paf_strlen(swVer.versionString));
	}
	return m_swVersion;
}

int CalendarSystemInfo::GetOpenPsIdHash(paf::string &outHex)
{
	SceKernelOpenPsId openPsId;
	uint8_t digest[20];

	int ret = sceKernelGetOpenPsId(&openPsId);
	if (ret == 0) {
		sce_paf_memset(digest, 0, sizeof(digest));
		ret = sceSha1Digest((const uint8_t *)&openPsId, sizeof(openPsId), digest);
		if (ret == 0) {
			for (int i = 0; i < 20; ++i) {
				outHex.append(1, kHexDigitsLower[digest[i] >> 4]);
				outHex.append(1, kHexDigitsLower[digest[i] & 0x0F]);
			}
			return ret;
		}
	}
	sce_paf_printf_dummy();
	return ret;
}

int CalendarSystemInfo::GetNpAccountId(paf::string &outId)
{
	SceNpManagerCacheParam cache;
	int ret = sceNpManagerGetCachedParam(&cache);
	if (ret >= 0) {
		SceNpId npId = cache.npId;
		outId.assign(npId.handle.data, sce_paf_strlen(npId.handle.data));
	} else {
		sce_paf_printf_dummy();
	}
	return ret;
}
