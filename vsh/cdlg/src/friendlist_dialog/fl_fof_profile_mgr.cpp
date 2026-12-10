/*
 * SceFriendListDialogPlugin (vs0:sys/external/libcdlg_friendlist.suprx):
 * SceFriendFoFProfileManager & FoFProfileInfoJob (0x81002984..0x81002fe8, 0x8104808c..0x8104845e).
 */
#include <stddef.h>
#include <scetypes.h>
#include <std/string.h>
#include <job/job.h>
#include <np/np_utility/np_utility_internal.h>
#include "../../../app/common/src/np/np_community/np_community.h"
#include "fl_common.h"

namespace fl_dlg {

namespace {

static const SceInt32 kFoFTimerId      = 1;
static const SceUInt32 kFoFIntervalKey = 0x02000001u;

static paf::thread::Mutex s_fofMgrMutex("SceFriendFoFProfileManager", 0);

/* 0x8104808c..0x8104845e (vtable 0x81066a80) */
class FoFProfileInfoJob : public paf::job::JobItem {
public:
	FoFProfileInfoJob(SceInt32 titleCtxId, const SceNpId *npIds, SceUInt32 count)
		: paf::job::JobItem("FoFProfileInfoJob", NULL),
		  m_npIds(NULL),
		  m_count(count),
		  m_titleCtxId(titleCtxId),
		  m_reqId(0),
		  m_profiles(NULL),
		  m_results(NULL),
		  m_jobFlags(0)
	{
		SceSize npIdsSize = sizeof(SceNpId) * count;
		m_npIds = static_cast<SceNpId *>(sce_paf_malloc(npIdsSize));
		sce_paf_memset(m_npIds, 0, npIdsSize);
		sce_paf_memcpy(m_npIds, npIds, npIdsSize);

		SceSize profilesSize = sizeof(NpLookupProfile) * count;
		m_profiles = static_cast<NpLookupProfile *>(sce_paf_malloc(profilesSize));
		sce_paf_memset(m_profiles, 0, profilesSize);

		SceSize resultsSize = sizeof(SceInt32) * count;
		m_results = static_cast<SceInt32 *>(sce_paf_malloc(resultsSize));
		sce_paf_memset(m_results, 0, resultsSize);
	}

	virtual ~FoFProfileInfoJob()
	{
		if (m_npIds != NULL) {
			sce_paf_free(m_npIds);
			m_npIds = NULL;
		}
		if (m_profiles != NULL) {
			sce_paf_free(m_profiles);
			m_profiles = NULL;
		}
		if (m_results != NULL) {
			sce_paf_free(m_results);
			m_results = NULL;
		}
	}

	/* 0x81048450 */
	virtual void Cancel()
	{
		if (m_reqId != 0)
			npCommunityAbortRequest(m_reqId);
	}

	/* 0x81048110 */
	virtual int32_t Run()
	{
		if (IsCanceled())
			return 0;

		SceInt32 ret = npCommunityCreateRequest(m_titleCtxId);
		m_reqId = ret;
		if (ret >= 0) {
			if (!IsCanceled()) {
				ret = npCommunityGetUserProfiles(
					m_reqId, 3, 2, m_npIds, m_count,
					m_profiles, m_results);
			}
			SceInt32 delRet = npCommunityDeleteRequest(m_reqId);
			if (delRet < 0)
				ret = delRet;
		}

		if (ret >= 0) {
			if (IsCanceled())
				return ret;

			FriendProfileDbRecord *records =
				static_cast<FriendProfileDbRecord *>(
					sce_paf_malloc(sizeof(FriendProfileDbRecord) * m_count));
			if (records == NULL)
				return kErrListBusy;
			sce_paf_memset(records, 0, sizeof(FriendProfileDbRecord) * m_count);

			SceUInt32 validCount = 0;
			for (SceUInt32 i = 0; i < m_count; ++i) {
				if (m_results[i] == 0) {
					const NpLookupProfile &prof = m_profiles[i];
					FriendProfileDbRecord &dst = records[validCount];
					if (prof.panel.color.panel.type == 1 ||
					    prof.panel.color.panel.type == 2) {
						dst.panelColor = prof.panel.color.panel.bgColor;
					} else {
						dst.panelColor = 0;
					}
					dst.avatarUrl = prof.icon.data;
					dst.panelUrl = prof.panel.panelUrl;
					dst.isPlus = (prof.plusIcon != 0);
					dst.npId = prof.npId;
					++validCount;
				}
			}

			SceInt32 dbRet = (GetStorage() != NULL)
				? GetStorage()->UpdateFoFProfiles(records, validCount, 1)
				: SCE_OK;
			sce_paf_free(records);
			return dbRet;
		}

		FriendProfileDbRecord *records =
			static_cast<FriendProfileDbRecord *>(
				sce_paf_malloc(sizeof(FriendProfileDbRecord) * m_count));
		sce_paf_memset(records, 0, sizeof(FriendProfileDbRecord) * m_count);

		SceUInt32 validCount = 0;
		for (SceUInt32 i = 0; i < m_count; ++i) {
			if (m_results[i] == 0) {
				FriendProfileDbRecord &dst = records[validCount];
				dst.panelColor = 0;
				dst.avatarUrl = "";
				dst.panelUrl = "";
				dst.isPlus = false;
				dst.npId = m_npIds[i];
				++validCount;
			}
		}

		SceInt32 dbRet = (GetStorage() != NULL)
			? GetStorage()->MarkFoFProfilesFailed(records, validCount, 2)
			: SCE_OK;
		return (dbRet >= 0) ? ret : dbRet;
	}

	/* 0x8104844c */
	virtual void Finish(int32_t result)
	{
		(void)result;
	}

private:
	SceNpId *m_npIds;
	SceUInt32 m_count;
	SceInt32 m_titleCtxId;
	SceInt32 m_reqId;
	NpLookupProfile *m_profiles;
	SceInt32 *m_results;
	SceInt32 m_jobFlags;
};

} /* namespace */

SceFriendFoFProfileManager *SceFriendFoFProfileManager::s_instance = NULL;

/* --- SceFriendFoFProfileManager (0x81002984..0x81002fb6) --- */

/* 0x81002984 */
SceInt32 SceFriendFoFProfileManager::Initialize()
{
	s_fofMgrMutex.Lock();
	if (s_instance == NULL) {
		SceFriendFoFProfileManager *inst = new SceFriendFoFProfileManager();
		if (inst != NULL) {
			inst->m_titleCtxId = 0;
			inst->m_timerHost = NULL;
			inst->m_queue = NULL;
		}
		s_instance = inst;
		if (s_instance == NULL) {
			s_fofMgrMutex.Unlock();
			return kErrListBusy;
		}
	}

	paf::job::JobQueue::Option opt;
	opt.numThreads = 1;
	opt.priority = paf::thread::GetPriority()->high;
	opt.stackSize = 0x4000;
	s_instance->m_queue = new paf::job::JobQueue("SceListProfileInfoQueue", &opt);

	SceNpId selfNpId;
	SceInt32 ctxId = SceNpManager_8D7981D4();
	if (ctxId >= 0) {
		SceNpManager_82DA7CFD(ctxId, &selfNpId);
		SceNpManager_80036A44(ctxId);
	}

	SceNpCommunicationId commId = { { 0 }, 0, 0, '0' };
	sce_paf_strncpy(commId.data, "TitleID", sizeof(commId.data));
	commId.term = 0;
	commId.num = 0;

	SceInt32 titleCtx = npCommunityCreateTitleCtx(&commId, &selfNpId);
	if (titleCtx >= 0)
		s_instance->m_titleCtxId = titleCtx;

	s_fofMgrMutex.Unlock();
	return titleCtx;
}

/* 0x81002aa6 */
SceInt32 SceFriendFoFProfileManager::Terminate()
{
	s_fofMgrMutex.Lock();
	if (s_instance == NULL) {
		s_fofMgrMutex.Unlock();
		return -1;
	}

	SceInt32 ret = npCommunityDeleteTitleCtx(s_instance->m_titleCtxId);
	if (s_instance->m_queue != NULL) {
		s_instance->m_queue->CancelAllItems();
		s_instance->m_queue->WaitEmpty();
		delete s_instance->m_queue;
		s_instance->m_queue = NULL;
	}
	delete s_instance;
	s_instance = NULL;

	s_fofMgrMutex.Unlock();
	return ret;
}

/* 0x81002b4e */
void SceFriendFoFProfileManager::StartTimer(paf::ui::Handler *handler)
{
	m_timerHost = handler;
	if (handler != NULL)
		handler->SetIntervalEvent(kFoFTimerId, 500.0f, OnTimer, this);
}

/* 0x81002bac */
void SceFriendFoFProfileManager::StopTimer()
{
	if (m_timerHost != NULL) {
		if (m_timerHost->m_map_t_listener.find(static_cast<int32_t>(kFoFIntervalKey)) !=
		    m_timerHost->m_map_t_listener.end()) {
			m_timerHost->KillTimer(static_cast<int32_t>(kFoFIntervalKey));
		}
	}
	m_timerHost = NULL;
	if (m_queue != NULL)
		m_queue->CancelAllItems();
}

/* 0x81002c12 */
void SceFriendFoFProfileManager::EnqueueNpId(const SceNpId *npId)
{
	if (s_instance == NULL || s_instance->m_timerHost == NULL || npId == NULL)
		return;

	for (paf::vector<SceNpId>::iterator it = s_instance->m_pendingNpIds.begin();
	     it != s_instance->m_pendingNpIds.end(); ++it) {
		SceNpId cur = *it;
		if (sce_paf_strncmp(cur.handle.data, npId->handle.data, 16) == 0)
			return;
	}
	s_instance->m_pendingNpIds.push_back(*npId);
}

/* 0x81002d2a */
void SceFriendFoFProfileManager::OnTimer(int32_t type, paf::ui::Handler *self,
					 paf::ui::Event *e, void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	(void)userdata;

	if (s_instance == NULL)
		return;

	SceUInt32 count = static_cast<SceUInt32>(s_instance->m_pendingNpIds.size());
	if (count == 0)
		return;

	SceNpId npIds[count];
	sce_paf_memset(npIds, 0, sizeof(SceNpId) * count);
	for (SceInt32 i = static_cast<SceInt32>(s_instance->m_pendingNpIds.size()) - 1;
	     i >= 0; --i) {
		npIds[i] = s_instance->m_pendingNpIds.back();
		s_instance->m_pendingNpIds.pop_back();
	}

	if (s_instance->m_queue != NULL) {
		paf::common::SharedPtr<paf::job::JobItem> job(
			new FoFProfileInfoJob(s_instance->m_titleCtxId, npIds, count));
		s_instance->m_queue->Enqueue(job);
	}
	s_instance->m_pendingNpIds.clear();
}

} /* namespace fl_dlg */
