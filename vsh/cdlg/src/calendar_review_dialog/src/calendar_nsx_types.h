/*
 * Sony CalendarCore Wave 3A-1 NSX catalog, HTTP icon downloader, URL query
 * builder, NP auth/session helpers, and event log sender class definitions
 * reconstructed from vs0:sys/external/libcdlg_calendar_review.suprx.
 */
#ifndef CALENDAR_REVIEW_CALENDAR_NSX_TYPES_H
#define CALENDAR_REVIEW_CALENDAR_NSX_TYPES_H

#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <rtc.h>
#include <std/string>
#include <std/utility>
#include <std/vector>
#include <common/shared_ptr.h>
#include <file/file.h>
#include <bXCe/bxce_internal.h>

#include "calendar_core_types.h"
#include "calendar_db_types.h"

/* ============================================================================
 * NP Session ID & Network Tick / Auth Helpers
 * ============================================================================ */

bool CalGetNpSessionIdHex(paf::string &out);
bool CalGetAdNetworkTick(SceRtcTick *out);

class CalendarNpAuthHelper {
public:
	CalendarNpAuthHelper();
	virtual ~CalendarNpAuthHelper();

	int ExecuteAuth();
	static int RunAuth();

	int32_t m_handle;		/* +0x04 (4B) */
};

/* ============================================================================
 * URL Query Parameter Builder (calendar_url_query_builder.cpp)
 * ============================================================================ */

struct CalUrlQueryParam {
	CalUrlQueryParam(const paf::string &key, const paf::vector<paf::string> &values,
			 const paf::string &group);
	CalUrlQueryParam(const paf::string &key, const paf::string &value);

	void AppendTo(paf::string &out);

	paf::string m_key;			/* +0x00 (12B) */
	paf::string m_group;			/* +0x0C (12B) */
	paf::vector<paf::string> m_values;	/* +0x18 (16B) */
};
PAF_VECTOR_NOINLINE_PUSH_BACK(CalUrlQueryParam, paf::allocator<CalUrlQueryParam>)

int CalBuildUrlQueryString(paf::vector<CalUrlQueryParam> &params, paf::string &out);

/* ============================================================================
 * NSX Log URL Payloads (calendar_nsx_log_url_base/cal_event/log_event.cpp)
 * ============================================================================ */

struct NsxQueryParam {
	NsxQueryParam() : first(), second() {}
	NsxQueryParam(const paf::string &k, const paf::string &v) : first(k), second(v) {}

	paf::string first;			/* +0x00 (12B) */
	paf::string second;			/* +0x0C (12B) */
};
PAF_VECTOR_NOINLINE_PUSH_BACK(NsxQueryParam, paf::allocator<NsxQueryParam>)

class NsxLogUrlBase : public CalendarLogPayload {
public:
	NsxLogUrlBase();
	virtual ~NsxLogUrlBase();

	static paf::string GetBaseUrl();
	NsxQueryParam MakeParam(const paf::string &key, const paf::string &value);
	paf::vector<NsxQueryParam> BuildCommonParams();
	int BuildQueryString(const paf::vector<NsxQueryParam> &params, paf::string &out);
};

class NsxCalendarEventUrl : public NsxLogUrlBase {
public:
	NsxCalendarEventUrl(const paf::string &matId, const paf::string &titleId,
			    const paf::string &uid);
	virtual ~NsxCalendarEventUrl();
};

class NsxLogEventUrl : public NsxLogUrlBase {
public:
	NsxLogEventUrl(const paf::string &matId, bool isAdd);
	virtual ~NsxLogEventUrl();
};

/* ============================================================================
 * HTTP Icon Downloader (calendar_http_icon.cpp, calendar_http_downloader.cpp)
 * ============================================================================ */

class ICalendarIconExtra {
public:
	virtual ~ICalendarIconExtra() {}
};

class CalendarHttpDownloadResult {
public:
	CalendarHttpDownloadResult(uint16_t calendarId, const paf::string &url);
	virtual ~CalendarHttpDownloadResult();

	bool SetBuffer(uint8_t *data, SceSize size);
	uint8_t *GetBuffer(SceSize *outSize);

	uint16_t m_calendarId;		/* +0x04 (2B) */
	paf::string m_url;		/* +0x08 (12B) */
	int32_t m_width;		/* +0x14 (4B) */
	int32_t m_height;		/* +0x18 (4B) */
	ICalendarIconExtra *m_extraObj;	/* +0x1C (4B) */
	uint8_t *m_data;		/* +0x20 (4B) */
	SceSize m_size;			/* +0x24 (4B) */
};

class CalendarHttpDownloader {
public:
	CalendarHttpDownloader() : m_reserved(0) {}
	virtual ~CalendarHttpDownloader();

	static CalendarHttpDownloader *Instance();

	paf::common::SharedPtr<CalendarHttpDownloadResult> DownloadIcon(uint16_t calendarId,
									const paf::string &url);

	int32_t m_reserved;		/* +0x04 (4B) */

private:
	static CalendarHttpDownloader *s_instance;
};

/* ============================================================================
 * Event Log Sender & HTTP Log Sender DAO
 * ============================================================================ */

class ICalendarLogSender {
public:
	virtual ~ICalendarLogSender() {}
	virtual bool SendLog(paf::common::SharedPtr<CalendarLogPayload> payload,
			     paf::common::SharedPtr<CalendarLogDest> dest) = 0;
	virtual bool SavePendingLog(paf::common::SharedPtr<CalendarLogPayload> payload,
				    paf::common::SharedPtr<CalendarLogDest> dest) = 0;
	virtual bool FlushPendingLogs() = 0;
};

class ICalendarLogSenderImpl {
public:
	virtual ~ICalendarLogSenderImpl() {}
	virtual bool SendLog(paf::common::SharedPtr<CalendarLogPayload> payload,
			     paf::common::SharedPtr<CalendarLogDest> dest) = 0;
	virtual bool SavePendingLog(paf::common::SharedPtr<CalendarLogPayload> payload,
				    paf::common::SharedPtr<CalendarLogDest> dest) = 0;
	virtual bool FlushPendingLogs() = 0;
	virtual bool DispatchLog(paf::common::SharedPtr<CalendarLogPayload> payload,
				 paf::common::SharedPtr<CalendarLogDest> dest) = 0;
};

class CalendarLogSenderImpl : public ICalendarLogSenderImpl {
public:
	CalendarLogSenderImpl();
	virtual ~CalendarLogSenderImpl();

	virtual bool SendLog(paf::common::SharedPtr<CalendarLogPayload> payload,
			     paf::common::SharedPtr<CalendarLogDest> dest);
	virtual bool SavePendingLog(paf::common::SharedPtr<CalendarLogPayload> payload,
				    paf::common::SharedPtr<CalendarLogDest> dest);
	virtual bool FlushPendingLogs();
	virtual bool DispatchLog(paf::common::SharedPtr<CalendarLogPayload> payload,
				 paf::common::SharedPtr<CalendarLogDest> dest);

private:
	bool SaveLogToTmp(paf::common::SharedPtr<CalendarLogPayload> payload,
			  paf::common::SharedPtr<CalendarLogDest> dest);
	bool IsExpired(const paf::string &timestamp);
};

class CalendarLogSenderProxy : public ICalendarLogSender {
public:
	CalendarLogSenderProxy();
	virtual ~CalendarLogSenderProxy();

	virtual bool SendLog(paf::common::SharedPtr<CalendarLogPayload> payload,
			     paf::common::SharedPtr<CalendarLogDest> dest);
	virtual bool SavePendingLog(paf::common::SharedPtr<CalendarLogPayload> payload,
				    paf::common::SharedPtr<CalendarLogDest> dest);
	virtual bool FlushPendingLogs();

	ICalendarLogSenderImpl *m_impl;	/* +0x04 (4B) */
};

class CalendarLogSenderLocator {
public:
	CalendarLogSenderLocator() : m_sender(NULL) {}
	virtual ~CalendarLogSenderLocator();

	static CalendarLogSenderLocator *Instance();
	static void DestroyInstance();

	ICalendarLogSender *GetSender();

	ICalendarLogSender *m_sender;	/* +0x04 (4B) */

private:
	static CalendarLogSenderLocator *s_instance;
};

class LogSenderDao : public LogTmpDaoBase {
public:
	LogSenderDao();
	virtual ~LogSenderDao();

	virtual int SaveLog(paf::common::SharedPtr<CalendarLogPayload> payload,
			    paf::common::SharedPtr<CalendarLogDest> dest);

private:
	int BuildLogUrl(paf::common::SharedPtr<CalendarLogPayload> payload,
			paf::common::SharedPtr<CalendarLogDest> dest, paf::string &outUrl);
};

/* ============================================================================
 * NSX Recommended Calendar Catalog & SAX XML Parser
 * ============================================================================ */

class NsxCountryRule {
public:
	NsxCountryRule();
	virtual ~NsxCountryRule();

	void Clear();

	paf::string m_country;		/* +0x04 (12B) */
	int64_t m_upperAgeLimit;	/* +0x10 (8B) */
	int64_t m_lowerAgeLimit;	/* +0x18 (8B) */
};
PAF_VECTOR_NOINLINE_PUSH_BACK(NsxCountryRule, paf::allocator<NsxCountryRule>)

class NsxCatalogEntry {
public:
	NsxCatalogEntry();
	virtual ~NsxCatalogEntry();

	virtual bool GetCurrentNetworkTick(SceRtcTick *outTick);

	void Clear();
	bool MatchesLanguage(const paf::string &lang);
	bool CheckAgeLimit(const NsxCountryRule &rule, uint16_t birthYear,
			   uint16_t birthMonth, uint16_t birthDay);
	bool FindCountryRule(const paf::string &country, NsxCountryRule &outRule);
	int IsEligible(bool *outEligible);

	int64_t m_id;					/* +0x08 (8B) */
	int64_t m_colorIndex;				/* +0x10 (8B) */
	paf::string m_minSupportedVer;			/* +0x18 (12B) */
	paf::string m_bgColor;				/* +0x24 (12B) */
	paf::string m_fromDate;				/* +0x30 (12B) */
	paf::string m_untilDate;			/* +0x3C (12B) */
	paf::string m_lastModified;			/* +0x48 (12B) */
	paf::string m_name;				/* +0x54 (12B) */
	paf::string m_owner;				/* +0x60 (12B) */
	paf::string m_desc;				/* +0x6C (12B) */
	paf::string m_url;				/* +0x78 (12B) */
	paf::string m_icsTarget;			/* +0x84 (12B) */
	paf::string m_iconTarget;			/* +0x90 (12B) */
	paf::vector<paf::string> m_langs;		/* +0x9C (16B) */
	paf::vector<NsxCountryRule> m_countries;	/* +0xAC (16B) */
};
PAF_VECTOR_NOINLINE_PUSH_BACK(NsxCatalogEntry, paf::allocator<NsxCatalogEntry>)
PAF_VECTOR_INLINE_DTOR(NsxCatalogEntry)

class NsxCatalogSaxHandler : public bXCe::Sax::DocumentHandler {
public:
	explicit NsxCatalogSaxHandler(const paf::vector<const char *> &targetPaths);
	virtual ~NsxCatalogSaxHandler() {}

	virtual int startDocument(void *userData);
	virtual int startElement(void *userData, const char *name, int length,
				 const bXCe::AttributeList *attrList);
	virtual int characters(void *userData, const char *ch, int length);
	virtual int endElement(void *userData, const char *name, int length);
	virtual int endDocument(void *userData);
	virtual int skippedText(void *userData, int tokenType, const char *text, int length);
	virtual int entityData(void *userData, int entityType, const char *name, int length);
	virtual void fatalError(void *userData, int errCode);
	virtual int charactersWithOffset(void *userData, const char *ch, int length, int offset);

	void ParseAnnoAttr(const paf::string &anno, NsxCatalogEntry &entry);
	bool CommitElementText();

	int32_t m_state;				/* +0x04 (4B) */
	paf::vector<const char *> m_targetPaths;	/* +0x08 (16B) */
	paf::string m_curPath;				/* +0x18 (12B) */
	NsxCatalogEntry m_curEntry;			/* +0x28 (192B, 8-byte aligned) */
	paf::vector<NsxCatalogEntry> m_entries;		/* +0xE8 (16B) */
	NsxCountryRule *m_curCountry;			/* +0xF8 (4B) */
	paf::string m_curText;				/* +0xFC (12B) */
};

class NsxCatalogXmlParser {
public:
	NsxCatalogXmlParser();
	virtual ~NsxCatalogXmlParser();

	int Parse(paf::File *file, paf::vector<NsxCatalogEntry> &outEntries);

	bXCe::Sax::Parser *m_parser;			/* +0x04 (4B) */
};

/* Layout verification checks against Sony's 3.650.011-CEX binary */
typedef char CalNpAuthHelperSizeCheck[sizeof(CalendarNpAuthHelper) == 8 ? 1 : -1];
typedef char CalUrlQueryParamSizeCheck[sizeof(CalUrlQueryParam) == 40 ? 1 : -1];
typedef char NsxLogUrlBaseSizeCheck[sizeof(NsxLogUrlBase) == 16 ? 1 : -1];
typedef char CalHttpDownloadResSizeCheck[sizeof(CalendarHttpDownloadResult) == 40 ? 1 : -1];
typedef char CalHttpDownloaderSizeCheck[sizeof(CalendarHttpDownloader) == 8 ? 1 : -1];
typedef char CalLogSenderProxySizeCheck[sizeof(CalendarLogSenderProxy) == 8 ? 1 : -1];
typedef char CalLogSenderLocatorSizeCheck[sizeof(CalendarLogSenderLocator) == 8 ? 1 : -1];
typedef char NsxCountryRuleSizeCheck[sizeof(NsxCountryRule) == 32 ? 1 : -1];
typedef char NsxCatalogEntrySizeCheck[sizeof(NsxCatalogEntry) == 192 ? 1 : -1];
typedef char NsxCatalogSaxHandlerSizeCheck[sizeof(NsxCatalogSaxHandler) == 264 ? 1 : -1];
typedef char NsxCatalogXmlParserSizeCheck[sizeof(NsxCatalogXmlParser) == 8 ? 1 : -1];

#endif /* CALENDAR_REVIEW_CALENDAR_NSX_TYPES_H */
