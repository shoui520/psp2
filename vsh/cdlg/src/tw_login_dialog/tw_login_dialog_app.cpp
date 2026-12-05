/*
 * SceTwLoginDialogPlugin: TwLoginDialogApp concrete controller.
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <std/string.h>
#include <std/string>
#include <plugin.h>
#include "tw_lx.h"
#include "tw_lx_oauth.h"
#include "tw_dialog_common.h"
#include "tw_login_page.h"

using namespace paf;

/* TwLoginDialogApp */
TwLoginDialogApp::TwLoginDialogApp()
{
	m_loginPage.m_appBackRef = this;
	m_loginPage.m_startFn = OnJobStart;
	m_loginPage.m_startCtx = this;
	m_loginPage.m_runFn = OnJobRun;
	m_loginPage.m_runCtx = this;
	m_loginPage.m_completeFn = OnJobComplete;
	m_loginPage.m_completeCtx = this;
}

TwLoginDialogApp::~TwLoginDialogApp()
{
}

void TwLoginDialogApp::ShowWaitDialog()
{
	const wchar_t *msg = GetString(IDParam("", TW_STR_WAIT_LOGIN_ID));
	wstring waitMsg;

	if (msg != NULL)
		waitMsg.assign(msg, sce_paf_wcslen(msg));
	m_waitDialog.Open(m_pageMgr.m_plugin, waitMsg, 3, NULL, NULL);
}

void TwLoginDialogApp::OnJobStart(void *userData, void *ctx)
{
	(void)userData;
	TwLoginDialogApp *self = (TwLoginDialogApp *)ctx;

	self->ShowWaitDialog();
}

int TwLoginDialogApp::OnJobRun(void *userData, TwJobItem *job, void *ctx)
{
	(void)userData;
	TwLoginDialogApp *self = (TwLoginDialogApp *)ctx;
	const char *username = self->m_loginPage.m_username.c_str();
	const char *password = self->m_loginPage.m_password.c_str();

	if (username[0] == '\0' || password[0] == '\0')
		return -1;

	LxString errorDetail;
	LxLoginSession session;
	int ret = session.Login(job, username, password, errorDetail);

	if (ret < 0)
		self->m_errorDialog.SetError(ret, errorDetail);
	return ret;
}

void TwLoginDialogApp::OnJobComplete(int result, void *userData, void *ctx)
{
	(void)userData;
	TwLoginDialogApp *self = (TwLoginDialogApp *)ctx;

	self->m_waitDialog.Close();
	if (result < 0) {
		self->m_errorDialog.Show(OnErrorDialogClosed, self, 3, (int16_t)result);
		return;
	}
	self->ClosePage(TW_PAGE_LOGIN_ID);
	self->FinishDialog(0);
}

void TwLoginDialogApp::OnErrorDialogClosed(int buttonId, void *userData)
{
	(void)buttonId;
	TwLoginDialogApp *self = (TwLoginDialogApp *)userData;

	self->m_loginPage.ResetPassword();
}
