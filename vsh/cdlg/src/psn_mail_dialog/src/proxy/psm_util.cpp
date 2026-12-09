/*
 * Date/time formatting and UTF-8 / ASCII string helpers for SceNpMessageDlgImplPlugin.
 */
#include <stdarg.h>
#include <stddef.h>
#include <scetypes.h>
#include <std/stdio.h>
#include <std/stdlib.h>
#include <std/string.h>
#include <wchar.h>
#include <rtc/rtc.h>
#include <datetime/datetime.h>
#include "psm_proxy_common.h"

namespace paf {

/* Out-of-line specializations required by popup_list.cpp / widget.h */
template<>
__attribute__((noinline))
vector<ui::ResolutionData, allocator<ui::ResolutionData> >::vector(
	const vector<ui::ResolutionData, allocator<ui::ResolutionData> > &right)
{
	count = 0;
	limit = 0;
	ui::ResolutionData *buf = alloc.allocate(right.limit);
	if (buf == NULL)
		alloc.report_failure();
	ptr = buf;
	if (buf != NULL) {
		count = right.count;
		limit = right.limit;
		for (size_type i = 0; i < count; ++i)
			PAF_PLACEMENT_NEW_COPY(&ptr[i], ui::ResolutionData, right.ptr[i]);
	}
}

template<>
int vector<ui::FocusShape, allocator<ui::FocusShape> >::push_back(const ui::FocusShape &val)
{
	int result;

	if (count + 1 <= limit || (result = reserve(limit + 10)) != 0) {
		PAF_PLACEMENT_NEW_COPY(&ptr[count], ui::FocusShape, val);
		result = ++count;
	}
	return result;
}

} /* namespace paf */

namespace psm_proxy {

paf::wstring FormatUtcDateTime(SceUInt64 utcTick, const wchar_t *fmt)
{
	SceUInt64 utc = utcTick;
	SceUInt64 localTick = 0;
	paf::rtc::DateTime dt;
	paf::rtc::ConvertUtcToLocalTime(&utc, &localTick);
	paf::rtc::ConvertTickToDateTime(&localTick, &dt, NULL);

	paf::datetime::DateTime pdt(dt.year, dt.month, dt.day,
				    dt.hour, dt.minute, dt.second, 0);
	wchar_t buf[64];
	sce_paf_memset(buf, 0, sizeof(buf));
	pdt.Format(buf, 64, fmt, false);
	return paf::wstring(buf);
}

paf::wstring FormatCurrentLocalDateTime()
{
	SceUInt64 nowTick = 0;
	paf::rtc::GetCurrentTick(&nowTick);
	return FormatUtcDateTime(nowTick, L"%x %X");
}

SceSize CopyUtf16ToUtf8Truncated(const paf::wstring &src, char *dst, SceSize maxBytes)
{
	paf::string utf8 = msg_api::Utf16ToUtf8(src);
	const char *p = utf8.c_str();
	SceSize copyLen = 0;

	while (*p != '\0') {
		unsigned char c = static_cast<unsigned char>(*p);
		SceSize charLen = 1;
		if ((c & 0x80u) != 0) {
			if ((c & 0xE0u) == 0xC0u)
				charLen = 2;
			else if ((c & 0xF0u) == 0xE0u)
				charLen = 3;
			else if ((c & 0xF8u) == 0xF0u)
				charLen = 4;
		}
		if (copyLen + charLen > maxBytes)
			break;
		copyLen += charLen;
		p += charLen;
	}

	sce_paf_memcpy(dst, utf8.c_str(), copyLen);
	return utf8.size();
}

paf::string ToLowerAscii(const paf::string &src)
{
	SceSize allocSize = src.size() + 1;
	char *buf = static_cast<char *>(sce_paf_malloc(allocSize));
	if (buf == NULL)
		return paf::string("");

	sce_paf_memset(buf, 0, allocSize);
	sce_paf_strncpy(buf, src.c_str(), src.size());
	for (SceSize i = 0; i < src.size(); ++i) {
		if (buf[i] >= 'A' && buf[i] <= 'Z')
			buf[i] = static_cast<char>(buf[i] + 32);
	}
	paf::string out(buf);
	sce_paf_free(buf);
	return out;
}

} /* namespace psm_proxy */
