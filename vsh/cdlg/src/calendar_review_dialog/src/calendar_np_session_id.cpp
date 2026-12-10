/*
 * Sony CalendarCore NP session ID hex formatting helper (0x810398cc..0x81039968).
 */
#include <std/stdio.h>
#include <std/string.h>

#include "calendar_nsx_types.h"

extern "C" int SceNpManager_CFAEB050(void *accountId);

static paf::string s_cachedNpSessionId("");

bool CalGetNpSessionIdHex(paf::string &out)
{
	if (s_cachedNpSessionId.empty()) {
		uint8_t rawId[32];
		sce_paf_memset(rawId, 0, sizeof(rawId));
		if (SceNpManager_CFAEB050(rawId) < 0) {
			sce_paf_printf_dummy();
			return false;
		}
		char hexBuf[65];
		sce_paf_memset(hexBuf, 0, sizeof(hexBuf));
		for (int i = 0; i < 32; ++i)
			sce_paf_snprintf(&hexBuf[i * 2], 3, "%02X", (unsigned int)rawId[i]);
		s_cachedNpSessionId = hexBuf;
	}
	out = s_cachedNpSessionId;
	return true;
}
