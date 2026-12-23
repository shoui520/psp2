#include "tel_option_menu.h"

#include <std/map>
#include <widget/w_corner_button.h>
#include "tel_handler_base.h"
#include "tel_common.h"
#include <popup_list.h>

namespace telephony {
namespace settings {

static paf::map<paf::ui::Scene *, TelOptionMenu *> s_optionMenuMap;
static paf::map<paf::ui::Scene *, TelFooterBar *> s_footerBarMap;

static const SceUInt32 kHashOptionButton = 0x95110B01u;
static const SceUInt32 kHashTemplateOptionButton = 0x2EF44D83u;

/* 0x810F5420 */
void TelOptionMenuManager::ClearFooterBars()
{
	for (paf::map<paf::ui::Scene *, TelFooterBar *>::iterator it = s_footerBarMap.begin();
	     it != s_footerBarMap.end(); ++it) {
		delete it->second;
	}
	s_footerBarMap.clear();
}

/* 0x810F5492 */
void TelOptionMenuManager::ClearOptionMenus()
{
	for (paf::map<paf::ui::Scene *, TelOptionMenu *>::iterator it = s_optionMenuMap.begin();
	     it != s_optionMenuMap.end(); ++it) {
		delete it->second;
	}
	s_optionMenuMap.clear();
}

/* 0x810F5504 */
void TelOptionMenuManager::ClearAll()
{
	ClearOptionMenus();
	ClearFooterBars();
}

/* 0x810F5510 */
void TelOptionMenuManager::ShowOptionMenu(paf::ui::Scene *page,
					  const paf::vector<TelFooterButtonItem> &items,
					  TelOptionMenuCallback *callback)
{
	if (s_optionMenuMap.find(page) != s_optionMenuMap.end())
		return;

	TelOptionMenu *menu = new (telGetAllocator()) TelOptionMenu(page, items, callback);

	if (menu != NULL) {
		paf::pair<paf::map<paf::ui::Scene *, TelOptionMenu *>::iterator, bool> res =
			s_optionMenuMap.insert(paf::pair<paf::ui::Scene *, TelOptionMenu *>(page, menu));
		if (res.second)
			menu->Show();
	}
}

/* 0x810F55BE */
void TelOptionMenuManager::HideOptionMenu(paf::ui::Scene *page)
{
	paf::map<paf::ui::Scene *, TelOptionMenu *>::iterator it = s_optionMenuMap.find(page);

	if (it != s_optionMenuMap.end()) {
		it->second->Hide();
		delete it->second;
		s_optionMenuMap.erase(it);
	}
}

/* 0x810F5640 */
void TelOptionMenuManager::ShowFooterBar(paf::ui::Scene *page,
					 const paf::vector<TelFooterButtonItem> &buttons,
					 TelFooterBarCallback *callback,
					 int style)
{
	if (s_footerBarMap.find(page) != s_footerBarMap.end())
		return;

	TelFooterBar *bar = new (telGetAllocator()) TelFooterBar(page, buttons, style, callback);

	if (bar != NULL) {
		paf::pair<paf::map<paf::ui::Scene *, TelFooterBar *>::iterator, bool> res =
			s_footerBarMap.insert(paf::pair<paf::ui::Scene *, TelFooterBar *>(page, bar));
		if (res.second)
			bar->Open();
	}
}

/* 0x810F56FA */
void TelOptionMenuManager::HideFooterBar(paf::ui::Scene *page)
{
	paf::map<paf::ui::Scene *, TelFooterBar *>::iterator it = s_footerBarMap.find(page);

	if (it != s_footerBarMap.end()) {
		it->second->Close();
		delete it->second;
		s_footerBarMap.erase(it);
	}
}

/* 0x810F577A */
void TelOptionMenuManager::UpdateFooterBar(paf::ui::Scene *page,
					   const paf::vector<TelFooterButtonItem> &buttons)
{
	paf::map<paf::ui::Scene *, TelFooterBar *>::iterator it = s_footerBarMap.find(page);

	if (it != s_footerBarMap.end())
		it->second->UpdateButtons(buttons);
}

/* 0x810F57C4 */
bool TelOptionMenuManager::IsFooterBarOpen(paf::ui::Scene *page)
{
	paf::map<paf::ui::Scene *, TelFooterBar *>::iterator it = s_footerBarMap.find(page);

	if (it != s_footerBarMap.end())
		return it->second->IsOpen();
	return false;
}

/* 0x810F5878 */

} /* namespace settings */
} /* namespace telephony */
