#include "term_edit.h"
#include "term_list.h"
#include "language_settings_handler.h"
#include <std/string.h>
#include <plugin.h>
#include <timer/timer.h>
#include <graphics/surface/surface.h>
#include <ui_manager.h>
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>

#define RCO_ID_TEMPLATE_TERM_EDIT_A	0x18C0CA8Au
#define RCO_ID_TEMPLATE_TERM_EDIT_B	0xE7962045u
#define RCO_ID_TERM_EDIT_YOMI_BOX	0x61AA00D9u
#define RCO_ID_TERM_EDIT_TANGO_BOX	0xF5AA3376u
#define RCO_ID_TERM_EDIT_SCROLL_VIEW	0x290B0B4Au
#define RCO_ID_MSG_YOMI			0x013E66FFu
#define RCO_ID_MSG_TANGO		0x37B31096u
#define RCO_ID_MSG_ERROR_OCCURRED	0xC51AA4A4u
#define RCO_ID_MSG_TOO_MANY_TERMS	0x95984587u
#define RCO_ID_MSG_AT_LEAST_2_LETTERS	0xDF0385D6u
#define RCO_ID_MSG_HIRAGANA_ONLY	0xA63FA44Bu

#define RCO_ID_TEX_TEXTBOX_TOP_NORMAL	0x8F9095B7u
#define RCO_ID_TEX_TEXTBOX_TOP_FOCUS	0xC12A124Eu
#define RCO_ID_TEX_TEXTBOX_BOT_NORMAL	0x69B3BD20u
#define RCO_ID_TEX_TEXTBOX_BOT_FOCUS	0x70E205DCu

#define SCE_IME_ERROR_DIC_FULL		((int)0x80100782)
#define SCE_IME_ERROR_DIC_TOO_SHORT	((int)0x80100784)
#define SCE_IME_ERROR_DIC_INVALID_YOMI	((int)0x80100785)

const char *g_termEditOkId = "term_edit_ok";
const char *g_termEditCancelId = "term_edit_cancel";

TermEditBase *TermEditBase::s_instance = NULL;

static bool s_termTextBoxEditing = false;

namespace {

class TermEditErrorDialogHandler : public CommonGuiDialogHandler {
public:
	virtual void operator()(int dialogId, int result)
	{
		(void)result;
		SceCommonGuiDialog_BC311DC0(dialogId);
	}
};

} /* namespace */

/* ---- TermEditBase ---- */

void TermEditBase::Create(const TermEditParam *param)
{
	if (s_instance == NULL) {
		if (param->isJapanese != 0)
			s_instance = new TermEditJapanese(param);
		else
			s_instance = new TermEditGeneral(param);
	}
}

void TermEditBase::Destroy()
{
	if (s_instance != NULL) {
		delete s_instance;
		s_instance = NULL;
	}
}

TermEditBase *TermEditBase::GetInstance()
{
	return s_instance;
}

void TermEditBase::onCancel()
{
	UIManager::setFooterButtonStatus(2, g_termEditOkId);
	UIManager::setFooterButtonStatus(2, g_termEditCancelId);
	UIManager::backToPage(NULL, false);
}

void TermEditBase::showSaveError(int errorCode)
{
	paf::Plugin *plugin = paf::Plugin::Find("language_settings_plugin");
	paf::IDParam msgId(RCO_ID_MSG_ERROR_OCCURRED);
	bool showErrorCode = true;

	if (errorCode > (int)0x80100783) {
		if (errorCode <= SCE_IME_ERROR_DIC_TOO_SHORT) {
			msgId = paf::IDParam(RCO_ID_MSG_AT_LEAST_2_LETTERS);
			showErrorCode = false;
		} else if (errorCode <= SCE_IME_ERROR_DIC_INVALID_YOMI && m_isJapanese == 1) {
			msgId = paf::IDParam(RCO_ID_MSG_HIRAGANA_ONLY);
			showErrorCode = false;
		}
	} else if (errorCode == SCE_IME_ERROR_DIC_FULL) {
		msgId = paf::IDParam(RCO_ID_MSG_TOO_MANY_TERMS);
		showErrorCode = false;
	}

	CommonGuiMessageDialogParam param(errorCode);
	param.messageId = msgId.GetIDHash();
	int btnType = showErrorCode ? 2 : 0;
	param.buttonCount = btnType;
	param.defaultButton = btnType;
	param.cancelButton = btnType;
	SceCommonGuiDialog_A6422883(plugin, &param, new TermEditErrorDialogHandler(), 0);
}

void TermEditBase::onSaveComplete(int result)
{
	if (result != 0) {
		showSaveError(result);
		updateFooterButtons();
	} else {
		TermListPage::GetInstance()->reloadList();
		UIManager::setFooterButtonStatus(2, g_termEditOkId);
		UIManager::setFooterButtonStatus(2, g_termEditCancelId);
		UIManager::backToPage(NULL, false);
	}
}

/* ---- TermTextBox ---- */

void TermTextBox::setup(const char *name, const paf::wstring &guideText,
			int langId, int bgStyle, int maxLen)
{
	paf::ui::TextBox::ImeParam imeParam;
	imeParam.supportedLanguages = languageSettingsGetImeSupportedLang(langId);
	imeParam.type = 1;
	imeParam.option = 0;
	imeParam.enterLabel = 2;
	m_textBox->SetImeParam(imeParam);

	m_textBox->SetName(paf::IDParam(name));
	m_textBox->AddEventCallback(0x10000007, eventCallback, this);
	m_textBox->AddEventCallback(0x10000008, eventCallback, this);
	m_textBox->AddEventCallback(0x1000000B, eventCallback, this);
	m_textBox->AddEventCallback(0x00100004, eventCallback, this);
	m_textBox->AddEventCallback(0x0001000B, eventCallback, this);

	m_textBox->SetEditAutoTransitionMode(false);
	m_textBox->SetEditMode(true);
	if (maxLen > 0)
		m_textBox->SetMaxLength((SceUInt32)maxLen);
	if (!guideText.empty())
		ScePafWidget_3CA096AE(m_textBox, guideText);

	if (bgStyle == 1 || bgStyle == 2) {
		paf::intrusive_ptr<paf::graph::Surface> normalTex;
		paf::intrusive_ptr<paf::graph::Surface> focusTex;
		paf::Plugin *mainPlugin = paf::Plugin::Find("system_settings_main");
		if (bgStyle == 1) {
			normalTex = mainPlugin->GetTexture(paf::IDParam(RCO_ID_TEX_TEXTBOX_TOP_NORMAL));
			focusTex = mainPlugin->GetTexture(paf::IDParam(RCO_ID_TEX_TEXTBOX_TOP_FOCUS));
		} else {
			normalTex = mainPlugin->GetTexture(paf::IDParam(RCO_ID_TEX_TEXTBOX_BOT_NORMAL));
			focusTex = mainPlugin->GetTexture(paf::IDParam(RCO_ID_TEX_TEXTBOX_BOT_FOCUS));
		}
		m_textBox->SetTexture(normalTex, 0, 0);
		m_textBox->SetTexture(focusTex, 2, 0);
	}
}

void TermTextBox::onEvent(int eventId)
{
	switch (eventId) {
	case 0x1000000B:
		if (m_listener != NULL)
			m_listener->onEnterKey(m_textBox->m_name.GetID().c_str());
		break;
	case 0x10000008:
		s_termTextBoxEditing = false;
		if (m_listener != NULL)
			m_listener->onEndEdit(m_textBox->m_name.GetID().c_str());
		break;
	case 0x10000007:
		s_termTextBoxEditing = true;
		if (m_listener != NULL)
			m_listener->onBeginEdit(m_textBox->m_name.GetID().c_str());
		break;
	case 0x01000000:
		if (!s_termTextBoxEditing) {
			s_termTextBoxEditing = true;
			m_textBox->BeginEdit();
		}
		break;
	case 0x00100004:
		if (m_listener != NULL)
			m_listener->onLayout(m_textBox->m_name.GetID().c_str());
		break;
	case 0x0001000B:
		m_textBox->SetParent(m_textBox->m_parent, NULL, 6);
		break;
	default:
		break;
	}
}

void TermTextBox::eventCallback(int eventId, paf::ui::Handler *handler,
				paf::ui::Event *event, void *userData)
{
	(void)handler;
	(void)event;
	TermTextBox *self = (TermTextBox *)userData;
	if (self != NULL &&
	    (eventId == 0x1000000B || eventId == 0x10000008 ||
	     eventId == 0x10000007 || eventId == 0x01000000 ||
	     eventId == 0x00100004 || eventId == 0x0001000B)) {
		self->onEvent(eventId);
	}
}

/* ---- TermEditGeneral ---- */

TermEditGeneral::TermEditGeneral(const TermEditParam *param)
	: TermEditBase(param),
	  m_tangoBox(NULL)
{
	s_termTextBoxEditing = false;
}

TermEditGeneral::~TermEditGeneral()
{
	if (m_tangoBox != NULL)
		delete m_tangoBox;
}

void TermEditGeneral::onCreatePage(paf::ui::Widget *page)
{
	paf::Plugin *plugin = paf::Plugin::Find("language_settings_plugin");
	paf::Plugin::TemplateOpenParam openParam;
	plugin->TemplateOpen(page, paf::IDParam(RCO_ID_TEMPLATE_TERM_EDIT_A), openParam);

	paf::wstring emptyGuide(L"");
	paf::ui::TextBox *tb = NULL;
	paf::ui::Widget *child = page->FindChild(paf::IDParam(RCO_ID_TERM_EDIT_TANGO_BOX), 0);
	if (child != NULL && child->IsInherit(paf::ui::TextBox::TypeName()))
		tb = (paf::ui::TextBox *)page->FindChild(paf::IDParam(RCO_ID_TERM_EDIT_TANGO_BOX), 0);

	m_tangoBox = new TermTextBox(tb, this);
	m_tangoBox->setup("tango", emptyGuide, m_langId, 0, 25);

	if (m_editIndex >= 0) {
		TermEntry &entry = TermDictManager::GetInstance()->getEntry(m_editIndex);
		m_tangoBox->getWidget()->SetString(entry.tango);
	}

	m_tangoBox->getWidget()->SetTimeoutEvent(0, 500.0f, TermTextBox::eventCallback, m_tangoBox);
}

void TermEditGeneral::updateFooterButtons()
{
	paf::wstring text;
	m_tangoBox->getWidget()->GetString(text);
	if (!text.empty())
		UIManager::setFooterButtonStatus(1, g_termEditOkId);
	else
		UIManager::setFooterButtonStatus(2, g_termEditOkId);
	UIManager::setFooterButtonStatus(1, g_termEditCancelId);
}

void TermEditGeneral::onOk()
{
	paf::wstring text;
	m_tangoBox->getWidget()->GetString(text);
	TermEntry entry(NULL, text.c_str(), false);

	if (m_editIndex < 0)
		TermDictManager::GetInstance()->addWord(entry, this);
	else
		TermDictManager::GetInstance()->modifyWord((unsigned int)m_editIndex, entry, this);

	UIManager::setFooterButtonStatus(2, g_termEditOkId);
	UIManager::setFooterButtonStatus(2, g_termEditCancelId);
}

void TermEditGeneral::onEndEdit(const char *name)
{
	(void)name;
	updateFooterButtons();
}

void TermEditGeneral::onEnterKey(const char *name)
{
	(void)name;
	m_tangoBox->getWidget()->EndEdit();
}

/* ---- TermEditJapanese ---- */

TermEditJapanese::TermEditJapanese(const TermEditParam *param)
	: TermEditBase(param),
	  m_yomiBox(NULL),
	  m_tangoBox(NULL),
	  m_scrollView(NULL)
{
	s_termTextBoxEditing = false;
}

TermEditJapanese::~TermEditJapanese()
{
	if (m_yomiBox != NULL)
		delete m_yomiBox;
	if (m_tangoBox != NULL)
		delete m_tangoBox;
}

void TermEditJapanese::onCreatePage(paf::ui::Widget *page)
{
	paf::Plugin *plugin = paf::Plugin::Find("language_settings_plugin");
	paf::Plugin::TemplateOpenParam openParam;
	plugin->TemplateOpen(page, paf::IDParam(RCO_ID_TEMPLATE_TERM_EDIT_B), openParam);

	paf::ui::TextBox *yomiTb = NULL;
	paf::ui::Widget *yomiChild = page->FindChild(paf::IDParam(RCO_ID_TERM_EDIT_YOMI_BOX), 0);
	if (yomiChild != NULL && yomiChild->IsInherit(paf::ui::TextBox::TypeName()))
		yomiTb = (paf::ui::TextBox *)page->FindChild(paf::IDParam(RCO_ID_TERM_EDIT_YOMI_BOX), 0);

	m_yomiBox = new TermTextBox(yomiTb, this);
	{
		paf::wstring ph(plugin->GetString(paf::IDParam(RCO_ID_MSG_YOMI)));
		m_yomiBox->setup("yomi", ph, m_langId, 1, 25);
	}
	if (m_editIndex >= 0) {
		TermEntry &entry = TermDictManager::GetInstance()->getEntry(m_editIndex);
		m_yomiBox->getWidget()->SetString(entry.yomi);
	}

	paf::ui::TextBox *tangoTb = NULL;
	paf::ui::Widget *tangoChild = page->FindChild(paf::IDParam(RCO_ID_TERM_EDIT_TANGO_BOX), 0);
	if (tangoChild != NULL && tangoChild->IsInherit(paf::ui::TextBox::TypeName()))
		tangoTb = (paf::ui::TextBox *)page->FindChild(paf::IDParam(RCO_ID_TERM_EDIT_TANGO_BOX), 0);

	m_tangoBox = new TermTextBox(tangoTb, this);
	{
		paf::wstring ph(plugin->GetString(paf::IDParam(RCO_ID_MSG_TANGO)));
		m_tangoBox->setup("tango", ph, m_langId, 2, 25);
	}
	if (m_editIndex >= 0) {
		TermEntry &entry = TermDictManager::GetInstance()->getEntry(m_editIndex);
		m_tangoBox->getWidget()->SetString(entry.tango);
	}

	paf::ui::ScrollView *sv = NULL;
	paf::ui::Widget *svChild = page->FindChild(paf::IDParam(RCO_ID_TERM_EDIT_SCROLL_VIEW), 0);
	if (svChild != NULL && svChild->IsInherit(paf::ui::ScrollView::TypeName()))
		sv = (paf::ui::ScrollView *)page->FindChild(paf::IDParam(RCO_ID_TERM_EDIT_SCROLL_VIEW), 0);

	if (sv != NULL) {
		sv->SetVerticalScrollBar(NULL);
		sv->m_enable_analog = false;
		sv->EnableOverScroll(false);
		sv->SetMovableDirOn(3);
	}
	m_scrollView = sv;

	m_yomiBox->getWidget()->SetTimeoutEvent(0, 500.0f, TermTextBox::eventCallback, m_yomiBox);
}

void TermEditJapanese::updateFooterButtons()
{
	paf::wstring yomi;
	paf::wstring tango;
	m_yomiBox->getWidget()->GetString(yomi);
	m_tangoBox->getWidget()->GetString(tango);
	if (!yomi.empty() && !tango.empty())
		UIManager::setFooterButtonStatus(1, g_termEditOkId);
	else
		UIManager::setFooterButtonStatus(2, g_termEditOkId);
	UIManager::setFooterButtonStatus(1, g_termEditCancelId);
}

void TermEditJapanese::onOk()
{
	paf::wstring yomi;
	paf::wstring tango;
	m_yomiBox->getWidget()->GetString(yomi);
	m_tangoBox->getWidget()->GetString(tango);
	TermEntry entry(yomi.c_str(), tango.c_str(), false);

	if (m_editIndex < 0)
		TermDictManager::GetInstance()->addWord(entry, this);
	else
		TermDictManager::GetInstance()->modifyWord((unsigned int)m_editIndex, entry, this);

	UIManager::setFooterButtonStatus(2, g_termEditOkId);
	UIManager::setFooterButtonStatus(2, g_termEditCancelId);
}

void TermEditJapanese::scrollToTango(bool focused)
{
	if (focused) {
		SceUInt32 yomiLines = 0;
		SceUInt32 tangoLines = 0;
		int yomiRet = m_yomiBox->getWidget()->GetLineCount(yomiLines);
		int tangoRet = m_tangoBox->getWidget()->GetLineCount(tangoLines);
		if ((yomiRet | tangoRet) == 0) {
			float offset = 16.0f;
			if (yomiLines > 1)
				offset += 40.0f;
			if (tangoLines > 1)
				offset += 40.0f;
			paf::math::v2 focus(0.0f, -192.0f - offset);
			m_scrollView->SetViewFocus(focus, new paf::Timer(200.0f, 0, 0, -1, NULL), true, true);
		}
	} else {
		paf::math::v2 focus(0.0f, -192.0f);
		m_scrollView->SetViewFocus(focus, new paf::Timer(200.0f, 0, 0, -1, NULL), true, true);
	}
}

void TermEditJapanese::onBeginEdit(const char *name)
{
	if (sce_paf_strcmp(name, "tango") == 0)
		scrollToTango(true);
}

void TermEditJapanese::onEndEdit(const char *name)
{
	if (sce_paf_strcmp(name, "tango") == 0)
		scrollToTango(false);
	updateFooterButtons();
}

void TermEditJapanese::onEnterKey(const char *name)
{
	if (sce_paf_strcmp(name, "yomi") == 0) {
		s_termTextBoxEditing = true;
		m_tangoBox->getWidget()->BeginEdit();
	} else if (sce_paf_strcmp(name, "tango") == 0) {
		m_tangoBox->getWidget()->EndEdit();
	}
}

void TermEditJapanese::updateTangoPosition()
{
	paf::math::v4 pos = m_tangoBox->getWidget()->GetPos(0, NULL, paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f));
	paf::math::v4 yomiSize = *m_yomiBox->getWidget()->GetSize(0);
	pos.set_y(-yomiSize.extract_y());
	m_tangoBox->getWidget()->SetPos(pos, NULL, 0x10000, 0, 0.0f, NULL, NULL);
}

void TermEditJapanese::onLayout(const char *name)
{
	(void)name;
	if (m_tangoBox->getWidget()->IsEditing())
		scrollToTango(true);
	updateTangoPosition();
}
