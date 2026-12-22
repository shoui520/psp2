/* String, file and clock helpers of the message middleware. */
#include <stdarg.h>
#include <stddef.h>
#include <scetypes.h>
#include <kernel/iofilemgr.h>
#include <rtc.h>
#include <std/stdio.h>
#include <std/stdlib.h>
#include <std/string.h>
#include <common/char_encoding.h>
#include "mw_util.h"

namespace msgmw {

paf::string FormatString(const char *fmt, ...)
{
	va_list ap;

	va_start(ap, fmt);

	int len = sce_paf_vsnprintf(NULL, 0, fmt, ap);
	char buf[len + 1];

	sce_paf_vsnprintf(buf, len + 1, fmt, ap);
	va_end(ap);
	return paf::string(buf);
}

int AssignFormat(paf::string *out, const char *fmt, ...)
{
	va_list ap;

	va_start(ap, fmt);

	int len = sce_paf_vsnprintf(NULL, 0, fmt, ap);
	char buf[len + 1];

	sce_paf_vsnprintf(buf, len + 1, fmt, ap);
	va_end(ap);
	*out = buf;
	return len;
}

bool FileExists(const paf::string &path, SceSize *size)
{
	bool exists = true;
	SceIoStat *stat = (SceIoStat *)Alloc(sizeof(SceIoStat));

	if (stat != NULL) {
		if (sceIoGetstat(path.c_str(), stat) != 0)
			exists = false;
		else if (size != NULL)
			*size = (SceSize)stat->st_size;
		Free(stat);
	}
	return exists;
}

bool FileRemove(const paf::string &path)
{
	return sceIoRemove(path.c_str()) == 0;
}

paf::string Utf16ToUtf8(const paf::wstring &src)
{
	paf::string dst;

	paf::common::Utf16ToUtf8(src, &dst);
	return dst;
}

paf::wstring Utf8ToUtf16(const paf::string &src)
{
	paf::wstring dst;

	paf::common::Utf8ToUtf16(src, &dst, 0);
	return dst;
}

SceUInt64 GetCurrentTick()
{
	SceRtcTick tick;

	if (sceRtcGetCurrentNetworkTick(&tick) == 0)
		return tick.tick;
	if (sceRtcGetCurrentTick(&tick) == 0)
		return tick.tick;
	return 0;
}

}
