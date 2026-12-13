#include "osk_common.h"
#include "osk_key_tables.h"
#include "ime_ui.h"
#include "ime_resource.h"
#include "ime_candidate_widget.h"
#include <stdlib.h>
#include <wchar.h>

namespace {

struct MobileLangInfo {
	uint16_t languageId;
	uint16_t layoutKind;
	uint32_t nameStrId;
	uint32_t spaceTexId;
};

static const MobileLangInfo s_mobileLangTable[20] = {
	{ 1,  0, 0x3D6973F3u, 0x01CF101Fu },
	{ 2,  2, 0x49C27C58u, 0xD37BB3B4u },
	{ 3,  0, 0x0FF67B24u, 0xB8C4BE95u },
	{ 19, 0, 0x9A2E8D18u, 0xB8C4BE95u },
	{ 4,  0, 0xA91F9530u, 0x3DA5790Cu },
	{ 5,  1, 0x513F808Du, 0x93FFC01Au },
	{ 6,  0, 0x13920C03u, 0x7C5DFA28u },
	{ 7,  0, 0xB1252AFCu, 0xE52AB0BBu },
	{ 8,  0, 0x5DE49FACu, 0x528F9ED1u },
	{ 9,  0, 0x66063D05u, 0x28B37109u },
	{ 10, 0, 0xF7936AB3u, 0xA333A1BBu },
	{ 18, 0, 0xBF8C3FC0u, 0xA333A1BBu },
	{ 12, 0, 0xCA92AD66u, 0x984A8D24u },
	{ 13, 0, 0xC37070EFu, 0x1D91295Cu },
	{ 11, 0, 0xB7343627u, 0xD30B5BC1u },
	{ 20, 0, 0xB37F4301u, 0xD9D6B887u },
	{ 14, 0, 0x904C585Au, 0x1CF9DBF7u },
	{ 15, 0, 0xE8B1B5D7u, 0x680629D2u },
	{ 16, 0, 0xF4A1BECEu, 0x03694E0Eu },
	{ 17, 0, 0xA14BA7B6u, 0x03694E0Eu },
};

static const MobileLangInfo *FindMobileLangInfo(const ImeLanguageDescriptor &lang)
{
	const MobileLangInfo *info = &s_mobileLangTable[0];
	for (uint32_t i = 0; i < 20; ++i) {
		if (s_mobileLangTable[i].languageId == lang.GetLanguageId()) {
			info = &s_mobileLangTable[i];
			break;
		}
	}
	return info;
}

} // namespace

OskJapaneseMobileUi::OskJapaneseMobileUi()
	: m_keyHandler(NULL), m_numberOverlay(NULL),
	  m_primaryPanel(NULL), m_secondaryPanel(NULL)
{
	m_shift.state = 0;
	m_shift.autoCapsEnabled = false;
}

OskJapaneseMobileUi::~OskJapaneseMobileUi()
{
}

void OskJapaneseMobileUi::UpdateShiftVisuals()
{
	if (!m_numberOverlay->m_active) {
		if (m_shift.state != 0)
			SwitchPanel(m_secondaryPanel);
		else
			SwitchPanel(m_primaryPanel);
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

void OskJapaneseMobileUi::OnFocusEnable()
{
	ImeBackendCreateParam param;
	param.backendId = 23;
	param.framework = m_framework;
	param.mode = 4;
	m_keyHandler = ImeCreateUnitKeyHandler(&param);
}

void OskJapaneseMobileUi::OnFocusDisable()
{
	if (m_keyHandler != NULL) {
		ImeDestroyUnitKeyHandler(m_keyHandler);
		m_keyHandler = NULL;
	}
}

void OskJapaneseMobileUi::OnActivate()
{
	ImeFrameworkInterface *fw = m_framework;
	m_numberOverlay->CloseOverlay();
	m_shift.state = 0;
	m_shift.autoCapsEnabled = fw->QueryState(3);
	m_shift.UpdateAutoCaps(fw->GetVisible());
	UpdateShiftVisuals();
}

void OskJapaneseMobileUi::OnVisibleChanged(bool visible)
{
	m_shift.UpdateAutoCaps(visible);
	UpdateShiftVisuals();
}

int OskJapaneseMobileUi::GetLanguageName(uint16_t *buf, int maxLen)
{
	const MobileLangInfo *info = &s_mobileLangTable[0];
	for (uint32_t i = 0; i < 20; ++i) {
		if (s_mobileLangTable[i].languageId == m_lang.GetLanguageId()) {
			info = &s_mobileLangTable[i];
			break;
		}
	}
	const wchar_t *name = ImeResource::GetInstance()->GetString(info->nameStrId);
	sce_paf_wcsncpy(reinterpret_cast<wchar_t *>(buf), name, maxLen);
	buf[maxLen - 1] = 0;
	return 2 * (maxLen - 1);
}

int OskJapaneseMobileUi::Prepare()
{
	ImeFrameworkInterface *fw = m_framework;
	if (m_lang.GetLanguageId() == 14 && m_lang.GetSubMode() == 2) {
		if (fw->QueryState(2) != 0) {
			m_primaryPanel = ImeAddLayeredPanel(
				this, this, &g_oskJpMobileKanaTable, &g_oskJpMobileRightAlphaTable, 6);
			m_secondaryPanel = ImeAddLayeredPanel(
				this, this, &g_oskJpMobileRomajiKanaTable, &g_oskJpMobileRightAlphaTable, 6);
		} else {
			m_primaryPanel = ImeAddLayeredPanel(
				this, this, &g_oskJpMobileKanaTable, &g_oskJpMobileRightBaseTable, 6);
			m_secondaryPanel = ImeAddLayeredPanel(
				this, this, &g_oskJpMobileRomajiKanaTable, &g_oskJpMobileRightBaseTable, 6);
		}
	} else {
		const MobileLangInfo *info = FindMobileLangInfo(m_lang);
		const ImeKeyTable *leftLower = NULL;
		const ImeKeyTable *leftUpper = NULL;
		uint8_t layoutId = 0;

		switch (info->layoutKind) {
		case 1:
			leftLower = &g_oskAzertyLowerTable;
			leftUpper = &g_oskAzertyUpperTable;
			layoutId = 2;
			break;
		case 2:
			leftLower = &g_oskQwertzLowerTable;
			leftUpper = &g_oskQwertzUpperTable;
			layoutId = 1;
			break;
		default:
			leftLower = &g_oskQwertyLowerTable;
			leftUpper = &g_oskQwertyUpperTable;
			layoutId = 0;
			break;
		}

		if (fw->QueryState(2) != 0) {
			m_primaryPanel = ImeAddLayeredPanel(
				this, this, leftLower, &g_oskLatinRightSingleLineLowerTable, layoutId);
			m_secondaryPanel = ImeAddLayeredPanel(
				this, this, leftUpper, &g_oskLatinRightSingleLineUpperTable, layoutId);
		} else {
			m_primaryPanel = ImeAddLayeredPanel(
				this, this, leftLower, &g_oskLatinRightLowerTable, layoutId);
			m_secondaryPanel = ImeAddLayeredPanel(
				this, this, leftUpper, &g_oskLatinRightUpperTable, layoutId);
		}
	}

	ImeSetPanelKeyFilter(m_primaryPanel, this);
	ImeSetPanelKeyFilter(m_secondaryPanel, this);
	m_numberOverlay = new (ImeGetHeap()) ImeNumberOverlayPanel(
		this, this, m_lang.GetLanguageId());
	m_shift.autoCapsEnabled = fw->QueryState(3);
	m_shift.UpdateAutoCaps(fw->GetVisible());
	UpdateShiftVisuals();
	return 0;
}

void OskJapaneseMobileUi::Release()
{
	SwitchPanel(NULL);
	if (m_primaryPanel != NULL)
		delete m_primaryPanel;
	if (m_secondaryPanel != NULL)
		delete m_secondaryPanel;
	if (m_numberOverlay != NULL)
		delete m_numberOverlay;

	m_numberOverlay = NULL;
	m_primaryPanel = NULL;
	m_secondaryPanel = NULL;
}

void OskJapaneseMobileUi::UpdateCandidateLayout(int mode)
{
	if (mode == 1 && m_numberOverlay->m_active) {
		m_numberOverlay->Toggle(0xBC3B3817u);
		m_shift.state = 0;
		m_shift.UpdateAutoCaps(m_framework->GetVisible());
		UpdateShiftVisuals();
	}
	ImeUnitUi::UpdateCandidateLayout(mode);
}

void OskJapaneseMobileUi::OnKeyPress(const ImeUnitEvent *ev)
{
	int code = static_cast<int>(ev->type);
	switch (code) {
	case 65538:
		m_shift.CycleShift();
		UpdateShiftVisuals();
		break;
	case 65537:
		m_keyHandler->OnBackspace();
		break;
	case 65594:
		m_keyHandler->OnDelete();
		break;
	case 65544:
	case 65589:
		m_keyHandler->OnCaretMove(0);
		break;
	case 65545:
	case 65588:
		m_keyHandler->OnCaretMove(1);
		break;
	case 65590:
		m_keyHandler->OnCaretMove(2);
		break;
	case 65591:
		m_keyHandler->OnCaretMove(3);
		break;
	default:
		break;
	}
}

void OskJapaneseMobileUi::OnKeyRelease(const ImeUnitEvent *ev)
{
	int code = static_cast<int>(ev->type);
	ImeFrameworkInterface *fw = m_framework;

	switch (code) {
	case 65537:
	case 65544:
	case 65545:
	case 65546:
		return;
	case 65539:
	case 65586:
		m_keyHandler->OnSubmit();
		return;
	case 65538:
		m_shift.UpdateOnLock();
		UpdateShiftVisuals();
		return;
	case 65540:
		m_keyHandler->OnAbort();
		return;
	case ' ':
	case 65608:
		m_keyHandler->OnKeyChar(' ');
		m_shift.ConsumeAfterChar(' ');
		UpdateShiftVisuals();
		return;
	case 65542:
		if (ev->state == 2 && fw->GetPreedit()->IsEmpty() &&
		    fw->QueryState(0) != 0) {
			m_keyHandler->OnSubmit();
		} else {
			m_keyHandler->OnEnterKey();
		}
		return;
	case 65543:
		m_numberOverlay->Toggle(0xBC3B3817u);
		m_shift.state = 0;
		m_shift.UpdateAutoCaps(fw->GetVisible());
		if (m_shift.state != 0) {
			if (m_panel == m_primaryPanel)
				SwitchPanel(m_secondaryPanel);
		} else {
			if (m_panel == m_secondaryPanel)
				SwitchPanel(m_primaryPanel);
		}
		return;
	default:
		break;
	}

	if (code >= 65586 && code < 65636)
		return;

	m_shift.ConsumeAfterChar(static_cast<uint16_t>(code));
	UpdateShiftVisuals();
	m_keyHandler->OnKeyChar(static_cast<uint16_t>(code));
}

bool OskJapaneseMobileUi::FilterKey(ImeKeyDesc *outDesc, const ImeKeyDesc *srcDesc)
{
	*outDesc = *srcDesc;
	uint32_t code = outDesc->keyCode;
	if (code == ' ') {
		outDesc->bgTexId = FindMobileLangInfo(m_lang)->spaceTexId;
	} else if (code == 65541 || code == 66050) {
		return false;
	} else if (code == 65542) {
		outDesc->bgTexId = ImeResource::GetInstance()->GetLayoutId(
			static_cast<int>(m_lang.GetLanguageId()),
			m_framework->GetEnterLabel());
	}
	return true;
}
