#include <stddef.h>
#include <std/string.h>
#include <appmgr.h>
#include <common/encoded_string.h>
#include <graphics/text/text_style.h>
#include <math/using_vectormath/v4.h>
#include <widget/w_text.h>
#include "tel_operator_message_detail.h"

namespace telephony {
namespace settings {

namespace {

enum {
	kEventPageClosed = 0x1000B,
	kEventDeleteMessage = 0x10055
};

static const wchar_t *const kUrlPrefixes[] = {
	L"http://",
	L"https://"
};

} /* namespace */

/* 0x81100EA8 */
TelOperatorMessageDetail::TelOperatorMessageDetail()
	: TelGuiObservable("SceTelSetOpeMsgDetail")
{
}

/* 0x81100F2A / 0x81100FDA */
TelOperatorMessageDetail::~TelOperatorMessageDetail()
{
}

/* 0x81100FEA */
const char *TelOperatorMessageDetail::GetPageId()
{
	return "telephony_operator_message_detail";
}

/* 0x81100FF4 */
void TelOperatorMessageDetail::Open(const void *param)
{
	m_message = *static_cast<const TelSmsMessage *>(param);
	UIManager::open("telephony_misc_gui.xml", GetPageId(), 0);
}

/* 0x81101110 */
int TelOperatorMessageDetail::Initialize(TelSetShellServiceClientWrapper *client)
{
	(void)client;
	RegisterHandler(this);
	return 0;
}

/* 0x8110111C */
int TelOperatorMessageDetail::Terminate()
{
	UnregisterHandler(this);
	return 0;
}

/* 0x81101128 */
void TelOperatorMessageDetail::OnPageClose()
{
	paf::string pageId(GetPageId());
	TelPageEvent ev(kEventPageClosed, -1, -1, pageId);

	NotifyObservers(ev);
}

/* 0x8110122A */
void TelOperatorMessageDetail::OnPageActivate(const char *pageId, SceInt32 type,
					      paf::ui::Scene *page)
{
	(void)pageId;
	(void)type;
	paf::ui::Widget *lv = page->FindChild(paf::IDParam(0x90531F74u), 0); /* "list_view" */

	if (lv != NULL) {
		lv->SetFocusDirection(2, paf::IDParam(0x4810335Bu)); /* "main_page_button_back" */
		lv->SetFocus(false);
	}
}

/* 0x8110132C */
void TelOperatorMessageDetail::OnPageDeactivate(const char *pageId, SceInt32 type,
						paf::ui::Scene *page)
{
	(void)pageId;
	(void)type;
	paf::IDParam bodyId(0xBA61CD6Eu); /* "message_detail_body_text" */
	paf::ui::Widget *body = NULL;

	if (page->FindChild(bodyId, 0) != NULL &&
	    page->FindChild(bodyId, 0)->IsInherit(paf::ui::Text::TypeName())) {
		body = page->FindChild(bodyId, 0);
	}
	DeleteWidgetCallbacks(body);
}

/* 0x811014AC */
void TelOperatorMessageDetail::ParseLinks(const paf::wstring &body, paf::ui::Text *text)
{
	SceSize pos = 0;

	while (pos < body.size()) {
		SceSize step = 1;

		for (SceSize k = 0; k < 1; ++k) {
			paf::wstring prefix(kUrlPrefixes[k]);

			if (body.substr(pos, prefix.size()) == prefix) {
				step = prefix.size();
				SceSize idx = pos + prefix.size();

				while (idx < body.size()) {
					wchar_t ch = body[idx];

					if (ch != '!' && (ch < '#' || ch > ';') && ch != '=' &&
					    (ch < '?' || ch > 'Z') && ch != '_' &&
					    (ch < 'a' || ch > 'z') && ch != '~')
						break;
					++idx;
					++step;
				}
				ScePafWidget_4D5F35D5(text, pos, step);
				break;
			}
		}
		pos += step;
	}
}

/* 0x81101612 */
SceInt32 TelOperatorMessageDetail::OnPostCreate(const char *elementId, paf::ui::Widget *widget)
{
	if (sce_paf_strncmp(elementId, "telephony_message_detail",
			    sce_paf_strlen("telephony_message_detail")) == 0 &&
	    widget != NULL) {
		paf::Plugin::TemplateOpenParam param;
		paf::IDParam tmplId(0xC398AB5Fu); /* "template_message_detail" */

		if (GetPlugin()->TemplateOpen(widget, tmplId, param) == 0) {
			paf::IDParam dateId(0xCD7232AEu); /* "message_detail_date_text" */
			paf::ui::Text *dateText = NULL;

			if (widget->FindChild(dateId, 0) != NULL &&
			    widget->FindChild(dateId, 0)->IsInherit(paf::ui::Text::TypeName())) {
				dateText = static_cast<paf::ui::Text *>(
					widget->FindChild(dateId, 0));
			}

			paf::wstring body = m_message.FormatDisplayBody();
			TelDateTime dt = m_message.GetHistoryTime();
			paf::wstring dateStr = dt.FormatLocaleString();

			dateText->SetString(dateStr);

			paf::IDParam bodyId(0xBA61CD6Eu); /* "message_detail_body_text" */
			paf::ui::Text *bodyText = NULL;

			if (widget->FindChild(bodyId, 0) != NULL &&
			    widget->FindChild(bodyId, 0)->IsInherit(paf::ui::Text::TypeName())) {
				bodyText = static_cast<paf::ui::Text *>(
					widget->FindChild(bodyId, 0));
			}
			bodyText->SetString(body);

			paf::graph::TextStyle style;

			bodyText->GetStyle(0, style);
			style.SetStyleAttribute(paf::graph::TextStyleAttribute_Underline, false);
			paf::math::v4 color(0.0f, 0.0f, 1.0f, 1.0f);

			style.SetStyleAttribute(paf::graph::TextStyleAttribute_Color, color);
			ScePafWidget_B2A7DF66(bodyText, 1, style);
			ParseLinks(body, bodyText);
			AddWidgetCallback(bodyText, 0x10000003,
					  &TelOperatorMessageDetail::OnLinkPressed, NULL);
		}

		paf::ui::Widget *parent = widget->m_parent;
		paf::IDParam titleId(0x857FDA14u); /* "main_page_title_text" */
		paf::ui::Text *titleText = NULL;

		if (parent->FindChild(titleId, 0) != NULL &&
		    parent->FindChild(titleId, 0)->IsInherit(paf::ui::Text::TypeName())) {
			titleText = static_cast<paf::ui::Text *>(parent->FindChild(titleId, 0));
		}
		if (titleText != NULL) {
			paf::string sender = telFormatString("%s",
				m_message.GetFirstPeer().GetAddress().GetNumber().GetDigits());
			paf::common::EncodedString enc;
			ScePafMisc_09BAD2FF(&enc, sender.c_str(),
					    paf::common::EncodedString::Encoding_Utf8);
			paf::wstring titleW(ScePafMisc_53948F03(&enc));
			ScePafMisc_B45A7521(&enc);

			titleText->SetString(titleW);
		}
	}
	return 0;
}

/* 0x81101C62 */
bool TelOperatorMessageDetail::HasUrlPrefix(const paf::wstring &text)
{
	for (SceSize k = 0; k < 1; ++k) {
		paf::wstring prefix(kUrlPrefixes[k]);

		if (text.substr(0, prefix.size()) == prefix)
			return true;
	}
	return false;
}

/* 0x81101D36 */
void TelOperatorMessageDetail::OnLinkPressed(int type, paf::ui::Handler *handler,
					     paf::ui::Event *event, void *userData)
{
	(void)type;
	(void)userData;
	if (handler == NULL)
		return;
	paf::ui::Text *text = static_cast<paf::ui::Text *>(handler);
	paf::wstring str;

	text->GetString(str);
	SceUInt32 start = (SceUInt32)event->m_data[0];
	SceUInt32 len = (SceUInt32)event->m_data[1];
	SceUInt32 kind = (SceUInt32)event->m_data[2];

	str = str.substr(start, len);
	paf::string uri("");

	if (kind == 1) {
		paf::common::EncodedString enc;
		ScePafMisc_DCBA2BD4(&enc, str.c_str(), paf::common::EncodedString::Encoding_Utf16);
		uri = ScePafMisc_A7C6AF5C(&enc);
		ScePafMisc_B45A7521(&enc);
	} else if (kind == 2) {
		paf::common::EncodedString enc;
		ScePafMisc_DCBA2BD4(&enc, str.c_str(), paf::common::EncodedString::Encoding_Utf16);
		paf::string addr(ScePafMisc_A7C6AF5C(&enc));
		ScePafMisc_B45A7521(&enc);

		if (!addr.empty())
			uri = paf::string("mailto:") + addr;
	} else if (HasUrlPrefix(str)) {
		paf::common::EncodedString enc;
		ScePafMisc_DCBA2BD4(&enc, str.c_str(), paf::common::EncodedString::Encoding_Utf16);
		uri = ScePafMisc_A7C6AF5C(&enc);
		ScePafMisc_B45A7521(&enc);
	}

	if (!uri.empty())
		sceAppMgrLaunchAppByUri(0x120000, uri.c_str());
}

/* 0x81101FAE */
void TelOperatorMessageDetail::OnFooterButtonPressed(int index)
{
	if (index == 0) {
		TelEventWithPayload<TelSmsMessageId, 2> ev(kEventDeleteMessage, m_message.GetMessageId());

		NotifyObservers(ev);
	}
}

} /* namespace settings */
} /* namespace telephony */
