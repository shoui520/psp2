#ifndef TEL_FOOTER_BAR_H
#define TEL_FOOTER_BAR_H

#include <std/string>
#include <std/vector>
#include <plugin.h>
#include <widget/core/widget.h>
#include <widget/w_button.h>

namespace telephony {
namespace settings {

struct TelFooterButtonItem {
	paf::wstring label;
	bool disabled;

	TelFooterButtonItem() : disabled(false) {}
	TelFooterButtonItem(const paf::wstring &lbl, bool dis = false)
		: label(lbl), disabled(dis) {}
};

class TelFooterBarCallback {
public:
	virtual ~TelFooterBarCallback() {}
	virtual void OnFooterButtonPressed(int index) = 0;
};

class TelFooterBar {
public:
	TelFooterBar(paf::ui::Widget *parentWidget,
		     const paf::vector<TelFooterButtonItem> &buttons,
		     int style,
		     TelFooterBarCallback *callback);
	~TelFooterBar();

	bool Open();
	bool Close();
	void UpdateButtons(const paf::vector<TelFooterButtonItem> &buttons);
	bool IsOpen() const { return m_isOpen; }

private:
	paf::ui::Widget *OpenThreeButtonFooter();
	paf::ui::Widget *CloseThreeButtonFooter();
	paf::ui::Widget *UpdateThreeButtonFooter();

	static void OnButtonPressedStatic(int type, paf::ui::Handler *handler,
					  paf::ui::Event *event, void *userData);
	static void OnButtonLayoutStatic(int type, paf::ui::Handler *handler,
					 paf::ui::Event *event, void *userData);
	void OnButtonLayout(int type, paf::ui::Handler *handler, paf::ui::Event *event);

	paf::ui::Widget *m_parentWidget;
	TelFooterBarCallback *m_callback;
	paf::vector<TelFooterButtonItem> m_buttons;
	int m_style;
	paf::Plugin *m_plugin;
	bool m_isOpen;
};

} /* namespace settings */
} /* namespace telephony */

#endif /* TEL_FOOTER_BAR_H */
