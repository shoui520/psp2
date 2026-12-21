#include "gamedata_jobs.h"

#include <stdlib.h>
#include <string.h>
#include <std/map>
#include <common/string_util.h>
#include <rtc/rtc.h>

extern "C" {
void *sceClibMemset(void *dst, int ch, SceSize len);
}

/* External helpers from gamedata_util.cpp / gamedata_calc_size.cpp / shell */
int32_t gamedataGetAccountId(uint64_t *outAccountId);
int32_t gamedataFormatUtcTick(const uint64_t *utcTick, paf::string *outStr);
int32_t gamedataFormatRtcDateTime(paf::rtc::DateTime dt, paf::string *outStr);
bool gamedataIsSpecialSystemApp(const paf::string &titleId);
bool gamedataIsSpecialUpdateApp(const paf::string &titleId);
int32_t gamedataGetPromoterUpdateInfo(const char *titleId, uint32_t *outStatus,
				      uint64_t *outSize);
int32_t gamedataGetPromoterAppSize(const char *titleId, uint64_t *outSize);
int32_t gamedataGetPromoterExtraInfo(const char *contentId, uint32_t *outFlags,
				     uint32_t *outAttr);
int32_t gamedataCalcAppSize(const char *titleId, uint64_t *outSize, bool includeAddcont,
			    bool includeSave, int32_t (*cancelCb)(void *), void *userData);
paf::wstring shellFormatText(const wchar_t *fmt, const wchar_t * = L"",
			     const wchar_t * = L"", const wchar_t * = L"",
			     const wchar_t * = L"", const wchar_t * = L"",
			     const wchar_t * = L"", const wchar_t * = L"",
			     const wchar_t * = L"", const wchar_t * = L"",
			     const wchar_t * = L"", const wchar_t * = L"");

namespace {

static const int32_t kErrInvalidParam   = (int32_t)0x80104800;
static const int32_t kErrAllocFail      = (int32_t)0x80104802;
static const int32_t kErrCanceled       = (int32_t)0x80104806;

static const uint32_t kHashNoExpiration = 0x97546463u;
static const uint32_t kHashExpired      = 0x7B505BD4u;
static const uint32_t kHashRemainDays   = 0xF3C900E6u;
static const uint32_t kHashRemainHours  = 0x8F8E24B3u;
static const uint32_t kHashRemainMins   = 0x3CE5BC46u;
static const uint32_t kHashRemainLess1m = 0x56E1CD78u;
static const uint32_t kHashParentalFmt  = 0x26A84C5Fu;

static const uint64_t kUnlimitedTick    = 0x7FFFFFFFFFFFFFFFULL;

static const uint32_t kLsdbKeyTitle     = 0xB891868Au;
static const uint32_t kLsdbKeyAppType   = 0x8DC0B7A9u;
static const uint32_t kLsdbKeyAttr      = 0xA89B0560u;
static const uint32_t kLsdbKeyDate      = 0x18B45AA7u;
static const uint32_t kLsdbKeyVersion   = 0x6706716Du;
static const uint32_t kLsdbKeyParental  = 0x93A3908Au;
static const uint32_t kLsdbKeyContentId = 0xF1C5D2D8u;

static int32_t isGetContentInfoCanceled(void *userData)
{
	return static_cast<GetContentInfoSourceJob *>(userData)->IsCanceled();
}

static const char *getLsdbText(paf::map<uint32_t, LsdbValue> *infoMap, uint32_t key)
{
	LsdbValue &val = (*infoMap)[key];
	if (val.type == LSDB_VALUE_TEXT && val.text != NULL) {
		return val.text->c_str();
	}
	return "";
}

static int32_t getLsdbInt(paf::map<uint32_t, LsdbValue> *infoMap, uint32_t key)
{
	LsdbValue &val = (*infoMap)[key];
	if (val.type == LSDB_VALUE_INTEGER) {
		return static_cast<int32_t>(val.integer);
	}
	return 0;
}

} /* anonymous namespace */

GetContentInfoSourceJob::GetContentInfoSourceJob(paf::Plugin *plugin, Callback cb,
						 int32_t category, const char *contentId,
						 void *userData, bool isPs1OrPsp, bool isImport)
	: paf::job::JobItem("Job_GetContentInfoSource", NULL),
	  m_plugin(plugin),
	  m_callback(cb),
	  m_userData(userData),
	  m_contentId(contentId),
	  m_isPs1OrPsp(isPs1OrPsp),
	  m_subContentIds(),
	  m_header(),
	  m_subItems(),
	  m_isImport(isImport)
{
	switch (category) {
	case 4:
		m_contentType = 0;
		break;
	case 5:
	case 6:
		m_contentType = 1;
		break;
	case 7:
		m_contentType = 2;
		break;
	case 10:
		m_contentType = 3;
		break;
	default:
		m_contentType = -1;
		break;
	}

	sceClibMemset(&m_header, 0, sizeof(m_header));
	m_subContentIds.clear();
	sceClibMemset(&m_status, 0, sizeof(m_status));
}

GetContentInfoSourceJob::~GetContentInfoSourceJob()
{
}

void GetContentInfoSourceJob::SetSubContentIds(const paf::vector<paf::string> *ids)
{
	m_subContentIds = *ids;
}

void GetContentInfoSourceJob::Finish(int result)
{
	if (IsCanceled()) {
		result = kErrCanceled;
	}
	if (m_callback != NULL) {
		m_callback(result, reinterpret_cast<int32_t>(m_contentId.c_str()),
			   &m_header, m_subItems, &m_status, m_userData);
	}
}

void GetContentInfoSourceJob::FillDefaultLicenseStrings(HostExportDetailSubItem *outItem)
{
	if (outItem != NULL) {
		outItem->title = paf::string("");
		outItem->size = 0;
		outItem->primaryText = paf::string("-");
		outItem->secondaryText = paf::string("-");
		outItem->tertiaryText = paf::string("-");
		outItem->quaternaryText = paf::string("-");
		outItem->isProtected = false;
		outItem->isInstalled = false;
	}
}

int32_t GetContentInfoSourceJob::QueryLicenseInfo(const char *contentId,
						  HostExportDetailSubItem *outItem)
{
	uint64_t accountId = 0;
	if (gamedataGetAccountId(&accountId) < 0) {
		accountId = 0;
	}

	GameDataLicenseInfo *lic = new GameDataLicenseInfo();
	if (lic == NULL) {
		return kErrAllocFail;
	}

	paf::string cidStr(contentId);
	if (lic->CheckNotRequired(cidStr) == 0) {
		outItem->isProtected = true;
		delete lic;
		return 0;
	}

	paf::string cidStr2(contentId);
	int32_t res = lic->Load(cidStr2, &accountId);
	if (res < 0) {
		delete lic;
		return res;
	}

	paf::string purchaseStr("-");
	if (lic->m_isValid) {
		res = gamedataFormatRtcDateTime(lic->m_purchaseDate, &purchaseStr);
	}
	outItem->primaryText = purchaseStr;

	paf::string startStr("-");
	if (lic->m_isValid) {
		res = gamedataFormatUtcTick(&lic->m_startTick, &startStr);
	}
	outItem->secondaryText = startStr;

	bool isUnlimited = false;
	paf::string endStr("-");
	if (lic->m_isValid) {
		if (lic->m_endTick == kUnlimitedTick) {
			isUnlimited = true;
		} else {
			res = gamedataFormatUtcTick(&lic->m_endTick, &endStr);
		}
	}
	outItem->tertiaryText = endStr;

	paf::string remainStr("-");
	if (lic->m_isValid) {
		SceRtcTick nowTick;
		sceClibMemset(&nowTick, 0, sizeof(nowTick));
		int32_t rtcRes = sceRtcGetCurrentNetworkTick(&nowTick);
		if (rtcRes >= 0) {
			paf::wstring wRemain;
			if (lic->m_endTick == kUnlimitedTick) {
				res = rtcRes;
				paf::IDParam id("");
				id.SetIDHash(kHashNoExpiration);
				const wchar_t *s = m_plugin->GetString(id);
				wRemain = (s != NULL) ? s : L"";
			} else if (nowTick.tick <= lic->m_endTick) {
				uint64_t diffMin = (lic->m_endTick - nowTick.tick) / 60000000ULL;
				uint64_t hours = diffMin / 60ULL;
				uint64_t mins = diffMin % 60ULL;
				res = rtcRes;
				if (hours >= 48) {
					wchar_t numBuf[16];
					sceClibMemset(numBuf, 0, sizeof(numBuf));
					sce_paf_swprintf(numBuf, 32, L"%d",
							 static_cast<uint32_t>(hours / 24));
					paf::IDParam id("");
					id.SetIDHash(kHashRemainDays);
					const wchar_t *fmt = m_plugin->GetString(id);
					wRemain = shellFormatText(fmt, numBuf, L"", L"", L"", L"",
								  L"", L"", L"", L"", L"");
				} else {
					wRemain = L"";
					if (hours != 0) {
						wchar_t numBuf[16];
						sceClibMemset(numBuf, 0, sizeof(numBuf));
						sce_paf_swprintf(numBuf, 32, L"%d",
								 static_cast<uint32_t>(hours));
						paf::IDParam id("");
						id.SetIDHash(kHashRemainHours);
						const wchar_t *fmt = m_plugin->GetString(id);
						wRemain = shellFormatText(fmt, numBuf, L"", L"", L"",
									  L"", L"", L"", L"", L"", L"");
					}
					if (mins != 0) {
						wchar_t numBuf[16];
						sceClibMemset(numBuf, 0, sizeof(numBuf));
						sce_paf_swprintf(numBuf, 32, L"%d",
								 static_cast<uint32_t>(mins));
						paf::IDParam id("");
						id.SetIDHash(kHashRemainMins);
						const wchar_t *fmt = m_plugin->GetString(id);
						paf::wstring mStr = shellFormatText(
							fmt, numBuf, L"", L"", L"", L"", L"", L"",
							L"", L"", L"");
						if (!wRemain.empty()) {
							wRemain.append(L" ");
						}
						wRemain.append(mStr);
					} else if (hours == 0) {
						paf::IDParam id("");
						id.SetIDHash(kHashRemainLess1m);
						const wchar_t *s = m_plugin->GetString(id);
						wRemain = (s != NULL) ? s : L"";
					}
				}
			} else {
				res = rtcRes;
				paf::IDParam id("");
				id.SetIDHash(kHashExpired);
				const wchar_t *s = m_plugin->GetString(id);
				wRemain = (s != NULL) ? s : L"";
			}
			paf::common::Utf16ToUtf8(wRemain, &remainStr, 2);
		} else {
			res = 0;
			if (isUnlimited) {
				paf::IDParam id("");
				id.SetIDHash(kHashNoExpiration);
				const wchar_t *s = m_plugin->GetString(id);
				paf::common::Utf16ToUtf8(s, &remainStr, 2);
			}
		}
	}
	outItem->quaternaryText = remainStr;
	outItem->size = static_cast<uint64_t>(lic->m_contentSize);
	delete lic;
	return res;
}

int32_t GetContentInfoSourceJob::QuerySubItem(const char *subContentId)
{
	if (subContentId == NULL) {
		return 0;
	}

	HostExportDetailSubItem item;
	FillDefaultLicenseStrings(&item);

	LocalSfoInfo *sfo = static_cast<LocalSfoInfo *>(sce_paf_malloc(sizeof(LocalSfoInfo)));
	if (sfo == NULL) {
		return kErrAllocFail;
	}
	sceClibMemset(sfo, 0, sizeof(LocalSfoInfo));
	int32_t res = gamedataReadLocalSfo(subContentId, 2, sfo);
	if (res >= 0) {
		item.title = sfo->param.title;
		item.isProtected = (sfo->isCorrupted == 1);
	}
	sce_paf_free(sfo);
	if (res < 0) {
		return res;
	}

	res = QueryLicenseInfo(subContentId, &item);
	if (res < 0) {
		return res;
	}

	uint64_t dirSize = 0;
	if (gamedataCalcDirSize(subContentId, &dirSize, isGetContentInfoCanceled, this, 0,
				1024) < 0) {
		dirSize = 0;
	}

	uint64_t clusterSize = 0x8000ULL;
	struct {
		uint64_t maxSize;
		uint64_t freeSize;
		uint32_t clusterSize;
		uint32_t reserved;
	} devInfo;
	if (sceIoDevctl("ux0:", 0x3001, NULL, 0, &devInfo, sizeof(devInfo)) >= 0) {
		clusterSize = devInfo.clusterSize;
	}

	uint64_t alignedLicSize = ((item.size + clusterSize - 1ULL) / clusterSize) * clusterSize;
	item.size = dirSize + alignedLicSize;
	m_subItems.push_back(item);
	return 0;
}

int32_t GetContentInfoSourceJob::SortSubContentIds(const paf::vector<paf::string> *inIds,
						   paf::vector<paf::string> *outIds)
{
	paf::map<paf::datetime::DateTime, paf::string> sortedMap;

	for (uint32_t i = 0; i < inIds->size(); ++i) {
		if (IsCanceled()) {
			return kErrCanceled;
		}

		paf::string path("ux0:addcont/");
		path.append(m_contentId);
		path.append("/");
		path.append((*inIds)[i]);

		SceIoStat st;
		sceClibMemset(&st, 0, sizeof(st));
		paf::datetime::DateTime dt;
		if (sceIoGetstat(path.c_str(), &st) >= 0) {
			sce_paf_memcpy(&dt, &st.st_mtime, sizeof(dt));
		}
		sortedMap[dt] = (*inIds)[i];
	}

	if (sortedMap.begin() != sortedMap.end()) {
		paf::map<paf::datetime::DateTime, paf::string>::iterator it = sortedMap.end();
		--it;
		for (; it != sortedMap.begin(); --it) {
			outIds->push_back(it->second);
		}
		outIds->push_back(it->second);
	}
	return 0;
}

int32_t GetContentInfoSourceJob::QueryUpdateStatus()
{
	if (gamedataIsSpecialUpdateApp(m_contentId) || gamedataIsSpecialSystemApp(m_contentId)) {
		return 0;
	}

	uint64_t freeSize = 0;
	uint32_t devOut[4];
	sceClibMemset(devOut, 0, sizeof(devOut));
	if (sceIoDevctl("ux0:", 0x3001, NULL, 0, devOut, sizeof(devOut)) >= 0) {
		freeSize = devOut[0];
	}

	uint32_t status = 0;
	uint64_t updateSize = 0;
	int32_t res = gamedataGetPromoterUpdateInfo(m_contentId.c_str(), &status, &updateSize);
	if (res < 0) {
		return res;
	}

	if (updateSize > freeSize) {
		m_status.status = status;
		m_status.size = updateSize;
	}
	return 0;
}

int32_t GetContentInfoSourceJob::QueryExtraAppInfo(
	paf::common::SharedPtr<paf::map<uint32_t, LsdbValue> > *appInfo)
{
	if (m_contentType == 0) {
		const char *cid = getLsdbText(appInfo->get(), kLsdbKeyContentId);
		if (cid[0] != '\0') {
			uint32_t flags = 0;
			uint32_t attr = 0;
			uint64_t extraSize = 0;
			int32_t res = gamedataGetPromoterUpdateInfo(cid, &flags, &extraSize);
			attr = static_cast<uint32_t>(extraSize);
			if (res < 0) {
				return res;
			}
			m_header.attrFlags = attr;
			uint64_t licenseTick = 0;
			extern int32_t gamedataGetPromoterExtraInfo(void *appInfoBuf, const char *appTitleId,
								    void *outExtra, const char *subKey);
			extern paf::wstring gameLicenseTimeToText(const uint64_t *tick);
			if (gamedataGetPromoterExtraInfo(NULL, cid, &licenseTick, NULL) == 0 &&
			    licenseTick != 0) {
				paf::wstring expW = gameLicenseTimeToText(&licenseTick);
				paf::common::Utf16ToUtf8(expW, &m_header.expirationLabel, 2);
			}
		}
	}

	int32_t parental = getLsdbInt(appInfo->get(), kLsdbKeyParental);
	if (parental > 0) {
		wchar_t numBuf[16];
		sceClibMemset(numBuf, 0, sizeof(numBuf));
		sce_paf_swprintf(numBuf, 16, L"%d", parental);
		paf::IDParam id("");
		id.SetIDHash(kHashParentalFmt);
		const wchar_t *fmt = m_plugin->GetString(id);
		paf::wstring wStr = shellFormatText(fmt, numBuf, L"", L"", L"", L"",
						    L"", L"", L"", L"", L"");
		paf::string utf8Str;
		paf::common::Utf16ToUtf8(wStr, &utf8Str, 2);
		m_header.parentalLabel = utf8Str;
	}
	return 0;
}

int32_t GetContentInfoSourceJob::FormatVersionString(
	paf::common::SharedPtr<paf::map<uint32_t, LsdbValue> > *appInfo,
	paf::wstring *outVersion)
{
	paf::map<uint32_t, LsdbValue>::iterator it = (*appInfo)->find(kLsdbKeyVersion);
	outVersion->assign(NULL, 0);
	if (it != (*appInfo)->end()) {
		const char *ver = (it->second.type == LSDB_VALUE_TEXT && it->second.text != NULL)
			? it->second.text->c_str()
			: "";
		if (ver[1] == '.') {
			if (sce_paf_strncmp(ver, "0.00", 5) != 0) {
				paf::string s(ver);
				paf::common::Utf8ToUtf16(s, outVersion, 0);
			}
		} else if (ver[2] == '.' && sce_paf_strncmp(ver, "00.00", 6) != 0) {
			const char *trimmed = (ver[0] == '0') ? (ver + 1) : ver;
			paf::string s(trimmed);
			paf::common::Utf8ToUtf16(s, outVersion, 0);
		}
	}
	return 0;
}

int32_t GetContentInfoSourceJob::QueryMainAppInfo()
{
	AppInfoSClientG client;
	int32_t res = client.Initialize();
	if (res < 0) {
		return res;
	}

	paf::common::SharedPtr<paf::map<uint32_t, LsdbValue> > appInfo(
		new paf::map<uint32_t, LsdbValue>());
	res = client.GetAppInfo(&m_contentId, &appInfo);
	if (res < 0) {
		if (m_contentType == 1) {
			paf::string pspPath("ux0:pspemu/PSP/GAME/");
			pspPath.append(m_contentId);
			SceIoStat st;
			if (sceIoGetstat(pspPath.c_str(), &st) == 0) {
				return 101;
			}
		}
		return res;
	}

	if (IsCanceled()) {
		return kErrCanceled;
	}

	m_header.title = getLsdbText(appInfo.get(), kLsdbKeyTitle);
	m_header.appType = getLsdbInt(appInfo.get(), kLsdbKeyAppType);
	m_header.attrFlags = static_cast<uint32_t>(getLsdbInt(appInfo.get(), kLsdbKeyAttr));

	if (IsCanceled()) {
		return kErrCanceled;
	}

	paf::string dateText(getLsdbText(appInfo.get(), kLsdbKeyDate));
	uint64_t parsedTick = 0;
	if (paf::rtc::ParseSQLiteDateTime(&parsedTick, dateText.c_str()) >= 0) {
		gamedataFormatUtcTick(&parsedTick, &dateText);
		m_header.dateStr = dateText;
	}

	if (IsCanceled()) {
		return kErrCanceled;
	}

	paf::wstring wVer;
	FormatVersionString(&appInfo, &wVer);
	paf::string verUtf8;
	paf::common::Utf16ToUtf8(wVer, &verUtf8);
	m_header.versionStr = verUtf8;
	if (m_header.versionStr.empty()) {
		m_header.versionStr = "-";
	}

	if (IsCanceled()) {
		return kErrCanceled;
	}

	uint64_t appSize = 0;
	if (m_isPs1OrPsp) {
		gamedataGetPromoterAppSize(m_contentId.c_str(), &appSize);
	} else {
		gamedataCalcAppSize(m_contentId.c_str(), &appSize, false, true,
				    isGetContentInfoCanceled, this);
	}
	m_header.size = appSize;

	if (IsCanceled()) {
		return kErrCanceled;
	}

	QueryExtraAppInfo(&appInfo);
	return 0;
}

int32_t GetContentInfoSourceJob::Run()
{
	if (m_contentType == -1) {
		return kErrInvalidParam;
	}
	if (IsCanceled()) {
		return kErrCanceled;
	}

	int32_t res = QueryMainAppInfo();
	if (res != 0) {
		return res;
	}
	if (IsCanceled()) {
		return kErrCanceled;
	}

	res = QueryUpdateStatus();
	if (res < 0) {
		return res;
	}
	if (IsCanceled()) {
		return kErrCanceled;
	}

	paf::vector<paf::string> sortedIds;
	res = SortSubContentIds(&m_subContentIds, &sortedIds);
	if (res < 0) {
		return res;
	}

	for (paf::vector<paf::string>::iterator it = sortedIds.begin();
	     it != sortedIds.end(); ++it) {
		if (IsCanceled()) {
			return kErrCanceled;
		}
		res = QuerySubItem(it->c_str());
		if (res < 0) {
			return res;
		}
	}
	return 0;
}
