/*
 * Shared paf::ui::MessageDialogListener implementation for VSH WebView
 * applications.
 */
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <std/string.h>
#include <std/string>
#include <std/new>
#include <plugin.h>
#include <common/string_util.h>
#include <datetime/datetime.h>
#include <versatileparam/idparam.h>
#include <widget/core/handler.h>
#include <widget/core/widget.h>
#include <widget/w_dialog.h>
#include <widget/w_check_box.h>
#include <widget/w_text_box.h>
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>
#include "app_common_message_dialog_listener.h"

using namespace paf;
using namespace paf::ui;

namespace {

/* Layout-compatible view of WebViewDialogClient for dispatching dialog results. */
class AppMessageDialogOwner {
public:
	virtual ~AppMessageDialogOwner() {}
	virtual void OnJsDialogResult(int ok) = 0;		/* +0x08 */
	virtual void OnNavigationWarningResult(int ok) = 0;	/* +0x0C */
	virtual void OnSimpleDialogResult(int ok) = 0;		/* +0x10 */
	virtual void OnBadCertDialogResult(int ok, int detail) = 0; /* +0x14 */
	virtual void OnAuthDialogResult(int ok) = 0;		/* +0x18 */
	virtual void OnGeolocationDialogResult(int ok) = 0;	/* +0x1C */
	virtual void OnGeneralDialogResult(int ok) = 0;		/* +0x20 */
};

struct AppSslCertInfo {
	common::String m_issuer;
	common::String m_subject;
	datetime::DateTime m_valid_from;
	datetime::DateTime m_valid_to;
	common::String m_host;
};

enum {
	RES_PAGE_COMMON = 0x3A918C2C,
	RES_WIDGET_DIALOG = 0x438C7285,

	RES_PART_TEXT = 0xD0791765,
	RES_PART_TEXT2 = 0x66EA7A2F,
	RES_PART_BTN1 = 0x5049F5E4,
	RES_PART_BTN2 = 0xBD559A97,
	RES_PART_BTN3 = 0xBCFBF95C,
	RES_PART_CANCEL = 0xC57612A0,
	RES_PART_PROMPT_TEXTBOX = 0x770B9F3A,
	RES_PART_CHECKBOX = 0xBAB68135,
	RES_PART_CHECKBOX_LABEL = 0xDC7297DE,
	RES_PART_AUTH_USER = 0x174D65DC,
	RES_PART_AUTH_PASS = 0xCE7DDDFC,
	RES_PART_CERT_VALID_FROM = 0x35F4F171,
	RES_PART_CERT_VALID_TO = 0xB9B47AE7,
	RES_PART_CERT_HOST = 0x5FF0565A,

	RES_TPL_JS_ALERT = 0xDB693B85,
	RES_TPL_JS_CONFIRM = 0xB5FFCC55,
	RES_TPL_JS_PROMPT = 0x0C065EED,
	RES_TPL_BAD_CERT = 0xAE7F9472,
	RES_TPL_BAD_CERT_DETAIL = 0x21DE0F60,
	RES_TPL_BASIC_AUTH = 0x6DCE986A,
	RES_TPL_GEOLOCATION = 0xE4470071,

	RES_BTN_OK = 0x805BECA6,
	RES_BTN_CANCEL = 0xADCD9ADF,
	RES_BTN_NO = 0xA060AED9,
	RES_BTN_YES = 0x18A9DA04,
	RES_BTN_DETAILS = 0x2A6DDB5B,

	RES_SND_DECIDE = 0x20413274,
	RES_SND_CANCEL = 0xC17D7980,
	RES_SND_CLOSE = 0x25D6D211,

	RES_MSG_JS_RESUBMIT = 0x3399C6FF,
	RES_MSG_DONT_SHOW_AGAIN = 0xD5914D6C,
	RES_MSG_NAV_WARN_0 = 0xBC69061A,
	RES_MSG_NAV_WARN_1 = 0x29A8044E,
	RES_MSG_CERT_ERR_0 = 0x482464CD,
	RES_MSG_CERT_ERR_1 = 0xFD293287,
	RES_MSG_CERT_ERR_2 = 0x279C428D,
	RES_MSG_CERT_ERR_3 = 0xEED49A5B,
	RES_MSG_CERT_ERR_4 = 0xEABDF968,
	RES_MSG_CERT_ERR_5 = 0xDF801FBC,
	RES_MSG_CERT_DETAIL_TITLE = 0x59CF92E5,
	RES_MSG_GEOLOCATION = 0x47E9FB6A,
	RES_MSG_GENERAL_1 = 0x49E0F3AD,
	RES_MSG_GENERAL_2 = 0xEF8E7795
};

static const CommonGuiDialogButton s_okButtons[] = {
	{ 12, RES_BTN_OK, 2, RES_SND_DECIDE },
	{ 0, 0, 0, 0 }
};

static const CommonGuiDialogButton s_cancelOkButtons[] = {
	{ 12, RES_BTN_CANCEL, 3, RES_SND_CANCEL },
	{ 13, RES_BTN_OK, 2, RES_SND_DECIDE },
	{ 0, 0, 0, 0 }
};

static const CommonGuiDialogButton s_noYesButtons[] = {
	{ 12, RES_BTN_NO, 5, RES_SND_CANCEL },
	{ 13, RES_BTN_YES, 4, RES_SND_DECIDE },
	{ 0, 0, 0, 0 }
};

static const CommonGuiDialogButton s_badCertButtons[] = {
	{ 12, RES_BTN_NO, 5, RES_SND_CANCEL },
	{ 13, RES_BTN_YES, 4, RES_SND_DECIDE },
	{ 14, RES_BTN_DETAILS, 10, RES_SND_DECIDE },
	{ 0, 0, 0, 0 }
};

static const CommonGuiDialogButton s_certDetailButtons[] = {
	{ 8, 0, 1, RES_SND_CLOSE },
	{ 0, 0, 0, 0 }
};

static const CommonGuiDialogPage s_geolocationPage = {
	{ RES_PAGE_COMMON, RES_WIDGET_DIALOG, RES_TPL_GEOLOCATION }
};

} /* namespace */

AppCommonMessageDialogListener::AppCommonMessageDialogListener()
	: m_plugin(NULL),
	  m_owner(NULL),
	  m_dontShowAgain(false),
	  m_dialogKind(0),
	  m_isOpen(false),
	  m_dialogId(-1)
{
	m_inputs[0] = L"";
	m_inputs[1] = L"";
}

AppCommonMessageDialogListener::~AppCommonMessageDialogListener()
{
}

void AppCommonMessageDialogListener::PluginOnStart(Plugin *plugin)
{
	m_plugin = plugin;
}

void *AppCommonMessageDialogListener::Method3()
{
	return m_owner;
}

void AppCommonMessageDialogListener::Method4(bool value)
{
	m_dontShowAgain = value;
}

bool AppCommonMessageDialogListener::Method5()
{
	return m_dontShowAgain;
}

void AppCommonMessageDialogListener::Method6(const wstring &text)
{
	m_inputs[m_activeInputIndex] = text;
}

const wstring *AppCommonMessageDialogListener::Method7(int index)
{
	return &m_inputs[index];
}

bool AppCommonMessageDialogListener::Method8()
{
	return m_isOpen;
}

int AppCommonMessageDialogListener::Method9(MessageDialogParam *param)
{
	if (m_plugin == NULL)
		return -1;

	CommonGuiDialogPage pages[3] = {
		{ { RES_PAGE_COMMON, RES_WIDGET_DIALOG, RES_TPL_JS_ALERT } },
		{ { RES_PAGE_COMMON, RES_WIDGET_DIALOG, RES_TPL_JS_CONFIRM } },
		{ { RES_PAGE_COMMON, RES_WIDGET_DIALOG, RES_TPL_JS_PROMPT } }
	};

	Dialog::PartsList parts[] = {
		{ 1, IDParam("", RES_PART_TEXT) },
		{ 12, IDParam("", RES_PART_BTN1) },
		{ 13, IDParam("", RES_PART_BTN2) },
		{ 22, IDParam("", RES_PART_PROMPT_TEXTBOX) },
		{ 20, IDParam("", RES_PART_CHECKBOX) },
		{ 21, IDParam("", RES_PART_CHECKBOX_LABEL) },
		{ 0, IDParam("") }
	};

	CommonGuiDialogLayout layouts[6] = {
		{ &pages[0], parts, s_okButtons },
		{ &pages[1], parts, s_cancelOkButtons },
		{ &pages[2], parts, s_cancelOkButtons },
		{ &pages[1], parts, s_noYesButtons },
		{ &pages[1], parts, s_noYesButtons },
		SceCommonGuiDialog_AF75CA6D
	};

	uint32_t msgIds[6] = { 0, 0, 0, RES_MSG_JS_RESUBMIT, 0, 0 };

	m_dontShowAgain = false;
	m_owner = param->owner;
	m_dialogKind = param->values[0];
	m_inputs[0] = L"";

	const wchar_t *msg = NULL;
	uint32_t msgId = msgIds[param->values[1]];
	if (msgId != 0)
		msg = m_plugin->GetString(IDParam("", msgId));

	m_dialogId = SceCommonGuiDialog_6CE14F66(m_plugin, wstring(), wstring(msg),
						 &layouts[param->values[1]],
						 OnDialogButton, this);
	m_isOpen = true;
	if (m_dialogId < 0) {
		m_isOpen = false;
		return -1;
	}

	const wchar_t *checkStr = m_plugin->GetString(IDParam("", RES_MSG_DONT_SHOW_AGAIN));
	Widget *checkLabel = SceCommonGuiDialog_8947FC23(m_dialogId, 21);
	if (checkLabel != NULL)
		checkLabel->SetString(wstring(checkStr));

	if (param->title.GetWString().size() != 0) {
		Widget *textWidget = SceCommonGuiDialog_8947FC23(m_dialogId, 1);
		if (textWidget != NULL)
			textWidget->SetString(param->title.GetWString());
	}

	Widget *inputWidget = SceCommonGuiDialog_8947FC23(m_dialogId, 22);
	common::String defaultText(param->message);
	/* built and destroyed, never used, as in Sony's build */
	wstring emptyText;
	if (inputWidget != NULL) {
		if (param->message.GetWString().size() != 0) {
			inputWidget->SetString(defaultText.GetWString());
			m_inputs[0] = defaultText.GetWString();
		}
		TextBox *textBox = NULL;
		if (inputWidget->IsInherit(TextBox::TypeName()))
			textBox = static_cast<TextBox *>(inputWidget);
		textBox->AddEventListener(TextBox::CB_TEXT_BOX_EDIT_BEGIN,
					  new EventCBListener(OnTextBoxInput0, this), true);
		textBox->AddEventListener(TextBox::CB_TEXT_BOX_EDIT_END,
					  new EventCBListener(OnTextBoxEvent, this), true);
		textBox->AddEventListener(TextBox::CB_TEXT_BOX_ENTER_PRESSED,
					  new EventCBListener(OnTextBoxEvent, this), true);
		textBox->AddEventListener(TextBox::CB_TEXT_BOX_STRING_CHANGED,
					  new EventCBListener(OnTextBoxEvent, this), true);
	}

	return 0;
}

int AppCommonMessageDialogListener::Method10(MessageDialogParam *param)
{
	if (m_plugin == NULL)
		return -1;

	m_owner = param->owner;
	m_dialogKind = param->values[0];

	const wchar_t *msg = NULL;
	switch (param->values[1]) {
	case 0:
		msg = m_plugin->GetString(IDParam("", RES_MSG_NAV_WARN_0));
		break;
	case 1:
		msg = m_plugin->GetString(IDParam("", RES_MSG_NAV_WARN_1));
		break;
	default:
		break;
	}

	m_dialogId = SceCommonGuiDialog_6CE14F66(m_plugin, wstring(), wstring(msg),
						 &SceCommonGuiDialog_6CD802FC,
						 OnDialogButton, this);
	m_isOpen = true;
	if (m_dialogId < 0) {
		m_isOpen = false;
		return -1;
	}
	return 0;
}

int AppCommonMessageDialogListener::Method11(MessageDialogParam *param)
{
	if (m_plugin == NULL)
		return -1;

	m_owner = param->owner;
	m_dialogKind = param->values[0];

	m_dialogId = SceCommonGuiDialog_6CE14F66(m_plugin, wstring(),
						 wstring(param->title.GetWString().c_str()),
						 &SceCommonGuiDialog_AF75CA6D,
						 OnDialogButton, this);
	m_isOpen = true;
	if (m_dialogId < 0) {
		m_isOpen = false;
		return -1;
	}
	return 0;
}

int AppCommonMessageDialogListener::Method12(MessageDialogParam *param)
{
	if (m_plugin == NULL)
		return -1;

	CommonGuiDialogPage page = {
		{ RES_PAGE_COMMON, RES_WIDGET_DIALOG, RES_TPL_BAD_CERT }
	};

	Dialog::PartsList parts[] = {
		{ 1, IDParam("", RES_PART_TEXT) },
		{ 12, IDParam("", RES_PART_BTN1) },
		{ 13, IDParam("", RES_PART_BTN2) },
		{ 14, IDParam("", RES_PART_BTN3) },
		{ 0, IDParam("") }
	};

	CommonGuiDialogButton buttons[4];
	memcpy(buttons, s_badCertButtons, sizeof(buttons));

	CommonGuiDialogLayout layout = { &page, parts, buttons };

	uint32_t errMsgIds[6] = {
		RES_MSG_CERT_ERR_0,
		RES_MSG_CERT_ERR_1,
		RES_MSG_CERT_ERR_2,
		RES_MSG_CERT_ERR_3,
		RES_MSG_CERT_ERR_4,
		RES_MSG_CERT_ERR_5
	};

	m_owner = param->owner;
	m_dialogKind = param->values[0];

	const wchar_t *msg = m_plugin->GetString(IDParam("", errMsgIds[param->values[1]]));
	m_dialogId = SceCommonGuiDialog_6CE14F66(m_plugin, wstring(), wstring(msg),
						 &layout, OnDialogButton, this);
	m_isOpen = true;
	if (m_dialogId < 0) {
		m_isOpen = false;
		return -1;
	}
	return 0;
}

int AppCommonMessageDialogListener::Method13(MessageDialogParam *param, void *texts, int arg)
{
	(void)arg;
	if (m_plugin == NULL)
		return -1;

	const AppSslCertInfo *cert = static_cast<const AppSslCertInfo *>(texts);

	CommonGuiDialogPage page = {
		{ RES_PAGE_COMMON, RES_WIDGET_DIALOG, RES_TPL_BAD_CERT_DETAIL }
	};

	Dialog::PartsList parts[] = {
		{ 8, IDParam("", RES_PART_CANCEL) },
		{ 23, IDParam("", RES_PART_TEXT) },
		{ 24, IDParam("", RES_PART_TEXT2) },
		{ 25, IDParam("", RES_PART_CERT_VALID_FROM) },
		{ 26, IDParam("", RES_PART_CERT_VALID_TO) },
		{ 27, IDParam("", RES_PART_CERT_HOST) },
		{ 0, IDParam("") }
	};

	CommonGuiDialogLayout layout = { &page, parts, s_certDetailButtons };

	m_owner = param->owner;
	m_dialogKind = param->values[0];

	const wchar_t *heading = m_plugin->GetString(IDParam("", RES_MSG_CERT_DETAIL_TITLE));
	m_dialogId = SceCommonGuiDialog_6CE14F66(m_plugin, wstring(heading), wstring((const wchar_t *)NULL),
						 &layout, OnDialogButton, this);
	m_isOpen = true;
	if (m_dialogId >= 0) {
		Widget *issuerWidget = SceCommonGuiDialog_8947FC23(m_dialogId, 23);
		if (issuerWidget != NULL)
			issuerWidget->SetString(cert->m_issuer.GetWString());

		Widget *subjectWidget = SceCommonGuiDialog_8947FC23(m_dialogId, 24);
		if (subjectWidget != NULL)
			subjectWidget->SetString(cert->m_subject.GetWString());

		wstring dateFmt(L"%x");
		wchar_t fromBuf[64] = { 0 };
		cert->m_valid_from.Format(fromBuf, 64, dateFmt.c_str(), false);
		Widget *fromWidget = SceCommonGuiDialog_8947FC23(m_dialogId, 25);
		if (fromWidget != NULL)
			fromWidget->SetString(wstring(fromBuf));

		wchar_t toBuf[64] = { 0 };
		cert->m_valid_to.Format(toBuf, 64, dateFmt.c_str(), false);
		Widget *toWidget = SceCommonGuiDialog_8947FC23(m_dialogId, 26);
		if (toWidget != NULL)
			toWidget->SetString(wstring(toBuf));

		Widget *hostWidget = SceCommonGuiDialog_8947FC23(m_dialogId, 27);
		if (hostWidget != NULL)
			hostWidget->SetString(cert->m_host.GetWString());
	} else {
		m_isOpen = false;
	}

	return m_dialogId;
}

int AppCommonMessageDialogListener::Method14(MessageDialogParam *param,
					     const MessageDialogTexts &texts)
{
	if (m_plugin == NULL)
		return -1;

	CommonGuiDialogPage page = {
		{ RES_PAGE_COMMON, RES_WIDGET_DIALOG, RES_TPL_BASIC_AUTH }
	};

	Dialog::PartsList parts[] = {
		{ 23, IDParam("", RES_PART_TEXT) },
		{ 24, IDParam("", RES_PART_TEXT2) },
		{ 22, IDParam("", RES_PART_AUTH_USER) },
		{ 28, IDParam("", RES_PART_AUTH_PASS) },
		{ 12, IDParam("", RES_PART_BTN1) },
		{ 13, IDParam("", RES_PART_BTN2) },
		{ 0, IDParam("") }
	};

	CommonGuiDialogLayout layout = { &page, parts, s_cancelOkButtons };

	m_owner = param->owner;
	m_dialogKind = param->values[0];

	m_dialogId = SceCommonGuiDialog_6CE14F66(m_plugin, wstring(), wstring((const wchar_t *)NULL),
						 &layout, OnDialogButton, this);
	m_isOpen = true;
	if (m_dialogId >= 0) {
		Widget *line0 = SceCommonGuiDialog_8947FC23(m_dialogId, 23);
		if (line0 != NULL)
			line0->SetString(texts.line_primary.GetWString());

		Widget *line1 = SceCommonGuiDialog_8947FC23(m_dialogId, 24);
		if (line1 != NULL)
			line1->SetString(texts.line_secondary.GetWString());

		Widget *userWidget = SceCommonGuiDialog_8947FC23(m_dialogId, 22);
		if (userWidget != NULL) {
			m_inputs[0] = L"";
			if (texts.username.GetWString().size() != 0) {
				userWidget->SetString(texts.username.GetWString());
				m_inputs[0] = texts.username.GetWString();
			}
			if (userWidget->IsInherit(TextBox::TypeName())) {
				userWidget->AddEventListener(TextBox::CB_TEXT_BOX_EDIT_BEGIN,
							     new EventCBListener(OnTextBoxInput0, this), true);
				userWidget->AddEventListener(TextBox::CB_TEXT_BOX_EDIT_END,
							     new EventCBListener(OnTextBoxEvent, this), true);
				userWidget->AddEventListener(TextBox::CB_TEXT_BOX_ENTER_PRESSED,
							     new EventCBListener(OnTextBoxEvent, this), true);
				userWidget->AddEventListener(TextBox::CB_TEXT_BOX_STRING_CHANGED,
							     new EventCBListener(OnTextBoxEvent, this), true);
			}
		}

		Widget *passWidget = SceCommonGuiDialog_8947FC23(m_dialogId, 28);
		if (passWidget != NULL) {
			m_inputs[1] = L"";
			if (texts.password.GetWString().size() != 0) {
				passWidget->SetString(texts.password.GetWString());
				m_inputs[1] = texts.password.GetWString();
			}
			if (passWidget->IsInherit(TextBox::TypeName())) {
				passWidget->AddEventListener(TextBox::CB_TEXT_BOX_EDIT_BEGIN,
							     new EventCBListener(OnTextBoxInput1, this), true);
				passWidget->AddEventListener(TextBox::CB_TEXT_BOX_EDIT_END,
							     new EventCBListener(OnTextBoxEvent, this), true);
				passWidget->AddEventListener(TextBox::CB_TEXT_BOX_ENTER_PRESSED,
							     new EventCBListener(OnTextBoxEvent, this), true);
				passWidget->AddEventListener(TextBox::CB_TEXT_BOX_STRING_CHANGED,
							     new EventCBListener(OnTextBoxEvent, this), true);
			}
		}
	} else {
		m_isOpen = false;
	}

	return m_dialogId;
}

int AppCommonMessageDialogListener::Method15(MessageDialogParam *param,
					     const common::String &origin)
{
	if (m_plugin == NULL)
		return -1;

	m_owner = param->owner;
	m_dialogKind = param->values[0];

	static Dialog::PartsList s_parts[] = {
		{ 1, IDParam("", RES_PART_TEXT) },
		{ 2, IDParam("", RES_PART_TEXT2) },
		{ 12, IDParam("", RES_PART_BTN1) },
		{ 13, IDParam("", RES_PART_BTN2) },
		{ 0, IDParam("") }
	};

	CommonGuiDialogLayout layout = { &s_geolocationPage, s_parts, s_noYesButtons };

	m_dialogId = SceCommonGuiDialog_6CE14F66(m_plugin, wstring(), wstring((const wchar_t *)NULL),
						 &layout, OnDialogButton, this);
	if (m_dialogId >= 0) {
		m_isOpen = true;
		Widget *msgWidget = SceCommonGuiDialog_8947FC23(m_dialogId, 1);
		if (msgWidget != NULL) {
			const wchar_t *msg = m_plugin->GetString(IDParam("", RES_MSG_GEOLOCATION));
			msgWidget->SetString(wstring(msg));
		}
		Widget *originWidget = SceCommonGuiDialog_8947FC23(m_dialogId, 2);
		if (originWidget != NULL)
			originWidget->SetString(origin.GetWString());
	} else {
		m_isOpen = false;
	}

	int ret = 0;
	if (m_dialogId < 0)
		ret = -1;
	return ret;
}

int AppCommonMessageDialogListener::Method16(MessageDialogParam *param)
{
	if (m_plugin == NULL)
		return -1;

	CommonGuiDialogLayout layouts[4] = {
		SceCommonGuiDialog_AF75CA6D,
		SceCommonGuiDialog_EF7F04DD,
		SceCommonGuiDialog_92752DE2,
		SceCommonGuiDialog_6CD802FC
	};

	m_owner = param->owner;
	m_dialogKind = param->values[0];

	const wchar_t *msg = NULL;
	if (param->values[3] != 0) {
		uint32_t msgIds[3] = { 0, RES_MSG_GENERAL_1, RES_MSG_GENERAL_2 };
		msg = m_plugin->GetString(IDParam("", msgIds[param->values[3]]));
	}

	m_dialogId = SceCommonGuiDialog_6CE14F66(m_plugin, wstring(), wstring(msg),
						 &layouts[param->values[1]],
						 OnDialogButton, this);
	m_isOpen = true;
	if (m_dialogId < 0)
		m_isOpen = false;

	if (msg == NULL && param->title.GetWString().size() != 0) {
		Widget *textWidget = SceCommonGuiDialog_8947FC23(m_dialogId, 1);
		if (textWidget != NULL)
			textWidget->SetString(param->title.GetWString());
	}

	return 0;
}

int AppCommonMessageDialogListener::Method17(MessageDialogParam *param)
{
	if (m_plugin == NULL || !Method8())
		return -1;

	if (param->owner == m_owner) {
		OnDialogButton(m_dialogId, 0, this);
		m_isOpen = false;
		m_owner = NULL;
		m_dialogKind = 0;
		SceCommonGuiDialog_BC311DC0(m_dialogId);
		m_dialogId = -1;
		return -1;
	}

	return (int)m_owner;
}

void AppCommonMessageDialogListener::OnDialogButton(SceInt32 dialogId, SceInt32 result,
						    void *userData)
{
	int ok = 0;
	int detail = 0;

	if (result == 10)
		detail = 1;
	else if (result == 4 || result == 2)
		ok = 1;

	AppCommonMessageDialogListener *self =
		static_cast<AppCommonMessageDialogListener *>(userData);
	if (self != NULL) {
		int kind = self->m_dialogKind;
		if (kind == 1) {
			Widget *widget = SceCommonGuiDialog_8947FC23(dialogId, 20);
			if (widget != NULL && widget->IsInherit(CheckBox::TypeName())) {
				CheckBox *cb = static_cast<CheckBox *>(widget);
				self->Method4(cb->IsChecked());
			}
		}

		if (detail == 0) {
			self->m_isOpen = false;
			SceCommonGuiDialog_BC311DC0(dialogId);
		}

		AppMessageDialogOwner *owner =
			static_cast<AppMessageDialogOwner *>(self->Method3());
		if (owner != NULL) {
			switch (kind) {
			case 0:
				owner->OnGeneralDialogResult(ok);
				break;
			case 1:
				owner->OnJsDialogResult(ok);
				break;
			case 2:
				owner->OnBadCertDialogResult(ok, detail);
				break;
			case 3:
				self->m_dialogKind = 2;
				break;
			case 4:
				owner->OnNavigationWarningResult(ok);
				break;
			case 5:
				owner->OnSimpleDialogResult(ok);
				break;
			case 6:
				owner->OnAuthDialogResult(ok);
				break;
			case 7:
				owner->OnGeolocationDialogResult(ok);
				break;
			default:
				break;
			}
		}
	}
}

void AppCommonMessageDialogListener::OnTextBoxEvent(int32_t type, Handler *self,
						    Event *event, void *userData)
{
	(void)event;
	wstring text;

	if (self == NULL || userData == NULL)
		return;

	TextBox *textBox = static_cast<TextBox *>(self);
	AppCommonMessageDialogListener *listener =
		static_cast<AppCommonMessageDialogListener *>(userData);

	if (type == TextBox::CB_TEXT_BOX_EDIT_END ||
	    type == TextBox::CB_TEXT_BOX_STRING_CHANGED) {
		textBox->GetString(text);
		listener->Method6(text);
	} else if (type == TextBox::CB_TEXT_BOX_ENTER_PRESSED) {
		textBox->EndEdit();
	} else if (type == TextBox::CB_TEXT_BOX_EDIT_BEGIN) {
		textBox->BeginEdit();
	}
}

void AppCommonMessageDialogListener::OnTextBoxInput0(int32_t type, Handler *self,
						     Event *event, void *userData)
{
	AppCommonMessageDialogListener *listener =
		static_cast<AppCommonMessageDialogListener *>(userData);
	if (listener != NULL)
		listener->m_activeInputIndex = 0;
	OnTextBoxEvent(type, self, event, userData);
}

void AppCommonMessageDialogListener::OnTextBoxInput1(int32_t type, Handler *self,
						     Event *event, void *userData)
{
	AppCommonMessageDialogListener *listener =
		static_cast<AppCommonMessageDialogListener *>(userData);
	if (listener != NULL)
		listener->m_activeInputIndex = 1;
	OnTextBoxEvent(type, self, event, userData);
}
