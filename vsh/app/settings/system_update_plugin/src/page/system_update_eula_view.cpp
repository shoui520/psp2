/*
 * system_update_eula_view.cpp: page_eula view
 * Covers 0x810ce890..0x810cf0ac (CEX).
 */
#include "system_update_eula_view.h"
#include "../system_update_plugin_controller.h"
#include <std/string.h>
#include <common/encoded_string.h>

#define RCO_ID_TEXT_BOX_EULA		0x00932326u
#define RCO_ID_BTN_EULA_NEXT		0x02B5CB45u
#define RCO_ID_BTN_EULA_BACK		0x6A924E8Du

using namespace paf;
using namespace paf::ui;
using namespace paf::common;

SystemUpdateEulaView::SystemUpdateEulaView(
	Plugin *plugin, const IDParam &pageId, const Plugin::PageOpenParam &openParam)
	: WizardPage(plugin, pageId, openParam),
	  m_richText(NULL),
	  m_scrollState(0),
	  m_btnNext(NULL),
	  m_btnBack(NULL)
{
}

SystemUpdateEulaView::~SystemUpdateEulaView()
{
}

void SystemUpdateEulaView::OnInit(int32_t eventCode, Handler *handler, Event *event)
{
	(void)eventCode;
	(void)handler;
	(void)event;
	Widget *w = FindChild(IDParam(RCO_ID_TEXT_BOX_EULA), 0);
	if (w != NULL) {
		m_richText = w->IsInherit(RichText::TypeName())
			? static_cast<RichText *>(w) : NULL;
		if (m_richText != NULL) {
			m_richText->m_scroll_mode = 1;
			m_richText->ScePafWidget_6A60296B(0, 22.0f);
			m_richText->SetScrollBarController(new ScrollViewScrollBarController());
			m_richText->m_layouter.m_width = 0.0f;
			m_richText->m_layouter.m_top = 103.0f;
			m_richText->m_layouter.m_bottom = 70.0f;

			EncodedString enc;
			ScePafMisc_DCBA2BD4(&enc,
				SystemUpdateController::Instance()->m_textBufs.eula.c_str(), 2);
			const char *cstr = ScePafMisc_A7C6AF5C(&enc);
			m_richText->SetCText(cstr, sce_paf_strlen(cstr));
			m_richText->AddEventListener(0x10000008,
				new EventCBListener(OnRichTextScroll, this), false);

			m_btnBack = FindChild(IDParam(RCO_ID_BTN_EULA_BACK), 0);
			if (m_btnBack != NULL)
				m_btnBack->Hide(0xff, NULL, NULL, 0.0f);

			m_btnNext = FindChild(IDParam(RCO_ID_BTN_EULA_NEXT), 0);
			if (m_btnNext != NULL)
				m_btnNext->Hide(0xff, NULL, NULL, 0.0f);
			ScePafMisc_B45A7521(&enc);
		}
	}

	AddButtonCallback(IDParam(RCO_ID_BTN_EULA_NEXT));
	AddButtonCallback(IDParam(RCO_ID_BTN_EULA_BACK));
	SetButtonKey(IDParam(RCO_ID_BTN_EULA_BACK), 0x20);

	Widget *nextW = FindChild(IDParam(RCO_ID_BTN_EULA_NEXT), 0);
	if (nextW != NULL)
		nextW->EnableFocusEvent(true);
	Widget *backW = FindChild(IDParam(RCO_ID_BTN_EULA_BACK), 0);
	if (backW != NULL)
		backW->SetFocusDirectionWidget(3, nextW);
}

void SystemUpdateEulaView::OnDecide(int32_t eventCode, Handler *handler, Event *event)
{
	(void)eventCode;
	(void)event;
	Widget *widget = static_cast<Widget *>(handler);
	if (widget == NULL)
		return;

	IDParam outId((uint32_t)0);
	if (widget == FindChild(IDParam(RCO_ID_BTN_EULA_NEXT), 0))
		outId = IDParam(RCO_ID_BTN_EULA_NEXT);
	else if (widget == FindChild(IDParam(RCO_ID_BTN_EULA_BACK), 0))
		outId = IDParam(RCO_ID_BTN_EULA_BACK);
	NotifyPageEvent(5, outId);
}

void SystemUpdateEulaView::OnRichTextScroll(
	int eventId, Handler *handler, Event *event, void *userData)
{
	(void)eventId;
	(void)handler;
	(void)event;
	SystemUpdateEulaView *self = static_cast<SystemUpdateEulaView *>(userData);
	if (self == NULL || self->m_richText == NULL)
		return;

	math::v2 contentSize = self->m_richText->m_view_box_size;
	float btnY = 9.0f - contentSize.extract_y();

	if (self->m_btnNext != NULL) {
		math::v4 nextPos(-80.0f, btnY, 0.0f, 0.0f);
		self->m_btnNext->SetPos(nextPos, NULL, 0x10000, 0, 0.0f, NULL, NULL);
		self->m_btnNext->Show(NULL, NULL, 0.0f);

		if (self->m_btnBack != NULL) {
			math::v4 backPos(0.0f, btnY, 0.0f, 0.0f);
			self->m_btnBack->SetPos(backPos, NULL, 0x10000, 0, 0.0f, NULL, NULL);
			self->m_btnBack->Show(NULL, NULL, 0.0f);
		}
	}
}
