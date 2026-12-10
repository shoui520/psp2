/*
 * Sony CalendarCore CalendarAccountServiceProxy and CalendarAccountServiceImpl
 * (app OpenPSID / NP Account ID verification, 0x810622d4..0x81062a40).
 */
#include <std/string.h>
#include <std/stdio.h>

#include "calendar_account_auth_types.h"
#include "cal_core_const.h"
#include "cal_tz_const.h"
#include "cal_ical_const.h"

/* App auth comparison result codes (0x810623b2..0x810628dc) */
#define CAL_APP_AUTH_MATCH		((int32_t)0x8010860B)
#define CAL_APP_AUTH_MISMATCH		((int32_t)0x8010860C)
#define CAL_APP_AUTH_EMPTY		((int32_t)0x8010860D)
#define CAL_APP_AUTH_DB_ERR		((int32_t)0x80108690)
#define CAL_APP_AUTH_OWNER_CHANGED	((int32_t)0x801086B0)

/* 0x810622d4 */
CalendarAccountServiceProxy::CalendarAccountServiceProxy()
	: m_impl(new CalendarAccountServiceImpl())
{
}

/* 0x81062300 / 0x81062332 */
CalendarAccountServiceProxy::~CalendarAccountServiceProxy()
{
	if (m_impl != NULL) {
		delete m_impl;
		m_impl = NULL;
	}
}

/* 0x8106236a */
int CalendarAccountServiceProxy::CheckAppAuthInfo()
{
	if (m_impl != NULL)
		return m_impl->CheckAppAuthInfo();
	return 0;
}

/* 0x81062380 */
__attribute__((noinline)) CalendarAccountServiceImpl::CalendarAccountServiceImpl()
{
}

/* 0x81062390 / 0x8106239e */
CalendarAccountServiceImpl::~CalendarAccountServiceImpl()
{
}

/* 0x810623b2 */
int CalendarAccountServiceImpl::CompareOpenPsId(const CalendarAppAuthInfo *stored,
						const CalendarAppAuthInfo *current)
{
	paf::string storedId = stored->openPsid;
	if (storedId.size() == 0)
		return CAL_APP_AUTH_EMPTY;

	paf::string lhs = stored->openPsid;
	paf::string rhs = current->openPsid;
	if (sce_paf_strcmp(lhs.c_str(), rhs.c_str()) == 0)
		return CAL_APP_AUTH_MATCH;
	return CAL_APP_AUTH_MISMATCH;
}

/* 0x81062486 */
int CalendarAccountServiceImpl::CompareNpAccountId(const CalendarAppAuthInfo *stored,
						   const CalendarAppAuthInfo *current)
{
	paf::string storedNp = stored->npAccountId;
	bool isEmpty = false;
	if (storedNp.size() == 0) {
		isEmpty = true;
	} else {
		paf::string currentNp = current->npAccountId;
		if (currentNp.size() == 0)
			isEmpty = true;
	}
	if (isEmpty)
		return CAL_APP_AUTH_EMPTY;

	paf::string lhs = stored->npAccountId;
	paf::string rhs = current->npAccountId;
	if (sce_paf_strcmp(lhs.c_str(), rhs.c_str()) == 0)
		return CAL_APP_AUTH_MATCH;
	return CAL_APP_AUTH_MISMATCH;
}

/* 0x810625a2 */
int CalendarAccountServiceImpl::CheckAppAuthInfo()
{
	CalendarAppAuthInfo current;
	current.openPsid = "";
	current.npAccountId = "";

	int ret = GetCurrentAppAuthInfo(&current);
	if (ret != 0)
		return ret;

	CalendarAppAuthInfo stored;
	stored.openPsid = "";
	stored.npAccountId = "";

	int storedRet = GetStoredAppAuthInfo(&stored);
	if (storedRet != 0) {
		if (storedRet == CAL_ERR_NOT_FOUND) {
			ret = InsertAppAuthInfo(&current);
			if (ret == 0)
				return 0;
		}
		sce_paf_printf_dummy();
		return CAL_APP_AUTH_DB_ERR;
	}

	int cmp = CompareNpAccountId(&stored, &current);
	if (cmp == CAL_APP_AUTH_MATCH)
		return 0;

	if (cmp != CAL_APP_AUTH_EMPTY) {
		if (cmp == CAL_APP_AUTH_MISMATCH)
			return CAL_APP_AUTH_OWNER_CHANGED;
		return cmp;
	}

	int psidCmp = CompareOpenPsId(&stored, &current);
	if (psidCmp == CAL_APP_AUTH_MATCH) {
		ret = UpdateAppAuthInfo(&current);
		if (ret == 0)
			return 0;
		sce_paf_printf_dummy();
		return CAL_APP_AUTH_DB_ERR;
	}

	if (psidCmp == CAL_APP_AUTH_EMPTY) {
		ret = InsertAppAuthInfo(&current);
		if (ret == 0)
			return 0;
		sce_paf_printf_dummy();
		return CAL_APP_AUTH_DB_ERR;
	}

	sce_paf_printf_dummy();
	return CAL_APP_AUTH_OWNER_CHANGED;
}

/* 0x810628dc */
int CalendarAccountServiceImpl::GetCurrentAppAuthInfo(CalendarAppAuthInfo *outInfo)
{
	CalendarSystemInfo *sys = CalendarSystemInfo::Instance();
	if (sys == NULL) {
		sce_paf_printf_dummy();
		return CAL_ERR_INTERNAL;
	}

	paf::string openPsid("");
	if (sys->GetOpenPsIdHash(openPsid) == 0)
		outInfo->openPsid = openPsid;

	paf::string npAccountId("");
	if (sys->GetNpAccountId(npAccountId) == 0)
		outInfo->npAccountId = npAccountId;

	return 0;
}

/* 0x810629c8 */
int CalendarAccountServiceImpl::GetStoredAppAuthInfo(CalendarAppAuthInfo *outInfo)
{
	ICollectionDao *dao = CalendarDaoFactory::Instance()->GetCollectionDao(0);
	if (dao != NULL)
		return dao->GetAppAuthInfo(outInfo);
	return CAL_ERR_INTERNAL;
}

/* 0x810629f0 */
int CalendarAccountServiceImpl::InsertAppAuthInfo(const CalendarAppAuthInfo *info)
{
	ICollectionDao *dao = CalendarDaoFactory::Instance()->GetCollectionDao(0);
	if (dao != NULL)
		return dao->InsertAppAuthInfo(info);
	return CAL_ERR_INTERNAL;
}

/* 0x81062a18 */
int CalendarAccountServiceImpl::UpdateAppAuthInfo(const CalendarAppAuthInfo *info)
{
	ICollectionDao *dao = CalendarDaoFactory::Instance()->GetCollectionDao(0);
	if (dao != NULL)
		return dao->UpdateAppAuthInfo(info);
	return CAL_ERR_INTERNAL;
}
