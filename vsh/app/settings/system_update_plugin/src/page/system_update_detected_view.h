/*
 * system_update_detected_view.h: page_detected WizardPage subclass
 * (vtable 0x8128592C, size 0x78).
 */
#ifndef SYSTEM_UPDATE_DETECTED_VIEW_H
#define SYSTEM_UPDATE_DETECTED_VIEW_H

#include <plugin.h>
#include <vsh/app/common/src/page_wizard/page_wizard.h>

class SystemUpdateDetectedView : public WizardPage {
public:
	SystemUpdateDetectedView(paf::Plugin *plugin, const paf::IDParam &pageId,
				 const paf::Plugin::PageOpenParam &openParam);
	virtual ~SystemUpdateDetectedView();

	virtual int Close() { return PageBase::Close(); }
	virtual void OnInit(int32_t eventCode, paf::ui::Handler *handler, paf::ui::Event *event);
};

#endif
