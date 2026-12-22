/*
 * system_update_debug_detected_view.h: page_debug_detecting WizardPage subclass
 * (vtable 0x8128583C, size 0x78).
 */
#ifndef SYSTEM_UPDATE_DEBUG_DETECTED_VIEW_H
#define SYSTEM_UPDATE_DEBUG_DETECTED_VIEW_H

#include <plugin.h>
#include <widget/core/handler.h>
#include <widget/core/event.h>
#include <vsh/app/common/src/page_wizard/page_wizard.h>

class SystemUpdateDebugDetectedView : public WizardPage {
public:
	SystemUpdateDebugDetectedView(paf::Plugin *plugin, const paf::IDParam &pageId,
				      const paf::Plugin::PageOpenParam &openParam);
	virtual ~SystemUpdateDebugDetectedView();

	virtual int Close();
	virtual void OnInit(int32_t eventCode, paf::ui::Handler *handler, paf::ui::Event *event);

	void NotifySelectResult(int err, int detail);
	static void OnItemDecide(int eventId, paf::ui::Handler *handler,
				 paf::ui::Event *event, void *userData);

private:
	static SystemUpdateDebugDetectedView *s_instance;
};

#endif
