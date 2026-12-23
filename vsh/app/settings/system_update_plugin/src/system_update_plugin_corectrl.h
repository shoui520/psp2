/*
 * system_update_plugin_corectrl.h: updater_core & segment analysis / extract
 * observer singleton for system_update_plugin (vtable 0x812856C8, size 0x38).
 */
#ifndef SYSTEM_UPDATE_PLUGIN_CORECTRL_H
#define SYSTEM_UPDATE_PLUGIN_CORECTRL_H

#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <std/string>
#include <job/job.h>
#include <common/job_slots.h>
#include <vsh/app/shell/src/idu_update_plugin/idu_update_jobs.h>

struct SystemUpdateTextBuffers {
	paf::wstring eula;
	paf::wstring newFeature;
};

class SystemUpdateCoreCtrl : public SystemUpdateExtractObserver {
public:
	SystemUpdateCoreCtrl();
	virtual ~SystemUpdateCoreCtrl();

	static bool Create();
	static void Destroy();
	static SystemUpdateCoreCtrl *Instance() { return s_instance; }

	bool Init();
	void Term();

	/* WordProcessorListener / SystemUpdateExtractObserver overrides */
	virtual void onWordParsed(int kind, paf::wstring text);
	virtual SystemUpdateResult OnExtractStart(void);
	virtual SystemUpdateResult OnExtractData(const void *data, SceUInt64 size, int *outStatus);
	virtual SystemUpdateResult OnExtractError(void);
	virtual void OnExtractProgress(int percent, int remainingSec);

	/* Segment analyzer helpers (called via vtable or directly) */
	SystemUpdateResult BeginSegmentAnalysis();
	SystemUpdateResult FeedSegmentAnalysis(const void *data, SceUInt64 size, int *outStatus);
	SystemUpdateResult EndSegmentAnalysis();

	SystemUpdateResult SelectNewerPup(const char *pupPathA, const char *pupPathB,
					  paf::string *outPath);
	int StartExtractJob(int mode, int flags, int option, const char *pupPath,
			    paf::job::JobQueue *queue, SystemUpdateTextBuffers *textBufs,
			    paf::common::JobSlots *slots, SceUInt32 slotIndex,
			    paf::job::JobItem *job);
	SystemUpdateResult GetSegmentSize(const char *pupPath, SceUInt64 *outSize);
	int GetExtractProgress(int *outPercent, int *outRemainingSec);
	const char *GetPupPath();
	const char *GetPupInfoPath();

	int m_updaterState;				/* +0x04 */
	int m_extractPercent;				/* +0x08 */
	int m_extractRemainSec;				/* +0x0C */
	bool m_terminated;				/* +0x10 */
	bool m_analysisActive;				/* +0x11 */
	int m_state;					/* +0x14 */
	paf::string m_workDirStr;			/* +0x18 (12B) */
	SystemUpdateTextBuffers *m_textBufs;		/* +0x24 */
	void *m_segmentHandle;				/* +0x28 */
	paf::string m_updateListPath;			/* +0x2C (12B) */

private:
	static SystemUpdateCoreCtrl *s_instance;
};

#endif
