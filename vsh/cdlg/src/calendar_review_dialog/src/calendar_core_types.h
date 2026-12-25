/*
 * Sony CalendarCore data model types and interfaces reconstructed from
 * vs0:sys/external/libcdlg_calendar_review.suprx (0x8101e690..0x81022458,
 * 0x81030c98..0x81031600).
 */
#ifndef CALENDAR_REVIEW_CALENDAR_CORE_TYPES_H
#define CALENDAR_REVIEW_CALENDAR_CORE_TYPES_H

#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <std/stdlib.h>
#include <std/string>
#include <std/vector>
#include <std/list>
#include <datetime/datetime.h>
#include <rtc/rtc.h>
#include <rtc.h>
#include <math/using_vectormath/v4.h>
#include <allocator/heap_allocator.h>
#include <file/localfile.h>
#include <libical/ical.h>

extern "C" {
void *GetGlobalHeapAllocator(void);
}

/*
 * Heap-backed allocator used by CalendarScheduleList and CalendarIcsParser
 * (4 bytes: holds paf::memory::HeapAllocator *).
 */
template <typename T>
class CalHeapAllocator {
public:
	typedef T value_type;
	typedef T *pointer;
	typedef const T *const_pointer;
	typedef T &reference;
	typedef const T &const_reference;
	typedef size_t size_type;
	typedef ptrdiff_t difference_type;

	CalHeapAllocator()
		: m_heap(static_cast<paf::memory::HeapAllocator *>(GetGlobalHeapAllocator()))
	{
	}

	explicit CalHeapAllocator(paf::memory::HeapAllocator *heap)
		: m_heap(heap != NULL ? heap
			      : static_cast<paf::memory::HeapAllocator *>(GetGlobalHeapAllocator()))
	{
	}

	CalHeapAllocator(const CalHeapAllocator &other)
		: m_heap(other.m_heap)
	{
	}

	~CalHeapAllocator()
	{
	}

	template <typename U>
	CalHeapAllocator(const CalHeapAllocator<U> &other)
		: m_heap(other.m_heap)
	{
	}

	pointer allocate(size_type n)
	{
		return (pointer)m_heap->sce_paf_malloc(n * sizeof(T));
	}

	void deallocate(pointer p, size_type)
	{
		m_heap->sce_paf_free(p);
	}

	void construct(pointer p, const T &val)
	{
		::new ((void *)p) T(val);
	}

	void destroy(pointer p)
	{
		p->~T();
	}

	__attribute__((always_inline)) void report_failure() const
	{
	}

	paf::memory::HeapAllocator *m_heap;
};

/*
 * RTC timezone / DST rule structures matching libSceRtcUtil (0x810e31b8..0x810e3778).
 */
struct CalRtcDstTransitionSpec {
	SceUInt16 year;		/* 0 = recurring every year */
	SceUInt16 month;
	SceUInt16 day;		/* 0 = nth/last weekday */
	SceUInt16 hour;
	SceUInt16 minute;
	SceUInt16 weekIndex;	/* 0 = last occurrence in month, 1..5 = nth */
	SceUInt16 dayOfWeek;	/* 0 = Sunday .. 6 = Saturday */
};

struct CalRtcTimeZoneEntry {
	SceInt16 utcOffsetMinutes;
	SceUInt16 hasDst;
	CalRtcDstTransitionSpec dstStart;
	CalRtcDstTransitionSpec dstEnd;
};

int CalRtcIsSummerTime(int regTimeZone, const SceDateTime *localTime);
int CalRtcGetTimeZoneEntry(int regTimeZone, CalRtcTimeZoneEntry *outEntry);

/*
 * Heap-backed C string used by CalendarSchedule fields (8 bytes).
 * Empty strings point to a shared static empty buffer so default-constructed
 * schedules perform zero heap allocations.
 */
class CalHeapString {
public:
	explicit CalHeapString(paf::memory::HeapAllocator *heap = NULL);
	CalHeapString(const CalHeapString &other);
	~CalHeapString();

	CalHeapString &operator=(const CalHeapString &other);
	__attribute__((noinline)) void Set(const char *str);
	void Clear();
	const char *Get() const;
	bool IsEmpty() const;

private:
	char *m_str;
	paf::memory::HeapAllocator *m_heap;
};

/*
 * Calendar date/time representation with timezone index and offsets (24 bytes).
 * tzIndex: 0..121 = system timezone index, 122 = local, 123 = UTC, 124 = floating.
 */
class CalendarDateTime {
public:
	CalendarDateTime();
#ifdef PAF_VECTOR_EXACT_ITERATOR
	~CalendarDateTime() {}
#endif

	void GetDateTime(paf::rtc::DateTime &outDt) const;
	int16_t GetTzIndex() const { return m_tzIndex; }

	paf::string m_str;		/* +0x00 (12B) */
	int16_t m_tzIndex;		/* +0x0C (2B) */
	int32_t m_summerOffset;		/* +0x10 (4B) */
	int32_t m_tzOffset;		/* +0x14 (4B) */
};

/* Calendar VALARM action constants */
enum CalendarAlarmAction {
	kCalAlarmActionAudio     = 10001,
	kCalAlarmActionDisplay   = 10002,
	kCalAlarmActionEmail     = 10003,
	kCalAlarmActionProcedure = 10004
};

/*
 * CalendarAlarm (108 bytes): represents a VALARM entry attached to a schedule.
 */
class CalendarAlarm {
public:
	CalendarAlarm();
	virtual ~CalendarAlarm();

	paf::string GetActionString() const;
	bool GetTriggerString(paf::string &outStr) const;
	static bool ApplyDuration(paf::rtc::DateTime &inOutDt,
				  const struct icaldurationtype &dur, bool convertToLocal);

	bool CalcTriggerDateTime(paf::rtc::DateTime &inOutDt, bool convertToLocal) const;

	paf::string m_summary;		/* +0x04 (12B) */
	paf::string m_description;	/* +0x10 (12B) */
	paf::string m_attendee;		/* +0x1C (12B) */
	int32_t m_action;		/* +0x28 (4B) */
	struct icaltriggertype m_trigger;	/* +0x2C (64B: time 40B + duration 24B) */
};
PAF_VECTOR_INLINE_DTOR(CalendarAlarm)
PAF_VECTOR_NOINLINE_RESERVE_TYPE(CalendarAlarm, paf::allocator<CalendarAlarm>)
PAF_VECTOR_NOINLINE_RESERVE_TYPE(SceUID, paf::allocator<SceUID>)
PAF_VECTOR_NOINLINE_COPY(uint64_t)
PAF_VECTOR_NOINLINE_COPY(const char *)
PAF_VECTOR_NOINLINE_RESERVE_TYPE(paf::string, paf::allocator<paf::string>)
PAF_VECTOR_NOINLINE_PUSH_BACK(paf::string, paf::allocator<paf::string>)

/* Sony libical mutex lock guard defined in vsh/app/common/src/libical/libical_sce.cpp */
class SceIcalMutexLock {
public:
	SceIcalMutexLock();
	virtual ~SceIcalMutexLock();
};

/* CalendarAlarmList (20 bytes): vptr + paf::vector<CalendarAlarm> */
class CalendarAlarmList {
public:
	CalendarAlarmList();
	virtual ~CalendarAlarmList();

#ifdef CALENDAR_BG_BUILD
	int GetCount() const { return (int)m_list.size(); }
#else
	int GetCount() const;
#endif
	bool GetAt(int index, CalendarAlarm &outAlarm) const;
	int Add(const CalendarAlarm &alarm);
	void Clear();
	int FindByTrigger(const paf::string &triggerStr) const;
	paf::vector<CalendarAlarm>::iterator Begin() { return m_list.begin(); }
	paf::vector<CalendarAlarm>::iterator End() { return m_list.end(); }

	paf::vector<CalendarAlarm> m_list;
};

/* CalendarStringList (20 bytes): vptr + paf::vector<paf::string> */
class CalendarStringList {
public:
	CalendarStringList();
	virtual ~CalendarStringList();

	int GetCount() const;
	int Add(const paf::string &str);
	void Clear();

	paf::vector<paf::string> m_list;
};

/* CalendarFriend (20 bytes): attendee friend entry */
class CalendarFriend {
public:
	CalendarFriend();
	virtual ~CalendarFriend();

	int16_t m_friendId;		/* +0x04 (2B) */
	paf::string m_onlineId;		/* +0x08 (12B) */
};
PAF_VECTOR_NOINLINE_PUSH_BACK(CalendarFriend, paf::allocator<CalendarFriend>)

/* CalendarEventImage (24 bytes): X-SCE-EVENT-IMAGE-URL entry */
struct CalendarEventImage {
	int64_t imageId;		/* +0x00 (8B) */
	paf::string url;		/* +0x08 (12B) */
	int32_t index;			/* +0x14 (4B) */
};
PAF_VECTOR_NOINLINE_PUSH_BACK(CalendarEventImage, paf::allocator<CalendarEventImage>)
#ifndef CALENDAR_BG_BUILD
PAF_VECTOR_NOINLINE_ASSIGN(CalendarEventImage)
#endif

/*
 * CalendarSchedule (272 bytes = 0x110): core VEVENT data model.
 */
class CalendarSchedule {
public:
	explicit CalendarSchedule(paf::memory::HeapAllocator *heap = NULL);
#ifndef PAF_VECTOR_EXACT_ITERATOR
	__attribute__((always_inline)) ~CalendarSchedule() {}
#endif

	void GetStartDateTime(paf::rtc::DateTime &outDt) const;
	void GetEndDateTime(paf::rtc::DateTime &outDt) const;
	void SetStartDateTime(const paf::string &str, int16_t tzIndex, int32_t tzOffset,
			      int32_t summerOffset);
	void SetEndDateTime(const paf::string &str, int16_t tzIndex, int32_t tzOffset,
			    int32_t summerOffset);
	CalendarDateTime *GetRecurrenceId();
	void SetRecurrenceId(const paf::string &str, int16_t tzIndex, int32_t tzOffset,
			     int32_t summerOffset);
	int32_t GetStartTzOffset() const;
	bool GetAlarm(int index, CalendarAlarm &outAlarm) const;
	int GetAlarmCount() const;
	int GetFriendCount() const;
	bool GetFriend(int index, CalendarFriend &outFriend) const;
	void SetStartTzOffset(const int32_t &offset);
	void SetEndTzOffset(const int32_t &offset);
	void UpdateHourSpan();
	void UpdateDaySpan();
	void NormalizeTimeZone(int16_t targetTz);
	bool IsSupportedRecurrence() const;
	bool IsWithinTenDays() const;
	int UpdateDtStamp();
	bool HasRecurrence() const;
	bool HasRecurrenceId() const;
	bool IsMultiDay() const;
	int GetRecurrenceFreq() const;

	uint16_t GetCalendarId() const { return m_calendarId; }
	paf::string GetUid() const { return paf::string(m_uid.Get()); }
	void SetUid(const paf::string &uid) { m_uid.Set(uid.c_str()); }
	uint16_t GetSequence() const { return m_sequence; }
	void SetSequence(uint16_t seq) { m_sequence = seq; }
	paf::string GetEtag() const { return paf::string(m_etag.Get()); }
	void SetEtag(const paf::string &etag) { m_etag.Set(etag.c_str()); }
	int16_t GetStartTzIndex() const { return m_dtStart.GetTzIndex(); }
	const CalendarAlarmList &GetAlarms() const { return m_alarms; }

	static bool IsSupportedRRuleType(const struct icalrecurrencetype &rrule);

	CalendarDateTime m_dtStart;			/* +0x00 (24B) */
	CalendarDateTime m_dtEnd;			/* +0x18 (24B) */
	CalHeapString m_summary;			/* +0x30 (8B) */
	CalHeapString m_uid;				/* +0x38 (8B) */
	CalHeapString m_description;			/* +0x40 (8B) */
	uint16_t m_calendarId;				/* +0x48 (2B) */
	CalHeapString m_location;			/* +0x4C (8B) */
	int32_t m_eventId;				/* +0x54 (4B) */
	CalHeapString m_resourceName;			/* +0x58 (8B) */
	uint16_t m_sequence;				/* +0x60 (2B) */
	CalHeapString m_etag;				/* +0x64 (8B) */
	CalHeapString m_url;				/* +0x6C (8B) */
	CalendarAlarmList m_alarms;			/* +0x74 (20B) */
	CalHeapString m_titleId;			/* +0x88 (8B) */
	CalHeapString m_productId;			/* +0x90 (8B) */
	CalHeapString m_categoryId;			/* +0x98 (8B) */
	CalHeapString m_contentId;			/* +0xA0 (8B) */
	bool m_favorite;				/* +0xA8 (1B) */
	bool m_allDay;					/* +0xA9 (1B) */
	paf::string m_dtStamp;				/* +0xAC (12B) */
	uint16_t m_daySpan;				/* +0xB8 (2B) */
	uint16_t m_hourSpan;				/* +0xBA (2B) */
	CalHeapString m_rrule;				/* +0xBC (8B) */
	CalendarDateTime m_recurrenceId;		/* +0xC4 (24B) */
	paf::vector<CalendarFriend> m_friends;		/* +0xDC (16B) */
	paf::vector<CalendarEventImage> m_images;	/* +0xEC (16B) */
	CalendarStringList m_exdates;			/* +0xFC (20B) */
};

class NsxCatalogEntry;
struct CalDavCollectionInfo;
class CalendarCollectionInitParam;

/*
 * CalendarCollection (216 bytes = 0xD8): represents a calendar in tbl_calendar_collection.
 */
class CalendarCollection {
public:
#ifdef CALENDAR_BG_BUILD
	CalendarCollection()
		: m_calendarId(0)
		, m_displayName("")
		, m_visible(true)
		, m_readOnly(true)
		, m_color(0.0f, 0.0f, 0.0f, 0.0f)
		, m_colorId(0)
		, m_ctag("")
		, m_href("")
		, m_etag("")
		, m_syncVersion(0)
		, m_accountName("")
		, m_createdDate("")
		, m_modifiedDate("")
		, m_description("")
		, m_accountId(0)
		, m_isDefault(true)
		, m_lastSyncTime("")
		, m_lastModifiedTime()
		, m_providerType(0)
		, m_syncToken("")
		, m_colorHex("")
	{
	}
#else
	CalendarCollection();
#endif
	CalendarCollection(const NsxCatalogEntry &entry, int64_t providerType);
	explicit CalendarCollection(const CalDavCollectionInfo &info);
	explicit CalendarCollection(const CalendarCollectionInitParam &param);
	virtual ~CalendarCollection() {}

	uint16_t GetCalendarId() const { return m_calendarId; }
	void SetCalendarId(uint16_t id) { m_calendarId = id; }
	const paf::string &GetDisplayName() const { return m_displayName; }
	void SetDisplayName(const paf::string &name) { m_displayName = name; }
	bool IsVisible() const { return m_visible; }
	void SetVisible(bool visible) { m_visible = visible; }
	bool IsReadOnly() const { return m_readOnly; }
	void SetReadOnly(bool readOnly) { m_readOnly = readOnly; }
	const paf::math::v4 &GetColor() const { return m_color; }
	void SetColor(const paf::math::v4 &color) { m_color = color; }
	int64_t GetColorId() const { return m_colorId; }
	void SetColorId(int64_t colorId) { m_colorId = colorId; }
	const paf::string &GetCtag() const { return m_ctag; }
	void SetCtag(const paf::string &ctag) { m_ctag = ctag; }
	const paf::string &GetHref() const { return m_href; }
	void SetHref(const paf::string &href) { m_href = href; }
	const paf::string &GetEtag() const { return m_etag; }
	void SetEtag(const paf::string &etag) { m_etag = etag; }
	int64_t GetSyncVersion() const { return m_syncVersion; }
	void SetSyncVersion(int64_t version) { m_syncVersion = version; }
	const paf::string &GetAccountName() const { return m_accountName; }
	void SetAccountName(const paf::string &name) { m_accountName = name; }
	const paf::string &GetCreatedDate() const { return m_createdDate; }
	void SetCreatedDate(const paf::string &date) { m_createdDate = date; }
	const paf::string &GetModifiedDate() const { return m_modifiedDate; }
	void SetModifiedDate(const paf::string &date) { m_modifiedDate = date; }
	const paf::string &GetDescription() const { return m_description; }
	void SetDescription(const paf::string &desc) { m_description = desc; }
	int64_t GetAccountId() const { return m_accountId; }
	void SetAccountId(int64_t id) { m_accountId = id; }
	bool IsDefault() const { return m_isDefault; }
	void SetIsDefault(bool isDef) { m_isDefault = isDef; }
	const paf::string &GetLastSyncTime() const { return m_lastSyncTime; }
	void SetLastSyncTime(const paf::string &time) { m_lastSyncTime = time; }
	const paf::string &GetLastModifiedTime() const { return m_lastModifiedTime; }
	void SetLastModifiedTime(const paf::string &time) { m_lastModifiedTime = time; }
	int64_t GetProviderType() const { return m_providerType; }
	void SetProviderType(int64_t providerType) { m_providerType = providerType; }
	const paf::string &GetSyncToken() const { return m_syncToken; }
	void SetSyncToken(const paf::string &token) { m_syncToken = token; }
	paf::string GetColorHex() const { return m_colorHex; }
	void SetColorFromHex(const paf::string &hexStr, paf::math::v4 &outColor)
	{
		if (hexStr.size() >= 8) {
			float r = (float)sce_paf_strtol(hexStr.substr(0, 2).c_str(), NULL, 16) / 255.0f;
			float g = (float)sce_paf_strtol(hexStr.substr(2, 2).c_str(), NULL, 16) / 255.0f;
			float b = (float)sce_paf_strtol(hexStr.substr(4, 2).c_str(), NULL, 16) / 255.0f;
			float a = (float)sce_paf_strtol(hexStr.substr(6, 2).c_str(), NULL, 16) / 255.0f;
			outColor.set_x(r);
			outColor.set_y(g);
			outColor.set_z(b);
			outColor.set_w(a);
		}
	}
	void SetColorHex(const paf::string &hexStr)
	{
		SetColorFromHex(hexStr, m_color);
	}

	int UpdateLastSyncTime();
	int UpdateLastModifiedTime();

	uint16_t m_calendarId;		/* +0x04 (2B) */
	paf::string m_displayName;	/* +0x08 (12B) */
	bool m_visible;			/* +0x14 (1B) */
	bool m_readOnly;		/* +0x15 (1B) */
	paf::math::v4 m_color;		/* +0x18 (16B) */
	int64_t m_colorId;		/* +0x28 (8B) */
	paf::string m_ctag;		/* +0x30 (12B) */
	paf::string m_href;		/* +0x3C (12B) */
	paf::string m_etag;		/* +0x48 (12B) */
	int64_t m_syncVersion;		/* +0x58 (8B) */
	paf::string m_accountName;	/* +0x60 (12B) */
	paf::string m_createdDate;	/* +0x6C (12B) */
	paf::string m_modifiedDate;	/* +0x78 (12B) */
	paf::string m_description;	/* +0x84 (12B) */
	int64_t m_accountId;		/* +0x90 (8B) */
	bool m_isDefault;		/* +0x98 (1B) */
	paf::string m_lastSyncTime;	/* +0x9C (12B) */
	paf::string m_lastModifiedTime;	/* +0xA8 (12B) */
	int64_t m_providerType;		/* +0xB8 (8B) */
	paf::string m_syncToken;	/* +0xC0 (12B) */
	paf::string m_colorHex;		/* +0xCC (12B) */
};

/* CalendarList (20 bytes): vptr + paf::vector<CalendarCollection *> */
class CalendarList {
public:
	CalendarList();
	virtual ~CalendarList();

	int GetCount() const;
	CalendarCollection *GetAt(int index) const;
	void Add(CalendarCollection *col);
	void Clear();

	paf::vector<CalendarCollection *> m_list;
};
PAF_VECTOR_NOINLINE_PUSH_BACK(CalendarCollection, paf::allocator<CalendarCollection>)

/*
 * CalendarColumnDef (40 bytes): database projection column descriptor used by
 * CalendarFilter / CalendarCollectionFilter (0x8113c918, 19 entries).
 */
struct CalendarColumnDef {
	int32_t colId;			/* +0x00 */
	int32_t tableId;		/* +0x04 */
	paf::string colName;		/* +0x08 (12B) */
	int64_t aliasCode;		/* +0x18 (8B, 'A'..'S', 8-byte aligned) */
	bool selected;			/* +0x20 */
};

/* CalendarFilterImpl: abstract column filter predicate (vtable 0x8112A918) */
class CalendarFilterImpl {
public:
	virtual ~CalendarFilterImpl() {}
	virtual int AddCondition(const int32_t *condition) = 0;
	virtual int GetColumnCount() const = 0;
	virtual int CopySelectedColumns(CalendarColumnDef *outCols) const = 0;
};

enum CalendarColumnId {
	CAL_COL_ID_NONE = -1
};
PAF_VECTOR_NOINLINE_RESERVE_TYPE(CalendarColumnId, paf::allocator<CalendarColumnId>)
PAF_VECTOR_INLINE_DTOR(CalendarColumnId)

/* CalendarFilterBase: vector-backed filter implementation (vtable 0x8112A934, 20 bytes) */
class CalendarFilterBase : public CalendarFilterImpl {
public:
	CalendarFilterBase();
	virtual __attribute__((noinline)) ~CalendarFilterBase();

	virtual int AddCondition(const int32_t *condition);
	virtual int GetColumnCount() const;
	virtual int CopySelectedColumns(CalendarColumnDef *outCols) const;
	virtual unsigned int GetAllColumnCount() const = 0;
	virtual const CalendarColumnDef *GetAllColumns() const = 0;
	virtual void SelectAll();

	paf::vector<CalendarColumnId> m_selectedIds;
};

/* Concrete filter for tbl_calendar_collection (vtable 0x8112A89C, 20 bytes) */
class CalendarCollectionFilter : public CalendarFilterBase {
public:
	CalendarCollectionFilter() {}
	virtual ~CalendarCollectionFilter() {}

	virtual unsigned int GetAllColumnCount() const;
	virtual const CalendarColumnDef *GetAllColumns() const;
};

/* 19 projection columns of tbl_calendar_collection (defined in calendar_collection.cpp) */
extern const CalendarColumnDef kCalendarCollectionColumns[19];

/* CalendarCore forward declarations (Wave 2b: 0x81030c98..0x81033ff0) */
class CalendarCore;
class ICalendarCoreImpl;
class CalendarCoreProxy;
class CalendarCoreImpl;
struct CalendarStorageInitParam;
struct CalendarCoreInitParam;
struct CollectionSyncResult;
class ICalendarAccountInit;
class EventDispatcher;
class CalendarAccount;
class CalendarAccountList;
class CalendarCollectionInitParam;
class CalendarSyncParam;

/*
 * VTIMEZONE STANDARD/DAYLIGHT rule entry (20 bytes) and timezone block (28 bytes)
 * reconstructed from 0x8102310c..0x81023230 and 0x8102e0f4..0x8102e282.
 */
struct IcsTimezoneRule {
	int32_t type;			/* +0x00: 0 = STANDARD, 1 = DAYLIGHT */
	int32_t tzOffsetTo;		/* +0x04: UTC offset in seconds */
	paf::string rrule;		/* +0x08 (12B) */
};
PAF_VECTOR_NOINLINE_PUSH_BACK(IcsTimezoneRule, paf::allocator<IcsTimezoneRule>)

struct IcsTimezone {
	IcsTimezone() : tzid(), rules() {}
	__attribute__((noinline)) IcsTimezone(const IcsTimezone &other)
		: tzid(other.tzid), rules(other.rules)
	{
	}
	bool FindRuleByType(int32_t type, IcsTimezoneRule &outRule) const;
	bool GetRuleAt(unsigned int index, IcsTimezoneRule &outRule) const;

	paf::string tzid;			/* +0x00 (12B) */
	paf::vector<IcsTimezoneRule> rules;	/* +0x0C (16B) */
};
PAF_VECTOR_NOINLINE_PUSH_BACK(IcsTimezone, paf::allocator<IcsTimezone>)

/*
 * Parsed VEVENT structure produced by CalendarIcsParser (304 bytes = 0x130,
 * verified against 0x81023230..0x81023334, 0x81028666, 0x8102ce5c, 0x8102e282).
 */
struct IcsParsedEvent {
#ifdef CALENDAR_BG_BUILD
	IcsParsedEvent()
		: summary("")
		, uid("")
		, description("")
		, dtStart("")
		, dtEnd("")
		, location("")
		, sequence("")
		, lastModified("")
		, url("")
		, titleId("")
		, productId("")
		, categoryId("")
		, contentId("")
		, rrule("")
		, recurrenceId("")
		, resourceName("")
		, etag("")
	{
		timezone.tzid = "";
		alarms.Clear();
		friends.clear();
		images.clear();
		exdates.Clear();
	}
	~IcsParsedEvent() {}
#else
	IcsParsedEvent();
	~IcsParsedEvent();
#endif

	bool HasDtStart() const;
	bool OverlapsTickRange(const paf::rtc::Tick &rangeStart,
			       const paf::rtc::Tick &rangeEnd) const;

	const paf::string &GetUid() const { return uid; }
	const paf::string &GetRRule() const { return rrule; }
	const paf::string &GetRecurrenceId() const { return recurrenceId; }

	paf::string summary;				/* +0x00 (12B) */
	paf::string uid;				/* +0x0C (12B) */
	paf::string description;			/* +0x18 (12B) */
	paf::string dtStart;				/* +0x24 (12B) */
	paf::string dtEnd;				/* +0x30 (12B) */
	paf::string location;				/* +0x3C (12B) */
	paf::string sequence;				/* +0x48 (12B) */
	paf::string lastModified;			/* +0x54 (12B) */
	paf::string url;				/* +0x60 (12B) */
	CalendarAlarmList alarms;			/* +0x6C (20B) */
	paf::vector<CalendarFriend> friends;		/* +0x80 (16B) */
	paf::vector<CalendarEventImage> images;		/* +0x90 (16B) */
	paf::string titleId;				/* +0xA0 (12B) */
	paf::string productId;				/* +0xAC (12B) */
	paf::string categoryId;				/* +0xB8 (12B) */
	paf::string contentId;				/* +0xC4 (12B) */
	paf::string rrule;				/* +0xD0 (12B) */
	paf::string recurrenceId;			/* +0xDC (12B) */
	CalendarStringList exdates;			/* +0xE8 (20B) */
	paf::string resourceName;			/* +0xFC (12B) */
	paf::string etag;				/* +0x108 (12B) */
	IcsTimezone timezone;				/* +0x114 (28B) */
};

template <>
inline __attribute__((noinline)) void
CalHeapAllocator<IcsParsedEvent>::construct(IcsParsedEvent *p, const IcsParsedEvent &val)
{
	::new ((void *)p) IcsParsedEvent(val);
}

/* Parameter key=value pair used by iCalendar property serializer/patcher (24 bytes) */
struct IcsParamPair {
	paf::string key;				/* +0x00 (12B) */
	paf::string value;				/* +0x0C (12B) */
};

class IcsParseCallbackBase {
public:
	virtual ~IcsParseCallbackBase() {}
	virtual int OnParsed(int status,
			     const paf::vector<IcsParsedEvent, CalHeapAllocator<IcsParsedEvent> > *events) = 0;
};

template <typename Obj, typename Context>
class IcsParseCallbackAdapter : public IcsParseCallbackBase {
public:
	typedef int (Obj::*CallbackFn)(
		int status,
		const paf::vector<IcsParsedEvent, CalHeapAllocator<IcsParsedEvent> > *events,
		Context *context);

	IcsParseCallbackAdapter(Obj *obj, CallbackFn fn, const Context &ctx)
		: m_obj(obj)
		, m_fn(fn)
		, m_context(ctx)
	{
	}
	virtual ~IcsParseCallbackAdapter() {}

	virtual int OnParsed(int status,
			     const paf::vector<IcsParsedEvent, CalHeapAllocator<IcsParsedEvent> > *events)
	{
		if (m_obj != NULL && m_fn != NULL)
			return (m_obj->*m_fn)(status, events, &m_context);
		return 0;
	}

	Obj *m_obj;
	CallbackFn m_fn;
	Context m_context;
};

/*
 * Streaming VCALENDAR / VTIMEZONE / VEVENT parser (76 bytes, vtable 0x8112A988).
 */
class CalendarIcsParser {
public:
	explicit CalendarIcsParser(paf::memory::HeapAllocator *heap = NULL);
	virtual ~CalendarIcsParser();

	int ParseString(const char *icsText,
			paf::vector<IcsParsedEvent, CalHeapAllocator<IcsParsedEvent> > &outEvents);
	paf::vector<paf::string, CalHeapAllocator<paf::string> > ExtractVEventBlocks(const char *icsText);
	int ExtractVTimezones(const char *icsText, paf::vector<IcsTimezone> &outTimezones);
	int ParseFile(paf::File *file, IcsParseCallbackBase *callback);

	template <typename Obj, typename Context>
	int ParseFile(paf::File *file, Obj *obj,
		      typename IcsParseCallbackAdapter<Obj, Context>::CallbackFn fn,
		      const Context &ctx)
	{
		IcsParseCallbackBase *cb =
			new IcsParseCallbackAdapter<Obj, Context>(obj, fn, ctx);
		int ret = ParseFile(file, cb);
		delete cb;
		return ret;
	}

private:
	static bool PushUniqueState(paf::list<int32_t> &stack, int32_t state);
	int AttachMatchingTimezone(IcsParsedEvent &event,
				   const paf::vector<IcsTimezone> &timezones);
	paf::string FormatIcalTime(const struct icaltimetype &t);
	void ParseIcalComponent(void *comp, IcsParsedEvent &outEvent);
	int ParseVTimezoneBlock(const paf::string &vtzText, IcsTimezone &outTz);
	int ParseAccumulatedBlocks(paf::vector<IcsParsedEvent, CalHeapAllocator<IcsParsedEvent> > &outEvents);
	void AppendClampedEventLine(paf::string &dest, const paf::string &line);
	unsigned int ReadNextLine(const paf::string &buf, unsigned int pos,
				  paf::string &outLine, int *outErr, bool isEof);
	unsigned int FeedBuffer(const paf::string &buf, bool isEof);

	paf::vector<paf::string, CalHeapAllocator<paf::string> > m_veventBlocks;	/* +0x04 (16B) */
	paf::vector<paf::string, CalHeapAllocator<paf::string> > m_vtzBlocks;		/* +0x14 (16B) */
	paf::string m_curVtzBuf;							/* +0x24 (12B) */
	paf::string m_curVeventBuf;							/* +0x30 (12B) */
	int32_t m_curVeventOffset;							/* +0x3C (4B) */
	paf::list<int32_t> m_stateStack;						/* +0x40 (12B) */
};

/* iCalendar serialization, patching, and schedule conversion (0x8102310c..0x8102b014) */
paf::string CalFormatDefaultEndDate(const IcsParsedEvent &event, const paf::string &startStr);
bool CalFormatIcalLine(const paf::string &name, const paf::string &value, paf::string &outLine);
paf::string CalFormatTzComponent(const paf::string &compName, const paf::string &dtStart,
				 const paf::string &offsetFrom, const paf::string &offsetTo,
				 const paf::string &rrule);
paf::string CalBuildDstRRule(const CalRtcDstTransitionSpec &spec);
paf::string CalGetTzDstRRule(int16_t tzIndex, int isDaylight);
paf::string CalFormatUtcOffset(uint16_t hours, uint16_t minutes, bool isNegative);
int CalSerializeVTimezone(const CalendarSchedule &sched, paf::string &outVtz);
void CalSerializeSceExtensions(const CalendarSchedule &sched, paf::string &outStr);
paf::string CalEscapeNewlines(const paf::string &src);
void CalSerializeAlarms(const CalendarSchedule &sched, paf::string &outStr);
paf::string CalConcatThree(const paf::string &a, const paf::string &b, const paf::string &c);
void CalSerializeFriends(const CalendarSchedule &sched, paf::string &outStr);
paf::string CalFormatScheduleDateTime(const paf::string &compactStr, bool appendZ);
void CalSerializeVEvent(const CalendarSchedule &sched, paf::string &outStr);
void CalSerializeVCalendar(CalendarSchedule &sched, paf::string &outStr, bool wrapCalendar);
int CalConvertIcsEventToSchedule(const IcsParsedEvent &event, CalendarSchedule &outSchedule,
				 const uint16_t *calendarId, int16_t targetTz);
void CalPatchIcsWithSchedules(
	const paf::string &origIcs,
	const paf::vector<CalendarSchedule, CalHeapAllocator<CalendarSchedule> > &schedules,
	paf::string &outIcs);
paf::string CalMakeIcsFilename(const paf::string &uid);
paf::string CalMakeScheduleIcsFilename(const CalendarSchedule &sched);
paf::string CalMakeEventIcsFilename(const IcsParsedEvent &event);
unsigned int CalRRuleGetWeekIndex(const struct icalrecurrencetype &rrule, int16_t *outWeek);
int CalRRuleGetDayOfWeek(const struct icalrecurrencetype &rrule, int16_t *outDow);

/* CalendarFilter (12 bytes) */
class CalendarFilter {
public:
	explicit CalendarFilter(bool initDefault);
	~CalendarFilter();

	int AddCondition(const int32_t *condition);
	int GetColumnCount() const;
	int CopySelectedColumns(CalendarColumnDef *outCols) const;
	int32_t GetFlags() const { return m_flags; }
	void SetFlags(int32_t flags) { m_flags = flags; }
	void SetMode(int32_t mode) { m_mode = mode; }

	int32_t m_mode;
	int32_t m_flags;
	CalendarFilterImpl *m_impl;
};

/* CalendarModuleLoader singleton (0x8101fe76..0x81020034) */
class CalendarModuleLoader {
public:
	static CalendarModuleLoader *Instance();
	static void Destroy();

	int LoadModules();
	int UnloadModules();
	int Initialize();
	int Terminate();
	void Update();

private:
	CalendarModuleLoader();
	~CalendarModuleLoader();

	paf::vector<SceUID> m_moduleIds;
};

/* CalendarSystemInfo singleton (0x8102017c..0x810205f0) */
class CalendarSystemInfo {
public:
	CalendarSystemInfo();
	virtual ~CalendarSystemInfo() {}

	static CalendarSystemInfo *Instance();
	static void Destroy();

	virtual int Initialize();

	int LoadRegistry();
	paf::string GetSystemSwVersion();
	int GetOpenPsIdHash(paf::string &outHex);
	int GetNpAccountId(paf::string &outId);

	paf::string m_npEnv;		/* +0x04 */
	paf::string m_npCountry;	/* +0x10 */
	paf::string m_npLang;		/* +0x1C */
	int32_t m_birthYear;		/* +0x28 */
	int32_t m_birthMonth;		/* +0x2C */
	int32_t m_birthDay;		/* +0x30 */
	bool m_autoSummerTime;		/* +0x34 */
	int32_t m_region;		/* +0x38 */
	paf::string m_swVersion;	/* +0x3C */
	int32_t m_langParam;		/* +0x48 */
};

/* CalendarScheduleList forward declaration (Wave 1) */
class CalendarScheduleList;

/*
 * CalendarDateCalcItem (28 bytes, vtable 0x8112B3D8): RTC DateTime + DateTimeEx wrapper.
 */
class CalendarDateCalcItem {
public:
	CalendarDateCalcItem();
	virtual ~CalendarDateCalcItem();

	paf::rtc::DateTime GetDateTime() const { return m_dt; }
	void SetDateTime(const paf::rtc::DateTime &dt) { m_dt = dt; }

	paf::rtc::DateTime m_dt;		/* +0x04 (16B) */
	paf::rtc::DateTimeEx m_dtEx;		/* +0x14 (8B) */
};

/*
 * CalendarDateCountEntry (28 bytes): paf::datetime::DateTime (24B) + count (4B).
 */
struct CalendarDateCountEntry {
	CalendarDateCountEntry() : dt(0, 0, 0, 0, 0, 0, 0), count(0) {}
	CalendarDateCountEntry(const paf::datetime::DateTime &d, int32_t c)
		: dt(d), count(c)
	{
	}

	paf::datetime::DateTime dt;		/* +0x00 (24B) */
	int32_t count;				/* +0x18 (4B) */
};
PAF_VECTOR_INLINE_DTOR(CalendarDateCountEntry)

/*
 * CalendarDateTimeList (20 bytes, vtable 0x8112B2CC): vptr + vector<CalendarDateCountEntry>.
 */
class CalendarDateTimeList {
public:
	CalendarDateTimeList();
	virtual ~CalendarDateTimeList();

	unsigned int GetCount() const;
	bool GetAt(unsigned int index, paf::datetime::DateTime &outDt) const;
	bool AddOrIncrement(const paf::datetime::DateTime &day, int count);
	int MergeFrom(const CalendarDateTimeList &src, unsigned int offset, unsigned int limit);
	void Clear();

	paf::vector<CalendarDateCountEntry> m_entries;	/* +0x04 (16B) */
};

/*
 * CalendarScheduleQuery (152 bytes = 0x98): filter/query parameters passed to
 * CalendarCore::QuerySchedules and ScheduleDaoSql::QuerySchedulesByDate.
 */
void CalDateTimeInitZero(paf::rtc::DateTime &dt);

PAF_VECTOR_NOINLINE_PUSH_BACK(CalendarSchedule, CalHeapAllocator<CalendarSchedule>)
PAF_VECTOR_NOINLINE_CLEAR(CalendarSchedule, CalHeapAllocator<CalendarSchedule>)

struct CalendarScheduleQuery {
	CalendarScheduleQuery()
		: queryMode(1),
		  sortOrder(0),
		  recurrenceMode(0),
		  subQueryStage(0),
		  pageOffset(0),
		  searchKeyword(""),
		  accountFilter(0),
		  searchFieldMask(0),
		  filterMode(0),
		  favoriteFilter(0),
		  onlyVisibleCalendars(true),
		  filterStrideAllDay(false),
		  recurrenceExpandMode(0),
		  maxInstancesPerRule(0),
		  includeExdates(0),
		  includeRecurrenceMaster(false)
	{
		CalDateTimeInitZero(startDateTime);
		CalDateTimeInitZero(endDateTime);
		filterSchedules.clear();
		calendarIds.clear();
		dateTimes.Clear();
	}

	CalendarScheduleQuery(int32_t qMode, int32_t sOrder)
		: queryMode(qMode)
		, sortOrder(sOrder)
		, recurrenceMode(0)
		, subQueryStage(0)
		, searchKeyword("")
		, accountFilter(0)
		, onlyVisibleCalendars(true)
		, includeRecurrenceMaster(false)
	{
		Init();
	}

	int Init()
	{
		CalDateTimeInitZero(startDateTime);
		CalDateTimeInitZero(endDateTime);
		filterSchedules.clear();
		calendarIds.clear();
		dateTimes.Clear();
		pageOffset = 0;
		favoriteFilter = 0;
		filterMode = 0;
		searchFieldMask = 0;
		return 0;
	}

	int ConvertRangeToLocal();
	void AddFilterSchedule(const int32_t &mode, const CalendarSchedule &src);

	int32_t queryMode;			/* +0x00 */
	int32_t sortOrder;			/* +0x04 */
	int32_t recurrenceMode;			/* +0x08 */
	int32_t subQueryStage;			/* +0x0C */
	int32_t pageOffset;			/* +0x10 */
	paf::rtc::DateTime startDateTime;	/* +0x14 (16B) */
	paf::rtc::DateTime endDateTime;		/* +0x24 (16B) */
	paf::vector<CalendarSchedule, CalHeapAllocator<CalendarSchedule> > filterSchedules; /* +0x34 (16B) */
	paf::vector<uint16_t> calendarIds;	/* +0x44 (16B) */
	CalendarDateTimeList dateTimes;		/* +0x54 (20B) */
	paf::string searchKeyword;		/* +0x68 (12B) */
	int32_t accountFilter;			/* +0x74 */
	int32_t searchFieldMask;		/* +0x78 */
	int32_t filterMode;			/* +0x7C */
	int32_t favoriteFilter;			/* +0x80 */
	bool onlyVisibleCalendars;		/* +0x84 */
	bool filterStrideAllDay;		/* +0x85 */
	int32_t recurrenceExpandMode;		/* +0x88 */
	int32_t maxInstancesPerRule;		/* +0x8C */
	int32_t includeExdates;			/* +0x90 */
	bool includeRecurrenceMaster;		/* +0x94 */
};

typedef paf::vector<CalendarSchedule, CalHeapAllocator<CalendarSchedule> > CalendarScheduleVec;

/*
 * CalendarCore interface (58 virtual slots, Proxy vtable 0x8112AA98),
 * ICalendarCoreImpl interface (58 virtual slots, Impl vtable 0x8112ACD4), and
 * CalendarCoreManager singleton (0x81030c98..0x81030e44).
 */
class CalendarCore {
public:
	virtual ~CalendarCore() {}

	/* Slot 2 (+0x08) */
	virtual int Initialize(const CalendarCoreInitParam &param) = 0;
	/* Slot 3 (+0x0C) */
	virtual int Terminate() = 0;
	/* Slot 4 (+0x10) */
	virtual int ResetStorage() = 0;
	/* Slot 5 (+0x14) */
	virtual int SyncAllAccounts(paf::vector<int64_t> *outFailedAccountIds,
				    CollectionSyncResult *syncResult) = 0;
	/* Slot 6 (+0x18) */
	virtual int SyncAccountSchedules(int64_t accountId, CalendarSyncParam *param) = 0;
	/* Slot 7 (+0x1C) */
	virtual int SyncCollectionSchedules(uint16_t calendarId, CalendarSyncParam *param) = 0;
	/* Slot 8 (+0x20) */
	virtual int AuthenticateAccount(ICalendarAccountInit *init, EventDispatcher *observer) = 0;
	/* Slot 9 (+0x24) */
	virtual int GetAccountById(int64_t accountId, CalendarAccount *outAccount) = 0;
	/* Slot 10 (+0x28) */
	virtual int GetAccountByCalendarId(uint16_t calendarId, CalendarAccount *outAccount) = 0;
	/* Slot 11 (+0x2C) */
	virtual int CopyAccounts(paf::vector<CalendarAccount> *outAccounts) = 0;
	/* Slot 12 (+0x30) */
	virtual int GetAccountList(CalendarAccountList *outList) = 0;
	/* Slot 13 (+0x34) */
	virtual int RefreshAccountById(int64_t accountId, const paf::string &password) = 0;
	/* Slot 14 (+0x38) */
	virtual int DeleteAccount(int64_t accountId) = 0;
	/* Slot 15 (+0x3C) */
	virtual bool HasCollections() = 0;
	/* Slot 16 (+0x40) */
	virtual int GetIsOperatingRecommended(bool *outVal) = 0;
	/* Slot 17 (+0x44) */
	virtual int GetIsNotifiedRecommended(bool *outVal) = 0;
	/* Slot 18 (+0x48) */
	virtual int SetIsNotifiedRecommended(bool val) = 0;
	/* Slot 19 (+0x4C) */
	virtual int GetExistUnseenRecommended(bool *outVal) = 0;
	/* Slot 20 (+0x50) */
	virtual int SetExistUnseenRecommended(const bool *val) = 0;
	/* Slot 21 (+0x54) */
	virtual int AddCollection(const CalendarCollectionInitParam *param) = 0;
	/* Slot 22 (+0x58) */
	virtual int DeleteCollectionById(uint16_t calendarId) = 0;
	/* Slot 23 (+0x5C) */
	virtual int GetCollections(paf::vector<CalendarCollection> *outCols, int32_t mode,
				   CollectionSyncResult *syncResult) = 0;
	/* Slot 24 (+0x60) */
	virtual int GetCollectionList(CalendarList *outList, int32_t mode,
				      CollectionSyncResult *syncResult) = 0;
	/* Slot 25 (+0x64) */
	virtual int GetCollectionListByFilter(CalendarList *outList, CalendarFilter *filter) = 0;
	/* Slot 26 (+0x68) */
	virtual int GetCollectionById(uint16_t calendarId, CalendarCollection *outCol) = 0;
	/* Slot 27 (+0x6C) */
	virtual int UpdateCollections(paf::vector<CalendarCollectionInitParam> *params,
				      int32_t updateKind) = 0;
	/* Slot 28 (+0x70) */
	virtual int SyncAccountCollections(int64_t accountId) = 0;
	/* Slot 29 (+0x74) */
	virtual int UpdateChangedCollections(paf::vector<CalendarCollection> *cols,
					     int32_t updateKind) = 0;
	/* Slot 30 (+0x78) */
	virtual int UpdateRecommendedCollection(CalendarCollection *col) = 0;
	/* Slot 31 (+0x7C) */
	virtual int InsertSchedules(CalendarScheduleVec *schedules) = 0;
	/* Slot 32 (+0x80) */
	virtual int UpdateSchedules(CalendarScheduleVec *schedules) = 0;
	/* Slot 33 (+0x84) */
	virtual int ReplaceSchedules(CalendarScheduleVec *schedules) = 0;
	/* Slot 34 (+0x88) */
	virtual int UpdateSingleSchedule(const CalendarSchedule &schedule) = 0;
	/* Slot 35 (+0x8C) */
	virtual int DeleteSchedule(CalendarSchedule *schedule) = 0;
	/* Slot 36 (+0x90) */
	virtual int DeleteSchedulesByCalendar(uint16_t calendarId) = 0;
	/* Slot 37 (+0x94) */
	virtual int PrepareScheduleQuery(CalendarScheduleQuery *query, void *outResult) = 0;
	/* Slot 38 (+0x98) */
	virtual int QuerySchedules(const CalendarDateCalcItem *dateItem,
				   CalendarScheduleVec *outSchedules,
				   CalendarScheduleQuery *query) = 0;
	/* Slot 39 (+0x9C) */
	virtual int QuerySchedulesDefault(CalendarScheduleVec *outSchedules) = 0;
	/* Slot 40 (+0xA0) */
	virtual int QueryUpcomingSchedules(const paf::rtc::DateTime *baseDate,
					   int32_t accountFilter, void *outResult) = 0;
	/* Slot 41 (+0xA4) */
	virtual int QueryRecurringCount() = 0;
	/* Slot 42 (+0xA8) */
	virtual int GetCalendarIdList(void *filterSpec, void *querySpec) = 0;
	/* Slot 43 (+0xAC) */
	virtual int InsertIconImage(uint16_t calendarId, const void *data, SceSize size) = 0;
	/* Slot 44 (+0xB0) */
	virtual int FindIconImage(uint16_t calendarId, void **outData, SceSize *outSize) = 0;
	/* Slot 45 (+0xB4) */
	virtual int DeleteIconImage(uint16_t calendarId) = 0;
	/* Slot 46 (+0xB8) */
	virtual int GetCountByMode(int mode) = 0;
	/* Slot 47 (+0xBC) */
	virtual int GetIsInitFinished(bool *outVal) = 0;
	/* Slot 48 (+0xC0) */
	virtual int MarkInitFinished() = 0;
	/* Slot 49 (+0xC4) */
	virtual int InitDefaultAccountsAndCollections() = 0;
	/* Slot 50 (+0xC8) */
	virtual int ResetQueryState(const paf::string *cutoffCompact) = 0;
	/* Slot 51 (+0xCC) */
	virtual int GetFavoriteSchedules(void *queryParam, void *outSchedules,
					 CalendarScheduleQuery *query) = 0;
	/* Slot 52 (+0xD0) */
	virtual int GetNewSchedules(void *queryParam, void *outSchedules,
				    CalendarScheduleQuery *query) = 0;
	/* Slot 53 (+0xD4) */
	virtual int GetNextRecurrenceTime(const paf::string &scheduleUid,
					  const paf::string &recurrenceId,
					  paf::datetime::DateTime &outNextTime,
					  const paf::datetime::DateTime &baseTime) = 0;
	/* Slot 54 (+0xD8) */
	virtual int CheckAppAuthInfo() = 0;
	/* Slot 55 (+0xDC) */
	virtual void SendScheduleEventLog(const CalendarSchedule *schedule,
					  const paf::string &titleId) = 0;
	/* Slot 56 (+0xE0) */
	virtual bool FlushPendingLogs() = 0;
	/* Slot 57 (+0xE4) */
	virtual int VacuumSchedules() = 0;
};

class ICalendarCoreImpl {
public:
	virtual ~ICalendarCoreImpl() {}

	/* Slot 2 (+0x08) */
	virtual int Initialize(const CalendarCoreInitParam &param) = 0;
	/* Slot 3 (+0x0C) */
	virtual int Terminate() = 0;
	/* Slot 4 (+0x10) */
	virtual int ResetStorage() = 0;
	/* Slot 5 (+0x14) */
	virtual int SyncAllAccounts(paf::vector<int64_t> *outFailedAccountIds,
				    CollectionSyncResult *syncResult) = 0;
	/* Slot 6 (+0x18) */
	virtual int SyncAccountSchedules(int64_t accountId, CalendarSyncParam *param) = 0;
	/* Slot 7 (+0x1C) */
	virtual int SyncCollectionSchedules(uint16_t calendarId, CalendarSyncParam *param) = 0;
	/* Slot 8 (+0x20) */
	virtual int AuthenticateAccount(ICalendarAccountInit *init, EventDispatcher *observer) = 0;
	/* Slot 9 (+0x24) */
	virtual int GetAccountById(int64_t accountId, CalendarAccount *outAccount) = 0;
	/* Slot 10 (+0x28) */
	virtual int GetAccountByCalendarId(uint16_t calendarId, CalendarAccount *outAccount) = 0;
	/* Slot 11 (+0x2C) */
	virtual int CopyAccounts(paf::vector<CalendarAccount> *outAccounts) = 0;
	/* Slot 12 (+0x30) */
	virtual int GetAccountList(CalendarAccountList *outList) = 0;
	/* Slot 13 (+0x34) */
	virtual bool HasCollections() = 0;
	/* Slot 14 (+0x38) */
	virtual int GetIsOperatingRecommended(bool *outVal) = 0;
	/* Slot 15 (+0x3C) */
	virtual int GetIsNotifiedRecommended(bool *outVal) = 0;
	/* Slot 16 (+0x40) */
	virtual int SetIsNotifiedRecommended(bool val) = 0;
	/* Slot 17 (+0x44) */
	virtual int GetExistUnseenRecommended(bool *outVal) = 0;
	/* Slot 18 (+0x48) */
	virtual int SetExistUnseenRecommended(const bool *val) = 0;
	/* Slot 19 (+0x4C) */
	virtual int SyncAccountCollections(int64_t accountId) = 0;
	/* Slot 20 (+0x50) */
	virtual int GetCollections(paf::vector<CalendarCollection> *outCols, int32_t mode,
				   CollectionSyncResult *syncResult) = 0;
	/* Slot 21 (+0x54) */
	virtual int GetCollectionList(CalendarList *outList, int32_t mode,
				      CollectionSyncResult *syncResult) = 0;
	/* Slot 22 (+0x58) */
	virtual int GetCollectionListByFilter(CalendarList *outList, CalendarFilter *filter) = 0;
	/* Slot 23 (+0x5C) */
	virtual int GetCollectionById(uint16_t calendarId, CalendarCollection *outCol) = 0;
	/* Slot 24 (+0x60) */
	virtual int UpdateCollections(paf::vector<CalendarCollectionInitParam> *params,
				      int32_t updateKind) = 0;
	/* Slot 25 (+0x64) */
	virtual int UpdateChangedCollections(paf::vector<CalendarCollection> *cols,
					     int32_t updateKind) = 0;
	/* Slot 26 (+0x68) */
	virtual int UpdateRecommendedCollection(CalendarCollection *col) = 0;
	/* Slot 27 (+0x6C) */
	virtual int RefreshAccountById(int64_t accountId, const paf::string &password) = 0;
	/* Slot 28 (+0x70) */
	virtual int DeleteAccount(int64_t accountId) = 0;
	/* Slot 29 (+0x74) */
	virtual int AddCollection(const CalendarCollectionInitParam *param) = 0;
	/* Slot 30 (+0x78) */
	virtual int DeleteCollectionById(uint16_t calendarId) = 0;
	/* Slot 31 (+0x7C) */
	virtual int InsertSchedules(CalendarScheduleVec *schedules) = 0;
	/* Slot 32 (+0x80) */
	virtual int UpdateSchedules(CalendarScheduleVec *schedules) = 0;
	/* Slot 33 (+0x84) */
	virtual int ReplaceSchedules(CalendarScheduleVec *schedules) = 0;
	/* Slot 34 (+0x88) */
	virtual int UpdateSingleSchedule(const CalendarSchedule &schedule) = 0;
	/* Slot 35 (+0x8C) */
	virtual int DeleteSchedule(CalendarSchedule *schedule) = 0;
	/* Slot 36 (+0x90) */
	virtual int DeleteSchedulesByCalendar(uint16_t calendarId) = 0;
	/* Slot 37 (+0x94) */
	virtual int PrepareScheduleQuery(CalendarScheduleQuery *query, void *outResult) = 0;
	/* Slot 38 (+0x98) */
	virtual int QuerySchedules(const CalendarDateCalcItem *dateItem,
				   CalendarScheduleVec *outSchedules,
				   CalendarScheduleQuery *query) = 0;
	/* Slot 39 (+0x9C) */
	virtual int QuerySchedulesDefault(CalendarScheduleVec *outSchedules) = 0;
	/* Slot 40 (+0xA0) */
	virtual int QueryUpcomingSchedules(const paf::rtc::DateTime *baseDate,
					   int32_t accountFilter, void *outResult) = 0;
	/* Slot 41 (+0xA4) */
	virtual int QueryRecurringCount() = 0;
	/* Slot 42 (+0xA8) */
	virtual int GetCalendarIdList(void *filterSpec, void *querySpec) = 0;
	/* Slot 43 (+0xAC) */
	virtual int InsertIconImage(uint16_t calendarId, const void *data, SceSize size) = 0;
	/* Slot 44 (+0xB0) */
	virtual int FindIconImage(uint16_t calendarId, void **outData, SceSize *outSize) = 0;
	/* Slot 45 (+0xB4) */
	virtual int DeleteIconImage(uint16_t calendarId) = 0;
	/* Slot 46 (+0xB8) */
	virtual int GetCountByMode(int mode) = 0;
	/* Slot 47 (+0xBC) */
	virtual int GetIsInitFinished(bool *outVal) = 0;
	/* Slot 48 (+0xC0) */
	virtual int MarkInitFinished() = 0;
	/* Slot 49 (+0xC4) */
	virtual int InitDefaultAccountsAndCollections() = 0;
	/* Slot 50 (+0xC8) */
	virtual int ResetQueryState(const paf::string *cutoffCompact) = 0;
	/* Slot 51 (+0xCC) */
	virtual int GetFavoriteSchedules(void *queryParam, void *outSchedules,
					 CalendarScheduleQuery *query) = 0;
	/* Slot 52 (+0xD0) */
	virtual int GetNewSchedules(void *queryParam, void *outSchedules,
				    CalendarScheduleQuery *query) = 0;
	/* Slot 53 (+0xD4) */
	virtual int GetNextRecurrenceTime(const paf::string &scheduleUid,
					  const paf::string &recurrenceId,
					  paf::datetime::DateTime &outNextTime,
					  const paf::datetime::DateTime &baseTime) = 0;
	/* Slot 54 (+0xD8) */
	virtual int CheckAppAuthInfo() = 0;
	/* Slot 55 (+0xDC) */
	virtual void SendScheduleEventLog(const CalendarSchedule *schedule,
					  const paf::string &titleId) = 0;
	/* Slot 56 (+0xE0) */
	virtual bool FlushPendingLogs() = 0;
	/* Slot 57 (+0xE4) */
	virtual int VacuumSchedules() = 0;
};

class CalendarCoreManager {
public:
	CalendarCoreManager();
	virtual ~CalendarCoreManager();

	static CalendarCore *GetCore();
	static ICalendarCoreImpl *GetCoreImpl();
	static int Destroy();

private:
	CalendarCore *m_core;
	ICalendarCoreImpl *m_coreImpl;
	static CalendarCoreManager *s_instance;
};

/* Calendar date/time helper utilities (Wave 2: 0x8101bc7e..0x8101e456, 0x81020d60..0x81021010) */
int CalDateStrGetYear(const paf::string &str);
int CalDateStrGetMonth(const paf::string &str);
int CalDateStrGetDay(const paf::string &str);
int CalDateStrGetHour(const paf::string &str);
int CalDateStrGetMinute(const paf::string &str);
paf::string CalFormatTwoDigits(uint16_t value);
paf::string CalFormatRtcDateTime(const paf::rtc::DateTime &dt, bool dateOnly);
paf::string CalFormatCompactToIcal(const paf::string &compactStr, bool dateOnly);
paf::string CalFormatRtcToIcal(const paf::rtc::DateTime &dt, bool dateOnly);
paf::string CalFormatRtcToRfc3339Utc(const paf::rtc::DateTime &dt);
paf::string CalFormatCompactToIcalUtc(const paf::string &compactStr);
paf::string CalFormatRtcToIcalUtc(const paf::rtc::DateTime &dt);
paf::string CalStripTAndZ(const paf::string &icalStr);
paf::string CalFormatCompactToSql(const paf::string &compactStr);
paf::string CalParseSqlToCompact(const paf::string &sqlStr);
paf::string CalConvertRfc3339ToCompact(const paf::string &rfc3339);
void CalParseCompactDateTime(const paf::string &str, paf::rtc::DateTime &outDt);
void CalDateTimeInitZero(paf::rtc::DateTime &dt);
void CalDateTimeFromSeconds(paf::rtc::DateTime &outDt, uint64_t totalSeconds);
int CalGetCurrentUtcString(paf::string &outStr);
int CalDateTimeAddDuration(const paf::rtc::DateTime &inDt, bool subtract,
			   const paf::rtc::DateTime &delta, paf::rtc::DateTime &outDt);
int CalDateTimeAddDays(const paf::rtc::DateTime &inDt, int days, paf::rtc::DateTime &outDt);
void CalDateTimeCopy(SceDateTime &dst, const paf::rtc::DateTime &src);
int CalGetTzOffsetEntry(int16_t tzIndex, struct CalendarTzOffsetEntry &outEntry);
bool CalLookupSpecialTzName(const paf::string &tzName, int16_t *outTzIndex);
bool CalMatchTzRuleRRule(const paf::string &rruleStr, const CalRtcDstTransitionSpec &spec);
bool CalFindSystemTzByOffsetAndRules(int32_t offsetSec, int16_t *outTzIndex,
				     const paf::string &dstStartRRule,
				     const paf::string &dstEndRRule);
int CalDateTimeAddSeconds(const paf::rtc::DateTime &inDt, bool subtract, int32_t seconds,
			  paf::rtc::DateTime &outDt);
int CalGetTzBaseOffsetSec(int16_t tzIndex);
int CalGetTzOffsetSecWithDst(int16_t tzIndex, const paf::rtc::DateTime &localDt,
			     bool isLocalToUtc);
int CalConvertToSystemLocal(const paf::rtc::DateTime &srcDt, int16_t srcTz,
			    paf::rtc::DateTime &outDt);
int CalConvertUtcToTz(const paf::rtc::DateTime &utcDt, int16_t dstTz,
		      paf::rtc::DateTime &outDt, const int32_t &overrideOffset);
int CalConvertTzToUtc(int16_t srcTz, const paf::rtc::DateTime &localDt,
		      paf::rtc::DateTime &outDt, const int32_t &overrideOffset);
int CalDateTimeConvertTz(const paf::rtc::DateTime &src, int16_t srcTz, int16_t dstTz,
			 paf::rtc::DateTime &dst, int32_t srcOffset);
bool CalGetTzOffsetForDate(int16_t tzIndex, const paf::rtc::DateTime &dt, int32_t *outOffset);
bool CalGetTzDstTransitions(int16_t tzIndex, CalRtcDstTransitionSpec &outStart,
			    CalRtcDstTransitionSpec &outEnd);
int CalDateTimeShiftByTzBase(int16_t tzIndex, const paf::rtc::DateTime &inDt,
			     bool subtract, paf::rtc::DateTime &outDt);
int CalConvertCalendarDateTimeTz(CalendarDateTime &dt, int16_t targetTz);
paf::math::v4 CalendarGetColorById(int64_t colorId);

/*
 * CalendarSyncParam (72 bytes = 0x48, vtable 0x8112AC78): sync range descriptor
 * passed into CalendarStorageImpl and ICollectionDao::FetchCalendarResources.
 */
class CalendarSyncParam {
public:
	explicit CalendarSyncParam(int32_t rangeType = 0)
		: m_rangeType(rangeType)
		, m_accountId(-1)
		, m_flags(0)
		, m_baseDateTime(0, 0, 0, 0, 0, 0, 0)
	{
		m_startDate.year = 0;
		m_startDate.month = 0;
		m_startDate.day = 0;
		m_endDate.year = 0;
		m_endDate.month = 0;
		m_endDate.day = 0;
	}
	virtual ~CalendarSyncParam() {}

	int32_t GetRangeType() const { return m_rangeType; }
	paf::rtc::DateTime GetStartDate() const { return m_startDate; }
	void SetStartDate(const paf::rtc::DateTime &dt) { m_startDate = dt; }
	paf::rtc::DateTime GetEndDate() const { return m_endDate; }
	void SetEndDate(const paf::rtc::DateTime &dt) { m_endDate = dt; }

	int32_t m_rangeType;			/* +0x04 (4B): 0=default, 1=custom */
	int32_t m_accountId;			/* +0x08 (4B): -1 default */
	int32_t m_flags;			/* +0x0C (4B): 0 default */
	paf::datetime::DateTime m_baseDateTime;	/* +0x10 (24B) */
	paf::rtc::DateTime m_startDate;		/* +0x28 (16B) */
	paf::rtc::DateTime m_endDate;		/* +0x38 (16B) */
};

/* Layout verification checks against Sony's 3.650.011-CEX binary */
typedef char CalendarSyncParamSizeCheck[sizeof(CalendarSyncParam) == 72 ? 1 : -1];
typedef char CalHeapStringSizeCheck[sizeof(CalHeapString) == 8 ? 1 : -1];
typedef char CalendarDateTimeSizeCheck[sizeof(CalendarDateTime) == 24 ? 1 : -1];
typedef char CalendarAlarmSizeCheck[sizeof(CalendarAlarm) == 108 ? 1 : -1];
typedef char CalendarAlarmListSizeCheck[sizeof(CalendarAlarmList) == 20 ? 1 : -1];
typedef char CalendarStringListSizeCheck[sizeof(CalendarStringList) == 20 ? 1 : -1];
typedef char CalendarFriendSizeCheck[sizeof(CalendarFriend) == 20 ? 1 : -1];
typedef char CalendarEventImageSizeCheck[sizeof(CalendarEventImage) == 24 ? 1 : -1];
typedef char CalendarScheduleSizeCheck[sizeof(CalendarSchedule) == 272 ? 1 : -1];
typedef char CalendarCollectionSizeCheck[sizeof(CalendarCollection) == 216 ? 1 : -1];
typedef char CalendarListSizeCheck[sizeof(CalendarList) == 20 ? 1 : -1];
typedef char IcsTimezoneRuleSizeCheck[sizeof(IcsTimezoneRule) == 20 ? 1 : -1];
typedef char IcsTimezoneSizeCheck[sizeof(IcsTimezone) == 28 ? 1 : -1];
typedef char IcsParsedEventSizeCheck[sizeof(IcsParsedEvent) == 304 ? 1 : -1];
typedef char CalendarIcsParserSizeCheck[sizeof(CalendarIcsParser) == 76 ? 1 : -1];

#endif /* CALENDAR_REVIEW_CALENDAR_CORE_TYPES_H */
