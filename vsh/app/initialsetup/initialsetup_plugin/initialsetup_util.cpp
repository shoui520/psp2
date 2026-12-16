/*
 * Shared registry, region, language, and hardware-model helpers for initialsetup.self.
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <kernel/regmgr.h>
#include <system/system.h>
#include "initialsetup_plugin.h"

using namespace paf;

namespace {

int32_t s_region = 0;
int32_t s_language = -1;

} /* namespace */

int32_t getRegionCode()
{
	if (s_region == 0) {
		char buf[4] = { 0, 0, 0, 0 };
		s_region = sceRegMgrSrvGetRegionStr(buf, sizeof(buf));
	}
	return s_region;
}

void logRegMgrError(int32_t err)
{
	showSystemError(err, 1);
}

int32_t getDefaultSystemLanguage()
{
	if (s_language == -1) {
		int32_t val;
		int32_t err = sceRegMgrGetKeyInt("/CONFIG/SYSTEM", "language", &val);
		if (err != 0) {
			showSystemError(err, 1);
			return 1;
		}
		s_language = val;
	}
	return s_language;
}

void setSystemLanguage(int32_t language)
{
	if (s_language != language) {
		int32_t err = sceRegMgrSetKeyInt("/CONFIG/SYSTEM", "language", language);
		if (err != 0) {
			showSystemError(err, 1);
		} else {
			s_language = language;
		}
	}
}

int32_t getInitializeFlag()
{
	int32_t val = 0;
	int32_t err = sceRegMgrGetKeyInt("/CONFIG/SYSTEM", "initialize", &val);
	if (err != 0)
		showSystemError(err, 1);
	return val;
}

void setInitializeFlag(int32_t flag)
{
	int32_t err = sceRegMgrSetKeyInt("/CONFIG/SYSTEM", "initialize", flag);
	if (err != 0)
		showSystemError(err, 1);
}

bool isDolceModel()
{
	return system::Model::GetType() == 1;
}
