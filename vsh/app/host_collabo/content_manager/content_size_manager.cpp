/*
 * content_size_manager.cpp: Coordinates the 13 background memory-card size checker
 * jobs for SceContentManager (vs0:app/NPXS10026/eboot.bin, 3.650.011-TOOL
 * 0x8100bf0c..0x8100cf34).
 */
#include "content_size_manager.h"
#include "content_size_checker.h"

#include <std/stdlib.h>

#define CM_SIZE_MASK_PSP_PS1_PSM	0x000Fu
#define CM_SIZE_MASK_SAVEDATA		0x0030u
#define CM_SIZE_MASK_OTHER_READY	0x3FC0u
#define CM_SIZE_EMAIL_OVERHEAD		0x18000u
#define CM_SIZE_SLOT_COUNT		13

static void onMcFreeSpaceDone(SceUInt64 maxSize, SceUInt64 freeSize, int result, void *userData)
{
	ContentSizeManager *mgr = static_cast<ContentSizeManager *>(userData);
	if (mgr->m_canceled == true)
		return;

	if (result != 0) {
		if (result == CM_SIZE_ERROR_CANCELED)
			return;
		sce_paf_memset(mgr, 0, 0x90);
		mgr->m_hasCachedFreeSpace = false;
		mgr->m_mcFreeSize = 0;
		mgr->m_mcMaxSize = 0;
		mgr->m_callback(CM_SIZE_CAT_MC_FREE, mgr->m_mcFreeSize);
		return;
	}

	if (mgr->m_hasCachedFreeSpace && mgr->m_mcFreeSize == freeSize) {
		mgr->m_canceled = true;
		mgr->m_slots.CancelAll();
		mgr->m_callback(CM_SIZE_CAT_MC_FREE, mgr->m_mcFreeSize);
		mgr->m_doneMask |= CM_SIZE_MASK_OTHER_READY;
		mgr->m_callback(CM_SIZE_CAT_VIDEO, mgr->m_videoSize);
		mgr->m_callback(CM_SIZE_CAT_MUSIC, mgr->m_musicSize);
		mgr->m_callback(CM_SIZE_CAT_PHOTO, mgr->m_photoSize);
		mgr->m_callback(CM_SIZE_CAT_EMAIL, mgr->m_emailSize);
		mgr->m_callback(CM_SIZE_CAT_THEME, mgr->m_themeSize);
		mgr->m_callback(CM_SIZE_CAT_DOWNLOAD, mgr->m_downloadDirSize);
		mgr->m_doneMask |= CM_SIZE_MASK_SAVEDATA;
		mgr->m_callback(CM_SIZE_CAT_PSP_SAVEDATA, mgr->m_pspSavedataSize);
		mgr->m_callback(CM_SIZE_CAT_PS1_SAVEDATA, mgr->m_ps1SavedataSize);
		mgr->m_doneMask |= CM_SIZE_MASK_PSP_PS1_PSM;
		mgr->m_callback(CM_SIZE_CAT_PSP2_APP, mgr->m_psp2AppSize);
		mgr->m_callback(CM_SIZE_CAT_PSP_GAME, mgr->m_pspGameSize);
		mgr->m_callback(CM_SIZE_CAT_PS1_GAME, mgr->m_ps1GameSize);
		mgr->m_callback(CM_SIZE_CAT_PSM, mgr->m_psmSize);
		return;
	}

	sce_paf_memset(mgr, 0, 0x90);
	mgr->m_mcFreeSize = freeSize;
	mgr->m_mcMaxSize = maxSize;
	mgr->m_hasCachedFreeSpace = false;
	mgr->m_callback(CM_SIZE_CAT_MC_FREE, mgr->m_mcFreeSize);
}

static void onPsp2SizeDone(SceUInt64 appSize, SceUInt64 umassSize, SceUInt64 bookSize,
			   int result, void *userData)
{
	ContentSizeManager *mgr = static_cast<ContentSizeManager *>(userData);
	if (mgr->m_canceled == true)
		return;

	if (result == 0) {
		mgr->m_psp2AppSize = appSize;
		mgr->m_umassSize = umassSize;
		mgr->m_bookSize = bookSize;
	} else if (result == CM_SIZE_ERROR_CANCELED) {
		return;
	}
	mgr->m_doneMask |= 0x0001u;
	mgr->m_callback(CM_SIZE_CAT_PSP2_APP, mgr->m_psp2AppSize);
}

static void notifySingleCategory(ContentSizeManager *mgr, SceUInt64 *slot, SceUInt16 bit,
				 int category, SceUInt64 size, int result)
{
	if (mgr->m_canceled == true)
		return;

	if (result == 0)
		*slot = size;
	else if (result == CM_SIZE_ERROR_CANCELED)
		return;

	mgr->m_doneMask |= bit;
	mgr->m_callback(category, *slot);
}

static void onPspSizeDone(SceUInt64 size, int result, void *userData)
{
	ContentSizeManager *mgr = static_cast<ContentSizeManager *>(userData);
	notifySingleCategory(mgr, &mgr->m_pspGameSize, 0x0002u, CM_SIZE_CAT_PSP_GAME, size, result);
}

static void onPs1SizeDone(SceUInt64 size, int result, void *userData)
{
	ContentSizeManager *mgr = static_cast<ContentSizeManager *>(userData);
	notifySingleCategory(mgr, &mgr->m_ps1GameSize, 0x0004u, CM_SIZE_CAT_PS1_GAME, size, result);
}

static void onPsmSizeDone(SceUInt64 size, int result, void *userData)
{
	ContentSizeManager *mgr = static_cast<ContentSizeManager *>(userData);
	notifySingleCategory(mgr, &mgr->m_psmSize, 0x0008u, CM_SIZE_CAT_PSM, size, result);
}

static void onThemeSizeDone(SceUInt64 size, int result, void *userData)
{
	ContentSizeManager *mgr = static_cast<ContentSizeManager *>(userData);
	notifySingleCategory(mgr, &mgr->m_themeSize, 0x2000u, CM_SIZE_CAT_THEME, size, result);
}

static void onPspSavedataSizeDone(SceUInt64 size, int result, void *userData)
{
	ContentSizeManager *mgr = static_cast<ContentSizeManager *>(userData);
	notifySingleCategory(mgr, &mgr->m_pspSavedataSize, 0x0010u, CM_SIZE_CAT_PSP_SAVEDATA,
			     size, result);
}

static void onPs1SavedataSizeDone(SceUInt64 size, int result, void *userData)
{
	ContentSizeManager *mgr = static_cast<ContentSizeManager *>(userData);
	notifySingleCategory(mgr, &mgr->m_ps1SavedataSize, 0x0020u, CM_SIZE_CAT_PS1_SAVEDATA,
			     size, result);
}

static void onVideoSizeDone(SceUInt64 size, int result, void *userData)
{
	ContentSizeManager *mgr = static_cast<ContentSizeManager *>(userData);
	notifySingleCategory(mgr, &mgr->m_videoSize, 0x0040u, CM_SIZE_CAT_VIDEO, size, result);
}

static void onMusicSizeDone(SceUInt64 size, int result, void *userData)
{
	ContentSizeManager *mgr = static_cast<ContentSizeManager *>(userData);
	notifySingleCategory(mgr, &mgr->m_musicSize, 0x0080u, CM_SIZE_CAT_MUSIC, size, result);
}

static void onPhotoSizeDone(SceUInt64 size, int result, void *userData)
{
	ContentSizeManager *mgr = static_cast<ContentSizeManager *>(userData);
	notifySingleCategory(mgr, &mgr->m_photoSize, 0x0100u, CM_SIZE_CAT_PHOTO, size, result);
}

static void onEmailSizeDone(SceUInt64 size, int result, void *userData)
{
	ContentSizeManager *mgr = static_cast<ContentSizeManager *>(userData);
	if (mgr->m_canceled == true)
		return;

	if (result == 0)
		mgr->m_emailSize = (size <= CM_SIZE_EMAIL_OVERHEAD) ? 0 :
				   (size - CM_SIZE_EMAIL_OVERHEAD);
	else if (result == CM_SIZE_ERROR_CANCELED)
		return;

	mgr->m_doneMask |= 0x0200u;
	mgr->m_callback(CM_SIZE_CAT_EMAIL, mgr->m_emailSize);
}

static void onDownloadDirSizeDone(SceUInt64 size, int result, void *userData)
{
	ContentSizeManager *mgr = static_cast<ContentSizeManager *>(userData);
	notifySingleCategory(mgr, &mgr->m_downloadDirSize, 0x0400u, CM_SIZE_CAT_DOWNLOAD,
			     size, result);
}

/* 0x8100bf0c */
ContentSizeManager::ContentSizeManager(CmSizeManagerCallback callback)
	: m_canceled(false),
	  m_hasCachedFreeSpace(false),
	  m_doneMask(0),
	  m_callback(callback),
	  m_queue(NULL)
{
	m_slots.Grow(CM_SIZE_SLOT_COUNT);
	sce_paf_memset(this, 0, 0x90);

	paf::job::JobQueue::Option opt;
	opt.priority = 0x10000100;
	m_queue = new paf::job::JobQueue("SceContentManagerGetMcSizeJob", &opt);
}

/* 0x8100bf90 */
ContentSizeManager::~ContentSizeManager()
{
}

/* 0x8100bfa0 */
void ContentSizeManager::Cancel()
{
	m_canceled = true;
	m_slots.CancelAll();
}

/* 0x8100bfb0 */
void ContentSizeManager::Shutdown()
{
	m_canceled = true;
	m_slots.CancelAll();
	if (m_queue != NULL) {
		m_queue->CancelAllItems();
		m_queue->WaitEmpty();
		delete m_queue;
		m_queue = NULL;
	}
}

/* 0x8100c9e8 */
SceUInt64 ContentSizeManager::GetOtherSize() const
{
	if ((m_doneMask & CM_SIZE_MASK_OTHER_READY) != CM_SIZE_MASK_OTHER_READY)
		return 0;

	SceUInt64 used = m_mcMaxSize - m_mcFreeSize;
	SceUInt64 known = m_psp2AppSize + m_pspGameSize + m_ps1GameSize + m_psmSize +
			  m_pspSavedataSize + m_ps1SavedataSize + m_videoSize + m_musicSize +
			  m_photoSize + m_emailSize + m_themeSize +
			  m_downloadDirSize + m_umassSize + m_bookSize;
	return (known < used) ? (used - known) : 0;
}

/* 0x8100bfea */
void ContentSizeManager::Start()
{
	m_canceled = false;
	m_doneMask = 0;
	m_slots.CancelAll();
	if (m_queue == NULL)
		return;

	paf::common::SharedPtr<paf::job::JobItem> mcJob(
		new SceMcFreeSpaceSizeChecker(onMcFreeSpaceDone, this));
	if (mcJob.get() != NULL)
		m_slots.Enqueue(0, m_queue, mcJob);

	paf::common::SharedPtr<paf::job::JobItem> videoJob(
		new SceContentSizeMediaSizeChecker(2, onVideoSizeDone, this));
	if (videoJob.get() != NULL)
		m_slots.Enqueue(7, m_queue, videoJob);

	paf::common::SharedPtr<paf::job::JobItem> musicJob(
		new SceContentSizeMediaSizeChecker(1, onMusicSizeDone, this));
	if (musicJob.get() != NULL)
		m_slots.Enqueue(8, m_queue, musicJob);

	paf::common::SharedPtr<paf::job::JobItem> photoJob(
		new SceContentSizeMediaSizeChecker(0, onPhotoSizeDone, this));
	if (photoJob.get() != NULL)
		m_slots.Enqueue(9, m_queue, photoJob);

	paf::string emailDir("ux0:email/message");
	paf::common::SharedPtr<paf::job::JobItem> emailJob(
		new SceContentSizeDirectorySizeChecker(emailDir, onEmailSizeDone, this));
	if (emailJob.get() != NULL)
		m_slots.Enqueue(10, m_queue, emailJob);

	paf::common::SharedPtr<paf::job::JobItem> themeJob(
		new SceContentSizeThemeSizeChecker(onThemeSizeDone, this));
	if (themeJob.get() != NULL)
		m_slots.Enqueue(11, m_queue, themeJob);

	paf::common::SharedPtr<paf::job::JobItem> pspSaveJob(
		new SceContentSizePspSavedataSizeChecker(onPspSavedataSizeDone, this));
	if (pspSaveJob.get() != NULL)
		m_slots.Enqueue(5, m_queue, pspSaveJob);

	paf::common::SharedPtr<paf::job::JobItem> ps1SaveJob(
		new SceContentSizePs1SavedataSizeChecker(onPs1SavedataSizeDone, this));
	if (ps1SaveJob.get() != NULL)
		m_slots.Enqueue(6, m_queue, ps1SaveJob);

	paf::common::SharedPtr<paf::job::JobItem> pspJob(
		new SceContentSizePspSizeChecker(onPspSizeDone, this));
	if (pspJob.get() != NULL)
		m_slots.Enqueue(2, m_queue, pspJob);

	paf::common::SharedPtr<paf::job::JobItem> ps1Job(
		new SceContentSizePs1SizeChecker(onPs1SizeDone, this));
	if (ps1Job.get() != NULL)
		m_slots.Enqueue(3, m_queue, ps1Job);

	paf::common::SharedPtr<paf::job::JobItem> psmJob(
		new SceContentSizePsmSizeChecker(onPsmSizeDone, this));
	if (psmJob.get() != NULL)
		m_slots.Enqueue(4, m_queue, psmJob);

	paf::common::SharedPtr<paf::job::JobItem> psp2Job(
		new SceContentSizePsp2SizeChecker(onPsp2SizeDone, this));
	if (psp2Job.get() != NULL)
		m_slots.Enqueue(1, m_queue, psp2Job);

	paf::common::SharedPtr<paf::job::JobItem> dlJob(
		new SceContentSizeDownloadDirSizeChecker(onDownloadDirSizeDone, this));
	if (dlJob.get() != NULL)
		m_slots.Enqueue(12, m_queue, dlJob);
}
