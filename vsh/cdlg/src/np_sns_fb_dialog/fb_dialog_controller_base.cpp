/*
 * SceNpSnsFacebookDialogPlugin: FbDialogControllerBase implementation.
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <libkernel/libkernel.h>
#include <math/using_vectormath/v4.h>
#include <plugin.h>
#include "fb_dialog_plugin.h"
#include "fb_dialog_job.h"
#include "fb_dialog_view_mgr.h"
#include "fb_dialog_controller.h"

using namespace paf;

/* FbDialogControllerBase (vtable 0x81010FF8) */
FbDialogControllerBase::FbDialogControllerBase()
	: m_state(FB_STATE_IDLE), m_lastJobResult(0), m_lastSubResult(0), m_lastBindStep(0),
	  m_waitingForView(0)
{
}

FbDialogControllerBase::~FbDialogControllerBase()
{
}

void FbDialogControllerBase::SetState(int state)
{
	m_state = state;
}

int FbDialogControllerBase::Abort()
{
	m_aborting = 1;
	m_viewMgr->SetAborting();
	m_jobMgr->Abort();
	m_waitingForView = 0;

	switch (m_state) {
	case FB_STATE_IDLE:
	case FB_STATE_DONE:
	case FB_STATE_LOGIN:
	case FB_STATE_INPUT:
	case FB_STATE_CONFIRM_BIND:
	case FB_STATE_PERMISSION:
		m_viewMgr->CloseAll();
		m_state = FB_STATE_DONE;
		return 1;
	case FB_STATE_AUTH_CHECK:
	case FB_STATE_BIND:
	case FB_STATE_CHECK_PERMISSIONS:
	case FB_STATE_GET_ACCESS_TOKEN:
	case FB_STATE_ERROR:
	case FB_STATE_CHAT_RESTRICT:
	case FB_STATE_RETRY_AUTH:
	case FB_STATE_POST_FEED:
	case FB_STATE_POST_FEED_RETRY:
		return m_viewMgr->CloseAll();
	default:
		m_state = FB_STATE_DONE;
		return 1;
	}
}

int FbDialogControllerBase::WaitEnd()
{
	while (m_state != FB_STATE_DONE)
		sceKernelDelayThread(20000);
	return TermComponents();
}

int FbDialogControllerBase::OnFinishTrigger()
{
	return m_jobMgr->StartSyncBarrier();
}

int FbDialogControllerBase::SetDefaultBgColor()
{
	math::v4 color(74.0f / 255.0f, 73.0f / 255.0f, 86.0f / 255.0f, 1.0f);

	return m_viewMgr->SetBgColor(color);
}

int FbDialogControllerBase::ApplyBgColor(const FbPluginStartParam *param)
{
	if (param->hasBgColor != 0) {
		math::v4 color((float)param->bgColor.r / 255.0f, (float)param->bgColor.g / 255.0f,
			       (float)param->bgColor.b / 255.0f, (float)param->bgColor.a / 255.0f);

		return m_viewMgr->SetBgColor(color);
	}
	math::v4 color(74.0f / 255.0f, 73.0f / 255.0f, 86.0f / 255.0f, 1.0f);

	return m_viewMgr->SetBgColor(color);
}

int FbDialogControllerBase::OnUnexpectedState()
{
	m_state = FB_STATE_IDLE;
	OnFinishTrigger();
	return FB_DIALOG_ERROR_INVALID_STATE;
}

int FbDialogControllerBase::ShowRetryableError(int error, int isAuthFlow)
{
	switch (error) {
	case SNSFB_ERR_FB_14:
		if (isAuthFlow != 0)
			return m_viewMgr->ShowRetryAuth(error);
		return m_viewMgr->ShowRetryServer(error);
	case SNSFB_ERR_FB_15:
	case SNSFB_ERR_FB_16:
	case SNSFB_ERR_FB_17:
	case SNSFB_ERR_FB_18:
		return m_viewMgr->ShowRetryServer(error);
	default:
		return m_viewMgr->ShowError(error);
	}
}

void FbDialogControllerBase::SetWaitingFlag()
{
	m_waitingForView = 0;
}

int FbDialogControllerBase::ShowNotice(Plugin *plugin)
{
	m_viewMgr->AddView(new FbNoticeView(&m_eventBus, plugin));
	m_state = FB_STATE_NOTICE;
	m_viewMgr->ShowNotice((SceInt32)0x80106101);
	return 0;
}
