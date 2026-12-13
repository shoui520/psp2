#include "osk_common.h"
#include "osk_key_tables.h"
#include "ime_ui.h"
#include "ime_resource.h"
#include "ime_candidate_widget.h"
#include <wchar.h>

extern "C" SceUInt32 vshSblAimgrIsDolce(void);

OskKoreanUi::OskKoreanUi()
	: m_subMode(0), m_hangulLowerPanel(NULL), m_hangulUpperPanel(NULL),
	  m_latinLowerPanel(NULL), m_latinUpperPanel(NULL),
	  m_numberOverlay(NULL), m_keyHandler(NULL)
{
	m_shift.state = 0;
	m_shift.autoCapsEnabled = false;
}

OskKoreanUi::~OskKoreanUi()
{
}

void OskKoreanUi::UpdatePanelAndShiftVisuals()
{
	if (!m_numberOverlay->m_active) {
		ImeUnitPanel *panel = NULL;
		if (m_shift.state != 0)
			panel = (m_subMode == 1) ? m_latinUpperPanel : m_hangulUpperPanel;
		else
			panel = (m_subMode == 1) ? m_latinLowerPanel : m_hangulLowerPanel;
		SwitchPanel(panel);
	}

	uint32_t shiftTexId;
	if (m_shift.state == 5)
		shiftTexId = 0x3C7F7530u;
	else if (m_shift.state != 0)
		shiftTexId = 0xE19358AFu;
	else
		shiftTexId = 0x9CF06C18u;

	paf::intrusive_ptr<paf::graph::Surface> surf =
		ImeResource::GetInstance()->GetTexture(shiftTexId);
	ImeSetPanelButtonTex(m_panel, 65538, surf);
}

void OskKoreanUi::StartPrediction()
{
	ImeEnqueuePredictionJob(this, m_keyHandler);
}

void OskKoreanUi::OnFocusEnable()
{
	ImeBackendCreateParam param;
	param.backendId = 14;
	param.framework = m_framework;
	param.mode = 4;
	m_keyHandler = ImeCreateUnitKeyHandler(&param);
}

void OskKoreanUi::OnFocusDisable()
{
	if (m_keyHandler != NULL) {
		ImeDestroyUnitKeyHandler(m_keyHandler);
		m_keyHandler = NULL;
	}
}

void OskKoreanUi::OnActivate()
{
	SceUInt32 inputType = m_framework->GetInputType();
	ImeGetCandidateView()->SetCandidateListener(this);

	if (inputType == 4 || inputType == 5 || m_framework->QueryState(5) != 0) {
		m_subMode = 1;
		if (m_keyHandler != NULL)
			m_keyHandler->SetAutoCaps(true);
	} else {
		m_subMode = 0;
		if (m_keyHandler != NULL)
			m_keyHandler->SetAutoCaps(false);
	}

	m_shift.state = 0;
	UpdatePanelAndShiftVisuals();
	m_numberOverlay->CloseOverlay();
}

void OskKoreanUi::OnDeactivate()
{
	ImeGetCandidateView()->SetCandidateListener(NULL);
}

int OskKoreanUi::GetLanguageName(uint16_t *buf, int maxLen)
{
	const wchar_t *name = ImeResource::GetInstance()->GetString(0xE8B1B5D7u);
	sce_paf_wcsncpy(reinterpret_cast<wchar_t *>(buf), name, maxLen);
	buf[maxLen - 1] = 0;
	return 2 * (maxLen - 1);
}

void OskKoreanUi::OnOpen()
{
	ImeCandidateView *cand = ImeGetCandidateView();
	if (m_subMode != 1) {
		if (m_framework->GetPreedit()->IsEmpty() && !m_numberOverlay->m_active) {
			m_keyHandler->OnCaretMoved();
			cand->ClearEntries();
		}
		m_keyHandler->OnCaretChanged(m_framework->GetPreeditCaret());
	}
}

void OskKoreanUi::OnPreeditSubmitted()
{
	m_keyHandler->OnClear();
	ImeGetCandidateView()->ClearEntries();
}

int OskKoreanUi::Prepare()
{
	if (m_framework->QueryState(2) != 0) {
		m_hangulLowerPanel = ImeAddLayeredPanel(
			this, this, &g_oskKoreanLowerTable, &g_oskKrRightSingleLowerTable, 7);
		m_hangulUpperPanel = ImeAddLayeredPanel(
			this, this, &g_oskKoreanUpperTable, &g_oskKrRightSingleUpperTable, 7);
		m_latinLowerPanel = ImeAddLayeredPanel(
			this, this, &g_oskQwertyLowerTable, &g_oskKrRightLatinSingleLowerTable, 0);
		m_latinUpperPanel = ImeAddLayeredPanel(
			this, this, &g_oskQwertyUpperTable, &g_oskKrRightLatinSingleUpperTable, 0);
	} else {
		m_hangulLowerPanel = ImeAddLayeredPanel(
			this, this, &g_oskKoreanLowerTable, &g_oskKrRightLowerTable, 7);
		m_hangulUpperPanel = ImeAddLayeredPanel(
			this, this, &g_oskKoreanUpperTable, &g_oskKrRightUpperTable, 7);
		m_latinLowerPanel = ImeAddLayeredPanel(
			this, this, &g_oskQwertyLowerTable, &g_oskKrRightLatinLowerTable, 0);
		m_latinUpperPanel = ImeAddLayeredPanel(
			this, this, &g_oskQwertyUpperTable, &g_oskKrRightLatinUpperTable, 0);
	}

	ImeSetPanelKeyFilter(m_hangulLowerPanel, this);
	ImeSetPanelKeyFilter(m_latinLowerPanel, this);
	ImeSetPanelKeyFilter(m_latinUpperPanel, this);

	SceUInt32 inputType = m_framework->GetInputType();
	if (inputType == 4 || inputType == 5 || m_framework->QueryState(5) != 0)
		m_subMode = 1;

	m_numberOverlay = new (ImeGetHeap()) ImeNumberOverlayPanel(
		this, this, m_lang.GetLanguageId());
	m_shift.state = 0;
	UpdatePanelAndShiftVisuals();
	return 0;
}

void OskKoreanUi::Release()
{
	SwitchPanel(NULL);
	ImeUnitPanel *panels[4] = {
		m_hangulLowerPanel, m_hangulUpperPanel,
		m_latinLowerPanel, m_latinUpperPanel,
	};
	for (int i = 0; i < 4; ++i) {
		if (panels[i] != NULL)
			delete panels[i];
	}
	if (m_numberOverlay != NULL)
		delete m_numberOverlay;

	m_hangulLowerPanel = NULL;
	m_hangulUpperPanel = NULL;
	m_latinLowerPanel = NULL;
	m_latinUpperPanel = NULL;
	m_numberOverlay = NULL;
}

void OskKoreanUi::OnCandidateDecided(int index, const ImeCandidateEntry *entry)
{
	(void)index;
	ImeCandidateView *cand = ImeGetCandidateView();
	m_keyHandler->SelectCandidate(entry);
	if (m_keyHandler->IsPredictionReady()) {
		cand->ShowCandidates();
		StartPrediction();
	}
}

void OskKoreanUi::UpdateCandidateLayout(int mode)
{
	if (mode == 1 && m_numberOverlay->m_active) {
		m_numberOverlay->Toggle(0xBC3B3817u);
		m_shift.state = 0;
		m_shift.UpdateAutoCaps(m_framework->GetVisible());
		UpdatePanelAndShiftVisuals();
	}
	ImeUnitUi::UpdateCandidateLayout(mode);
}

void OskKoreanUi::OnKeyPress(const ImeUnitEvent *ev)
{
	int code = static_cast<int>(ev->type);
	if (code > 65545) {
		switch (code) {
		case 65586:
			if (!m_framework->GetPreedit()->IsEmpty())
				m_keyHandler->OnSubmit();
			else
				m_keyHandler->OnDeleteToStart();
			break;
		case 65588:
			m_keyHandler->OnCaretMove(1);
			break;
		case 65589:
			m_keyHandler->OnCaretMove(0);
			break;
		case 65590:
			m_keyHandler->OnCaretMove(2);
			break;
		case 65591:
			m_keyHandler->OnCaretMove(3);
			break;
		case 65594:
			m_keyHandler->OnDelete();
			break;
		default:
			break;
		}
		return;
	}

	if (code > 0x10000) {
		switch (code) {
		case 65537:
			m_keyHandler->OnBackspace();
			break;
		case 65538:
			m_shift.CycleShift();
			UpdatePanelAndShiftVisuals();
			break;
		case 65544:
			m_keyHandler->OnCaretMove(0);
			break;
		case 65545:
			m_keyHandler->OnCaretMove(1);
			break;
		default:
			break;
		}
	}
}

inline OskKoreanUi::ReleaseAction OskKoreanUi::DispatchKeyRelease(const ImeUnitEvent *ev, ImeCandidateView *cand)
{
	int code = static_cast<int>(ev->type);

	if (code > 65607) {
		if (code == 65609 || code == 66049) {
			if (ImeHasPanelButtonCode(m_panel, 66049)) {
				m_keyHandler->SetAutoCaps(true);
				cand->ClearEntries();
				m_subMode = 1;
				m_shift.state = 0;
				UpdatePanelAndShiftVisuals();
				return UpdatePrediction;
			}
		}
		if (code == 66561 || code == 65610 || code == 65609 || code == 66049) {
			if (ImeHasPanelButtonCode(m_panel, 66561)) {
				m_keyHandler->SetAutoCaps(false);
				m_subMode = 0;
				m_shift.state = 0;
				UpdatePanelAndShiftVisuals();
				return UpdatePrediction;
			}
			return Done;
		}
		if (code != 65608)
			return InsertCharacter;

		m_keyHandler->OnKeyChar(' ');
		if (!m_numberOverlay->m_active && m_keyHandler->IsPredictionReady())
			StartPrediction();
		m_shift.ConsumeAfterChar(' ');
		UpdatePanelAndShiftVisuals();
		return UpdatePrediction;
	}

	if (code > 65545) {
		if (code == 65586) {
			if (m_framework->GetPreedit()->IsEmpty()) {
				m_framework->SetActiveCandidateList(1)->Reset();
			}
			return UpdatePrediction;
		}
		if (code == 65594) {
			m_keyHandler->OnClear();
			return UpdatePrediction;
		}
		return InsertCharacter;
	}

	if (code == ' ') {
		m_keyHandler->OnKeyChar(' ');
		if (!m_numberOverlay->m_active && m_keyHandler->IsPredictionReady())
			StartPrediction();
		m_shift.ConsumeAfterChar(' ');
		UpdatePanelAndShiftVisuals();
		return UpdatePrediction;
	}

	if (code > 0x10000) {
		switch (code) {
		case 65537:
			if (m_framework->GetPreedit()->IsEmpty())
				m_framework->SetActiveCandidateList(1)->Reset();
			return UpdatePrediction;
		case 65538:
			m_shift.UpdateOnLock();
			UpdatePanelAndShiftVisuals();
			return Done;
		case 65539:
			m_keyHandler->OnSubmit();
			return UpdatePrediction;
		case 65540:
			m_keyHandler->OnAbort();
			return UpdatePrediction;
		case 65541:
			if (ImeHasPanelButtonCode(m_panel, 66049)) {
				m_keyHandler->SetAutoCaps(true);
				cand->ClearEntries();
				m_subMode = 1;
				m_shift.state = 0;
				UpdatePanelAndShiftVisuals();
				return UpdatePrediction;
			}
			if (ImeHasPanelButtonCode(m_panel, 66561)) {
				m_keyHandler->SetAutoCaps(false);
				m_subMode = 0;
				m_shift.state = 0;
				UpdatePanelAndShiftVisuals();
				return UpdatePrediction;
			}
			return Done;
		case 65542:
			if (ev->state == 2 && m_framework->GetPreedit()->IsEmpty()) {
				m_framework->CommitCurrent();
				return Done;
			}
			if (ev->state == 2 && !m_framework->GetPreedit()->IsEmpty() &&
			    m_framework->QueryState(0) != 0) {
				m_keyHandler->OnSubmit();
				return Done;
			}
			m_keyHandler->OnEnterKey();
			if (m_numberOverlay->m_active)
				return UpdatePrediction;
			if (!m_keyHandler->IsPredictionReady()) {
				m_framework->SetActiveCandidateList(1)->Reset();
				return UpdatePrediction;
			}
			StartPrediction();
			break;
		case 65543:
			m_numberOverlay->SetMode(1);
			m_numberOverlay->Toggle(0xAEF6B643u);
			m_shift.state = m_framework->GetVisible() ? 1 : 0;
			m_shift.state = 0;
			UpdatePanelAndShiftVisuals();
			if (m_numberOverlay->m_active) {
				if (!m_framework->GetPreedit()->IsEmpty())
					m_framework->SetActiveCandidateList(1)->Reset();
			} else if (m_framework->GetPreedit()->IsEmpty()) {
				cand->ClearEntries();
			} else {
				StartPrediction();
			}
			return Done;
		case 65544:
		case 65545:
			if (!m_framework->GetPreedit()->IsEmpty()) {
				ImeGetCandidateView()->ClearEntries();
			}
			return Done;
		default:
			return InsertCharacter;
		}
		return UpdatePrediction;
	}
	return InsertCharacter;
}

void OskKoreanUi::OnKeyRelease(const ImeUnitEvent *ev)
{
	ImeCandidateView *cand = ImeGetCandidateView();
	switch (DispatchKeyRelease(ev, cand)) {
	case Done:
		return;
	case InsertCharacter: {
		int code = static_cast<int>(ev->type);
		int extra = static_cast<int>(ev->code);
		if (code >= 65586 && code < 65636)
			return;

		if (extra != 0) {
			uint16_t str[3] = {
				static_cast<uint16_t>(code),
				static_cast<uint16_t>(extra),
				0,
			};
			m_keyHandler->OnDeadKeyCompose(str);
		} else {
			m_keyHandler->OnKeyChar(static_cast<uint16_t>(code));
		}
		m_shift.ConsumeAfterChar(static_cast<uint16_t>(code));
		UpdatePanelAndShiftVisuals();
		break;
	}
	case UpdatePrediction:
		break;
	}
	if (ev->state == 2) {
		if (cand != NULL)
			cand->ClearEntries();
	} else if (!m_numberOverlay->m_active) {
		if (m_keyHandler->IsPredictionReady()) {
			cand->ShowCandidates();
			StartPrediction();
		} else {
			ImeCancelAndClearCandidates();
		}
	}
}

bool OskKoreanUi::FilterKey(ImeKeyDesc *outDesc, const ImeKeyDesc *srcDesc)
{
	SceUInt32 inputType = m_framework->GetInputType();
	*outDesc = *srcDesc;
	uint32_t code = outDesc->keyCode;

	if (inputType == 4) {
		if (code == ',') {
			outDesc->keyCode = '/';
			outDesc->bgTexId = 0x9175E85Eu;
		}
	} else if (inputType == 5) {
		if (code == ',') {
			outDesc->keyCode = '@';
			outDesc->bgTexId = 0x3CD89040u;
		}
		if (outDesc->keyCode == 66561)
			return false;
	} else if (code == 65542) {
		outDesc->bgTexId = ImeResource::GetInstance()->GetLayoutId(
			static_cast<int>(m_lang.GetLanguageId()),
			m_framework->GetEnterLabel());
	}

	if (vshSblAimgrIsDolce() != 0) {
		if (outDesc->bgTexId == 0xEC38E541u)
			outDesc->bgTexId = 0x1396A3BBu;
		else if (outDesc->bgTexId == 0x107DB51Eu)
			outDesc->bgTexId = 0x4EFE2410u;
	}

	return true;
}
