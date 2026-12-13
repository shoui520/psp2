#include "osk_common.h"
#include "osk_key_tables.h"
#include "ime_ui.h"
#include "ime_resource.h"
#include "ime_candidate_widget.h"
#include <string.h>

extern "C" SceUInt32 vshSblAimgrIsDolce(void);

namespace {

static const uint16_t s_ideographicSpaceZh[2] = { 0x3000, 0 };

} // namespace

OskChineseUi::OskChineseUi()
	: m_mode(4), m_savedInputType(0),
	  m_numberOverlay(NULL), m_keyHandler(NULL), m_predictionActive(false)
{
	m_shift.state = 0;
	m_shift.autoCapsEnabled = false;
	sce_paf_memset(m_panels, 0, sizeof(m_panels));
}

OskChineseUi::~OskChineseUi()
{
}

namespace {

inline void ClearCandidates()
{
	ImeCandidateView *view = ImeGetCandidateView();
	view->ClearEntries();
	ImeGetCandidateView()->ClearCandidateSelection();
	ImeGetCandidateView()->GetPredictionJobQueue()->CancelAllItems();
}

inline void ClearCandidatesAndCancelJobs()
{
	ClearCandidates();
	ImeGetCandidateView()->GetPredictionJobQueue()->CancelAllItems();
}

} // namespace

int OskChineseUi::ResolveInputMode() const
{
	switch (m_lang.GetLanguageId()) {
	case 16:
		return 0;
	case 41:
		switch (m_lang.GetSubMode()) {
		case 1:
			return 0;
		case 2:
			return 2;
		case 3:
			return 3;
		default:
			break;
		}
		break;
	case 42:
		return 1;
	default:
		break;
	}
	return 4;
}

void OskChineseUi::UpdatePanelAndShiftVisuals()
{
	if (!m_numberOverlay->m_active) {
		ImeUnitPanel *panel = NULL;
		if (m_shift.state != 0)
			panel = (m_mode == 4) ? m_panels[3] : m_panels[1];
		else
			panel = (m_mode == 4) ? m_panels[2] : m_panels[0];
		SwitchPanel(panel);
	}

	if (m_shift.state == 5) {
		ImeSetPanelButtonTex(
			m_panel, 65538, ImeResource::GetInstance()->GetTexture(0x3C7F7530u));
	} else {
		uint32_t shiftTexId = (m_shift.state != 0) ? 0xE19358AFu : 0x9CF06C18u;
		ImeSetPanelButtonTex(
			m_panel, 65538, ImeResource::GetInstance()->GetTexture(shiftTexId));
	}
}

void OskChineseUi::StartPrediction()
{
	ImeGetCandidateView()->GetPredictionJobQueue()->CancelAllItems();
	paf::common::SharedPtr<paf::job::JobItem> job(
		new (ImeGetHeap()) SceImePredictionJobItem(this, m_keyHandler));
	ImeGetCandidateView()->GetPredictionJobQueue()->Enqueue(job);
}

void OskChineseUi::UpdateSpaceButtonTexture()
{
	if (m_panel == NULL)
		return;

	uint32_t texId = 0x03694E0Eu;
	if (m_predictionActive) {
		if (!m_framework->GetPreedit()->IsEmpty()) {
			if (m_lang.GetSubMode() == 2 && m_mode == 2) {
				texId = 0;
			} else if (m_lang.GetLanguageId() == 16) {
				texId = (m_shift.state != 0) ? 0x3059916Au : 0xBD6C7EFAu;
			} else {
				texId = (m_shift.state != 0) ? 0x784765C8u : 0x4D6D1EA7u;
			}
		}
	} else {
		if (!m_framework->GetPreedit()->IsEmpty() && m_lang.GetSubMode() == 2 && m_mode == 2)
			texId = 0;
	}
	ImeSetPanelButtonTexId(m_panel, ' ', texId);
}

void OskChineseUi::OnCandidateModeChanged(bool expanded)
{
	if (!m_numberOverlay->m_active) {
		m_predictionActive = expanded;
		UpdateSpaceButtonTexture();
	}
}

void OskChineseUi::OnFocusEnable()
{
	ImeBackendCreateParam param;
	param.backendId = 23;
	param.framework = m_framework;
	param.mode = 4;

	switch (m_lang.GetLanguageId()) {
	case 16:
		param.backendId = 16;
		break;
	case 41:
		switch (m_lang.GetSubMode()) {
		case 1:
			param.backendId = 17;
			break;
		case 2:
			param.backendId = 18;
			break;
		case 3:
			param.backendId = 19;
			break;
		default:
			break;
		}
		break;
	case 42:
		param.backendId = 20;
		break;
	default:
		m_keyHandler = NULL;
		return;
	}

	m_keyHandler = ImeCreateUnitKeyHandler(&param);
}

void OskChineseUi::OnFocusDisable()
{
	if (m_keyHandler != NULL) {
		ImeDestroyUnitKeyHandler(m_keyHandler);
		m_keyHandler = NULL;
	}
}

void OskChineseUi::OnActivate()
{
	ImeFrameworkInterface *fw = m_framework;
	ImeGetCandidateView()->SetCandidateListener(this);
	if (fw->GetInputType() == 5) {
		m_savedInputType = 2;
		m_mode = 4;
	} else {
		m_savedInputType = (fw->GetInputType() == 4) ? 3 : 0;
		if (m_savedInputType == 3 || fw->QueryState(5) != 0)
			m_mode = 4;
		else
			m_mode = ResolveInputMode();
	}

	if (m_mode == 4) {
		SwitchPanel(m_panels[2]);
		m_keyHandler->SetDirectMode(1);
	} else {
		SwitchPanel(m_panels[0]);
		m_keyHandler->SetDirectMode(0);
	}

	m_numberOverlay->CloseOverlay();
	ClearCandidates();
}

void OskChineseUi::OnDeactivate()
{
	ImeGetCandidateView()->SetCandidateListener(NULL);
}

void OskChineseUi::GetLanguageName(uint16_t *buf, int maxLen)
{
	ImeResource *res = ImeResource::GetInstance();
	uint32_t baseStr = 0;
	switch (m_lang.GetLanguageId()) {
	case 16:
		baseStr = 0xF4A1BECEu;
		break;
	case 41:
		baseStr = 0x6821F6F9u;
		break;
	case 42:
		baseStr = 0xCCBEAF3Du;
		break;
	default:
		return;
	}

	ImeString name(maxLen);
	name.Assign(reinterpret_cast<const uint16_t *>(res->GetString(baseStr)));
	name.CopyTo(buf, maxLen - 1);

	uint32_t subStr = 0;
	switch (m_lang.GetSubMode()) {
	case 1:
		subStr = 0x1D59551Bu;
		break;
	case 2:
		subStr = 0x7E1A5AA0u;
		break;
	case 3:
		subStr = 0x6F20BBB3u;
		break;
	default:
		return;
	}

	sce_paf_wcsncat(reinterpret_cast<wchar_t *>(buf),
			reinterpret_cast<const wchar_t *>(s_ideographicSpaceZh), maxLen);
	sce_paf_wcsncat(reinterpret_cast<wchar_t *>(buf),
			res->GetString(subStr), maxLen);
	buf[maxLen - 1] = 0;
}

void OskChineseUi::OnOpen()
{
	ImeFrameworkInterface *fw = m_framework;
	ImeGetCandidateView();
	if (fw->GetPreedit()->Length() != 0) {
		m_keyHandler->OnCaretChanged(fw->GetPreeditCaret());
		if (!m_numberOverlay->m_active && m_keyHandler->IsPredictionReady())
			StartPrediction();
	} else {
		if (!m_numberOverlay->m_active)
			ClearCandidates();
		m_keyHandler->OnCaretMoved();
	}
}

void OskChineseUi::OnPreeditSubmitted()
{
	m_keyHandler->OnClear();
	if (!m_numberOverlay->m_active)
		ClearCandidatesAndCancelJobs();
}

void OskChineseUi::PreparePinyinPanels()
{
	ImeFrameworkInterface *fw = m_framework;
	if (fw->QueryState(2) != 0) {
		m_panels[0] = ImeAddLayeredPanel(
			this, this, &g_oskChinesePinyinLowerTable,
			&g_oskCnRightPinyinSingleLowerTable, 8);
		m_panels[1] = ImeAddLayeredPanel(
			this, this, &g_oskChinesePinyinUpperTable,
			&g_oskCnRightPinyinSingleUpperTable, 8);
		m_panels[2] = ImeAddLayeredPanel(
			this, this, &g_oskQwertyLowerTable,
			&g_oskCnRightLatinSingleLowerTable, 0);
		m_panels[3] = ImeAddLayeredPanel(
			this, this, &g_oskQwertyUpperTable,
			&g_oskCnRightLatinSingleUpperTable, 0);
	} else {
		m_panels[0] = ImeAddLayeredPanel(
			this, this, &g_oskChinesePinyinLowerTable,
			&g_oskCnRightPinyinLowerTable, 8);
		m_panels[1] = ImeAddLayeredPanel(
			this, this, &g_oskChinesePinyinUpperTable,
			&g_oskCnRightPinyinUpperTable, 8);
		m_panels[2] = ImeAddLayeredPanel(
			this, this, &g_oskQwertyLowerTable,
			&g_oskCnRightLatinLowerTable, 0);
		m_panels[3] = ImeAddLayeredPanel(
			this, this, &g_oskQwertyUpperTable,
			&g_oskCnRightLatinUpperTable, 0);
	}
	for (int i = 0; i < 4; ++i) {
		if (m_panels[i] != NULL)
			ImeSetPanelKeyFilter(m_panels[i], this);
	}
	m_numberOverlay = new (ImeGetHeap()) ImeNumberOverlayPanel(
		this, this, m_lang.GetLanguageId());

	if (fw->GetInputType() == 5 || fw->GetInputType() == 4 || fw->QueryState(5) != 0)
		m_mode = 4;
	else
		m_mode = 1;
	m_shift.state = 0;
	UpdatePanelAndShiftVisuals();
}

void OskChineseUi::PrepareCangjiePanels()
{
	ImeFrameworkInterface *fw = m_framework;
	if (fw->QueryState(2) != 0) {
		m_panels[0] = ImeAddLayeredPanel(
			this, this, &g_oskTwCangjieTable,
			&g_oskTwCangjieRightSingleLowerTable, 10);
		m_panels[1] = NULL;
		m_panels[2] = ImeAddLayeredPanel(
			this, this, &g_oskQwertyLowerTable,
			&g_oskTwCangjieRightLatinSingleLowerTable, 0);
		m_panels[3] = ImeAddLayeredPanel(
			this, this, &g_oskQwertyUpperTable,
			&g_oskTwCangjieRightLatinSingleUpperTable, 0);
	} else {
		m_panels[0] = ImeAddLayeredPanel(
			this, this, &g_oskTwCangjieTable,
			&g_oskTwCangjieRightLowerTable, 10);
		m_panels[1] = NULL;
		m_panels[2] = ImeAddLayeredPanel(
			this, this, &g_oskQwertyLowerTable,
			&g_oskTwCangjieRightLatinLowerTable, 0);
		m_panels[3] = ImeAddLayeredPanel(
			this, this, &g_oskQwertyUpperTable,
			&g_oskTwCangjieRightLatinUpperTable, 0);
	}
	for (int i = 0; i < 4; ++i) {
		if (m_panels[i] != NULL)
			ImeSetPanelKeyFilter(m_panels[i], this);
	}
	m_numberOverlay = new (ImeGetHeap()) ImeNumberOverlayPanel(
		this, this, m_lang.GetLanguageId());

	if (fw->GetInputType() == 5 || fw->GetInputType() == 4 || fw->QueryState(5) != 0)
		m_mode = 4;
	else
		m_mode = 3;
	m_shift.state = 0;
	UpdatePanelAndShiftVisuals();
}

void OskChineseUi::PrepareZhuyinPanels()
{
	ImeFrameworkInterface *fw = m_framework;
	if (fw->QueryState(2) != 0) {
		m_panels[0] = ImeAddLayeredPanel(
			this, this, &g_oskTwZhuyinTable,
			&g_oskTwZhuyinRightSingleLowerTable, 9);
		m_panels[1] = NULL;
		m_panels[2] = ImeAddLayeredPanel(
			this, this, &g_oskQwertyLowerTable,
			&g_oskTwZhuyinRightLatinSingleLowerTable, 0);
		m_panels[3] = ImeAddLayeredPanel(
			this, this, &g_oskQwertyUpperTable,
			&g_oskTwZhuyinRightLatinSingleUpperTable, 0);
	} else {
		m_panels[0] = ImeAddLayeredPanel(
			this, this, &g_oskTwZhuyinTable,
			&g_oskTwZhuyinRightLowerTable, 9);
		m_panels[1] = NULL;
		m_panels[2] = ImeAddLayeredPanel(
			this, this, &g_oskQwertyLowerTable,
			&g_oskTwZhuyinRightLatinLowerTable, 0);
		m_panels[3] = ImeAddLayeredPanel(
			this, this, &g_oskQwertyUpperTable,
			&g_oskTwZhuyinRightLatinUpperTable, 0);
	}
	for (int i = 0; i < 4; ++i) {
		if (m_panels[i] != NULL)
			ImeSetPanelKeyFilter(m_panels[i], this);
	}
	m_numberOverlay = new (ImeGetHeap()) ImeNumberOverlayPanel(
		this, this, m_lang.GetLanguageId());

	if (fw->GetInputType() == 5 || fw->GetInputType() == 4 || fw->QueryState(5) != 0)
		m_mode = 4;
	else
		m_mode = 2;
	m_shift.state = 0;
	UpdatePanelAndShiftVisuals();
}

void OskChineseUi::PrepareOtherTwPanels()
{
	ImeFrameworkInterface *fw = m_framework;
	if (fw->QueryState(2) != 0) {
		m_panels[0] = ImeAddLayeredPanel(
			this, this, &g_oskChinesePinyinLowerTable,
			&g_oskCnRightPinyinSingleLowerTable, 8);
		m_panels[1] = ImeAddLayeredPanel(
			this, this, &g_oskChinesePinyinUpperTable,
			&g_oskCnRightPinyinSingleUpperTable, 8);
		m_panels[2] = ImeAddLayeredPanel(
			this, this, &g_oskQwertyLowerTable,
			&g_oskCnRightLatinSingleLowerTable, 0);
		m_panels[3] = ImeAddLayeredPanel(
			this, this, &g_oskQwertyUpperTable,
			&g_oskCnRightLatinSingleUpperTable, 0);
	} else {
		m_panels[0] = ImeAddLayeredPanel(
			this, this, &g_oskChinesePinyinLowerTable,
			&g_oskCnRightPinyinLowerTable, 8);
		m_panels[1] = ImeAddLayeredPanel(
			this, this, &g_oskChinesePinyinUpperTable,
			&g_oskCnRightPinyinUpperTable, 8);
		m_panels[2] = ImeAddLayeredPanel(
			this, this, &g_oskQwertyLowerTable,
			&g_oskCnRightLatinLowerTable, 0);
		m_panels[3] = ImeAddLayeredPanel(
			this, this, &g_oskQwertyUpperTable,
			&g_oskCnRightLatinUpperTable, 0);
	}
	for (int i = 0; i < 4; ++i) {
		if (m_panels[i] != NULL)
			ImeSetPanelKeyFilter(m_panels[i], this);
	}
	m_numberOverlay = new (ImeGetHeap()) ImeNumberOverlayPanel(
		this, this, m_lang.GetLanguageId());

	if (fw->GetInputType() == 5 || fw->GetInputType() == 4 || fw->QueryState(5) != 0)
		m_mode = 4;
	else
		m_mode = 0;
	m_shift.state = 0;
	UpdatePanelAndShiftVisuals();
}

void OskChineseUi::Prepare()
{
	switch (m_lang.GetSubMode()) {
	case 1:
		if (m_lang.GetLanguageId() != 16)
			PrepareOtherTwPanels();
		else
			PreparePinyinPanels();
		break;
	case 2:
		PrepareZhuyinPanels();
		break;
	case 3:
		PrepareCangjiePanels();
		break;
	default:
		PreparePinyinPanels();
		break;
	}
}

void OskChineseUi::Release()
{
	SwitchPanel(NULL);
	if (m_numberOverlay != NULL)
		delete m_numberOverlay;
	m_numberOverlay = NULL;
	for (int i = 0; i < 4; ++i) {
		if (m_panels[i] != NULL) {
			delete m_panels[i];
			m_panels[i] = NULL;
		}
	}
}

void OskChineseUi::OnCandidateDecided(int index, const ImeCandidateEntry *entry)
{
	(void)index;
	m_keyHandler->SelectCandidate(entry);
	if (m_keyHandler->IsPredictionReady())
		StartPrediction();
}

void OskChineseUi::UpdateCandidateLayout(int mode)
{
	if (mode == 1 && m_numberOverlay->m_active) {
		m_numberOverlay->Toggle(0xBC3B3817u);
		m_shift.state = 0;
		m_shift.UpdateAutoCaps(m_framework->GetVisible());
		UpdatePanelAndShiftVisuals();
	}

	int prevMode = m_candidateLayoutMode;
	ImeUnitUi::UpdateCandidateLayout(mode);
	if (m_panel != NULL && prevMode != mode) {
		if (mode == 0 && m_framework->GetPreedit()->Length() != 0) {
			ImeGetCandidateView()->ShowCandidates();
			StartPrediction();
		} else {
			ImeGetCandidateView()->GetPredictionJobQueue()->CancelAllItems();
			ImeGetCandidateView()->ClearEntries();
		}
	}
}

void OskChineseUi::OnKeyPress(const ImeUnitEvent *ev)
{
	int code = static_cast<int>(ev->type);
	switch (code) {
	case 65538:
		if (ImeHasPanelButtonCode(m_panel, 65538)) {
			m_shift.CycleShift();
			UpdatePanelAndShiftVisuals();
		}
		break;
	case 65537:
		m_keyHandler->OnBackspace();
		if (!m_numberOverlay->m_active) {
			if (m_keyHandler->IsPredictionReady()) {
				StartPrediction();
			} else if (m_framework->GetPreedit()->IsEmpty() && m_predictionActive &&
				   !ImeGetCandidateView()->HasCandidateSelection()) {
				ClearCandidatesAndCancelJobs();
			}
		}
		break;
	case 65586:
		if (m_framework->GetPreedit()->IsEmpty()) {
			m_keyHandler->OnSubmit();
		} else {
			m_keyHandler->OnDeleteToStart();
			if (m_predictionActive && m_framework->GetPreedit()->IsEmpty())
				ClearCandidatesAndCancelJobs();
		}
		break;
	case 65544:
	case 65589:
		m_keyHandler->OnCaretMove(0);
		if (!m_numberOverlay->m_active) {
			if (m_keyHandler->IsPredictionReady())
				StartPrediction();
			else if (m_predictionActive && m_framework->GetPreedit()->IsEmpty())
				ClearCandidatesAndCancelJobs();
		}
		break;
	case 65545:
	case 65588:
		m_keyHandler->OnCaretMove(1);
		if (!m_numberOverlay->m_active) {
			if (m_keyHandler->IsPredictionReady())
				StartPrediction();
			else if (m_predictionActive && m_framework->GetPreedit()->IsEmpty())
				ClearCandidatesAndCancelJobs();
		}
		break;
	case 65590:
		if (m_predictionActive && !m_framework->GetPreedit()->IsEmpty())
			ImeGetCandidateView()->SelectPrev();
		else
			m_keyHandler->OnCaretMove(2);
		break;
	case 65591:
		if (m_predictionActive && !m_framework->GetPreedit()->IsEmpty())
			ImeGetCandidateView()->SelectNext();
		else
			m_keyHandler->OnCaretMove(3);
		break;
	default:
		break;
	}
}

inline void OskChineseUi::SwitchLatinInputMode()
{
	if (ImeHasPanelButtonCode(m_panel, 66307) || ImeHasPanelButtonCode(m_panel, 66305) ||
	    ImeHasPanelButtonCode(m_panel, 66309)) {
		m_mode = ResolveInputMode();
		m_keyHandler->SetDirectMode(0);
		m_shift.state = 0;
		UpdatePanelAndShiftVisuals();
	}
}

inline bool OskChineseUi::SwitchUrlInputMode()
{
	if (!ImeHasPanelButtonCode(m_panel, 66307) && !ImeHasPanelButtonCode(m_panel, 66305) &&
	    !ImeHasPanelButtonCode(m_panel, 66309))
		return false;
	ClearCandidatesAndCancelJobs();
	m_mode = ResolveInputMode();
	m_keyHandler->SetDirectMode(0);
	m_shift.state = 0;
	UpdatePanelAndShiftVisuals();
	return true;
}

inline void OskChineseUi::ToggleNumberOverlay()
{
	bool predicting = m_predictionActive;
	m_numberOverlay->SetMode(1);
	m_numberOverlay->Toggle(0xBC3B3817u);
	if (!m_numberOverlay->m_active) {
		if (m_keyHandler->IsPredictionReady()) {
			StartPrediction();
		} else if (predicting) {
			ImeGetCandidateView()->SetSourceList(m_framework->SetActiveCandidateList(1));
		} else {
			ClearCandidates();
		}
	}
	m_shift.UpdateAutoCaps(m_framework->GetVisible());
	m_shift.state = 0;
	UpdatePanelAndShiftVisuals();
}

inline bool OskChineseUi::InsertUrlKeyChar(int code)
{
	if (code >= 65586 && code < 65636)
		return false;
	m_keyHandler->OnKeyChar(static_cast<uint16_t>(code));
	m_shift.ConsumeAfterChar(static_cast<uint16_t>(code));
	UpdatePanelAndShiftVisuals();
	return true;
}

inline bool OskChineseUi::HandleUrlSpace(uint16_t ch)
{
	if (m_numberOverlay->m_active) {
		if (m_predictionActive)
			ClearCandidatesAndCancelJobs();
		m_keyHandler->OnKeyChar(ch);
	} else {
		uint32_t texId = ImeGetPanelButtonTexId(m_panel, ' ');
		if (texId == 0xBD6C7EFAu || texId == 0x4D6D1EA7u) {
			ImeGetCandidateView()->SelectNext();
		} else if (texId == 0x784765C8u || texId == 0x3059916Au) {
			ImeGetCandidateView()->SelectPrev();
		} else if (texId == 0x03694E0Eu) {
			if (m_predictionActive)
				ClearCandidatesAndCancelJobs();
			m_keyHandler->OnKeyChar(ch);
		} else {
			return false;
		}
	}
	m_shift.ConsumeAfterChar(ch);
	UpdatePanelAndShiftVisuals();
	return true;
}

void OskChineseUi::HandleLatinKeyRelease(const ImeUnitEvent *ev)
{
	int code = static_cast<int>(ev->type);
	ImeFrameworkInterface *fw = m_framework;

	switch (code) {
	case 65537:
	case 65544:
	case 65545:
		return;
	case 65539:
		m_keyHandler->OnSubmit();
		return;
	case 65538:
		m_shift.UpdateOnLock();
		UpdatePanelAndShiftVisuals();
		return;
	case 65540:
		fw->Abort();
		return;
	case 65542:
		if (ev->state == 2 && fw->GetPreedit()->IsEmpty() &&
		    fw->QueryState(0) != 0) {
			m_keyHandler->OnSubmit();
		} else {
			m_keyHandler->OnEnterKey();
			m_shift.ConsumeAfterChar(static_cast<uint16_t>(code));
			UpdatePanelAndShiftVisuals();
		}
		return;
	case 65541:
	case 65610:
	case 66305:
	case 66307:
	case 66309:
		SwitchLatinInputMode();
		return;
	case 65543:
		ToggleNumberOverlay();
		return;
	case 65608:
		code = ' ';
		break;
	default:
		break;
	}

	if (code >= 65586 && code < 65636)
		return;
	fw->OnInsertChar(static_cast<uint16_t>(code));
	m_shift.ConsumeAfterChar(static_cast<uint16_t>(code));
	UpdatePanelAndShiftVisuals();
}

void OskChineseUi::HandleUrlKeyRelease(const ImeUnitEvent *ev)
{
	int code = static_cast<int>(ev->type);
	m_framework->GetInputType();
	bool checkPredict = true;

	switch (code) {
	case 65544:
	case 65545:
		checkPredict = false;
		break;
	case 65537:
		if (m_predictionActive && ImeGetCandidateView()->HasCandidateSelection())
			ImeGetCandidateView()->ClearCandidateSelection();
		checkPredict = false;
		break;
	case 65539:
		m_keyHandler->OnSubmit();
		break;
	case 65538:
		m_shift.UpdateOnLock();
		UpdatePanelAndShiftVisuals();
		checkPredict = false;
		break;
	case 65540:
		m_keyHandler->OnAbort();
		break;
	case ' ':
	case 0x3000:
		if (m_numberOverlay->m_active) {
			if (m_predictionActive)
				ClearCandidatesAndCancelJobs();
			m_keyHandler->OnKeyChar(static_cast<uint16_t>(code));
		} else {
			switch (ImeGetPanelButtonTexId(m_panel, ' ')) {
			case 0x03694E0Eu:
				if (m_predictionActive)
					ClearCandidatesAndCancelJobs();
				m_keyHandler->OnKeyChar(static_cast<uint16_t>(code));
				break;
			case 0xBD6C7EFAu:
			case 0x4D6D1EA7u:
				ImeGetCandidateView()->SelectNext();
				break;
			case 0x784765C8u:
			case 0x3059916Au:
				ImeGetCandidateView()->SelectPrev();
				break;
			default:
				return;
			}
		}
		m_shift.ConsumeAfterChar(static_cast<uint16_t>(code));
		UpdatePanelAndShiftVisuals();
		break;
	case 65608:
		if (m_predictionActive) {
			ImeGetCandidateView()->SelectPrev();
		} else {
			m_keyHandler->OnKeyChar(' ');
			m_shift.ConsumeAfterChar(' ');
			UpdatePanelAndShiftVisuals();
		}
		break;
	case 65542:
		if (ImeGetCandidateView()->HasCandidateSelection()) {
			ImeGetCandidateView()->DecideCurrent();
		} else {
			if (m_predictionActive && m_framework->GetPreedit()->IsEmpty()) {
				if (!m_numberOverlay->m_active)
					ClearCandidatesAndCancelJobs();
				m_keyHandler->OnEnterKey();
			} else {
				m_keyHandler->OnEnterKey();
			}
		}
		m_shift.ConsumeAfterChar(static_cast<uint16_t>(code));
		UpdatePanelAndShiftVisuals();
		break;
	case 65541:
	case 65610:
	case 66305:
	case 66307:
	case 66309:
		if (!ImeHasPanelButtonCode(m_panel, 66307) &&
		    !ImeHasPanelButtonCode(m_panel, 66305) &&
		    !ImeHasPanelButtonCode(m_panel, 66309))
			return;
		ClearCandidatesAndCancelJobs();
		m_mode = ResolveInputMode();
		m_keyHandler->SetDirectMode(0);
		m_shift.state = 0;
		UpdatePanelAndShiftVisuals();
		break;
	case 65543:
		ToggleNumberOverlay();
		checkPredict = false;
		break;
	default:
		if (code >= 65586 && code < 65636)
			return;
		m_keyHandler->OnKeyChar(static_cast<uint16_t>(code));
		m_shift.ConsumeAfterChar(static_cast<uint16_t>(code));
		UpdatePanelAndShiftVisuals();
		break;
	}

	if (checkPredict && !m_numberOverlay->m_active && m_keyHandler->IsPredictionReady()) {
		ImeGetCandidateView()->ShowCandidates();
		StartPrediction();
	}
}

void OskChineseUi::HandleChineseKeyRelease(const ImeUnitEvent *ev)
{
	ImeFrameworkInterface *fw = m_framework;
	int code = static_cast<int>(ev->type);
	fw->GetInputType();
	bool checkPredict = true;

	switch (code) {
	case 65544:
	case 65545:
		checkPredict = false;
		break;
	case 65537:
		if (m_predictionActive && ImeGetCandidateView()->HasCandidateSelection())
			ImeGetCandidateView()->ClearCandidateSelection();
		checkPredict = false;
		break;
	case 65539:
		m_keyHandler->OnSubmit();
		break;
	case 65538:
		m_shift.UpdateOnLock();
		UpdatePanelAndShiftVisuals();
		checkPredict = false;
		break;
	case 65540:
		m_keyHandler->OnAbort();
		break;
	case ' ':
	case 0x3000:
		if (m_numberOverlay->m_active) {
			if (m_predictionActive)
				ClearCandidatesAndCancelJobs();
			m_keyHandler->OnKeyChar(static_cast<uint16_t>(code));
		} else {
			switch (ImeGetPanelButtonTexId(m_panel, ' ')) {
			case 0:
				m_keyHandler->OnKeyChar(static_cast<uint16_t>(code));
				break;
			case 0x03694E0Eu:
				if (m_predictionActive)
					ClearCandidatesAndCancelJobs();
				m_keyHandler->OnKeyChar(static_cast<uint16_t>(code));
				break;
			case 0xBD6C7EFAu:
			case 0x4D6D1EA7u:
				ImeGetCandidateView()->SelectNext();
				break;
			case 0x784765C8u:
			case 0x3059916Au:
				ImeGetCandidateView()->SelectPrev();
				break;
			default:
				return;
			}
		}
		m_shift.ConsumeAfterChar(static_cast<uint16_t>(code));
		UpdatePanelAndShiftVisuals();
		break;
	case 65608:
		if (m_predictionActive) {
			ImeGetCandidateView()->SelectPrev();
		} else {
			m_keyHandler->OnKeyChar(' ');
			m_shift.ConsumeAfterChar(' ');
			UpdatePanelAndShiftVisuals();
		}
		break;
	case 65542:
		if (ev->state == 2 && fw->GetPreedit()->IsEmpty() &&
		    fw->QueryState(0) != 0) {
			m_keyHandler->OnSubmit();
			return;
		}
		if (ImeGetCandidateView()->HasCandidateSelection()) {
			ImeGetCandidateView()->DecideCurrent();
		} else {
			if (m_predictionActive && m_framework->GetPreedit()->IsEmpty()) {
				if (!m_numberOverlay->m_active)
					ClearCandidatesAndCancelJobs();
				m_keyHandler->OnEnterKey();
			} else {
				m_keyHandler->OnEnterKey();
			}
		}
		m_shift.ConsumeAfterChar(static_cast<uint16_t>(code));
		UpdatePanelAndShiftVisuals();
		break;
	case 65541:
	case 65609:
	case 66306:
		if (ImeHasPanelButtonCode(m_panel, 66306)) {
			ClearCandidatesAndCancelJobs();
			m_mode = 4;
			m_keyHandler->SetDirectMode(1);
			m_shift.state = 0;
			UpdatePanelAndShiftVisuals();
			break;
		}
		// fall through
	case 66308:
		if (ImeHasPanelButtonCode(m_panel, 66308)) {
			ClearCandidatesAndCancelJobs();
			m_mode = 4;
			m_keyHandler->SetDirectMode(1);
			m_shift.state = 0;
			UpdatePanelAndShiftVisuals();
			break;
		}
		// fall through
	case 66310:
		if (!ImeHasPanelButtonCode(m_panel, 66310))
			return;
		ClearCandidatesAndCancelJobs();
		m_mode = 4;
		m_keyHandler->SetDirectMode(1);
		m_shift.state = 0;
		UpdatePanelAndShiftVisuals();
		break;
	case 65543: {
		bool active = m_predictionActive;
		m_numberOverlay->SetMode(5);
		switch (m_mode) {
		case 0:
		case 1:
			m_numberOverlay->Toggle(0x205E0769u);
			break;
		case 2:
			m_numberOverlay->Toggle(0xF86E8E76u);
			break;
		case 3:
			m_numberOverlay->Toggle(0x79929909u);
			break;
		default:
			m_numberOverlay->Toggle(0xBC3B3817u);
			break;
		}
		if (m_numberOverlay->m_active) {
			/* overlay active: keep candidates hidden */
		} else if (m_keyHandler->IsPredictionReady()) {
			StartPrediction();
		} else if (active) {
			ImeGetCandidateView()->SetSourceList(
				m_framework->SetActiveCandidateList(1));
		} else {
			ClearCandidates();
		}
		m_shift.UpdateAutoCaps(m_framework->GetVisible());
		m_shift.state = 0;
		UpdatePanelAndShiftVisuals();
		checkPredict = false;
		break;
	}
	default:
		if (code >= 65586 && code < 65636)
			return;
		m_keyHandler->OnKeyChar(static_cast<uint16_t>(code));
		m_shift.ConsumeAfterChar(static_cast<uint16_t>(code));
		UpdatePanelAndShiftVisuals();
		break;
	}

	if (checkPredict && !m_numberOverlay->m_active && m_keyHandler->IsPredictionReady()) {
		ImeGetCandidateView()->ShowCandidates();
		StartPrediction();
	}
}

void OskChineseUi::OnKeyRelease(const ImeUnitEvent *ev)
{
	if (ev->code != 0) {
		uint16_t str[3] = {
			static_cast<uint16_t>(ev->type),
			static_cast<uint16_t>(ev->code),
			0,
		};
		m_keyHandler->OnDeadKeyCompose(str);
		return;
	}

	SceUInt32 inputType = m_framework->GetInputType();
	switch (m_mode) {
	case 0:
	case 1:
	case 2:
	case 3:
		HandleChineseKeyRelease(ev);
		break;
	case 4:
		if (inputType == 4 || inputType == 5)
			HandleUrlKeyRelease(ev);
		else
			HandleLatinKeyRelease(ev);
		break;
	default:
		break;
	}
}

void OskChineseUi::OnKeyRepeat(const ImeUnitEvent *ev)
{
	ImeFrameworkInterface *fw = m_framework;
	if (!m_numberOverlay->m_active && ev->type == 65537) {
		ImeGetCandidateView()->ClearEntries();
		fw->OnDeleteToStart();
	}
}

bool OskChineseUi::FilterKey(ImeKeyDesc *outDesc, const ImeKeyDesc *srcDesc)
{
	ImeFrameworkInterface *fw = m_framework;
	SceUInt32 inputType = fw->GetInputType();
	*outDesc = *srcDesc;

	if (inputType == 4) {
		if (srcDesc->keyCode == ',') {
			outDesc->keyCode = '/';
			outDesc->bgTexId = 0x9175E85Eu;
		} else if (srcDesc->keyCode == 0x3002) {
			outDesc->keyCode = '.';
			outDesc->bgTexId = 0x24ABC962u;
		}
	} else if (inputType == 5) {
		if (srcDesc->keyCode == ',') {
			outDesc->keyCode = '@';
			outDesc->bgTexId = 0x3CD89040u;
		} else if (srcDesc->keyCode == 0x3002) {
			outDesc->keyCode = '.';
			outDesc->bgTexId = 0x24ABC962u;
		} else if (srcDesc->keyCode == 66305 || srcDesc->keyCode == 66307 ||
			   srcDesc->keyCode == 66309) {
			return false;
		}
	} else if (m_lang.GetLanguageId() == 16) {
		if (srcDesc->bgTexId == 0xCAD496FEu)
			outDesc->bgTexId = 0xF2419D02u;
		else if (srcDesc->bgTexId == 0x1FF0F254u)
			outDesc->bgTexId = 0xA291BE75u;
	}

	if (srcDesc->keyCode == 65542) {
		outDesc->bgTexId = ImeResource::GetInstance()->GetLayoutId(
			static_cast<int>(m_lang.GetLanguageId()),
			fw->GetEnterLabel());
	} else if (srcDesc->keyCode == ' ') {
		if (fw->GetPreedit()->Length() != 0 && m_predictionActive &&
		    (m_mode != 4 || m_framework->GetInputType() == 4 || m_framework->GetInputType() == 5)) {
			outDesc->keyCode = srcDesc->keyCode;
			if (m_lang.GetSubMode() == 2 &&
			    m_framework->GetInputType() != 4 && m_framework->GetInputType() != 5) {
				outDesc->bgTexId = 0;
			} else if (m_lang.GetLanguageId() == 16) {
				if (m_shift.state != 0)
					outDesc->bgTexId = 0x3059916Au;
				else
					outDesc->bgTexId = 0xBD6C7EFAu;
			} else {
				if (m_shift.state != 0)
					outDesc->bgTexId = 0x784765C8u;
				else
					outDesc->bgTexId = 0x4D6D1EA7u;
			}
		}
	}

	if (vshSblAimgrIsDolce() != 0) {
		switch (outDesc->bgTexId) {
		case 0xDEEAC2A7u: outDesc->bgTexId = 0xB8F5D9A7u; break;
		case 0xAB2DA0A8u: outDesc->bgTexId = 0x5EBBE3E4u; break;
		case 0x7968B19Cu: outDesc->bgTexId = 0x2A6C32FFu; break;
		case 0x626234C1u: outDesc->bgTexId = 0x67E255BAu; break;
		case 0x3669A442u: outDesc->bgTexId = 0xC4F881F7u; break;
		case 0x1ED252F5u: outDesc->bgTexId = 0xFCBFFD72u; break;
		default: break;
		}
	}

	return true;
}
