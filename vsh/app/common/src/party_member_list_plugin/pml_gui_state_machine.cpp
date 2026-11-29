/*
 * PmlGuiController: top-level controller bridging plugin lifecycle/open calls,
 * the SMC GUI state machine, and main-thread event dispatching.
 */
#include "party_member_list_internal.h"

using namespace paf;
using namespace paf::common;
using namespace paf::ui;

static const paf::math::v4 s_pmlGuiDefaultTint(0.6f, 0.6f, 0.6f, 1.0f);

PmlGuiController::PmlGuiController()
	: m_view(NULL), m_fsm(NULL), m_resultSelection(NULL), m_inputSelection(NULL)
{
}

PmlGuiController::~PmlGuiController()
{
}

PmlResult PmlGuiController::Initialize()
{
	PmlResult res;
	PmlPartyLibWrapperInterface *partyLib = PmlPartyLibWrapperInterface::GetInstance();
	partyLib->Attach(this);
	res = partyLib->Initialize();
	res.GetCode();

	m_view = new PmlViewController(this, PmlPartyLibWrapperInterface::GetInstance());
	if (m_view != NULL)
		m_view->Attach(this);

	m_fsm = new PmlGuiStateMachineContext(*m_view);
	if (m_fsm != NULL)
		m_fsm->SetDebugFlag(false);

	PmlAvatarQueue::Create();
	return res;
}

PmlResult PmlGuiController::Finalize()
{
	PmlResult res;
	PmlAvatarQueue::Destroy();
	WaitEmpty();

	if (m_fsm != NULL) {
		delete m_fsm;
		m_fsm = NULL;
	}
	if (m_view != NULL) {
		m_view->Detach(this);
		delete m_view;
		m_view = NULL;
	}
	if (m_resultSelection != NULL) {
		if (m_resultSelection->entries != NULL) {
			delete[] m_resultSelection->entries;
			m_resultSelection->entries = NULL;
		}
		delete m_resultSelection;
		m_resultSelection = NULL;
	}
	if (m_inputSelection != NULL) {
		if (m_inputSelection->entries != NULL) {
			delete[] m_inputSelection->entries;
			m_inputSelection->entries = NULL;
		}
		delete m_inputSelection;
		m_inputSelection = NULL;
	}

	PmlPartyLibWrapperInterface *partyLib = PmlPartyLibWrapperInterface::GetInstance();
	res = partyLib->Finalize();
	res.GetCode();
	partyLib->Detach(this);
	return res;
}

PmlResult PmlGuiController::Open(PmlOpenParam *param)
{
	PmlResult res;
	PmlPluginPageBase::OpenPlugin();

	m_param = *param;
	if (param->selectMode == 1) {
		m_resultSelection = new PmlSelectionData();
		if (m_resultSelection != NULL) {
			sce_paf_memset(m_resultSelection, 0, sizeof(PmlSelectionData));
			m_resultSelection->entries = new PmlSelectionEntry[7];
		}

		m_inputSelection = new PmlSelectionData();
		if (m_inputSelection != NULL) {
			*m_inputSelection = *param->selection;
			m_inputSelection->entries =
				new PmlSelectionEntry[param->selection->num];
			for (SceUInt32 i = 0; i < param->selection->num; ++i) {
				sce_paf_memcpy(&m_inputSelection->entries[i],
					       &param->selection->entries[i],
					       sizeof(PmlSelectionEntry));
			}
			m_param.selection = m_inputSelection;
		}
	}

	if (m_param.parentWidget != NULL) {
		m_param.parentWidget->Show(0xFF, NULL, NULL, 0.0f);
		ScePafCommon_6CF3A3C8(0.0f, m_param.parentWidget,
				      transition::Type_SlideFromBottom4, true, false);
	}

	if (m_view != NULL && m_fsm != NULL) {
		m_view->SetOpenParam(m_param);
		if ((SceUInt32)m_param.selectMode <= 1U)
			m_fsm->WakeUpList();
	}
	return res;
}

PmlResult PmlGuiController::Close()
{
	PmlResult res;
	PmlPluginPageBase::ClosePlugin();
	if (m_param.parentWidget != NULL) {
		ScePafCommon_B48C9BDC(0.0f, m_param.parentWidget,
				      transition::Type_SlideFromBottom4, false, false);
	}
	return res;
}

void PmlGuiController::OnNotify(PmlEvent *event)
{
	event->GetEventId();
	PostEvent(event);
}

__attribute__((noinline)) void PmlGuiController::HandleError(PmlEvent *event)
{
	if (m_fsm != NULL) {
		string emptyMsg("");
		m_fsm->ErrorOccured((SceInt32)PML_RCO_MSG_ERROR_DIALOG,
				    event->GetErrorCode(), emptyMsg);
	}
}

void PmlGuiController::HandleMultiSelect(PmlEvent *event)
{
	if (m_fsm == NULL)
		return;

	PmlTypedEvent<PmlMemberList> *typed = (PmlTypedEvent<PmlMemberList> *)event;
	PmlMemberList listCopy(*typed->GetDataPtr());

	m_param.selection = m_resultSelection;
	SceUInt32 selectedCount = 0;
	for (size_t i = 0; i < listCopy.m_members.size(); ++i) {
		if (listCopy.m_members[i].IsSelected() != 0) {
			sce_paf_memcpy(&m_param.selection->entries[selectedCount].npId,
				       listCopy.m_members[i].GetNpId(),
				       sizeof(SceNpId));
			++selectedCount;
		}
	}
	m_param.selection->num = selectedCount;
	m_view->SetOpenParam(m_param);
	m_fsm->ListSelect(NULL);
}

void PmlGuiController::HandleSingleSelect(PmlEvent *event)
{
	if (m_fsm == NULL)
		return;

	PmlTypedEvent<PmlMemberInfo> *typed = (PmlTypedEvent<PmlMemberInfo> *)event;
	PmlMemberInfo member(*typed->GetDataPtr());
	m_fsm->ListSelect(member.GetNpId());
}

void PmlGuiController::OnMainThreadEvent(PmlEvent *event)
{
	SceInt32 eventId = event->GetEventId();
	switch (eventId) {
	case PML_EVENT_ABORT:
		if (m_fsm != NULL)
			m_fsm->Abort();
		break;
	case PML_EVENT_LIST_QUIT:
		if (m_fsm != NULL)
			m_fsm->ListQuite();
		break;
	case PML_EVENT_SINGLE_SELECT:
		HandleSingleSelect(event);
		break;
	case PML_EVENT_DIALOG_POSITIVE:
	case PML_EVENT_DIALOG_NEGATIVE:
		if (m_fsm != NULL)
			m_fsm->Entered();
		break;
	case PML_EVENT_ERROR_OCCURRED:
		HandleError(event);
		break;
	case PML_EVENT_MULTI_SELECT:
		HandleMultiSelect(event);
		break;
	case PML_EVENT_UPDATE_LIST:
		if (m_fsm != NULL)
			m_fsm->UpdateList();
		break;
	default:
		break;
	}
}
