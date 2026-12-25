/*
 * Sony CalendarCore CalendarCollection data model (0x8101e72c..0x8101f668).
 */
#include <std/stdlib.h>
#include <std/string.h>

#include "calendar_core_types.h"
#include "calendar_nsx_types.h"
#include "calendar_storage_types.h"
#include "cal_core_const.h"
#include "cal_sql_const.h"

static const paf::string kCollectionColEmptyStr("");

/* 19 projection columns of tbl_calendar_collection (0x8113c918) */
const CalendarColumnDef kCalendarCollectionColumns[19] = {
	{  0, 2, kCollectionColEmptyStr, 'A', false },
	{  1, 2, kCollectionColEmptyStr, 'B', false },
	{  2, 2, kCollectionColEmptyStr, 'C', false },
	{  3, 2, kCollectionColEmptyStr, 'D', false },
	{  4, 2, kCollectionColEmptyStr, 'E', false },
	{  5, 2, kCollectionColEmptyStr, 'F', false },
	{  6, 2, kCollectionColEmptyStr, 'G', false },
	{  7, 2, kCollectionColEmptyStr, 'H', false },
	{  8, 2, kCollectionColEmptyStr, 'I', false },
	{  9, 2, kCollectionColEmptyStr, 'J', false },
	{ 10, 2, kCollectionColEmptyStr, 'K', false },
	{ 11, 2, kCollectionColEmptyStr, 'L', false },
	{ 12, 2, kCollectionColEmptyStr, 'M', false },
	{ 13, 2, kCollectionColEmptyStr, 'N', false },
	{ 14, 2, kCollectionColEmptyStr, 'O', false },
	{ 15, 2, kCollectionColEmptyStr, 'P', false },
	{ 16, 2, kCollectionColEmptyStr, 'Q', false },
	{ 17, 2, kCollectionColEmptyStr, 'R', false },
	{ 18, 2, kCollectionColEmptyStr, 'S', false },
};

CollectionSyncResult::CollectionSyncResult()
	: m_entries()
	, m_existUnseen(false)
{
	m_entries.clear();
}

void CollectionSyncResult::AddEntry(const int32_t &action,
				    const paf::common::SharedPtr<CalendarCollection> &col)
{
	CollectionSyncEntry entry;
	entry.action = action;
	entry.collection = col;
	m_entries.push_back(entry);
}

#ifndef CALENDAR_BG_BUILD
CalendarCollection::CalendarCollection()
	: m_calendarId(0)
	, m_displayName("")
	, m_visible(true)
	, m_readOnly(false)
	, m_color(0.0f, 0.0f, 0.0f, 0.0f)
	, m_colorId(-1)
	, m_ctag("")
	, m_href("")
	, m_etag("")
	, m_syncVersion(0)
	, m_accountName("")
	, m_createdDate("")
	, m_modifiedDate("")
	, m_description("")
	, m_accountId(0)
	, m_isDefault(false)
	, m_lastSyncTime("")
	, m_lastModifiedTime("")
	, m_providerType(0)
	, m_syncToken("")
	, m_colorHex("")
{
}
#endif

CalendarCollection::CalendarCollection(const NsxCatalogEntry &entry, int64_t providerType)
	: m_calendarId(0)
	, m_displayName(entry.m_name)
	, m_visible(true)
	, m_readOnly(false)
	, m_color(0.0f, 0.0f, 0.0f, 0.0f)
	, m_colorId(-1)
	, m_ctag("")
	, m_href(entry.m_icsTarget)
	, m_etag(entry.m_iconTarget)
	, m_syncVersion(0)
	, m_accountName(entry.m_desc)
	, m_createdDate()
	, m_modifiedDate()
	, m_description(entry.m_url)
	, m_accountId(entry.m_id)
	, m_isDefault(false)
	, m_lastSyncTime("")
	, m_lastModifiedTime()
	, m_providerType(providerType)
	, m_syncToken(entry.m_owner)
	, m_colorHex(entry.m_minSupportedVer)
{
	m_createdDate = CalConvertRfc3339ToCompact(entry.m_fromDate);
	m_modifiedDate = CalConvertRfc3339ToCompact(entry.m_untilDate);
	m_lastModifiedTime = CalConvertRfc3339ToCompact(entry.m_lastModified);

	paf::string rgbaHex(entry.m_bgColor);
	if (rgbaHex.size() >= 8) {
		float r = (float)sce_paf_strtol(rgbaHex.substr(0, 2).c_str(), NULL, 16) / 255.0f;
		float g = (float)sce_paf_strtol(rgbaHex.substr(2, 2).c_str(), NULL, 16) / 255.0f;
		float b = (float)sce_paf_strtol(rgbaHex.substr(4, 2).c_str(), NULL, 16) / 255.0f;
		float a = (float)sce_paf_strtol(rgbaHex.substr(6, 2).c_str(), NULL, 16) / 255.0f;
		m_color = paf::math::v4(r, g, b, a);
	}

	if (m_color == paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f)) {
		paf::math::v4 found(0.0f, 0.0f, 0.0f, 0.0f);
		for (size_t i = 0; i < 38; ++i) {
			if (kCalColorTable[i].colorId == entry.m_colorIndex) {
				found = kCalColorTable[i].rgba;
				break;
			}
		}
		m_color = found;
	}
}


int CalendarCollection::UpdateLastSyncTime()
{
	paf::string nowStr;
	int ret = CalGetCurrentUtcString(nowStr);
	if (ret == 0)
		m_lastSyncTime = nowStr;
	return ret;
}

int CalendarCollection::UpdateLastModifiedTime()
{
	paf::string nowStr;
	int ret = CalGetCurrentUtcString(nowStr);
	if (ret == 0)
		m_lastModifiedTime = nowStr;
	return ret;
}
