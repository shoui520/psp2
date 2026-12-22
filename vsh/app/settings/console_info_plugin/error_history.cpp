/*
 * SceSettings console_info_plugin Error History & Formatting Helpers
 * (0x810272a8..0x810280bc CEX):
 * Error history ring buffer, timestamp/relative-time formatting, NAT type text,
 * BCD version formatting, and debug version label elements.
 */
#include <scetypes.h>
#include <std/stdio.h>
#include <std/string.h>
#include <std/string>
#include <common/char_encoding.h>
#include <rtc/rtc.h>
#include <datetime/datetime.h>
#include <plugin.h>
#include <element_types.h>
#include <ui_manager/ui_manager.h>
#include <locale_format/locale_format.h>
#include "console_info_plugin.h"

using namespace paf;

extern "C" {
int32_t sceErrorHistoryGetError(int32_t index, void *outInfo);
int32_t sceRegMgrGetKeyInt(const char *category, const char *name, int32_t *buf);
int32_t sceRegMgrGetRegVersion(void);
}

namespace {

static ErrorHistoryEntry *s_errorHistory = NULL;
static int s_selectedErrorIndex = -1;

} /* namespace */

/* 0x810272a8 */
SceInt32 errorHistoryInit()
{
	if (s_errorHistory == NULL) {
		s_errorHistory = new ErrorHistoryEntry[10];
		if (s_errorHistory == NULL)
			return (SceInt32)0x8001000Cu;
		sce_paf_memset(s_errorHistory, 0, sizeof(ErrorHistoryEntry) * 10);
	}
	return 0;
}

/* 0x810272e2 */
void errorHistoryTerm()
{
	if (s_errorHistory != NULL) {
		delete[] s_errorHistory;
		s_errorHistory = NULL;
	}
}

/* 0x81027302 */
ErrorHistoryEntry *errorHistoryGetEntry(int index)
{
	return &s_errorHistory[index];
}

/* 0x81027316 */
ErrorHistoryEntry *errorHistoryGetSelected()
{
	if ((unsigned int)s_selectedErrorIndex <= 9)
		return &s_errorHistory[s_selectedErrorIndex];
	return NULL;
}

/* 0x8102733e */
int errorHistoryCount()
{
	int count = 0;
	for (int i = 0; i < 10; ++i) {
		if (s_errorHistory[i].errorCode != 0)
			++count;
	}
	return count;
}

/* 0x81027360 */
int errorHistorySelect(unsigned int index)
{
	if (index > 9)
		return -1;
	s_selectedErrorIndex = (int)index;
	return 0;
}

/* 0x8102737e */
int errorHistoryRefresh()
{
	ErrorHistoryEntry *prev = new ErrorHistoryEntry[10];
	sce_paf_memcpy(prev, s_errorHistory, sizeof(ErrorHistoryEntry) * 10);

	int changed = 0;
	for (int i = 0; i < 10; ++i) {
		sce_paf_memset(&s_errorHistory[i], 0, sizeof(ErrorHistoryEntry));
		sceErrorHistoryGetError(i, &s_errorHistory[i]);
	}

	if (sce_paf_memcmp(s_errorHistory, prev, sizeof(ErrorHistoryEntry) * 10) != 0)
		changed = 1;
	delete[] prev;
	return changed;
}

/* 0x810273f0 */
wstring formatErrorDateTime(const SceUInt64 *tick)
{
	rtc::DateTime rtcDt;
	rtc::ConvertTickToDateTime(tick, &rtcDt, NULL);
	datetime::DateTime dt(rtcDt.year, rtcDt.month, rtcDt.day,
			      rtcDt.hour, rtcDt.minute, rtcDt.second, rtcDt.microsecond);
	wstring prevFmt = datetime::DateTime::GetTimeFormat();
	int timeFmt = 0;
	sceRegMgrGetKeyInt("/CONFIG/DATE", "time_format", &timeFmt);
	if (timeFmt != 0)
		datetime::DateTime::SetTimeFormat(L"%H:%M:%S");
	else
		datetime::DateTime::SetTimeFormat(L"%I:%M:%S %p");

	wchar_t buf[32];
	dt.Format(buf, 32, L"%c", false);
	datetime::DateTime::SetTimeFormat(prevFmt.c_str());
	return wstring(buf);
}

/* 0x810274f4 */
wstring formatRelativeTime(const SceUInt64 *tick)
{
	SceUInt64 now = 0;
	rtc::GetCurrentLocalTick(&now);
	if (now < *tick)
		return wstring(L"");

	SceUInt64 diffMin = (now - *tick) / 1000ULL / 1000ULL / 60ULL;
	Plugin *plugin = Plugin::Find("console_info_plugin");
	if (plugin == NULL)
		return wstring(L"");

	wchar_t numBuf[8];
	sce_paf_memset(numBuf, 0, sizeof(numBuf));

	if (diffMin < 2) {
		const wchar_t *str = plugin->GetString(IDParam("", 0x93D80BE7u));
		return wstring(str);
	}
	if (diffMin < 60) {
		sce_paf_swprintf(numBuf, 8, L"%lld", (long long)diffMin);
		const wchar_t *fmt = plugin->GetString(IDParam("", 0xA6D44F10u));
		return vshFormatMessage(fmt, numBuf);
	}

	SceUInt64 diffHour = diffMin / 60ULL;
	if (diffHour < 2) {
		const wchar_t *str = plugin->GetString(IDParam("", 0x0989E4ABu));
		return wstring(str);
	}
	if (diffHour < 48) {
		sce_paf_swprintf(numBuf, 8, L"%lld", (long long)diffHour);
		const wchar_t *fmt = plugin->GetString(IDParam("", 0x3A2A7190u));
		return vshFormatMessage(fmt, numBuf);
	}

	SceUInt64 diffDays = diffHour / 24ULL;
	if (diffDays < 62) {
		sce_paf_swprintf(numBuf, 8, L"%lld", (long long)diffDays);
		const wchar_t *fmt = plugin->GetString(IDParam("", 0x0370A5C7u));
		return vshFormatMessage(fmt, numBuf);
	}

	rtc::DateTime nowDt, thenDt;
	rtc::ConvertTickToDateTime(&now, &nowDt, NULL);
	rtc::ConvertTickToDateTime(tick, &thenDt, NULL);
	int diffMonths = (nowDt.year - thenDt.year) * 12 + (nowDt.month - thenDt.month);
	if (nowDt.day < thenDt.day)
		diffMonths -= 1;
	sce_paf_swprintf(numBuf, 8, L"%lld", (long long)diffMonths);
	const wchar_t *fmt = plugin->GetString(IDParam("", 0xE0C1D39Eu));
	return vshFormatMessage(fmt, numBuf);
}

/* 0x810279e4 */
wstring formatNatTypeString(int natState)
{
	Plugin *plugin = Plugin::Find("console_info_plugin");
	switch (natState) {
	case 1:
		return wstring(plugin->GetString(IDParam("", 0x5E258065u)));
	case 2:
		return wstring(plugin->GetString(IDParam("", 0x2486D6FCu)));
	case 3:
		return vshFormatMessage(plugin->GetString(IDParam("", 0xE1E9CDFAu)), L"1");
	case 4:
		return vshFormatMessage(plugin->GetString(IDParam("", 0xE1E9CDFAu)), L"2");
	case 5:
		return vshFormatMessage(plugin->GetString(IDParam("", 0xE1E9CDFAu)), L"3");
	default:
		return wstring(plugin->GetString(IDParam("", 0xAF471967u)));
	}
}

/* 0x81027d46 */
string truncateUtf8String(const char *s)
{
	if (sce_paf_strlen(s) < 0xFF)
		return string(s);

	wstring wstr;
	if (common::Utf8ToUtf16(s, &wstr) <= 0) {
		common::Utf8ToUtf16(s, &wstr, 24);
	} else if (!wstr.empty()) {
		wstr.erase(wstr.size() - 1, 1);
	}

	string out;
	common::Utf16ToUtf8(wstr, &out, 24);
	out.append("...");
	return out;
}

/* 0x81027e88 */
string formatBcdSystemVersion(SceUInt32 ver)
{
	char buf[8];
	sce_paf_snprintf(buf, sizeof(buf), "%d.%02d",
			 ((ver >> 24) & 0xF) + 10 * (ver >> 28),
			 ((ver >> 16) & 0xF) + 10 * ((ver >> 20) & 0xF));
	return string(buf);
}

/* 0x81027efc */
string formatSystemVersionWithBuild(const char *verStr, SceUInt32 build)
{
	char buf[23];
	sce_paf_snprintf(buf, sizeof(buf), "%s\n(%02x-%03x-%03x)",
			 verStr, (build >> 24) & 0xFF, (build >> 12) & 0xFFF, build & 0xFFF);
	return string(buf);
}

/* 0x81028012 */
void addRegistryVersionLabel(int titleOnly)
{
	SceUInt32 regVer = (SceUInt32)sceRegMgrGetRegVersion();
	char buf[16];
	sce_paf_snprintf(buf, sizeof(buf), "%03x.%03x.%02x",
			 regVer >> 20, (regVer >> 8) & 0xFFF, regVer & 0xFF);
	LabelElement *elem = new LabelElement(true);
	SceAppSettings_5FD4997E(elem, "id", "reg_version");
	if (titleOnly != 0) {
		SceAppSettings_5FD4997E(elem, "title", buf);
	} else {
		SceAppSettings_5FD4997E(elem, "title", "Settings format Version");
		SceAppSettings_736A13B1(elem, buf);
	}
	UIManager::addElement(NULL, elem);
}
