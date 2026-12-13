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

static const JpPanelTableGroup s_jpQwertyLayouts[2][2][4] = {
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

void OskJapaneseQwertyUi::StartPrediction()
{
	ImeEnqueuePredictionJob(this, m_keyHandler);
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
	SceUInt32 inputType = m_framework->GetInputType();
	m_savedInputType = inputType;
	m_lastReleasedKey = 0;
	m_lastCycleChar = 0;

	ImeGetCandidateView()->SetCandidateListener(this);
	uint32_t subMode = m_lang.GetSubMode();

	if (inputType != 0 || m_framework->QueryState(5) != 0) {
		if (subMode == 1)
			m_mode = 1;
		else if (subMode == 2)
			m_mode = 3;
		m_keyHandler->SetDirectMode(1);
	} else {
		if (subMode == 1)
			m_mode = 0;
		else if (subMode == 2)
			m_mode = 2;
		m_keyHandler->SetDirectMode(0);
	}

	m_shift.state = 0;
	UpdatePanelAndShiftVisuals();
	m_numberOverlay->CloseOverlay();
	ImeCancelAndClearCandidates();
}

void OskJapaneseQwertyUi::OnDeactivate()
{
	ImeGetCandidateView()->SetCandidateListener(NULL);
}

int OskJapaneseQwertyUi::GetLanguageName(uint16_t *buf, int maxLen)
{
	ImeResource *res = ImeResource::GetInstance();
	ImeString nameStr(static_cast<uint16_t>(maxLen));
	nameStr.Assign(reinterpret_cast<const uint16_t *>(res->GetString(0x904C585Au)));
	uint32_t subMode = m_lang.GetSubMode();
	if (subMode == 1) {
		nameStr.Append(s_ideographicSpace);
		nameStr.Append(reinterpret_cast<const uint16_t *>(res->GetString(0x1C0214AFu)));
	} else if (subMode == 2) {
		nameStr.Append(s_ideographicSpace);
		nameStr.Append(reinterpret_cast<const uint16_t *>(res->GetString(0x9155B3D8u)));
	}
	nameStr.CopyTo(buf, maxLen - 1);
	return 0;
}

void OskJapaneseQwertyUi::OnOpen()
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

void OskJapaneseQwertyUi::OnPreeditSubmitted()
{
	m_keyHandler->OnClear();
	if (!m_numberOverlay->m_active)
		ImeCancelAndClearCandidates();
}

int OskJapaneseQwertyUi::Prepare()
{
	SceUInt32 inputType = m_framework->GetInputType();
	UpdateCandidateLayout(0);

	if (inputType != 0 || m_framework->QueryState(5) != 0) {
		if (m_lang.GetSubMode() == 1)
			m_mode = 1;
		else if (m_lang.GetSubMode() == 2)
			m_mode = 3;
	} else {
		if (m_lang.GetSubMode() == 1)
			m_mode = 0;
		else if (m_lang.GetSubMode() == 2)
			m_mode = 2;
	}

	int flickIdx = (m_mode == 2 || m_mode == 3) ? 1 : 0;
	int singleLineIdx = (m_framework->QueryState(2) != 0) ? 1 : 0;
	for (int i = 0; i < 4; ++i) {
		const JpPanelTableGroup &grp = s_jpQwertyLayouts[flickIdx][singleLineIdx][i];
		m_panels[i] = ImeAddLayeredPanel(
			this, this, &grp.primary, &grp.overlay, static_cast<uint8_t>(grp.layoutId));
		if (m_panels[i] != NULL)
			ImeSetPanelKeyFilter(m_panels[i], this);
	}

	if (m_framework->GetInputType() != 0)
		SwitchPanel(m_panels[2]);
	else
		SwitchPanel(m_panels[0]);

	m_numberOverlay = new (ImeGetHeap()) ImeNumberOverlayPanel(
		this, this, m_lang.GetLanguageId());
	return 0;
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

inline bool OskJapaneseQwertyUi::DispatchKeyPress(const ImeUnitEvent *ev)
{
	int code = static_cast<int>(ev->type);
	if (code > 65545) {
		switch (code) {
		case 65586:
			if (!m_framework->GetPreedit()->IsEmpty()) {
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
		case 65594:
			m_keyHandler->OnDelete();
			return true;
		case 65601:
		case 65602:
		case 65603:
		case 65604:
		case 65605:
			DispatchConversionText(code);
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
		case 65611:
			ImeCancelAndClearCandidates();
			m_mode = m_framework->IsHidNativeLayout() ? 0 : 1;
			m_keyHandler->SetDirectMode(m_mode);
			m_shift.state = 0;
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
			if (!m_numberOverlay->m_active) {
				if (m_keyHandler->IsPredictionReady()) {
					StartPrediction();
				} else if (m_predictionActive &&
					   !ImeGetCandidateView()->HasCandidateSelection()) {
					ImeCancelAndClearCandidates();
				}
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
			if (!m_numberOverlay->m_active) {
				if (m_keyHandler->IsPredictionReady())
					StartPrediction();
				else if (m_predictionActive &&
					 m_framework->GetPreedit()->IsEmpty())
					ImeCancelAndClearCandidates();
			}
			break;
		case 65545:
			m_keyHandler->OnCaretMove(1);
			if (!m_numberOverlay->m_active) {
				if (m_keyHandler->IsPredictionReady())
					StartPrediction();
				else if (m_predictionActive &&
					 m_framework->GetPreedit()->IsEmpty())
					ImeCancelAndClearCandidates();
			}
			break;
		default:
			break;
		}
	}
	return false;
	return true;
}

void OskJapaneseQwertyUi::OnKeyPress(const ImeUnitEvent *ev)
{
	if (!DispatchKeyPress(ev))
		return;
	if (!m_numberOverlay->m_active) {
		if (m_keyHandler->IsPredictionReady()) {
			StartPrediction();
		} else if (m_predictionActive &&
			   !ImeGetCandidateView()->HasCandidateSelection()) {
			ImeCancelAndClearCandidates();
		}
	}
}

void OskJapaneseQwertyUi::HandleRomajiOrLatinRelease(const ImeUnitEvent *ev)
{
	int code = static_cast<int>(ev->type);
	if (code == 65608)
		code = ' ';

	if (code > 0x10000) {
		if (code == 66050) {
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
		}
		if (code == 66088) {
			ImeString pre(90);
			const ImeString *cur = m_framework->GetPreedit();
			pre.Assign(cur->Data());
			uint32_t caret = m_framework->GetPreeditCaret();
			uint16_t target = pre.CharAt(caret - 1);
			for (int i = 0; s_kanaCycleSrc[i] != 0; ++i) {
				if (s_kanaCycleSrc[i] == target) {
					m_keyHandler->OnBackspace();
					m_keyHandler->OnKeyChar(s_kanaCycleDst[i]);
					break;
				}
			}
			m_shift.ConsumeAfterChar(552);
			UpdatePanelAndShiftVisuals();
			return;
		}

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
			m_keyHandler->OnAbort();
			return;
		case 65541:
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
		case 65543: {
			bool active = m_predictionActive;
			m_numberOverlay->SetMode(1);
			m_numberOverlay->Toggle(0xBC3B3817u);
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
			return;
		}
		default:
			break;
		}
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

	if (code == 65608) {
		if (!m_predictionActive) {
			m_keyHandler->OnKeyChar(' ');
			m_shift.ConsumeAfterChar(' ');
			UpdatePanelAndShiftVisuals();
			return true;
		}
		ImeGetCandidateView()->SelectPrev();
		return true;
	}

	if (code > 65545) {
		switch (code) {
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
			break;
		case 66088: {
			ImeString pre(90);
			const ImeString *src = m_framework->GetPreedit();
			uint32_t caret = m_framework->GetPreeditCaret();
			pre.Assign(src->Data());
			uint16_t curCh = pre.CharAt(caret - 1);
			for (int i = 0; s_jpLatinCaseSrc[i] != 0; ++i) {
				if (s_jpLatinCaseSrc[i] == curCh) {
					m_keyHandler->OnBackspace();
					m_keyHandler->OnKeyChar(s_jpLatinCaseDst[i]);
					break;
				}
			}
			m_shift.ConsumeAfterChar(552);
			UpdatePanelAndShiftVisuals();
			break;
		}
		default:
			if (code >= 65586 && code < 65636)
				return false;
			m_keyHandler->OnKeyChar(static_cast<uint16_t>(code));
			m_shift.ConsumeAfterChar(static_cast<uint16_t>(code));
			UpdatePanelAndShiftVisuals();
			break;
		}
		return true;
	}

	if (code == ' ') {
		if (m_numberOverlay->m_active) {
			if (m_predictionActive)
				ImeCancelAndClearCandidates();
			m_keyHandler->OnKeyChar(' ');
		} else if (m_predictionActive) {
			if (m_framework->GetPreedit()->IsEmpty()) {
				uint32_t spTex = ImeGetPanelButtonTexId(m_panel, ' ');
				if (spTex != 0)
					ImeGetCandidateView()->SelectNext();
				else
					ImeGetCandidateView()->SelectPrev();
				m_shift.ConsumeAfterChar(' ');
				UpdatePanelAndShiftVisuals();
				return false;
			}
			ImeCancelAndClearCandidates();
			m_keyHandler->OnKeyChar(' ');
		} else {
			m_keyHandler->OnKeyChar(' ');
		}
		m_shift.ConsumeAfterChar(' ');
		UpdatePanelAndShiftVisuals();
		return true;
	}

	if (code > 0x10000) {
		switch (code) {
		case 65537:
			if (ImeGetCandidateView()->HasCandidateSelection())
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
		case 65542:
			if (ImeGetCandidateView()->HasCandidateSelection()) {
				ImeGetCandidateView()->DecideCurrent();
				break;
			}
			if (m_predictionActive && !m_framework->GetPreedit()->IsEmpty()) {
				ImeCancelAndClearCandidates();
			} else if (ev->state == 2 && !m_framework->GetPreedit()->IsEmpty() &&
				   m_framework->QueryState(0) != 0) {
				m_keyHandler->OnSubmit();
				return false;
			}
			m_keyHandler->OnEnterKey();
			break;
		case 65543: {
			bool active = m_predictionActive;
			m_numberOverlay->SetMode(1);
			m_numberOverlay->Toggle(0xBC3B3817u);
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
		m_shift.ConsumeAfterChar(static_cast<uint16_t>(code));
		UpdatePanelAndShiftVisuals();
		if (ev->state == 2 && !m_framework->GetPreedit()->IsEmpty()) {
			ImeCancelAndClearCandidates();
			return false;
		}
		return true;
	}

	if (code >= 65586 && code < 65636)
		return false;
	m_keyHandler->OnKeyChar(static_cast<uint16_t>(code));
	m_shift.ConsumeAfterChar(static_cast<uint16_t>(code));
	UpdatePanelAndShiftVisuals();
	return true;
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
	int code = static_cast<int>(ev->type);

	if (code > 0x10000) {
		if (code == 66049) {
			if (!ImeHasPanelButtonCode(m_panel, 66049))
				return false;
			ImeCancelAndClearCandidates();
			if (m_mode == 0)
				m_mode = 1;
			else if (m_mode == 2)
				m_mode = 3;
			m_keyHandler->SetDirectMode(1);
			m_shift.state = 0;
			UpdatePanelAndShiftVisuals();
			return true;
		}
		if (code == 65608) {
			if (!m_predictionActive) {
				m_keyHandler->OnKeyChar(' ');
				m_shift.ConsumeAfterChar(' ');
				UpdatePanelAndShiftVisuals();
				return true;
			}
			ImeGetCandidateView()->SelectPrev();
			return true;
		}
		if (code == 66090) {
			uint16_t ch = '?';
			if (m_lastReleasedKey == 66090) {
				ch = (m_lastCycleChar == '?') ? '!' : '?';
				m_keyHandler->OnBackspace();
			}
			m_lastCycleChar = ch;
			m_keyHandler->OnKeyChar(ch);
			m_shift.ConsumeAfterChar(static_cast<uint16_t>(code));
			UpdatePanelAndShiftVisuals();
			return true;
		}
		if (code == 66089) {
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
		if (code == 66088) {
			ImeString pre(90);
			const ImeString *src = m_framework->GetPreedit();
			pre.Assign(src->Data());
			uint32_t caret = m_framework->GetPreeditCaret();
			uint16_t curCh = pre.CharAt(caret - 1);
			for (int i = 0; s_kanaCycleSrc[i] != 0; ++i) {
				if (s_kanaCycleSrc[i] == curCh) {
					m_keyHandler->OnBackspace();
					m_keyHandler->OnKeyChar(s_kanaCycleDst[i]);
					break;
				}
			}
			m_shift.ConsumeAfterChar(static_cast<uint16_t>(code));
			UpdatePanelAndShiftVisuals();
			return true;
		}
		if (code <= 65545) {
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
				if (!ImeHasPanelButtonCode(m_panel, 66049))
					return false;
				ImeCancelAndClearCandidates();
				if (m_mode == 0)
					m_mode = 1;
				else if (m_mode == 2)
					m_mode = 3;
				m_keyHandler->SetDirectMode(1);
				m_shift.state = 0;
				UpdatePanelAndShiftVisuals();
				return true;
			case 65542:
				if (ImeGetCandidateView()->HasCandidateSelection()) {
					ImeGetCandidateView()->DecideCurrent();
					break;
				}
				if (m_predictionActive && !m_framework->GetPreedit()->IsEmpty()) {
					ImeCancelAndClearCandidates();
				} else if (ev->state == 2 && !m_framework->GetPreedit()->IsEmpty() &&
					   m_framework->QueryState(0) != 0) {
					m_keyHandler->OnSubmit();
					return false;
				}
				m_keyHandler->OnEnterKey();
				break;
			case 65543: {
				bool active = m_predictionActive;
				m_numberOverlay->SetMode(3);
				m_numberOverlay->Toggle(0xE31E45F3u);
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
			default:
				return false;
			}
			m_shift.ConsumeAfterChar(static_cast<uint16_t>(code));
			UpdatePanelAndShiftVisuals();
			if (ev->state != 2)
				return true;
			if (!m_framework->GetPreedit()->IsEmpty())
				ImeCancelAndClearCandidates();
			return false;
		}
	}

	if (code == ' ' || code == 0x3000) {
		if (m_numberOverlay->m_active) {
			if (m_predictionActive)
				ImeCancelAndClearCandidates();
			m_keyHandler->OnKeyChar(static_cast<uint16_t>(code));
		} else {
			uint32_t spTex = ImeGetPanelButtonTexId(m_panel, ' ');
			if (spTex == 0)
				spTex = ImeGetPanelButtonTexId(m_panel, 0x3000);
			if (spTex == 0x1CF9DBF7u || spTex == 0x53D08007u) {
				if (m_predictionActive)
					ImeCancelAndClearCandidates();
				uint16_t sp = (ev->state != 2 && m_shift.state != 0) ? ' ' : 0x3000;
				m_keyHandler->OnKeyChar(sp);
			} else if (spTex == 0x78F21F84u) {
				ImeGetCandidateView()->SelectPrev();
			} else if (spTex == 0x8D13C55Eu) {
				ImeGetCandidateView()->SelectNext();
			} else {
				return false;
			}
		}
		m_shift.ConsumeAfterChar(static_cast<uint16_t>(code));
		UpdatePanelAndShiftVisuals();
		if (ev->state == 2)
			return false;
		return true;
	}

	if (code >= 65586 && code < 65636)
		return false;

	m_keyHandler->OnKeyChar(static_cast<uint16_t>(code));
	m_shift.ConsumeAfterChar(static_cast<uint16_t>(code));
	UpdatePanelAndShiftVisuals();
	return true;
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
	SceUInt32 inputType = m_framework->GetInputType();
	*outDesc = *srcDesc;
	uint32_t key = srcDesc->keyCode;

	if (inputType == 4) {
		if (key == 0x3001 || (key == ',' && m_mode != 3)) {
			outDesc->keyCode = '/';
			outDesc->bgTexId = 0x9175E85Eu;
		} else if (key == ',' && m_mode == 3) {
			outDesc->keyCode = '-';
			outDesc->bgTexId = 0xC7FB7964u;
		} else if (key == 0x3002) {
			outDesc->keyCode = '.';
			outDesc->bgTexId = 0x24ABC962u;
		}
	} else if (inputType == 5) {
		if (key == 0x3001 || (key == ',' && m_mode != 3)) {
			outDesc->keyCode = '@';
			outDesc->bgTexId = 0x3CD89040u;
		} else if (key == ',' && m_mode == 3) {
			outDesc->keyCode = '-';
			outDesc->bgTexId = 0xC7FB7964u;
		} else if (key == 66050) {
			return false;
		}
	}

	if (key == 65542) {
		if (m_framework->GetPreedit()->IsEmpty()) {
			outDesc->bgTexId = ImeResource::GetInstance()->GetLayoutId(
				static_cast<int>(m_lang.GetLanguageId()),
				m_framework->GetEnterLabel());
		} else {
			outDesc->bgTexId = 0xD4831960u;
		}
	} else if ((key == ' ' || key == 0x3000) &&
		   m_framework->GetPreedit()->IsEmpty() &&
		   m_predictionActive &&
		   (m_mode == 0 || inputType == 4 || inputType == 5)) {
		outDesc->keyCode = srcDesc->keyCode;
		outDesc->bgTexId = (m_shift.state != 0) ? 0x78F21F84u : 0x8D13C55Eu;
	}

	if (vshSblAimgrIsDolce() != 0) {
		if (outDesc->bgTexId == 0xEC38E541u)
			outDesc->bgTexId = 0x1396A3BBu;
		else if (outDesc->bgTexId == 0xB757D0BBu)
			outDesc->bgTexId = 0xE770B9DEu;
	}

	return true;
}
