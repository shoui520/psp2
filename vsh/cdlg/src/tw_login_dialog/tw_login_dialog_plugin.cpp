/*
 * SceTwLoginDialogPlugin (vs0:sys/external/libcdlg_tw_login.suprx): module entry,
 * TwLoginDialogApp, TwLoginPage, and CommonDialogMain slot 21 integration.
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <common_dialog.h>
#include <libkernel/libkernel.h>
#include <std/string.h>
#include <std/string>
#include <math/using_vectormath/v4.h>
#include <plugin.h>
#include <module/module.h>
#include <common/main_thread_call_list.h>
#include <common/string_util.h>
#include <graphics/surface/surface.h>
#include <graphics/text/text_style.h>
#include <widget/core/widget.h>
#include <widget/w_text.h>
#include <widget/w_text_box.h>
#include <widget/w_button.h>
#include <widget/core/event.h>
#include "tw_lx.h"
#include "tw_lx_oauth.h"
#include "tw_dialog_common.h"
#include "tw_login_page.h"

using namespace paf;

/* Common dialog slot index for Twitter login */
#define COMMON_DIALOG_TYPE_TW_LOGIN	21

/* Work memory layout (matches vsh/cdlg/src/cdlg_mgr/tw_login_dialog.cpp) */
struct TwLoginDialogParam {
	SceUInt32 sdkVersion;
	SceCommonDialogParam commonParam;
	SceInt32 mode;
	SceCommonDialogColor textColor;
	SceInt32 colorFlag;
	SceInt32 dimHeader;
	SceChar8 reserved[32];
};

struct TwLoginDialogResult {
	SceInt32 result;
	SceInt32 dialogData;
	SceChar8 reserved[32];
};

struct CommonDialogTwLoginParam {
	SceInt32 state;
	SceUInt32 flags;
	SceInt32 abortResult;
	SceInt32 abortRequested;
	TwLoginDialogParam param;
	SceUInt8 dialogData[8];
	TwLoginDialogResult result;
	char apiName[64];
};

/* SceCommonDialogMain imports */
extern "C" {
int SceCommonDialogMain_05EFC635(int dialogType);
int SceCommonDialogMain_5739BC42(int dialogType);
int SceCommonDialogMain_75F10F83(int dialogType);
int SceCommonDialogMain_B9D0E5A8(int dialogType);
CommonDialogTwLoginParam *SceCommonDialogMain_DD2CAC30(int dialogType);
void __cxa_finalize(void *dsoHandle);
extern void (*__start__Zinit_array[])(void);
extern void (*__stop__Zinit_array[])(void);
void *__dso_handle = &__dso_handle;
}

/* Plugin interface table registered via paf::Module::SetInterface */
struct TwPluginInterface {
	void (*OnBoot)();
	void (*OnLoad)(Plugin *plugin);
	void (*OnStart)();
	void (*OnStop)();
	void (*OnUnload)();
};

/* Forward declarations */
class TwLoginDialogApp;

/* Page table for TwPageManager */
static TwPageHandlerEntry s_twPageEntries[] = {
	{ TW_PAGE_LOGIN_ID, NULL, 0 },
	{ 0, NULL, 0 },
};

/* Singleton instance */
static TwLoginDialogApp s_twLoginApp;
static TwPluginInterface s_pluginInterface;

/* TwLoginDialogBase */
__attribute__((noinline)) TwLoginDialogBase::TwLoginDialogBase()
	: m_pageMgr(), m_dialogMode(0), m_pageHandler(), m_loginPage(), m_waitDialog(),
	  m_errorDialog()
{
	m_pageMgr.m_entries = s_twPageEntries;
	m_pageMgr.RegisterHandler(TW_PAGE_LOGIN_ID, &m_pageHandler);
	m_pageHandler.m_loginPage = &m_loginPage;
	m_loginPage.m_app = this;
	LxLoginSession session;

	session.InitHeap();
}

__attribute__((noinline)) TwLoginDialogBase::~TwLoginDialogBase()
{
	LxLoginSession session;

	session.TermHeap();
	m_pageMgr.UnregisterHandler(TW_PAGE_LOGIN_ID);
}

__attribute__((noinline)) void TwLoginDialogBase::OnLoad(Plugin *plugin)
{
	m_pageMgr.Init(plugin);
	TwInitPluginContext(plugin);
	LxLoginSession session;

	session.Init(plugin);
	m_errorDialog.Init(plugin);
}

__attribute__((noinline)) void TwLoginDialogBase::OnUnload()
{
	LxLoginSession session;

	session.Term();
	TwTermPluginContext();
	m_pageMgr.Term();
}

void TwLoginDialogBase::OnStart()
{
	m_pageMgr.OnStart();
	common::MainThreadCallList::Register(OnUpdate, this);
	if (SceCommonDialogMain_B9D0E5A8(COMMON_DIALOG_TYPE_TW_LOGIN) != 0)
		return;
	CommonDialogTwLoginParam *work = SceCommonDialogMain_DD2CAC30(COMMON_DIALOG_TYPE_TW_LOGIN);

	if (work == NULL) {
		SceCommonDialogMain_5739BC42(COMMON_DIALOG_TYPE_TW_LOGIN);
		return;
	}
	sce_paf_strncpy(work->apiName, "Start", sizeof(work->apiName));
	work->apiName[sizeof(work->apiName) - 1] = '\0';

	m_dialogMode = work->param.mode;
	m_loginPage.m_mode = work->param.mode;

	m_loginPage.m_textColor.r = work->param.textColor.r;
	m_loginPage.m_textColor.g = work->param.textColor.g;
	m_loginPage.m_textColor.b = work->param.textColor.b;
	m_loginPage.m_textColor.a = 0xFF;

	const SceCommonDialogColor *bgColor = work->param.commonParam.bgColor;

	if (bgColor != NULL) {
		m_loginPage.m_bgColor.r = bgColor->r;
		m_loginPage.m_bgColor.g = bgColor->g;
		m_loginPage.m_bgColor.b = bgColor->b;
		m_loginPage.m_bgColor.a = 0xFF;
	}
	m_loginPage.m_colorFlag = work->param.colorFlag;
	m_loginPage.m_dimHeader = work->param.dimHeader;
	if (work->param.mode == 2)
		m_loginPage.m_bgTextureId = TW_TEX_BG_ID;

	OpenPage(TW_PAGE_LOGIN_ID);
	if (sce_paf_strncmp(work->apiName, "Start", sizeof(work->apiName)) == 0) {
		sce_paf_memset(work->apiName, 0, sizeof(work->apiName));
		SceCommonDialogMain_5739BC42(COMMON_DIALOG_TYPE_TW_LOGIN);
	}
}

__attribute__((noinline)) void TwLoginDialogBase::OnStop()
{
	common::MainThreadCallList::Unregister(OnUpdate, this);
	m_pageMgr.CloseAll();
}

void TwLoginDialogBase::FinishDialog(SceInt32 resultCode)
{
	if (SceCommonDialogMain_B9D0E5A8(COMMON_DIALOG_TYPE_TW_LOGIN) != 0)
		return;
	CommonDialogTwLoginParam *work = SceCommonDialogMain_DD2CAC30(COMMON_DIALOG_TYPE_TW_LOGIN);

	if (work == NULL) {
		SceCommonDialogMain_5739BC42(COMMON_DIALOG_TYPE_TW_LOGIN);
		return;
	}
	sce_paf_strncpy(work->apiName, "Term", sizeof(work->apiName));
	work->apiName[sizeof(work->apiName) - 1] = '\0';

	sce_paf_memset(&work->result, 0, sizeof(work->result));
	work->result.result = m_dialogMode;
	if (SceCommonDialogMain_75F10F83(COMMON_DIALOG_TYPE_TW_LOGIN) != 0) {
		work->result.dialogData = SCE_COMMON_DIALOG_RESULT_ABORTED;
	} else if (resultCode >= 0 || resultCode == (SceInt32)0x80107D01) {
		work->result.dialogData = resultCode;
	} else {
		work->result.dialogData = SCE_COMMON_DIALOG_ERROR_UNEXPECTED_FATAL;
	}
	work->abortResult = 0;

	common::MainThreadCallList::Unregister(OnUpdate, NULL);
	SceCommonDialogMain_05EFC635(COMMON_DIALOG_TYPE_TW_LOGIN);
	if (sce_paf_strncmp(work->apiName, "Term", sizeof(work->apiName)) == 0) {
		sce_paf_memset(work->apiName, 0, sizeof(work->apiName));
		SceCommonDialogMain_5739BC42(COMMON_DIALOG_TYPE_TW_LOGIN);
	}
}

intrusive_ptr<graph::Surface> TwLoginDialogBase::GetTexture(uint32_t texIdHash)
{
	IDParam id("", texIdHash);

	return m_pageMgr.m_plugin->GetTexture(id);
}

const wchar_t *TwLoginDialogBase::GetString(const IDParam &id)
{
	return m_pageMgr.m_plugin->GetString(id);
}

void TwLoginDialogBase::OnCancelJobsDone(void *arg)
{
	(void)arg;
	SceCommonDialogMain_05EFC635(COMMON_DIALOG_TYPE_TW_LOGIN);
}

void TwLoginDialogBase::OnUpdate(void *arg)
{
	TwLoginDialogBase *self = (TwLoginDialogBase *)arg;

	if (SceCommonDialogMain_B9D0E5A8(COMMON_DIALOG_TYPE_TW_LOGIN) != 0) {
		self->m_errorDialog.Close();
		self->m_waitDialog.Close();
		common::MainThreadCallList::Unregister(OnUpdate, self);
		self->m_pageMgr.CloseAll();
		if (self->m_loginPage.CancelAll(OnCancelJobsDone, self, true) <= 0)
			SceCommonDialogMain_05EFC635(COMMON_DIALOG_TYPE_TW_LOGIN);
		return;
	}
	CommonDialogTwLoginParam *work = SceCommonDialogMain_DD2CAC30(COMMON_DIALOG_TYPE_TW_LOGIN);

	if (work == NULL) {
		SceCommonDialogMain_5739BC42(COMMON_DIALOG_TYPE_TW_LOGIN);
		self->m_errorDialog.Close();
		self->m_waitDialog.Close();
		common::MainThreadCallList::Unregister(OnUpdate, self);
		self->m_pageMgr.CloseAll();
		if (self->m_loginPage.CancelAll(OnCancelJobsDone, self, true) <= 0)
			SceCommonDialogMain_05EFC635(COMMON_DIALOG_TYPE_TW_LOGIN);
		return;
	}

	sce_paf_strncpy(work->apiName, "OnUpdate", sizeof(work->apiName));
	work->apiName[sizeof(work->apiName) - 1] = '\0';
	if (work->abortResult == 1) {
		sce_paf_memset(&work->result, 0, sizeof(work->result));
		work->result.result = SCE_COMMON_DIALOG_RESULT_ABORTED;
		SceCommonDialogMain_75F10F83(COMMON_DIALOG_TYPE_TW_LOGIN);
		work->abortResult = 2;
		work->result.dialogData = SCE_COMMON_DIALOG_RESULT_ABORTED;

		self->m_errorDialog.Close();
		self->m_waitDialog.Close();
		common::MainThreadCallList::Unregister(OnUpdate, self);
		self->m_pageMgr.CloseAll();
		if (self->m_loginPage.CancelAll(OnCancelJobsDone, self, true) <= 0)
			SceCommonDialogMain_05EFC635(COMMON_DIALOG_TYPE_TW_LOGIN);
	}
	if (sce_paf_strncmp(work->apiName, "OnUpdate", sizeof(work->apiName)) == 0) {
		sce_paf_memset(work->apiName, 0, sizeof(work->apiName));
		SceCommonDialogMain_5739BC42(COMMON_DIALOG_TYPE_TW_LOGIN);
	}
}

/* Plugin interface callbacks */
static void TwPluginOnBoot()
{
}

static void TwPluginOnLoad(Plugin *plugin)
{
	s_twLoginApp.OnLoad(plugin);
}

static void TwPluginOnStart()
{
	s_twLoginApp.OnStart();
}

static void TwPluginOnStop()
{
	s_twLoginApp.OnStop();
}

static void TwPluginOnUnload()
{
	s_twLoginApp.OnUnload();
}

__attribute__((noinline)) static void TwPluginInit(SceSize arglen, const void *argp)
{
	(void)arglen;
	__dso_handle = &__dso_handle;
	for (void (**fn)(void) = __start__Zinit_array; fn < __stop__Zinit_array; ++fn) {
		if (*fn != NULL)
			(*fn)();
	}
	Module *module = *(Module *const *)argp;

	s_pluginInterface.OnBoot = TwPluginOnBoot;
	s_pluginInterface.OnLoad = TwPluginOnLoad;
	s_pluginInterface.OnStart = TwPluginOnStart;
	s_pluginInterface.OnStop = TwPluginOnStop;
	s_pluginInterface.OnUnload = TwPluginOnUnload;
	module->SetInterface(0, &s_pluginInterface);
}

__attribute__((noinline)) static void TwPluginTerm()
{
	__cxa_finalize(&__dso_handle);
}

extern "C" int module_start(SceSize arglen, const void *argp)
{
	sceClibPrintf("[TwLoginDialogPlugin] Module Start!\n");
	TwPluginInit(arglen, argp);
	return 0;
}

extern "C" int module_stop(SceSize arglen, const void *argp)
{
	(void)arglen;
	(void)argp;
	sceClibPrintf("[TwLoginDialogPlugin] Module Stop!\n");
	TwPluginTerm();
	return 0;
}
