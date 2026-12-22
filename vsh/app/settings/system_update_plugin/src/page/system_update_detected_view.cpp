/*
 * system_update_detected_view.cpp: page_detected view
 * Covers 0x810ce3c8..0x810ce630 (CEX).
 */
#include "system_update_detected_view.h"
#include "../system_update_plugin_controller.h"
#include <common/encoded_string.h>
#include <widget/w_text.h>
#include <vsh/app/common/src/locale_format/locale_format.h>

#define RCO_ID_MSG_VERSION_VARIABLE		0xEC28B1FEu
#define RCO_ID_TEXT_DETECTED_PUP_VERSION	0x51245ADBu

using namespace paf;
using namespace paf::ui;
using namespace paf::common;

SystemUpdateDetectedView::SystemUpdateDetectedView(
	Plugin *plugin, const IDParam &pageId, const Plugin::PageOpenParam &openParam)
	: WizardPage(plugin, pageId, openParam)
{
}

SystemUpdateDetectedView::~SystemUpdateDetectedView()
{
}

void SystemUpdateDetectedView::OnInit(int32_t eventCode, Handler *handler, Event *event)
{
	(void)eventCode;
	(void)handler;
	(void)event;
	wstring text;
	text.erase(0, wstring::npos);

	const char *verStr = SystemUpdateController::Instance()->GetDetectedVersion();
	string verCopy(verStr);
	EncodedString enc;
	enc.Construct(verCopy.c_str(), EncodedString::Encoding_Utf8);

	const wchar_t *fmt = m_plugin->GetString(IDParam(RCO_ID_MSG_VERSION_VARIABLE));
	text = vshFormatMessage(fmt, enc.GetWideString());
	ScePafMisc_B45A7521(&enc);

	Widget *w = FindChild(IDParam(RCO_ID_TEXT_DETECTED_PUP_VERSION), 0);
	if (w != NULL) {
		Text *t = w->IsInherit(Text::TypeName()) ? static_cast<Text *>(w) : NULL;
		if (t != NULL)
			t->SetString(text);
	}
}
