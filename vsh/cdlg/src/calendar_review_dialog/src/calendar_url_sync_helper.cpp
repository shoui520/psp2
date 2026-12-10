/*
 * Sony CalendarCore CalDAV URL helpers and CalendarSyncPolicyHelper
 * (0x810687b4..0x81069500).
 */
#include <std/string.h>
#include <std/list>
#include <common/string_util.h>

#include "calendar_account_auth_types.h"
#include "cal_core_const.h"
#include "cal_tz_const.h"
#include "cal_ical_const.h"

/* Countries where Recommended (PSN) calendar is enabled by default (0x8115b0c8) */
static const char *kRecommendedCountries[] = {
	"hk",
	"sg",
	"my",
	"id",
	"th",
	"tw",
	"jp",
	NULL
};

/* 0x810687b4 */
void CalUrlEncodeAtSign(paf::string &url)
{
	size_t pos = 0;
	while ((pos = url.find("@", pos)) != paf::string::npos)
		url.replace(pos, 1, "%40", 0, 3);
}

/* 0x8106884c */
CalDavRequestContext CalBuildCalDavRequestContext(const CalendarAccount *account,
						  const paf::string &pathPart1,
						  const paf::string &pathPart2)
{
	CalDavRequestContext ctx;
	paf::string url("");

	if (account->m_providerType == 1)
		url = account->m_path;
	else
		url = account->m_path + pathPart1 + pathPart2;

	CalUrlEncodeAtSign(url);
	ctx.m_url = url;
	ctx.m_auth = account->GetAuth();
	return ctx;
}

/* 0x81068b66 */
paf::string CalExtractUrlOrigin(const paf::string &url)
{
	paf::string origin("");
	if (url.size() != 0) {
		paf::list<paf::string> schemeParts;
		paf::common::string_util::tokenize(schemeParts, url, 0, ':');

		paf::list<paf::string>::iterator it = schemeParts.begin();
		paf::string scheme = *it;
		++it;
		paf::string rest = *it;

		paf::list<paf::string> pathParts;
		paf::common::string_util::tokenize(pathParts, rest, 0, '/');

		paf::string prefix = scheme + "://";
		origin = prefix + (*pathParts.begin());
	}
	return origin;
}

/* 0x81068df4 */
CalDavRequestContext CalBuildCalDavRequestContextWithOrigin(const CalendarAccount *account,
							    const paf::string &pathPart1,
							    const paf::string &pathPart2)
{
	CalDavRequestContext ctx;
	paf::string accountPath = account->m_path;
	paf::string origin = CalExtractUrlOrigin(accountPath);
	paf::string fullUrl = origin + pathPart1 + pathPart2;

	CalUrlEncodeAtSign(fullUrl);
	ctx.m_url = fullUrl;
	ctx.m_auth = account->GetAuth();
	return ctx;
}

/* 0x8106910c */
CalendarSyncPolicyHelper::CalendarSyncPolicyHelper()
{
}

/* 0x8106911c / 0x8106912a */
CalendarSyncPolicyHelper::~CalendarSyncPolicyHelper()
{
}

/* 0x81069140 */
int CalendarSyncPolicyHelper::InitDefaultFlags()
{
	CalendarAppState state;
	state.id = 1;
	state.isInitFinished = false;
	state.isOperatingRecommended = false;
	state.isNotifiedRecommended = false;
	state.existUnseenRecommended = false;

	paf::string country = CalendarSystemInfo::Instance()->m_npCountry;
	for (int i = 0; kRecommendedCountries[i] != NULL; ++i) {
		paf::string entry(kRecommendedCountries[i]);
		if (sce_paf_strcmp(country.c_str(), entry.c_str()) == 0)
			state.isOperatingRecommended = true;
	}

	if (InsertAppState(&state))
		return 1;
	return 0;
}

/* 0x81069228 */
bool CalendarSyncPolicyHelper::GetIsOperatingRecommended(bool *outVal)
{
	CalendarAppState state;
	state.id = 0;
	state.isInitFinished = false;
	state.isOperatingRecommended = false;
	state.isNotifiedRecommended = false;
	state.existUnseenRecommended = false;

	bool ok = GetAppState(&state);
	if (ok)
		*outVal = state.isOperatingRecommended;
	return ok;
}

/* 0x81069278 */
bool CalendarSyncPolicyHelper::GetIsNotifiedRecommended(bool *outVal)
{
	CalendarAppState state;
	state.id = 0;
	state.isInitFinished = false;
	state.isOperatingRecommended = false;
	state.isNotifiedRecommended = false;
	state.existUnseenRecommended = false;

	bool ok = GetAppState(&state);
	if (ok)
		*outVal = state.isNotifiedRecommended;
	return ok;
}

/* 0x810692c8 */
bool CalendarSyncPolicyHelper::GetIsInitFinished(bool *outVal)
{
	CalendarAppState state;
	state.id = 0;
	state.isInitFinished = false;
	state.isOperatingRecommended = false;
	state.isNotifiedRecommended = false;
	state.existUnseenRecommended = false;

	bool ok = GetAppState(&state);
	if (ok)
		*outVal = state.isInitFinished;
	return ok;
}

/* 0x81069318 */
bool CalendarSyncPolicyHelper::GetExistUnseenRecommended(bool *outVal)
{
	CalendarAppState state;
	state.id = 0;
	state.isInitFinished = false;
	state.isOperatingRecommended = false;
	state.isNotifiedRecommended = false;
	state.existUnseenRecommended = false;

	bool ok = GetAppState(&state);
	if (ok)
		*outVal = state.existUnseenRecommended;
	return ok;
}

/* 0x81069368 */
int CalendarSyncPolicyHelper::SetIsOperatingRecommended(bool val)
{
	CalendarAppState state;
	state.id = 0;
	state.isInitFinished = false;
	state.isOperatingRecommended = val;
	state.isNotifiedRecommended = false;
	state.existUnseenRecommended = false;

	return UpdateAppStateFlag(&state, 1);
}

/* 0x810693ae */
int CalendarSyncPolicyHelper::SetIsNotifiedRecommended(bool val)
{
	CalendarAppState state;
	state.id = 0;
	state.isInitFinished = false;
	state.isOperatingRecommended = false;
	state.isNotifiedRecommended = val;
	state.existUnseenRecommended = false;

	return UpdateAppStateFlag(&state, 2);
}

/* 0x810693f4 */
int CalendarSyncPolicyHelper::SetIsInitFinished(bool val)
{
	CalendarAppState state;
	state.id = 0;
	state.isInitFinished = val;
	state.isOperatingRecommended = false;
	state.isNotifiedRecommended = false;
	state.existUnseenRecommended = false;

	return UpdateAppStateFlag(&state, 0);
}

/* 0x8106943a */
int CalendarSyncPolicyHelper::SetExistUnseenRecommended(bool val)
{
	CalendarAppState state;
	state.id = 0;
	state.isInitFinished = false;
	state.isOperatingRecommended = false;
	state.isNotifiedRecommended = false;
	state.existUnseenRecommended = val;

	return UpdateAppStateFlag(&state, 3);
}

/* 0x81069480 */
bool CalendarSyncPolicyHelper::GetAppState(CalendarAppState *outState)
{
	ICollectionDao *dao = CalendarDaoFactory::Instance()->GetCollectionDao(0);
	if (dao == NULL)
		return false;
	return dao->GetAppState(outState) == 0;
}

/* 0x810694aa */
bool CalendarSyncPolicyHelper::InsertAppState(const CalendarAppState *state)
{
	ICollectionDao *dao = CalendarDaoFactory::Instance()->GetCollectionDao(0);
	if (dao == NULL)
		return false;
	return dao->InsertAppState(state) == 0;
}

/* 0x810694d4 */
int CalendarSyncPolicyHelper::UpdateAppStateFlag(const CalendarAppState *state, int flagIndex)
{
	ICollectionDao *dao = CalendarDaoFactory::Instance()->GetCollectionDao(0);
	if (dao != NULL)
		return dao->UpdateAppStateFlag(state, flagIndex);
	return CAL_ERR_INTERNAL;
}
