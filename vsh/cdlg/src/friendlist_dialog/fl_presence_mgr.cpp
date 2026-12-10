/*
 * SceFriendListDialogPlugin (vs0:sys/external/libcdlg_friendlist.suprx):
 * Presence, activity, and party IMPS observers (0x8102a048..0x8102a774).
 */
#include <stddef.h>
#include <scetypes.h>
#include <std/stdio.h>
#include <std/string.h>
#include <job/job.h>
#include <thread/thread.h>
#include <timer/timer.h>
#include <timer/timerlistener.h>
#include <timer/timerlistenerlist.h>
#include <common/string_util.h>
#include <rtc/rtc.h>
#include <datetime/datetime.h>
#include <versatileparam/idparam.h>
#include <rtc.h>
#include <framework.h>
#include <common/main_thread_call_list.h>
#include <kernel/processmgr.h>
#include <dbutil/dcn_client.h>
#include <nptrophy_net.h>
#include <np/impsutility/np_imps_utility.h>
#include "fl_common.h"

namespace fl_dlg {

namespace {

static const SceInt32 kErrPresenceObsInvalid = static_cast<SceInt32>(0x80101C60u);
static const SceInt32 kErrPresenceObsFull    = static_cast<SceInt32>(0x80101C61u);
static const SceInt32 kErrPresenceObsMissing = static_cast<SceInt32>(0x80101C62u);
static const SceInt32 kErrActivityObsInvalid = static_cast<SceInt32>(0x80101C70u);
static const SceInt32 kErrActivityObsFull    = static_cast<SceInt32>(0x80101C71u);
static const SceInt32 kErrActivityObsMissing = static_cast<SceInt32>(0x80101C72u);

static SceUInt32 s_impsState = 0;

/* --- Me Presence / Activity / Party IMPS observers (0x8102a048..0x8102a774) --- */

struct MePresenceObserverSlot {
	MePresenceObserverSlot() : id(-1), callback(NULL), userdata(NULL) {}

	SceInt32 id;
	MePresenceObserverCb callback;
	void *userdata;
};

struct MeActivityObserverSlot {
	MeActivityObserverSlot() : id(-1), callback(NULL), userdata(NULL) {}

	SceInt32 id;
	MeActivityObserverCb callback;
	void *userdata;
};

struct PartyPresenceInfo {
	SceUInt32 words[115];
};
typedef char PartyPresenceInfoSize[sizeof(PartyPresenceInfo) == 460 ? 1 : -1];

typedef void (*PartyPresenceObserverCb)(const PartyPresenceInfo *info, void *userdata);

static paf::thread::Mutex s_onlineStatusMutex("SceFriendOnlineStatusMutex", 0);
static MePresenceObserverSlot s_onlineObservers[2];
static SceInt32 s_meOnlineStatus = 0;
static SceInt32 s_onlineObserverCount = 0;

static paf::thread::Mutex s_gamePresenceMutex("SceFriendGamePresenceDetailMutex", 0);
static MeActivityObserverSlot s_activityObservers[2];
static MeActivityInfo s_meActivityInfo;
static SceInt32 s_activityObserverCount = 0;

static paf::thread::Mutex s_partyPresenceMutex("SceFriendPartyPresenceMutex", 0);
static PartyPresenceInfo s_partyPresenceInfo;
static PartyPresenceObserverCb s_partyObserverCb = NULL;
static void *s_partyObserverUserdata = NULL;

/* 0x8102a314 */
static void PollImpsCallback(void *userdata)
{
	(void)userdata;
	s_impsState = 6;
	sceNpImpsUtilityCheckCallback();
}

/* 0x8102a328 */
static void DispatchOnlineStatus(void *userdata)
{
	(void)userdata;
	s_onlineStatusMutex.Lock();
	for (int i = 0; i < 2; ++i) {
		if (s_onlineObservers[i].callback != NULL)
			s_onlineObservers[i].callback(s_meOnlineStatus, s_onlineObservers[i].userdata);
	}
	s_onlineStatusMutex.Unlock();
}

/* 0x8102a542 */
static void OnMeOnlineStatusChanged(int status, void *arg)
{
	(void)arg;
	s_onlineStatusMutex.Lock();
	s_meOnlineStatus = status;
	paf::thread::CallQueue::main_thread_callqueue.Enqueue(
		"QueueOnlineStatus", DispatchOnlineStatus, NULL);
	s_onlineStatusMutex.Unlock();
}

/* 0x8102a586 */
static void DispatchGamePresenceDetail(void *userdata)
{
	(void)userdata;
	s_gamePresenceMutex.Lock();
	for (int i = 0; i < 2; ++i) {
		if (s_activityObservers[i].callback != NULL) {
			s_activityObservers[i].callback(&s_meActivityInfo,
							s_activityObservers[i].userdata);
		}
	}
	s_gamePresenceMutex.Unlock();
}

/* 0x8102a5ce */
static void OnMeGamePresenceDetailChanged(const void *message, void *arg)
{
	(void)arg;
	s_gamePresenceMutex.Lock();
	s_meActivityInfo = *static_cast<const MeActivityInfo *>(message);
	paf::thread::CallQueue::main_thread_callqueue.Enqueue(
		"QueueGamePresenceDetail", DispatchGamePresenceDetail, NULL);
	s_gamePresenceMutex.Unlock();
}

/* 0x8102a626 */
static void DispatchPartyPresence(void *userdata)
{
	(void)userdata;
	s_partyPresenceMutex.Lock();
	if (s_partyObserverCb != NULL)
		s_partyObserverCb(&s_partyPresenceInfo, s_partyObserverUserdata);
	s_partyPresenceMutex.Unlock();
}

/* 0x8102a660 */
static void OnPartyPresenceChanged(const void *message, void *arg)
{
	s_partyPresenceMutex.Lock();
	s_partyPresenceInfo = *static_cast<const PartyPresenceInfo *>(message);
	paf::thread::CallQueue::main_thread_callqueue.Enqueue(
		"QueuePartyPresence", DispatchPartyPresence, arg);
	s_partyPresenceMutex.Unlock();
}

/* 0x8102a4b2 */

} /* namespace */

SceInt32 InitImpsPresence(SceInt32 memoryType)
{
	if (s_impsState >= 1)
		return SCE_OK;
	SceNpImpsUtilityInitParam param;
	sce_paf_memset(&param, 0, sizeof(param));
	param.alloc = sce_paf_malloc;
	param.free = sce_paf_free;
	param.memoryType = memoryType;
	SceInt32 ret = sceNpImpsUtilityInit(&param);
	if (ret == SCE_OK)
		s_impsState = 1;
	return ret;
}

/* 0x8102a396 */
SceInt32 TermImpsPresence()
{
	if (s_impsState < 1)
		return SCE_OK;
	SceInt32 ret = sceNpImpsUtilityTerm();
	if (ret == SCE_OK)
		s_impsState = 0;
	return ret;
}

/* 0x8102a4f8 */

void UnregisterImpsObserver()
{
	if (s_impsState <= 4) {
		if (s_impsState <= 2)
			return;
	} else {
		paf::common::MainThreadCallList::Unregister(PollImpsCallback, NULL);
		s_impsState = 4;
	}
	if (sceNpImpsUtilityUnregisterObserver() == SCE_OK)
		s_impsState = 2;
}

/* --- Presence / Activity / IMPS observer registration (0x8102a048..0x8102a4b2) --- */

/* 0x8102a048 */
SceInt32 RegisterMePresenceObserver(SceInt32 *outStatus, MePresenceObserverCb cb, void *userdata)
{
	s_onlineStatusMutex.Lock();
	if (cb == NULL) {
		s_onlineStatusMutex.Unlock();
		return kErrPresenceObsInvalid;
	}
	if (s_onlineObserverCount == 2) {
		s_onlineStatusMutex.Unlock();
		return kErrPresenceObsFull;
	}
	SceInt32 foundIdx = -1;
	for (SceInt32 i = 0; i < 2; ++i) {
		if (s_onlineObservers[i].id != i && s_onlineObservers[i].id == -1) {
			s_onlineObservers[i].id = i;
			s_onlineObservers[i].callback = cb;
			s_onlineObservers[i].userdata = userdata;
			++s_onlineObserverCount;
			*outStatus = s_meOnlineStatus;
			foundIdx = i;
			break;
		}
	}
	SceInt32 ret = s_onlineObservers[foundIdx].id;
	s_onlineStatusMutex.Unlock();
	return ret;
}

/* 0x8102a112 */
SceInt32 UnregisterMePresenceObserver(SceInt32 handle)
{
	s_onlineStatusMutex.Lock();
	if (handle < 0 || handle > 1) {
		s_onlineStatusMutex.Unlock();
		return kErrPresenceObsInvalid;
	}
	for (SceInt32 i = 0; i < 2; ++i) {
		if (s_onlineObservers[i].id != -1 && s_onlineObservers[i].id == handle) {
			s_onlineObservers[i].id = -1;
			s_onlineObservers[i].callback = NULL;
			s_onlineObservers[i].userdata = NULL;
			--s_onlineObserverCount;
			s_onlineStatusMutex.Unlock();
			return SCE_OK;
		}
	}
	s_onlineStatusMutex.Unlock();
	return kErrPresenceObsMissing;
}

/* 0x8102a1a2 */
SceInt32 RegisterMeActivityObserver(MeActivityInfo *outActivity, MeActivityObserverCb cb,
				    void *userdata)
{
	s_gamePresenceMutex.Lock();
	if (cb == NULL) {
		s_gamePresenceMutex.Unlock();
		return kErrActivityObsInvalid;
	}
	if (s_activityObserverCount == 2) {
		s_gamePresenceMutex.Unlock();
		return kErrActivityObsFull;
	}
	SceInt32 foundIdx = -1;
	for (SceInt32 i = 0; i < 2; ++i) {
		if (s_activityObservers[i].id != i && s_activityObservers[i].id == -1) {
			s_activityObservers[i].id = i;
			s_activityObservers[i].callback = cb;
			s_activityObservers[i].userdata = userdata;
			++s_activityObserverCount;
			*outActivity = s_meActivityInfo;
			foundIdx = i;
			break;
		}
	}
	SceInt32 ret = s_activityObservers[foundIdx].id;
	s_gamePresenceMutex.Unlock();
	return ret;
}

/* 0x8102a282 */
SceInt32 UnregisterMeActivityObserver(SceInt32 handle)
{
	s_gamePresenceMutex.Lock();
	if (handle < 0 || handle > 1) {
		s_gamePresenceMutex.Unlock();
		return kErrActivityObsInvalid;
	}
	for (SceInt32 i = 0; i < 2; ++i) {
		if (s_activityObservers[i].id != -1 && s_activityObservers[i].id == handle) {
			s_activityObservers[i].id = -1;
			s_activityObservers[i].callback = NULL;
			s_activityObservers[i].userdata = NULL;
			--s_activityObserverCount;
			s_gamePresenceMutex.Unlock();
			return SCE_OK;
		}
	}
	s_gamePresenceMutex.Unlock();
	return kErrActivityObsMissing;
}

/* 0x8102a3c2 */
SceInt32 RegisterImpsPresenceObserver()
{
	SceInt32 ret = SCE_OK;
	if (s_impsState < 3) {
		NpImpsUtilityIpcCallbacks cbs;
		sce_paf_memset(&cbs, 0, sizeof(cbs));
		cbs.friendOnlineStatus = StorageOnFriendOnlineStatus;
		cbs.platformFriendGamePresenceDetail = StorageOnPlatformFriendGamePresence;
		cbs.friendPartyPresence = StorageOnFriendPartyPresence;
		cbs.myOnlineStatus = OnMeOnlineStatusChanged;
		sce_paf_memset(&s_meActivityInfo, 0, sizeof(s_meActivityInfo));
		cbs.myGamePresenceDetail = OnMeGamePresenceDetailChanged;
		cbs.myPartyPresence = OnPartyPresenceChanged;
		sce_paf_memset(&s_partyPresenceInfo, 0, sizeof(s_partyPresenceInfo));
		cbs.friendList = StorageOnFriendListEvent;
		ret = sceNpImpsUtilityRegisterObserver(&cbs);
		if (ret == SCE_OK)
			s_impsState = 3;
	}
	if (ret >= 0 && s_impsState < 5) {
		paf::common::MainThreadCallList::Register(PollImpsCallback, NULL);
		s_impsState = 5;
	}
	return ret;
}

} /* namespace fl_dlg */
