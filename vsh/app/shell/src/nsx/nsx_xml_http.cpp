/*
 * nsx_xml_http.cpp
 * HTTP conditional GET / Last-Modified helpers for NSX (WhatsNew & PushInfo)
 * (3.650.011-CEX: 0x81232480..0x81232727).
 */
#include "nsx_internal.h"
#include <rtc.h>

int nsxHttpOpenIfModified(paf::HttpFile *httpFile, const char *url,
			  const SceUInt64 *ifModifiedTick)
{
	paf::HttpFile::OpenArg arg;
	int ret = arg.ParseUrl(url);
	if (ret != 0) {
		return ret;
	}
	if (*ifModifiedTick != 0) {
		SceRtcTick utc;
		char dateBuf[64];
		utc.tick = *ifModifiedTick;
		if (sceRtcFormatRFC2822(dateBuf, &utc, 0) == 0) {
			arg.AddRequestHeader("If-Modified-Since", dateBuf);
		}
	}
	return httpFile->Open(&arg);
}

SceUInt64 nsxHttpGetLastModifiedTick(const paf::HttpFile *httpFile)
{
	paf::string lastModified;
	SceUInt64 tick = 0;
	if (const_cast<paf::HttpFile *>(httpFile)->GetResponseHeader(
		    "Last-Modified", lastModified) == 0 &&
	    lastModified.size() != 0) {
		SceRtcTick utc;
		utc.tick = 0;
		if (sceRtcParseDateTime(&utc, lastModified.c_str()) == 0) {
			tick = utc.tick;
		}
	}
	return tick;
}
