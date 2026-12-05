/*
 * SceTwLoginDialogPlugin / SceTwitterDialogPlugin: LxLoginSession facade.
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <plugin.h>
#include <job/job.h>
#include "tw_lx_oauth.h"

using namespace paf;

LxLoginSession::LxLoginSession()
{
}

LxLoginSession::~LxLoginSession()
{
}

void LxLoginSession::InitHeap()
{
	LxInitHeapAllocator();
}

void LxLoginSession::TermHeap()
{
	LxTermHeapAllocator();
}

void LxLoginSession::Init(Plugin *plugin)
{
	LxInitSystemPlugin(plugin);
	LxInitTaskRoot();
	LxRegistry::Init();
	LxHttpInit();
	LxRefPtr<LxHttpTemplate> tmpl = LxHttpGetDefaultTemplate();

	if (!tmpl.IsNull())
		tmpl->m_flushCookies = 1;
}

void LxLoginSession::Term()
{
	LxHttpTerm();
	LxRegistry::Term();
	LxTermTaskRoot();
	LxTermSystemPlugin();
}

int LxLoginSession::Login(void *jobItem, const char *username, const char *password,
			  LxString &errorDetailOut)
{
	(void)errorDetailOut;
	LxJobAbortCondition abortCond((job::JobItem *)jobItem);
	LxOAuthConfig config(&abortCond, 0);
	LxTwitterOAuthClient client(config, "", "");
	LxString token;
	LxString secret;

	int ret = client.Login(token, secret, username, password);

	if (ret == 0) {
		LxRegistry::SetParamString(1, token.CStr());
		LxRegistry::SetParamString(2, secret.CStr());
	}
	return ret;
}
