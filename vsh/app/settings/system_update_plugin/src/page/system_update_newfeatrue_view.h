/*
 * system_update_newfeatrue_view.h: page_functionlist WizardPage subclass
 * (vtable 0x81285A94, size 0x7C).
 */
#ifndef SYSTEM_UPDATE_NEWFEATRUE_VIEW_H
#define SYSTEM_UPDATE_NEWFEATRUE_VIEW_H

#include <plugin.h>
#include <widget/core/handler.h>
#include <widget/core/event.h>
#include <vsh/app/common/src/page_wizard/page_wizard.h>

class SystemUpdateNewFeatrueView : public WizardPage {
public:
	SystemUpdateNewFeatrueView(paf::Plugin *plugin, const paf::IDParam &pageId,
				   const paf::Plugin::PageOpenParam &openParam);
	virtual ~SystemUpdateNewFeatrueView();

	virtual int Close();
	virtual void OnInit(int32_t eventCode, paf::ui::Handler *handler, paf::ui::Event *event);

	static void OnTextReady(int eventId, paf::ui::Handler *handler,
				paf::ui::Event *event, void *userData);

	paf::Plugin *m_ownerPlugin;	/* +0x78 */
};

#endif
