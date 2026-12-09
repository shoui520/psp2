/*
 * SceNpGameCustomDataDlgImpl (vs0:sys/external/libcdlg_game_custom_data_impl.suprx):
 * DialogManager implementation.
 */
#include <stddef.h>
#include <scetypes.h>
#include "gcd_common.h"

namespace gcd_dlg {

DialogManager::DialogManager()
	: m_registered(false)
{
}

__attribute__((noinline)) DialogManager::~DialogManager()
{
}

void DialogManager::Register()
{
	if (!m_registered) {
		GetApp()->GetEventMgr().AddListener(this);
		m_registered = true;
	}
}

void DialogManager::Unregister()
{
	if (m_registered) {
		GetApp()->GetEventMgr().RemoveListener(this);
		m_registered = false;
	}
}

void DialogManager::CloseInternal(SceInt32 dialogType)
{
	if (m_current.Get() == NULL)
		return;
	if (dialogType != DIALOG_TYPE_ANY_B && dialogType != DIALOG_TYPE_ANY_A) {
		if (m_current->GetTypeId() != dialogType)
			return;
	}
	m_current->Close();
	m_current.Reset(NULL);
}

void DialogManager::OpenInternal(IntrusivePtr<DialogCtrlBase> ctrl,
				 IntrusivePtr<PageBase> owner)
{
	if (m_current.Get() != NULL) {
		m_current->Close();
		m_current.Reset(NULL);
	}
	m_current = ctrl;
	m_current->Open(owner.Get());
}

void DialogManager::OpenChecked(IntrusivePtr<DialogCtrlBase> ctrl,
				IntrusivePtr<PageBase> owner)
{
	if ((ctrl->GetTypeId() & 0x200) != 0)
		OpenInternal(ctrl, owner);
}

SceInt32 DialogManager::OnEvent(IntrusivePtr<DialogEvent> ev)
{
	switch (ev->m_id) {
	case EV_DIALOG_OPEN: {
		IntrusivePtr<PageBase> owner =
			GetApp()->GetPageMgr()->GetPage(static_cast<SceInt32>(ev->m_valueA));
		if (owner.Get() != NULL && ev->m_obj.Get() != NULL) {
			IntrusivePtr<DialogCtrlBase> ctrl(
				static_cast<DialogCtrlBase *>(ev->m_obj.Get()));
			OpenChecked(ctrl, owner);
		}
		return 1;
	}
	case EV_DIALOG_CLOSE:
		CloseInternal(static_cast<SceInt32>(ev->m_valueA));
		return 1;
	case EV_DIALOG_PROGRESS:
		if (m_current.Get() != NULL && m_current->GetTypeId() == DIALOG_TYPE_MSG) {
			static_cast<MsgDialogCtrl *>(m_current.Get())->SetProgress(
				static_cast<SceInt32>(ev->m_valueA));
		}
		return 1;
	default:
		return 0;
	}
}

void DialogManager::OpenDialog(IntrusivePtr<DialogCtrlBase> ctrl,
			       IntrusivePtr<PageBase> owner)
{
	if (GetApp()->IsMainThread()) {
		OpenChecked(ctrl, owner);
	} else {
		GetApp()->GetEventMgr().PostMain(
			EV_DIALOG_OPEN, owner->GetPageId(), 0,
			IntrusivePtr<RefObj>(ctrl.Get()));
	}
}

void DialogManager::CloseDialog(SceInt32 dialogType)
{
	if (GetApp()->IsMainThread())
		CloseInternal(dialogType);
	else
		GetApp()->GetEventMgr().PostMain(EV_DIALOG_CLOSE, dialogType);
}

} /* namespace gcd_dlg */
