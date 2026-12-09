/*
 * SceInvitationDlgImplPlugin (vs0:sys/external/libcdlg_invitation_impl.suprx):
 * MsgDialogCtrl (0x810241e0..0x810246b4).
 */
#include <stddef.h>
#include <scetypes.h>
#include "si_common.h"

namespace si_dlg {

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

} /* namespace si_dlg */
