/*
 * PmlViewController (ScePmlObservable): coordinates the active GUI views
 * (PmlListGui and PmlMessageDialog), stores open parameters / error state,
 * and delivers the selection result callback.
 */
#include "party_member_list_internal.h"

using namespace paf;

static const paf::math::v4 s_pmlViewDefaultTint(0.6f, 0.6f, 0.6f, 1.0f);

static PmlViewController *s_pmlViewController = NULL;

PmlViewController::PmlViewController(PmlObserver *observer,
				     PmlPartyLibWrapperInterface *partyLib)
	: PmlObservable("ScePmlObservable"),
	  m_observer(observer),
	  m_views(),
	  m_partyLib(partyLib),
	  m_errorCode(0),
	  m_errorMessage(""),
	  m_resultStatus(0),
	  m_openParam()
{
	s_pmlViewController = this;
	sce_paf_memset(&m_selectedNpId, 0, sizeof(m_selectedNpId));
}

PmlViewController::~PmlViewController()
{
}

/* OnCreate/OnDestroy: Sony's names for these two empty vtable slots are unknown;
 * these names are ours, not Sony's. */
void PmlViewController::OnCreate()
{
}

void PmlViewController::OnDestroy()
{
}

void PmlViewController::NotifyResult()
{
	if (m_openParam.callback == NULL)
		return;

	if (GetResultStatus() != 0) {
		m_openParam.callback(GetResultStatus(), GetErrorCode(),
				     NULL, m_openParam.userArg);
	} else if (m_openParam.selectMode == 0) {
		m_openParam.callback(GetResultStatus(), 0,
				     GetSelectedNpId(), m_openParam.userArg);
	} else if (m_openParam.selectMode == 1) {
		m_openParam.callback(GetResultStatus(), 0,
				     GetOpenParam().selection, m_openParam.userArg);
	}
}

SceInt32 PmlViewController::GetResultStatus()
{
	return m_resultStatus;
}

void PmlViewController::SetResultStatus(SceInt32 status)
{
	m_resultStatus = status;
}

const SceNpId *PmlViewController::GetSelectedNpId()
{
	return &m_selectedNpId;
}

void PmlViewController::SetSelectedNpId(const SceNpId *npId)
{
	sce_paf_memcpy(&m_selectedNpId, npId, sizeof(m_selectedNpId));
}

void PmlViewController::ShowList()
{
	PmlListGuiParam param;
	param.m_openParam = GetOpenParam();

	PmlListGui *gui = new PmlListGui(m_partyLib);
	if (gui != NULL) {
		gui->Attach(m_observer);
		PmlResult res = gui->Open(&param);
		res.GetCode();
		m_views.insert(pair<IDParam, PmlGuiComponent *>(
			IDParam(PML_RCO_PAGE_LIST), gui));
	}
}

void PmlViewController::HideList()
{
	map<IDParam, PmlGuiComponent *>::iterator it =
		m_views.find(IDParam(PML_RCO_PAGE_LIST));
	PmlGuiComponent *gui = it->second;
	if (gui != NULL) {
		m_views.erase(it);
		PmlResult res = gui->Close();
		res.GetCode();
		delete gui;
	}
}

void PmlViewController::UpdateList(SceInt32 flag)
{
	map<IDParam, PmlGuiComponent *>::iterator it =
		m_views.find(IDParam(PML_RCO_PAGE_LIST));
	if (it != m_views.end()) {
		PmlListGuiParam param;
		param.m_isUpdate = flag;
		it->second->Update(&param);
	}
}

void PmlViewController::ShowError(SceInt32 msgId, SceInt32 errorCode, const string &msg)
{
	PmlMessageDialogParam param;
	param.m_messageId = msgId;
	param.m_errorCode = errorCode;
	param.m_message = msg;

	PmlMessageDialog *dlg = new PmlMessageDialog();
	if (dlg != NULL) {
		dlg->Attach(m_observer);
		PmlResult res = dlg->Open(&param);
		res.GetCode();
		m_views.insert(pair<IDParam, PmlGuiComponent *>(
			IDParam(PML_RCO_DIALOG_ERROR), dlg));
	}
}

void PmlViewController::HideError()
{
	map<IDParam, PmlGuiComponent *>::iterator it =
		m_views.find(IDParam(PML_RCO_DIALOG_ERROR));
	PmlGuiComponent *dlg = it->second;
	if (dlg != NULL) {
		m_views.erase(it);
		PmlResult res = dlg->Close();
		res.GetCode();
		delete dlg;
	}
}

SceInt32 PmlViewController::GetErrorMessageId()
{
	return m_errorMessageId;
}

void PmlViewController::SetErrorMessageId(SceInt32 msgId)
{
	m_errorMessageId = msgId;
}

SceInt32 PmlViewController::GetErrorCode()
{
	return m_errorCode;
}

void PmlViewController::SetErrorCode(SceInt32 errorCode)
{
	m_errorCode = errorCode;
}

const string &PmlViewController::GetErrorMessage()
{
	return m_errorMessage;
}

void PmlViewController::SetErrorMessage(const string &msg)
{
	m_errorMessage = msg;
}

void PmlViewController::SetOpenParam(PmlOpenParam param)
{
	m_openParam = param;
}

PmlOpenParam PmlViewController::GetOpenParam()
{
	return m_openParam;
}

PmlOpenParam *PmlViewController::GetOpenParamPtr()
{
	return &m_openParam;
}
