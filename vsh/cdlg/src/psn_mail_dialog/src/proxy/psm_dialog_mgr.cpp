/*
 * DialogManager implementation for SceNpMessageDlgImplPlugin.
 */
#include <stddef.h>
#include <scetypes.h>
#include "psm_proxy_common.h"

namespace psm_proxy {

/* --- DialogManager --- */

DialogManager::DialogManager()
{
}

DialogManager::~DialogManager()
{
}

void DialogManager::Register()
{
	GetApp()->GetEventBus().AddListener(this);
}

void DialogManager::Unregister()
{
	GetApp()->GetEventBus().RemoveListener(this);
}

void DialogManager::CloseInternal(SceInt32 dialogType)
{
	if (!m_current)
		return;
	if (dialogType != DIALOG_TYPE_ANY_B && dialogType != DIALOG_TYPE_ANY_A) {
		if (m_current->GetTypeId() != dialogType)
			return;
	}
	m_current->Close();
	m_current.Reset(NULL);
}

void DialogManager::OpenInternal(msg_api::IntrusivePtr<DialogCtrlBase> ctrl,
				 msg_api::IntrusivePtr<PageBase> owner)
{
	if (m_current) {
		m_current->Close();
		m_current.Reset(NULL);
	}
	m_current = ctrl;
	m_current->Open(owner.Get());
}

void DialogManager::OpenChecked(msg_api::IntrusivePtr<DialogCtrlBase> ctrl,
				msg_api::IntrusivePtr<PageBase> owner)
{
	if ((ctrl->GetTypeId() & 0x200) != 0)
		OpenInternal(ctrl, owner);
}

SceInt32 DialogManager::OnEvent(msg_api::IntrusivePtr<DialogEvent> ev)
{
	switch (ev->m_id) {
	case EV_DIALOG_OPEN: {
		msg_api::IntrusivePtr<PageBase> owner =
			GetApp()->GetPageMgr()->GetPage(static_cast<SceInt32>(ev->m_valueA));
		if (owner && ev->m_obj) {
			msg_api::IntrusivePtr<DialogCtrlBase> ctrl(
				static_cast<DialogCtrlBase *>(ev->m_obj.Get()));
			OpenChecked(ctrl, owner);
		}
		return 1;
	}
	case EV_DIALOG_CLOSE:
		CloseInternal(static_cast<SceInt32>(ev->m_valueA));
		return 1;
	case EV_DIALOG_PROGRESS:
		if (m_current && m_current->GetTypeId() == DIALOG_TYPE_MSG) {
			static_cast<MsgDialogCtrl *>(m_current.Get())->SetProgress(
				static_cast<SceInt32>(ev->m_valueA));
		}
		return 1;
	default:
		return 0;
	}
}

void DialogManager::OpenDialog(msg_api::IntrusivePtr<DialogCtrlBase> ctrl,
			       msg_api::IntrusivePtr<PageBase> owner)
{
	if (GetApp()->IsMainThread()) {
		OpenChecked(ctrl, owner);
	} else {
		GetApp()->GetEventBus().PostMain(
			EV_DIALOG_OPEN, owner->GetPageId(), 0,
			msg_api::IntrusivePtr<msg_api::RefObj>(ctrl.Get()));
	}
}

void DialogManager::CloseDialog(SceInt32 dialogType)
{
	if (GetApp()->IsMainThread())
		CloseInternal(dialogType);
	else
		GetApp()->GetEventBus().PostMain(EV_DIALOG_CLOSE, dialogType);
}

} /* namespace psm_proxy */
