/*
 * system_update_debug_detecting_view.h: page_debug_checking_pup WizardPage subclass
 * (vtable 0x812858B4, size 0x88).
 */
#ifndef SYSTEM_UPDATE_DEBUG_DETECTING_VIEW_H
#define SYSTEM_UPDATE_DEBUG_DETECTING_VIEW_H

#include <plugin.h>
#include <common/shared_ptr.h>
#include <common/job_slots.h>
#include <job/job.h>
#include <widget/w_busyindicator.h>
#include <vsh/app/common/src/page_wizard/page_wizard.h>

class SystemUpdateDebugDetectingView : public WizardPage {
public:
	SystemUpdateDebugDetectingView(paf::Plugin *plugin, const paf::IDParam &pageId,
				       const paf::Plugin::PageOpenParam &openParam);
	virtual ~SystemUpdateDebugDetectingView();

	virtual int Close();
	virtual void OnInit(int32_t eventCode, paf::ui::Handler *handler, paf::ui::Event *event);

	void SetDeferredJob(paf::common::JobSlots *slots, SceUInt32 slotIndex,
			    paf::job::JobItem *job, paf::job::JobQueue *queue);

	paf::common::SharedPtr<paf::job::JobItem> m_job;	/* +0x78 */
	paf::ui::BusyIndicator *m_busy;				/* +0x80 */
	bool m_busyStarted;					/* +0x84 */
};

#endif
