/*
 * Sony CalendarCore AuthStarterBase, AuthExecutorBase, and BasicAuthExecutor
 * (0x8106629c..0x81066b0e).
 */
#include <std/string.h>
#include <libbase64.h>

#include "calendar_account_auth_types.h"
#include "cal_tz_const.h"
#include "cal_ical_const.h"

#define CAL_ERR_CALDAV_NETWORK		((int32_t)0x80108619)
#define CAL_ERR_CALDAV_UNAUTHORIZED	((int32_t)0x8010861A)

/* 0x8106629c / 0x810662aa */
AuthStarterBase::AuthStarterBase()
{
}

/* 0x810662b8 / 0x810662c6 / 0x810662da */
AuthStarterBase::~AuthStarterBase()
{
}

/* 0x810662e8 */
int AuthStarterBase::Start(AuthRequestBase *request)
{
	AuthHandlerFactory *factory = AuthHandlerFactory::Instance();
	IAuthExecutor *executor = factory->GetAuthExecHandler(request->GetType());
	return executor->Execute(request);
}

/* 0x8106630c / 0x8106631a */
AuthExecutorBase::AuthExecutorBase()
{
}

/* 0x81066328 / 0x81066336 / 0x8106634a */
AuthExecutorBase::~AuthExecutorBase()
{
}

/* 0x81066358 */
int AuthExecutorBase::Execute(AuthRequestBase *request)
{
	IAuthCallback *cb = request->GetCallback();
	if (cb == NULL)
		return 4;

	paf::common::SharedPtr<ICalendarAuth> noAuth;
	cb->OnAuthResult(0, noAuth);
	return 0;
}

/* 0x810663f0 */
BasicAuthExecutor::BasicAuthExecutor()
	: m_caldavClient()
{
}

/* 0x81066410 / 0x8106643a */
BasicAuthExecutor::~BasicAuthExecutor()
{
}

/* 0x8106646a */
int BasicAuthExecutor::Execute(AuthRequestBase *request)
{
	paf::common::SharedPtr<ICalendarAuth> auth =
		CreateBasicAuth(static_cast<BasicAuthRequest *>(request));

	CalDavRequestContext ctx;
	ctx.m_url = request->GetUrl();
	ctx.m_auth = auth;

	int ret = m_caldavClient.CheckAuth(&ctx);
	int status = 0;
	int result = 0;

	if (ret != 0) {
		switch (ret) {
		case CAL_ERR_CALDAV_UNAUTHORIZED:
			status = 1;
			break;
		case CAL_ERR_INTERNAL:
		case CAL_ERR_CALDAV_NETWORK:
			status = 3;
			break;
		default:
			status = 1;
			break;
		}
		result = 1;
	}

	IAuthCallback *cb = request->GetCallback();
	if (cb != NULL)
		cb->OnAuthResult(status, auth);
	else
		result = 4;

	return result;
}

/* 0x810667f8 */
paf::common::SharedPtr<ICalendarAuth> BasicAuthExecutor::CreateBasicAuth(
	BasicAuthRequest *request)
{
	paf::common::SharedPtr<ICalendarAuth> result;
	if (request == NULL)
		return result;

	paf::string encoded("");
	paf::string userPass = request->m_user + ":" + request->m_password;

	if (userPass.size() < 1024) {
		char b64Buf[1024];
		sceBase64Encoder(b64Buf, userPass.c_str(), userPass.size());
		encoded.assign(b64Buf, sce_paf_strlen(b64Buf));

		paf::common::SharedPtr<CalendarBasicAuth> basicAuth(
			new CalendarBasicAuth(encoded));
		result = basicAuth;
	}
	return result;
}
