/*
 * system_update_updating_view.h: page_updating WizardPage subclass & reboot/shutdown
 * helpers (vtable 0x81285B84, size 0x84).
 */
#ifndef SYSTEM_UPDATE_UPDATING_VIEW_H
#define SYSTEM_UPDATE_UPDATING_VIEW_H

#include <plugin.h>
#include <widget/w_progress_bar.h>
#include <widget/core/handler.h>
#include <widget/core/event.h>
#include <vsh/app/common/src/page_wizard/page_wizard.h>
#include <system_update/system_update_job.h>

class SystemUpdateUpdatingView : public WizardPage {
public:
	SystemUpdateUpdatingView(paf::Plugin *plugin, const paf::IDParam &pageId,
				 const paf::Plugin::PageOpenParam &openParam);
	virtual ~SystemUpdateUpdatingView();

	virtual int Close();
	virtual void OnInit(int32_t eventCode, paf::ui::Handler *handler, paf::ui::Event *event);
	virtual void OnCancel(int32_t eventCode, paf::ui::Handler *handler, paf::ui::Event *event);

	void StopProgressTimer();
	void UpdateProgressUi(int percent, int remainingSec);

	static void OnTextResize(int eventId, paf::ui::Handler *handler,
				 paf::ui::Event *event, void *userData);

	paf::ui::ProgressBar *m_progressBar;	/* +0x78 */
	bool m_closed;				/* +0x7C */
	bool m_timerActive;			/* +0x7D */
	int m_tickCounter;			/* +0x80 */
};

SystemUpdateResult systemUpdateRebootWithMode(int updateMode);
void systemUpdateSetShuttingDown(bool shuttingDown);
bool systemUpdateIsShuttingDown(void);

#endif
