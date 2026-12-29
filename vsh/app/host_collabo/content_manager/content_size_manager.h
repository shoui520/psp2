/*
 * content_size_manager.h: Coordinates the 13 background memory-card size checker
 * jobs for SceContentManager (vs0:app/NPXS10026/eboot.bin, 3.650.011-TOOL
 * 0x8100bf0c..0x8100cf34).
 */
#ifndef CONTENT_MANAGER_CONTENT_SIZE_MANAGER_H
#define CONTENT_MANAGER_CONTENT_SIZE_MANAGER_H

#include <scetypes.h>
#include <common/job_slots.h>
#include <job/job.h>

typedef void (*CmSizeManagerCallback)(int category, SceUInt64 size);

enum CmSizeCategory {
	CM_SIZE_CAT_PSP2_APP = 1,
	CM_SIZE_CAT_PSP_GAME = 2,
	CM_SIZE_CAT_PS1_GAME = 3,
	CM_SIZE_CAT_PSM = 4,
	CM_SIZE_CAT_PSP_SAVEDATA = 6,
	CM_SIZE_CAT_PS1_SAVEDATA = 7,
	CM_SIZE_CAT_VIDEO = 8,
	CM_SIZE_CAT_MUSIC = 9,
	CM_SIZE_CAT_PHOTO = 10,
	CM_SIZE_CAT_EMAIL = 11,
	CM_SIZE_CAT_THEME = 12,
	CM_SIZE_CAT_DOWNLOAD = 15,
	CM_SIZE_CAT_MC_FREE = 18
};

class ContentSizeManager {
public:
	explicit ContentSizeManager(CmSizeManagerCallback callback);
	~ContentSizeManager();

	void Start();
	void Cancel();
	void Shutdown();
	SceUInt64 GetOtherSize() const;

	SceUInt64 m_psp2AppSize;
	SceUInt64 m_pspGameSize;
	SceUInt64 m_ps1GameSize;
	SceUInt64 m_psmSize;
	SceUInt64 m_pspSavedataSize;
	SceUInt64 m_ps1SavedataSize;
	SceUInt64 m_videoSize;
	SceUInt64 m_musicSize;
	SceUInt64 m_photoSize;
	SceUInt64 m_emailSize;
	SceUInt64 m_themeSize;
	SceUInt64 m_otherTotalSize;
	SceUInt64 m_systemOtherSize;
	SceUInt64 m_downloadDirSize;
	SceUInt64 m_umassSize;
	SceUInt64 m_bookSize;
	SceUInt64 m_mcFreeSize;
	SceUInt64 m_mcMaxSize;
	bool m_canceled;
	bool m_hasCachedFreeSpace;
	SceUInt16 m_doneMask;
	CmSizeManagerCallback m_callback;
	paf::common::JobSlots m_slots;
	paf::job::JobQueue *m_queue;
};

#endif /* CONTENT_MANAGER_CONTENT_SIZE_MANAGER_H */
