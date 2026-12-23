#ifndef TEL_OPTION_MENU_H
#define TEL_OPTION_MENU_H

#include <std/vector>
#include <widget/w_scene.h>
#include "tel_footer_bar.h"

struct ShellPopupListItem;

namespace telephony {
namespace settings {

class TelOptionMenuCallback {
public:
	virtual ~TelOptionMenuCallback() {}
	virtual void OnOptionSelected(int index) { (void)index; }
};

struct TelOptionMenuItem {
	paf::wstring label;
	bool disabled;

	TelOptionMenuItem() : disabled(false) {}
	TelOptionMenuItem(const paf::wstring &lbl, bool dis = false)
		: label(lbl), disabled(dis) {}
};

class TelOptionMenu {
public:
	TelOptionMenu(paf::ui::Scene *page,
		      const paf::vector<TelOptionMenuItem> &items,
		      TelOptionMenuCallback *callback);
	~TelOptionMenu();

	void Show();
	void Hide();

private:
	void OnButtonPressed(int type, paf::ui::Handler *handler, paf::ui::Event *event);
	static void OnButtonPressedStatic(int type, paf::ui::Handler *handler,
					  paf::ui::Event *event, void *userData);
	static void OnPopupSelectedStatic(int index, const ::ShellPopupListItem *item, void *userData);

	paf::ui::Scene *m_page;
	paf::vector<TelOptionMenuItem> m_items;
	TelOptionMenuCallback *m_callback;
	int m_popupId;
	bool m_isShown;
};

class TelOptionMenuManager {
public:
	static void ClearAll();
	static void ClearOptionMenus();
	static void ClearFooterBars();

	static void ShowOptionMenu(paf::ui::Scene *page,
				   const paf::vector<TelOptionMenuItem> &items,
				   TelOptionMenuCallback *callback);
	static void HideOptionMenu(paf::ui::Scene *page);

	static void ShowFooterBar(paf::ui::Scene *page,
				  const paf::vector<TelFooterButtonItem> &buttons,
				  TelFooterBarCallback *callback,
				  int style);
	static void HideFooterBar(paf::ui::Scene *page);
	static void UpdateFooterBar(paf::ui::Scene *page,
				    const paf::vector<TelFooterButtonItem> &buttons);
	static bool IsFooterBarOpen(paf::ui::Scene *page);
};

} /* namespace settings */
} /* namespace telephony */

#endif /* TEL_OPTION_MENU_H */
