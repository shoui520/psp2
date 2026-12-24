/*
 * PsnView (psn_view.h).
 */
#include <stddef.h>
#include <std/new>
#include <timer/timer.h>
#include <graphics/drawobj/text_obj.h>
#include <widget/w_plane.h>
#include "kids_app_util.h"
#include "psn_view.h"

using namespace paf;

#define ID_TEMPLATE		0x18C02388
#define ID_BASE			0x5C59D696
#define ID_PANEL		0x731B4419
#define ID_SCROLL_VIEW		0xC776B5F3
#define ID_MSG_TITLE		0xD9934F0C	/* msg_about_psn */
#define ID_MSG_USERS_GUIDE	0xC2AF073C
#define ID_MSG_BACK		0xAA2C6D2A

#define USERS_GUIDE_URL		"sceman:psn"
#define SCROLL_TOP		380.0f
#define BUTTON_MARGIN		18.0f

PsnView::PsnView(Plugin *plugin) : AppView(plugin)
{
}

PsnView::~PsnView()
{
}

void PsnView::Create(ui::Widget *root)
{
	if (root == NULL)
		return;
	AppView::Create(root);
	if (m_base == NULL) {
		m_plugin->TemplateOpen(root, IDParam((uint32_t)ID_TEMPLATE),
				       Plugin::TemplateOpenParam());
		m_base = APP_FIND_CHILD(root, ui::Plane, ID_BASE);
		if (m_base != NULL)
			m_base->FindChild(IDParam((uint32_t)APP_ID_CLIPPER), 0)->m_clip_children = true;
		m_panel = root->FindChild(IDParam((uint32_t)ID_PANEL), 0);
	} else {
		m_base->Show(0xff, NULL, NULL, 0.0f);
	}
	m_scrollView = APP_FIND_CHILD(m_base, ui::ScrollView, ID_SCROLL_VIEW);
	if (m_scrollView != NULL)
		m_scrollView->SetViewFocus(math::v2(0.0f, SCROLL_TOP), new paf::Timer(0.0f), false, false);
	CreateHeader(m_base, IDParam((uint32_t)ID_MSG_TITLE));
	CreateFooter(m_base);
	if (m_okButton != NULL) {
		m_okButton->SetString(m_plugin->GetString(IDParam((uint32_t)ID_MSG_USERS_GUIDE)));

		ui::AdjustParam adjust = m_okButton->GetAdjustParam();

		adjust.m_left_margin = BUTTON_MARGIN;
		adjust.m_right_margin = BUTTON_MARGIN;
		ScePafWidget_B1C23134(m_okButton, adjust);
		m_okButton->SetAdjust(2, 0, 0);

		graph::TextObj *label = m_okButton->GetDrawObj(ui::Button::OBJ_LABEL) != NULL &&
			m_okButton->GetDrawObj(ui::Button::OBJ_LABEL)->IsInherit(
				graph::TextObj::DrawObjType()) ?
			static_cast<graph::TextObj *>(m_okButton->GetDrawObj(ui::Button::OBJ_LABEL)) :
			NULL;

		if (label != NULL)
			label->SetLayoutAttribute(graph::TextLayoutAttribute_AdjustX, true);
	}
	if (m_cancelButton != NULL)
		m_cancelButton->SetString(m_plugin->GetString(IDParam((uint32_t)ID_MSG_BACK)));
}

void PsnView::Destroy()
{
	AppView::Destroy();
}

void PsnView::OnCancel()
{
	Notify(APP_VIEW_EVENT_CANCEL, NULL);
}

void PsnView::OnOk()
{
	LaunchWebBrowser(string(USERS_GUIDE_URL));
}
