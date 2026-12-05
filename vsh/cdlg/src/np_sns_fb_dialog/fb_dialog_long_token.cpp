/*
 * SceNpSnsFacebookDialogPlugin: FbLongAccessTokenController.
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <plugin.h>
#include "fb_dialog_plugin.h"
#include "fb_dialog_job.h"
#include "fb_dialog_view_mgr.h"
#include "fb_dialog_controller.h"

using namespace paf;

FbLongAccessTokenController::FbLongAccessTokenController()
{
}

FbLongAccessTokenController::~FbLongAccessTokenController()
{
}

int FbLongAccessTokenController::Start(const FbPluginStartParam *param, Plugin *plugin,
				       FbDialogFinishCallback cb)
{
	if (m_state != FB_STATE_IDLE)
		return FB_DIALOG_ERROR_INVALID_STATE;
	m_finishCallback = cb;
	int ret = InitComponents(plugin);

	if (ret < 0)
		return ret;

	m_viewMgr->AddView(CreateFbBgView(&m_eventBus, plugin));
	m_viewMgr->AddView(CreateFbInputLongView(&m_eventBus, plugin));
	m_viewMgr->AddView(CreateFbWaitView(&m_eventBus, plugin));
	m_viewMgr->AddView(CreateFbErrorView(&m_eventBus, plugin));
	m_viewMgr->AddView(CreateFbChatRestrictView(&m_eventBus, plugin));
	m_viewMgr->AddView(CreateFbFeedConfirmView(&m_eventBus, plugin));
	m_viewMgr->AddView(CreateFbRetryAuthView(&m_eventBus, plugin));
	m_viewMgr->AddView(CreateFbRetryServerView(&m_eventBus, plugin));
	m_viewMgr->m_useLongInput = 1;

	ret = ApplyBgColor(param);
	if (ret < 0)
		return ret;

	int hasEmail = 0;

	ret = FbGetAccountEmail(&hasEmail, &m_account, 0);
	if (ret < 0)
		return ret;
	m_account.reserved = hasEmail;

	ret = m_jobMgr->StartAuthCheck();
	if (ret < 0)
		return ret;
	m_waitingForView = 0;
	ret = m_viewMgr->ShowWait();
	if (ret < 0)
		return ret;
	SetState(FB_STATE_AUTH_CHECK);
	return ret;
}

int FbLongAccessTokenController::OnWaitClosed()
{
	if (m_state != FB_STATE_AUTH_CHECK && m_state != FB_STATE_BIND)
		return OnUnexpectedState();
	m_waitingForView = 0;
	return OnWaitStep();
}

int FbLongAccessTokenController::OnRetryAuthClosed(int step)
{
	if (m_state != FB_STATE_RETRY_AUTH)
		return OnUnexpectedState();
	if (m_aborting != 0) {
		SetState(FB_STATE_DONE);
		return 0;
	}
	m_viewMgr->CheckTopDismissed();
	if (step == 4) {
		SetState(FB_STATE_INPUT);
		return m_viewMgr->ShowInput(&m_account, m_password);
	}
	SetState(FB_STATE_IDLE);
	return OnFinishTrigger();
}

int FbLongAccessTokenController::OnJobAuthCheckDone(int result, int signedIn, int chatAllowed)
{
	if (m_state != FB_STATE_AUTH_CHECK)
		return OnUnexpectedState();
	m_lastJobResult = result;
	m_signedIn = signedIn;
	m_chatAllowed = chatAllowed;
	m_viewMgr->CloseTop();
	return OnWaitStep();
}

int FbLongAccessTokenController::OnJobBindDone(int result, int step)
{
	if (m_state != FB_STATE_BIND)
		return OnUnexpectedState();
	m_lastJobResult = result;
	m_lastBindStep = step;
	m_viewMgr->CloseTop();
	return OnWaitStep();
}

void FbLongAccessTokenController::SetWaitingFlag()
{
	m_waitingForView = 0;
}

int FbLongAccessTokenController::OnWaitStep()
{
	if (m_jobMgr->m_busy != 0)
		return 0;
	if (m_viewMgr->IsWaitOpen() != 0) {
		if (m_waitingForView != 0) {
			m_waitingForView = 0;
			m_viewMgr->CloseTop();
		}
		return 0;
	}
	if (m_aborting != 0) {
		SetState(FB_STATE_DONE);
		return 0;
	}
	if (m_result == 1) {
		if (m_state == FB_STATE_BIND && m_account.reserved == 0)
			FbInitService(0);
		if (m_state != FB_STATE_AUTH_CHECK && m_state != FB_STATE_BIND)
			return OnUnexpectedState();
		m_result = 1;
		SetState(FB_STATE_IDLE);
		return OnFinishTrigger();
	}
	if (m_state == FB_STATE_AUTH_CHECK)
		return HandleAuthCheck(m_lastJobResult, m_signedIn, m_chatAllowed);
	if (m_state == FB_STATE_BIND)
		return HandleBind(m_lastJobResult, m_lastBindStep);
	return OnUnexpectedState();
}

int FbLongAccessTokenController::HandleAuthCheck(int result, int signedIn, int chatAllowed)
{
	int hasEmail = 0;
	int hasProfile = 0;

	if (m_state != FB_STATE_AUTH_CHECK)
		return OnUnexpectedState();
	if (result >= 0) {
		if (signedIn == 0) {
			m_internalResult = result;
			m_result = (SceInt32)0x80106104;
			SetState(FB_STATE_ERROR);
			return m_viewMgr->ShowError(m_result);
		}
		if (chatAllowed == 0) {
			SetState(FB_STATE_CHAT_RESTRICT);
			return m_viewMgr->ShowChatRestrict(result);
		}
		result = FbGetAccountEmail(&hasEmail, &m_account, 0);
		if (result >= 0) {
			if (hasEmail == 0) {
				SetState(FB_STATE_INPUT);
				return m_viewMgr->ShowInput(NULL, NULL);
			}
			result = FbGetUserProfile(&m_account, &hasProfile, &m_profile, 0);
			if (result >= 0) {
				if (hasProfile != 0) {
					SetState(FB_STATE_BIND);
					m_autoBind = 1;
					m_jobMgr->StartBind(3, NULL, NULL, 0);
					return m_viewMgr->ShowWait();
				}
				SetState(FB_STATE_INPUT);
				return m_viewMgr->ShowInput(&m_account, NULL);
			}
		}
	}
	SetState(FB_STATE_ERROR);
	m_viewMgr->ShowError(result);
	return result;
}

int FbLongAccessTokenController::HandleBind(int result, int step)
{
	if (m_state != FB_STATE_BIND)
		return OnUnexpectedState();
	if (result == SNSFB_ERR_AUTH_09 || result == SNSFB_ERR_AUTH_0A ||
	    result == SNSFB_ERR_ACCOUNT_NOT_BOUND) {
		if (m_autoBind != 0) {
			SetState(FB_STATE_INPUT);
			return m_viewMgr->ShowInput(&m_account, NULL);
		}
		SetState(FB_STATE_RETRY_AUTH);
		return m_viewMgr->ShowFeedConfirm(result, step);
	}
	if (FbIsRetryableError(result) != 0) {
		SetState(FB_STATE_ERROR);
		return ShowRetryableError(result, 1);
	}
	if (result >= 0) {
		if (m_account.reserved == 0)
			FbTermService(0);
		m_viewMgr->CloseTop();
		m_result = 0;
		SetState(FB_STATE_IDLE);
		return OnFinishTrigger();
	}
	SetState(FB_STATE_ERROR);
	m_viewMgr->ShowError(result);
	return result;
}
