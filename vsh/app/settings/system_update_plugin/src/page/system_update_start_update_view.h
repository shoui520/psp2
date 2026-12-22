/*
 * system_update_start_update_view.h: page_start_update WizardPage subclass
 * (vtable 0x81285B0C, size 0x84).
 */
#ifndef SYSTEM_UPDATE_START_UPDATE_VIEW_H
#define SYSTEM_UPDATE_START_UPDATE_VIEW_H

#include <plugin.h>
#include <common/shared_ptr.h>
#include <common/job_slots.h>
#include <job/job.h>
#include <widget/core/handler.h>
#include <widget/core/event.h>
#include <vsh/app/common/src/page_wizard/page_wizard.h>

class SystemUpdateStartUpdateView : public WizardPage {
public:
	SystemUpdateStartUpdateView(paf::Plugin *plugin, const paf::IDParam &pageId,
				    const paf::Plugin::PageOpenParam &openParam);
	virtual ~SystemUpdateStartUpdateView();

	virtual int Close();
	virtual void OnInit(int32_t eventCode, paf::ui::Handler *handler, paf::ui::Event *event);

	void SetDeferredJob(paf::common::JobSlots *slots, SceUInt32 slotIndex,
			    paf::job::JobItem *job, paf::job::JobQueue *queue);

	static void OnTextResize(int eventId, paf::ui::Handler *handler,
				 paf::ui::Event *event, void *userData);

	bool m_closed;						/* +0x78 */
	paf::common::SharedPtr<paf::job::JobItem> m_job;	/* +0x7C */
};

#endif
