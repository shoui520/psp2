#include "osk_common.h"
#include "osk_key_tables.h"
#include "ime_ui.h"
#include "ime_resource.h"
#include "ime_symbols.h"
#include "ime_candidate_widget.h"
#include <string.h>
#include <wchar.h>

extern "C" SceUInt32 vshSblAimgrIsDolce(void);

namespace {

static const uint16_t s_symFullList[73] = {
	'!', '?', '"', '\'', '#', '%', '(', ')', '(', ')', '_', ',', ';', '*', '+', '=',
	'&', '<', '>', '[', ']', '[', ']', '{', '}', '{', '}', '\\', '|', '^', '`', '$',
	0x00A5, 0x00B4, 0x2018, 0x2019, 0x201A, 0x201C, 0x201D, 0x201E, '~', 0x00A1, 0x00A1, '!', 0x00BF, 0x00BF, '?', 0x2039,
	0x203A, 0x00AB, 0x00BB, 0x00B0, 0x00AA, 0x00BA, 0x00D7, 0x00F7, 0x00A4, 0x00A2, 0x20AC, 0x00A3, 0x20A9, 0x00A7, 0x00A6, 0x00B5,
	0x00AC, 0x00B9, 0x00B2, 0x00B3, 0x00BC, 0x00BD, 0x00BE, 0x2116, 0x00B7,
};

static const uint16_t s_symFullWidthJpList[42] = {
	0xFF01, 0xFF1F, 0x201D, 0x2019, 0xFF03, 0xFF05, 0xFF08, 0xFF09, 0xFF08, 0xFF09, 0xFF3F, 0xFF0C, 0xFF1B, 0xFF0A, 0xFF0B, 0xFF1D,
	0xFF06, 0xFF1C, 0xFF1E, 0xFF3B, 0xFF3D, 0xFF3B, 0xFF3D, 0xFF5B, 0xFF5D, 0xFF5B, 0xFF5D, 0xFF3C, 0xFF5C, 0xFF3E, 0xFF40, 0xFF04,
	0xFFE5, 0x300C, 0x300D, 0x300C, 0x300D, 0x3001, 0x3002, 0x30FC, 0x30FB, 0xFF5E,
};

static const uint16_t s_symFullWidthZhList[39] = {
	0xFF01, 0xFF1F, 0x201D, 0x2019, 0xFF03, 0xFF05, 0xFF08, 0xFF09, 0xFF08, 0xFF09, 0xFF3F, 0xFF0C, 0xFF1B, 0xFF0A, 0xFF0B, 0xFF1D,
	0xFF06, 0xFF1C, 0xFF1E, 0xFF3B, 0xFF3D, 0xFF3B, 0xFF3D, 0xFF5B, 0xFF5D, 0xFF5B, 0xFF5D, 0xFF3C, 0xFF5C, 0xFF3E, 0xFF40, 0xFF04,
	0xFF5E, 0x300C, 0x300D, 0x300C, 0x300D, 0x3001, 0x3002,
};

static const uint16_t s_symHalfWidthList[27] = {
	'!', '?', '"', '\'', '#', '%', '(', ')', '~', '_', ',', ';', '*', '+', '=', '&',
	'<', '>', '[', ']', '{', '}', '\\', '|', '^', '`', '$',
};

static const uint16_t s_numberModeSymbols[11] = {
	'.', '-', '/', ':', '@', 0xFF0E, 0xFF0D, 0xFF0F, 0xFF1A, 0xFF20, 0,
};

struct NumberLangModeEntry {
	uint8_t languageId;
	uint8_t mode;
};

static const NumberLangModeEntry s_numberLangModeTable[21] = {
	{ 1, 1 },  { 2, 1 },  { 3, 1 },  { 19, 1 }, { 4, 1 },  { 5, 1 },  { 6, 1 },
	{ 7, 1 },  { 8, 1 },  { 9, 1 },  { 10, 1 }, { 18, 1 }, { 12, 1 }, { 13, 1 },
	{ 11, 1 }, { 15, 1 }, { 20, 1 }, { 14, 3 }, { 16, 5 }, { 41, 5 }, { 42, 5 },
};

} // namespace

ImeNumberOverlayPanel::ImeNumberOverlayPanel(ImeUnitUi *ownerUi,
					     ImePanelKeyHandler *keyHandler,
					     uint32_t languageId)
	: m_mode(0), m_buttonTexId(0xBC3B3817u), m_fullWidthMode(false),
	  m_page2(false), m_active(false), m_ownerUi(ownerUi),
	  m_keyHandler(keyHandler), m_reserved(0), m_prevListener(NULL)
{
	ImeFrameworkInterface *fw = m_ownerUi->m_framework;
	m_fullWidthMode = (fw->QueryState(2) != 0);

	int mode = 8;
	SceUInt32 inputType = fw->GetInputType();
	if (inputType != 1 && inputType != 5) {
		for (uint32_t i = 0; i < 21; ++i) {
			if (s_numberLangModeTable[i].languageId == languageId) {
				mode = s_numberLangModeTable[i].mode;
				break;
			}
		}
	}

	sce_paf_memset(m_panels, 0, sizeof(m_panels));
	BuildPanels(mode);
}

ImeNumberOverlayPanel::~ImeNumberOverlayPanel()
{
	for (int i = 0; i < 2; ++i) {
		if (m_panels[i] != NULL) {
			delete m_panels[i];
			m_panels[i] = NULL;
		}
	}
	if (m_active) {
		ImeCandidateView *cand = ImeGetCandidateView();
		cand->CloseSymbolList();
		ImeGetCandidateView()->SetCandidateListener(NULL);
	}
}

void ImeNumberOverlayPanel::BuildPanels(int mode)
{
	if (m_mode == mode)
		return;

	m_mode = mode;
	for (int i = 0; i < 2; ++i) {
		if (m_panels[i] != NULL) {
			delete m_panels[i];
			m_panels[i] = NULL;
		}
	}

	const ImeKeyTable *symTable = m_fullWidthMode ? &g_oskSymLeftPage2Table
						      : &g_oskSymLeftPage1Table;
	m_panels[0] = ImeAddLayeredPanel(m_ownerUi, this, &g_oskSymKeysLowerTable,
					 symTable, 12);
	ImeSetPanelKeyFilter(m_panels[0], this);
	m_panels[1] = ImeAddLayeredPanel(m_ownerUi, this, &g_oskSymKeysUpperTable,
					 symTable, 12);
	ImeSetPanelKeyFilter(m_panels[1], this);
}

bool ImeNumberOverlayPanel::SetMode(int mode)
{
	SceUInt32 inputType = m_ownerUi->m_framework->GetInputType();
	if (inputType == 1 || inputType == 5)
		return false;

	if (m_mode != mode) {
		m_mode = mode;
		m_page2 = false;
	}
	return true;
}

void ImeNumberOverlayPanel::RefreshCandidates()
{
	ImeSymbols *sym = m_ownerUi->m_framework->GetSymbols();
	if (sym == NULL)
		return;

	uint8_t mask = 8;
	if (m_mode == 5)
		mask = m_page2 ? 4 : 1;
	else if (m_mode == 3)
		mask = m_page2 ? 2 : 1;
	else if (m_mode == 1)
		mask = 1;

	sym->BuildCandidateList(mask);
}

int ImeNumberOverlayPanel::OpenOverlay(uint32_t buttonTexId)
{
	(void)buttonTexId;
	if (!m_active)
		return 0;

	const uint16_t *symbols = s_symHalfWidthList;
	int count = 27;

	switch (m_mode) {
	case 5:
		symbols = m_page2 ? s_symFullWidthZhList : s_symFullList;
		count = m_page2 ? 39 : 73;
		break;
	case 3:
		symbols = m_page2 ? s_symFullWidthJpList : s_symFullList;
		count = m_page2 ? 42 : 73;
		break;
	case 1:
		symbols = s_symFullList;
		count = 73;
		break;
	default:
		symbols = s_symHalfWidthList;
		count = 27;
		break;
	}

	ImeCandidateView *cand = ImeGetCandidateView();
	cand->OpenSymbolList(symbols, count);
	cand->SetActive(true);
	m_ownerUi->SwitchPanel(m_panels[m_page2 ? 1 : 0]);
	return 0;
}

void ImeNumberOverlayPanel::CloseOverlay()
{
	m_active = false;
	ImeCandidateView *cand = ImeGetCandidateView();
	cand->CloseSymbolList();
}

int ImeNumberOverlayPanel::Toggle(uint32_t buttonTexId)
{
	ImeCandidateView *cand = ImeGetCandidateView();
	if (m_active) {
		cand->SetCandidateListener(m_prevListener);
		cand->ApplyLayout(0);
		m_ownerUi->SwitchPanel(NULL);
		ImeCandidateList *list =
			m_ownerUi->m_framework->SetActiveCandidateList(1);
		if (list->m_count != 0 || list->m_open)
			cand->ShowCandidates();
		else
			cand->ClearEntries();
		m_active = false;
		cand->CloseSymbolList();
		return 0;
	}

	m_prevListener = cand->SetCandidateListener(this);
	m_buttonTexId = buttonTexId;
	cand->ApplyLayout(1);
	m_active = true;
	OpenOverlay(buttonTexId);
	RefreshCandidates();
	return 0;
}

void ImeNumberOverlayPanel::OnKeyPress(const ImeUnitEvent *ev)
{
	if (m_keyHandler != NULL)
		m_keyHandler->OnKeyPress(ev);
}

void ImeNumberOverlayPanel::OnKeyRelease(const ImeUnitEvent *ev)
{
	int code = static_cast<int>(ev->type);

	if (code == 67072) {
		m_page2 = !m_page2;
		RefreshCandidates();
		OpenOverlay(m_buttonTexId);
		return;
	}

	if (code > 0x10000 && code <= 65543) {
		switch (code) {
		case 65537:
		case 65542:
			if (m_keyHandler != NULL)
				m_keyHandler->OnKeyRelease(ev);
			OnCandidateModeChanged(true);
			return;
		case 65539:
		case 65543:
			if (m_keyHandler != NULL)
				m_keyHandler->OnKeyRelease(ev);
			return;
		default:
			break;
		}
	}

	if (m_keyHandler != NULL)
		m_keyHandler->OnKeyRelease(ev);

	uint16_t urlEmailChars[11];
	sce_paf_memcpy(urlEmailChars, s_numberModeSymbols, sizeof(urlEmailChars));
	bool isDigitOrNav =
		(code >= '0' && code <= '9') ||
		(code >= 0xFF10 && code <= 0xFF19) ||
		code == ' ' || code == 0x3000 ||
		(sce_paf_wcschr(reinterpret_cast<const wchar_t *>(urlEmailChars),
				static_cast<wchar_t>(code)) != NULL);
	if (isDigitOrNav) {
		OnCandidateModeChanged(true);
		return;
	}

	uint16_t chBuf[2];
	chBuf[0] = static_cast<uint16_t>(code);
	chBuf[1] = 0;
	ImeString symStr(chBuf, 2);
	ImeSymbols *sym = m_ownerUi->m_framework->GetSymbols();
	if (sym != NULL) {
		ImeCandidateView *cand = ImeGetCandidateView();
		cand->GetPredictionJobQueue()->CancelAllItems();
		sym->TouchSymbol(symStr.Data());
	}
	RefreshCandidates();
}

void ImeNumberOverlayPanel::OnKeyRepeat(const ImeUnitEvent *ev)
{
	if (m_keyHandler != NULL) {
		m_keyHandler->OnKeyRepeat(ev);
		RefreshCandidates();
	}
}

void ImeNumberOverlayPanel::OnCandidateDecided(int index,
					       const ImeCandidateEntry *entry)
{
	(void)index;
	ImeUnitEvent ev;
	sce_paf_memset(&ev, 0, sizeof(ev));
	ev.type = entry->text.CharAt(0);
	ev.mode = 2;
	if (entry->text.Length() > 1)
		ev.code = entry->text.CharAt(1);
	if (m_keyHandler != NULL)
		m_keyHandler->OnKeyRelease(&ev);

	ImeSymbols *sym = m_ownerUi->m_framework->GetSymbols();
	if (sym != NULL) {
		ImeCandidateView *cand = ImeGetCandidateView();
		cand->GetPredictionJobQueue()->CancelAllItems();
		sym->TouchSymbol(entry->text.Data());
	}
	RefreshCandidates();
}

void ImeNumberOverlayPanel::OnCandidateModeChanged(bool expanded)
{
	if (m_prevListener != NULL)
		m_prevListener->OnCandidateModeChanged(expanded);
}

bool ImeNumberOverlayPanel::FilterKey(ImeKeyDesc *outDesc, const ImeKeyDesc *srcDesc)
{
	*outDesc = *srcDesc;
	uint32_t langId = m_ownerUi->m_lang.GetLanguageId();
	uint32_t code = outDesc->keyCode;

	switch (code) {
	case 67072:
		if ((m_mode & 6) == 0)
			return false;
		if (m_page2) {
			if (langId == 16)
				outDesc->bgTexId = 0xFCC9401Fu;
			else if (langId == 41 || langId == 42)
				outDesc->bgTexId = 0x55887C89u;
			else
				outDesc->bgTexId = 0x69C23C3Bu;
		} else {
			if (langId == 16)
				outDesc->bgTexId = 0x620ADCB4u;
			else if (langId == 41 || langId == 42)
				outDesc->bgTexId = 0x729EE93Fu;
			else
				outDesc->bgTexId = 0x646B0825u;
		}
		break;

	case 65543:
		outDesc->bgTexId = m_buttonTexId;
		break;

	case ' ':
	case 0x3000: {
		uint32_t spaceTex = 0xB8C4BE95u;
		switch (langId) {
		case 1: spaceTex = 0x01CF101Fu; break;
		case 2: spaceTex = 0xD37BB3B4u; break;
		case 4: spaceTex = 0x3DA5790Cu; break;
		case 5: spaceTex = 0x93FFC01Au; break;
		case 6: spaceTex = 0x7C5DFA28u; break;
		case 7: spaceTex = 0xE52AB0BBu; break;
		case 8: spaceTex = 0x528F9ED1u; break;
		case 9: spaceTex = 0x28B37109u; break;
		case 10:
		case 18: spaceTex = 0xA333A1BBu; break;
		case 11: spaceTex = 0xD30B5BC1u; break;
		case 12: spaceTex = 0x984A8D24u; break;
		case 13: spaceTex = 0x1D91295Cu; break;
		case 14: spaceTex = 0x1CF9DBF7u; break;
		case 15: spaceTex = 0x680629D2u; break;
		case 16:
		case 41:
		case 42: spaceTex = 0x03694E0Eu; break;
		case 20: spaceTex = 0xD9D6B887u; break;
		default: break;
		}
		outDesc->bgTexId = spaceTex;
		outDesc->keyCode = m_page2 ? 0x3000u : ' ';
		break;
	}

	default:
		if (m_page2 && (langId & 0xEu) != 0 && code > 127 && code < 0x10000)
			outDesc->flags |= 0x00400000u;
		break;
	}

	if (srcDesc->keyCode == 65542) {
		if (langId == 14 && !m_ownerUi->m_framework->GetPreedit()->IsEmpty()) {
			outDesc->bgTexId = 0xD4831960u;
		} else {
			outDesc->bgTexId = ImeResource::GetInstance()->GetLayoutId(
				static_cast<int>(langId),
				m_ownerUi->m_framework->GetEnterLabel());
		}
	}

	return true;
}
