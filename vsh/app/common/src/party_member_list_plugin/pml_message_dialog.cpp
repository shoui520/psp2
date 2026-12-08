/*
 * ScePmlMessageDialog & ScePmlMessageDialogCallbackObject: error message
 * dialog wrapper backed by SceCommonGuiDialog.
 */
#include "party_member_list_internal.h"

using namespace paf;

static const math::v4 s_pmlDialogDefaultTint(0.6f, 0.6f, 0.6f, 1.0f);

/* ---- PmlMessageDialogCallbackObject ---- */

__attribute__((noinline)) PmlMessageDialogCallbackObject::PmlMessageDialogCallbackObject(PmlObserver *observer)
	: PmlObservable("ScePmlMessageDialogCallbackObject"), m_observer(observer)
{
	Attach(observer);
}

PmlMessageDialogCallbackObject::~PmlMessageDialogCallbackObject()
{
	Detach(m_observer);
}

void PmlMessageDialogCallbackObject::operator()(SceInt32 value, SceInt32 button)
{
	switch (button) {
	case 2:
	case 4: {
		PmlEvent ev(PML_EVENT_DIALOG_NEGATIVE, value, -1);
		Notify(&ev);
		break;
	}
	case 3:
	case 5: {
		PmlEvent ev(PML_EVENT_DIALOG_POSITIVE, value, -1);
		Notify(&ev);
		break;
	}
	default:
		break;
	}
}

void PmlMessageDialogCallbackObject::operator()(CommonGuiMessageDialogParam *param)
{
	(void)param;
}

/* ---- PmlMessageDialog ---- */

PmlMessageDialog::PmlMessageDialog()
	: PmlGuiComponent("ScePmlMessageDialog"),
	  m_param(),
	  m_plugin(NULL),
	  m_dialogId(0),
	  m_text()
{
}

PmlMessageDialog::~PmlMessageDialog()
{
}

PmlResult PmlMessageDialog::OpenDialog()
{
	PmlResult res;
	PmlMessageDialogCallbackObject *cb = new PmlMessageDialogCallbackObject(this);
	if (cb != NULL && m_param.m_messageId == (SceInt32)PML_RCO_MSG_ERROR_DIALOG) {
		CommonGuiMessageDialogParam dlgParam;
		dlgParam.type = m_param.m_errorCode;
		dlgParam.defaultButton = 1;
		dlgParam.messageId = (SceUInt32)m_param.m_messageId;
		m_dialogId = SceCommonGuiDialog_A6422883(m_plugin, &dlgParam, cb, NULL);
	}
	return res;
}

PmlResult PmlMessageDialog::Open(PmlGuiParam *param)
{
	PmlResult res;
	PmlMessageDialogParam *msgParam = (PmlMessageDialogParam *)param;
	m_param.m_messageId = msgParam->m_messageId;
	m_param.m_errorCode = msgParam->m_errorCode;
	m_param.m_message = msgParam->m_message;

	m_plugin = Plugin::Find("party_memberlist_plugin");
	if (m_plugin != NULL)
		return OpenDialog();
	return res;
}

inline PmlResult PmlMessageDialog::CloseDialog()
{
	PmlResult res;
	SceCommonGuiDialog_BC311DC0(m_dialogId);
	return res;
}

PmlResult PmlMessageDialog::Close()
{
	PmlResult res;
	m_plugin = Plugin::Find("party_memberlist_plugin");
	if (m_plugin != NULL)
		return CloseDialog();
	return res;
}

PmlResult PmlMessageDialog::Update(PmlGuiParam *param)
{
	PmlResult res;
	PmlMessageDialogParam *msgParam = (PmlMessageDialogParam *)param;
	m_param.m_messageId = msgParam->m_messageId;
	m_param.m_errorCode = msgParam->m_errorCode;
	m_param.m_message = msgParam->m_message;
	return res;
}

void PmlMessageDialog::OnNotify(PmlEvent *event)
{
	event->GetEventId();
	Notify(event);
}
