/*
 * system_update_plugin_controller.h: SystemUpdateController singleton
 * (vtable 0x812855B8, size 0x140).
 */
#ifndef SYSTEM_UPDATE_PLUGIN_CONTROLLER_H
#define SYSTEM_UPDATE_PLUGIN_CONTROLLER_H

#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <plugin.h>
#include <std/string>
#include <std/vector>
#include <job/job.h>
#include <thread/thread.h>
#include <file/file.h>
#include <common/shared_ptr.h>
#include <widget/core/widget.h>
#include <vsh/app/shell/src/idu_update_plugin/idu_update_jobs.h>
#include <system_update/system_update_download_updatelist.h>
#include "system_update_plugin_corectrl.h"

class SystemUpdateWizardScenario;
class SystemUpdateIpmiClient;

class SystemUpdateController : public SystemUpdateDownloadObserver {
public:
	SystemUpdateController();
	virtual ~SystemUpdateController();

	static bool Create();
	static void Destroy();
	static SystemUpdateController *Instance() { return s_instance; }

	static const char *GetPupPath();
	static const char *GetPupInfoPath();
	static void EnqueueClearBgdlJob();

	/* SystemUpdateDownloadObserver overrides (vtable 0x812855B8, 9 slots) */
	virtual void OnDownloadStarted(SceInt64 totalSize);
	virtual void OnChunkWritten(SceInt64 writtenBytes);
	virtual void OnTransferSpeed(float bytesPerSec);
	virtual void OnProgress(int percent, SceInt64 remainingSec);
	virtual SceInt64 GetSavedOffset(void);
	virtual SystemUpdateResult OnSegmentReady(SceUInt64 segmentId);
	virtual bool ShouldRemoveOnCancel(void);

	SystemUpdateResult Init(paf::Plugin *plugin, SystemUpdateWizardScenario *scenario);
	void Term();
	void CancelAll();
	void RequestCancel();
	void FinishCancelAndClose();
	SystemUpdateResult CancelJobs();
	void SetNeedClearBgdl();

	paf::job::JobQueue *GetLocalQueue() { return m_localQueue; }
	const char *GetDetectedVersion() { return m_detectedVersion.c_str(); }
	void SetDetectedVersion(const paf::string &ver);
	int GetRegionCode() { return m_regionCode; }
	void SetUpdateSource(int source) { m_updateSource = source; }
	int GetUpdateSource() { return m_updateSource; }
	bool IsComMode();
	int GetLaunchMode();
	void SetIsMcMode(int isMc) { m_isMcMode = isMc; }

	paf::vector<paf::string> BuildDebugSearchDirs();
	SystemUpdateResult ResolveDebugSelection();
	SystemUpdateResult OnDebugItemSelected(paf::ui::Widget *button);
	void DisableUpdateSettingsButtons();

	SystemUpdateResult LockShellUtil(int lockMode);
	SystemUpdateResult CheckBattery(bool checkAdapter, bool *outOk);
	SystemUpdateResult CheckBatteryAndConfirmCloseApps();
	SystemUpdateResult StartUpdateReboot();
	SystemUpdateResult CheckBatteryAndReboot();
	void HandleStorageError(int err, int detail);

	SystemUpdateResult CreateJobs(int modeFlags);
	paf::job::JobItem *GetCheckJob() { return m_checkJob; }
	paf::job::JobItem *GetDownloadJob() { return m_downloadJob; }
	paf::job::JobItem *GetExtractJob() { return m_extractJob2; }
	void ClearJobPtr(int jobKind);

	SystemUpdateResult OpenLocalPupFile(const char *path);
	SystemUpdateResult PreparePage(const paf::IDParam &pageId);
	SystemUpdateResult SetJobState(int jobKind, int state);
	void SetDownloadRunning(bool running) { m_downloadRunning = running; }
	SystemUpdateResult OnJobCompleted(int jobKind, int err, int detail);
	void SignalDownloadFinished();
	int GetDownloadProgress(int *outPercent, int *outRemainingSec);
	int OnDownloadPhaseCheck();
	static int HandleShellUtilEvent(void *arg);
	static int OnShellUtilEvent(int result, int eventId, int eventArg, void *userData);
	static void CloseIpmiAndAllPages();
	static int OnMobileNetworkWarning(int reserved, void *arg);

	bool m_lockedForUpdate;				/* +0x08 */
	bool m_hasSpeed;				/* +0x09 */
	int m_debugSelectedIndex;			/* +0x0C */
	void FocusToolbarButton(SceUInt32 idHash);

	bool m_extractDoneBeforeUpdatingPage;		/* +0x10 */
	SystemUpdateTextBuffers m_textBufs;		/* +0x14 (24B: eula +0x14, newFeature +0x20) */
	paf::vector<paf::string> m_debugPaths;		/* +0x2C (12B) */
	int m_debugCount;				/* +0x38 */
	SystemUpdateWizardScenario *m_scenario;		/* +0x3C */
	int m_shellEventResult;				/* +0x40 */
	int m_shellEventId;				/* +0x44 */
	bool m_shellLockAll;				/* +0x48 */
	bool m_shellLockUsb;				/* +0x49 */
	int m_shellLockMode;				/* +0x4C */
	paf::Plugin *m_plugin;				/* +0x50 */
	bool m_cancelling;				/* +0x54 */
	bool m_initialized;				/* +0x55 */
	bool m_closing;					/* +0x56 */
	bool m_needClearBgdl;				/* +0x57 */
	paf::string m_versionStr;			/* +0x58 (12B) */
	paf::string m_urlStr;				/* +0x64 (12B) */
	SystemUpdateList m_updateList;			/* +0x70 (40B) */
	int m_updateSource;				/* +0x8C? -> check exact offset */
	int m_isMcMode;					/* +0x90 */
	paf::string m_pupUrl;				/* +0x94 (12B) */
	paf::string m_pupCachePath;			/* +0xA0 (12B) */
	paf::string m_detectedVersion;			/* +0xAC (12B) */
	paf::string m_localPupPath;			/* +0xB8 (12B) */
	int m_regionCode;				/* +0xC4 */
	paf::job::JobItem *m_checkJob;			/* +0xC8 */
	paf::job::JobItem *m_downloadJob;		/* +0xCC */
	paf::job::JobItem *m_extractJob1;		/* +0xD0 */
	paf::job::JobItem *m_extractJob2;		/* +0xD4 */
	int m_checkJobState;				/* +0xD8 */
	int m_downloadJobState;				/* +0xDC */
	int m_extractJob1State;				/* +0xE0 */
	int m_extractJob2State;				/* +0xE4 */
	int m_debugJobState;				/* +0xE8 */
	paf::job::JobQueue *m_parseQueue;		/* +0xEC */
	paf::job::JobQueue *m_localQueue;		/* +0xF0 */
	SystemUpdateDownloadOption m_dlOption;		/* +0xF4 (12B) */
	SceInt64 m_totalSize;				/* +0x100 */
	SceInt64 m_writtenBytes;			/* +0x108 */
	float m_transferSpeed;				/* +0x110 */
	int m_downloadPercent;				/* +0x114 */
	int m_downloadRemainSec;			/* +0x118 */
	bool m_downloadPercentUnset;			/* +0x11C */
	bool m_hasUpdateList;				/* +0x11D */
	bool m_speedRecorded;				/* +0x11E */
	paf::thread::Mutex *m_lockMutex;		/* +0x120 */
	paf::thread::Cond *m_lockCond;			/* +0x124 */
	paf::common::SharedPtr<paf::File> m_localFile;	/* +0x128 (8B) */
	paf::thread::Mutex *m_dlMutex;			/* +0x130 */
	paf::thread::Cond *m_dlCond;			/* +0x134 */
	bool m_downloadRunning;				/* +0x138 */
	bool m_shellHandlerRegistered;			/* +0x139 */
	SystemUpdateIpmiClient *m_ipmiClient;		/* +0x13C */

private:
	static SystemUpdateController *s_instance;
};

#endif
