/*
 * ScePhotoImportDialogPlugin: application-specific SQL filter and title quirks
 * (0x81009030..0x810090FF).
 */
#include <stddef.h>
#include <scetypes.h>
#include <kernel.h>
#include <libkernel/libkernel.h>
#include <appmgr.h>
#include "photo_app_quirk.h"

static const PhotoAppQuirk s_photoAppQuirks[] = {
	{
		"NPXS10028",
		" AND width='960' AND height='544' AND (UPPER(content_path) like '%.PNG')",
		paf::IDParam((uint32_t)0xBEFF62F3u),
		Locale_JP
	}
};

/* 0x81009030 */
const PhotoAppQuirk *GetPhotoAppQuirk()
{
	char titleId[16];
	sceClibMemset(titleId, 0, sizeof(titleId));

	if (sceAppMgrAppParamGetString(0, 12, titleId, 10) == 0) {
		for (SceUInt32 i = 0; i < sizeof(s_photoAppQuirks) / sizeof(s_photoAppQuirks[0]); ++i) {
			if (sceClibStrcmp(titleId, s_photoAppQuirks[i].titleId) == 0)
				return &s_photoAppQuirks[i];
		}
	}
	return NULL;
}
