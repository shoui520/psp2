#include "tel_option_menu.h"

#include <std/map>
#include <widget/w_corner_button.h>
#include "tel_handler_base.h"
#include "tel_common.h"
#include <popup_list.h>

namespace telephony {
namespace settings {

static const paf::math::v4 s_optionIconColor(0.0f, 0.81960785f, 0.11764706f, 0.93f);
static const SceUInt32 kHashOptionButton = 0x95110B01u;
static const SceUInt32 kHashTemplateOptionButton = 0x2EF44D83u;

TelOptionMenu::TelOptionMenu(paf::ui::Scene *page,
			     const paf::vector<TelOptionMenuItem> &items,
			     TelOptionMenuCallback *callback)
	: m_page(page),
	  m_items(items),
	  m_callback(callback),
	  m_popupId(-1),
	  m_isShown(false)
{
}

/* 0x810F5898 */
TelOptionMenu::~TelOptionMenu()
{
}

/* 0x810F58F4 */
void TelOptionMenu::Show()
{
	if (m_page == NULL)
		return;

	paf::ui::CornerButton *btn =
		TEL_FIND_CHILD(m_page, paf::ui::CornerButton, kHashOptionButton);

	if (btn == NULL) {
		paf::Plugin *plugin = TelHandlerBase::GetPlugin();

		if (plugin->TemplateOpen(m_page, paf::IDParam(kHashTemplateOptionButton),
					 paf::Plugin::TemplateOpenParam()) != 0)
			return;
		btn = TEL_FIND_CHILD(m_page, paf::ui::CornerButton, kHashOptionButton);
	}

	if (btn != NULL) {
		ScePafWidget_44B22ACA(btn, (paf::common::transition::Type)255, 0.0f, NULL, NULL);
		btn->AddEventCallback(paf::ui::ButtonBase::CB_BTN_DECIDE,
				      OnButtonPressedStatic, this);
		btn->GetDrawObj(0)->SetColor(s_optionIconColor);
		m_isShown = true;
	}
}

/* 0x810F5D04 */
void TelOptionMenu::Hide()
{
	if (m_page == NULL)
		return;

	paf::ui::CornerButton *btn =
		TEL_FIND_CHILD(m_page, paf::ui::CornerButton, kHashOptionButton);

	if (btn != NULL) {
		btn->DeleteEventCallback(paf::ui::ButtonBase::CB_BTN_DECIDE,
					 OnButtonPressedStatic, this);
		ScePafWidget_F1176ACC(btn, (paf::common::transition::Type)255, 0.0f, NULL, NULL);
		m_isShown = false;
	}
	if (m_popupId >= 0) {
		shellPopupListClose(m_popupId);
		m_popupId = -1;
	}
}

/* 0x810F5EC8 */
void TelOptionMenu::OnButtonPressed(int type, paf::ui::Handler *handler, paf::ui::Event *event)
{
	(void)type;
	(void)event;
	if (handler == NULL || m_items.empty())
		return;

	paf::vector<ShellPopupListItem> popupItems;

	for (paf::vector<TelOptionMenuItem>::iterator it = m_items.begin();
	     it != m_items.end(); ++it) {
		ShellPopupListItem item;

		item.text = it->label;
		item.disabled = it->disabled;
		popupItems.push_back(item);
	}

	ShellPopupListParam param(3, TelHandlerBase::GetPlugin());

	param.anchor = static_cast<paf::ui::Widget *>(handler);
	param.items = popupItems;
	param.padding[1] = 70.0f;
	param.SetSelectCallback(OnPopupSelectedStatic, this);
	m_popupId = shellPopupListOpen(&param, 0, 0);
}

/* 0x810F60EC */
void TelOptionMenu::OnButtonPressedStatic(int type, paf::ui::Handler *handler,
					  paf::ui::Event *event, void *userData)
{
	TelOptionMenu *self = static_cast<TelOptionMenu *>(userData);

	if (self != NULL)
		self->OnButtonPressed(type, handler, event);
}

/* 0x810F6106 */
void TelOptionMenu::OnPopupSelectedStatic(int index, const ShellPopupListItem *item, void *userData)
{
	(void)item;
	TelOptionMenu *self = static_cast<TelOptionMenu *>(userData);

	if (self != NULL && self->m_callback != NULL)
		self->m_callback->OnOptionSelected(index);
}

} /* namespace settings */
} /* namespace telephony */
