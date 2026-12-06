/*
 * SceFriendListDialogPlugin (vs0:sys/external/libcdlg_friendlist.suprx):
 * SceFriendPresenceMgr, timestamp/counter formatting, and SceFriendTrophyManager
 * (0x8102a048..0x8102c17b).
 */
#include <stddef.h>
#include <scetypes.h>
#include <std/stdio.h>
#include <std/string.h>
#include <job/job.h>
#include <common/string_util.h>
#include <rtc/rtc.h>
#include <kernel/processmgr.h>
#include <dbutil/dcn_client.h>
#include <nptrophy_net.h>
#include "fl_common.h"

paf::wstring shellTickText(const paf::rtc::Tick *tick, bool flag);

namespace fl_dlg {

namespace {

static const char kFriendsDbRelPath[] = "/database/friends.db";
static const char kPresenceMgrName[]  = "SceFriendPresenceMgr";
static bool s_friendsDbMounted = false;
static char s_friendsDbMountPoint[16];

class OnlineStatusJob : public paf::job::JobItem {
public:
	OnlineStatusJob(const SceNpId &npId, SceInt32 status)
		: paf::job::JobItem("QueueOnlineStatus", NULL),
		  m_npId(npId),
		  m_status(status) {}

	virtual ~OnlineStatusJob() {}

	virtual int32_t Run()
	{
		if (GetStorage() != NULL && GetStorage()->IsOpened())
			GetStorage()->UpdatePresence(m_npId.handle.data, m_status, "", "");
		return 0;
	}

	virtual void Finish(int32_t result)
	{
		(void)result;
	}

private:
	SceNpId m_npId;
	SceInt32 m_status;
};

class GamePresenceDetailJob : public paf::common::SlotJobItem {
public:
	GamePresenceDetailJob(const SceNpId &npId, const char *title,
			      const char *titleId, const char *statusText)
		: paf::common::SlotJobItem("QueueGamePresenceDetail", NULL),
		  m_npId(npId),
		  m_title(title != NULL ? title : ""),
		  m_titleId(titleId != NULL ? titleId : ""),
		  m_statusText(statusText != NULL ? statusText : "") {}

	virtual ~GamePresenceDetailJob() {}

	virtual int32_t Run()
	{
		if (GetStorage() != NULL && GetStorage()->IsOpened()) {
			GetStorage()->UpdatePresence(m_npId.handle.data, 1,
						     m_title.c_str(), m_titleId.c_str());
		}
		return 0;
	}

private:
	SceNpId m_npId;
	paf::string m_title;
	paf::string m_titleId;
	paf::string m_statusText;
};

class PartyPresenceJob : public paf::common::SlotJobItem {
public:
	PartyPresenceJob(const SceNpId &npId, const char *roomName,
			 SceInt32 roomStatus, SceInt32 roomType)
		: paf::common::SlotJobItem("QueuePartyPresence", NULL),
		  m_npId(npId),
		  m_roomName(roomName != NULL ? roomName : ""),
		  m_roomStatus(roomStatus),
		  m_roomType(roomType) {}

	virtual ~PartyPresenceJob() {}

	virtual int32_t Run()
	{
		if (GetStorage() != NULL && GetStorage()->IsOpened()) {
			GetStorage()->UpdatePartyPresence(m_npId.handle.data, 1,
							  m_roomName.c_str(), m_roomStatus,
							  m_roomType);
		}
		return 0;
	}

private:
	SceNpId m_npId;
	paf::string m_roomName;
	SceInt32 m_roomStatus;
	SceInt32 m_roomType;
};

class TrophyInfoJob : public paf::job::JobItem {
public:
	TrophyInfoJob(const SceNpId &npId, SceInt32 netCtxId, bool isMe)
		: paf::job::JobItem("TrophyInfoJob", NULL),
		  m_npId(npId),
		  m_netCtxId(netCtxId),
		  m_handleId(-1),
		  m_isMe(isMe) {}

	virtual ~TrophyInfoJob() {}

	virtual int32_t Run()
	{
		if (GetStorage() == NULL || !GetStorage()->IsOpened())
			return 0;

		SceInt32 level = 1;
		SceInt32 progress = 0;
		if (m_netCtxId >= 0 && TrophyNetCreateHandle(&m_handleId) == SCE_OK) {
			TrophyNetGetMultiUserInfo(m_netCtxId, m_handleId, &m_npId,
						  &level, &progress);
			TrophyNetDestroyHandle(m_handleId);
			m_handleId = -1;
		}

		if (!m_isMe) {
			GetStorage()->UpdateTrophy(m_npId.handle.data, level, progress,
						   0, 0, 0, 0);
		}
		return 0;
	}

	virtual void Cancel()
	{
		if (m_handleId >= 0)
			TrophyNetAbortHandle(m_handleId);
		paf::job::JobItem::Cancel();
	}

	virtual void Finish(int32_t result)
	{
		(void)result;
	}

private:
	SceNpId m_npId;
	SceInt32 m_netCtxId;
	SceInt32 m_handleId;
	bool m_isMe;
};

} /* namespace */

/* --- Formatting helpers (0x8102a8a4) --- */

paf::wstring FormatFriendTimestamp(SceInt32 month, SceInt32 day,
				   SceInt32 hour, SceInt32 minute)
{
	if (month == 0 && day == 0) {
		paf::rtc::Tick zeroTick = 0;
		return shellTickText(&zeroTick, false);
	}
	wchar_t wbuf[64];
	sce_paf_swprintf(wbuf, sizeof(wbuf) / sizeof(wbuf[0]), L"%d/%d %02d:%02d",
			 static_cast<int>(month), static_cast<int>(day),
			 static_cast<int>(hour), static_cast<int>(minute));
	return paf::wstring(wbuf);
}

paf::wstring FormatSignedCount(SceInt64 count)
{
	wchar_t wbuf[64];
	sce_paf_swprintf(wbuf, sizeof(wbuf) / sizeof(wbuf[0]), L"%lld",
			 static_cast<long long>(count));
	return paf::wstring(wbuf);
}

/* --- AppData mount/unmount helpers for friends.db (0x8102b196 / 0x8102b26e) --- */

SceInt32 MountFriendsDbPath(paf::string &outDbPath)
{
	SceInt32 ret = SCE_OK;
	if (!s_friendsDbMounted) {
		sce_paf_memset(s_friendsDbMountPoint, 0, sizeof(s_friendsDbMountPoint));
		ret = sceAppMgrAppDataMount(101, s_friendsDbMountPoint);
		if (ret < 0 && ret != static_cast<SceInt32>(0x80800003u))
			return ret;
		s_friendsDbMounted = true;
	}
	outDbPath.assign(s_friendsDbMountPoint);
	outDbPath.append(kFriendsDbRelPath);
	return ret;
}

SceInt32 UnmountFriendsDbPath()
{
	if (!s_friendsDbMounted)
		return SCE_OK;
	SceInt32 ret = sceAppMgrUmount(s_friendsDbMountPoint);
	s_friendsDbMounted = false;
	return ret;
}

/* --- SceFriendPresenceMgr --- */

SceFriendPresenceMgr::SceFriendPresenceMgr()
	: m_onlineLock("SceFriendOnlineStatusMutex", 0),
	  m_gameLock("SceFriendGamePresenceDetailMutex", 0),
	  m_partyLock("SceFriendPartyPresenceMutex", 0),
	  m_onlineQueue(NULL),
	  m_gameQueue(NULL),
	  m_partyQueue(NULL),
	  m_mgrName(kPresenceMgrName),
	  m_lastUpdateTime(0),
	  m_inited(false)
{
}

SceFriendPresenceMgr::~SceFriendPresenceMgr()
{
	Terminate();
}

SceInt32 SceFriendPresenceMgr::Initialize()
{
	if (m_inited)
		return kErrPresenceInit;

	paf::job::JobQueue::Option opt;
	m_onlineQueue = new paf::job::JobQueue("QueueOnlineStatus", &opt);
	m_gameQueue = new paf::job::JobQueue("QueueGamePresenceDetail", &opt);
	m_partyQueue = new paf::job::JobQueue("QueuePartyPresence", &opt);
	if (m_onlineQueue == NULL || m_gameQueue == NULL || m_partyQueue == NULL) {
		Terminate();
		return kErrPresenceQueue;
	}

	SceKernelSysClock sysClk;
	sce_paf_memset(&sysClk, 0, sizeof(sysClk));
	if (sceKernelGetProcessTime(&sysClk) == SCE_OK)
		m_lastUpdateTime = sysClk.quad;
	m_inited = true;
	return SCE_OK;
}

void SceFriendPresenceMgr::Terminate()
{
	if (!m_inited)
		return;

	FlushQueues();
	if (m_partyQueue != NULL) {
		delete m_partyQueue;
		m_partyQueue = NULL;
	}
	if (m_gameQueue != NULL) {
		delete m_gameQueue;
		m_gameQueue = NULL;
	}
	if (m_onlineQueue != NULL) {
		delete m_onlineQueue;
		m_onlineQueue = NULL;
	}
	m_inited = false;
}

SceInt32 SceFriendPresenceMgr::EnqueueOnlineStatus(const SceNpId &npId, SceInt32 status)
{
	if (!m_inited || m_onlineQueue == NULL)
		return kErrPresenceState;
	if (npId.handle.data[0] == '\0')
		return kErrPresenceArg;

	m_onlineLock.Lock();
	paf::common::SharedPtr<paf::job::JobItem> item(new OnlineStatusJob(npId, status));
	SceInt32 ret = m_onlineQueue->Enqueue(item);
	m_onlineLock.Unlock();
	return (ret < 0) ? kErrPresenceTerm : SCE_OK;
}

SceInt32 SceFriendPresenceMgr::EnqueueGamePresenceDetail(const SceNpId &npId, const char *title,
							 const char *titleId,
							 const char *statusText)
{
	if (!m_inited || m_gameQueue == NULL)
		return kErrPresenceState;
	if (npId.handle.data[0] == '\0')
		return kErrPresenceArg;

	m_gameLock.Lock();
	paf::common::SharedPtr<paf::job::JobItem> item(
		new GamePresenceDetailJob(npId, title, titleId, statusText));
	SceInt32 ret = m_gameQueue->Enqueue(item);
	m_gameLock.Unlock();
	return ret;
}

SceInt32 SceFriendPresenceMgr::EnqueuePartyPresence(const SceNpId &npId, const char *roomName,
						    SceInt32 roomStatus, SceInt32 roomType)
{
	if (!m_inited || m_partyQueue == NULL)
		return kErrPresenceState;
	if (npId.handle.data[0] == '\0')
		return kErrPresenceArg;

	m_partyLock.Lock();
	paf::common::SharedPtr<paf::job::JobItem> item(
		new PartyPresenceJob(npId, roomName, roomStatus, roomType));
	SceInt32 ret = m_partyQueue->Enqueue(item);
	m_partyLock.Unlock();
	return ret;
}

void SceFriendPresenceMgr::FlushQueues()
{
	if (m_onlineQueue != NULL)
		m_onlineQueue->CancelAllItems();
	if (m_gameQueue != NULL)
		m_gameQueue->CancelAllItems();
	if (m_partyQueue != NULL)
		m_partyQueue->CancelAllItems();
}

/* --- SceFriendTrophyManager --- */

SceFriendTrophyManager::SceFriendTrophyManager()
	: m_mgrLock("SceFriendTrophyManagerMutex", 0),
	  m_resumeLock("SceFriendResumeNotificationLock", 0),
	  m_trophyQueue(NULL),
	  m_netCtxId(-1),
	  m_npEnvValid(false),
	  m_inited(false)
{
}

SceFriendTrophyManager::~SceFriendTrophyManager()
{
	Terminate();
}

SceInt32 SceFriendTrophyManager::Initialize()
{
	if (m_inited)
		return SCE_OK;

	paf::job::JobQueue::Option opt;
	m_trophyQueue = new paf::job::JobQueue("SceFriendTrophyInfoQueue", &opt);
	if (m_trophyQueue == NULL)
		return kErrListInit;

	TrophyClientInit(NULL);
	if (TrophyNetInit(NULL) == SCE_OK) {
		TrophyNetCreateContext(&m_netCtxId);
		TrophyNetCheckNpEnv(&m_npEnvValid);
	}

	(void)kFriendsDbRelPath;
	dbutil::DCNClient::InitParam dcnParam;
	sce_paf_memset(&dcnParam, 0, sizeof(dcnParam));
	dbutil::DCNClient::Initialize(&dcnParam);
	m_meInfo.onlineId = "SceFriendTrophyManagerMeInfo";
	m_inited = true;
	return SCE_OK;
}

void SceFriendTrophyManager::Terminate()
{
	if (!m_inited)
		return;

	m_mgrLock.Lock();
	if (m_trophyQueue != NULL) {
		m_trophyQueue->CancelAllItems();
		delete m_trophyQueue;
		m_trophyQueue = NULL;
	}
	if (m_netCtxId >= 0) {
		TrophyNetDestroyContext(m_netCtxId);
		m_netCtxId = -1;
	}
	TrophyNetTerm();
	TrophyClientTerm();
	dbutil::DCNClient::Finalize(false);
	m_inited = false;
	m_mgrLock.Unlock();
}

SceInt32 SceFriendTrophyManager::RequestMeTrophyInfo()
{
	if (!m_inited || m_trophyQueue == NULL)
		return kErrListParam;

	m_mgrLock.Lock();
	paf::common::SharedPtr<paf::job::JobItem> item(
		new TrophyInfoJob(m_meInfo.npId, m_netCtxId, true));
	SceInt32 ret = m_trophyQueue->Enqueue(item);
	m_mgrLock.Unlock();
	return ret;
}

SceInt32 SceFriendTrophyManager::RequestFriendTrophyInfo(const SceNpId &npId)
{
	if (!m_inited || m_trophyQueue == NULL)
		return kErrListParam;

	m_mgrLock.Lock();
	paf::common::SharedPtr<paf::job::JobItem> item(
		new TrophyInfoJob(npId, m_netCtxId, false));
	SceInt32 ret = m_trophyQueue->Enqueue(item);
	m_mgrLock.Unlock();
	return ret;
}

SceInt32 SceFriendTrophyManager::NotifyResume()
{
	m_resumeLock.Lock();
	if (!m_inited) {
		m_resumeLock.Unlock();
		return kErrTrophyResume;
	}
	m_resumeLock.Unlock();
	return RequestMeTrophyInfo();
}

} /* namespace fl_dlg */
