/*
 * SceTwitterDialogPlugin: TwitterDialogApp job orchestration and AppInfo permission checks.
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <std/string.h>
#include <std/string>
#include "tw_appinfo.h"
#include "twitter_dialog.h"

using namespace paf;

TwitterDialogApp::TwitterDialogApp()
	: TwitterDialogBase(), m_waitRefCount(0), m_titleId(), m_appAuthorized(false),
	  m_authRetryCount(0)
{
	m_tweetPage.m_startFn = OnJobStart;
	m_tweetPage.m_startCtx = this;
	m_tweetPage.m_runFn = OnJobRun;
	m_tweetPage.m_runCtx = this;
	m_tweetPage.m_completeFn = OnJobComplete;
	m_tweetPage.m_completeCtx = this;
	m_tweetPage.m_cancelFn = OnJobCancel;
	m_tweetPage.m_cancelCtx = this;
}

TwitterDialogApp::~TwitterDialogApp()
{
}

void TwitterDialogApp::PushWaitDialog()
{
	if (m_waitRefCount == 0) {
		IDParam waitStrId(TW_STR_WAIT_LOADING_ID);
		const wchar_t *msg = GetString(waitStrId);
		wstring ws(msg != NULL ? msg : L"");

		m_waitDialog.Open(m_pageMgr.m_plugin, ws, 3, NULL, NULL);
	}
	m_waitRefCount++;
}

void TwitterDialogApp::PopWaitDialog()
{
	if (m_waitRefCount > 0) {
		m_waitRefCount--;
		if (m_waitRefCount == 0)
			m_waitDialog.Close();
	}
}

SceInt32 TwitterDialogApp::GrantAppPermission()
{
	if (m_titleId.empty()) {
		char titleIdBuf[16];

		m_titleId.assign("", 0);
		SceInt32 ret = sceAppMgrAppParamGetString(0, 12, titleIdBuf, 10);

		if (ret != 0)
			return ret;
		m_titleId.assign(titleIdBuf, sce_paf_strlen(titleIdBuf));
	}

	TwAppInfoValue val;

	val.type = 0;
	val.data.intVal = 0xC0;

	SceInt32 ret = TwAppInfoSetValue(m_titleId, TW_APPINFO_KEY_TWITTER_PERM, val);

	if (ret == TW_APPINFO_ERR_NOT_FOUND)
		ret = 0;
	return ret;
}

SceInt32 TwitterDialogApp::CheckAppPermission(TwJobItem *job, LxString &outErrorMsg)
{
	(void)job;
	m_appAuthorized = false;
	outErrorMsg.Assign(NULL, 0);
	m_titleId.assign("", 0);

	char titleIdBuf[16];
	SceInt32 ret = sceAppMgrAppParamGetString(0, 12, titleIdBuf, 10);

	if (ret != 0)
		return ret;
	m_titleId.assign(titleIdBuf, sce_paf_strlen(titleIdBuf));

	TwAppInfoValue val;

	ret = TwAppInfoGetValue(m_titleId, TW_APPINFO_KEY_TWITTER_PERM, val);
	if (ret == TW_APPINFO_ERR_NOT_FOUND) {
		m_appAuthorized = true;
		return 0;
	}
	if (ret != 0)
		return ret;
	if (val.type == 0 && (val.data.intVal & 0x20) != 0) {
		if ((val.data.intVal & 0x40) != 0 && (val.data.intVal & 0x80) != 0)
			m_appAuthorized = true;
		return 0;
	}
	return 1;
}

void TwitterDialogApp::HandleJobStart(SceInt32 jobId)
{
	m_errorDialog.Init(m_pageMgr.m_plugin);
	m_tweetPage.OnInitDialog();
	switch (jobId) {
	case TWEET_JOB_APPINFO_GET:
	case TWEET_JOB_APPINFO_UPDATE:
	case TWEET_JOB_TOKEN:
	case TWEET_JOB_MEDIA_CONFIG:
	case TWEET_JOB_FACEICON:
	case TWEET_JOB_IMAGE:
		PushWaitDialog();
		break;
	case TWEET_JOB_TWEET: {
		IDParam postStrId(TW_STR_WAIT_POSTING_ID);
		const wchar_t *msg = GetString(postStrId);
		wstring ws(msg != NULL ? msg : L"");

		m_waitDialog.Open(m_pageMgr.m_plugin, ws, 4, OnWaitCancel, this);
		m_waitDialog.AttachCancelButton();
		break;
	}
	default:
		break;
	}
}

SceInt32 TwitterDialogApp::HandleJobRun(SceInt32 jobId, TwJobItem *job)
{
	LxString errorMsg;
	SceInt32 ret = -1;

	switch (jobId) {
	case TWEET_JOB_APPINFO_GET:
		ret = CheckAppPermission(job, errorMsg);
		if (ret == 1) {
			m_errorDialog.SetError(TW_ERROR_NOT_ALLOWED);
			m_errorDialog.Show(OnNotAllowedErrorClosed, this, 2, (SceInt16)jobId);
		}
		break;
	case TWEET_JOB_APPINFO_UPDATE:
		ret = GrantAppPermission();
		break;
	case TWEET_JOB_TOKEN:
		ret = m_session.VerifyAccount(job, errorMsg);
		break;
	case TWEET_JOB_MEDIA_CONFIG: {
		SceInt32 charsPerMedia = 0;
		SceInt32 shortUrlLen = 0;
		SceInt32 shortUrlHttpsLen = 0;

		ret = m_session.GetMediaConfig(job, &charsPerMedia, &shortUrlLen,
					       &shortUrlHttpsLen, errorMsg);
		if (ret == 0 && !job->IsCanceled()) {
			ret = m_tweetPage.OnConfigLoaded(job, charsPerMedia, shortUrlLen,
							 shortUrlHttpsLen);
		}
		break;
	}
	case TWEET_JOB_FACEICON: {
		intrusive_ptr<graph::Surface> surface;

		ret = m_session.DownloadFaceIcon(job, surface, errorMsg);
		if (ret == 0 && !job->IsCanceled()) {
			ret = m_tweetPage.OnFaceIconLoaded(job, surface,
							   m_session.GetScreenName());
		}
		break;
	}
	case TWEET_JOB_IMAGE:
		ret = m_tweetPage.LoadAttachedImage(job);
		break;
	case TWEET_JOB_TWEET:
		ret = m_session.PostStatus(job, m_tweetPage.GetTweetText(),
					   m_tweetPage.GetMediaPath(), errorMsg);
		break;
	default:
		break;
	}

	if (ret < 0)
		m_errorDialog.SetError(ret, errorMsg);
	return ret;
}

void TwitterDialogApp::HandleJobComplete(SceInt32 jobId, SceInt32 result)
{
	void (*errorCb)(int, void *) = NULL;
	bool skipErrorDialog = false;

	switch (jobId) {
	case TWEET_JOB_APPINFO_GET:
		PopWaitDialog();
		if (result != 0) {
			errorCb = OnErrorCloseToCancel;
		} else if (m_appAuthorized) {
			if (IsTweetPending())
				m_tweetPage.StartTweetJob();
			else
				m_tweetPage.StartTokenJob();
		} else if (IsTweetPending()) {
			m_errorDialog.SetError(TW_ERROR_PERMISSION_DENIED);
			m_errorDialog.Show(NULL, this, 2, (SceInt16)jobId);
		} else {
			IDParam confId("msg_twi_allow_access_from_this_application_conf");
			IDParam guideId("msg_twi_change_this_setting_later_guide");
			const wchar_t *confStr = GetString(confId);
			const wchar_t *guideStr = GetString(guideId);
			wstring fullMsg(confStr != NULL ? confStr : L"");

			fullMsg.append(L"\n");
			if (guideStr != NULL)
				fullMsg.append(guideStr);
			ShowConfirmDialog(fullMsg.c_str(), OnPermissionConfirmClosed, this);
		}
		break;
	case TWEET_JOB_APPINFO_UPDATE:
		PopWaitDialog();
		if (result != 0) {
			errorCb = OnErrorCloseToCancel;
		} else if (IsTweetPending()) {
			m_tweetPage.StartTweetJob();
		} else {
			m_tweetPage.StartTokenJob();
		}
		break;
	case TWEET_JOB_TOKEN:
		PopWaitDialog();
		if (result < 0) {
			if (result == TW_ERROR_AUTH_RETRY) {
				m_authRetryCount++;
				if (m_authRetryCount <= 1) {
					OpenLoginSubPage();
					skipErrorDialog = true;
				} else {
					m_errorDialog.SetError(TW_ERROR_AUTH_RETRY);
					errorCb = OnTokenErrorClose;
					m_authRetryCount = 0;
				}
			} else {
				errorCb = OnErrorCloseToCancel;
			}
		} else {
			m_tweetPage.StartMediaConfigJob();
		}
		break;
	case TWEET_JOB_MEDIA_CONFIG:
		PopWaitDialog();
		OpenPage(TW_PAGE_TWEET_ID);
		break;
	case TWEET_JOB_FACEICON:
		PopWaitDialog();
		m_tweetPage.OnFaceIconJobDone(result);
		break;
	case TWEET_JOB_IMAGE:
		PopWaitDialog();
		m_tweetPage.OnImageJobDone(result);
		break;
	case TWEET_JOB_TWEET:
		m_waitDialog.Close();
		m_tweetPage.OnTweetJobDone(result);
		ClearTweetPending();
		break;
	default:
		break;
	}

	if (m_waitRefCount == 0 && !skipErrorDialog) {
		if (errorCb == NULL)
			errorCb = OnErrorDialogDismissed;
		m_errorDialog.Show(errorCb, this, 2, (SceInt16)jobId);
	}
}

void TwitterDialogApp::OnJobStart(void *userData, void *ctx)
{
	TwitterDialogApp *self = (TwitterDialogApp *)ctx;

	self->HandleJobStart((SceInt32)(intptr_t)userData);
}

int TwitterDialogApp::OnJobRun(void *userData, TwJobItem *job, void *ctx)
{
	TwitterDialogApp *self = (TwitterDialogApp *)ctx;

	return self->HandleJobRun((SceInt32)(intptr_t)userData, job);
}

void TwitterDialogApp::OnJobComplete(int result, void *userData, void *ctx)
{
	TwitterDialogApp *self = (TwitterDialogApp *)ctx;

	self->HandleJobComplete((SceInt32)(intptr_t)userData, result);
}

void TwitterDialogApp::OnJobCancel(int result, void *userData, void *ctx, bool force)
{
	(void)force;
	TwitterDialogApp *self = (TwitterDialogApp *)ctx;
	SceInt32 jobId = (SceInt32)(intptr_t)userData;

	if (!force && jobId == TWEET_JOB_TWEET && result != TW_ERROR_CANCELED &&
	    result != TW_ERROR_ABORTED) {
		self->m_tweetPage.OnTweetJobDone(result);
		self->m_waitDialog.Close();
		self->m_errorDialog.Show(OnErrorCloseToCancel, self, 2, TWEET_JOB_TWEET);
	}
}

void TwitterDialogApp::OnErrorCloseToCancel(int buttonId, void *userData)
{
	(void)buttonId;
	TwitterDialogApp *self = (TwitterDialogApp *)userData;

	if (self != NULL)
		self->FinishDialog(4);
}

void TwitterDialogApp::OnTokenErrorClose(int buttonId, void *userData)
{
	(void)buttonId;
	TwitterDialogApp *self = (TwitterDialogApp *)userData;

	if (self != NULL)
		self->FinishDialog(4);
}

void TwitterDialogApp::OnPermissionConfirmClosed(int buttonId, void *userData)
{
	TwitterDialogApp *self = (TwitterDialogApp *)userData;

	if (self == NULL)
		return;
	if (buttonId == 4)
		self->OnPermissionAccepted();
	else
		self->FinishDialog(1);
}

void TwitterDialogApp::OnWaitCancel(int buttonId, void *userData)
{
	(void)buttonId;
	TwitterDialogApp *self = (TwitterDialogApp *)userData;

	if (self != NULL)
		self->m_tweetPage.CancelAll(NULL, NULL, false);
}

void TwitterDialogApp::OnNotAllowedErrorClosed(int buttonId, void *userData)
{
	(void)buttonId;
	TwitterDialogApp *self = (TwitterDialogApp *)userData;

	if (self != NULL)
		self->FinishDialog(3);
}

__attribute__((noinline)) void TwitterDialogApp::OnErrorDialogDismissed(int buttonId,
									void *userData)
{
	(void)buttonId;
	(void)userData;
}
