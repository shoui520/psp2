/*
 * SceNpGameCustomDataDlgImpl (vs0:sys/external/libcdlg_game_custom_data_impl.suprx):
 * ErrorDialogCtrl, MsgDialogCtrl, and DialogManager implementations.
 */
#include <stddef.h>
#include <scetypes.h>
#include "gcd_common.h"

namespace gcd_dlg {

namespace {

template <typename T>
class MemberDialogHandler : public CommonGuiDialogHandler {
public:
	typedef void (T::*CallbackFunc)(SceInt32 value, SceInt32 button);

	MemberDialogHandler(T *obj, CallbackFunc fn)
		: m_obj(obj), m_fn(fn) {}
	virtual ~MemberDialogHandler() {}

	virtual void operator()(SceInt32 value, SceInt32 button)
	{
		if (m_obj != NULL && m_fn != NULL)
			(m_obj->*m_fn)(value, button);
	}

private:
	T *m_obj;
	CallbackFunc m_fn;
};

} /* anonymous namespace */

/* --- ErrorDialogCtrl --- */

ErrorDialogCtrl::ErrorDialogCtrl(SceInt32 errorCode, const paf::wstring &message,
				 SceInt32 okEvent, SceInt32 cancelEvent)
	: m_unusedId(0),
	  m_message(message),
	  m_errorCode(errorCode),
	  m_okEvent(okEvent),
	  m_cancelEvent(cancelEvent)
{
}

ErrorDialogCtrl::~ErrorDialogCtrl()
{
}

SceInt32 ErrorDialogCtrl::GetTypeId()
{
	return DIALOG_TYPE_ERROR;
}

SceInt32 ErrorDialogCtrl::OpenImpl(PageBase *owner)
{
	paf::Plugin *plugin = GetApp()->GetPlugin();
	m_activeOwner = owner;

	CommonGuiMessageDialogParam param;
	param.type = m_errorCode;
	param.title.format = m_message;
	param.modal = true;
	param.buttonCount = 0;
	param.defaultButton = 0;
	param.cancelButton = 0;

	CommonGuiDialogHandler *handler =
		new MemberDialogHandler<ErrorDialogCtrl>(this, &ErrorDialogCtrl::OnDialogButton);
	return SceCommonGuiDialog_A6422883(plugin, &param, handler, NULL);
}

SceInt32 ErrorDialogCtrl::CloseImpl()
{
	return 0;
}

void ErrorDialogCtrl::OnDialogButton(SceInt32 value, SceInt32 button)
{
	GetApp()->GetEventMgr().PostMain(EV_DIALOG_CLOSE, GetTypeId());

	switch (button) {
	case 0:
	case 3:
	case 5:
		if (m_cancelEvent != EV_NONE)
			GetApp()->GetEventMgr().PostMain(m_cancelEvent, value);
		break;
	case 1:
	case 2:
	case 4:
		if (m_okEvent != EV_NONE)
			GetApp()->GetEventMgr().PostMain(m_okEvent, value);
		break;
	default:
		break;
	}
}

/* --- MsgDialogCtrl --- */

MsgDialogCtrl::MsgDialogCtrl(SceUInt32 msgResId, CommonGuiDialogLayout layout,
			     SceInt32 okEvent, SceInt32 cancelEvent)
	: m_msgResId(msgResId),
	  m_layout(layout),
	  m_dialogId(-1),
	  m_reserved(0),
	  m_okEvent(okEvent),
	  m_cancelEvent(cancelEvent),
	  m_cancelShown(false)
{
}

MsgDialogCtrl::~MsgDialogCtrl()
{
}

SceInt32 MsgDialogCtrl::GetTypeId()
{
	return DIALOG_TYPE_MSG;
}

SceInt32 MsgDialogCtrl::OpenImpl(PageBase *owner)
{
	paf::Plugin *plugin = GetApp()->GetPlugin();
	m_activeOwner = owner;

	CommonGuiDialogHandler *handler =
		new MemberDialogHandler<MsgDialogCtrl>(this, &MsgDialogCtrl::OnDialogButton);

	paf::wstring heading;
	const wchar_t *msgText = plugin->GetString(paf::IDParam(m_msgResId));
	paf::wstring body(msgText != NULL ? msgText : L"");

	SceInt32 dialogId = SceCommonGuiDialog_FA31832E(plugin, heading, body, &m_layout, handler);
	if (dialogId >= 0) {
		m_dialogId = dialogId;
		paf::ui::Widget *w = SceCommonGuiDialog_8947FC23(m_dialogId, 18);
		if (w != NULL && w->IsInherit(paf::ui::ProgressBar::TypeName())) {
			paf::ui::ProgressBar *bar = static_cast<paf::ui::ProgressBar *>(w);
			bar->SetMaxValue(100);
			bar->SetMinValue(0);
			bar->SetBarAnim(300.0f, true);
		}
		paf::ui::Widget *cancelBtn = SceCommonGuiDialog_8947FC23(m_dialogId, 12);
		if (cancelBtn != NULL) {
			cancelBtn->Hide(0xff, NULL, NULL, 0.0f);
			m_cancelShown = false;
		}
	}
	return dialogId;
}

SceInt32 MsgDialogCtrl::CloseImpl()
{
	if (m_dialogId != -1) {
		SceCommonGuiDialog_BC311DC0(m_dialogId);
		m_dialogId = -1;
	}
	return 0;
}

void MsgDialogCtrl::SetProgress(SceInt32 percent)
{
	if (m_dialogId == -1)
		return;
	paf::ui::Widget *w = SceCommonGuiDialog_8947FC23(m_dialogId, 18);
	if (w != NULL && w->IsInherit(paf::ui::ProgressBar::TypeName())) {
		paf::ui::ProgressBar *bar = static_cast<paf::ui::ProgressBar *>(w);
		bar->SetValue(percent, true, paf::ui::ProgressBar::BAR_FORE);
	}
	if (!m_cancelShown) {
		paf::ui::Widget *cancelBtn = SceCommonGuiDialog_8947FC23(m_dialogId, 12);
		if (cancelBtn != NULL) {
			cancelBtn->Show(0xff, NULL, NULL, 0.0f);
			m_cancelShown = true;
		}
	}
}

void MsgDialogCtrl::OnDialogButton(SceInt32 value, SceInt32 button)
{
	GetApp()->GetEventMgr().PostMain(EV_DIALOG_CLOSE, GetTypeId());

	switch (button) {
	case 0:
	case 3:
	case 5:
		if (m_cancelEvent != EV_NONE)
			GetApp()->GetEventMgr().PostMain(m_cancelEvent, value);
		break;
	case 1:
	case 2:
	case 4:
		if (m_okEvent != EV_NONE)
			GetApp()->GetEventMgr().PostMain(m_okEvent, value);
		break;
	default:
		break;
	}
}

/* --- DialogManager --- */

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
