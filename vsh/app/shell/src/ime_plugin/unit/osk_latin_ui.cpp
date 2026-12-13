#include "osk_common.h"
#include "osk_key_tables.h"
#include "ime_ui.h"
#include "ime_resource.h"
#include "ime_candidate_widget.h"
#include <string.h>
#include <wchar.h>

extern "C" SceUInt32 vshSblAimgrIsDolce(void);

namespace {

static const uint16_t s_accDaNo[] = { 0x00C5, 0x00C6, 0x00D8, 0x00E5, 0x00E6, 0x00F8, 0 };
static const uint16_t s_accDe[] = { 0x00C4, 0x00D6, 0x00DF, 0x00DC, 0x00E4, 0x00F6, 0x00FC, 0 };
static const uint16_t s_accEs[] = {
	0x00C1, 0x00C9, 0x00CD, 0x00D1, 0x00D3, 0x00DA, 0x00DC,
	0x00E1, 0x00E9, 0x00ED, 0x00F1, 0x00F3, 0x00FA, 0x00FC, 0,
};
static const uint16_t s_accFr[] = {
	0x00C0, 0x00C2, 0x00C4, 0x00C6, 0x00C7, 0x00C8, 0x00C9, 0x00CA, 0x00CB,
	0x00CE, 0x00CF, 0x00D4, 0x00D6, 0x0152, 0x00D9, 0x00DB, 0x00DC,
	0x00E0, 0x00E2, 0x00E4, 0x00E6, 0x00E7, 0x00E8, 0x00E9, 0x00EA, 0x00EB,
	0x00EE, 0x00EF, 0x00F4, 0x00F6, 0x0153, 0x00F9, 0x00FB, 0x00FC, 0,
};
static const uint16_t s_accIt[] = {
	0x00C0, 0x00C8, 0x00C9, 0x00CC, 0x00D2, 0x00D9,
	0x00E0, 0x00E7, 0x00E8, 0x00E9, 0x00EC, 0x00F2, 0x00F9, 0,
};
static const uint16_t s_accNl[] = {
	0x00CB, 0x00DC, 0x00E9, 0x00EB, 0x00EF, 0x00F3, 0x00F5, 0x00FC, 0,
};
static const uint16_t s_accPl[] = {
	0x0104, 0x0106, 0x0118, 0x0141, 0x0143, 0x00D3, 0x015A, 0x0179, 0x017B,
	0x0105, 0x0107, 0x0119, 0x0142, 0x0144, 0x00F3, 0x015B, 0x017A, 0x017C, 0,
};
static const uint16_t s_accPtBr[] = {
	0x00C0, 0x00C1, 0x00C2, 0x00C3, 0x00C7, 0x00C9, 0x00CA, 0x00CD,
	0x00D3, 0x00D4, 0x00D5, 0x00DA, 0x00E0, 0x00E1, 0x00E2, 0x00E3,
	0x00E7, 0x00E8, 0x00E9, 0x00EA, 0x00ED, 0x00F3, 0x00F4, 0x00F5, 0x00FA, 0,
};
static const uint16_t s_accPtPt[] = {
	0x00C0, 0x00C1, 0x00C2, 0x00C3, 0x00C7, 0x00C9, 0x00CA, 0x00CD,
	0x00D3, 0x00D4, 0x00D5, 0x00DA, 0x00E0, 0x00E1, 0x00E2, 0x00E3,
	0x00E7, 0x00E9, 0x00EA, 0x00ED, 0x00F3, 0x00F4, 0x00F5, 0x00FA, 0,
};
static const uint16_t s_accSv[] = { 0x00C4, 0x00C5, 0x00D6, 0x00E4, 0x00E5, 0x00F6, 0 };
static const uint16_t s_accTr[] = {
	0x011E, 0x0130, 0x015E, 0x00F6, 0x00DC, 0x00D6,
	0x011F, 0x0131, 0x015F, 0x00E7, 0x00FC, 0x00C7, 0,
};
static const uint16_t s_accFi[] = { 0x00C4, 0x00C5, 0x00E4, 0x00E5, 0 };
static const uint16_t s_accRu[] = { 0x00CB, 0x00EB, 0 };

struct LatinLangInfo {
	uint8_t languageId;
	uint8_t layoutKind;
	uint16_t backendId;
	uint32_t nameStrId;
	uint32_t spaceTexId;
	const uint16_t *accents;
};

static const LatinLangInfo s_latinLangTable[16] = {
	{ 1,  0,  0, 0x3D6973F3u, 0x01CF101Fu, s_accDaNo },
	{ 2,  1,  1, 0x49C27C58u, 0xD37BB3B4u, s_accDe },
	{ 3,  0,  2, 0x0FF67B24u, 0xB8C4BE95u, NULL },
	{ 19, 0, 22, 0x9A2E8D18u, 0xB8C4BE95u, NULL },
	{ 4,  0,  3, 0xA91F9530u, 0x3DA5790Cu, s_accEs },
	{ 5,  2,  4, 0x513F808Du, 0x93FFC01Au, s_accFr },
	{ 6,  0,  5, 0x13920C03u, 0x7C5DFA28u, s_accIt },
	{ 7,  0,  6, 0xB1252AFCu, 0xE52AB0BBu, s_accNl },
	{ 8,  0,  7, 0x5DE49FACu, 0x528F9ED1u, s_accDaNo },
	{ 9,  0,  8, 0x66063D05u, 0x28B37109u, s_accPl },
	{ 10, 0,  9, 0xF7936AB3u, 0xA333A1BBu, s_accPtBr },
	{ 18, 0, 21, 0xBF8C3FC0u, 0xA333A1BBu, s_accPtPt },
	{ 12, 0, 11, 0xCA92AD66u, 0x984A8D24u, s_accSv },
	{ 20, 0, 15, 0xB37F4301u, 0xD9D6B887u, s_accTr },
	{ 13, 0, 12, 0xC37070EFu, 0x1D91295Cu, s_accFi },
	{ 11, 3, 10, 0xB7343627u, 0xD30B5BC1u, s_accRu },
};

static const LatinLangInfo *FindLatinLangInfo(uint32_t languageId)
{
	for (uint32_t i = 0; i < 16; ++i) {
		if (s_latinLangTable[i].languageId == languageId)
			return &s_latinLangTable[i];
	}
	return &s_latinLangTable[0];
}

} // namespace

OskLatinUi::OskLatinUi()
	: m_subMode(0), m_keyHandler(NULL), m_numberOverlay(NULL),
	  m_lowerPanel(NULL), m_upperPanel(NULL), m_cyrillicLowerPanel(NULL),
	  m_cyrillicUpperPanel(NULL), m_russianLowerPanel(NULL),
	  m_russianUpperPanel(NULL)
{
	m_shift.state = 0;
	m_shift.autoCapsEnabled = false;
}

OskLatinUi::~OskLatinUi()
{
}

void OskLatinUi::UpdatePanelAndShiftVisuals()
{
	if (!m_numberOverlay->m_active) {
		if (m_shift.state != 0) {
			if (m_subMode == 2) {
				SwitchPanel(m_cyrillicUpperPanel);
			} else {
				m_subMode = 0;
				SwitchPanel(m_upperPanel);
			}
		} else {
			if (m_subMode == 2) {
				SwitchPanel(m_cyrillicLowerPanel);
			} else {
				m_subMode = 0;
				SwitchPanel(m_lowerPanel);
			}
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

void OskLatinUi::StartPrediction()
{
	ImeEnqueuePredictionJob(this, m_keyHandler);
}

void OskLatinUi::OnFocusEnable()
{
	ImeBackendCreateParam param;
	const LatinLangInfo *info = FindLatinLangInfo(m_lang.GetLanguageId());
	param.backendId = info->backendId;
	param.framework = m_framework;
	param.mode = info->layoutKind;
	m_keyHandler = ImeCreateUnitKeyHandler(&param);
}

void OskLatinUi::OnFocusDisable()
{
	if (m_keyHandler != NULL) {
		ImeDestroyUnitKeyHandler(m_keyHandler);
		m_keyHandler = NULL;
	}
}

void OskLatinUi::OnActivate()
{
	m_numberOverlay->CloseOverlay();
	SceUInt32 inputType = m_framework->GetInputType();
	ImeGetCandidateView()->SetCandidateListener(this);

	if (m_framework->QueryState(5) == 0 && m_lang.GetLanguageId() == 11 && inputType == 0) {
		m_subMode = 2;
		m_keyHandler->SetDirectMode(0);
	} else {
		m_subMode = 0;
		m_keyHandler->SetDirectMode(1);
	}

	m_shift.state = 0;
	m_shift.autoCapsEnabled = (m_framework->QueryState(3) != 0);
	m_shift.UpdateAutoCaps(m_framework->GetVisible());
	UpdatePanelAndShiftVisuals();
}

void OskLatinUi::OnDeactivate()
{
	ImeGetCandidateView()->SetCandidateListener(NULL);
}

int OskLatinUi::GetLanguageName(uint16_t *buf, int maxLen)
{
	const LatinLangInfo *info = FindLatinLangInfo(m_lang.GetLanguageId());
	const wchar_t *name = ImeResource::GetInstance()->GetString(info->nameStrId);
	sce_paf_wcsncpy(reinterpret_cast<wchar_t *>(buf), name, maxLen);
	buf[maxLen - 1] = 0;
	return 2 * (maxLen - 1);
}

void OskLatinUi::OnOpen()
{
	if (m_framework->GetPreedit()->IsEmpty()) {
		if (!m_numberOverlay->m_active)
			ImeGetCandidateView()->ClearEntries();
		m_keyHandler->OnCaretMoved();
		ImeCandidateList *list = m_framework->SetActiveCandidateList(1);
		list->Reset();
	}
	m_keyHandler->OnCaretChanged(m_framework->GetPreeditCaret());
}

void OskLatinUi::OnPreeditSubmitted()
{
	if (!m_numberOverlay->m_active)
		ImeGetCandidateView()->ClearEntries();
	ImeCandidateList *list = m_framework->SetActiveCandidateList(1);
	list->Reset();
}

void OskLatinUi::OnVisibleChanged(bool visible)
{
	m_shift.UpdateAutoCaps(visible);
	UpdatePanelAndShiftVisuals();
}

void OskLatinUi::OnCandidateDecided(int index, const ImeCandidateEntry *entry)
{
	(void)index;
	m_keyHandler->SelectCandidate(entry);
	if (m_keyHandler->IsPredictionReady()) {
		ImeGetCandidateView()->ShowCandidates();
		StartPrediction();
	}
}

int OskLatinUi::Prepare()
{
	ImeFrameworkInterface *fw = m_framework;

	UpdateCandidateLayout(0);
	const LatinLangInfo *info = FindLatinLangInfo(m_lang.GetLanguageId());
	const ImeKeyTable *leftLower = NULL;
	const ImeKeyTable *leftUpper = NULL;
	uint8_t layoutId = 0;

	if (info->layoutKind == 1) {
		leftLower = &g_oskQwertzLowerTable;
		leftUpper = &g_oskQwertzUpperTable;
		layoutId = 1;
	} else if (info->layoutKind == 2) {
		leftLower = &g_oskAzertyLowerTable;
		leftUpper = &g_oskAzertyUpperTable;
		layoutId = 2;
	} else {
		leftLower = &g_oskQwertyLowerTable;
		leftUpper = &g_oskQwertyUpperTable;
		layoutId = 0;
	}

	if (fw->QueryState(2) != 0) {
		m_lowerPanel = ImeAddLayeredPanel(
			this, this, leftLower, &g_oskLatinRightSingleLineLowerTable, layoutId);
		m_upperPanel = ImeAddLayeredPanel(
			this, this, leftUpper, &g_oskLatinRightSingleLineUpperTable, layoutId);
	} else {
		m_lowerPanel = ImeAddLayeredPanel(
			this, this, leftLower, &g_oskLatinRightLowerTable, layoutId);
		m_upperPanel = ImeAddLayeredPanel(
			this, this, leftUpper, &g_oskLatinRightUpperTable, layoutId);
	}
	ImeSetPanelKeyFilter(m_lowerPanel, this);
	ImeSetPanelKeyFilter(m_upperPanel, this);

	if (m_lang.GetLanguageId() == 11) {
		if (fw->QueryState(2) != 0) {
			m_cyrillicLowerPanel = ImeAddLayeredPanel(
				this, this, &g_oskCyrillicLowerTable,
				&g_oskLatinRightSingleLineLowerTable, 3);
			m_cyrillicUpperPanel = ImeAddLayeredPanel(
				this, this, &g_oskCyrillicUpperTable,
				&g_oskLatinRightSingleLineUpperTable, 3);
		} else {
			m_cyrillicLowerPanel = ImeAddLayeredPanel(
				this, this, &g_oskCyrillicLowerTable,
				&g_oskLatinRightLowerTable, 3);
			m_cyrillicUpperPanel = ImeAddLayeredPanel(
				this, this, &g_oskCyrillicUpperTable,
				&g_oskLatinRightUpperTable, 3);
		}
		ImeSetPanelKeyFilter(m_cyrillicLowerPanel, this);
		ImeSetPanelKeyFilter(m_cyrillicUpperPanel, this);

		SceUInt32 inputType = fw->GetInputType();
		if ((fw->QueryState(5) | inputType) != 0)
			m_subMode = 0;
		else
			m_subMode = 2;
	} else {
		m_russianLowerPanel =
			ImeAddSubPanel(this, this, &g_oskRussianLowerTable, 11);
		m_russianUpperPanel =
			ImeAddSubPanel(this, this, &g_oskRussianUpperTable, 11);
		ImeSetPanelKeyFilter(m_russianLowerPanel, this);
		ImeSetPanelKeyFilter(m_russianUpperPanel, this);
	}

	m_numberOverlay = new (ImeGetHeap()) ImeNumberOverlayPanel(
		this, this, m_lang.GetLanguageId());
	m_shift.autoCapsEnabled = fw->QueryState(3);
	m_shift.UpdateAutoCaps(fw->GetVisible());
	UpdatePanelAndShiftVisuals();
	return 0;
}

void OskLatinUi::Release()
{
	SwitchPanel(NULL);
	ImeUnitPanel *panels[7] = {
		m_lowerPanel, m_upperPanel, NULL,
		m_russianLowerPanel, m_russianUpperPanel,
		m_cyrillicLowerPanel, m_cyrillicUpperPanel,
	};
	for (int i = 0; i < 7; ++i) {
		if (panels[i] != NULL)
			delete panels[i];
	}
	if (m_numberOverlay != NULL)
		delete m_numberOverlay;

	m_numberOverlay = NULL;
	m_lowerPanel = NULL;
	m_upperPanel = NULL;
	m_cyrillicLowerPanel = NULL;
	m_cyrillicUpperPanel = NULL;
	m_russianLowerPanel = NULL;
	m_russianUpperPanel = NULL;
}

void OskLatinUi::UpdateCandidateLayout(int mode)
{
	if (mode == 1 && m_numberOverlay->m_active) {
		uint32_t texId = (m_subMode == 2) ? 0x814300A6u : 0xBC3B3817u;
		m_numberOverlay->Toggle(texId);
		m_shift.state = 0;
		m_shift.UpdateAutoCaps(m_framework->GetVisible());
		UpdatePanelAndShiftVisuals();
	}

	ImeUnitUi::UpdateCandidateLayout(mode);
	if (m_panel != NULL) {
		if (mode == 0 && m_framework->GetPreedit()->Length() != 0) {
			ImeGetCandidateView()->ShowCandidates();
			StartPrediction();
		} else {
			ImeGetCandidateView()->GetPredictionJobQueue()->CancelAllItems();
			ImeGetCandidateView()->ClearEntries();
		}
	}
}

void OskLatinUi::OnKeyPress(const ImeUnitEvent *ev)
{
	int code = static_cast<int>(ev->type);

	if (code > 65546) {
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
		case 65546:
			if (m_shift.state != 0) {
				SwitchPanel(m_russianLowerPanel);
				m_shift.state = 0;
			} else {
				SwitchPanel(m_russianUpperPanel);
				m_shift.state = 3;
			}
			break;
		default:
			break;
		}
	}
}

inline bool OskLatinUi::DispatchKeyRelease(const ImeUnitEvent *ev)
{
	int code = static_cast<int>(ev->type);
	int extra = static_cast<int>(ev->code);

	if (code > 65607) {
		if (code == 66049 || code == 65609) {
			if (ImeHasPanelButtonCode(m_panel, 66049)) {
				m_shift.state = 0;
				m_subMode = 0;
				m_keyHandler->SetDirectMode(1);
				if (!m_numberOverlay->m_active)
					ImeGetCandidateView()->ClearEntries();
				UpdatePanelAndShiftVisuals();
				return true;
			}
		}
		if (code == 66817 || code == 65610 || code == 66049 || code == 65609) {
			if (ImeHasPanelButtonCode(m_panel, 66817)) {
				m_shift.state = 0;
				m_subMode = 2;
				m_keyHandler->SetDirectMode(0);
				if (!m_numberOverlay->m_active)
					ImeGetCandidateView()->ClearEntries();
				UpdatePanelAndShiftVisuals();
				return true;
			}
			return false;
		}
		if (code == 65608) {
			m_keyHandler->OnKeyChar(' ');
			if (ev->state != 2 && !m_numberOverlay->m_active &&
			    m_keyHandler->IsPredictionReady()) {
				StartPrediction();
			}
			m_shift.ConsumeAfterChar(' ');
			UpdatePanelAndShiftVisuals();
			return false;
		}
	} else if (code > 65548) {
		if (code == 65586) {
			if (m_framework->GetPreedit()->IsEmpty()) {
				ImeCandidateList *list = m_framework->SetActiveCandidateList(1);
				list->Reset();
				if (!m_numberOverlay->m_active)
					ImeGetCandidateView()->ClearEntries();
			}
			return true;
		}
		if (code == 65594) {
			if (!m_framework->GetPreedit()->IsEmpty()) {
				ImeCandidateList *list = m_framework->SetActiveCandidateList(1);
				list->Reset();
				if (!m_numberOverlay->m_active)
					ImeGetCandidateView()->ClearEntries();
			}
			return true;
		}
	} else if (code == ' ') {
		m_keyHandler->OnKeyChar(' ');
		if (ev->state != 2 && !m_numberOverlay->m_active &&
		    m_keyHandler->IsPredictionReady()) {
			StartPrediction();
		}
		m_shift.ConsumeAfterChar(' ');
		UpdatePanelAndShiftVisuals();
		return false;
	} else if (code > 0x10000) {
		switch (code) {
		case 65537:
			if (!m_framework->GetPreedit()->IsEmpty()) {
				ImeCandidateList *list = m_framework->SetActiveCandidateList(1);
				list->Reset();
				if (!m_numberOverlay->m_active)
					ImeGetCandidateView()->ClearEntries();
			}
			return true;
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
			if (!ImeHasPanelButtonCode(m_panel, 65541)) {
				if (ImeHasPanelButtonCode(m_panel, 66049)) {
					m_shift.state = 0;
					m_subMode = 0;
					m_keyHandler->SetDirectMode(1);
					if (!m_numberOverlay->m_active)
						ImeGetCandidateView()->ClearEntries();
					UpdatePanelAndShiftVisuals();
					return true;
				}
				if (ImeHasPanelButtonCode(m_panel, 66817)) {
					m_shift.state = 0;
					m_subMode = 2;
					m_keyHandler->SetDirectMode(0);
					if (!m_numberOverlay->m_active)
						ImeGetCandidateView()->ClearEntries();
					UpdatePanelAndShiftVisuals();
					return true;
				}
				return false;
			}
			if (ImeHasPanelButtonCode(m_panel, 65546)) {
				m_subMode = 0;
				UpdatePanelAndShiftVisuals();
			} else {
				m_subMode = 1;
				SwitchPanel((m_shift.state != 0) ? m_russianUpperPanel
								 : m_russianLowerPanel);
			}
			return false;
		case 65542:
			if (ev->state == 2 && !m_framework->GetPreedit()->IsEmpty()) {
				m_framework->CommitCurrent();
				return false;
			}
			if (ev->state == 2 && !m_framework->GetPreedit()->IsEmpty() &&
			    m_framework->QueryState(0) != 0) {
				m_keyHandler->OnSubmit();
				return false;
			}
			m_keyHandler->OnEnterKey();
			if (m_numberOverlay->m_active)
				return false;
			if (m_keyHandler->IsPredictionReady()) {
				ImeGetCandidateView()->ShowCandidates();
				StartPrediction();
				return false;
			}
			ImeGetCandidateView()->ClearEntries();
			return false;
		case 65543: {
			uint32_t texId = (m_subMode == 2) ? 0x814300A6u : 0xBC3B3817u;
			m_numberOverlay->Toggle(texId);
			m_shift.state = 0;
			m_shift.UpdateAutoCaps(m_framework->GetVisible());
			UpdatePanelAndShiftVisuals();
			bool empty = m_framework->GetPreedit()->IsEmpty();
			if (m_numberOverlay->m_active) {
				if (!empty)
					m_framework->SetActiveCandidateList(1)->Reset();
			} else {
				if (!empty)
					ImeGetCandidateView()->ClearEntries();
				else
					StartPrediction();
			}
			return false;
		}
		case 65544:
		case 65545:
			if (!m_framework->GetPreedit()->IsEmpty()) {
				ImeCandidateList *list = m_framework->SetActiveCandidateList(1);
				list->Reset();
				if (!m_numberOverlay->m_active)
					ImeGetCandidateView()->ClearEntries();
			}
			return false;
		case 65546:
			return false;
		case 65547:
			code = 161;
			extra = '!';
			break;
		case 65548:
			code = 191;
			extra = '?';
			break;
		default:
			break;
		}
	}

	if (code >= 65586 && code < 65636)
		return false;

	if (m_subMode == 1) {
		UpdatePanelAndShiftVisuals();
		m_subMode = 0;
	}
	m_shift.ConsumeAfterChar(static_cast<uint16_t>(code));
	UpdatePanelAndShiftVisuals();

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
	return true;
}

void OskLatinUi::OnKeyRelease(const ImeUnitEvent *ev)
{
	if (!DispatchKeyRelease(ev))
		return;
	if (ev->state != 2 && !m_numberOverlay->m_active) {
		if (m_keyHandler->IsPredictionReady()) {
			ImeGetCandidateView()->ShowCandidates();
			StartPrediction();
		} else {
			ImeCancelAndClearCandidates();
		}
	}
}

void OskLatinUi::OnKeyRepeat(const ImeUnitEvent *ev)
{
	if (ev->type == 65537) {
		ImeGetCandidateView()->ClearEntries();
		m_framework->OnDeleteToStart();
	}
}

bool OskLatinUi::FilterKey(ImeKeyDesc *outDesc, const ImeKeyDesc *srcDesc)
{
	SceUInt32 inputType = m_framework->GetInputType();
	*outDesc = *srcDesc;
	uint32_t code = outDesc->keyCode;

	if (code == ' ') {
		outDesc->bgTexId = FindLatinLangInfo(m_lang.GetLanguageId())->spaceTexId;
	} else if (code == 65541) {
		if (inputType == 5)
			return false;
		if (m_lang.GetLanguageId() == 11) {
			if (m_subMode == 2) {
				outDesc->keyCode = 66049;
				outDesc->bgTexId = 0x212CF740u;
			} else {
				outDesc->keyCode = 66817;
				outDesc->bgTexId = 0x6168DF6Bu;
			}
		}
	} else if (code == '?' && m_lang.GetLanguageId() == 4) {
		outDesc->keyCode = 65548;
		outDesc->bgTexId = 0x4F7F4DE5u;
	} else if (code == '!' && m_lang.GetLanguageId() == 4) {
		outDesc->keyCode = 65547;
		outDesc->bgTexId = 0xE820DB19u;
	} else if (inputType == 4 && code == ',') {
		outDesc->keyCode = '/';
		outDesc->bgTexId = 0x9175E85Eu;
	} else if (inputType == 5 && code == ',') {
		outDesc->keyCode = '@';
		outDesc->bgTexId = 0x3CD89040u;
	} else if (srcDesc->keyCode == 65542) {
		outDesc->bgTexId = ImeResource::GetInstance()->GetLayoutId(
			static_cast<int>(m_lang.GetLanguageId()),
			m_framework->GetEnterLabel());
	}

	if (m_subMode == 1) {
		const uint16_t *acc = FindLatinLangInfo(m_lang.GetLanguageId())->accents;
		if (acc != NULL &&
		    sce_paf_wcschr(reinterpret_cast<const wchar_t *>(acc),
				   static_cast<wchar_t>(outDesc->keyCode)) != NULL) {
			outDesc->labelTexId = 0x7F1FDEDAu;
		}
	}

	if (vshSblAimgrIsDolce() != 0) {
		uint32_t bg = outDesc->bgTexId;
		if (m_lang.GetLanguageId() == 11) {
			if (bg == 0x212CF740u)
				outDesc->bgTexId = 0xDB6629A7u;
			else if (bg == 0x6168DF6Bu)
				outDesc->bgTexId = 0xCC24024Bu;
		} else {
			if (bg == 0xBC3B3817u)
				outDesc->bgTexId = 0x796AABF4u;
			else if (bg == 0xF0173BB6u)
				outDesc->bgTexId = 0xBF8E3318u;
		}
	}

	return true;
}
