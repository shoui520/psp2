/*
 * Dialog controllers (DialogCtrlBase, ErrorDialogCtrl, MsgDialogCtrl)
 * and DialogManager for SceNpMessageDlgImplPlugin.
 */
#include <stddef.h>
#include <scetypes.h>
#include "psm_proxy_common.h"

namespace psm_proxy {

namespace {

template<typename T>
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

/* --- DialogCtrlBase --- */

DialogCtrlBase::DialogCtrlBase()
	: m_owner(NULL), m_activeOwner(NULL)
{
}

DialogCtrlBase::~DialogCtrlBase()
{
}

SceInt32 DialogCtrlBase::Open(PageBase *owner)
{
	m_owner = owner;
	return OpenImpl(owner);
}

SceInt32 DialogCtrlBase::Close()
{
	SceInt32 ret = CloseImpl();
	m_owner = NULL;
	return ret;
}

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
	GetApp()->GetEventBus().PostMain(EV_DIALOG_CLOSE, GetTypeId());

	switch (button) {
	case 0:
	case 3:
	case 5:
		if (m_cancelEvent != EV_NONE)
			GetApp()->GetEventBus().PostMain(m_cancelEvent, value);
		break;
	case 1:
	case 2:
	case 4:
		if (m_okEvent != EV_NONE)
			GetApp()->GetEventBus().PostMain(m_okEvent, value);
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
	  m_cancelEvent(cancelEvent)
{
}

MsgDialogCtrl::~MsgDialogCtrl()
{
}

SceInt32 MsgDialogCtrl::GetTypeId()
{
	return DIALOG_TYPE_MSG;
}

void MsgDialogCtrl::SetProgress(SceInt32 percent)
{
	if (m_dialogId == -1)
		return;
	paf::ui::Widget *w = SceCommonGuiDialog_8947FC23(m_dialogId, 18);
	if (w != NULL && w->IsInherit(paf::ui::ProgressBar::TypeName())) {
		paf::ui::ProgressBar *bar = static_cast<paf::ui::ProgressBar *>(w);
		bar->SetValue(static_cast<float>(percent), true, paf::ui::ProgressBar::BAR_FORE);
	}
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
			bar->SetMaxValue(100.0f);
			bar->SetMinValue(0.0f);
			bar->SetValue(0.0f, false, paf::ui::ProgressBar::BAR_FORE);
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

void MsgDialogCtrl::OnDialogButton(SceInt32 value, SceInt32 button)
{
	GetApp()->GetEventBus().PostMain(EV_DIALOG_CLOSE, GetTypeId());

	switch (button) {
	case 0:
	case 3:
	case 5:
		if (m_cancelEvent != EV_NONE)
			GetApp()->GetEventBus().PostMain(m_cancelEvent, value);
		break;
	case 1:
	case 2:
	case 4:
		if (m_okEvent != EV_NONE)
			GetApp()->GetEventBus().PostMain(m_okEvent, value);
		break;
	default:
		break;
	}
}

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
