/*
 * Size formatting helper (KB / MB / GB) (0x81064358 CEX).
 */
#include <scetypes.h>
#include <std/string>
#include <std/string.h>
#include <std/stdio.h>

#define SIZE_KB_THRESHOLD_KB 9999u
#define SIZE_MB_THRESHOLD_KB 0x9C3C00u

/* 0x81064358 */
void shellSizeTextKb(paf::wstring *text, SceUInt32 sizeKb)
{
	wchar_t buf[16];
	if (sizeKb > SIZE_KB_THRESHOLD_KB) {
		if (sizeKb > SIZE_MB_THRESHOLD_KB)
			sce_paf_swprintf(buf, 16, L"%d GB", sizeKb >> 20);
		else
			sce_paf_swprintf(buf, 16, L"%d MB", sizeKb >> 10);
	} else {
		sce_paf_swprintf(buf, 16, L"%d KB", sizeKb);
	}
	text->assign(buf, sce_paf_wcslen(buf));
}
