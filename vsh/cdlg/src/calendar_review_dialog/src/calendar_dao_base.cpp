/*
 * Sony CalendarCore DAO base classes
 * (0x810bc306..0x810bc344, 0x810ca29a..0x810ca35c, 0x810caa46..0x810caa84).
 */
#include "calendar_db_types.h"
#include "cal_core_const.h"

IconImageDaoBase::IconImageDaoBase()
{
}

IconImageDaoBase::~IconImageDaoBase()
{
}

AccountDaoBase::AccountDaoBase()
{
}

AccountDaoBase::~AccountDaoBase()
{
}

int AccountDaoBase::InsertAccount(CalendarAccount *)
{
	return 0;
}

int AccountDaoBase::GetAllAccounts(paf::vector<CalendarAccount> *)
{
	return 0;
}

int AccountDaoBase::GetAccountById(int64_t, CalendarAccount *)
{
	return 0;
}

int AccountDaoBase::UpdateAccountToken(int64_t, const CalendarAccount *)
{
	return 0;
}

int AccountDaoBase::DeleteAccount(int64_t)
{
	return 0;
}

CalendarCollectionDaoBase::CalendarCollectionDaoBase()
{
}

CalendarCollectionDaoBase::~CalendarCollectionDaoBase()
{
}

int CalendarCollectionDaoBase::InsertCollection(CalendarCollection *)
{
	return 0;
}

int CalendarCollectionDaoBase::GetCollectionsByAccountId(int64_t,
							 paf::vector<CalendarCollection> *)
{
	return 0;
}

int CalendarCollectionDaoBase::GetCollectionsByFilter(CalendarFilter *,
						      paf::vector<CalendarCollection> *)
{
	return 0;
}

int CalendarCollectionDaoBase::UpdateCollection(uint16_t, const CalendarCollection *, int)
{
	return 0;
}

int CalendarCollectionDaoBase::DeleteCollection(uint16_t)
{
	return 0;
}

int CalendarCollectionDaoBase::UnusedSlot()
{
	return 0;
}

int CalendarCollectionDaoBase::GetAppState(CalendarAppState *)
{
	return 0;
}

int CalendarCollectionDaoBase::InsertAppState(const CalendarAppState *)
{
	return 0;
}

int CalendarCollectionDaoBase::UpdateAppStateFlag(const CalendarAppState *, int)
{
	return 0;
}

int CalendarCollectionDaoBase::GetAppAuthInfo(CalendarAppAuthInfo *)
{
	return 0;
}

int CalendarCollectionDaoBase::InsertAppAuthInfo(const CalendarAppAuthInfo *)
{
	return 0;
}

int CalendarCollectionDaoBase::UpdateAppAuthInfo(const CalendarAppAuthInfo *)
{
	return 0;
}

LogTmpDaoBase::LogTmpDaoBase()
{
}

LogTmpDaoBase::~LogTmpDaoBase()
{
}
