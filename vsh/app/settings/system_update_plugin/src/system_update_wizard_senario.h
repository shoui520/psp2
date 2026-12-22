/*
 * system_update_wizard_senario.h: SystemUpdateWizardScenario state machine
 * (vtable 0x812857B0, inherits PageObserver).
 */
#ifndef SYSTEM_UPDATE_WIZARD_SENARIO_H
#define SYSTEM_UPDATE_WIZARD_SENARIO_H

#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <plugin.h>
#include <common/job_slots.h>
#include <vsh/app/common/src/page_wizard/page_wizard.h>
#include <vsh/app/common/src/page_wizard/page_toolbar.h>
#include <system_update/system_update_job.h>

class SystemUpdateDetectingPupView;
class SystemUpdateDetectedView;
class SystemUpdateCheckSegmentView;
class SystemUpdateEulaView;
class SystemUpdateNewFeatrueView;
class SystemUpdateStartUpdateView;
class SystemUpdateUpdatingView;
class SystemUpdateDebugDetectingView;
class SystemUpdateDebugDetectedView;

class SystemUpdateWizardScenario : public PageObserver {
public:
	SystemUpdateWizardScenario();
	virtual ~SystemUpdateWizardScenario();

	/* PageObserver override (slot 2) */
	virtual void OnPageNotify(PageObservable *sender, int32_t eventCode,
				  const paf::IDParam &pageId);

	int Init(paf::Plugin *plugin);
	int Term();
	int Start();
	int Stop();

	void ParseLaunchArg(paf::Plugin *plugin);
	void BeginUpdateFlow();
	SystemUpdateResult CheckAlreadyDownloaded(bool *outShown);
	void StartDownloadedUpdate(int source);
	void OnShellLocked(int err, int detail);
	void OnCheckPupSizeReady();
	void FocusToolbarButton(SceUInt32 idHash);
	void DisableToolbarAll();
	void EnableToolbarForPage(PageObservable *sender);
	void EnqueueJobSlot(paf::common::JobSlots *slots, SceUInt32 slotIndex, paf::job::JobItem *job);

	void SetShuttingDown() { m_shuttingDown = true; }
	bool IsShuttingDown() const { return m_shuttingDown; }
	int GetLaunchMode() const { return m_launchMode; }
	int GetLocalMediaMode() const { return m_localMediaMode; }
	bool IsComMode() const { return m_comMode != 0; }
	WizardPage *GetCurrentPage() const;

	SystemUpdateResult HandleToolbarCancel(WizardPage *page);
	SystemUpdateResult HandleToolbarEnter(WizardPage *page);
	SystemUpdateResult HandleToolbarBack(WizardPage *page);
	SystemUpdateResult HandleToolbarNext(WizardPage *page);
	SystemUpdateResult HandleToolbarEvent(WizardPage *page, int eventId, const paf::IDParam *btnId);
	void OnJobRemoved(SceUInt32 slotIndex, paf::common::SharedPtr<paf::job::JobItem> job);
	static void OnJobRemovedStatic(SceUInt32 slotIndex, paf::common::SharedPtr<paf::job::JobItem> job, void *userData);
	static void OnSysupchkCallback(int flags, void *userData);

	PageWizard *m_wizard;					/* +0x04 */
	bool m_checkJobEnqueued;				/* +0x08 */
	bool m_downloadJobEnqueued;				/* +0x09 */
	paf::Plugin *m_plugin;					/* +0x0C */
	PageToolbar *m_toolbar;					/* +0x10 */
	bool m_inited;						/* +0x14 */
	paf::common::JobSlots m_jobSlots;			/* +0x18 (24B) */
	bool m_ready;						/* +0x30 */
	SystemUpdateDetectingPupView *m_pageDetectingPup;	/* +0x34 */
	SystemUpdateDetectedView *m_pageDetected;		/* +0x38 */
	SystemUpdateCheckSegmentView *m_pageCheckSegment;	/* +0x3C */
	SystemUpdateEulaView *m_pageEula;			/* +0x40 */
	SystemUpdateNewFeatrueView *m_pageNewFeature;		/* +0x44 */
	SystemUpdateStartUpdateView *m_pageStartUpdate;		/* +0x48 */
	SystemUpdateUpdatingView *m_pageUpdating;		/* +0x4C */
	SystemUpdateDebugDetectingView *m_pageDebugDetecting;	/* +0x50 */
	SystemUpdateDebugDetectedView *m_pageDebugDetected;	/* +0x54 */
	bool m_toolbarEnabled;					/* +0x58 */
	paf::IDParam m_nextPageId;				/* +0x5C (16B) */
	bool m_shuttingDown;					/* +0x6C */
	bool m_downloadDoneOnCheckSegment;			/* +0x6D */
	int m_launchMode;					/* +0x70 */
	int m_localMediaMode;					/* +0x74 */
	int m_comMode;						/* +0x78 */
	bool m_comStartPageEntered;				/* +0x7C */
};

#endif
