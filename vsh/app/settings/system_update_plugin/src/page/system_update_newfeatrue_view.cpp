/*
 * system_update_newfeatrue_view.cpp: page_functionlist view
 * Covers 0x810cf0ac..0x810cf5dc (CEX).
 */
#include "system_update_newfeatrue_view.h"
#include "../system_update_plugin_controller.h"
#include <framework.h>
#include <common/encoded_string.h>
#include <widget/core/environment.h>
#include <widget/w_text.h>
#include <widget/w_scroll_view_base.h>
#include <vsh/app/common/src/locale_format/locale_format.h>

#define RCO_ID_PAGE_FUNCTIONLIST		0x0FBF147Cu
#define RCO_ID_TEXT_FUNCTIONLIST		0x030757B5u
#define RCO_ID_TEXT_BOX_FUNCTIONLIST		0x041B9765u
#define RCO_ID_MSG_UPDATE_NEW_FEATURES		0x55D08432u
#define RCO_ID_BTN_TOOLBAR_NEXT			0x836D5F98u

using namespace paf;
using namespace paf::ui;
using namespace paf::common;

SystemUpdateNewFeatrueView::SystemUpdateNewFeatrueView(
	Plugin *plugin, const IDParam &pageId, const Plugin::PageOpenParam &openParam)
	: WizardPage(plugin, pageId, openParam),
	  m_ownerPlugin(plugin)
{
}

SystemUpdateNewFeatrueView::~SystemUpdateNewFeatrueView()
{
}

void SystemUpdateNewFeatrueView::OnInit(int32_t eventCode, Handler *handler, Event *event)
{
	(void)eventCode;
	(void)handler;
	(void)event;
	Environment *env = Framework::Instance()->GetEnvironmentInstance();
	if (env != NULL) {
		uint32_t prio = (uint32_t)m_ownerPlugin->m_draw_priority;
		EntryRange range;
		range.m_first = prio - 10;
		range.m_last = prio;
		ScePafWidget_094DF388(env, &range);
	}

	Widget *titleW = FindChild(IDParam(RCO_ID_TEXT_FUNCTIONLIST), 0);
	if (titleW != NULL) {
		Text *titleText = titleW->IsInherit(Text::TypeName())
			? static_cast<Text *>(titleW) : NULL;
		const char *verStr = SystemUpdateController::Instance()->GetDetectedVersion();
		EncodedString enc;
		enc.Construct(verStr, EncodedString::Encoding_Utf8);
		const wchar_t *fmt = m_ownerPlugin->GetString(IDParam(RCO_ID_MSG_UPDATE_NEW_FEATURES));
		wstring formatted = vshFormatMessage(fmt, enc.GetWideString());
		if (titleText != NULL)
			titleText->SetString(formatted);
		ScePafMisc_B45A7521(&enc);
	}

	Widget *bodyW = FindChild(IDParam(RCO_ID_TEXT_BOX_FUNCTIONLIST), 0);
	if (bodyW != NULL) {
		wstring &feat = SystemUpdateController::Instance()->m_textBufs.newFeature;
		if (feat.size() > 0 && feat[feat.size() - 1] == L'\n')
			feat.erase(feat.size() - 1, wstring::npos);

		if (bodyW->IsInherit(Text::TypeName())) {
			bodyW->SetString(feat);
			bodyW->AddEventListener(0x100004,
				new EventCBListener(OnTextReady, this), true);
			bodyW->SetFocus(false);
		}
	}
}

int SystemUpdateNewFeatrueView::Close()
{
	PageBase::Close();
	Environment *env = Framework::Instance()->GetEnvironmentInstance();
	if (env != NULL) {
		uint32_t prio = (uint32_t)m_ownerPlugin->m_draw_priority;
		vector<EntryRange> &ranges = env->m_entry_ranges;
		for (vector<EntryRange>::iterator it = ranges.begin(); it != ranges.end(); ++it) {
			if (it->m_first == prio - 10 && it->m_last == prio) {
				ranges.erase(it);
				break;
			}
		}
	}
	return 0;
}

void SystemUpdateNewFeatrueView::OnTextReady(
	int eventId, Handler *handler, Event *event, void *userData)
{
	(void)eventId;
	(void)handler;
	(void)event;
	SystemUpdateNewFeatrueView *self = static_cast<SystemUpdateNewFeatrueView *>(userData);
	if (self == NULL)
		return;

	Widget *pageRoot = self->m_ownerPlugin->PageRoot(IDParam(RCO_ID_PAGE_FUNCTIONLIST));
	if (pageRoot == NULL)
		return;

	Widget *svW = pageRoot->FindChild(IDParam("scroll_view_functionlist"), 0);
	if (svW != NULL && svW->IsInherit(ScrollView::TypeName())) {
		ScrollView *sv = static_cast<ScrollView *>(svW);
		if (!sv->IsTextEventEnabled())
			SystemUpdateController::Instance()->FocusToolbarButton(RCO_ID_BTN_TOOLBAR_NEXT);
	}
}
