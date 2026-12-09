/*
 * SceFriendListDialogPlugin (vs0:sys/external/libcdlg_friendlist.suprx):
 * contacts_list_plugin entry points & interface (0x8100244e..0x81002984),
 * SceFriendFoFProfileManager & FoFProfileInfoJob (0x81002984..0x81002fe8, 0x8104808c..0x8104845e),
 * SceFriendListData (0x81002fe8..0x8100375e), FriendListJobQueue (0x8100375e..0x8100383c),
 * ProfilePluginLauncher (0x8100383c..0x810044da), ContactsPageManager (0x810044da..0x8100461c),
 * FriendListDataEntry (0x8100b418..0x8100b432), and FriendPluginRouter (0x8102a79a..0x8102a7c0).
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

static const char kContactsListPluginName[] = "contacts_list_plugin";
static const char kProfilePluginName[]      = "contacts_profile_plugin";
static const SceInt32 kFoFTimerId           = 1;
static const SceUInt32 kFoFIntervalKey      = 0x02000001u;
static const SceUInt32 kErrCannotLaunchHash = 0x5B08C8FBu;
static const SceUInt32 kPageCloseHash7      = 0x44A409E5u;
static const SceUInt32 kPageCloseHash9      = 0x7DE3984Du;
static const SceUInt32 kInputLockAllDevices = 127u;

static paf::thread::Mutex s_fofMgrMutex("SceFriendFoFProfileManager", 0);

static paf::InitEventFunctionEntry s_initEventHandlers[] = {
	{ paf::IDParam(0x1698F452u), OnInitPage_1698F452 },
	{ paf::IDParam(0x2A5D2E66u), OnInitPage_2A5D2E66 },
	{ paf::IDParam(0xE8EBFCDAu), OnInitPage_E8EBFCDA },
	{ paf::IDParam(0x6F340A98u), OnInitPage_6F340A98 },
	{ paf::IDParam(0x44A409E5u), OnInitPage_44A409E5 },
	{ paf::IDParam(0x5EA7AF6Cu), OnInitPage_5EA7AF6C },
	{ paf::IDParam(0x1C6A89C2u), OnInitPage_1C6A89C2 },
	{ paf::IDParam(0x0BCF3740u), OnInitPage_0BCF3740 },
	{ paf::IDParam(0x0A77C9CBu), OnInitPage_0A77C9CB },
	{ paf::IDParam(0x7DE3984Du), OnInitPage_7DE3984D },
	{ paf::IDParam(0x911642AEu), OnInitPage_911642AE },
	{ paf::IDParam(0u),          NULL }
};

/* 0x8100262e */
static SceInt32 ContactsListOpen(ContactsListParam *param)
{
	ContactsListController *ctrl = ContactsListController::GetInstance();
	if (ctrl == NULL)
		return 0;
	if (param->listType == 10) {
		param->listType = 4;
		if (param->mode == 2)
			param->mode = 1;
	}
	return ctrl->Open(param);
}

/* 0x8100265e */
static SceInt32 ContactsListOnEvent(SceInt32 event)
{
	if (event == 2 && ContactsListController::GetInstance() != NULL)
		ContactsListController::OnResumeEvent();
	return 0;
}

/* 0x81002678 */
static SceInt32 ContactsListClose(void)
{
	if (ContactsListController::GetInstance() != NULL)
		return ContactsListController::GetInstance()->Close();
	return 0;
}

/* 0x81002692 */
static SceInt32 ContactsListOpenFromTransition(const ProfileTransitionParam *transition)
{
	ContactsListParam param;
	if (&transition->npId != NULL)
		sce_paf_memcpy(&param.npId, &transition->npId, sizeof(SceNpId));

	if (sce_paf_strncmp(transition->actionName, "t_friendlist", 0x10u) == 0) {
		param.type = 0;
		param.listType = 0;
	} else if (sce_paf_strncmp(transition->actionName, "t_subscribed", 0x10u) == 0) {
		param.type = 0;
		param.listType = 1;
	} else if (sce_paf_strncmp(transition->actionName, "t_retlist_sub", 0x10u) == 0) {
		param.type = 0;
		param.listType = 8;
	} else if (sce_paf_strncmp(transition->actionName, "t_blocked", 0x10u) == 0) {
		param.type = 0;
		param.listType = 2;
	} else if (sce_paf_strncmp(transition->actionName, "t_his_me", 0x10u) == 0) {
		param.type = 1;
		param.listType = 5;
	} else if (sce_paf_strncmp(transition->actionName, "t_his_player", 0x10u) == 0) {
		param.type = 1;
		param.listType = 6;
	} else if (sce_paf_strncmp(transition->actionName, "t_fof_me", 0x10u) == 0) {
		param.type = 1;
		param.listType = 7;
	}

	ContactsListController *ctrl = ContactsListController::GetInstance();
	SceInt32 ret = -1;
	if (ctrl != NULL) {
		ctrl->SetTransitionFlag(transition->transitionMode);
		ret = ctrl->Open(&param);
	}
	return ret;
}

/* 0x81002830 */
static void ContactsListUpdateState(SceInt32 state, const SceNpId *npId, bool hideTop)
{
	if (ContactsListController::GetInstance() != NULL)
		ContactsListController::GetInstance()->UpdateState(state, npId, hideTop);
}

/* 0x81002850 */
static SceInt32 ContactsListNotifyAction(const char *action)
{
	if (ContactsListController::GetInstance() == NULL || action == NULL)
		return -1;
	return ContactsListController::GetInstance()->NotifyAction(action);
}

static ContactsListInterface s_contactsListInterface = {
	ContactsListOpen,
	ContactsListOnEvent,
	ContactsListClose,
	ContactsListOpenFromTransition,
	ContactsListUpdateState,
	ContactsListNotifyAction
};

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

/* --- Static singleton pointers (0x81068118..0x81068128) --- */
SceFriendFoFProfileManager *SceFriendFoFProfileManager::s_instance = NULL;
SceFriendListData *SceFriendListData::s_instance = NULL;
FriendListJobQueue *FriendListJobQueue::s_instance = NULL;
ProfilePluginLauncher *ProfilePluginLauncher::s_instance = NULL;
ContactsPageManager *ContactsPageManager::s_instance = NULL;

/* --- contacts_list_plugin lifecycle callbacks (0x8100244e..0x8100262e) --- */

/* 0x8100244e */
void ContactsListPluginInit(paf::Plugin *plugin)
{
	plugin->SetInitEventHandler(s_initEventHandlers);
	plugin->SetInterface(1, &s_contactsListInterface);
	SceFriendListData::Create();
	ContactsListController::Create(plugin);
	ProfilePluginLauncher::Create(plugin);
	FriendListJobQueue::Create();
	FriendPluginRouterInit();
	SceFriendFoFProfileManager::Initialize();
	paf::string emptyPath;
	paf::ui::filelist::Manager::InitParam initParam(emptyPath);
	paf::ui::filelist::Manager::Initialize(initParam);
}

/* 0x810024ea */
void ContactsListPluginStart(paf::Plugin *plugin)
{
	paf::string execMode = plugin->GetArg("exec_mode", NULL);
	if (sce_paf_strcmp("exec_auto", execMode.c_str()) == 0) {
		ContactsListParam param;
		ContactsListParam empty;
		param.reserved = 0;
		param.type = 0;
		param.mode = 0;
		param.listType = 0;
		param.selected = NULL;
		param.itemCallback = NULL;
		param.userdata = NULL;
		(void)empty;
		ContactsListController::GetInstance()->Open(&param);
	}
}

/* 0x81002604 */
void ContactsListPluginStop(paf::Plugin *plugin)
{
	(void)plugin;
	ProfilePluginLauncher::Destroy();
	ContactsListController::Destroy();
	SceFriendListData::Destroy();
}

/* 0x81002614 */
void ContactsListPluginExit(paf::Plugin *plugin)
{
	(void)plugin;
	paf::thread::Sleep(100);
	paf::ui::filelist::Manager::Finalize();
	FriendPluginRouterTerm();
	SceFriendFoFProfileManager::Terminate();
	FriendListJobQueue::Destroy();
}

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

/* --- FriendListDataEntry (0x8100b418..0x8100b432) --- */

/* 0x8100b418 */
FriendListDataEntry::FriendListDataEntry()
	: index(0), status(0)
{
}

/* 0x8100b420 */
FriendListDataEntry::~FriendListDataEntry()
{
}

/* 0x8100b424 */
void FriendListDataEntry::SetNpId(const SceNpId *id)
{
	if (id != NULL)
		sce_paf_memcpy(&npId, id, sizeof(SceNpId));
}

/* --- SceFriendListData (0x81002fe8..0x8100375e) --- */

/* 0x81002fe8 */
SceFriendListData *SceFriendListData::GetInstance()
{
	return s_instance;
}

/* 0x81002ff4 */
void SceFriendListData::AddEntry(const SceNpId *npId, SceInt32 status)
{
	m_mutex.Lock();
	FriendListDataEntry *entry = new FriendListDataEntry();
	if (entry != NULL) {
		entry->SetNpId(npId);
		entry->index = static_cast<SceInt32>(m_entries.size());
		entry->status = status;
		m_entries.push_back(entry);
		m_mutex.Unlock();
	}
}

/* 0x81003068 */
FriendListDataEntry *SceFriendListData::FindEntry(const SceNpId *npId)
{
	for (paf::vector<FriendListDataEntry *>::iterator it = m_entries.begin();
	     it != m_entries.end(); ++it) {
		FriendListDataEntry *entry = *it;
		if (sceNpCmpNpId(&entry->npId, npId) == 0)
			return entry;
	}
	return NULL;
}

/* 0x810030ba */
SceInt32 SceFriendListData::GetSelectedCount()
{
	SceInt32 count = 0;
	for (paf::vector<FriendListDataEntry *>::iterator it = m_entries.begin();
	     it != m_entries.end(); ++it) {
		if ((*it)->status == 1)
			++count;
	}
	return count;
}

/* 0x810030e2 */
SelectionResult *SceFriendListData::BuildResult()
{
	m_mutex.Lock();
	if (m_result == NULL)
		return NULL;

	SceUInt32 selected = 0;
	for (paf::vector<FriendListDataEntry *>::iterator it = m_entries.begin();
	     it != m_entries.end(); ++it) {
		if ((*it)->status == 1)
			++selected;
	}

	m_result->entries = new SelectionEntry[selected + 1];
	if (m_result->entries == NULL)
		return NULL;

	SceUInt32 outCount = 0;
	for (paf::vector<FriendListDataEntry *>::iterator it = m_entries.begin();
	     it != m_entries.end(); ++it) {
		FriendListDataEntry *entry = *it;
		if (entry->status == 1) {
			sce_paf_memset(&m_result->entries[outCount], 0,
				       sizeof(FriendListDataEntry));
			sce_paf_memcpy(&m_result->entries[outCount].npId,
				       &entry->npId, sizeof(SceNpId));
			m_result->entries[outCount].status = entry->status;
			++outCount;
		}
	}

	m_result->count = outCount;
	m_mutex.Unlock();
	return m_result;
}

/* 0x810031ba */
SceInt32 SceFriendListData::GetDeltaSelectedCount()
{
	SceInt32 selected = 0;
	SceInt32 initialCount = static_cast<SceInt32>(m_result->count);
	for (paf::vector<FriendListDataEntry *>::iterator it = m_entries.begin();
	     it != m_entries.end(); ++it) {
		if ((*it)->status == 1)
			++selected;
	}
	return selected - initialCount;
}

/* 0x810031ee */
SceInt32 SceFriendListData::GetListType(SceInt32 *outType)
{
	if (m_param == NULL)
		return kErrListParam;
	*outType = m_param->listType;
	return SCE_OK;
}

/* 0x81003204 */
SceInt32 SceFriendListData::GetMode(SceInt32 *outMode)
{
	if (m_param == NULL)
		return kErrListParam;
	*outMode = m_param->mode;
	return SCE_OK;
}

/* 0x8100321a */
SceInt32 SceFriendListData::GetMaxSelection()
{
	if (m_result != NULL)
		return m_result->maxNum;
	return 0;
}

/* 0x81003224 */
void SceFriendListData::ClearEntries()
{
	for (paf::vector<FriendListDataEntry *>::iterator it = m_entries.begin();
	     it != m_entries.end(); ++it) {
		if (*it != NULL)
			delete *it;
	}
	m_entries.clear();
}

/* 0x81003274 */
void SceFriendListData::Reset()
{
	if (m_param != NULL) {
		delete m_param;
		m_param = NULL;
	}
	if (m_result != NULL) {
		if (m_result->entries != NULL) {
			delete[] m_result->entries;
			m_result->entries = NULL;
		}
		delete m_result;
		m_result = NULL;
	}
	ClearEntries();
	m_stateFlags = 0;
	m_resultCode = 2;
}

/* 0x810032cc */
SceInt32 SceFriendListData::SetParam(const ContactsListParam *param)
{
	if (param == NULL || param->selected == NULL)
		return kErrListInit;

	Reset();
	m_param = new ContactsListParam();
	if (m_param == NULL)
		return kErrListParam;
	sce_paf_memcpy(m_param, param, sizeof(ContactsListParam));

	if (m_result == NULL)
		m_result = new SelectionResult();
	sce_paf_memcpy(m_result, param->selectionResult, sizeof(SelectionResult));

	if (m_result != NULL) {
		for (SceUInt32 i = 0; i < m_result->count; ++i) {
			SelectionEntry *entry = &m_result->entries[i];
			if (entry == NULL)
				break;
			if (entry->status != 0) {
				AddEntry(&entry->npId, entry->status);
				if (!m_exclusionCsv.empty())
					m_exclusionCsv += ",";
				const char *onlineId = m_result->entries[i].npId.handle.data;
				if (sce_paf_strlen(onlineId) != 0) {
					m_exclusionCsv += "'";
					m_exclusionCsv += onlineId;
					m_exclusionCsv += "'";
				}
			}
		}
	}
	return SCE_OK;
}

/* 0x81003562 */
void SceFriendListData::InvokeCallback(SceInt32 status)
{
	ContactsListResultCb cb = reinterpret_cast<ContactsListResultCb>(m_param->selected);
	cb(m_resultCode, status, BuildResult(), m_param->userdata);
}

/* 0x8100357e */
SceInt32 SceFriendListData::GetEntryStatus(const SceNpId *npId)
{
	FriendListDataEntry *entry = FindEntry(npId);
	if (entry != NULL)
		return entry->status;
	return 0;
}

/* 0x810035d6 */
void SceFriendListData::SelectEntry(const SceNpId *npId)
{
	FriendListDataEntry *entry = FindEntry(npId);
	if (entry == NULL) {
		s_instance->AddEntry(npId, 1);
		return;
	}
	entry->status = 1;
}

/* 0x81003636 */
void SceFriendListData::DeselectEntry(const SceNpId *npId)
{
	FriendListDataEntry *entry = FindEntry(npId);
	if (entry == NULL) {
		s_instance->AddEntry(npId, 0);
		return;
	}
	entry->status = 0;
}

/* 0x81003696 */
SceInt32 SceFriendListData::Create()
{
	if (s_instance == NULL)
		s_instance = new SceFriendListData();
	return SCE_OK;
}

/* 0x810036f2 */
void SceFriendListData::Destroy()
{
	if (s_instance != NULL) {
		s_instance->Reset();
		delete s_instance;
		s_instance = NULL;
	}
}

/* --- FriendListJobQueue (0x8100375e..0x8100383c) --- */

/* 0x8100375e */
SceInt32 FriendListJobQueue::Create()
{
	if (s_instance == NULL) {
		FriendListJobQueue *inst = new FriendListJobQueue();
		if (inst != NULL)
			inst->m_queue = NULL;
		s_instance = inst;
	}

	paf::job::JobQueue::Option opt;
	opt.numThreads = 1;
	opt.priority = paf::thread::GetPriority()->high;
	opt.stackSize = 0x4000;
	s_instance->m_queue = new paf::job::JobQueue("SceFriendListQueue", &opt);
	return SCE_OK;
}

/* 0x810037ea */
SceInt32 FriendListJobQueue::Destroy()
{
	if (s_instance != NULL) {
		if (s_instance->m_queue != NULL) {
			s_instance->m_queue->CancelAllItems();
			s_instance->m_queue->WaitEmpty();
			delete s_instance->m_queue;
			s_instance->m_queue = NULL;
		}
		delete s_instance;
		s_instance = NULL;
	}
	return SCE_OK;
}

/* --- ProfilePluginLauncher (0x8100383c..0x810044da) --- */

/* 0x8100383c */
void ProfilePluginLauncher::Create(paf::Plugin *plugin)
{
	if (plugin == NULL || s_instance != NULL)
		return;
	ProfilePluginLauncher *inst = new ProfilePluginLauncher();
	if (inst != NULL) {
		inst->m_plugin = plugin;
		inst->m_launched = false;
		inst->m_listKind = 0;
		sce_paf_memset(&inst->m_pendingNpId, 0, sizeof(SceNpId));
	}
	s_instance = inst;
}

/* 0x81003878 */
void ProfilePluginLauncher::Destroy()
{
	if (s_instance != NULL) {
		delete s_instance;
		s_instance = NULL;
	}
}

/* 0x8100389c */
SceInt32 ProfilePluginLauncher::PushReturnTarget()
{
	ProfileTransitionParam param;
	param.optionFlags = 0;
	param.transitionMode = 0;
	sce_paf_memset(param.pluginName, 0, sizeof(param.pluginName));
	sce_paf_memset(param.actionName, 0, sizeof(param.actionName));
	sce_paf_memset(param.reserved, 0, sizeof(param.reserved));
	sce_paf_strncpy(param.pluginName, kContactsListPluginName, sizeof(param.pluginName));

	paf::string tableName;
	if (ContactsPageStack::GetInstance() != NULL) {
		paf::string pageName(ContactsPageStack::GetInstance()->GetTopPageName());
		if (sce_paf_strncmp(pageName.c_str(), "friendlist_name", 4) == 0)
			tableName = "t_friendlist";
		else if (sce_paf_strncmp(pageName.c_str(), "subscribedlist_name", 4) == 0)
			tableName = "t_subscribed";
		else if (sce_paf_strncmp(pageName.c_str(), "blockedlist_name", 4) == 0)
			tableName = "t_blocked";
	}
	sce_paf_strncpy(param.actionName, tableName.c_str(), sizeof(param.actionName));
	return FriendPluginRouterPushReturn(&param, 0);
}

/* 0x81003a0c */
SceInt32 ProfilePluginLauncher::DispatchProfileRequest(const ProfileTransitionParam *param)
{
	m_launched = true;
	if (ContactsListController::GetInstance() != NULL) {
		ContactsListParam curParam;
		ContactsListController::GetInstance()->GetCurrentParam(&curParam);
		if (curParam.type == 0 && static_cast<SceUInt32>(curParam.listType) <= 2u)
			PushReturnTarget();
	}
	return FriendPluginRouterDispatch(param, 0);
}

/* 0x81003abc */
SceInt32 ProfilePluginLauncher::CheckCanLaunchOrShowError()
{
	if (FriendPluginRouterCanLaunch() != 0)
		return SCE_OK;

	paf::IDParam strId(kErrCannotLaunchHash);
	const wchar_t *msg = m_plugin->GetString(strId);
	paf::wstring body(msg);
	paf::wstring title;
	SceInt32 dlgId = SceCommonGuiDialog_6CE14F66(
		m_plugin, title, body, &SceCommonGuiDialog_AF75CA6D, OnInfoDialogClosed, NULL);
	if (ContactsListController::GetInstance() != NULL)
		ContactsListController::GetInstance()->SetInfoDialogId(dlgId);
	return kErrProfileLaunch;
}

/* 0x81003be8 */
SceInt32 ProfilePluginLauncher::ShowLocal(const SceNpId *npId)
{
	if (npId == NULL)
		return -1;
	ProfileTransitionParam param;
	param.optionFlags = 0;
	param.transitionMode = 0;
	sce_paf_memset(param.pluginName, 0, sizeof(param.pluginName));
	sce_paf_memset(param.actionName, 0, sizeof(param.actionName));
	sce_paf_memset(param.reserved, 0, sizeof(param.reserved));
	sce_paf_strncpy(param.pluginName, kProfilePluginName, sizeof(param.pluginName));
	sce_paf_strncpy(param.actionName, "show_local", sizeof(param.actionName));
	sce_paf_memcpy(&param.npId, npId, sizeof(SceNpId));
	return DispatchProfileRequest(&param);
}

/* 0x81003c84 */
SceInt32 ProfilePluginLauncher::RequestFriend()
{
	ProfileTransitionParam param;
	param.optionFlags = 0;
	param.transitionMode = 0;
	sce_paf_memset(param.pluginName, 0, sizeof(param.pluginName));
	sce_paf_memset(param.actionName, 0, sizeof(param.actionName));
	sce_paf_memset(param.reserved, 0, sizeof(param.reserved));
	sce_paf_strncpy(param.pluginName, kProfilePluginName, sizeof(param.pluginName));
	sce_paf_strncpy(param.actionName, "request_fr", sizeof(param.actionName));
	SceInt32 ret = DispatchProfileRequest(&param);
	if (ret >= 0 && ContactsPageStack::GetInstance() != NULL &&
	    ContactsPageStack::GetInstance()->GetTopPageWidget() != NULL) {
		ContactsPageStack::GetInstance()->GetTopPageWidget()->Hide(0xff, NULL, NULL, 0.0f);
	}
	return ret;
}

/* 0x81003d74 */
SceInt32 ProfilePluginLauncher::AcceptFriend(const SceNpId *npId)
{
	if (npId == NULL)
		return -1;
	ProfileTransitionParam param;
	param.optionFlags = 0;
	param.transitionMode = 0;
	sce_paf_memset(param.pluginName, 0, sizeof(param.pluginName));
	sce_paf_memset(param.actionName, 0, sizeof(param.actionName));
	sce_paf_memset(param.reserved, 0, sizeof(param.reserved));
	sce_paf_strncpy(param.pluginName, kProfilePluginName, sizeof(param.pluginName));
	sce_paf_strncpy(param.actionName, "accept_fr", sizeof(param.actionName));
	sce_paf_memcpy(&param.npId, npId, sizeof(SceNpId));
	SceInt32 ret = DispatchProfileRequest(&param);
	if (ret >= 0 && ContactsPageStack::GetInstance() != NULL &&
	    ContactsPageStack::GetInstance()->GetTopPageWidget() != NULL) {
		ContactsPageStack::GetInstance()->GetTopPageWidget()->Hide(0xff, NULL, NULL, 0.0f);
		if (ContactsPageStack::GetInstance() != NULL &&
		    ContactsPageStack::GetInstance()->GetSubPageContainer(0) != NULL) {
			ContactsPageStack::GetInstance()->GetSubPageContainer(0)->Hide(
				0xff, NULL, NULL, 0.0f);
		}
	}
	return ret;
}

/* 0x81003ef0 */
SceInt32 ProfilePluginLauncher::ShowMe(const SceNpId *npId)
{
	if (npId == NULL)
		return -1;
	ProfileTransitionParam param;
	param.optionFlags = 0;
	param.transitionMode = 0;
	sce_paf_memset(param.pluginName, 0, sizeof(param.pluginName));
	sce_paf_memset(param.actionName, 0, sizeof(param.actionName));
	sce_paf_memset(param.reserved, 0, sizeof(param.reserved));
	sce_paf_strncpy(param.pluginName, kProfilePluginName, sizeof(param.pluginName));
	sce_paf_strncpy(param.actionName, "show_me", sizeof(param.actionName));
	sce_paf_memcpy(&param.npId, npId, sizeof(SceNpId));
	SceInt32 ret = DispatchProfileRequest(&param);
	if (ret >= 0 && !IsAccountSignedIn() &&
	    ContactsPageStack::GetInstance() != NULL &&
	    ContactsPageStack::GetInstance()->GetTopPageWidget() != NULL) {
		ContactsPageStack::GetInstance()->GetTopPageWidget()->Hide(0xff, NULL, NULL, 0.0f);
	}
	return ret;
}

/* 0x81004002 */
SceInt32 ProfilePluginLauncher::OpenMessage(const SceNpId *npId)
{
	if (npId == NULL)
		return -1;
	ProfileTransitionParam param;
	param.optionFlags = 0;
	param.transitionMode = 0;
	sce_paf_memset(param.pluginName, 0, sizeof(param.pluginName));
	sce_paf_memset(param.actionName, 0, sizeof(param.actionName));
	sce_paf_memset(param.reserved, 0, sizeof(param.reserved));
	sce_paf_strncpy(param.pluginName, kProfilePluginName, sizeof(param.pluginName));
	sce_paf_strncpy(param.actionName, "openmsg_fr", sizeof(param.actionName));
	sce_paf_memcpy(&param.npId, npId, sizeof(SceNpId));
	SceInt32 ret = DispatchProfileRequest(&param);
	if (ret >= 0 && ContactsPageStack::GetInstance() != NULL &&
	    ContactsPageStack::GetInstance()->GetTopPageWidget() != NULL) {
		ContactsPageStack::GetInstance()->GetTopPageWidget()->Hide(0xff, NULL, NULL, 0.0f);
		if (ContactsPageStack::GetInstance() != NULL &&
		    ContactsPageStack::GetInstance()->GetSubPageContainer(0) != NULL) {
			ContactsPageStack::GetInstance()->GetSubPageContainer(0)->Hide(
				0xff, NULL, NULL, 0.0f);
		}
	}
	return ret;
}

/* 0x8100417e */
SceInt32 ProfilePluginLauncher::RemoveFriend()
{
	ProfileTransitionParam param;
	param.optionFlags = 0;
	param.transitionMode = 0;
	sce_paf_memset(param.pluginName, 0, sizeof(param.pluginName));
	sce_paf_memset(param.actionName, 0, sizeof(param.actionName));
	sce_paf_memset(param.reserved, 0, sizeof(param.reserved));
	sce_paf_strncpy(param.pluginName, kProfilePluginName, sizeof(param.pluginName));
	sce_paf_strncpy(param.actionName, "remove_fr", sizeof(param.actionName));
	SceInt32 ret = DispatchProfileRequest(&param);
	if (ret >= 0 && ContactsPageStack::GetInstance() != NULL &&
	    ContactsPageStack::GetInstance()->GetTopPageWidget() != NULL) {
		ContactsPageStack::GetInstance()->GetTopPageWidget()->Hide(0xff, NULL, NULL, 0.0f);
	}
	return ret;
}

/* 0x8100426e */
SceInt32 ProfilePluginLauncher::ShowWithTransition(SceInt32 transitionType,
						   paf::ui::Widget *prevWidget,
						   paf::ui::Widget *nextWidget,
						   paf::ui::Widget *extraWidget,
						   const SceNpId *npId, SceInt32 listKind)
{
	if (npId == NULL || ContactsPageStack::GetInstance() == NULL)
		return -1;
	sce_paf_memcpy(&m_pendingNpId, npId, sizeof(SceNpId));
	m_listKind = listKind;
	ContactsPageStack::GetInstance()->RunTransition(
		transitionType, prevWidget, nextWidget, extraWidget, OnTransitionDone, this);
	return SCE_OK;
}

/* 0x810042da */
SceInt32 ProfilePluginLauncher::ScheduleSelectTimer(paf::ui::Handler *handler, SceInt16 timerId,
						    const SceNpId *npId, float delay)
{
	if (handler == NULL || npId == NULL)
		return -1;
	sce_paf_memcpy(&m_pendingNpId, npId, sizeof(SceNpId));
	handler->SetTimeoutEvent(timerId, delay, OnSelectTimer, this);
	ScePafMisc_CAABF0B0(kInputLockAllDevices, delay);
	return SCE_OK;
}

/* 0x81004368 */
void ProfilePluginLauncher::OnInfoDialogClosed(SceInt32 value, SceInt32 button, void *arg)
{
	(void)button;
	(void)arg;
	SceCommonGuiDialog_BC311DC0(value);
}

/* 0x81004370 */
void ProfilePluginLauncher::OnTransitionDone(int32_t type, paf::ui::Handler *self,
					     paf::ui::Event *e, void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	ProfilePluginLauncher *launcher = static_cast<ProfilePluginLauncher *>(userdata);
	if (launcher == NULL)
		return;
	if (launcher->ShowLocal(&launcher->m_pendingNpId) < 0)
		return;

	SceInt32 listKind = launcher->m_listKind;
	if (listKind != 9 && listKind != 7)
		return;

	if (ContactsPageStack::GetInstance() != NULL)
		ContactsPageStack::GetInstance()->SetDirtyFlag(true);

	ContactsPageManager *pageMgr = ContactsPageManager::GetInstance();
	if (pageMgr != NULL) {
		if (launcher->m_listKind == 9) {
			paf::IDParam id(kPageCloseHash9);
			pageMgr->ClosePage(id);
		} else if (launcher->m_listKind == 7) {
			paf::IDParam id(kPageCloseHash7);
			pageMgr->ClosePage(id);
		}
	}

	if (ContactsListController::GetInstance() != NULL)
		ContactsListController::GetInstance()->PopCurrentParam();
}

/* 0x810044b0 */
void ProfilePluginLauncher::OnSelectTimer(int32_t type, paf::ui::Handler *self,
					  paf::ui::Event *e, void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	ProfilePluginLauncher *launcher = static_cast<ProfilePluginLauncher *>(userdata);
	if (launcher == NULL)
		return;
	if (sce_paf_strlen(launcher->m_pendingNpId.handle.data) != 0)
		ContactsListController::GetInstance()->InvokeCallbackAndPop(
			0, 0, &launcher->m_pendingNpId);
}

/* --- ContactsPageManager (0x810044da..0x8100461c) --- */

/* 0x810044da */
paf::ui::Scene *ContactsPageManager::OpenPage(const paf::IDParam &id,
					      const paf::Plugin::PageOpenParam &param)
{
	if (m_plugin != NULL && id.m_idhash != 0) {
		m_lastPage = m_plugin->PageOpen(id, param);
		if (id.m_idhash != 0)
			m_plugin->PageActivate(id);
	}
	return m_lastPage;
}

/* 0x81004500 */
paf::ui::Scene *ContactsPageManager::OpenPage(const paf::IDParam &id)
{
	paf::Plugin::PageOpenParam param;
	if (m_plugin != NULL && id.m_idhash != 0) {
		m_lastPage = m_plugin->PageOpen(id, param);
		if (id.m_idhash != 0)
			m_plugin->PageActivate(id);
	}
	return m_lastPage;
}

/* 0x8100455c */
void ContactsPageManager::ClosePage(const paf::IDParam &id)
{
	if (id.m_idhash != 0) {
		paf::Plugin::PageCloseParam param;
		m_plugin->PageClose(id, param);
	}
}

/* 0x810045a4 */
void ContactsPageManager::CloseAllPages()
{
	if (s_instance != NULL)
		s_instance->m_plugin->PageCloseAll();
}

/* 0x810045ba */
void ContactsPageManager::Create(paf::Plugin *plugin)
{
	if (s_instance != NULL)
		return;
	ContactsPageManager *inst = new ContactsPageManager();
	if (inst != NULL) {
		inst->m_lastPage = NULL;
		inst->m_plugin = plugin;
	}
	s_instance = inst;
}

/* 0x810045ea */
void ContactsPageManager::Destroy()
{
	if (s_instance != NULL) {
		s_instance->m_plugin->PageCloseAll();
		delete s_instance;
		s_instance = NULL;
	}
}

/* --- App bridge & plugin transition router helpers (0x8102a776..0x8102a7c0) --- */

/* 0x8102a776 */
SceInt32 AppHasBackTarget()
{
	return 0;
}

/* 0x8102a77a */
void AppSetBackButtonCallback(SceInt32 eventId, paf::ui::HandlerCB cb, void *userdata)
{
	(void)eventId;
	(void)cb;
	(void)userdata;
}

/* 0x8102a77c */
void AppNotifyTransitionSound(SceInt32 eventId, SceInt32 soundType, SceInt32 flags)
{
	(void)eventId;
	(void)soundType;
	(void)flags;
}

/* 0x8102a77e */
paf::ui::Widget *AppGetBackButtonWidget()
{
	return NULL;
}

/* 0x8102a782 */
SceInt32 AppGetLastSubscribedTick(paf::rtc::Tick *outTick)
{
	(void)outTick;
	return 0;
}

/* 0x8102a786 */
SceInt32 AppSetLastSubscribedTick(const paf::rtc::Tick &tick)
{
	(void)tick;
	return 0;
}

/* 0x8102a79a */
SceInt32 FriendPluginRouterCanLaunch()
{
	return 0;
}

/* 0x8102a79e */
SceInt32 FriendPluginRouterDispatch(const ProfileTransitionParam *param, SceInt32 flags)
{
	(void)param;
	(void)flags;
	return 0;
}

/* 0x8102a7a2 */
SceInt32 FriendPluginRouterReturn(SceInt32 resultCode, SceInt32 flags)
{
	(void)resultCode;
	(void)flags;
	return 0;
}

/* 0x8102a7a6 */
SceInt32 FriendPluginRouterPushReturn(const ProfileTransitionParam *param, SceInt32 flags)
{
	(void)param;
	(void)flags;
	return 0;
}

/* 0x8102a7aa */
SceInt32 FriendPluginRouterFinish()
{
	return 0;
}

/* 0x8102a7ae */
void AppPluginOnExit()
{
}

} /* namespace fl_dlg */
