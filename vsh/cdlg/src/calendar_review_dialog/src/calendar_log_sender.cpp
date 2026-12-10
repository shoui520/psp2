/*
 * Sony CalendarCore event log sender proxy and implementation
 * (0x81076c44..0x81077d66).
 */
#include <std/stdlib.h>
#include <rtc/rtc.h>

#include "calendar_nsx_types.h"

CalendarLogSenderProxy::CalendarLogSenderProxy()
{
	m_impl = new CalendarLogSenderImpl();
}

CalendarLogSenderProxy::~CalendarLogSenderProxy()
{
	if (m_impl != NULL) {
		delete m_impl;
		m_impl = NULL;
	}
}

bool CalendarLogSenderProxy::SendLog(paf::common::SharedPtr<CalendarLogPayload> payload,
				     paf::common::SharedPtr<CalendarLogDest> dest)
{
	bool ok = false;
	if (m_impl != NULL)
		ok = m_impl->SendLog(payload, dest);
	return ok;
}

bool CalendarLogSenderProxy::SavePendingLog(paf::common::SharedPtr<CalendarLogPayload> payload,
					    paf::common::SharedPtr<CalendarLogDest> dest)
{
	bool ok = false;
	if (m_impl != NULL)
		ok = m_impl->SavePendingLog(payload, dest);
	return ok;
}

bool CalendarLogSenderProxy::FlushPendingLogs()
{
	bool ok = false;
	if (m_impl != NULL)
		ok = m_impl->FlushPendingLogs();
	return ok;
}

__attribute__((noinline)) CalendarLogSenderImpl::CalendarLogSenderImpl()
{
}

CalendarLogSenderImpl::~CalendarLogSenderImpl()
{
	if (CalendarLogDaoLocator::Instance() != NULL)
		CalendarLogDaoLocator::DestroyInstance();
}

bool CalendarLogSenderImpl::SaveLogToTmp(paf::common::SharedPtr<CalendarLogPayload> payload,
					 paf::common::SharedPtr<CalendarLogDest> dest)
{
	bool ok = false;
	CalendarLogDaoLocator *locator = CalendarLogDaoLocator::Instance();
	if (locator != NULL) {
		int32_t kind = 2;
		ILogTmpDao *dao = locator->GetDao(kind);
		if (dao != NULL) {
			if (dao->SaveLog(payload, dest) == 0)
				ok = true;
		}
	}
	return ok;
}

bool CalendarLogSenderImpl::SendLog(paf::common::SharedPtr<CalendarLogPayload> payload,
				    paf::common::SharedPtr<CalendarLogDest> dest)
{
	bool ok = DispatchLog(payload, dest);
	if (!ok && dest->IsValid())
		SaveLogToTmp(payload, dest);
	return ok;
}

bool CalendarLogSenderImpl::SavePendingLog(paf::common::SharedPtr<CalendarLogPayload> payload,
					   paf::common::SharedPtr<CalendarLogDest> dest)
{
	return SaveLogToTmp(payload, dest);
}

static inline uint16_t ParseCompactPart(const paf::string &str, size_t pos, size_t len)
{
	paf::string part("");
	if (str.size() >= pos + len)
		part = str.substr(pos, len);
	if (part.empty())
		return 0;
	return (uint16_t)sce_paf_atoi(part.c_str());
}

bool CalendarLogSenderImpl::IsExpired(const paf::string &timestamp)
{
	paf::rtc::DateTime dt;
	dt.year = ParseCompactPart(timestamp, 0, 4);
	dt.month = ParseCompactPart(timestamp, 4, 2);
	dt.day = ParseCompactPart(timestamp, 6, 2);
	dt.hour = ParseCompactPart(timestamp, 8, 2);
	dt.minute = ParseCompactPart(timestamp, 10, 2);
	dt.second = ParseCompactPart(timestamp, 12, 2);
	dt.microsecond = 0;

	paf::rtc::Tick logTick;
	paf::rtc::Tick nowTick;
	paf::rtc::Tick expireTick;
	paf::rtc::ConvertDateTimeToTick(&dt, &logTick);
	paf::rtc::GetCurrentTick(&nowTick);
	paf::rtc::TickAddDays(&expireTick, &logTick, 10);
	return expireTick < nowTick;
}

bool CalendarLogSenderImpl::FlushPendingLogs()
{
	paf::vector<CalendarLogTmpEntry> entries;
	bool ok = false;

	CalendarLogDaoLocator *locator = CalendarLogDaoLocator::Instance();
	if (locator != NULL) {
		int32_t kind = 2;
		ILogTmpDao *dao = locator->GetDao(kind);
		if (dao != NULL && dao->GetAllLogs(&entries) == 0) {
			ok = true;
			for (unsigned int i = 0; i < entries.size(); ++i) {
				CalendarLogTmpEntry entry = entries.at(i);
				if (DispatchLog(entry.payload, entry.dest)) {
					CalendarLogDaoLocator *delLoc =
						CalendarLogDaoLocator::Instance();
					if (delLoc != NULL) {
						int32_t delKind = 2;
						ILogTmpDao *delDao = delLoc->GetDao(delKind);
						if (delDao != NULL)
							delDao->DeleteLogById(entry.id);
					}
				} else if (IsExpired(entry.timestamp)) {
					CalendarLogDaoLocator *delLoc =
						CalendarLogDaoLocator::Instance();
					if (delLoc != NULL) {
						int32_t delKind = 2;
						ILogTmpDao *delDao = delLoc->GetDao(delKind);
						if (delDao != NULL)
							delDao->DeleteLogById(entry.id);
					}
				}
			}
		}
	}
	return ok;
}

bool CalendarLogSenderImpl::DispatchLog(paf::common::SharedPtr<CalendarLogPayload> payload,
					paf::common::SharedPtr<CalendarLogDest> dest)
{
	bool ok = false;
	CalendarLogDaoLocator *locator = CalendarLogDaoLocator::Instance();
	if (locator != NULL) {
		int32_t kind = dest->GetType();
		ILogTmpDao *dao = locator->GetDao(kind);
		if (dao != NULL) {
			if (dao->SaveLog(payload, dest) == 0)
				ok = true;
		}
	}
	return ok;
}
