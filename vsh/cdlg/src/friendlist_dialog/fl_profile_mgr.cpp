/*
 * SceFriendListDialogPlugin (vs0:sys/external/libcdlg_friendlist.suprx):
 * SceFriendFoFProfileManager & contacts_profile_plugin launcher (0x810024ea..0x810045ba).
 */
#include <stddef.h>
#include <scetypes.h>
#include <std/string.h>
#include <job/job.h>
#include <np/np_lookup.h>
#include <np/np_utility/np_utility_internal.h>
#include <np/impsutility/np_imps_utility.h>
#include "../../../app/common/src/np/np_community/np_community.h"
#include "fl_common.h"

namespace fl_dlg {

namespace {

static const char kProfilePluginName[] = "contacts_profile_plugin";

struct ProfileActionRequest {
	SceNpId targetNpId;
	char pluginName[24];
	char actionName[16];
	char extraBuf[32];
};

class FoFProfileInfoJob : public paf::job::JobItem {
public:
	explicit FoFProfileInfoJob(const SceNpId &npId)
		: paf::job::JobItem("FoFProfileInfoJob", NULL),
		  m_npId(npId) {}

	virtual ~FoFProfileInfoJob() {}

	virtual int32_t Run()
	{
		if (GetStorage() == NULL || !GetStorage()->IsOpened())
			return 0;

		SceNpCommunicationId commId;
		sce_paf_memset(&commId, 0, sizeof(commId));
		sce_paf_strncpy(commId.data, "NPXS10018", sizeof(commId.data) - 1);
		int titleCtx = npCommunityCreateTitleCtx(&commId, &m_npId);
		if (titleCtx >= 0) {
			int reqId = npCommunityCreateRequest(titleCtx);
			if (reqId >= 0) {
				NpLookupProfile profile;
				SceInt32 result = 0;
				sce_paf_memset(&profile, 0, sizeof(profile));
				npCommunityGetUserProfiles(reqId, 0, 0, &m_npId, 1,
							   &profile, &result);
				npCommunityAbortRequest(reqId);
				npCommunityDeleteRequest(reqId);
			}
			npCommunityDeleteTitleCtx(titleCtx);
		}

		FriendRecord rec;
		rec.npId = m_npId;
		rec.onlineId = m_npId.handle.data;
		GetStorage()->UpsertPlayer(rec);
		return 0;
	}

	virtual void Finish(int32_t result)
	{
		(void)result;
	}

private:
	SceNpId m_npId;
};

} /* namespace */

/* --- ProfilePluginLauncher --- */

ProfilePluginLauncher::ProfilePluginLauncher()
{
}

ProfilePluginLauncher::~ProfilePluginLauncher()
{
}

SceInt32 ProfilePluginLauncher::LaunchAction(const char *action, const SceNpId *targetNpId)
{
	if (action == NULL || targetNpId == NULL)
		return kErrProfileLaunch;

	ProfileActionRequest req;
	sce_paf_memset(&req, 0, sizeof(req));
	sce_paf_memcpy(&req.targetNpId, targetNpId, sizeof(SceNpId));
	sce_paf_strncpy(req.pluginName, kProfilePluginName, sizeof(req.pluginName) - 1);
	sce_paf_strncpy(req.actionName, action, sizeof(req.actionName) - 1);

	m_lastPlugin = req.pluginName;
	m_lastAction = req.actionName;
	return SCE_OK;
}

SceInt32 ProfilePluginLauncher::ShowLocal(const SceNpId *npId)
{
	return LaunchAction("show_local", npId);
}

SceInt32 ProfilePluginLauncher::RequestFriend(const SceNpId *npId)
{
	return LaunchAction("request_fr", npId);
}

SceInt32 ProfilePluginLauncher::AcceptFriend(const SceNpId *npId)
{
	return LaunchAction("accept_fr", npId);
}

SceInt32 ProfilePluginLauncher::ShowMe(const SceNpId *npId)
{
	return LaunchAction("show_me", npId);
}

SceInt32 ProfilePluginLauncher::OpenMessage(const SceNpId *npId)
{
	return LaunchAction("openmsg_fr", npId);
}

SceInt32 ProfilePluginLauncher::RemoveFriend(const SceNpId *npId)
{
	int res = 0;
	int reqId = 0;
	SceNpId outId;
	sce_paf_memset(&outId, 0, sizeof(outId));
	(void)_sceNpImpsUtilityGetResultFromAddingFriendAsync(&res, &reqId, &outId);
	(void)_sceNpImpsUtilityGetResultFromApprovingFriendAsync(&res, &reqId, &outId);
	(void)_sceNpImpsUtilityGetResultFromRemovingFriendAsync(&res, &reqId, &outId);
	(void)_sceNpImpsUtilityGetResultFromAddingPlayerOnBlockListAsync(&res, &reqId, &outId);
	(void)_sceNpImpsUtilityGetResultFromRemovingPlayerOnBlockListAsync(&res, &reqId, &outId);
	if (npId != NULL) {
		int blockReq = -1;
		if (sceNpImpsUtilityCreateRequest(&blockReq) == SCE_OK && blockReq >= 0) {
			sceNpImpsUtilityAddPlayerToBlockListAsync(blockReq, npId, NULL);
			sceNpImpsUtilityAbortRequest(blockReq);
			sceNpImpsUtilityDeleteRequest(blockReq);
		}
	}
	return LaunchAction("remove_fr", npId);
}

/* --- SceFriendFoFProfileManager --- */

SceFriendFoFProfileManager::SceFriendFoFProfileManager()
	: m_dataLock("SceFriendListDataMutex", 0),
	  m_profileQueue(NULL),
	  m_listQueue(NULL),
	  m_managerName("SceFriendFoFProfileManager"),
	  m_execAuto(false),
	  m_inited(false)
{
}

SceFriendFoFProfileManager::~SceFriendFoFProfileManager()
{
	Terminate();
}

SceInt32 SceFriendFoFProfileManager::Initialize(const char *titleId)
{
	m_dataLock.Lock();
	if (m_inited) {
		m_dataLock.Unlock();
		return SCE_OK;
	}

	m_titleId = (titleId != NULL) ? titleId : "TitleID";

	paf::job::JobQueue::Option opt;
	m_profileQueue = new paf::job::JobQueue("SceListProfileInfoQueue", &opt);
	if (m_profileQueue == NULL) {
		m_dataLock.Unlock();
		return kErrListInit;
	}

	m_listQueue = new paf::job::JobQueue("SceFriendListQueue", &opt);
	if (m_listQueue == NULL) {
		delete m_profileQueue;
		m_profileQueue = NULL;
		m_dataLock.Unlock();
		return kErrListInit;
	}

	npCommunityInit(NP_COMMUNITY_INIT_DEFAULT, NULL, NULL, 0, NULL);
	SceNpImpsUtilityInitParam impsParam;
	sce_paf_memset(&impsParam, 0, sizeof(impsParam));
	sceNpImpsUtilityInit(&impsParam);
	sceNpImpsUtilityCheckCallback();

	m_inited = true;
	m_dataLock.Unlock();
	return SCE_OK;
}

void SceFriendFoFProfileManager::Terminate()
{
	m_dataLock.Lock();
	if (m_inited)
		sceNpImpsUtilityTerm();
	if (m_profileQueue != NULL) {
		m_profileQueue->WaitEmpty();
		delete m_profileQueue;
		m_profileQueue = NULL;
	}
	if (m_listQueue != NULL) {
		m_listQueue->WaitEmpty();
		delete m_listQueue;
		m_listQueue = NULL;
	}
	m_inited = false;
	m_dataLock.Unlock();
}

SceInt32 SceFriendFoFProfileManager::EnqueueProfileFetch(const SceNpId &npId)
{
	m_dataLock.Lock();
	if (!m_inited || m_profileQueue == NULL) {
		m_dataLock.Unlock();
		return kErrListParam;
	}
	paf::common::SharedPtr<paf::job::JobItem> job(new FoFProfileInfoJob(npId));
	SceInt32 ret = m_profileQueue->Enqueue(job);
	m_dataLock.Unlock();
	return (ret < 0) ? kErrListBusy : SCE_OK;
}

SceInt32 SceFriendFoFProfileManager::SetMode(const char *execMode, bool execAuto)
{
	if (execMode == NULL)
		return kErrListParam;
	m_dataLock.Lock();
	m_execMode = execMode;
	m_execAuto = execAuto;
	if (m_execMode.empty())
		m_execMode = execAuto ? "exec_auto" : "exec_mode";
	m_dataLock.Unlock();
	return SCE_OK;
}

SceInt32 SceFriendFoFProfileManager::GetActiveListTarget(
	SceInt32 tabIndex, paf::string &outTableName, paf::string &outListName)
{
	switch (tabIndex) {
	case 0:
		outTableName = "t_friendlist";
		outListName = "friendlist_name";
		return SCE_OK;
	case 1:
		outTableName = "t_subscribed";
		outListName = "subscribedlist_name";
		return SCE_OK;
	case 2:
		outTableName = "t_retlist_sub";
		outListName = "subscribedlist_name";
		return SCE_OK;
	case 3:
		outTableName = "t_blocked";
		outListName = "blockedlist_name";
		return SCE_OK;
	case 4:
		outTableName = "t_his_me";
		outListName = "historylist_me_name";
		return SCE_OK;
	case 5:
		outTableName = "t_his_player";
		outListName = "historylist_player_name";
		return SCE_OK;
	case 6:
		outTableName = "t_fof_me";
		outListName = "friendlist_name";
		return SCE_OK;
	default:
		return kErrListParam;
	}
}

static paf::Plugin *s_contactsPlugin = NULL;
static void (*s_selectedCb)(SceInt32, SceInt32, const SceNpId *) = NULL;

static void ContactsListOpenBridge(ContactsListParam *param)
{
	if (param == NULL)
		return;
	s_selectedCb = param->selected;
	if (g_viewCtrl != NULL) {
		paf::Plugin *selfPlugin = paf::Plugin::Find("friendlist_dialog_plugin");
		SceNpFriendListDialogParam dlgParam;
		sce_paf_memset(&dlgParam, 0, sizeof(dlgParam));
		dlgParam.mode = (param->listType == 4)
			? SCE_NP_FRIENDLIST_DIALOG_MODE_PLAYERHISTORY
			: 1;
		g_viewCtrl->Initialize(selfPlugin, s_contactsPlugin, &dlgParam);
		g_viewCtrl->RefreshActiveTab(param->listType == 4 ? 3 : 0);
		g_viewCtrl->RequestCheckNewSubscribed();
	}
}

static ContactsListInterface s_contactsListInterface = {
	ContactsListOpenBridge
};

void ContactsListPluginInit(paf::Plugin *plugin)
{
	s_contactsPlugin = plugin;
	if (plugin != NULL)
		plugin->SetInterface(1, &s_contactsListInterface);
	g_storage = new SceFriendStorage();
	g_profileMgr = new SceFriendFoFProfileManager();
	g_presenceMgr = new SceFriendPresenceMgr();
	g_trophyMgr = new SceFriendTrophyManager();
	if (g_profileMgr != NULL)
		g_profileMgr->Initialize("NPXS10018");
	if (g_trophyMgr != NULL)
		g_trophyMgr->Initialize();
	g_viewCtrl = new FriendListViewController();
}

void ContactsListPluginStart(paf::Plugin *plugin)
{
	(void)plugin;
	if (GetTrophyMgr() != NULL)
		GetTrophyMgr()->RequestMeTrophyInfo();
}

void ContactsListPluginStop(paf::Plugin *plugin)
{
	(void)plugin;
	if (g_viewCtrl != NULL)
		g_viewCtrl->Terminate();
}

void ContactsListPluginExit(paf::Plugin *plugin)
{
	(void)plugin;
	if (g_viewCtrl != NULL) {
		delete g_viewCtrl;
		g_viewCtrl = NULL;
	}
	SceFriendTrophyManager *trophyMgr = g_trophyMgr;
	SceFriendPresenceMgr *presenceMgr = g_presenceMgr;
	SceFriendFoFProfileManager *profileMgr = g_profileMgr;
	SceFriendStorage *storage = g_storage;
	g_trophyMgr = NULL;
	g_presenceMgr = NULL;
	g_profileMgr = NULL;
	g_storage = NULL;
	if (trophyMgr != NULL) {
		trophyMgr->Terminate();
		delete trophyMgr;
	}
	if (presenceMgr != NULL) {
		presenceMgr->Terminate();
		delete presenceMgr;
	}
	if (profileMgr != NULL) {
		profileMgr->Terminate();
		delete profileMgr;
	}
	if (storage != NULL) {
		storage->Close();
		delete storage;
	}
	s_contactsPlugin = NULL;
	s_selectedCb = NULL;
}

} /* namespace fl_dlg */
