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

/* 0x810643DC */
paf::wstring shellFormatText(const wchar_t *format, const wchar_t *first,
			     const wchar_t *second, const wchar_t *third,
			     const wchar_t *fourth, const wchar_t *fifth,
			     const wchar_t *sixth, const wchar_t *seventh,
			     const wchar_t *eighth, const wchar_t *ninth,
			     const wchar_t *tenth, const wchar_t *eleventh)
{
	const wchar_t *replacements[11] = {
		first, second, third, fourth, fifth, sixth,
		seventh, eighth, ninth, tenth, eleventh
	};

	paf::wstring result;
	const wchar_t *cursor = format;
	int matchCount = 0;

	for (;;) {
		const wchar_t *percent = sce_paf_wcschr(cursor, L'%');
		if (percent == NULL) {
			if (matchCount != 0)
				result.append(cursor, sce_paf_wcslen(cursor));
			else
				result = format;
			break;
		}

		result.append(cursor, static_cast<paf::wstring::size_type>(percent - cursor));
		wchar_t nextCh = percent[1];
		const wchar_t *next = percent + 2;
		if (nextCh == L'%') {
			result.append(1, L'%');
		} else if (nextCh >= L'1' && nextCh <= L'9') {
			const wchar_t *rep = replacements[nextCh - L'1'];
			result.append(rep, sce_paf_wcslen(rep));
		} else if (nextCh == L'(') {
			if (percent[2] == L'1' && percent[3] >= L'0' && percent[3] <= L'1' &&
			    percent[4] == L')') {
				const wchar_t *rep = replacements[9 + (percent[3] - L'0')];
				result.append(rep, sce_paf_wcslen(rep));
				next = percent + 5;
			}
		} else if (nextCh == L'\0') {
			return result;
		}
		cursor = next;
		matchCount++;
	}

	return result;
}
