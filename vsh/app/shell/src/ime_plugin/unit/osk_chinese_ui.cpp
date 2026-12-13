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
	uint32_t langId = m_lang.GetLanguageId();
	if (langId == 16)
		return 0;
	if (langId == 41) {
		uint32_t sub = m_lang.GetSubMode();
		if (sub == 1)
			return 0;
		if (sub == 2)
			return 2;
		if (sub == 3)
			return 3;
	} else if (langId == 42) {
		return 1;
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

void OskChineseUi::StartPrediction()
{
	ImeEnqueuePredictionJob(this, m_keyHandler);
}

void OskChineseUi::UpdateSpaceButtonTexture()
{
	if (m_panel == NULL)
		return;

	uint32_t texId = 0x03694E0Eu;
	if (m_predictionActive && m_framework->GetPreedit()->IsEmpty()) {
		if (m_lang.GetSubMode() == 2 && m_mode == 2) {
			texId = 0;
		} else if (m_lang.GetLanguageId() == 16) {
			texId = (m_shift.state != 0) ? 0x3059916Au : 0xBD6C7EFAu;
		} else {
			texId = (m_shift.state != 0) ? 0x784765C8u : 0x4D6D1EA7u;
		}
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

	uint32_t langId = m_lang.GetLanguageId();
	if (langId == 16) {
		param.backendId = 16;
	} else if (langId == 41) {
		uint32_t sub = m_lang.GetSubMode();
		if (sub == 1)
			param.backendId = 17;
		else if (sub == 2)
			param.backendId = 18;
		else if (sub == 3)
			param.backendId = 19;
	} else if (langId == 42) {
		param.backendId = 20;
	} else {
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
	ImeGetCandidateView()->SetCandidateListener(this);
	SceUInt32 inputType = m_framework->GetInputType();
	if (inputType == 5) {
		m_savedInputType = 2;
		m_mode = 4;
	} else {
		m_savedInputType = (inputType == 4) ? 3 : 0;
		if (m_savedInputType == 3 || m_framework->QueryState(5) != 0)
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
	ImeCancelAndClearCandidates();
}

void OskChineseUi::OnDeactivate()
{
	ImeGetCandidateView()->SetCandidateListener(NULL);
}

int OskChineseUi::GetLanguageName(uint16_t *buf, int maxLen)
{
	ImeResource *res = ImeResource::GetInstance();
	uint32_t langId = m_lang.GetLanguageId();
	uint32_t baseStr = 0;
	if (langId == 16)
		baseStr = 0xF4A1BECEu;
	else if (langId == 41)
		baseStr = 0x6821F6F9u;
	else if (langId == 42)
		baseStr = 0xCCBEAF3Du;
	else
		return 0;

	ImeString name(static_cast<uint16_t>(maxLen));
	name.Assign(reinterpret_cast<const uint16_t *>(res->GetString(baseStr)));
	name.CopyTo(buf, maxLen - 1);

	uint32_t sub = m_lang.GetSubMode();
	uint32_t subStr = 0;
	if (sub == 1)
		subStr = 0x1D59551Bu;
	else if (sub == 2)
		subStr = 0x7E1A5AA0u;
	else if (sub == 3)
		subStr = 0x6F20BBB3u;
	else
		return 0;

	sce_paf_wcsncat(reinterpret_cast<wchar_t *>(buf),
			reinterpret_cast<const wchar_t *>(s_ideographicSpaceZh), maxLen);
	sce_paf_wcsncat(reinterpret_cast<wchar_t *>(buf),
			res->GetString(subStr), maxLen);
	buf[maxLen - 1] = 0;
	return 0;
}

void OskChineseUi::OnOpen()
{
	if (m_framework->GetPreedit()->Length() != 0) {
		m_keyHandler->OnCaretChanged(m_framework->GetPreeditCaret());
		if (!m_numberOverlay->m_active && m_keyHandler->IsPredictionReady())
			StartPrediction();
	} else {
		if (!m_numberOverlay->m_active)
			ImeCancelAndClearCandidates();
		m_keyHandler->OnCaretMoved();
	}
}

void OskChineseUi::OnPreeditSubmitted()
{
	m_keyHandler->OnClear();
	if (!m_numberOverlay->m_active)
		ImeCancelAndClearCandidates();
}

void OskChineseUi::PreparePinyinPanels()
{
	if (m_framework->QueryState(2) != 0) {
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

	SceUInt32 t = m_framework->GetInputType();
	m_mode = (t == 5 || t == 4 || m_framework->QueryState(5) != 0) ? 4 : 1;
	m_shift.state = 0;
	UpdatePanelAndShiftVisuals();
}

void OskChineseUi::PrepareCangjiePanels()
{
	if (m_framework->QueryState(2) != 0) {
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

	SceUInt32 t = m_framework->GetInputType();
	m_mode = (t == 5 || t == 4 || m_framework->QueryState(5) != 0) ? 4 : 3;
	m_shift.state = 0;
	UpdatePanelAndShiftVisuals();
}

void OskChineseUi::PrepareZhuyinPanels()
{
	if (m_framework->QueryState(2) != 0) {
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

	SceUInt32 t = m_framework->GetInputType();
	m_mode = (t == 5 || t == 4 || m_framework->QueryState(5) != 0) ? 4 : 2;
	m_shift.state = 0;
	UpdatePanelAndShiftVisuals();
}

void OskChineseUi::PrepareOtherTwPanels()
{
	if (m_framework->QueryState(2) != 0) {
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

	SceUInt32 t = m_framework->GetInputType();
	m_mode = (t == 5 || t == 4 || m_framework->QueryState(5) != 0) ? 4 : 0;
	m_shift.state = 0;
	UpdatePanelAndShiftVisuals();
}

int OskChineseUi::Prepare()
{
	uint32_t sub = m_lang.GetSubMode();
	if (sub == 2) {
		PrepareZhuyinPanels();
	} else if (sub == 3) {
		PrepareCangjiePanels();
	} else if (sub == 1 && m_lang.GetLanguageId() != 16) {
		PrepareOtherTwPanels();
	} else {
		PreparePinyinPanels();
	}
	return 0;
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

inline bool OskChineseUi::DispatchKeyPress(const ImeUnitEvent *ev)
{
	int code = static_cast<int>(ev->type);
	if (code > 65545) {
		switch (code) {
		case 65586:
			if (!m_framework->GetPreedit()->IsEmpty()) {
				m_keyHandler->OnSubmit();
			} else {
				m_keyHandler->OnDeleteToStart();
				if (m_predictionActive && !ImeGetCandidateView()->HasCandidateSelection())
					ImeCancelAndClearCandidates();
			}
			break;
		case 65588:
			m_keyHandler->OnCaretMove(1);
			return true;
		case 65589:
			m_keyHandler->OnCaretMove(0);
			return true;
		case 65590:
			if (!m_predictionActive || !m_framework->GetPreedit()->IsEmpty())
				m_keyHandler->OnCaretMove(2);
			else
				ImeGetCandidateView()->SelectPrev();
			break;
		case 65591:
			if (!m_predictionActive || !m_framework->GetPreedit()->IsEmpty())
				m_keyHandler->OnCaretMove(3);
			else
				ImeGetCandidateView()->SelectNext();
			break;
		default:
			break;
		}
		return false;
	}

	if (code > 0x10000) {
		switch (code) {
		case 65537:
			m_keyHandler->OnBackspace();
			if (!m_numberOverlay->m_active && m_keyHandler->IsPredictionReady()) {
				StartPrediction();
			} else if (m_framework->GetPreedit()->IsEmpty() && m_predictionActive &&
				   !ImeGetCandidateView()->HasCandidateSelection()) {
				ImeCancelAndClearCandidates();
			}
			break;
		case 65538:
			if (ImeHasPanelButtonCode(m_panel, 65538)) {
				m_shift.CycleShift();
				UpdatePanelAndShiftVisuals();
			}
			break;
		case 65544:
			m_keyHandler->OnCaretMove(0);
			return true;
		case 65545:
			m_keyHandler->OnCaretMove(1);
			return true;
		default:
			break;
		}
	}
	return false;
	return true;
}

void OskChineseUi::OnKeyPress(const ImeUnitEvent *ev)
{
	if (!DispatchKeyPress(ev))
		return;
	if (!m_numberOverlay->m_active) {
		if (m_keyHandler->IsPredictionReady())
			StartPrediction();
		else if (m_predictionActive && !ImeGetCandidateView()->HasCandidateSelection())
			ImeCancelAndClearCandidates();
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

	if (code > 65608) {
		if (code > 66304) {
			if (code == 66305 || code == 66307 || code == 66309) {
				SwitchLatinInputMode();
				return;
			}
		} else if (code == 65610) {
			SwitchLatinInputMode();
			return;
		}
	} else if (code > 65545) {
		if (code > 65607)
			code = ' ';
	} else if (code > 0x10000) {
		switch (code) {
		case 65537:
		case 65544:
		case 65545:
			return;
		case 65538:
			m_shift.UpdateOnLock();
			UpdatePanelAndShiftVisuals();
			return;
		case 65539:
			m_keyHandler->OnSubmit();
			return;
		case 65540:
			m_framework->Abort();
			return;
		case 65541:
			SwitchLatinInputMode();
			return;
		case 65542:
			if (ev->state == 2 && m_framework->GetPreedit()->IsEmpty() &&
			    m_framework->QueryState(0) != 0) {
				m_keyHandler->OnSubmit();
			} else {
				m_keyHandler->OnEnterKey();
				m_shift.ConsumeAfterChar(static_cast<uint16_t>(code));
				UpdatePanelAndShiftVisuals();
			}
			return;
		case 65543:
			ToggleNumberOverlay();
			return;
		}
	}

	if (code >= 65586 && code < 65636)
		return;
	m_framework->OnInsertChar(static_cast<uint16_t>(code));
	m_shift.ConsumeAfterChar(static_cast<uint16_t>(code));
	UpdatePanelAndShiftVisuals();
}

void OskChineseUi::HandleUrlKeyRelease(const ImeUnitEvent *ev)
{
	int code = static_cast<int>(ev->type);
	SceUInt32 inputType = m_framework->GetInputType();
	(void)inputType;

	if (code > 65545) {
		if (code > 66304) {
			if (code == 66305 || code == 66307 || code == 66309) {
				if (!SwitchUrlInputMode())
					return;
			} else if (!InsertUrlKeyChar(code)) {
				return;
			}
		} else if (code > 65608) {
			if (code == 65610) {
				if (!SwitchUrlInputMode())
					return;
			} else if (!InsertUrlKeyChar(code)) {
				return;
			}
		} else if (code <= 65607) {
			if (!InsertUrlKeyChar(code))
				return;
		} else if (m_predictionActive) {
			ImeGetCandidateView()->SelectPrev();
		} else {
			m_keyHandler->OnKeyChar(' ');
			m_shift.ConsumeAfterChar(' ');
			UpdatePanelAndShiftVisuals();
		}
	} else if (code == ' ' || code == 0x3000) {
		if (!HandleUrlSpace(static_cast<uint16_t>(code)))
			return;
	} else if (code <= 0x10000) {
		if (!InsertUrlKeyChar(code))
			return;
	} else {
		switch (code) {
		case 65537:
			if (m_predictionActive && ImeGetCandidateView()->HasCandidateSelection())
				ImeGetCandidateView()->ClearCandidateSelection();
			return;
		case 65538:
			m_shift.UpdateOnLock();
			UpdatePanelAndShiftVisuals();
			return;
		case 65539:
			m_keyHandler->OnSubmit();
			break;
		case 65540:
			m_keyHandler->OnAbort();
			break;
		case 65541:
			if (!SwitchUrlInputMode())
				return;
			break;
		case 65542:
			if (ImeGetCandidateView()->HasCandidateSelection()) {
				ImeGetCandidateView()->DecideCurrent();
			} else {
				if (m_predictionActive && m_framework->GetPreedit()->IsEmpty() &&
				    !m_numberOverlay->m_active)
					ClearCandidatesAndCancelJobs();
				m_keyHandler->OnEnterKey();
			}
			m_shift.ConsumeAfterChar(static_cast<uint16_t>(code));
			UpdatePanelAndShiftVisuals();
			break;
		case 65543:
			ToggleNumberOverlay();
			return;
		default:
			return;
		}
	}

	if (!m_numberOverlay->m_active && m_keyHandler->IsPredictionReady()) {
		ImeGetCandidateView()->ShowCandidates();
		StartPrediction();
	}
}

inline bool OskChineseUi::DispatchChineseKeyRelease(const ImeUnitEvent *ev)
{
	int code = static_cast<int>(ev->type);

	if (code > 65545) {
		if (code > 65609) {
			if (code == 66306 || code == 66308 || code == 66310) {
				if (ImeHasPanelButtonCode(m_panel, 66306) ||
				    ImeHasPanelButtonCode(m_panel, 66308) ||
				    ImeHasPanelButtonCode(m_panel, 66310)) {
					ImeCancelAndClearCandidates();
					m_mode = 4;
					m_keyHandler->SetDirectMode(1);
					m_shift.state = 0;
					UpdatePanelAndShiftVisuals();
					return true;
				}
				return false;
			}
		} else if (code > 65607) {
			if (code == 65608) {
				if (m_predictionActive)
					ImeGetCandidateView()->SelectPrev();
				else {
					m_keyHandler->OnKeyChar(' ');
					m_shift.ConsumeAfterChar(' ');
					UpdatePanelAndShiftVisuals();
				}
				return true;
			}
			if (ImeHasPanelButtonCode(m_panel, 66306) ||
			    ImeHasPanelButtonCode(m_panel, 66308) ||
			    ImeHasPanelButtonCode(m_panel, 66310)) {
				ImeCancelAndClearCandidates();
				m_mode = 4;
				m_keyHandler->SetDirectMode(1);
				m_shift.state = 0;
				UpdatePanelAndShiftVisuals();
				return true;
			}
			return false;
		}
		if (code >= 65586 && code < 65636)
			return false;
		m_keyHandler->OnKeyChar(static_cast<uint16_t>(code));
		m_shift.ConsumeAfterChar(static_cast<uint16_t>(code));
		UpdatePanelAndShiftVisuals();
		return true;
	}

	if (code == ' ' || code == 0x3000) {
		if (m_numberOverlay->m_active) {
			if (m_predictionActive)
				ImeCancelAndClearCandidates();
			m_keyHandler->OnKeyChar(static_cast<uint16_t>(code));
		} else {
			uint32_t spTex = ImeGetPanelButtonTexId(m_panel, ' ');
			if (spTex == 0x4D6D1EA7u || spTex == 0xBD6C7EFAu) {
				ImeGetCandidateView()->SelectNext();
			} else if (spTex == 0x3059916Au || spTex == 0x784765C8u) {
				ImeGetCandidateView()->SelectPrev();
			} else if (spTex == 0x03694E0Eu || spTex == 0) {
				if (spTex != 0 && m_predictionActive)
					ImeCancelAndClearCandidates();
				m_keyHandler->OnKeyChar(static_cast<uint16_t>(code));
			} else {
				return false;
			}
		}
		m_shift.ConsumeAfterChar(static_cast<uint16_t>(code));
		UpdatePanelAndShiftVisuals();
		return true;
	}

	if (code > 0x10000) {
		switch (code) {
		case 65537:
			if (m_predictionActive && ImeGetCandidateView()->HasCandidateSelection())
				ImeGetCandidateView()->ClearCandidateSelection();
			return false;
		case 65538:
			m_shift.UpdateOnLock();
			UpdatePanelAndShiftVisuals();
			return false;
		case 65539:
			m_keyHandler->OnSubmit();
			return true;
		case 65540:
			m_keyHandler->OnAbort();
			return true;
		case 65541:
			if (ImeHasPanelButtonCode(m_panel, 66306) ||
			    ImeHasPanelButtonCode(m_panel, 66308) ||
			    ImeHasPanelButtonCode(m_panel, 66310)) {
				ImeCancelAndClearCandidates();
				m_mode = 4;
				m_keyHandler->SetDirectMode(1);
				m_shift.state = 0;
				UpdatePanelAndShiftVisuals();
				return true;
			}
			return false;
		case 65542:
			if (ev->state == 2 && m_framework->GetPreedit()->IsEmpty() &&
			    m_framework->QueryState(0) != 0) {
				m_keyHandler->OnSubmit();
				return false;
			}
			if (ImeGetCandidateView()->HasCandidateSelection()) {
				ImeGetCandidateView()->DecideCurrent();
			} else {
				if (m_predictionActive && !m_framework->GetPreedit()->IsEmpty())
					ImeCancelAndClearCandidates();
				m_keyHandler->OnEnterKey();
			}
			m_shift.ConsumeAfterChar(static_cast<uint16_t>(code));
			UpdatePanelAndShiftVisuals();
			return true;
		case 65543: {
			bool active = m_predictionActive;
			uint32_t symTexId = 0xBC3B3817u;
			m_numberOverlay->SetMode(5);
			if (m_mode == 0 || m_mode == 1)
				symTexId = 0x205E0769u;
			else if (m_mode == 2)
				symTexId = 0xF86E8E76u;
			else if (m_mode == 3)
				symTexId = 0x79929909u;
			m_numberOverlay->Toggle(symTexId);
			if (!m_numberOverlay->m_active) {
				if (m_keyHandler->IsPredictionReady()) {
					StartPrediction();
				} else if (active) {
					ImeCandidateList *list =
						m_framework->SetActiveCandidateList(1);
					ImeGetCandidateView()->SetSourceList(list);
				} else {
					ImeCancelAndClearCandidates();
				}
			}
			m_shift.UpdateAutoCaps(m_framework->GetVisible());
			m_shift.state = 0;
			UpdatePanelAndShiftVisuals();
			return false;
		}
		case 65544:
		case 65545:
			return false;
		default:
			break;
		}
	}

	if (code >= 65586 && code < 65636)
		return false;
	m_keyHandler->OnKeyChar(static_cast<uint16_t>(code));
	m_shift.ConsumeAfterChar(static_cast<uint16_t>(code));
	UpdatePanelAndShiftVisuals();
	return true;
}

void OskChineseUi::HandleChineseKeyRelease(const ImeUnitEvent *ev)
{
	if (!DispatchChineseKeyRelease(ev))
		return;
	if (!m_numberOverlay->m_active && m_keyHandler->IsPredictionReady()) {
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
	if (!m_numberOverlay->m_active && ev->type == 65537) {
		ImeGetCandidateView()->ClearEntries();
		m_keyHandler->SetDirectMode(1);
	}
}

bool OskChineseUi::FilterKey(ImeKeyDesc *outDesc, const ImeKeyDesc *srcDesc)
{
	SceUInt32 inputType = m_framework->GetInputType();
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
		uint32_t k = srcDesc->keyCode;
		if (k == ',') {
			outDesc->keyCode = '@';
			outDesc->bgTexId = 0x3CD89040u;
		} else if (k == 0x3002) {
			outDesc->keyCode = '.';
			outDesc->bgTexId = 0x24ABC962u;
		} else if (k == 66305 || k == 66307 || k == 66309) {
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
			m_framework->GetEnterLabel());
	} else if (srcDesc->keyCode == ' ' && m_framework->GetPreedit()->Length() != 0 &&
		   m_predictionActive &&
		   (m_mode != 4 || inputType == 4 || inputType == 5)) {
		outDesc->keyCode = srcDesc->keyCode;
		if (m_lang.GetSubMode() == 2 && inputType != 4 && inputType != 5) {
			outDesc->bgTexId = 0;
		} else if (m_lang.GetLanguageId() == 16) {
			outDesc->bgTexId = (m_shift.state != 0) ? 0x3059916Au : 0xBD6C7EFAu;
		} else {
			outDesc->bgTexId = (m_shift.state != 0) ? 0x784765C8u : 0x4D6D1EA7u;
		}
	}

	if (vshSblAimgrIsDolce() != 0) {
		switch (outDesc->bgTexId) {
		case 0xDEEAC2A7u: outDesc->bgTexId = 0xB8F5D9A7u; break;
		case 0xAB2DA0A8u: outDesc->bgTexId = 0x5EBBE3E4u; break;
		case 0x7968B19Cu: outDesc->bgTexId = 0x2A6C32FFu; break;
		case 0x626234C1u: outDesc->bgTexId = 0x67E255BAu; break;
		default: break;
		}
	}

	return true;
}
