/*
 * Sony CalendarCore CalendarDateCalcItem, CalendarDateCalc, and
 * CalendarDaoFactory (0x810561f0..0x81057924).
 */
#include "calendar_schedule_dao.h"
#include "calendar_collection_google_types.h"
#include "cal_tz_const.h"
#include "cal_ical_const.h"
#include "cal_core_const.h"

CalendarDaoFactory *CalendarDaoFactory::s_instance = NULL;

/* 0x810561f0 */
CalendarDateCalcItem::CalendarDateCalcItem()
{
	m_dt.year = 0;
	m_dt.month = 0;
	m_dt.day = 0;
	m_dt.hour = 0;
	m_dt.minute = 0;
	m_dt.second = 0;
	m_dt.microsecond = 0;
	m_dtEx.weekday = 0;
	m_dtEx.yearday = 0;
	m_dtEx.time_format = 0;
	m_dtEx.summer_time = 0;
}

/* 0x81056216 / 0x81056224 */
CalendarDateCalcItem::~CalendarDateCalcItem()
{
}

/* 0x81056238 */
CalendarDateCalc::CalendarDateCalc()
{
}

/* 0x8105626c / 0x8105628c */
CalendarDateCalc::~CalendarDateCalc()
{
}

void CalendarDateCalc::SetRange(const CalendarDateCalcItem &start,
				const CalendarDateCalcItem &end)
{
	m_startDate = start;
	m_endDate = end;
	m_maxDate = end;
	m_minDate = start;
	paf::rtc::DateTime dt = start.m_dt;
	paf::rtc::ConvertDateTimeToTick(&dt, &m_startTick);
}

/* 0x810562b4 */
void CalendarDateCalc::AddDays(const CalendarDateCalcItem &src, int days,
			       CalendarDateCalcItem &out)
{
	paf::rtc::DateTime dt = src.m_dt;
	paf::rtc::Tick tick;
	paf::rtc::Tick shiftedTick;
	paf::rtc::DateTime outDt;
	paf::rtc::DateTimeEx outEx;

	paf::rtc::ConvertDateTimeToTick(&dt, &tick);
	paf::rtc::TickAddDays(&shiftedTick, &tick, days);
	paf::rtc::ConvertTickToDateTime(&shiftedTick, &outDt, &outEx);

	out.m_dt = outDt;
	out.m_dtEx = outEx;
}

/* 0x8105633a */
void CalendarDateCalc::AdjustDateTime(paf::rtc::DateTime &dt)
{
	int minute = dt.minute;
	int hour = dt.hour;
	uint16_t month = dt.month;
	uint16_t year = dt.year;

	if (minute > 60) {
		dt.hour = static_cast<uint16_t>(hour + minute / 60);
		dt.minute = static_cast<uint16_t>(minute % 60);
		hour = dt.hour;
	}
	if (hour > 24) {
		dt.day = static_cast<uint16_t>(dt.day + hour / 24);
		dt.hour = static_cast<uint16_t>(hour % 24);
	}

	int daysInMonth = paf::rtc::GetDaysInMonth(year, month);
	if (dt.day > daysInMonth) {
		dt.day = static_cast<uint16_t>(daysInMonth);
	} else if (dt.day == 0) {
		dt.month = static_cast<uint16_t>(dt.month - 1);
		dt.day = static_cast<uint16_t>(
			dt.day + paf::rtc::GetDaysInMonth(dt.year, dt.month));
	}

	if (dt.month == 0) {
		dt.month = static_cast<uint16_t>(dt.month + 12);
		dt.year = static_cast<uint16_t>(dt.year - 1);
	} else if (dt.month > 12) {
		dt.year = static_cast<uint16_t>(dt.year + 1);
		dt.month = static_cast<uint16_t>(dt.month % 12);
	}
}

/* 0x8105641e */
void CalendarDateCalc::CalcSyncDateRange(paf::rtc::Tick baseTick,
					 paf::rtc::Tick *outStart,
					 paf::rtc::Tick *outEnd)
{
	paf::rtc::Tick tick = baseTick;
	paf::rtc::DateTime baseDt;
	baseDt.year = 0;
	baseDt.month = 0;
	baseDt.day = 0;
	baseDt.hour = 0;
	baseDt.minute = 0;
	baseDt.second = 0;
	baseDt.microsecond = 0;
	paf::rtc::ConvertTickToDateTime(&tick, &baseDt, NULL);

	paf::rtc::DateTime startDt = baseDt;
	if (baseDt.month <= 3) {
		startDt.month = static_cast<uint16_t>(baseDt.month + 9);
		startDt.year = static_cast<uint16_t>(baseDt.year - 1);
	} else {
		startDt.month = static_cast<uint16_t>(baseDt.month - 3);
	}
	paf::rtc::ConvertDateTimeToTick(&startDt, outStart);

	paf::rtc::Tick nextDayTick;
	paf::rtc::TickAddDays(&nextDayTick, &tick, 1);

	paf::rtc::DateTime nextDayDt;
	nextDayDt.year = 0;
	nextDayDt.month = 0;
	nextDayDt.day = 0;
	nextDayDt.hour = 0;
	nextDayDt.minute = 0;
	nextDayDt.second = 0;
	nextDayDt.microsecond = 0;
	paf::rtc::ConvertTickToDateTime(&nextDayTick, &nextDayDt, NULL);

	paf::rtc::DateTime endDt;
	endDt.year = static_cast<uint16_t>(nextDayDt.year + 2);
	endDt.month = nextDayDt.month;
	endDt.day = nextDayDt.day;
	endDt.hour = 0;
	endDt.minute = 0;
	endDt.second = 0;
	endDt.microsecond = 0;
	paf::rtc::ConvertDateTimeToTick(&endDt, outEnd);

	paf::rtc::DateTime dbgStartDt;
	paf::rtc::DateTime dbgEndDt;
	paf::rtc::ConvertTickToDateTime(outStart, &dbgStartDt, NULL);
	paf::rtc::ConvertTickToDateTime(outEnd, &dbgEndDt, NULL);
}

/* 0x81056524 / 0x8105659a */
CalendarDaoFactory::~CalendarDaoFactory()
{
	if (m_localSchedDao != NULL) {
		delete m_localSchedDao;
		m_localSchedDao = NULL;
	}
	if (m_calDavSchedDao != NULL) {
		delete m_calDavSchedDao;
		m_calDavSchedDao = NULL;
	}
	if (m_googleSchedDao != NULL) {
		delete m_googleSchedDao;
		m_googleSchedDao = NULL;
	}
	if (m_localColDao != NULL) {
		delete m_localColDao;
		m_localColDao = NULL;
	}
	if (m_calDavColDao != NULL) {
		delete m_calDavColDao;
		m_calDavColDao = NULL;
	}
	if (m_googleColDao != NULL) {
		delete m_googleColDao;
		m_googleColDao = NULL;
	}
	if (m_iconDao != NULL) {
		delete m_iconDao;
		m_iconDao = NULL;
	}
}

/* 0x810565aa */
IScheduleDao *CalendarDaoFactory::GetScheduleDao(const ScheduleSyncState &state)
{
	switch (state.m_providerType) {
	case 0:
		if (m_localSchedDao == NULL)
			m_localSchedDao = new LocalScheduleDao(state);
		return m_localSchedDao;
	case 1:
		if (m_calDavSchedDao == NULL)
			m_calDavSchedDao = new CalDavScheduleDao(state);
		return m_calDavSchedDao;
	case 2:
		if (m_googleSchedDao == NULL)
			m_googleSchedDao = new GoogleScheduleDao(state);
		return m_googleSchedDao;
	case 3:
		if (m_calDavSchedDao == NULL)
			m_calDavSchedDao = new CalDavScheduleDao(state);
		return m_calDavSchedDao;
	default:
		if (m_calDavSchedDao == NULL)
			m_calDavSchedDao = new CalDavScheduleDao(state);
		return m_calDavSchedDao;
	}
}

/* 0x81056660 */
ICollectionDao *CalendarDaoFactory::GetCollectionDao(int providerType)
{
	switch (providerType) {
	case 0:
		if (m_localColDao == NULL)
			m_localColDao = new LocalCollectionDao();
		return m_localColDao;
	case 1:
	case 3:
		if (m_calDavColDao == NULL)
			m_calDavColDao = new CalDavCollectionDao();
		return m_calDavColDao;
	case 2:
		if (m_googleColDao == NULL)
			m_googleColDao = new GoogleCollectionDao();
		return m_googleColDao;
	default:
		return NULL;
	}
}

/* 0x810566da */
IIconImageDao *CalendarDaoFactory::GetIconImageDao(int providerType)
{
	if (providerType == 0) {
		if (m_iconDao == NULL)
			m_iconDao = new IconImageDaoProxy();
		return m_iconDao;
	}
	return NULL;
}

/* 0x81056700 */
CalendarDaoFactory *CalendarDaoFactory::Instance()
{
	if (s_instance == NULL)
		s_instance = new CalendarDaoFactory();
	return s_instance;
}

/* 0x81056744 */
void CalendarDaoFactory::DestroyInstance()
{
	if (s_instance != NULL) {
		delete s_instance;
		s_instance = NULL;
	}
}
