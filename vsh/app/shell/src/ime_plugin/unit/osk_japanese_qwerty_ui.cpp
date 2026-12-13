#include "osk_common.h"
#include "ime_backend_common.h"
#include "osk_key_tables.h"
#include "ime_ui.h"
#include "ime_resource.h"
#include "ime_candidate_widget.h"
#include <kernel.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

extern "C" SceUInt32 vshSblAimgrIsDolce(void);

namespace {

static const uint16_t s_kanaCycleSrc[66] = {
	0x3042, 0x3044, 0x3046, 0x3048, 0x304A, 0x304B, 0x304D, 0x304F,
	0x3051, 0x3053, 0x3055, 0x3057, 0x3059, 0x305B, 0x305D, 0x305F,
	0x3061, 0x3064, 0x3066, 0x3068, 0x306F, 0x3072, 0x3075, 0x3078,
	0x307B, 0x3070, 0x3073, 0x3076, 0x3079, 0x307C, 0x3084, 0x3086,
	0x3088, 0x308F, 0x3041, 0x3043, 0x3045, 0x3047, 0x3049, 0x304C,
	0x304E, 0x3050, 0x3052, 0x3054, 0x3056, 0x3058, 0x305A, 0x305C,
	0x305E, 0x3060, 0x3062, 0x3065, 0x3067, 0x3069, 0x3063, 0x3071,
	0x3074, 0x3077, 0x307A, 0x307D, 0x3083, 0x3085, 0x3087, 0x308E,
	0x30F4, 0,
};

static const uint16_t s_kanaCycleDst[66] = {
	0x3041, 0x3043, 0x3045, 0x3047, 0x3049, 0x304C, 0x304E, 0x3050,
	0x3052, 0x3054, 0x3056, 0x3058, 0x305A, 0x305C, 0x305E, 0x3060,
	0x3062, 0x3063, 0x3067, 0x3069, 0x3070, 0x3073, 0x3076, 0x3079,
	0x307C, 0x3071, 0x3074, 0x3077, 0x307A, 0x307D, 0x3083, 0x3085,
	0x3087, 0x308E, 0x3042, 0x3044, 0x30F4, 0x3048, 0x304A, 0x304B,
	0x304D, 0x304F, 0x3051, 0x3053, 0x3055, 0x3057, 0x3059, 0x305B,
	0x305D, 0x305F, 0x3061, 0x3064, 0x3066, 0x3068, 0x3065, 0x306F,
	0x3072, 0x3075, 0x3078, 0x307B, 0x3084, 0x3086, 0x3088, 0x308F,
	0x3046, 0,
};

static const uint16_t s_jpLatinCaseSrc[] = {
	'a', 'b', 'c', 'd', 'e', 'f', 'g', 'h', 'i', 'j', 'k', 'l', 'm',
	'n', 'o', 'p', 'q', 'r', 's', 't', 'u', 'v', 'w', 'x', 'y', 'z',
	'A', 'B', 'C', 'D', 'E', 'F', 'G', 'H', 'I', 'J', 'K', 'L', 'M',
	'N', 'O', 'P', 'Q', 'R', 'S', 'T', 'U', 'V', 'W', 'X', 'Y', 'Z', 0,
};

static const uint16_t s_jpLatinCaseDst[] = {
	'A', 'B', 'C', 'D', 'E', 'F', 'G', 'H', 'I', 'J', 'K', 'L', 'M',
	'N', 'O', 'P', 'Q', 'R', 'S', 'T', 'U', 'V', 'W', 'X', 'Y', 'Z',
	'a', 'b', 'c', 'd', 'e', 'f', 'g', 'h', 'i', 'j', 'k', 'l', 'm',
	'n', 'o', 'p', 'q', 'r', 's', 't', 'u', 'v', 'w', 'x', 'y', 'z', 0,
};

static const uint16_t s_ideographicSpace[2] = { 0x3000, 0 };

struct JpPanelTableGroup {
	ImeKeyTable primary;
	ImeKeyTable overlay;
	int layoutId;
};

static JpPanelTableGroup s_jpQwertyLayouts[2][2][4] = {
	{
		{
			{ g_oskJpQwertyKanaUpperTable, g_oskJpKanaRightUpperTable, 4 },
			{ g_oskJpQwertyKanaLowerTable, g_oskJpKanaRightLowerTable, 4 },
			{ g_oskQwertyLowerTable, g_oskJpLatinRightLowerTable, 0 },
			{ g_oskQwertyUpperTable, g_oskJpLatinRightUpperTable, 0 },
		},
		{
			{ g_oskJpQwertyKanaUpperTable, g_oskJpKanaRightSingleUpperTable, 4 },
			{ g_oskJpQwertyKanaLowerTable, g_oskJpKanaRightSingleLowerTable, 4 },
			{ g_oskQwertyLowerTable, g_oskJpLatinRightSingleLowerTable, 0 },
			{ g_oskQwertyUpperTable, g_oskJpLatinRightSingleUpperTable, 0 },
		},
	},
	{
		{
			{ g_oskJpFlickMobileLeftTable, g_oskJpFlickMobileRightTable, 5 },
			{ { 0, NULL }, { 0, NULL }, 0 },
			{ g_oskJpMobileKanaTable, g_oskJpMobileRightBaseTable, 6 },
			{ g_oskJpMobileRomajiKanaTable, g_oskJpMobileRightBaseTable, 6 },
		},
		{
			{ g_oskJpFlickMobileLeftTable, g_oskJpFlickRightTable, 5 },
			{ { 0, NULL }, { 0, NULL }, 0 },
			{ g_oskJpMobileKanaTable, g_oskJpMobileRightAlphaTable, 6 },
			{ g_oskJpMobileRomajiKanaTable, g_oskJpMobileRightAlphaTable, 6 },
		},
	},
};

} // namespace

OskJapaneseQwertyUi::OskJapaneseQwertyUi()
	: m_mode(0), m_savedInputType(0), m_numberOverlay(NULL),
	  m_keyHandler(NULL), m_predictionActive(false),
	  m_lastCycleChar(0), m_lastReleasedKey(0)
{
	m_shift.state = 0;
	m_shift.autoCapsEnabled = false;
	sce_paf_memset(m_panels, 0, sizeof(m_panels));
}

OskJapaneseQwertyUi::~OskJapaneseQwertyUi()
{
}

void OskJapaneseQwertyUi::UpdatePanelAndShiftVisuals()
{
	if (!m_numberOverlay->m_active) {
		switch (m_mode) {
		case 0:
		case 2:
			SwitchPanel((m_shift.state != 0) ? m_panels[1] : m_panels[0]);
			break;
		case 1:
		case 3:
			SwitchPanel((m_shift.state != 0) ? m_panels[3] : m_panels[2]);
			break;
		default:
			SwitchPanel((m_shift.state != 0) ? m_panels[1] : m_panels[0]);
			break;
		}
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

void OskJapaneseQwertyUi::StartPrediction()
{
	ImeGetCandidateView()->GetPredictionJobQueue()->CancelAllItems();
	paf::common::SharedPtr<paf::job::JobItem> job(
		new (ImeGetHeap()) SceImePredictionJobItem(this, m_keyHandler));
	ImeGetCandidateView()->GetPredictionJobQueue()->Enqueue(job);
}

void OskJapaneseQwertyUi::DispatchConversionText(int keycode)
{
	paf::wstring outText;
	bool ok = false;
	ImeJapaneseBackend *jpBackend = static_cast<ImeJapaneseBackend *>(m_keyHandler);

	switch (keycode) {
	case 65601:
		ok = jpBackend->GetConversionText(0, &outText);
		break;
	case 65602:
		ok = jpBackend->GetConversionText(1, &outText);
		break;
	case 65603:
		ok = jpBackend->GetConversionText(2, &outText);
		break;
	case 65604:
		ok = jpBackend->GetConversionText(3, &outText);
		break;
	case 65605:
		ok = jpBackend->GetConversionText(4, &outText);
		break;
	default:
		break;
	}

	if (ok)
		ImeGetCandidateView()->JumpToPrefix(&outText);
}

void OskJapaneseQwertyUi::OnFocusEnable()
{
	ImeBackendCreateParam param;
	param.backendId = 13;
	param.framework = m_framework;
	param.mode = 4;
	m_keyHandler = ImeCreateUnitKeyHandler(&param);
}

void OskJapaneseQwertyUi::OnFocusDisable()
{
	if (m_keyHandler != NULL) {
		ImeDestroyUnitKeyHandler(m_keyHandler);
		m_keyHandler = NULL;
	}
}

void OskJapaneseQwertyUi::OnActivate()
{
	ImeFrameworkInterface *fw = m_framework;
	m_savedInputType = fw->GetInputType();
	m_lastReleasedKey = 0;
	m_lastCycleChar = 0;

	ImeGetCandidateView()->SetCandidateListener(this);

	if (fw->GetInputType() != 0 || fw->QueryState(5) != 0) {
		switch (m_lang.GetSubMode()) {
		case 1:
			m_mode = 1;
			break;
		case 2:
			m_mode = 3;
			break;
		default:
			break;
		}
		m_keyHandler->SetDirectMode(1);
	} else {
		switch (m_lang.GetSubMode()) {
		case 1:
			m_mode = 0;
			break;
		case 2:
			m_mode = 2;
			break;
		default:
			break;
		}
		m_keyHandler->SetDirectMode(0);
	}

	m_shift.state = 0;
	UpdatePanelAndShiftVisuals();
	m_numberOverlay->CloseOverlay();
	ImeCandidateView *cand = ImeGetCandidateView();
	if (cand != NULL) {
		cand->ClearEntries();
		cand->ClearCandidateSelection();
	}
}

void OskJapaneseQwertyUi::OnDeactivate()
{
	ImeGetCandidateView()->SetCandidateListener(NULL);
}

void OskJapaneseQwertyUi::GetLanguageName(uint16_t *buf, int maxLen)
{
	ImeResource *res = ImeResource::GetInstance();
	ImeString nameStr(maxLen);
	nameStr.Assign(reinterpret_cast<const uint16_t *>(res->GetString(0x904C585Au)));
	switch (m_lang.GetSubMode()) {
	case 1:
		nameStr.Append(s_ideographicSpace);
		nameStr.Append(reinterpret_cast<const uint16_t *>(res->GetString(0x1C0214AFu)));
		break;
	case 2:
		nameStr.Append(s_ideographicSpace);
		nameStr.Append(reinterpret_cast<const uint16_t *>(res->GetString(0x9155B3D8u)));
		break;
	default:
		break;
	}
	nameStr.CopyTo(buf, maxLen - 1);
}

void OskJapaneseQwertyUi::OnOpen()
{
	ImeFrameworkInterface *fw = m_framework;
	ImeGetCandidateView();
	if (fw->GetPreedit()->Length() != 0) {
		m_keyHandler->OnCaretChanged(fw->GetPreeditCaret());
		if (!m_numberOverlay->m_active && m_keyHandler->IsPredictionReady())
			StartPrediction();
	} else {
		if (!m_numberOverlay->m_active) {
			ImeCandidateView *cand = ImeGetCandidateView();
			if (cand != NULL) {
				cand->ClearEntries();
				cand->ClearCandidateSelection();
			}
		}
		m_keyHandler->OnCaretMoved();
	}
}

void OskJapaneseQwertyUi::OnPreeditSubmitted()
{
	m_keyHandler->OnClear();
	if (!m_numberOverlay->m_active)
		ImeCancelAndClearCandidates();
}

void OskJapaneseQwertyUi::Prepare()
{
	ImeFrameworkInterface *fw = m_framework;
	UpdateCandidateLayout(0);

	if (fw->GetInputType() == 0 && fw->QueryState(5) == 0) {
		switch (m_lang.GetSubMode()) {
		case 1:
			m_mode = 0;
			break;
		case 2:
			m_mode = 2;
			break;
		default:
			break;
		}
	} else {
		switch (m_lang.GetSubMode()) {
		case 1:
			m_mode = 1;
			break;
		case 2:
			m_mode = 3;
			break;
		default:
			break;
		}
	}

	int flickIdx = 0;
	switch (m_mode) {
	case 0:
	case 1:
		flickIdx = 0;
		break;
	case 2:
	case 3:
		flickIdx = 1;
		break;
	default:
		flickIdx = 0;
		break;
	}
	if (fw->QueryState(2) != 0) {
		for (int i = 0; i < 4; ++i) {
			m_panels[i] = ImeAddLayeredPanel(
				this, this,
				&s_jpQwertyLayouts[flickIdx][1][i].primary,
				&s_jpQwertyLayouts[flickIdx][1][i].overlay,
				static_cast<uint32_t>(s_jpQwertyLayouts[flickIdx][1][i].layoutId));
		}
	} else {
		for (int i = 0; i < 4; ++i) {
			m_panels[i] = ImeAddLayeredPanel(
				this, this,
				&s_jpQwertyLayouts[flickIdx][0][i].primary,
				&s_jpQwertyLayouts[flickIdx][0][i].overlay,
				static_cast<uint32_t>(s_jpQwertyLayouts[flickIdx][0][i].layoutId));
		}
	}

	for (int i = 0; i < 4; ++i) {
		if (m_panels[i] != NULL)
			ImeSetPanelKeyFilter(m_panels[i], this);
	}

	if (fw->GetInputType() == 0)
		SwitchPanel(m_panels[0]);
	else
		SwitchPanel(m_panels[2]);

	m_numberOverlay = new (ImeGetHeap()) ImeNumberOverlayPanel(
		this, this, m_lang.GetLanguageId());
}

void OskJapaneseQwertyUi::Release()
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

void OskJapaneseQwertyUi::OnCandidateDecided(int index, const ImeCandidateEntry *entry)
{
	(void)index;
	m_keyHandler->SelectCandidate(entry);
	if (m_keyHandler->IsPredictionReady())
		StartPrediction();
}

void OskJapaneseQwertyUi::OnCandidateModeChanged(bool expanded)
{
	if (m_framework->GetPreedit()->IsEmpty())
		ImeSetPanelButtonTexId(m_panel, 65542,
				       ImeResource::GetInstance()->GetLayoutId(
					       m_lang.GetLanguageId(), m_framework->GetEnterLabel()));
	else
		ImeSetPanelButtonTexId(m_panel, 65542, 0xD4831960u);

	if (m_numberOverlay->m_active)
		return;

	if (m_panel != NULL) {
		int spaceCode = ' ';
		if (ImeHasPanelButtonCode(m_panel, 0x3000))
			spaceCode = 0x3000;
		if (!expanded || m_framework->GetPreedit()->IsEmpty()) {
			uint32_t texId = 0x1CF9DBF7u;
			if (m_lang.GetSubMode() == 2)
				texId = 0x53D08007u;
			ImeSetPanelButtonTexId(m_panel, spaceCode, texId);
		} else {
			ImeSetPanelButtonTexId(m_panel, spaceCode,
					       m_shift.state != 0 ? 0x78F21F84u : 0x8D13C55Eu);
		}
	}
	m_predictionActive = expanded;
}

void OskJapaneseQwertyUi::UpdateCandidateLayout(int mode)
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

void OskJapaneseQwertyUi::OnKeyPress(const ImeUnitEvent *ev)
{
	int code = static_cast<int>(ev->type);
	switch (code) {
	case 65538:
		if (ImeHasPanelButtonCode(m_panel, 65538)) {
			m_shift.CycleShift();
			UpdatePanelAndShiftVisuals();
		}
		break;
	case 65544:
	case 65589:
		m_keyHandler->OnCaretMove(0);
		if (!m_numberOverlay->m_active) {
			if (m_keyHandler->IsPredictionReady()) {
				StartPrediction();
			} else if (m_predictionActive &&
				   m_framework->GetPreedit()->IsEmpty()) {
				ImeCancelAndClearCandidates();
			}
		}
		break;
	case 65545:
	case 65588:
		m_keyHandler->OnCaretMove(1);
		if (!m_numberOverlay->m_active) {
			if (m_keyHandler->IsPredictionReady()) {
				StartPrediction();
			} else if (m_predictionActive &&
				   m_framework->GetPreedit()->IsEmpty()) {
				ImeCancelAndClearCandidates();
			}
		}
		break;
	case 65537:
		m_keyHandler->OnBackspace();
		if (!m_numberOverlay->m_active) {
			if (m_keyHandler->IsPredictionReady()) {
				StartPrediction();
			} else if (m_predictionActive &&
				   !ImeGetCandidateView()->HasCandidateSelection()) {
				ImeCancelAndClearCandidates();
			}
		}
		break;
	case 65594:
		m_keyHandler->OnDelete();
		if (!m_numberOverlay->m_active) {
			if (m_keyHandler->IsPredictionReady()) {
				StartPrediction();
			} else if (m_predictionActive &&
				   !ImeGetCandidateView()->HasCandidateSelection()) {
				ImeCancelAndClearCandidates();
			}
		}
		break;
	case 65586:
		if (m_framework->GetPreedit()->IsEmpty()) {
			m_keyHandler->OnSubmit();
		} else {
			m_keyHandler->OnDeleteToStart();
			if (!m_numberOverlay->m_active) {
				if (m_keyHandler->IsPredictionReady()) {
					StartPrediction();
				} else if (m_predictionActive &&
					   !ImeGetCandidateView()->HasCandidateSelection()) {
					ImeCancelAndClearCandidates();
				}
			}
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
	case 65611:
		ImeCancelAndClearCandidates();
		if (m_framework->IsHidNativeLayout()) {
			m_mode = 0;
			m_keyHandler->SetDirectMode(0);
		} else {
			m_mode = 1;
			m_keyHandler->SetDirectMode(1);
		}
		m_shift.state = 0;
		break;
	case 65609:
		ImeCancelAndClearCandidates();
		m_mode = 1;
		m_keyHandler->SetDirectMode(1);
		m_shift.state = 0;
		break;
	case 65610:
		ImeCancelAndClearCandidates();
		m_mode = 0;
		m_keyHandler->SetDirectMode(0);
		m_shift.state = 0;
		break;
	case 65592:
	case 65593:
		break;
	case 65601:
	case 65602:
	case 65603:
	case 65604:
	case 65605:
		DispatchConversionText(code);
		break;
	default:
		break;
	}
}

void OskJapaneseQwertyUi::HandleRomajiOrLatinRelease(const ImeUnitEvent *ev)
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
		m_keyHandler->OnAbort();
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
	case 66050:
		if (ImeHasPanelButtonCode(m_panel, 66050)) {
			if (m_mode == 1)
				m_mode = 0;
			else if (m_mode == 3)
				m_mode = 2;
			m_keyHandler->SetDirectMode(0);
			m_shift.state = 0;
			UpdatePanelAndShiftVisuals();
		}
		return;
	case 65543: {
		bool active = m_predictionActive;
		m_numberOverlay->SetMode(1);
		m_numberOverlay->Toggle(0xBC3B3817u);
		if (!m_numberOverlay->m_active) {
			if (m_keyHandler->IsPredictionReady()) {
				StartPrediction();
			} else if (active) {
				ImeGetCandidateView()->SetSourceList(
					m_framework->SetActiveCandidateList(1));
			} else {
				ImeCandidateView *cand = ImeGetCandidateView();
				if (cand != NULL) {
					cand->ClearEntries();
					cand->ClearCandidateSelection();
				}
			}
		}
		m_shift.UpdateAutoCaps(m_framework->GetVisible());
		m_shift.state = 0;
		UpdatePanelAndShiftVisuals();
		return;
	}
	case 66088: {
		{
			ImeString pre(90);
			for (int i = 0; s_kanaCycleSrc[i] != 0; ++i) {
				pre.Assign(m_framework->GetPreedit()->Data());
				int caret = static_cast<int>(m_framework->GetPreeditCaret());
				const uint16_t *preBuf = pre.Data();
				if (s_kanaCycleSrc[i] == preBuf[caret - 1]) {
					m_keyHandler->OnBackspace();
					m_keyHandler->OnKeyChar(s_kanaCycleDst[i]);
				}
			}
		}
		m_shift.ConsumeAfterChar(static_cast<uint16_t>(code));
		UpdatePanelAndShiftVisuals();
		return;
	}
	case 65608:
		code = ' ';
		break;
	default:
		break;
	}

	if (code >= 65586 && code < 65636)
		return;
	m_keyHandler->OnKeyChar(static_cast<uint16_t>(code));
	m_shift.ConsumeAfterChar(static_cast<uint16_t>(code));
	UpdatePanelAndShiftVisuals();
}

inline bool OskJapaneseQwertyUi::DispatchQwertyKanaRelease(const ImeUnitEvent *ev)
{
	int code = static_cast<int>(ev->type);
	ImeFrameworkInterface *fw = m_framework;

	switch (code) {
	case 65544:
	case 65545:
		return false;
	case 65537:
		if (ImeGetCandidateView()->HasCandidateSelection())
			ImeGetCandidateView()->ClearCandidateSelection();
		return false;
	case 65539:
		m_keyHandler->OnSubmit();
		return true;
	case 65538:
		m_shift.UpdateOnLock();
		UpdatePanelAndShiftVisuals();
		return false;
	case 65540:
		m_keyHandler->OnAbort();
		return true;
	case 65542:
		if (ImeGetCandidateView()->HasCandidateSelection()) {
			ImeGetCandidateView()->DecideCurrent();
		} else {
			if (m_predictionActive && m_framework->GetPreedit()->IsEmpty()) {
				if (!m_numberOverlay->m_active)
					ImeCancelAndClearCandidates();
				m_keyHandler->OnEnterKey();
			} else if (ev->state == 2 && fw->GetPreedit()->IsEmpty() &&
				   fw->QueryState(0) != 0) {
				m_keyHandler->OnSubmit();
				return false;
			} else {
				m_keyHandler->OnEnterKey();
			}
		}
		m_shift.ConsumeAfterChar(static_cast<uint16_t>(code));
		UpdatePanelAndShiftVisuals();
		if (ev->state == 2 && fw->GetPreedit()->IsEmpty()) {
			ImeCancelAndClearCandidates();
			return false;
		}
		return true;
	case 65541:
	case 66050:
		if (!ImeHasPanelButtonCode(m_panel, 66050))
			return false;
		ImeCancelAndClearCandidates();
		if (m_mode == 1)
			m_mode = 0;
		else if (m_mode == 3)
			m_mode = 2;
		m_keyHandler->SetDirectMode(0);
		m_shift.state = 0;
		UpdatePanelAndShiftVisuals();
		return true;
	case 65543: {
		bool active = m_predictionActive;
		m_numberOverlay->SetMode(1);
		m_numberOverlay->Toggle(0xBC3B3817u);
		if (!m_numberOverlay->m_active) {
			if (m_keyHandler->IsPredictionReady()) {
				StartPrediction();
			} else if (active) {
				ImeGetCandidateView()->SetSourceList(
					m_framework->SetActiveCandidateList(1));
			} else {
				ImeCandidateView *cand = ImeGetCandidateView();
				if (cand != NULL) {
					cand->ClearEntries();
					cand->ClearCandidateSelection();
				}
			}
		}
		m_shift.UpdateAutoCaps(m_framework->GetVisible());
		m_shift.state = 0;
		UpdatePanelAndShiftVisuals();
		return false;
	}
	case 66088: {
		{
			ImeString pre(90);
			for (int i = 0; s_jpLatinCaseSrc[i] != 0; ++i) {
				pre.Assign(m_framework->GetPreedit()->Data());
				int caret = static_cast<int>(m_framework->GetPreeditCaret());
				const uint16_t *preBuf = pre.Data();
				if (s_jpLatinCaseSrc[i] == preBuf[caret - 1]) {
					m_keyHandler->OnBackspace();
					m_keyHandler->OnKeyChar(s_jpLatinCaseDst[i]);
				}
			}
		}
		m_shift.ConsumeAfterChar(static_cast<uint16_t>(code));
		UpdatePanelAndShiftVisuals();
		return true;
	}
	case ' ':
	case 0x3000:
		if (m_numberOverlay->m_active) {
			if (m_predictionActive)
				ImeCancelAndClearCandidates();
			m_keyHandler->OnKeyChar(static_cast<uint16_t>(code));
		} else if (m_predictionActive) {
			if (!fw->GetPreedit()->IsEmpty()) {
				if (m_shift.state != 0)
					ImeGetCandidateView()->SelectPrev();
				else
					ImeGetCandidateView()->SelectNext();
				m_shift.ConsumeAfterChar(static_cast<uint16_t>(code));
				UpdatePanelAndShiftVisuals();
				return false;
			}
			ImeCancelAndClearCandidates();
			m_keyHandler->OnKeyChar(static_cast<uint16_t>(code));
		} else {
			m_keyHandler->OnKeyChar(static_cast<uint16_t>(code));
		}
		m_shift.ConsumeAfterChar(static_cast<uint16_t>(code));
		UpdatePanelAndShiftVisuals();
		return true;
	case 65608:
		if (!m_predictionActive) {
			m_keyHandler->OnKeyChar(' ');
			m_shift.ConsumeAfterChar(' ');
			UpdatePanelAndShiftVisuals();
			return false;
		}
		ImeGetCandidateView()->SelectPrev();
		return true;
	default:
		if (code >= 65586 && code < 65636)
			return false;
		m_keyHandler->OnKeyChar(static_cast<uint16_t>(code));
		m_shift.ConsumeAfterChar(static_cast<uint16_t>(code));
		UpdatePanelAndShiftVisuals();
		return true;
	}
}

void OskJapaneseQwertyUi::HandleQwertyKanaRelease(const ImeUnitEvent *ev)
{
	if (!DispatchQwertyKanaRelease(ev))
		return;
	if (!m_numberOverlay->m_active && m_keyHandler->IsPredictionReady()) {
		ImeGetCandidateView()->ShowCandidates();
		StartPrediction();
	}
}

inline bool OskJapaneseQwertyUi::DispatchFlickKanaRelease(const ImeUnitEvent *ev)
{
	ImeFrameworkInterface *fw = m_framework;
	int code = static_cast<int>(ev->type);
	fw->GetInputType();

	switch (code) {
	case ' ':
	case 0x3000:
		if (m_numberOverlay->m_active) {
			if (m_predictionActive)
				ImeCancelAndClearCandidates();
			m_keyHandler->OnKeyChar(static_cast<uint16_t>(code));
		} else {
			uint32_t spTex = ImeGetPanelButtonTexId(m_panel, ' ');
			if (spTex == 0)
				spTex = ImeGetPanelButtonTexId(m_panel, 0x3000);
			switch (spTex) {
			case 0x1CF9DBF7u:
			case 0x53D08007u: {
				if (m_predictionActive)
					ImeCancelAndClearCandidates();
				uint16_t sp = (ev->state != 2 && m_shift.state != 0) ? ' ' : 0x3000;
				m_keyHandler->OnKeyChar(sp);
				break;
			}
			case 0x78F21F84u:
				ImeGetCandidateView()->SelectPrev();
				break;
			case 0x8D13C55Eu:
				ImeGetCandidateView()->SelectNext();
				break;
			default:
				return false;
			}
		}
		m_shift.ConsumeAfterChar(static_cast<uint16_t>(code));
		UpdatePanelAndShiftVisuals();
		if (ev->state == 2)
			return false;
		return true;
	case 65537:
		if (m_predictionActive) {
			ImeCandidateView *cand = ImeGetCandidateView();
			if (cand->HasCandidateSelection())
				cand->ClearCandidateSelection();
		}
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
	case 66049:
		if (ImeHasPanelButtonCode(m_panel, 66049)) {
			ImeCancelAndClearCandidates();
			if (m_mode == 0)
				m_mode = 1;
			else if (m_mode == 2)
				m_mode = 3;
			m_keyHandler->SetDirectMode(1);
			m_shift.state = 0;
			UpdatePanelAndShiftVisuals();
		}
		return false;
	case 65542:
		if (ImeGetCandidateView()->HasCandidateSelection()) {
			ImeGetCandidateView()->DecideCurrent();
		} else {
			if (m_predictionActive && m_framework->GetPreedit()->IsEmpty()) {
				if (!m_numberOverlay->m_active)
					ImeCancelAndClearCandidates();
				m_keyHandler->OnEnterKey();
			} else if (ev->state == 2 && fw->GetPreedit()->IsEmpty() &&
				   fw->QueryState(0) != 0) {
				m_keyHandler->OnSubmit();
				return false;
			} else {
				m_keyHandler->OnEnterKey();
			}
		}
		m_shift.ConsumeAfterChar(static_cast<uint16_t>(code));
		UpdatePanelAndShiftVisuals();
		if (ev->state != 2)
			return true;
		if (!fw->GetPreedit()->IsEmpty())
			return true;
		ImeCancelAndClearCandidates();
		return false;
	case 65543: {
		bool active = m_predictionActive;
		m_numberOverlay->SetMode(3);
		m_numberOverlay->Toggle(0xE31E45F3u);
		if (!m_numberOverlay->m_active) {
			if (m_keyHandler->IsPredictionReady()) {
				StartPrediction();
			} else if (active) {
				ImeGetCandidateView()->SetSourceList(
					m_framework->SetActiveCandidateList(1));
			} else {
				ImeCandidateView *cand = ImeGetCandidateView();
				if (cand != NULL) {
					cand->ClearEntries();
					cand->ClearCandidateSelection();
				}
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
	case 65608:
		if (!m_predictionActive) {
			m_keyHandler->OnKeyChar(' ');
			m_shift.ConsumeAfterChar(' ');
			UpdatePanelAndShiftVisuals();
			return false;
		}
		ImeGetCandidateView()->SelectPrev();
		return true;
	case 66088: {
		{
			ImeString pre(90);
			pre.Assign(m_framework->GetPreedit()->Data());
			uint32_t caret = m_framework->GetPreeditCaret();
			for (int i = 0; s_kanaCycleSrc[i] != 0; ++i) {
				if (s_kanaCycleSrc[i] == pre.Data()[caret - 1]) {
					m_keyHandler->OnBackspace();
					m_keyHandler->OnKeyChar(s_kanaCycleDst[i]);
					break;
				}
			}
		}
		m_shift.ConsumeAfterChar(static_cast<uint16_t>(code));
		UpdatePanelAndShiftVisuals();
		return true;
	}
	case 66089: {
		uint16_t ch = 0x3001;
		if (m_lastReleasedKey == 66089) {
			ch = (m_lastCycleChar == 0x3001) ? 0x3002 : 0x3001;
			m_keyHandler->OnBackspace();
		}
		m_lastCycleChar = ch;
		m_keyHandler->OnKeyChar(ch);
		m_shift.ConsumeAfterChar(static_cast<uint16_t>(code));
		UpdatePanelAndShiftVisuals();
		return true;
	}
	case 66090: {
		uint16_t ch = 0x003F;
		if (m_lastReleasedKey == 66090) {
			ch = (m_lastCycleChar == 0x003F) ? 0x0021 : 0x003F;
			m_keyHandler->OnBackspace();
		}
		m_lastCycleChar = ch;
		m_keyHandler->OnKeyChar(ch);
		m_shift.ConsumeAfterChar(static_cast<uint16_t>(code));
		UpdatePanelAndShiftVisuals();
		return true;
	}
	default:
		if (code >= 65586 && code < 65636)
			return false;
		m_keyHandler->OnKeyChar(static_cast<uint16_t>(code));
		m_shift.ConsumeAfterChar(static_cast<uint16_t>(code));
		UpdatePanelAndShiftVisuals();
		return true;
	}
}

void OskJapaneseQwertyUi::HandleFlickKanaRelease(const ImeUnitEvent *ev)
{
	if (!DispatchFlickKanaRelease(ev))
		return;
	if (!m_numberOverlay->m_active && m_keyHandler->IsPredictionReady()) {
		ImeGetCandidateView()->ShowCandidates();
		StartPrediction();
	}
}

void OskJapaneseQwertyUi::DispatchKanaRelease(const ImeUnitEvent *ev)
{
	SceUInt32 inputType = m_framework->GetInputType();
	switch (m_mode) {
	case 0:
	case 2:
		HandleFlickKanaRelease(ev);
		break;
	case 1:
	case 3:
		if (inputType == 4 || inputType == 5)
			HandleQwertyKanaRelease(ev);
		else
			HandleRomajiOrLatinRelease(ev);
		break;
	default:
		ImeFailAbort();
		break;
	}
}

void OskJapaneseQwertyUi::OnKeyRelease(const ImeUnitEvent *ev)
{
	if (ev->code != 0) {
		uint16_t str[3] = {
			static_cast<uint16_t>(ev->type),
			static_cast<uint16_t>(ev->code),
			0,
		};
		m_keyHandler->OnDeadKeyCompose(str);
	} else {
		DispatchKanaRelease(ev);
	}
	m_lastReleasedKey = ev->type;
}

void OskJapaneseQwertyUi::OnKeyRepeat(const ImeUnitEvent *ev)
{
}

bool OskJapaneseQwertyUi::FilterKey(ImeKeyDesc *outDesc, const ImeKeyDesc *srcDesc)
{
	ImeFrameworkInterface *fw = m_framework;
	SceUInt32 inputType = fw->GetInputType();
	*outDesc = *srcDesc;

	if (inputType == 4) {
		if (srcDesc->keyCode == 0x3001) {
			outDesc->keyCode = '/';
			outDesc->bgTexId = 0x9175E85Eu;
		} else if (srcDesc->keyCode == ',') {
			if (m_mode == 3) {
				outDesc->keyCode = '-';
				outDesc->bgTexId = 0xC7FB7964u;
			} else {
				outDesc->keyCode = '/';
				outDesc->bgTexId = 0x9175E85Eu;
			}
		} else if (srcDesc->keyCode == 0x3002) {
			outDesc->keyCode = '.';
			outDesc->bgTexId = 0x24ABC962u;
		}
	} else if (inputType == 5) {
		if (srcDesc->keyCode == 0x3001) {
			outDesc->keyCode = '@';
			outDesc->bgTexId = 0x3CD89040u;
		} else if (srcDesc->keyCode == ',') {
			if (m_mode == 3) {
				outDesc->keyCode = '-';
				outDesc->bgTexId = 0xC7FB7964u;
			} else {
				outDesc->keyCode = '@';
				outDesc->bgTexId = 0x3CD89040u;
			}
		} else if (srcDesc->keyCode == 66050) {
			return false;
		}
	}

	if (srcDesc->keyCode == 65542) {
		if (m_framework->GetPreedit()->IsEmpty()) {
			outDesc->bgTexId = ImeResource::GetInstance()->GetLayoutId(
				static_cast<int>(m_lang.GetLanguageId()),
				fw->GetEnterLabel());
		} else {
			outDesc->bgTexId = 0xD4831960u;
		}
	} else if (srcDesc->keyCode == ' ' || srcDesc->keyCode == 0x3000) {
		if (!fw->GetPreedit()->IsEmpty() && m_predictionActive &&
		    (m_mode == 0 || m_framework->GetInputType() == 4 || m_framework->GetInputType() == 5)) {
			outDesc->keyCode = srcDesc->keyCode;
			if (m_shift.state != 0)
				outDesc->bgTexId = 0x78F21F84u;
			else
				outDesc->bgTexId = 0x8D13C55Eu;
		}
	}

	if (vshSblAimgrIsDolce() != 0) {
		switch (outDesc->bgTexId) {
		case 0xEC38E541u:
			outDesc->bgTexId = 0x1396A3BBu;
			break;
		case 0xB757D0BBu:
			outDesc->bgTexId = 0xE770B9DEu;
			break;
		default:
			break;
		}
	}

	return true;
}
