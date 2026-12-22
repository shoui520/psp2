/*
 * PageToolbar (vsh/app/common/src/page_wizard/page_toolbar.h):
 * animated toolbar attached to PageWizard's foreground scene.
 */
#ifndef VSH_APP_COMMON_PAGE_TOOLBAR_H
#define VSH_APP_COMMON_PAGE_TOOLBAR_H

#include <stdint.h>
#include <plugin.h>
#include <versatileparam/idparam.h>
#include <widget/core/handler.h>
#include <widget/core/widget.h>
#include "page_wizard.h"

class PageToolbar : public PageObservable {
public:
	PageToolbar(paf::Plugin *plugin, const paf::IDParam &templateId,
		    const paf::IDParam &toolbarId);
	virtual ~PageToolbar();

	virtual void OnButtonPressed(int32_t eventCode, paf::ui::Handler *handler,
				     paf::ui::Event *event);

	int Create(paf::ui::Widget *parent);
	void AddButton(const paf::IDParam &buttonId);
	void SetButtonKey(const paf::IDParam &buttonId, uint32_t key);
	void SetButtonFocus(const paf::IDParam &buttonId, int32_t direction,
			    const paf::IDParam &targetId);
	void SetButtonFocusable(const paf::IDParam &buttonId, bool focusable);
	void Show();
	void Hide();
	void EnableButton(const paf::IDParam &buttonId);
	void DisableButton(const paf::IDParam &buttonId);
	void ShowButton(const paf::IDParam &buttonId);
	void HideButton(const paf::IDParam &buttonId);

	static void ButtonCallback(int32_t eventCode, paf::ui::Handler *handler,
				   paf::ui::Event *event, void *userContext);

private:
	paf::Plugin *m_plugin;
	paf::IDParam m_templateId;
	paf::IDParam m_toolbarId;
	paf::ui::Widget *m_parent;
	uint32_t m_flags;
};

#endif
