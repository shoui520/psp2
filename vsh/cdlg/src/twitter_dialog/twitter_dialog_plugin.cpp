/*
 * SceTwitterDialogPlugin (vs0:sys/external/libcdlg_twitter.suprx): module entry points,
 * plugin lifecycle callbacks, and TwitterDialogBase.
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <libkernel/libkernel.h>
#include <std/string.h>
#include <std/string>
#include <plugin.h>
#include <module/module.h>
#include <common/main_thread_call_list.h>
#include "tw_appinfo.h"
#include "tw_lx_api.h"
#include "twitter_dialog.h"

using namespace paf;

extern "C" {
void __cxa_finalize(void *dsoHandle);
extern void (*__start__Zinit_array[])(void);
extern void (*__stop__Zinit_array[])(void);
void *__dso_handle = &__dso_handle;
}

struct TwitterPluginInterface {
	void (*OnBoot)();
	void (*OnLoad)(Plugin *plugin);
	void (*OnStart)();
	void (*OnStop)();
	void (*OnUnload)();
};

static TwPageHandlerEntry s_twitterPageEntries[] = {
	{ TW_PAGE_LOGIN_SUB_ID, NULL, 0 },
	{ TW_PAGE_TWEET_ID, NULL, 0 },
	{ 0, NULL, 0 },
};

static TwitterDialogApp s_twitterApp;
static TwitterPluginInterface s_pluginInterface;

static bool HasTwitterOAuthTokens()
{
	LxString token = LxReadTwitterRegToken(1);
	LxString secret = LxReadTwitterRegToken(2);

	return !token.Empty() && !secret.Empty();
}

/* TwitterDialogBase */
TwitterDialogBase::TwitterDialogBase()
	: m_pageMgr(), m_session(), m_loginSubPage(), m_tweetPage(),
	  m_waitDialog(), m_errorDialog(), m_tweetSubmitted(false), m_subDialogActive(false)
{
	m_pageMgr.m_entries = s_twitterPageEntries;
	m_pageMgr.RegisterHandler(TW_PAGE_LOGIN_SUB_ID, &m_loginSubPage);
	m_pageMgr.RegisterHandler(TW_PAGE_TWEET_ID, &m_tweetPage);
	m_loginSubPage.m_owner = this;
	m_tweetPage.m_owner = this;
}

TwitterDialogBase::~TwitterDialogBase()
{
	m_pageMgr.UnregisterHandler(TW_PAGE_TWEET_ID);
	m_pageMgr.UnregisterHandler(TW_PAGE_LOGIN_SUB_ID);
}

void TwitterDialogBase::ClearTweetPending()
{
	m_tweetSubmitted = false;
}

void TwitterDialogBase::MarkTweetPending()
{
	m_tweetSubmitted = true;
}

bool TwitterDialogBase::IsTweetPending() const
{
	return m_tweetSubmitted;
}

void TwitterDialogBase::OpenPage(uint32_t pageIdHash)
{
	m_pageMgr.OpenPage(pageIdHash);
}

void TwitterDialogBase::ClosePage(uint32_t pageIdHash)
{
	m_pageMgr.ClosePage(pageIdHash);
}

void TwitterDialogBase::OpenPageWithEffect(uint32_t pageIdHash, float dur, int type)
{
	m_pageMgr.OpenPageWithEffect(pageIdHash, dur, type);
}

void TwitterDialogBase::ClosePageWithEffect(uint32_t pageIdHash, float dur, int type)
{
	m_pageMgr.ClosePageWithEffect(pageIdHash, dur, type);
}

void TwitterDialogBase::OpenPageWithAnim(uint32_t pageIdHash, int type)
{
	m_pageMgr.OpenPageWithAnim(pageIdHash, type);
}

void TwitterDialogBase::ClosePageWithAnim(uint32_t pageIdHash, int type)
{
	m_pageMgr.ClosePageWithAnim(pageIdHash, type);
}

__attribute__((noinline)) void TwitterDialogBase::OnLoad(Plugin *plugin)
{
	m_pageMgr.Init(plugin);
	TwInitPluginContext(plugin);
	m_session.Init(plugin);
	m_errorDialog.Init(plugin);
}

__attribute__((noinline)) void TwitterDialogBase::OnUnload()
{
	m_session.Term();
	TwTermPluginContext();
	m_pageMgr.Term();
}

void TwitterDialogBase::ShowConfirmDialog(const wchar_t *message, void (*cb)(int, void *),
					  void *userData)
{
	wstring msg(message != NULL ? message : L"");

	m_waitDialog.Open(m_pageMgr.m_plugin, msg, 2, cb, userData);
}

void TwitterDialogBase::OpenLoginSubPage()
{
	OpenPage(TW_PAGE_LOGIN_SUB_ID);
}

void TwitterDialogBase::OnPermissionAccepted()
{
	m_waitDialog.Close();
	m_tweetPage.StartAppinfoUpdateJob();
}

void TwitterDialogBase::OnStart()
{
	m_pageMgr.OnStart();
	common::MainThreadCallList::Register(OnUpdate, this);
	if (CommonDialogMain::LockSharedMutex(COMMON_DIALOG_TYPE_TWITTER) != 0)
		return;
	CommonDialogTwitterParam *work = static_cast<CommonDialogTwitterParam *>(CommonDialogMain::GetWorkMemory(COMMON_DIALOG_TYPE_TWITTER));

	if (work == NULL) {
		CommonDialogMain::UnlockSharedMutex(COMMON_DIALOG_TYPE_TWITTER);
		return;
	}
	sce_paf_strncpy(work->apiName, "Start", sizeof(work->apiName));
	work->apiName[sizeof(work->apiName) - 1] = '\0';

	m_loginSubPage.m_mode = work->param.mode;
	if (work->param.commonParam.bgColor != NULL)
		m_loginSubPage.m_bgColor = *work->param.commonParam.bgColor;
	m_loginSubPage.m_textColor = work->param.textColor;
	m_loginSubPage.m_colorFlag = work->param.colorFlag;
	m_loginSubPage.m_dimHeader = work->param.disablePhotoImport;

	if (work->param.mode == TWITTER_MODE_LOGIN_ONLY) {
		if (HasTwitterOAuthTokens()) {
			OpenLoginSubPage();
		} else {
			IDParam noBindId("msg_twi_no_bind");
			const wchar_t *msg = GetString(noBindId);

			ShowConfirmDialog(msg, OnNoBindConfirmClosed, this);
		}
	} else {
		SceInt32 chatRestricted = 0;

		if (sceNpManagerGetChatRestrictionFlag(&chatRestricted) != 0 ||
		    chatRestricted != 0) {
			IDParam subId("msg_error_use_this_service_subaccount");
			const wchar_t *msg = GetString(subId);

			m_errorDialog.SetMessage(msg);
			m_errorDialog.Show(OnSubaccountErrorClosed, this, 1, 0);
		} else {
			m_tweetPage.SetParams(work->param);
			if (HasTwitterOAuthTokens()) {
				m_tweetPage.StartAppinfoGetJob();
			} else {
				IDParam noBindId("msg_twi_no_bind");
				const wchar_t *msg = GetString(noBindId);

				ShowConfirmDialog(msg, OnNoBindConfirmClosed, this);
			}
		}
	}

	if (sce_paf_strncmp(work->apiName, "Start", sizeof(work->apiName)) == 0) {
		sce_paf_memset(work->apiName, 0, sizeof(work->apiName));
		CommonDialogMain::UnlockSharedMutex(COMMON_DIALOG_TYPE_TWITTER);
	}
}

__attribute__((noinline)) void TwitterDialogBase::OnStop()
{
	common::MainThreadCallList::Unregister(OnUpdate, this);
	m_pageMgr.CloseAll();
}

void TwitterDialogBase::FinishDialog(SceInt32 resultCode)
{
	if (CommonDialogMain::LockSharedMutex(COMMON_DIALOG_TYPE_TWITTER) != 0)
		return;
	CommonDialogTwitterParam *work = static_cast<CommonDialogTwitterParam *>(CommonDialogMain::GetWorkMemory(COMMON_DIALOG_TYPE_TWITTER));

	if (work == NULL) {
		CommonDialogMain::UnlockSharedMutex(COMMON_DIALOG_TYPE_TWITTER);
		return;
	}
	sce_paf_strncpy(work->apiName, "Term", sizeof(work->apiName));
	work->apiName[sizeof(work->apiName) - 1] = '\0';

	sce_paf_memset(&work->result, 0, sizeof(work->result));
	work->result.result = 1;
	if (SceCommonDialogMain_75F10F83(COMMON_DIALOG_TYPE_TWITTER) != 0) {
		work->result.errorCode = 2;
	} else if (resultCode >= 0 || resultCode == (SceInt32)0x80107D01) {
		work->result.errorCode = resultCode;
	} else {
		work->result.errorCode = TW_ERROR_GENERIC_FAIL;
	}

	if (m_subDialogActive) {
		work->subDialogState = 3;
	} else {
		work->subDialogState = 0;
		common::MainThreadCallList::Unregister(OnUpdate, NULL);
		SceCommonDialogMain_05EFC635(COMMON_DIALOG_TYPE_TWITTER);
	}

	if (sce_paf_strncmp(work->apiName, "Term", sizeof(work->apiName)) == 0) {
		sce_paf_memset(work->apiName, 0, sizeof(work->apiName));
		CommonDialogMain::UnlockSharedMutex(COMMON_DIALOG_TYPE_TWITTER);
	}
}

intrusive_ptr<graph::Surface> TwitterDialogBase::GetTexture(uint32_t texIdHash)
{
	IDParam id(texIdHash);

	return m_pageMgr.m_plugin->GetTexture(id);
}

const wchar_t *TwitterDialogBase::GetString(const IDParam &id)
{
	return m_pageMgr.m_plugin->GetString(id);
}

void TwitterDialogBase::OnPhotoImportStart()
{
	m_subDialogActive = true;
	m_tweetPage.LaunchPhotoImport();
}

void TwitterDialogBase::OnPhotoImportDone()
{
	ScePhotoImportDialogResult res;

	sce_paf_memset(&res, 0, sizeof(res));
	scePhotoImportDialogGetResult(&res);
	scePhotoImportDialogTerm();
	m_subDialogActive = false;
	m_tweetPage.OnPhotoImportEnd();
	m_tweetPage.OnPhotoImportFinished(res);
}

void TwitterDialogBase::OnSubaccountErrorClosed(int buttonId, void *userData)
{
	(void)buttonId;
	TwitterDialogBase *self = (TwitterDialogBase *)userData;

	self->FinishDialog(3);
}

void TwitterDialogBase::OnNoBindConfirmClosed(int buttonId, void *userData)
{
	TwitterDialogBase *self = (TwitterDialogBase *)userData;

	if (buttonId == 4)
		self->OpenLoginSubPage();
	else
		self->FinishDialog(1);
}

void TwitterDialogBase::OnCancelJobsDone(void *arg)
{
	(void)arg;
	SceCommonDialogMain_05EFC635(COMMON_DIALOG_TYPE_TWITTER);
}

void TwitterDialogBase::OnUpdate(void *arg)
{
	TwitterDialogBase *self = (TwitterDialogBase *)arg;

	if (CommonDialogMain::LockSharedMutex(COMMON_DIALOG_TYPE_TWITTER) != 0) {
		self->m_errorDialog.Close();
		self->m_waitDialog.Close();
		common::MainThreadCallList::Unregister(OnUpdate, self);
		self->m_pageMgr.CloseAll();
		if (self->m_tweetPage.CancelAll(OnCancelJobsDone, self, true) <= 0)
			SceCommonDialogMain_05EFC635(COMMON_DIALOG_TYPE_TWITTER);
		return;
	}
	CommonDialogTwitterParam *work = static_cast<CommonDialogTwitterParam *>(CommonDialogMain::GetWorkMemory(COMMON_DIALOG_TYPE_TWITTER));

	if (work == NULL) {
		CommonDialogMain::UnlockSharedMutex(COMMON_DIALOG_TYPE_TWITTER);
		self->m_errorDialog.Close();
		self->m_waitDialog.Close();
		common::MainThreadCallList::Unregister(OnUpdate, self);
		self->m_pageMgr.CloseAll();
		if (self->m_tweetPage.CancelAll(OnCancelJobsDone, self, true) <= 0)
			SceCommonDialogMain_05EFC635(COMMON_DIALOG_TYPE_TWITTER);
		return;
	}

	sce_paf_strncpy(work->apiName, "OnUpdate", sizeof(work->apiName));
	work->apiName[sizeof(work->apiName) - 1] = '\0';

	if (work->subDialogState == 2) {
		if (sceTwLoginDialogGetStatus() == 2) {
			sceTwLoginDialogTerm();
			self->m_errorDialog.Close();
			self->m_waitDialog.Close();
			common::MainThreadCallList::Unregister(OnUpdate, self);
			self->m_pageMgr.CloseAll();
			if (self->m_tweetPage.CancelAll(OnCancelJobsDone, self, true) <= 0)
				SceCommonDialogMain_05EFC635(COMMON_DIALOG_TYPE_TWITTER);
		}
		if (scePhotoImportDialogGetStatus() == 2) {
			scePhotoImportDialogTerm();
			self->m_errorDialog.Close();
			self->m_waitDialog.Close();
			common::MainThreadCallList::Unregister(OnUpdate, self);
			self->m_pageMgr.CloseAll();
			if (self->m_tweetPage.CancelAll(OnCancelJobsDone, self, true) <= 0)
				SceCommonDialogMain_05EFC635(COMMON_DIALOG_TYPE_TWITTER);
		}
	} else if (work->subDialogState == 4) {
		if (sceTwLoginDialogGetStatus() == 2) {
			sceTwLoginDialogTerm();
			work->subDialogState = 5;
		}
		if (scePhotoImportDialogGetStatus() == 2) {
			scePhotoImportDialogTerm();
			work->subDialogState = 5;
		}
	} else if (work->subDialogState == 3) {
		if (sceTwLoginDialogGetStatus() == 1)
			sceTwLoginDialogAbort();
		if (scePhotoImportDialogGetStatus() == 1)
			scePhotoImportDialogAbort();
		work->subDialogState = 4;
	} else if (self->m_subDialogActive && scePhotoImportDialogGetStatus() == 2) {
		self->OnPhotoImportDone();
	} else if (sceTwLoginDialogGetStatus() == 2) {
		TwitterDialogResult loginRes;

		sce_paf_memset(&loginRes, 0, sizeof(loginRes));
		if (loginRes.result == 1 && loginRes.errorCode == 0) {
			self->m_loginSubPage.OnFinished();
			self->m_waitDialog.Close();
			self->m_tweetPage.StartAppinfoUpdateJob();
		} else {
			self->m_loginSubPage.OnFailed(1);
		}
	}

	if (sce_paf_strncmp(work->apiName, "OnUpdate", sizeof(work->apiName)) == 0) {
		sce_paf_memset(work->apiName, 0, sizeof(work->apiName));
		CommonDialogMain::UnlockSharedMutex(COMMON_DIALOG_TYPE_TWITTER);
	}
}

/* PAF plugin callbacks */
static void TwPluginOnBoot()
{
}

static void TwPluginOnLoad(Plugin *plugin)
{
	s_twitterApp.OnLoad(plugin);
}

static void TwPluginOnStart()
{
	s_twitterApp.OnStart();
}

static void TwPluginOnStop()
{
	s_twitterApp.OnStop();
}

static void TwPluginOnUnload()
{
	s_twitterApp.OnUnload();
}

__attribute__((noinline)) static int TwPluginInit(SceSize args, const void *argp)
{
	(void)args;
	__dso_handle = &__dso_handle;

	for (void (**fn)(void) = __start__Zinit_array; fn < __stop__Zinit_array; ++fn) {
		if (*fn != NULL)
			(*fn)();
	}

	s_pluginInterface.OnBoot = TwPluginOnBoot;
	s_pluginInterface.OnLoad = TwPluginOnLoad;
	s_pluginInterface.OnStart = TwPluginOnStart;
	s_pluginInterface.OnStop = TwPluginOnStop;
	s_pluginInterface.OnUnload = TwPluginOnUnload;

	Module *mod = *(Module *const *)argp;

	mod->SetInterface(0, &s_pluginInterface);
	return 0;
}

__attribute__((noinline)) static int TwPluginTerm()
{
	__cxa_finalize(&__dso_handle);
	return 0;
}

/* Module entry points */
extern "C" int module_start(SceSize args, const void *argp)
{
	sceClibPrintf("[TwitterDialogPlugin] Module Start!\n");
	TwPluginInit(args, argp);
	return 0;
}

extern "C" int module_stop(SceSize args, const void *argp)
{
	(void)args;
	(void)argp;
	sceClibPrintf("[TwitterDialogPlugin] Module Stop!\n");
	TwPluginTerm();
	return 0;
}
