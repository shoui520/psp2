/*
 * np_imps_util_mpstate.cpp: SceNpImpsUtil per-process HSM ("SceNpImpsUtilMPState"),
 *                           initial event snapshot replay, and IPC method handlers
 *                           (0x812F4C44..0x812F7FCF, 0x81438ECC..0x8143D91F).
 */
#include <stddef.h>
#include <std/new>
#include <std/string.h>
#include <scetypes.h>
#include <kernel.h>
#include <libkernel/libkernel.h>
#include <common/shared_ptr.h>
#include <job/job.h>
#include "np_imps_util.h"
#include "np_imps_core.h"
#include "../../../np_friend_importer_internal.h"

/* External shell / NP / AppMgr bridges */
extern "C" {
extern int sceAppMgrGetStatusByAppId(int appId, void *appStatus);
extern int vshKernelGetCompiledSdkVersionByPid(SceUID processId, SceUInt32 *outSdkVersion);
extern int sceNpGetPlatformType(const SceNpId *npId);
extern int SceNpCommon_256670D6(SceNpId *npId, int platformType);
extern int SceNpCommon_E426FEE8(const SceNpCommunicationId *commId, char *outStr, SceSize maxLen);
extern int SceNpManager_9554802B(const char *tag, const char *detail, const char *extra);
}

/* SceNpManager / SceNpCommonPs4 / Shell job-queue bridges */
extern int npAccountIsSignedIn(void);							/* 0x81326D30 */
extern int npPushNotifyAppOnline(int appId);						/* 0x813B9D0C */
extern void npPushNotifyAppExit(void);							/* 0x813B9D1A */
extern int npPushNotifySignedOut(void);							/* 0x813B9D22 */

/* NpFriendStorage play session log bridges (vsh/app/shell/np_friend_list.cpp) */
struct NpFriendSessionLogEntry;
struct NpFriendPlayerSessionLogEntry;
extern int npFriendSessionLogAdd(const paf::rtc::Tick *date, const SceNpId *npId,
				 const SceNpCommunicationId *commId, const char *description,
				 SceUID processId);
extern int npFriendSessionLogGetCount(int queryKind, const SceNpCommunicationId *commId,
				      unsigned int *outCount);
extern int npFriendSessionLogGetList(int queryKind, const SceNpCommunicationId *commId,
				     unsigned int startIndex, NpFriendSessionLogEntry *outEntries,
				     unsigned int maxCount, unsigned int *outCount);
extern int npFriendSessionLogDelete(SceInt64 logId);
extern int npFriendSessionLogDeleteAll(void);
extern int npFriendPlayerSessionLogGetCount(const char *onlineId, unsigned int *outCount);
extern int npFriendPlayerSessionLogGet(const char *onlineId, unsigned int index,
				       NpFriendPlayerSessionLogEntry *outEntry);

/* AppMgr status struct layout used by ProcessHsm constructor (128 bytes) */
struct NpImpsUtilAppStatus {
	SceUInt32 headerWords[3];
	char titleId[10];
	char remainder[106];
};

/* ============================================================================
 * Asynchronous "SceNpImpsUtlSetGameTitle" job item (0x812F75F8, 0x8143CEE8)
 * ============================================================================ */

class NpImpsUtilSetGameTitleJob : public paf::job::JobItem {
public:
	NpImpsUtilSetGameTitleJob(int appId)
		: paf::job::JobItem("SceNpImpsUtlSetGameTitle", NULL),
		  m_appId(appId)
	{
	}

	virtual ~NpImpsUtilSetGameTitleJob() {}

	virtual int Run()
	{
		npImpsSvcSetGameTitle(m_appId);
		return 0;
	}

	virtual void Finish(int result)
	{
		(void)result;
	}

private:
	int m_appId;
};

/* ============================================================================
 * Per-process HSM framework and concrete state/action/guard/choice classes
 * (0x812E7638..0x812E9F98, 0x81426AE8..0x8142E6A0)
 * ============================================================================ */

template <class Derived>
class NpImpsSingleton {
public:
	virtual ~NpImpsSingleton() {}

	static Derived *GetInstance()
	{
		static Derived instance;
		return &instance;
	}
};

class NpImpsProcessHsm;
class NpImpsHsmState;

/* HSM event key (16 bytes, vtable 0x8152A900) */
class NpImpsHsmEvent {
public:
	explicit NpImpsHsmEvent(int id)
		: m_eventId(id), m_userArg(0), m_userSize(0)
	{
	}

	virtual ~NpImpsHsmEvent() {}

	bool operator<(const NpImpsHsmEvent &rhs) const
	{
		return m_eventId < rhs.m_eventId;
	}

	int m_eventId;
	int m_userArg;
	int m_userSize;
};

/* HSM transition action base (4 bytes, vtable 0x8152AE7C) */
class NpImpsHsmAction {
public:
	virtual ~NpImpsHsmAction() {}
	virtual void Execute(NpImpsProcessHsm *ctx) = 0;
};

/* HSM transition guard base (4 bytes, vtable 0x8152AFC0) */
class NpImpsHsmGuard {
public:
	virtual ~NpImpsHsmGuard() {}
	virtual bool Check(NpImpsProcessHsm *ctx) = 0;
};

/* HSM choice branch base (8 bytes, vtable 0x8152B0B8) */
class NpImpsHsmChoiceBranch {
public:
	NpImpsHsmChoiceBranch() : m_branchAction(NULL) {}
	virtual NpImpsHsmState *Select(NpImpsProcessHsm *ctx) = 0;
	virtual ~NpImpsHsmChoiceBranch() {}

	NpImpsHsmAction *m_branchAction;
};

/* HSM choice node base (48 bytes, vtable 0x8152B044) */
class NpImpsHsmChoice {
public:
	explicit NpImpsHsmChoice(const char *name)
	{
		sce_paf_memset(m_name, 0, sizeof(m_name));
		sce_paf_strncpy(m_name, name, sizeof(m_name));
		m_name[sizeof(m_name) - 1] = '\0';
	}

	virtual ~NpImpsHsmChoice() {}
	virtual void Lock(NpImpsProcessHsm *ctx) { (void)ctx; }
	virtual void Unlock(NpImpsProcessHsm *ctx) { (void)ctx; }

	void AddBranch(NpImpsHsmChoiceBranch *branch)
	{
		m_branches.push_back(branch);
	}

	NpImpsHsmState *Evaluate(NpImpsProcessHsm *ctx)
	{
		for (NpImpsList<NpImpsHsmChoiceBranch *, NpImpsUtilAlloc>::iterator it = m_branches.begin();
		     it != m_branches.end(); ++it) {
			NpImpsHsmState *target = (*it)->Select(ctx);
			if (target != NULL)
				return target;
		}
		return NULL;
	}

	char m_name[32];
	NpImpsList<NpImpsHsmChoiceBranch *, NpImpsUtilAlloc> m_branches;
};

/* HSM state base (112 bytes, vtable 0x8152A958) */
class NpImpsHsmState {
public:
	__attribute__((noinline)) explicit NpImpsHsmState(const char *name)
		: m_initialState(NULL),
		  m_initialAction(NULL),
		  m_initialGuard(NULL)
	{
		sce_paf_memset(m_name, 0, sizeof(m_name));
		sce_paf_strncpy(m_name, name, sizeof(m_name));
		m_name[sizeof(m_name) - 1] = '\0';
	}

	virtual ~NpImpsHsmState() {}

	virtual void OnEntry(NpImpsProcessHsm *ctx) { (void)ctx; }
	virtual void OnDo(NpImpsProcessHsm *ctx) { (void)ctx; }
	virtual void OnExit(NpImpsProcessHsm *ctx) { (void)ctx; }

	void SetParent(NpImpsHsmState *parent) { m_parent = parent; }
	void SetInitialTransition(NpImpsHsmState *target, NpImpsHsmAction *action,
				  NpImpsHsmGuard *guard)
	{
		m_initialState = target;
		m_initialAction = action;
		m_initialGuard = guard;
	}

	NpImpsHsmState *m_parent;
	NpImpsMap<NpImpsHsmEvent, void *, NpImpsUtilAlloc> m_transitions;
	NpImpsMap<NpImpsHsmEvent, void *, NpImpsUtilAlloc> m_internalActions;
	NpImpsMap<NpImpsHsmEvent, void *, NpImpsUtilAlloc> m_actions;
	NpImpsMap<NpImpsHsmEvent, void *, NpImpsUtilAlloc> m_guards;
	NpImpsMap<NpImpsHsmEvent, void *, NpImpsUtilAlloc> m_choices;
	char m_name[32];
	NpImpsHsmState *m_initialState;
	NpImpsHsmAction *m_initialAction;
	NpImpsHsmGuard *m_initialGuard;
};

/* CRTP HSM engine base (aligned at +8 inside NpImpsProcessHsm, dsize=44) */
template <class Owner>
class NpImpsHsm {
public:
	explicit NpImpsHsm(NpImpsHsmState *initialState)
		: m_currentState(initialState),
		  m_hsmMutex("SceNpImpsUtilityHsmRMtx", 0)
	{
	}

	void AddTransition(NpImpsHsmState *from, const NpImpsHsmEvent &evt,
			   NpImpsHsmState *to, NpImpsHsmAction *action,
			   NpImpsHsmGuard *guard);
	void AddChoiceTransition(NpImpsHsmState *from, const NpImpsHsmEvent &evt,
				 NpImpsHsmChoice *choice, NpImpsHsmAction *action,
				 NpImpsHsmGuard *guard);
	void TransitionTo(NpImpsHsmState *target, NpImpsHsmState *from = NULL);
	void DispatchEvent(const NpImpsHsmEvent &evt, int errorCode);

	NpImpsHsmState *m_currentState;
	paf::thread::RMutex m_hsmMutex;
	int m_lastErrorCode;
};

enum NpImpsPendingGamePresenceOp {
	NP_IMPS_PENDING_PRESENCE_NONE	= 0,
	NP_IMPS_PENDING_PRESENCE_SET	= 1,
	NP_IMPS_PENDING_PRESENCE_CLEAR	= 2
};

/* Per-process service state lock holder (48 bytes, vtable 0x8152A930) */
class NpImpsServiceStateHolder {
public:
	NpImpsServiceStateHolder()
		: m_mutex("SceNpServiceStateMutex", 0),
		  m_state(0)
	{
	}
	virtual ~NpImpsServiceStateHolder() {}

	paf::thread::RMutex m_mutex;
	int m_state;
};

/* Per-process Online SceNpImpsSvc listener holder (64 bytes, vtable 0x8152A910) */
class NpImpsOnlineListener {
public:
	explicit NpImpsOnlineListener(NpImpsProcessHsm *owner);
	virtual ~NpImpsOnlineListener() {}

	NpImpsSvcListenerCallbacks m_callbacks;
	NpImpsProcessHsm *m_owner;
	SceUInt32 m_listenerId;
};

/* Per-process SignedIn SceNpImpsSvc listener holder (64 bytes, vtable 0x8152A920) */
class NpImpsSignedInListener {
public:
	inline __attribute__((always_inline)) explicit NpImpsSignedInListener(NpImpsProcessHsm *owner);
	virtual ~NpImpsSignedInListener() {}

	NpImpsSvcListenerCallbacks m_callbacks;
	NpImpsProcessHsm *m_owner;
	SceUInt32 m_listenerId;
};

class NpImpsProcessHsm : public NpImpsHsm<NpImpsProcessHsm> {
public:
	NpImpsProcessHsm(SceUID processId, int appId, NpImpsUtilMpState *owner);
	virtual ~NpImpsProcessHsm();

	SceUID GetProcessId() const { return m_processId; }
	int GetAppId() const { return m_appId; }
	inline __attribute__((always_inline)) bool IsEnded() const;

	void DispatchEvent(int eventId, int errorCode)
	{
		NpImpsHsmEvent evt(eventId);
		NpImpsHsm<NpImpsProcessHsm>::DispatchEvent(evt, errorCode);
	}
	int GetServiceState(SceUInt8 rawMode);
	void QueueSetGamePresence(const NpImpsGamePresenceInput *input);
	void QueueClearGamePresence();

	void LockState() { m_hsmMutex.Lock(); }
	void UnlockState() { m_hsmMutex.Unlock(); }

	/* Per-process SceNpImpsSvc listener callbacks (0x812F6CE4..0x812F758F) */
	static void OnSignedInMyOnlineStatus(int status, void *userArg);
	static void OnSignedInFriendList(int eventType, const SceNpId *npIds,
					 NpImpsCacheFriendPtr **handles, SceSize count,
					 void *userArg);
	static void OnSignedInBlockList(int eventType, const SceNpId *npIds, SceSize count,
					void *userArg);
	static void OnSignedInFriendRemoved(const SceNpId *npIds, SceSize count, void *userArg);
	static void OnSignedInFriendRequestRemoved(const SceNpId *npIds, SceSize count,
						   void *userArg);
	static void OnSignedInMyPresence(int eventType, const NpImpsSvcPresenceSnapshot *curSnap,
					 const NpImpsSvcPresenceSnapshot *prevSnap, void *userArg);

	static void OnOnlineFriendPresence(int eventType, NpImpsCacheFriendPtr *handle,
					   const SceNpId *npId,
					   const NpImpsSvcPresenceSnapshot *curSnap,
					   const NpImpsSvcPresenceSnapshot *prevSnap,
					   SceUInt32 diffMask, void *userArg);
	static void OnOnlinePlatformFriendPresence(int eventType, NpImpsCacheFriendPtr *handle,
						   const SceNpId *npId,
						   const NpImpsSvcPresenceSnapshot *curSnap,
						   const NpImpsSvcPresenceSnapshot *prevSnap,
						   SceUInt32 diffMask, int platform, void *userArg);
	static void OnOnlineFriendContext(int eventType, NpImpsCacheFriendPtr *handle,
					  const SceNpId *npId, int contextState,
					  void *extra, void *userArg);
	static void OnOnlineInGameDataMessage(int eventType, const SceNpId *senderNpId,
					      const NpImpsSvcInGameDataPayload *payload,
					      void *userArg);

	/* Leaf actions called by concrete HSM states/actions/guards (0x812F7590..0x812F7BC9) */
	void NotifyServiceStateSignedOut();
	void NotifyServiceStateSignedIn();
	void NotifyServiceStateOnline();
	void SetLocalServiceState(int serviceState);
	void SetActiveProcess();
	void EnqueueSetGameTitleJob();
	void ClearGameTitle();
	bool IsFriendsApp() const;
	void RegisterOnlineListener();
	void UnregisterOnlineListener();
	void RegisterSignedInListener();
	void UnregisterSignedInListener();
	void ResetFriendPresenceToOffline();
	void ClearGameEventQueue();
	void PostQueueRecoveredEvent();
	void SendEmptyListSnapshots();
	bool IsBigAppGame() const;
	bool HasActiveCommId() const;
	bool IsGlobalStateOnline() const;
	void FlushPendingGamePresence();
	void CompletePendingEnterOnlineSuccess();
	void DisconnectCoreProcess();
	void CompletePendingEnterOnlineResult();
	void NotifyPushOnline();
	void NotifyPushAppExitIfOnline();
	void NotifyPushSignedOut();

private:
	void BuildTransitions();
	void EnterInitialState();

	SceUID m_processId;
	int m_appId;
	char m_titleId[10];
	NpImpsServiceStateHolder m_serviceStateHolder;
	NpImpsUtilMpState *m_owner;
	int m_cachedOnlineState;
	SceUInt32 m_stateFlags;
	NpImpsOnlineListener m_onlineListener;
	NpImpsSignedInListener m_signedInListener;
	int m_pendingPresenceOp;
	NpImpsGamePresenceInput m_pendingGamePresence;
};

/* ============================================================================
 * Concrete HSM States, Actions, Guards, and Choices (0x814271EC..0x8142E6A0)
 * ============================================================================ */

class HsmStateStart
	: public NpImpsHsmState, public NpImpsSingleton<HsmStateStart> {
public:
	HsmStateStart() : NpImpsHsmState("Start") {}
};

class HsmStateEnd
	: public NpImpsHsmState, public NpImpsSingleton<HsmStateEnd> {
public:
	HsmStateEnd() : NpImpsHsmState("End") {}
};

class HsmStateProcessRunning
	: public NpImpsHsmState, public NpImpsSingleton<HsmStateProcessRunning> {
public:
	HsmStateProcessRunning() : NpImpsHsmState("ProcessRunning") {}
	virtual void OnExit(NpImpsProcessHsm *ctx)
	{
		if (ctx->IsFriendsApp())
			npImpsUtilHandleClearPartyPresence(NULL);
	}
};

class HsmStateBigAppGame
	: public NpImpsHsmState, public NpImpsSingleton<HsmStateBigAppGame> {
public:
	HsmStateBigAppGame() : NpImpsHsmState("BigAppGame") {}
	virtual void OnEntry(NpImpsProcessHsm *ctx)
	{
		ctx->SetActiveProcess();
		ctx->EnqueueSetGameTitleJob();
	}
	virtual void OnExit(NpImpsProcessHsm *ctx)
	{
		ctx->ClearGameTitle();
	}
};

class HsmStateSignedOut
	: public NpImpsHsmState, public NpImpsSingleton<HsmStateSignedOut> {
public:
	HsmStateSignedOut() : NpImpsHsmState("SignedOut") {}
	virtual void OnEntry(NpImpsProcessHsm *ctx)
	{
		ctx->SetLocalServiceState(NP_IMPS_SVC_STATE_SIGNED_OUT);
		ctx->NotifyServiceStateSignedOut();
	}
};

class HsmStateSignedIn
	: public NpImpsHsmState, public NpImpsSingleton<HsmStateSignedIn> {
public:
	HsmStateSignedIn() : NpImpsHsmState("SignedIn") {}
	virtual void OnEntry(NpImpsProcessHsm *ctx)
	{
		ctx->SetLocalServiceState(NP_IMPS_SVC_STATE_SIGNED_IN);
		ctx->NotifyServiceStateSignedIn();
		ctx->RegisterSignedInListener();
		ctx->ResetFriendPresenceToOffline();
	}
	virtual void OnExit(NpImpsProcessHsm *ctx)
	{
		ctx->UnregisterSignedInListener();
		ctx->SendEmptyListSnapshots();
		ctx->NotifyPushSignedOut();
	}
};

class HsmStateEnteringOnline
	: public NpImpsHsmState, public NpImpsSingleton<HsmStateEnteringOnline> {
public:
	HsmStateEnteringOnline() : NpImpsHsmState("EnteringOnline") {}
};

class HsmStatePseudoSignedIn
	: public NpImpsHsmState, public NpImpsSingleton<HsmStatePseudoSignedIn> {
public:
	HsmStatePseudoSignedIn() : NpImpsHsmState("PseudoSignedIn") {}
};

class HsmStateIpcQueueRecovering
	: public NpImpsHsmState, public NpImpsSingleton<HsmStateIpcQueueRecovering> {
public:
	HsmStateIpcQueueRecovering() : NpImpsHsmState("IpcQueueRecovering") {}
	virtual void OnEntry(NpImpsProcessHsm *ctx)
	{
		ctx->UnregisterSignedInListener();
		ctx->ClearGameEventQueue();
		ctx->PostQueueRecoveredEvent();
	}
	virtual void OnExit(NpImpsProcessHsm *ctx)
	{
		ctx->SendEmptyListSnapshots();
		ctx->RegisterSignedInListener();
		ctx->ResetFriendPresenceToOffline();
	}
};

class HsmStateOnline
	: public NpImpsHsmState, public NpImpsSingleton<HsmStateOnline> {
public:
	HsmStateOnline() : NpImpsHsmState("Online") {}
	virtual void OnEntry(NpImpsProcessHsm *ctx)
	{
		ctx->SetLocalServiceState(NP_IMPS_SVC_STATE_ONLINE);
		ctx->NotifyServiceStateOnline();
		ctx->RegisterOnlineListener();
		ctx->FlushPendingGamePresence();
		ctx->CompletePendingEnterOnlineResult();
	}
	virtual void OnExit(NpImpsProcessHsm *ctx)
	{
		ctx->DisconnectCoreProcess();
		ctx->SetLocalServiceState(NP_IMPS_SVC_STATE_SIGNED_IN);
		ctx->NotifyServiceStateSignedIn();
		ctx->UnregisterOnlineListener();
		ctx->ResetFriendPresenceToOffline();
	}
};

class HsmStateNpCommIdSet
	: public NpImpsHsmState, public NpImpsSingleton<HsmStateNpCommIdSet> {
public:
	HsmStateNpCommIdSet() : NpImpsHsmState("NpCommIdSet") {}
	virtual void OnEntry(NpImpsProcessHsm *ctx)
	{
		(void)ctx;
		npImpsSvcPublishMyPresence();
	}
	virtual void OnExit(NpImpsProcessHsm *ctx)
	{
		(void)ctx;
		npImpsSvcRepublishMyPresenceWithoutCommId();
	}
};

class HsmStateNotBigAppGame
	: public NpImpsHsmState, public NpImpsSingleton<HsmStateNotBigAppGame> {
public:
	HsmStateNotBigAppGame() : NpImpsHsmState("NotBigAppGame") {}
};

class HsmStateSignedOutButNotBigAppGame
	: public NpImpsHsmState, public NpImpsSingleton<HsmStateSignedOutButNotBigAppGame> {
public:
	HsmStateSignedOutButNotBigAppGame() : NpImpsHsmState("SignedOutButNotBigAppGame") {}
	virtual void OnEntry(NpImpsProcessHsm *ctx)
	{
		ctx->SetLocalServiceState(NP_IMPS_SVC_STATE_SIGNED_OUT);
		ctx->NotifyServiceStateSignedOut();
	}
};

class HsmStateSignedInButNotBigAppGame
	: public NpImpsHsmState, public NpImpsSingleton<HsmStateSignedInButNotBigAppGame> {
public:
	HsmStateSignedInButNotBigAppGame() : NpImpsHsmState("SignedInButNotBigAppGame") {}
	virtual void OnEntry(NpImpsProcessHsm *ctx)
	{
		ctx->SetLocalServiceState(NP_IMPS_SVC_STATE_SIGNED_IN);
		ctx->NotifyServiceStateSignedIn();
		ctx->RegisterSignedInListener();
		ctx->ResetFriendPresenceToOffline();
	}
	virtual void OnExit(NpImpsProcessHsm *ctx)
	{
		ctx->UnregisterSignedInListener();
		ctx->SendEmptyListSnapshots();
	}
};

class HsmStateEnteringOnlineButNotBigAppGame
	: public NpImpsHsmState, public NpImpsSingleton<HsmStateEnteringOnlineButNotBigAppGame> {
public:
	HsmStateEnteringOnlineButNotBigAppGame() : NpImpsHsmState("EnteringOnlineButNotBigAppGame") {}
};

class HsmStatePseudoSignedInButNotBigAppGame
	: public NpImpsHsmState, public NpImpsSingleton<HsmStatePseudoSignedInButNotBigAppGame> {
public:
	HsmStatePseudoSignedInButNotBigAppGame() : NpImpsHsmState("PseudoSignedInButNotBigAppGame") {}
};

class HsmStateIpcQueueRecoveringButNotBigAppGame
	: public NpImpsHsmState, public NpImpsSingleton<HsmStateIpcQueueRecoveringButNotBigAppGame> {
public:
	HsmStateIpcQueueRecoveringButNotBigAppGame()
		: NpImpsHsmState("IpcQueueRecoveringButNotBigAppGame") {}
	virtual void OnEntry(NpImpsProcessHsm *ctx)
	{
		ctx->UnregisterSignedInListener();
		ctx->ClearGameEventQueue();
		ctx->PostQueueRecoveredEvent();
	}
	virtual void OnExit(NpImpsProcessHsm *ctx)
	{
		ctx->RegisterSignedInListener();
		ctx->ResetFriendPresenceToOffline();
	}
};

class HsmStateOnlineButNotBigAppGame
	: public NpImpsHsmState, public NpImpsSingleton<HsmStateOnlineButNotBigAppGame> {
public:
	HsmStateOnlineButNotBigAppGame() : NpImpsHsmState("State_OnlineButNotBigAppGame") {}
	virtual void OnEntry(NpImpsProcessHsm *ctx)
	{
		ctx->SetLocalServiceState(NP_IMPS_SVC_STATE_ONLINE);
		ctx->NotifyServiceStateOnline();
		ctx->RegisterOnlineListener();
		ctx->CompletePendingEnterOnlineResult();
	}
	virtual void OnExit(NpImpsProcessHsm *ctx)
	{
		ctx->DisconnectCoreProcess();
		ctx->SetLocalServiceState(NP_IMPS_SVC_STATE_SIGNED_IN);
		ctx->NotifyServiceStateSignedIn();
		ctx->UnregisterOnlineListener();
		ctx->ResetFriendPresenceToOffline();
	}
};

/* Concrete HSM Actions */
class HsmActionEnterOnlineAndNotifyPush
	: public NpImpsHsmAction, public NpImpsSingleton<HsmActionEnterOnlineAndNotifyPush> {
public:
	virtual void Execute(NpImpsProcessHsm *ctx)
	{
		ctx->CompletePendingEnterOnlineSuccess();
		ctx->NotifyPushOnline();
	}
};

class HsmActionCompleteEnterOnlineSuccess
	: public NpImpsHsmAction, public NpImpsSingleton<HsmActionCompleteEnterOnlineSuccess> {
public:
	virtual void Execute(NpImpsProcessHsm *ctx)
	{
		ctx->CompletePendingEnterOnlineSuccess();
	}
};

class HsmActionNotifyPushOnline
	: public NpImpsHsmAction, public NpImpsSingleton<HsmActionNotifyPushOnline> {
public:
	virtual void Execute(NpImpsProcessHsm *ctx)
	{
		ctx->NotifyPushOnline();
	}
};

class HsmActionNotifyPushSignedOut
	: public NpImpsHsmAction, public NpImpsSingleton<HsmActionNotifyPushSignedOut> {
public:
	virtual void Execute(NpImpsProcessHsm *ctx)
	{
		ctx->NotifyPushSignedOut();
	}
};

class HsmActionNotifyPushAppExit
	: public NpImpsHsmAction, public NpImpsSingleton<HsmActionNotifyPushAppExit> {
public:
	virtual void Execute(NpImpsProcessHsm *ctx)
	{
		ctx->NotifyPushAppExitIfOnline();
	}
};

class HsmActionCompleteEnterOnlineResult
	: public NpImpsHsmAction, public NpImpsSingleton<HsmActionCompleteEnterOnlineResult> {
public:
	virtual void Execute(NpImpsProcessHsm *ctx)
	{
		ctx->CompletePendingEnterOnlineResult();
	}
};

/* Concrete HSM Guards */
class HsmGuardIsGlobalOnline
	: public NpImpsHsmGuard, public NpImpsSingleton<HsmGuardIsGlobalOnline> {
public:
	virtual bool Check(NpImpsProcessHsm *ctx)
	{
		return ctx->IsGlobalStateOnline();
	}
};

class HsmGuardHasActiveCommId
	: public NpImpsHsmGuard, public NpImpsSingleton<HsmGuardHasActiveCommId> {
public:
	virtual bool Check(NpImpsProcessHsm *ctx)
	{
		return ctx->IsBigAppGame() && ctx->HasActiveCommId();
	}
};

/* Concrete HSM Choice Branches and Choices */
class HsmChoiceBranchOnlineBigApp
	: public NpImpsHsmChoiceBranch, public NpImpsSingleton<HsmChoiceBranchOnlineBigApp> {
public:
	virtual NpImpsHsmState *Select(NpImpsProcessHsm *ctx)
	{
		(void)ctx;
		int globalState = 0;
		npImpsSvcGetServiceState(&globalState);
		if (globalState == NP_IMPS_SVC_STATE_ONLINE)
			return HsmStatePseudoSignedIn::GetInstance();
		return NULL;
	}
};

class HsmChoiceBranchElseBigApp
	: public NpImpsHsmChoiceBranch, public NpImpsSingleton<HsmChoiceBranchElseBigApp> {
public:
	virtual NpImpsHsmState *Select(NpImpsProcessHsm *ctx)
	{
		(void)ctx;
		int globalState = 0;
		npImpsSvcGetServiceState(&globalState);
		if (globalState != NP_IMPS_SVC_STATE_ONLINE)
			return HsmStateSignedIn::GetInstance();
		return NULL;
	}
};

class HsmChoiceIfGlobalOnline
	: public NpImpsHsmChoice, public NpImpsSingleton<HsmChoiceIfGlobalOnline> {
public:
	HsmChoiceIfGlobalOnline() : NpImpsHsmChoice("Choice_IfGlobalServiceStateIsOnline") {}
	virtual void Lock(NpImpsProcessHsm *ctx)
	{
		(void)ctx;
		npImpsSvcLockServiceState();
	}
	virtual void Unlock(NpImpsProcessHsm *ctx)
	{
		(void)ctx;
		npImpsSvcUnlockServiceState();
	}
};

class HsmChoiceBranchOnlineNotBigApp
	: public NpImpsHsmChoiceBranch, public NpImpsSingleton<HsmChoiceBranchOnlineNotBigApp> {
public:
	virtual NpImpsHsmState *Select(NpImpsProcessHsm *ctx)
	{
		(void)ctx;
		int globalState = 0;
		npImpsSvcGetServiceState(&globalState);
		if (globalState == NP_IMPS_SVC_STATE_ONLINE)
			return HsmStatePseudoSignedInButNotBigAppGame::GetInstance();
		return NULL;
	}
};

class HsmChoiceBranchElseNotBigApp
	: public NpImpsHsmChoiceBranch, public NpImpsSingleton<HsmChoiceBranchElseNotBigApp> {
public:
	virtual NpImpsHsmState *Select(NpImpsProcessHsm *ctx)
	{
		(void)ctx;
		int globalState = 0;
		npImpsSvcGetServiceState(&globalState);
		if (globalState != NP_IMPS_SVC_STATE_ONLINE)
			return HsmStateSignedInButNotBigAppGame::GetInstance();
		return NULL;
	}
};

class HsmChoiceIfGlobalOnlineNotBigApp
	: public NpImpsHsmChoice, public NpImpsSingleton<HsmChoiceIfGlobalOnlineNotBigApp> {
public:
	HsmChoiceIfGlobalOnlineNotBigApp()
		: NpImpsHsmChoice("Choice_IfGlobalServiceStateIsOnline_ButNotBigAppGame") {}
	virtual void Lock(NpImpsProcessHsm *ctx)
	{
		(void)ctx;
		npImpsSvcLockServiceState();
	}
	virtual void Unlock(NpImpsProcessHsm *ctx)
	{
		(void)ctx;
		npImpsSvcUnlockServiceState();
	}
};

/* ============================================================================
 * NpImpsHsm engine methods (0x81428290, 0x81428810, 0x8142BC7C, 0x8142BE80)
 * ============================================================================ */

template <class Owner>
void NpImpsHsm<Owner>::AddTransition(NpImpsHsmState *from, const NpImpsHsmEvent &evt,
				     NpImpsHsmState *to, NpImpsHsmAction *action,
				     NpImpsHsmGuard *guard)
{
	from->m_transitions.insert(paf::pair<NpImpsHsmEvent, void *>(evt, to));
	if (action != NULL)
		from->m_actions.insert(paf::pair<NpImpsHsmEvent, void *>(evt, action));
	if (guard != NULL)
		from->m_guards.insert(paf::pair<NpImpsHsmEvent, void *>(evt, guard));
}

template <class Owner>
void NpImpsHsm<Owner>::AddChoiceTransition(NpImpsHsmState *from, const NpImpsHsmEvent &evt,
					   NpImpsHsmChoice *choice, NpImpsHsmAction *action,
					   NpImpsHsmGuard *guard)
{
	from->m_choices.insert(paf::pair<NpImpsHsmEvent, void *>(evt, choice));
	if (action != NULL)
		from->m_actions.insert(paf::pair<NpImpsHsmEvent, void *>(evt, action));
	if (guard != NULL)
		from->m_guards.insert(paf::pair<NpImpsHsmEvent, void *>(evt, guard));
}

template <class Owner>
void NpImpsHsm<Owner>::TransitionTo(NpImpsHsmState *target, NpImpsHsmState *from)
{
	Owner *ctx = static_cast<Owner *>(this);
	NpImpsHsmState *src = (from != NULL) ? from : m_currentState;
	if (src == target) {
		src->OnExit(ctx);
		target->OnEntry(ctx);
		return;
	}

	NpImpsList<NpImpsHsmState *, NpImpsUtilAlloc> srcPath;
	for (NpImpsHsmState *cur = src; cur != NULL; cur = cur->m_parent)
		srcPath.push_front(cur);

	NpImpsList<NpImpsHsmState *, NpImpsUtilAlloc> dstPath;
	for (NpImpsHsmState *cur = target; cur != NULL; cur = cur->m_parent)
		dstPath.push_front(cur);

	NpImpsList<NpImpsHsmState *, NpImpsUtilAlloc>::iterator sit = srcPath.begin();
	NpImpsList<NpImpsHsmState *, NpImpsUtilAlloc>::iterator dit = dstPath.begin();
	while (sit != srcPath.end() && dit != dstPath.end() && *sit == *dit) {
		++sit;
		++dit;
	}

	NpImpsHsmState *lca = NULL;
	if (sit != srcPath.begin()) {
		--sit;
		lca = *sit;
	}

	for (NpImpsHsmState *cur = m_currentState; cur != lca; cur = cur->m_parent)
		cur->OnExit(ctx);

	while (dit != dstPath.end()) {
		(*dit)->OnEntry(ctx);
		++dit;
	}

	NpImpsHsmState *settled = target;
	while (true) {
		NpImpsHsmState *next = NULL;
		if (settled->m_initialState != NULL) {
			if (settled->m_initialGuard != NULL) {
				if (settled->m_initialGuard->Check(ctx))
					next = settled->m_initialState;
			} else {
				next = settled->m_initialState;
			}
		}
		if (next == NULL)
			break;
		if (settled->m_initialAction != NULL)
			settled->m_initialAction->Execute(ctx);
		next->OnEntry(ctx);
		settled = next;
	}

	m_currentState = settled;
}

template <class Owner>
void NpImpsHsm<Owner>::DispatchEvent(const NpImpsHsmEvent &evt, int errorCode)
{
	Owner *ctx = static_cast<Owner *>(this);
	m_hsmMutex.Lock();
	m_lastErrorCode = errorCode;

	NpImpsHsmState *cur = m_currentState;
	while (cur != NULL) {
		NpImpsMap<NpImpsHsmEvent, void *, NpImpsUtilAlloc>::iterator tit =
			cur->m_transitions.find(evt);
		if (tit != cur->m_transitions.end()) {
			NpImpsMap<NpImpsHsmEvent, void *, NpImpsUtilAlloc>::iterator git =
				cur->m_guards.find(evt);
			if (git == cur->m_guards.end() ||
			    static_cast<NpImpsHsmGuard *>(git->second)->Check(ctx)) {
				NpImpsMap<NpImpsHsmEvent, void *, NpImpsUtilAlloc>::iterator ait =
					cur->m_actions.find(evt);
				if (ait != cur->m_actions.end())
					static_cast<NpImpsHsmAction *>(ait->second)->Execute(ctx);
				TransitionTo(static_cast<NpImpsHsmState *>(tit->second), cur);
				break;
			}
		}

		NpImpsMap<NpImpsHsmEvent, void *, NpImpsUtilAlloc>::iterator iit =
			cur->m_internalActions.find(evt);
		if (iit != cur->m_internalActions.end()) {
			NpImpsMap<NpImpsHsmEvent, void *, NpImpsUtilAlloc>::iterator git =
				cur->m_guards.find(evt);
			if (git == cur->m_guards.end() ||
			    static_cast<NpImpsHsmGuard *>(git->second)->Check(ctx)) {
				if (iit->second != NULL)
					static_cast<NpImpsHsmAction *>(iit->second)->Execute(ctx);
				break;
			}
		}

		NpImpsMap<NpImpsHsmEvent, void *, NpImpsUtilAlloc>::iterator cit =
			cur->m_choices.find(evt);
		if (cit != cur->m_choices.end()) {
			NpImpsMap<NpImpsHsmEvent, void *, NpImpsUtilAlloc>::iterator git =
				cur->m_guards.find(evt);
			if (git == cur->m_guards.end() ||
			    static_cast<NpImpsHsmGuard *>(git->second)->Check(ctx)) {
				NpImpsMap<NpImpsHsmEvent, void *, NpImpsUtilAlloc>::iterator ait =
					cur->m_actions.find(evt);
				if (ait != cur->m_actions.end())
					static_cast<NpImpsHsmAction *>(ait->second)->Execute(ctx);
				NpImpsHsmChoice *choice =
					static_cast<NpImpsHsmChoice *>(cit->second);
				choice->Lock(ctx);
				NpImpsHsmState *chosen = choice->Evaluate(ctx);
				choice->Unlock(ctx);
				if (chosen != NULL)
					TransitionTo(chosen, cur);
				break;
			}
		}

		cur = cur->m_parent;
	}

	m_lastErrorCode = 0;
	m_hsmMutex.Unlock();
}

/* ============================================================================
 * MPState worker thread ("SceNpImpsUtilMPState", 0x812F4C44..0x812F5833)
 * ============================================================================ */

static NpImpsUtilMpState *s_mpStateThread = NULL;	/* 0x815460F8 */

/* Forward declarations for connect/async helpers */
static int completeEnterOnlineAsync(SceUID processId, int errorCode);
static void onCoreConnectComplete(SceUID processId, int errorCode);
static void onCoreConnectNoop(SceUID processId, int errorCode)
{
	(void)processId;
	(void)errorCode;
}
static void onCoreSendInGameMsgNoop(const NpImpsSessionIdentity *session, int transactionId,
				    int result, void *userArg)
{
	(void)session;
	(void)transactionId;
	(void)result;
	(void)userArg;
}

/* ============================================================================
 * NpImpsProcessHsm implementation
 * ============================================================================ */

/* 0x812E9168 */
NpImpsOnlineListener::NpImpsOnlineListener(NpImpsProcessHsm *owner)
	: m_owner(owner),
	  m_listenerId(0)
{
	sce_paf_memset(&m_callbacks, 0, sizeof(m_callbacks));
	m_callbacks.onFriendPresence = NpImpsProcessHsm::OnOnlineFriendPresence;
	m_callbacks.onInGameDataMessage = NpImpsProcessHsm::OnOnlineInGameDataMessage;
	m_callbacks.onPlatformFriendPresence = NpImpsProcessHsm::OnOnlinePlatformFriendPresence;
	m_callbacks.onFriendContext = NpImpsProcessHsm::OnOnlineFriendContext;
	m_callbacks.userArg = this;
}

inline __attribute__((always_inline)) NpImpsSignedInListener::NpImpsSignedInListener(
	NpImpsProcessHsm *owner)
	: m_owner(owner),
	  m_listenerId(0)
{
	sce_paf_memset(&m_callbacks, 0, sizeof(m_callbacks));
	m_callbacks.onMyOnlineStatus = NpImpsProcessHsm::OnSignedInMyOnlineStatus;
	m_callbacks.onFriendList = NpImpsProcessHsm::OnSignedInFriendList;
	m_callbacks.onBlockList = NpImpsProcessHsm::OnSignedInBlockList;
	m_callbacks.onFriendRemoved = NpImpsProcessHsm::OnSignedInFriendRemoved;
	m_callbacks.onMyPresence = NpImpsProcessHsm::OnSignedInMyPresence;
	m_callbacks.onFriendRequestRemoved = NpImpsProcessHsm::OnSignedInFriendRequestRemoved;
	m_callbacks.userArg = this;
}

/* 0x814288B8 */
void NpImpsProcessHsm::BuildTransitions()
{
	AddTransition(HsmStateSignedOut::GetInstance(),
		      NpImpsHsmEvent(NP_IMPS_MP_EVT_SIGN_IN),
		      HsmStateSignedIn::GetInstance(), NULL, NULL);
	AddTransition(HsmStateSignedOutButNotBigAppGame::GetInstance(),
		      NpImpsHsmEvent(NP_IMPS_MP_EVT_SIGN_IN),
		      HsmStateSignedInButNotBigAppGame::GetInstance(), NULL, NULL);
	AddTransition(HsmStateSignedIn::GetInstance(),
		      NpImpsHsmEvent(NP_IMPS_MP_EVT_SIGN_OUT),
		      HsmStateSignedOut::GetInstance(), NULL, NULL);
	AddTransition(HsmStateSignedInButNotBigAppGame::GetInstance(),
		      NpImpsHsmEvent(NP_IMPS_MP_EVT_SIGN_OUT),
		      HsmStateSignedOutButNotBigAppGame::GetInstance(), NULL, NULL);

	HsmStateSignedIn::GetInstance()->SetInitialTransition(
		HsmStatePseudoSignedIn::GetInstance(),
		HsmActionNotifyPushOnline::GetInstance(),
		HsmGuardIsGlobalOnline::GetInstance());

	AddTransition(HsmStateSignedIn::GetInstance(),
		      NpImpsHsmEvent(NP_IMPS_MP_EVT_IPC_QUEUE_OVERFLOW),
		      HsmStateIpcQueueRecovering::GetInstance(), NULL, NULL);
	AddTransition(HsmStateSignedIn::GetInstance(),
		      NpImpsHsmEvent(NP_IMPS_MP_EVT_ENTER_ONLINE_REQ),
		      HsmStateEnteringOnline::GetInstance(), NULL, NULL);
	AddTransition(HsmStateSignedIn::GetInstance(),
		      NpImpsHsmEvent(NP_IMPS_MP_EVT_CORE_ONLINE),
		      HsmStatePseudoSignedIn::GetInstance(),
		      HsmActionNotifyPushOnline::GetInstance(), NULL);

	AddTransition(HsmStateEnteringOnline::GetInstance(),
		      NpImpsHsmEvent(NP_IMPS_MP_EVT_ENTER_ONLINE_FAIL),
		      HsmStateSignedIn::GetInstance(),
		      HsmActionCompleteEnterOnlineResult::GetInstance(), NULL);
	AddTransition(HsmStateEnteringOnline::GetInstance(),
		      NpImpsHsmEvent(NP_IMPS_MP_EVT_CORE_ONLINE),
		      HsmStateOnline::GetInstance(),
		      HsmActionEnterOnlineAndNotifyPush::GetInstance(), NULL);

	AddTransition(HsmStatePseudoSignedIn::GetInstance(),
		      NpImpsHsmEvent(NP_IMPS_MP_EVT_SIGN_IN),
		      HsmStateSignedIn::GetInstance(),
		      HsmActionNotifyPushSignedOut::GetInstance(), NULL);
	AddTransition(HsmStatePseudoSignedIn::GetInstance(),
		      NpImpsHsmEvent(NP_IMPS_MP_EVT_ENTER_ONLINE_REQ),
		      HsmStateOnline::GetInstance(), NULL, NULL);

	AddTransition(HsmStateOnline::GetInstance(),
		      NpImpsHsmEvent(NP_IMPS_MP_EVT_SIGN_IN),
		      HsmStateSignedIn::GetInstance(),
		      HsmActionNotifyPushSignedOut::GetInstance(), NULL);
	AddTransition(HsmStateOnline::GetInstance(),
		      NpImpsHsmEvent(NP_IMPS_MP_EVT_IPC_QUEUE_OVERFLOW),
		      HsmStateIpcQueueRecovering::GetInstance(), NULL, NULL);

	HsmStateIpcQueueRecovering::GetInstance()->m_internalActions.insert(
		paf::pair<NpImpsHsmEvent, void *>(
			NpImpsHsmEvent(NP_IMPS_MP_EVT_IPC_QUEUE_OVERFLOW), NULL));
	AddChoiceTransition(HsmStateIpcQueueRecovering::GetInstance(),
			    NpImpsHsmEvent(NP_IMPS_MP_EVT_IPC_QUEUE_RECOVERED),
			    HsmChoiceIfGlobalOnline::GetInstance(), NULL, NULL);

	HsmStateOnline::GetInstance()->SetInitialTransition(
		HsmStateNpCommIdSet::GetInstance(), NULL,
		HsmGuardHasActiveCommId::GetInstance());

	AddTransition(HsmStateOnline::GetInstance(),
		      NpImpsHsmEvent(NP_IMPS_MP_EVT_SET_COMM_ID),
		      HsmStateNpCommIdSet::GetInstance(), NULL, NULL);
	AddTransition(HsmStateNpCommIdSet::GetInstance(),
		      NpImpsHsmEvent(NP_IMPS_MP_EVT_CLEAR_COMM_ID),
		      HsmStateOnline::GetInstance(), NULL, NULL);
	AddTransition(HsmStateOnline::GetInstance(),
		      NpImpsHsmEvent(NP_IMPS_MP_EVT_LEAVE_ONLINE_REQ),
		      HsmStatePseudoSignedIn::GetInstance(), NULL, NULL);
	AddTransition(HsmStateEnteringOnline::GetInstance(),
		      NpImpsHsmEvent(NP_IMPS_MP_EVT_LEAVE_ONLINE_REQ),
		      HsmStateSignedIn::GetInstance(),
		      HsmActionCompleteEnterOnlineResult::GetInstance(), NULL);

	HsmStateSignedInButNotBigAppGame::GetInstance()->SetInitialTransition(
		HsmStatePseudoSignedInButNotBigAppGame::GetInstance(), NULL,
		HsmGuardIsGlobalOnline::GetInstance());

	AddTransition(HsmStateSignedInButNotBigAppGame::GetInstance(),
		      NpImpsHsmEvent(NP_IMPS_MP_EVT_IPC_QUEUE_OVERFLOW),
		      HsmStateIpcQueueRecoveringButNotBigAppGame::GetInstance(), NULL, NULL);
	AddTransition(HsmStateSignedInButNotBigAppGame::GetInstance(),
		      NpImpsHsmEvent(NP_IMPS_MP_EVT_ENTER_ONLINE_REQ),
		      HsmStateEnteringOnlineButNotBigAppGame::GetInstance(), NULL, NULL);
	AddTransition(HsmStateSignedInButNotBigAppGame::GetInstance(),
		      NpImpsHsmEvent(NP_IMPS_MP_EVT_CORE_ONLINE),
		      HsmStatePseudoSignedInButNotBigAppGame::GetInstance(), NULL, NULL);

	AddTransition(HsmStateEnteringOnlineButNotBigAppGame::GetInstance(),
		      NpImpsHsmEvent(NP_IMPS_MP_EVT_ENTER_ONLINE_FAIL),
		      HsmStateSignedInButNotBigAppGame::GetInstance(),
		      HsmActionCompleteEnterOnlineResult::GetInstance(), NULL);
	AddTransition(HsmStateEnteringOnlineButNotBigAppGame::GetInstance(),
		      NpImpsHsmEvent(NP_IMPS_MP_EVT_CORE_ONLINE),
		      HsmStateOnlineButNotBigAppGame::GetInstance(),
		      HsmActionCompleteEnterOnlineSuccess::GetInstance(), NULL);

	AddTransition(HsmStatePseudoSignedInButNotBigAppGame::GetInstance(),
		      NpImpsHsmEvent(NP_IMPS_MP_EVT_SIGN_IN),
		      HsmStateSignedInButNotBigAppGame::GetInstance(), NULL, NULL);
	AddTransition(HsmStatePseudoSignedInButNotBigAppGame::GetInstance(),
		      NpImpsHsmEvent(NP_IMPS_MP_EVT_ENTER_ONLINE_REQ),
		      HsmStateOnlineButNotBigAppGame::GetInstance(), NULL, NULL);

	AddTransition(HsmStateOnlineButNotBigAppGame::GetInstance(),
		      NpImpsHsmEvent(NP_IMPS_MP_EVT_SIGN_IN),
		      HsmStateSignedInButNotBigAppGame::GetInstance(), NULL, NULL);
	AddTransition(HsmStateOnlineButNotBigAppGame::GetInstance(),
		      NpImpsHsmEvent(NP_IMPS_MP_EVT_IPC_QUEUE_OVERFLOW),
		      HsmStateIpcQueueRecoveringButNotBigAppGame::GetInstance(), NULL, NULL);

	HsmStateIpcQueueRecoveringButNotBigAppGame::GetInstance()->m_internalActions.insert(
		paf::pair<NpImpsHsmEvent, void *>(
			NpImpsHsmEvent(NP_IMPS_MP_EVT_IPC_QUEUE_OVERFLOW), NULL));
	AddChoiceTransition(HsmStateIpcQueueRecoveringButNotBigAppGame::GetInstance(),
			    NpImpsHsmEvent(NP_IMPS_MP_EVT_IPC_QUEUE_RECOVERED),
			    HsmChoiceIfGlobalOnlineNotBigApp::GetInstance(), NULL, NULL);

	AddTransition(HsmStateOnlineButNotBigAppGame::GetInstance(),
		      NpImpsHsmEvent(NP_IMPS_MP_EVT_LEAVE_ONLINE_REQ),
		      HsmStatePseudoSignedInButNotBigAppGame::GetInstance(), NULL, NULL);
	AddTransition(HsmStateEnteringOnlineButNotBigAppGame::GetInstance(),
		      NpImpsHsmEvent(NP_IMPS_MP_EVT_LEAVE_ONLINE_REQ),
		      HsmStateSignedInButNotBigAppGame::GetInstance(),
		      HsmActionCompleteEnterOnlineResult::GetInstance(), NULL);

	AddTransition(HsmStateOnline::GetInstance(),
		      NpImpsHsmEvent(NP_IMPS_MP_EVT_PROCESS_TERMINATE),
		      HsmStateEnd::GetInstance(),
		      HsmActionNotifyPushAppExit::GetInstance(), NULL);
	AddTransition(HsmStatePseudoSignedIn::GetInstance(),
		      NpImpsHsmEvent(NP_IMPS_MP_EVT_PROCESS_TERMINATE),
		      HsmStateEnd::GetInstance(),
		      HsmActionNotifyPushAppExit::GetInstance(), NULL);
	AddTransition(HsmStateProcessRunning::GetInstance(),
		      NpImpsHsmEvent(NP_IMPS_MP_EVT_PROCESS_TERMINATE),
		      HsmStateEnd::GetInstance(), NULL, NULL);
}

static bool s_hsmGraphInitialized = false;

/* 0x8142A6A0 */
NpImpsProcessHsm::NpImpsProcessHsm(SceUID processId, int appId, NpImpsUtilMpState *owner)
	: NpImpsHsm<NpImpsProcessHsm>(HsmStateStart::GetInstance()),
	  m_processId(processId),
	  m_appId(appId),
	  m_owner(owner),
	  m_cachedOnlineState(0),
	  m_stateFlags(0),
	  m_onlineListener(this),
	  m_signedInListener(this),
	  m_pendingPresenceOp(NP_IMPS_PENDING_PRESENCE_NONE)
{
	sce_paf_memset(m_titleId, 0, sizeof(m_titleId));
	sce_paf_memset(&m_pendingGamePresence, 0, sizeof(m_pendingGamePresence));

	NpImpsUtilAppStatus appStatus;
	sce_paf_memset(&appStatus, 0, sizeof(appStatus));
	sceAppMgrGetStatusByAppId(m_appId, &appStatus);
	sce_paf_memcpy(m_titleId, appStatus.titleId, sizeof(m_titleId) - 1);
	m_titleId[sizeof(m_titleId) - 1] = '\0';

	if (!s_hsmGraphInitialized) {
		s_hsmGraphInitialized = true;

		/* Configure parent-child state hierarchy */
		HsmStateProcessRunning::GetInstance()->SetParent(NULL);
		HsmStateBigAppGame::GetInstance()->SetParent(
			HsmStateProcessRunning::GetInstance());
		HsmStateSignedOut::GetInstance()->SetParent(HsmStateBigAppGame::GetInstance());
		HsmStateSignedIn::GetInstance()->SetParent(HsmStateBigAppGame::GetInstance());
		HsmStateEnteringOnline::GetInstance()->SetParent(HsmStateSignedIn::GetInstance());
		HsmStatePseudoSignedIn::GetInstance()->SetParent(HsmStateSignedIn::GetInstance());
		HsmStateIpcQueueRecovering::GetInstance()->SetParent(
			HsmStateSignedIn::GetInstance());
		HsmStateOnline::GetInstance()->SetParent(HsmStateSignedIn::GetInstance());
		HsmStateNpCommIdSet::GetInstance()->SetParent(HsmStateOnline::GetInstance());

		HsmStateNotBigAppGame::GetInstance()->SetParent(
			HsmStateProcessRunning::GetInstance());
		HsmStateSignedOutButNotBigAppGame::GetInstance()->SetParent(
			HsmStateNotBigAppGame::GetInstance());
		HsmStateSignedInButNotBigAppGame::GetInstance()->SetParent(
			HsmStateNotBigAppGame::GetInstance());
		HsmStateEnteringOnlineButNotBigAppGame::GetInstance()->SetParent(
			HsmStateSignedInButNotBigAppGame::GetInstance());
		HsmStatePseudoSignedInButNotBigAppGame::GetInstance()->SetParent(
			HsmStateSignedInButNotBigAppGame::GetInstance());
		HsmStateIpcQueueRecoveringButNotBigAppGame::GetInstance()->SetParent(
			HsmStateSignedInButNotBigAppGame::GetInstance());
		HsmStateOnlineButNotBigAppGame::GetInstance()->SetParent(
			HsmStateSignedInButNotBigAppGame::GetInstance());

		HsmChoiceIfGlobalOnline::GetInstance()->AddBranch(
			HsmChoiceBranchOnlineBigApp::GetInstance());
		HsmChoiceIfGlobalOnline::GetInstance()->AddBranch(
			HsmChoiceBranchElseBigApp::GetInstance());
		HsmChoiceIfGlobalOnlineNotBigApp::GetInstance()->AddBranch(
			HsmChoiceBranchOnlineNotBigApp::GetInstance());
		HsmChoiceIfGlobalOnlineNotBigApp::GetInstance()->AddBranch(
			HsmChoiceBranchElseNotBigApp::GetInstance());

		BuildTransitions();
	}

	EnterInitialState();
}

/* 0x8142C3F4 */
NpImpsProcessHsm::~NpImpsProcessHsm()
{
}

inline __attribute__((always_inline)) bool NpImpsProcessHsm::IsEnded() const
{
	return m_currentState == HsmStateEnd::GetInstance();
}

/* 0x812F7BCA */
void NpImpsProcessHsm::EnterInitialState()
{
	npImpsSvcLockFriendStore();
	npImpsSvcLockBlockStore();
	npImpsSvcLockServiceState();

	int globalState = NP_IMPS_SVC_STATE_SIGNED_OUT;
	npImpsSvcGetServiceState(&globalState);

	SceUInt8 bigAppGame = 0;
	npImpsSvcIsBigAppGame(m_appId, &bigAppGame);

	if (bigAppGame != 0) {
		if (globalState == NP_IMPS_SVC_STATE_SIGNED_OUT)
			TransitionTo(HsmStateSignedOut::GetInstance());
		else
			TransitionTo(HsmStateSignedIn::GetInstance());
	} else {
		if (globalState == NP_IMPS_SVC_STATE_SIGNED_OUT)
			TransitionTo(HsmStateSignedOutButNotBigAppGame::GetInstance());
		else
			TransitionTo(HsmStateSignedInButNotBigAppGame::GetInstance());
	}

	npImpsSvcUnlockServiceState();
	npImpsSvcUnlockBlockStore();
	npImpsSvcUnlockFriendStore();
}

/* 0x812F7590 */
void NpImpsProcessHsm::NotifyServiceStateSignedOut()
{
	NpImpsUtilSessionHolder *gameHolder = npImpsUtilGetGameSessionHolder();
	if (gameHolder != NULL)
		gameHolder->SendServiceStateToProcess(m_processId, NP_IMPS_SVC_STATE_SIGNED_OUT,
						      m_lastErrorCode);
}

/* 0x812F75AE */
void NpImpsProcessHsm::NotifyServiceStateSignedIn()
{
	NpImpsUtilSessionHolder *gameHolder = npImpsUtilGetGameSessionHolder();
	if (gameHolder != NULL)
		gameHolder->SendServiceStateToProcess(m_processId, NP_IMPS_SVC_STATE_SIGNED_IN,
						      m_lastErrorCode);
}

/* 0x812F75CC */
void NpImpsProcessHsm::NotifyServiceStateOnline()
{
	NpImpsUtilSessionHolder *gameHolder = npImpsUtilGetGameSessionHolder();
	if (gameHolder != NULL)
		gameHolder->SendServiceStateToProcess(m_processId, NP_IMPS_SVC_STATE_ONLINE,
						      m_lastErrorCode);
}

/* 0x812F7A2E */
void NpImpsProcessHsm::SetLocalServiceState(int serviceState)
{
	m_serviceStateHolder.m_mutex.Lock();
	m_serviceStateHolder.m_state = serviceState;
	m_serviceStateHolder.m_mutex.Unlock();
}

/* 0x812F7A48 */
int NpImpsProcessHsm::GetServiceState(SceUInt8 rawMode)
{
	m_serviceStateHolder.m_mutex.Lock();
	int state = m_serviceStateHolder.m_state;
	m_serviceStateHolder.m_mutex.Unlock();

	SceUInt32 sdkVersion = 0;
	vshKernelGetCompiledSdkVersionByPid(m_processId, &sdkVersion);
	if (rawMode == 0 && state <= NP_IMPS_SVC_STATE_SIGNED_OUT &&
	    npAccountIsSignedIn() == 1) {
		return NP_IMPS_SVC_STATE_SIGNED_IN;
	}
	return state;
}

/* 0x812F75EA */
void NpImpsProcessHsm::SetActiveProcess()
{
	npImpsSvcSetActiveProcess(m_processId, m_appId);
}

/* 0x812F75F8 */
void NpImpsProcessHsm::EnqueueSetGameTitleJob()
{
	void *mem = npImpsUtilMalloc(sizeof(NpImpsUtilSetGameTitleJob));
	if (mem == NULL)
		return;

	NpImpsUtilSetGameTitleJob *job = new (mem) NpImpsUtilSetGameTitleJob(m_appId);
	paf::common::SharedPtr<paf::job::JobItem> jobPtr(job);
	paf::job::JobQueue *queue = NpFriendImporter::GetJobQueue();
	if (queue != NULL)
		queue->Enqueue(jobPtr);
}

/* 0x812F76CA */
void NpImpsProcessHsm::ClearGameTitle()
{
	npImpsSvcClearGameTitle();
}

/* 0x812F76D2 */
bool NpImpsProcessHsm::IsFriendsApp() const
{
	SceSize len = sce_paf_strlen("NPXS10001");
	return sce_paf_strncmp(m_titleId, "NPXS10001", len) == 0;
}

/* 0x812F76FE */
void NpImpsProcessHsm::RegisterOnlineListener()
{
	npImpsSvcRegisterListener(&m_onlineListener.m_callbacks, &m_onlineListener.m_listenerId);
}

/* 0x812F7710 */
void NpImpsProcessHsm::UnregisterOnlineListener()
{
	npImpsSvcUnregisterListener(m_onlineListener.m_listenerId);
	m_onlineListener.m_listenerId = 0;
}

/* 0x812F787C */
void NpImpsProcessHsm::RegisterSignedInListener()
{
	npImpsSvcRegisterListener(&m_signedInListener.m_callbacks,
				  &m_signedInListener.m_listenerId);
}

/* 0x812F788E */
void NpImpsProcessHsm::UnregisterSignedInListener()
{
	npImpsSvcUnregisterListener(m_signedInListener.m_listenerId);
	m_signedInListener.m_listenerId = 0;
}

/* 0x812F7724 */
void NpImpsProcessHsm::ResetFriendPresenceToOffline()
{
	SceNpCommunicationId emptyCommId;
	NpImpsGamePresenceDetail emptyDetail;
	NpImpsGamePresenceWithTitle emptyPresence;
	sce_paf_memset(&emptyCommId, 0, sizeof(emptyCommId));
	sce_paf_memset(&emptyDetail, 0, sizeof(emptyDetail));
	sce_paf_memset(&emptyPresence, 0, sizeof(emptyPresence));

	NpImpsUtilSessionHolder *gameHolder = npImpsUtilGetGameSessionHolder();
	if (npImpsSvcLockFriendStore() >= 0) {
		SceUInt32 totalCount = 0;
		if (npImpsSvcGetAcceptedFriendCount(&totalCount, 0) >= 0 && totalCount > 0) {
			SceNpId *npIds = static_cast<SceNpId *>(
				npImpsUtilMalloc(sizeof(SceNpId) * totalCount));
			if (npIds != NULL) {
				sce_paf_memset(npIds, 0, sizeof(SceNpId) * totalCount);
				SceUInt32 actualCount = 0;
				if (npImpsSvcGetAcceptedFriendEntries(0, npIds, totalCount,
								      &actualCount, 0) >= 0) {
					for (SceUInt32 idx = 0; idx < actualCount; ++idx) {
						gameHolder->SendFriendContextToProcess(
							m_processId, 0, &npIds[idx]);
						gameHolder->SendFriendCommIdToProcess(
							m_processId, &npIds[idx], &emptyCommId);
						gameHolder->SendFriendPresenceDetailToProcess(
							m_processId, &npIds[idx], &emptyDetail);
						gameHolder->SendFriendGamePresenceToProcess(
							m_processId, &npIds[idx],
							&emptyCommId, &emptyCommId, 1,
							&emptyPresence);
						for (int platform = 1; platform < 3; ++platform) {
							gameHolder->SendPlatformFriendPresenceToProcess(
								m_processId, &npIds[idx],
								&emptyDetail, platform);
						}
					}
				}
				npImpsUtilFree(npIds);
			}
		}
		npImpsSvcUnlockFriendStore();
	}
}

/* 0x812F784E */
void NpImpsProcessHsm::ClearGameEventQueue()
{
	NpImpsUtilSessionHolder *gameHolder = npImpsUtilGetGameSessionHolder();
	if (gameHolder != NULL)
		gameHolder->ClearQueuesForProcess(m_processId);
}

/* 0x812F7866 */
void NpImpsProcessHsm::PostQueueRecoveredEvent()
{
	if (m_owner != NULL)
		m_owner->PostEvent(NP_IMPS_MP_EVT_IPC_QUEUE_RECOVERED, m_processId, 0);
}

/* 0x812F78A2 */
void NpImpsProcessHsm::SendEmptyListSnapshots()
{
	NpImpsUtilSessionHolder *gameHolder = npImpsUtilGetGameSessionHolder();
	if (gameHolder == NULL)
		return;

	SceNpId emptyNpId;
	sce_paf_memset(&emptyNpId, 0, sizeof(emptyNpId));
	gameHolder->SendFriendListToProcess(m_processId, 0, &emptyNpId);
	gameHolder->SendFriendListToProcess(m_processId, 2, &emptyNpId);
	gameHolder->SendBlockListToProcess(m_processId, 0, &emptyNpId);
	gameHolder->SendBlockListToProcess(m_processId, 2, &emptyNpId);
	gameHolder->SendFriendRequestToProcess(m_processId, 0, &emptyNpId);
	gameHolder->SendFriendRequestToProcess(m_processId, 3, &emptyNpId);
}

/* 0x812F7988 */
bool NpImpsProcessHsm::IsBigAppGame() const
{
	SceUInt8 isBigApp = 0;
	npImpsSvcIsBigAppGame(m_appId, &isBigApp);
	return isBigApp != 0;
}

/* 0x812F79BC */
bool NpImpsProcessHsm::HasActiveCommId() const
{
	bool hasCommId = false;
	npImpsSvcHasCommId(&hasCommId);
	return hasCommId;
}

/* 0x812F79F4 */
bool NpImpsProcessHsm::IsGlobalStateOnline() const
{
	int globalState = 0;
	return npImpsSvcGetServiceState(&globalState) >= 0 &&
	       globalState == NP_IMPS_SVC_STATE_ONLINE;
}

/* 0x812F7ABA */
void NpImpsProcessHsm::QueueSetGamePresence(const NpImpsGamePresenceInput *input)
{
	m_pendingGamePresence = *input;
	m_pendingPresenceOp = NP_IMPS_PENDING_PRESENCE_SET;
}

/* 0x812F7AE6 */
void NpImpsProcessHsm::QueueClearGamePresence()
{
	m_pendingPresenceOp = NP_IMPS_PENDING_PRESENCE_CLEAR;
}

/* 0x812F7AEE */
void NpImpsProcessHsm::FlushPendingGamePresence()
{
	if (m_pendingPresenceOp == NP_IMPS_PENDING_PRESENCE_SET)
		npImpsSvcSetGamePresence(m_processId, &m_pendingGamePresence);
	else if (m_pendingPresenceOp == NP_IMPS_PENDING_PRESENCE_CLEAR)
		npImpsSvcClearGamePresence();
	m_pendingPresenceOp = NP_IMPS_PENDING_PRESENCE_NONE;
}

/* 0x812F7B1E */
void NpImpsProcessHsm::CompletePendingEnterOnlineSuccess()
{
	completeEnterOnlineAsync(m_processId, 0);
}

/* 0x812F7B2C */
void NpImpsProcessHsm::DisconnectCoreProcess()
{
	npImpsCoreDisconnectProcess(m_processId);
}

/* 0x812F7B36 */
void NpImpsProcessHsm::CompletePendingEnterOnlineResult()
{
	int errCode = 0;
	if (m_owner != NULL && m_owner->TakeConnectError(m_processId, &errCode) >= 0)
		completeEnterOnlineAsync(m_processId, errCode);
}

/* 0x812F7B7E */
void NpImpsProcessHsm::NotifyPushOnline()
{
	npPushNotifyAppOnline(m_appId);
}

/* 0x812F7B88 */
void NpImpsProcessHsm::NotifyPushAppExitIfOnline()
{
	int globalState = 0;
	if (npImpsSvcGetServiceState(&globalState) >= 0 &&
	    globalState == NP_IMPS_SVC_STATE_ONLINE) {
		npPushNotifyAppExit();
	}
}

/* 0x812F7BC2 */
void NpImpsProcessHsm::NotifyPushSignedOut()
{
	npPushNotifySignedOut();
}

/* Per-process listener callbacks (0x812F6CE4..0x812F758F) */

/* 0x812F6CE4 */
void NpImpsProcessHsm::OnSignedInMyOnlineStatus(int status, void *userArg)
{
	NpImpsProcessHsm *self = static_cast<NpImpsSignedInListener *>(userArg)->m_owner;
	NpImpsUtilSessionHolder *gameHolder = npImpsUtilGetGameSessionHolder();
	if (gameHolder != NULL)
		gameHolder->SendMyOnlineStatusToProcess(self->m_processId, status);
}

/* 0x812F6CFC */
void NpImpsProcessHsm::OnSignedInMyPresence(int eventType, const NpImpsSvcPresenceSnapshot *curSnap,
					    const NpImpsSvcPresenceSnapshot *prevSnap, void *userArg)
{
	NpImpsProcessHsm *self = static_cast<NpImpsSignedInListener *>(userArg)->m_owner;
	NpImpsUtilSessionHolder *gameHolder = npImpsUtilGetGameSessionHolder();
	if (gameHolder == NULL)
		return;

	SceUInt8 gameChanged = 0;
	SceUInt8 partyChanged = 0;
	npImpsUtilDiffMyPresence(eventType, curSnap, prevSnap, &gameChanged, &partyChanged);

	if (gameChanged != 0) {
		NpImpsGamePresenceDetail detail;
		npImpsUtilFillGamePresenceDetail(&detail, curSnap);
		gameHolder->SendMyPresenceDetailToProcess(self->m_processId, &detail);
	}
	if (partyChanged != 0) {
		NpImpsPartyPresence party;
		npImpsUtilFillPartyPresence(&party, curSnap);
		gameHolder->SendMyPartyPresenceToProcess(self->m_processId, &party);
	}
}

/* 0x812F6DBA */
void NpImpsProcessHsm::OnSignedInFriendList(int eventType, const SceNpId *npIds,
					    NpImpsCacheFriendPtr **handles, SceSize count,
					    void *userArg)
{
	(void)npIds;
	NpImpsProcessHsm *self = static_cast<NpImpsSignedInListener *>(userArg)->m_owner;
	NpImpsUtilSessionHolder *gameHolder = npImpsUtilGetGameSessionHolder();
	if (gameHolder == NULL || handles == NULL)
		return;

	if (eventType == 1 || eventType == 2 || eventType == 4) {
		for (SceSize idx = 0; idx < count; ++idx) {
			int relation = 0;
			SceUInt8 isNew = 0;
			SceNpId friendNpId;
			if (npImpsSvcGetFriendEntryRelation(handles[idx], &relation) >= 0 &&
			    npImpsSvcGetFriendEntryIsNew(handles[idx], &isNew) >= 0 &&
			    npImpsSvcGetFriendEntryNpId(handles[idx], &friendNpId) >= 0 &&
			    isNew != 0 && relation == 3) {
				gameHolder->SendFriendListToProcess(self->m_processId, 3,
								    &friendNpId);
			}
		}
	}

	for (SceSize idx = 0; idx < count; ++idx) {
		int relation = 0;
		SceNpId friendNpId;
		SceUInt8 isNew = 0;
		if (npImpsSvcGetFriendEntryRelation(handles[idx], &relation) >= 0 &&
		    npImpsSvcGetFriendEntryNpId(handles[idx], &friendNpId) >= 0 &&
		    npImpsSvcGetFriendEntryIsNew(handles[idx], &isNew) >= 0) {
			if (eventType == 4) {
				if (relation == 3)
					gameHolder->SendFriendRequestToProcess(self->m_processId, 6,
									       &friendNpId);
			} else if ((eventType == 1 || eventType == 2) && isNew != 0) {
				if (relation == 1)
					gameHolder->SendFriendRequestToProcess(self->m_processId, 4,
									       &friendNpId);
				else if (relation == 2)
					gameHolder->SendFriendRequestToProcess(self->m_processId, 5,
									       &friendNpId);
			}
		}
	}
}

/* 0x812F6F32 */
void NpImpsProcessHsm::OnSignedInFriendRemoved(const SceNpId *npIds, SceSize count, void *userArg)
{
	NpImpsProcessHsm *self = static_cast<NpImpsSignedInListener *>(userArg)->m_owner;
	NpImpsUtilSessionHolder *gameHolder = npImpsUtilGetGameSessionHolder();
	if (gameHolder == NULL)
		return;
	for (SceSize idx = 0; idx < count; ++idx)
		gameHolder->SendFriendListToProcess(self->m_processId, 4, &npIds[idx]);
}

/* 0x812F6F5C */
void NpImpsProcessHsm::OnSignedInFriendRequestRemoved(const SceNpId *npIds, SceSize count,
						      void *userArg)
{
	NpImpsProcessHsm *self = static_cast<NpImpsSignedInListener *>(userArg)->m_owner;
	NpImpsUtilSessionHolder *gameHolder = npImpsUtilGetGameSessionHolder();
	if (gameHolder == NULL)
		return;
	for (SceSize idx = 0; idx < count; ++idx)
		gameHolder->SendFriendRequestToProcess(self->m_processId, 7, &npIds[idx]);
}

/* 0x812F6F86 */
void NpImpsProcessHsm::OnSignedInBlockList(int eventType, const SceNpId *npIds, SceSize count,
					   void *userArg)
{
	NpImpsProcessHsm *self = static_cast<NpImpsSignedInListener *>(userArg)->m_owner;
	NpImpsUtilSessionHolder *gameHolder = npImpsUtilGetGameSessionHolder();
	if (gameHolder == NULL)
		return;

	int action = 0;
	if (eventType == 1 || eventType == 2)
		action = 3;
	else if (eventType == 3)
		action = 4;
	else
		return;

	for (SceSize idx = 0; idx < count; ++idx)
		gameHolder->SendBlockListToProcess(self->m_processId, action, &npIds[idx]);
}

/* 0x812F7056 */
void NpImpsProcessHsm::OnOnlineFriendContext(int eventType, NpImpsCacheFriendPtr *handle,
					     const SceNpId *npId, int contextState,
					     void *extra, void *userArg)
{
	(void)eventType;
	(void)handle;
	(void)extra;
	NpImpsProcessHsm *self = static_cast<NpImpsOnlineListener *>(userArg)->m_owner;
	NpImpsUtilSessionHolder *gameHolder = npImpsUtilGetGameSessionHolder();
	if (gameHolder != NULL)
		gameHolder->SendFriendContextToProcess(self->m_processId, contextState, npId);
}

static inline __attribute__((always_inline)) void buildBasicPresenceDetail(NpImpsGamePresenceDetail *outDetail,
				     const NpImpsSvcPresenceSnapshot *snapshot)
{
	sce_paf_memset(outDetail, 0, sizeof(*outDetail));
	outDetail->size = sizeof(*outDetail);
	outDetail->titleId = snapshot->titleId;
	outDetail->commId = snapshot->commId;
	outDetail->gamePresence.size = sizeof(outDetail->gamePresence);
	sce_paf_strncpy(outDetail->gamePresence.title, snapshot->titleName,
			sizeof(outDetail->gamePresence.title));
	outDetail->gamePresence.body = snapshot->gamePresence;
}

/* 0x812F707C */
static void sendOnlineFriendPresenceDetail(NpImpsProcessHsm *self, SceUInt32 diffMask,
					   const NpImpsSvcPresenceSnapshot *curSnap,
					   const SceNpId *npId)
{
	if ((diffMask & (NP_IMPS_DIFF_TITLE | NP_IMPS_DIFF_GAME_PRESENCE |
			 NP_IMPS_DIFF_CONTENT_INFO)) != 0) {
		NpImpsGamePresenceDetail detail;
		buildBasicPresenceDetail(&detail, curSnap);
		NpImpsUtilSessionHolder *gameHolder = npImpsUtilGetGameSessionHolder();
		if (gameHolder != NULL)
			gameHolder->SendFriendPresenceDetailToProcess(self->GetProcessId(), npId,
								     &detail);
	}
}

/* 0x812F7426 */
static void sendOnlinePlatformFriendPresenceDetail(NpImpsProcessHsm *self, SceUInt32 diffMask,
						   const NpImpsSvcPresenceSnapshot *curSnap,
						   const SceNpId *npId, int platform)
{
	if ((diffMask & (NP_IMPS_DIFF_TITLE | NP_IMPS_DIFF_GAME_PRESENCE |
			 NP_IMPS_DIFF_CONTENT_INFO)) != 0) {
		NpImpsGamePresenceDetail detail;
		buildBasicPresenceDetail(&detail, curSnap);
		NpImpsUtilSessionHolder *gameHolder = npImpsUtilGetGameSessionHolder();
		if (gameHolder != NULL) {
			gameHolder->SendPlatformFriendPresenceToProcess(self->GetProcessId(), npId,
									&detail, platform);
		}
	}
}

/* 0x812F7122 */
void NpImpsProcessHsm::OnOnlineFriendPresence(int eventType, NpImpsCacheFriendPtr *handle,
					      const SceNpId *npId,
					      const NpImpsSvcPresenceSnapshot *curSnap,
					      const NpImpsSvcPresenceSnapshot *prevSnap,
					      SceUInt32 diffMask, void *userArg)
{
	(void)handle;
	NpImpsProcessHsm *self = static_cast<NpImpsOnlineListener *>(userArg)->m_owner;
	NpImpsUtilSessionHolder *gameHolder = npImpsUtilGetGameSessionHolder();
	if (gameHolder == NULL)
		return;

	if (eventType == 1) {
		gameHolder->SendFriendCommIdToProcess(self->m_processId, npId, &curSnap->commId);

		NpImpsGamePresenceDetail detail;
		buildBasicPresenceDetail(&detail, curSnap);
		gameHolder->SendFriendPresenceDetailToProcess(self->m_processId, npId, &detail);

		NpImpsGamePresenceWithTitle presence;
		sce_paf_memset(&presence, 0, sizeof(presence));
		presence.size = sizeof(presence);
		sce_paf_strncpy(presence.title, curSnap->titleName, sizeof(presence.title));
		presence.body = curSnap->gamePresence;
		gameHolder->SendFriendGamePresenceToProcess(self->m_processId, npId,
							    &curSnap->commId, &prevSnap->commId,
							    1, &presence);

		gameHolder->SendFriendPartyPresenceToProcess(self->m_processId, npId,
							     &curSnap->partyPresence);
		return;
	}

	if (eventType == 2) {
		if ((diffMask & NP_IMPS_DIFF_COMM_ID) != 0)
			gameHolder->SendFriendCommIdToProcess(self->m_processId, npId,
							      &curSnap->commId);

		sendOnlineFriendPresenceDetail(self, diffMask, curSnap, npId);

		if ((diffMask & (NP_IMPS_DIFF_TITLE | NP_IMPS_DIFF_COMM_ID |
				 NP_IMPS_DIFF_GAME_PRESENCE)) != 0) {
			NpImpsGamePresenceWithTitle presence;
			sce_paf_memset(&presence, 0, sizeof(presence));
			presence.size = sizeof(presence);
			sce_paf_strncpy(presence.title, curSnap->titleName, sizeof(presence.title));
			presence.body = curSnap->gamePresence;
			gameHolder->SendFriendGamePresenceToProcess(self->m_processId, npId,
								    &curSnap->commId,
								    &prevSnap->commId, 0,
								    &presence);
		}

		if ((diffMask & NP_IMPS_DIFF_PARTY_PRESENCE) != 0) {
			gameHolder->SendFriendPartyPresenceToProcess(self->m_processId, npId,
								     &curSnap->partyPresence);
		}
	}
}

/* 0x812F7302 */
void NpImpsProcessHsm::OnOnlineInGameDataMessage(int eventType, const SceNpId *senderNpId,
						 const NpImpsSvcInGameDataPayload *payload,
						 void *userArg)
{
	(void)eventType;
	NpImpsProcessHsm *self = static_cast<NpImpsOnlineListener *>(userArg)->m_owner;
	NpImpsUtilSessionHolder *gameHolder = npImpsUtilGetGameSessionHolder();
	if (gameHolder == NULL)
		return;

	SceUInt32 sdkVersion = 0;
	if (vshKernelGetCompiledSdkVersionByPid(self->m_processId, &sdkVersion) < 0)
		return;

	if (sdkVersion < 0x01600000u && sceNpGetPlatformType(senderNpId) != 2)
		return;

	NpImpsSvcInGameDataPayload adjusted;
	sce_paf_memset(&adjusted, 0, sizeof(adjusted));
	adjusted.commId = payload->commId;

	if (sdkVersion >= 0x02000000u) {
		sce_paf_memcpy(adjusted.data, payload->data, sizeof(adjusted.data));
		adjusted.dataSize = payload->dataSize;
	} else {
		/* Pre-2.00 SDK games expect a 128-byte data buffer followed immediately by size */
		struct LegacyInGameDataBody {
			SceUInt8 data[128];
			SceSize size;
		};
		LegacyInGameDataBody legacy;
		sce_paf_memset(&legacy, 0, sizeof(legacy));
		sce_paf_memcpy(legacy.data, payload->data, sizeof(legacy.data));
		legacy.size = payload->dataSize;
		sce_paf_memcpy(adjusted.data, &legacy, sizeof(legacy));
	}

	if (sceNpGetPlatformType(senderNpId) >= 0)
		gameHolder->SendInGameDataToProcess(self->m_processId, senderNpId, &adjusted);
}

/* 0x812F74D2 */
void NpImpsProcessHsm::OnOnlinePlatformFriendPresence(int eventType, NpImpsCacheFriendPtr *handle,
						      const SceNpId *npId,
						      const NpImpsSvcPresenceSnapshot *curSnap,
						      const NpImpsSvcPresenceSnapshot *prevSnap,
						      SceUInt32 diffMask, int platform,
						      void *userArg)
{
	(void)handle;
	(void)prevSnap;
	NpImpsProcessHsm *self = static_cast<NpImpsOnlineListener *>(userArg)->m_owner;
	NpImpsUtilSessionHolder *gameHolder = npImpsUtilGetGameSessionHolder();
	if (gameHolder == NULL)
		return;

	if (eventType == 1) {
		NpImpsGamePresenceDetail detail;
		buildBasicPresenceDetail(&detail, curSnap);
		gameHolder->SendPlatformFriendPresenceToProcess(self->m_processId, npId,
								&detail, platform);
	} else if (eventType == 2) {
		sendOnlinePlatformFriendPresenceDetail(self, diffMask, curSnap, npId, platform);
	}
}

/* ============================================================================
 * NpImpsUtilMpState thread implementation (0x812F4C44..0x812F5833)
 * ============================================================================ */

inline __attribute__((always_inline)) NpImpsUtilMpState::NpImpsUtilMpState()
	: paf::thread::Thread(120, 12288, "SceNpImpsUtilMPState", NULL),
	  m_mapMutex("SceNpImpsUtilMPStateMtx", 0),
	  m_condMutex("SceNpImpsUtilMPStateCMtx", 0),
	  m_cond(m_condMutex, "SceNpImpsUtilMPStateCMtx", 0),
	  m_queueMutex("SceNpImpsUtilMPStateQMtx", 0)
{
}

inline __attribute__((always_inline)) NpImpsProcessHsm *NpImpsUtilMpState::FindProcessLocked(SceUID processId)
{
	NpImpsMap<SceUID, NpImpsProcessHsm *, NpImpsUtilAlloc>::iterator it =
		m_processes.find(processId);
	if (it == m_processes.end())
		return NULL;
	return it->second;
}

/* 0x812F4D94 */
int NpImpsUtilMpState::OnProcessCreated(SceUID processId, int appId)
{
	m_mapMutex.Lock();

	void *hsmMem = npImpsUtilMalloc(sizeof(NpImpsProcessHsm));
	if (hsmMem == NULL) {
		m_mapMutex.Unlock();
		return NP_IMPS_UTIL_ERROR_OUT_OF_MEMORY;
	}
	NpImpsProcessHsm *hsm = new (hsmMem) NpImpsProcessHsm(processId, appId, this);
	m_processes.insert(paf::pair<SceUID, NpImpsProcessHsm *>(processId, hsm));

	m_mapMutex.Unlock();
	return 0;
}

/* 0x812F4E3C */
int NpImpsUtilMpState::RemoveProcess(SceUID processId)
{
	m_mapMutex.Lock();
	NpImpsMap<SceUID, NpImpsProcessHsm *, NpImpsUtilAlloc>::iterator it =
		m_processes.find(processId);
	if (it != m_processes.end()) {
		NpImpsProcessHsm *hsm = it->second;
		m_processes.erase(it);
		hsm->~NpImpsProcessHsm();
		npImpsUtilFree(hsm);
		m_mapMutex.Unlock();
		return 0;
	}
	m_mapMutex.Unlock();
	return NP_IMPS_UTIL_ERROR_INTERNAL;
}

/* 0x812F4EE8 */
int NpImpsUtilMpState::PostEvent(int eventId, SceUID processId, int errorCode)
{
	m_queueMutex.Lock();
	EventItem item;
	item.eventId = eventId;
	item.processId = processId;
	item.errorCode = errorCode;
	m_eventQueue.push_back(item);
	m_cond.Notify();
	m_queueMutex.Unlock();
	return 0;
}

/* 0x812F4F84 */
__attribute__((noinline)) int NpImpsUtilMpState::PostProcessEvent(int eventId, SceUID processId)
{
	return PostEvent(eventId, processId, 0);
}

/* 0x812F4FB4 */
__attribute__((noinline)) int NpImpsUtilMpState::PostProcessErrorEvent(int eventId, SceUID processId, int errorCode)
{
	return PostEvent(eventId, processId, errorCode);
}

/* 0x812F4FE2 */
int NpImpsUtilMpState::PostGlobalEvent(int eventId, int errorCode)
{
	return PostEvent(eventId, 0, errorCode);
}

/* 0x812F5460 */
bool NpImpsUtilMpState::PopEvent(EventItem *outItem, SceUInt32 *outRemaining)
{
	m_queueMutex.Lock();
	if (m_eventQueue.empty()) {
		*outRemaining = 0;
		m_queueMutex.Unlock();
		return false;
	}

	*outItem = m_eventQueue.front();
	m_eventQueue.pop_front();
	*outRemaining = static_cast<SceUInt32>(m_eventQueue.size());
	m_queueMutex.Unlock();
	return true;
}

/* 0x812F5012 */
int NpImpsUtilMpState::GetServiceState(SceUID processId, int *outState, SceUInt8 rawMode)
{
	m_mapMutex.Lock();
	NpImpsProcessHsm *hsm = FindProcessLocked(processId);
	if (hsm == NULL) {
		m_mapMutex.Unlock();
		return NP_IMPS_UTIL_ERROR_INTERNAL;
	}
	*outState = hsm->GetServiceState(rawMode);
	m_mapMutex.Unlock();
	return 0;
}

/* 0x812F508E */
int NpImpsUtilMpState::LockProcess(SceUID processId)
{
	m_mapMutex.Lock();
	NpImpsProcessHsm *hsm = FindProcessLocked(processId);
	if (hsm == NULL) {
		m_mapMutex.Unlock();
		return NP_IMPS_UTIL_ERROR_INTERNAL;
	}
	hsm->LockState();
	m_mapMutex.Unlock();
	return 0;
}

/* 0x812F50F6 */
int NpImpsUtilMpState::UnlockProcess(SceUID processId)
{
	m_mapMutex.Lock();
	NpImpsProcessHsm *hsm = FindProcessLocked(processId);
	if (hsm == NULL) {
		m_mapMutex.Unlock();
		return NP_IMPS_UTIL_ERROR_INTERNAL;
	}
	hsm->UnlockState();
	m_mapMutex.Unlock();
	return 0;
}

/* 0x812F5152 */
int NpImpsUtilMpState::SetPendingGamePresence(SceUID processId,
					      const NpImpsGamePresenceInput *input)
{
	int state = 0;
	int ret = LockProcess(processId);
	if (ret < 0)
		return ret;
	ret = GetServiceState(processId, &state, 0);
	if (ret >= 0) {
		switch (state) {
		case 1:
			ret = (int)0x80551C06u;
			break;
		case 2: {
			NpImpsProcessHsm *hsm = FindProcessLocked(processId);
			if (hsm == NULL)
				ret = (int)0x80551C01u;
			else
				hsm->QueueSetGamePresence(input);
			break;
		}
		case 3:
			ret = npImpsSvcSetGamePresence(processId, input);
			break;
		default:
			ret = (int)0x80551C01u;
			break;
		}
	}
	UnlockProcess(processId);
	return ret;
}

/* 0x812F522E */
int NpImpsUtilMpState::ClearPendingGamePresence(SceUID processId)
{
	int state = 0;
	int ret = LockProcess(processId);
	if (ret < 0)
		return ret;
	ret = GetServiceState(processId, &state, 0);
	if (ret >= 0) {
		switch (state) {
		case 1:
			ret = (int)0x80551C06u;
			break;
		case 2: {
			NpImpsProcessHsm *hsm = FindProcessLocked(processId);
			if (hsm == NULL)
				ret = (int)0x80551C01u;
			else
				hsm->QueueClearGamePresence();
			break;
		}
		case 3:
			ret = npImpsSvcClearGamePresence();
			break;
		default:
			ret = (int)0x80551C01u;
			break;
		}
	}
	UnlockProcess(processId);
	return ret;
}

/* 0x812F52FA */
__attribute__((noinline)) int NpImpsUtilMpState::SetConnectError(SceUID processId, int errorCode)
{
	m_mapMutex.Lock();
	NpImpsProcessHsm *hsm = FindProcessLocked(processId);
	if (hsm != NULL && LockProcess(processId) >= 0) {
		int state = 0;
		if (GetServiceState(processId, &state, 0) >= 0) {
			if (state == NP_IMPS_SVC_STATE_ONLINE) {
				completeEnterOnlineAsync(processId, errorCode);
			} else {
				m_connectErrors.insert(paf::pair<SceUID, int>(processId, errorCode));
			}
		}
		UnlockProcess(processId);
	}
	m_mapMutex.Unlock();
	return 0;
}

/* 0x812F53BE */
int NpImpsUtilMpState::TakeConnectError(SceUID processId, int *outErrorCode)
{
	m_mapMutex.Lock();
	NpImpsMap<SceUID, int, NpImpsUtilAlloc>::iterator it =
		m_connectErrors.find(processId);
	if (it != m_connectErrors.end()) {
		*outErrorCode = it->second;
		m_connectErrors.erase(it);
		m_mapMutex.Unlock();
		return 0;
	}
	m_mapMutex.Unlock();
	return NP_IMPS_UTIL_ERROR_INTERNAL;
}

/* 0x812F54BC */
__attribute__((noinline)) int NpImpsUtilMpState::DispatchBroadcastEvent(int eventId, int errorCode)
{
	m_mapMutex.Lock();
	NpImpsMap<SceUID, NpImpsProcessHsm *, NpImpsUtilAlloc>::iterator it =
		m_processes.begin();
	while (it != m_processes.end()) {
		SceUID pid = it->first;
		NpImpsProcessHsm *hsm = it->second;
		++it;
		hsm->DispatchEvent(eventId, errorCode);
		if (hsm->IsEnded())
			RemoveProcess(pid);
	}
	m_mapMutex.Unlock();
	return 0;
}

/* 0x812F561C */
__attribute__((noinline)) int NpImpsUtilMpState::DispatchProcessEvent(int eventId, SceUID processId, int errorCode)
{
	m_mapMutex.Lock();
	NpImpsProcessHsm *hsm = FindProcessLocked(processId);
	if (hsm == NULL) {
		m_mapMutex.Unlock();
		return NP_IMPS_UTIL_ERROR_INTERNAL;
	}
	hsm->DispatchEvent(eventId, errorCode);
	if (hsm->IsEnded())
		RemoveProcess(processId);
	m_mapMutex.Unlock();
	return 0;
}

/* 0x812F5754 */
void NpImpsUtilMpState::EntryFunction()
{
	m_condMutex.Lock();
	while (!IsCanceled()) {
		m_cond.Wait(0);
		m_condMutex.Unlock();

		while (true) {
			EventItem ev;
			SceUInt32 remaining = 0;
			if (!PopEvent(&ev, &remaining))
				break;

			int ret = 0;
			if (ev.processId != 0)
				ret = DispatchProcessEvent(ev.eventId, ev.processId, ev.errorCode);
			else
				ret = DispatchBroadcastEvent(ev.eventId, ev.errorCode);
			if (ret < 0)
				break;
			if (remaining == 0)
				break;
		}

		m_condMutex.Lock();
	}

	EventItem drainEv;
	SceUInt32 drainRem = 0;
	while (PopEvent(&drainEv, &drainRem)) {
		if (drainRem == 0)
			break;
	}
	m_condMutex.Unlock();
}

/* 0x812F4C44 */
int npImpsUtilMpStateStart(void)
{
	void *mem = npImpsUtilMalloc(sizeof(NpImpsUtilMpState));
	if (mem == NULL)
		return NP_IMPS_UTIL_ERROR_OUT_OF_MEMORY;

	s_mpStateThread = new (mem) NpImpsUtilMpState();
	int ret = s_mpStateThread->Start();
	if (ret < 0) {
		s_mpStateThread->~NpImpsUtilMpState();
		npImpsUtilFree(s_mpStateThread);
		s_mpStateThread = NULL;
	}
	return ret;
}

/* 0x812F4D5E */
int npImpsUtilMpStateStop(void)
{
	if (s_mpStateThread == NULL)
		return 0;

	s_mpStateThread->Cancel();
	s_mpStateThread->Join();
	s_mpStateThread->~NpImpsUtilMpState();
	npImpsUtilFree(s_mpStateThread);
	s_mpStateThread = NULL;
	return 0;
}

int npImpsUtilMpStatePostProcessEvent(NpImpsUtilMpState *mpState, int eventId, SceUID processId)
{
	if (mpState == NULL)
		return NP_IMPS_UTIL_ERROR_NOT_INITIALIZED;
	return mpState->PostProcessEvent(eventId, processId);
}

int npImpsUtilMpStatePostGlobalEvent(NpImpsUtilMpState *mpState, int eventId, int errorCode)
{
	if (mpState == NULL)
		return NP_IMPS_UTIL_ERROR_NOT_INITIALIZED;
	return mpState->PostGlobalEvent(eventId, errorCode);
}

/* ============================================================================
 * Initial event snapshot replay for newly registered sessions (0x812F7E1C..0x812F7FCF,
 * 0x8143CF18..0x8143D91F)
 * ============================================================================ */

/* 0x8143D5A8 */
static int replayFriendAndRequestLists(NpImpsUtilSessionHolder *holder, IPMI::Session *session,
				       NpImpsCacheFriendPtr **handles, SceUInt32 count)
{
	SceNpId emptyNpId;
	sce_paf_memset(&emptyNpId, 0, sizeof(emptyNpId));
	holder->SendFriendListToSession(session, 0, &emptyNpId);

	int ret = 0;
	for (SceUInt32 idx = 0; idx < count; ++idx) {
		int relation = 0;
		ret = npImpsSvcGetFriendEntryRelation(handles[idx], &relation);
		if (ret >= 0 && relation == 3) {
			SceNpId friendNpId;
			ret = npImpsSvcGetFriendEntryNpId(handles[idx], &friendNpId);
			if (ret >= 0)
				holder->SendFriendListToSession(session, 1, &friendNpId);
		}
	}
	holder->SendFriendListToSession(session, 2, &emptyNpId);

	holder->SendFriendRequestToSession(session, 0, &emptyNpId);
	for (SceUInt32 idx = 0; idx < count; ++idx) {
		int relation = 0;
		ret = npImpsSvcGetFriendEntryRelation(handles[idx], &relation);
		if (ret >= 0) {
			SceNpId friendNpId;
			ret = npImpsSvcGetFriendEntryNpId(handles[idx], &friendNpId);
			if (ret >= 0) {
				if (relation == 1)
					holder->SendFriendRequestToSession(session, 1, &friendNpId);
				else if (relation == 2)
					holder->SendFriendRequestToSession(session, 2, &friendNpId);
			}
		}
	}
	holder->SendFriendRequestToSession(session, 3, &emptyNpId);
	return ret;
}

/* 0x8143CF18 */
static int replayFriendPresencesOffline(NpImpsUtilSessionHolder *holder, IPMI::Session *session,
					NpImpsCacheFriendPtr **handles, SceUInt32 count)
{
	int ret = 0;
	for (SceUInt32 idx = 0; idx < count; ++idx) {
		int relation = 0;
		ret = npImpsSvcGetFriendEntryRelation(handles[idx], &relation);
		if (ret < 0 || relation != 3)
			continue;

		SceNpId friendNpId;
		ret = npImpsSvcGetFriendEntryNpId(handles[idx], &friendNpId);
		if (ret < 0)
			continue;

		NpImpsSvcPresenceSnapshot emptySnap;
		sce_paf_memset(&emptySnap, 0, sizeof(emptySnap));

		NpImpsGamePresenceDetail detail;
		buildBasicPresenceDetail(&detail, &emptySnap);
		holder->SendFriendPresenceDetailToSession(session, &friendNpId, &detail);
		holder->SendFriendCommIdToSession(session, &friendNpId, &emptySnap.commId);

		NpImpsGamePresenceWithTitle presence;
		sce_paf_memset(&presence, 0, sizeof(presence));
		presence.size = sizeof(presence);
		holder->SendFriendGamePresenceToSession(session, &friendNpId,
							&emptySnap.commId, &emptySnap.commId,
							1, &presence);
		holder->SendFriendPartyPresenceToSession(session, &friendNpId,
							 &emptySnap.partyPresence);

		for (int platform = 2; platform > 0; --platform)
			holder->SendPlatformFriendPresenceToSession(session, &friendNpId,
								    &detail, platform);
	}
	return ret;
}

/* 0x8143D184 */
static __attribute__((noinline)) int replayFriendPresencesOnline(NpImpsUtilSessionHolder *holder, IPMI::Session *session,
				       NpImpsCacheFriendPtr **handles, SceUInt32 count)
{
	int ret = 0;
	for (SceUInt32 idx = 0; idx < count; ++idx) {
		int relation = 0;
		ret = npImpsSvcGetFriendEntryRelation(handles[idx], &relation);
		if (ret < 0 || relation != 3)
			continue;

		SceNpId friendNpId;
		ret = npImpsSvcGetFriendEntryNpId(handles[idx], &friendNpId);
		if (ret < 0)
			continue;

		NpImpsSvcPresenceSnapshot snap;
		sce_paf_memset(&snap, 0, sizeof(snap));
		ret = npImpsSvcGetFriendPresenceByHandle(handles[idx], &snap);
		if (ret < 0)
			continue;

		NpImpsGamePresenceDetail detail;
		npImpsUtilFillGamePresenceDetail(&detail, &snap);
		holder->SendFriendPresenceDetailToSession(session, &friendNpId, &detail);
		holder->SendFriendCommIdToSession(session, &friendNpId, &snap.commId);

		NpImpsGamePresenceWithTitle presence;
		sce_paf_memset(&presence, 0, sizeof(presence));
		presence.size = sizeof(presence);
		sce_paf_strncpy(presence.title, snap.titleName, sizeof(presence.title));
		presence.body = snap.gamePresence;
		holder->SendFriendGamePresenceToSession(session, &friendNpId,
							&snap.commId, &snap.commId, 1, &presence);
		holder->SendFriendPartyPresenceToSession(session, &friendNpId, &snap.partyPresence);

		for (int platform = 2; platform > 0; --platform) {
			NpImpsSvcPresenceSnapshot platSnap;
			sce_paf_memset(&platSnap, 0, sizeof(platSnap));
			ret = npImpsSvcGetFriendPresenceByPlatform(handles[idx], &platSnap,
								   platform);
			if (ret >= 0) {
				NpImpsGamePresenceDetail platDetail;
				npImpsUtilFillGamePresenceDetail(&platDetail, &platSnap);
				holder->SendPlatformFriendPresenceToSession(session, &friendNpId,
									    &platDetail, platform);
			}
		}
	}
	return ret;
}

/* 0x812F7E1C / 0x8143D6E4 */
static __attribute__((noinline)) int replayInitialFriendSnapshot(IPMI::Session *session, NpImpsUtilSessionHolder *holder,
								 SceUInt8 checkProcessState)
{
	int globalState = 0;
	int ret = npImpsSvcGetServiceState(&globalState);
	if (ret < 0)
		return ret;

	NpImpsCacheFriendPtr **handles = NULL;
	SceUInt32 count = 0;
	if (globalState == NP_IMPS_SVC_STATE_SIGNED_IN || globalState == NP_IMPS_SVC_STATE_ONLINE) {
		ret = npImpsSvcSnapshotFriendHandles(&handles, &count, npImpsUtilMalloc);
		if (ret < 0)
			return ret;
	}

	replayFriendAndRequestLists(holder, session, handles, count);

	int effectiveState = globalState;
	if (checkProcessState != 0) {
		effectiveState = npImpsUtilGetProcessServiceState(npImpsUtilGetServerContext(),
								  session->getProcessId());
	}

	if (globalState == NP_IMPS_SVC_STATE_ONLINE && effectiveState == NP_IMPS_SVC_STATE_ONLINE) {
		for (SceUInt32 idx = 0; idx < count; ++idx) {
			int relation = 0;
			SceNpId friendNpId;
			if (npImpsSvcGetFriendEntryRelation(handles[idx], &relation) >= 0 &&
			    relation == 3 &&
			    npImpsSvcGetFriendEntryNpId(handles[idx], &friendNpId) >= 0) {
				int ctxState = 0;
				if (npImpsSvcGetFriendContextByNpId(&friendNpId, &ctxState) >= 0)
					holder->SendFriendContextToSession(session, ctxState,
									   &friendNpId);
			}
		}
		ret = replayFriendPresencesOnline(holder, session, handles, count);
	} else {
		for (SceUInt32 idx = 0; idx < count; ++idx) {
			int relation = 0;
			SceNpId friendNpId;
			if (npImpsSvcGetFriendEntryRelation(handles[idx], &relation) >= 0 &&
			    relation == 3 &&
			    npImpsSvcGetFriendEntryNpId(handles[idx], &friendNpId) >= 0) {
				holder->SendFriendContextToSession(session, 0, &friendNpId);
			}
		}
		ret = replayFriendPresencesOffline(holder, session, handles, count);
	}

	if (globalState == NP_IMPS_SVC_STATE_SIGNED_IN || globalState == NP_IMPS_SVC_STATE_ONLINE)
		ret = npImpsSvcReleaseFriendHandles(handles, count, npImpsUtilFree);

	return ret;
}

/* 0x812F7E28 / 0x8143D850 */
static int replayInitialBlockList(IPMI::Session *session, NpImpsUtilSessionHolder *holder)
{
	SceNpId emptyNpId;
	sce_paf_memset(&emptyNpId, 0, sizeof(emptyNpId));
	holder->SendBlockListToSession(session, 0, &emptyNpId);

	int globalState = 0;
	int ret = npImpsSvcGetServiceState(&globalState);
	if (ret < 0)
		return ret;

	if (globalState == NP_IMPS_SVC_STATE_SIGNED_IN || globalState == NP_IMPS_SVC_STATE_ONLINE) {
		SceUInt32 blockCount = 0;
		ret = npImpsSvcGetBlockListCount(&blockCount, 0);
		if (ret < 0)
			return ret;

		for (SceUInt32 idx = 0; idx < blockCount; ++idx) {
			SceNpId blockedNpId;
			SceUInt32 fetched = 0;
			ret = npImpsSvcGetBlockListEntries(idx, &blockedNpId, 1, &fetched, 0);
			if (ret < 0)
				return ret;
			if (fetched != 1)
				return NP_IMPS_UTIL_ERROR_INTERNAL;
			holder->SendBlockListToSession(session, 1, &blockedNpId);
		}
	}

	holder->SendBlockListToSession(session, 2, &emptyNpId);
	return ret;
}

/* 0x812F7E30 */
static int replayInitialServiceState(IPMI::Session *session, NpImpsUtilSessionHolder *holder)
{
	int procState = 0;
	int ret = npImpsUtilMpStateGetServiceState(s_mpStateThread, session->getProcessId(),
						   &procState, 0);
	if (ret >= 0) {
		holder->SendServiceStateToSession(session, procState, 0);
		return 0;
	}
	return ret;
}

/* 0x812F7E8A */
static int replayInitialMyOnlineStatus(IPMI::Session *session, NpImpsUtilSessionHolder *holder)
{
	int globalState = 0;
	int status = NP_IMPS_SVC_ONLINE_OFFLINE;
	int ret = npImpsSvcGetServiceState(&globalState);
	if (ret < 0)
		return ret;

	if (globalState == NP_IMPS_SVC_STATE_SIGNED_IN || globalState == NP_IMPS_SVC_STATE_ONLINE) {
		ret = npImpsSvcGetMyOnlineStatus(&status);
		if (ret < 0)
			return ret;
	}
	holder->SendMyOnlineStatusToSession(session, status);
	return 0;
}

/* 0x812F7EDE */
static int replayInitialMyPresenceDetail(IPMI::Session *session, NpImpsUtilSessionHolder *holder)
{
	NpImpsSvcPresenceSnapshot snap;
	sce_paf_memset(&snap, 0, sizeof(snap));

	int globalState = 0;
	int ret = npImpsSvcGetServiceState(&globalState);
	if (ret < 0)
		return ret;

	if (globalState == NP_IMPS_SVC_STATE_SIGNED_IN || globalState == NP_IMPS_SVC_STATE_ONLINE) {
		ret = npImpsSvcGetMyPresence(&snap);
		if (ret < 0)
			return ret;
	}

	NpImpsGamePresenceDetail detail;
	npImpsUtilFillGamePresenceDetail(&detail, &snap);
	holder->SendMyPresenceDetailToSession(session, &detail);
	return 0;
}

/* 0x812F7F56 */
static int replayInitialMyPartyPresence(IPMI::Session *session, NpImpsUtilSessionHolder *holder)
{
	NpImpsSvcPresenceSnapshot snap;
	sce_paf_memset(&snap, 0, sizeof(snap));

	int globalState = 0;
	int ret = npImpsSvcGetServiceState(&globalState);
	if (ret < 0)
		return ret;

	if (globalState == NP_IMPS_SVC_STATE_SIGNED_IN || globalState == NP_IMPS_SVC_STATE_ONLINE) {
		ret = npImpsSvcGetMyPresence(&snap);
		if (ret < 0)
			return ret;
	}

	NpImpsPartyPresence party;
	npImpsUtilFillPartyPresence(&party, &snap);
	holder->SendMyPartyPresenceToSession(session, &party);
	return 0;
}

/* 0x812F5834 */
static int lockSnapshotStores(IPMI::Session *session, int *outGlobalState)
{
	SceUID processId = session->getProcessId();
	int ret = s_mpStateThread->LockProcess(processId);
	if (ret < 0)
		return ret;

	ret = npImpsSvcLockServiceState();
	if (ret < 0) {
		s_mpStateThread->UnlockProcess(processId);
		return ret;
	}

	ret = npImpsSvcGetServiceState(outGlobalState);
	if (ret < 0) {
		npImpsSvcUnlockServiceState();
		s_mpStateThread->UnlockProcess(processId);
		return ret;
	}

	if (*outGlobalState != NP_IMPS_SVC_STATE_SIGNED_IN &&
	    *outGlobalState != NP_IMPS_SVC_STATE_ONLINE) {
		return 0;
	}

	ret = npImpsSvcLockOnlineStatus();
	if (ret >= 0) {
		ret = npImpsSvcLockMyPresence();
		if (ret >= 0) {
			ret = npImpsSvcLockFriendStore();
			if (ret >= 0) {
				ret = npImpsSvcLockBlockStore();
				if (ret >= 0)
					return 0;
				npImpsSvcUnlockFriendStore();
			}
			npImpsSvcUnlockMyPresence();
		}
		npImpsSvcUnlockOnlineStatus();
	}

	npImpsSvcUnlockServiceState();
	s_mpStateThread->UnlockProcess(processId);
	return ret;
}

static inline __attribute__((always_inline)) void unlockSnapshotStores(IPMI::Session *session, int globalState)
{
	if (globalState == NP_IMPS_SVC_STATE_SIGNED_IN || globalState == NP_IMPS_SVC_STATE_ONLINE) {
		npImpsSvcUnlockBlockStore();
		npImpsSvcUnlockFriendStore();
		npImpsSvcUnlockMyPresence();
		npImpsSvcUnlockOnlineStatus();
	}
	npImpsSvcUnlockServiceState();
	s_mpStateThread->UnlockProcess(session->getProcessId());
}

/* 0x812F7E1C */
static int replayInitialFriendSnapshotWrapper(IPMI::Session *session,
					      NpImpsUtilSessionHolder *holder,
					      SceUInt8 checkProcessState)
{
	return replayInitialFriendSnapshot(session, holder, checkProcessState);
}

/* 0x812F7E28 */
static int replayInitialBlockListWrapper(IPMI::Session *session, NpImpsUtilSessionHolder *holder)
{
	return replayInitialBlockList(session, holder);
}

static inline __attribute__((always_inline)) int replayAllInitialSnapshots(IPMI::Session *session, NpImpsUtilSessionHolder *holder,
				     SceUInt8 checkProcessState)
{
	int ret = replayInitialServiceState(session, holder);
	if (ret >= 0)
		ret = replayInitialMyOnlineStatus(session, holder);
	if (ret >= 0)
		ret = replayInitialMyPresenceDetail(session, holder);
	if (ret >= 0)
		ret = replayInitialMyPartyPresence(session, holder);
	if (ret >= 0)
		ret = replayInitialFriendSnapshotWrapper(session, holder, checkProcessState);
	if (ret >= 0)
		ret = replayInitialBlockListWrapper(session, holder);
	return ret;
}

/* ============================================================================
 * IPC method handlers (0x812F58EE..0x812F6CE3)
 * ============================================================================ */

/* 0x812F58EE */
int npImpsUtilHandleRegisterGameEvents(IPMI::Session *session,
				       const SceUInt8 mask[NP_IMPS_UTIL_EVENT_COUNT])
{
	int globalState = 0;
	int ret = lockSnapshotStores(session, &globalState);
	if (ret < 0)
		return ret;

	NpImpsUtilSessionHolder *gameHolder = npImpsUtilGetGameSessionHolder();
	ret = gameHolder->RegisterSession(session, mask);
	if (ret >= 0) {
		ret = replayAllInitialSnapshots(session, gameHolder, 1);
		if (ret < 0)
			gameHolder->UnregisterSession(session);
	}

	unlockSnapshotStores(session, globalState);
	return ret;
}

/* 0x812F5A14 */
int npImpsUtilHandleUnregisterGameEvents(IPMI::Session *session)
{
	return npImpsUtilGetGameSessionHolder()->UnregisterSession(session);
}

/* 0x812F5A2A */
int npImpsUtilHandleRegisterSystemEvents(IPMI::Session *session,
					 const SceUInt8 mask[NP_IMPS_UTIL_EVENT_COUNT])
{
	int globalState = 0;
	int ret = lockSnapshotStores(session, &globalState);
	if (ret < 0)
		return ret;

	NpImpsUtilSessionHolder *sysHolder = npImpsUtilGetSystemSessionHolder();
	ret = sysHolder->RegisterSession(session, mask);
	if (ret >= 0) {
		ret = replayAllInitialSnapshots(session, sysHolder, 0);
		if (ret < 0)
			sysHolder->UnregisterSession(session);
	}

	unlockSnapshotStores(session, globalState);
	return ret;
}

/* 0x812F5B50 */
int npImpsUtilHandleUnregisterSystemEvents(IPMI::Session *session)
{
	return npImpsUtilGetSystemSessionHolder()->UnregisterSession(session);
}

/* 0x812F5B66 */
int npImpsUtilHandleResyncSystemEvents(IPMI::Session *session)
{
	int globalState = 0;
	int ret = lockSnapshotStores(session, &globalState);
	if (ret < 0)
		return ret;

	ret = replayAllInitialSnapshots(session, npImpsUtilGetSystemSessionHolder(), 0);
	unlockSnapshotStores(session, globalState);
	return ret;
}

/* 0x812F5C22 */
int npImpsUtilHandleCreateRosterCtx(IPMI::Session *session, SceUInt32 *outCtxId)
{
	NpImpsUtilAsyncRelayMgr *relayMgr = NpImpsUtilAsyncRelayMgr::GetInstance();
	int ret = npImpsSvcCreateContext(outCtxId);
	if (ret < 0)
		return ret;

	ret = relayMgr->AddProcessContext(session->getProcessId(), *outCtxId);
	if (ret < 0) {
		npImpsSvcDestroyContext(*outCtxId);
		*outCtxId = 0;
		return ret;
	}
	return 0;
}

/* 0x812F5C68 */
int npImpsUtilHandleDestroyRosterCtx(IPMI::Session *session, const SceUInt32 *ctxId)
{
	NpImpsUtilAsyncRelayMgr *relayMgr = NpImpsUtilAsyncRelayMgr::GetInstance();
	relayMgr->RemoveProcessContext(session->getProcessId(), *ctxId);
	return npImpsSvcDestroyContext(*ctxId);
}

/* 0x812F5C8E */
int npImpsUtilHandleAbortRosterCtx(IPMI::Session *session, const SceUInt32 *ctxId)
{
	(void)session;
	return npImpsSvcAbortContext(*ctxId);
}

/* 0x812F5C98 */
int npImpsUtilHandleWaitRosterCtx(IPMI::Session *session, const SceUInt32 *ctxId)
{
	(void)session;
	return npImpsSvcWaitContext(*ctxId);
}

/* Roster async completion callbacks (0x812F5FEA..0x812F634F) */
typedef int (*NpImpsRosterReplySender)(IPMI::Session *session, SceUInt32 requestId, int status,
				       const SceUInt32 *contextId, const SceNpId *npId,
				       const int *resultCode);

static inline __attribute__((always_inline)) void finishRosterAsyncReply(NpImpsRosterReplySender replySender, SceUInt32 callbackIndex,
				   int result, SceUInt32 contextId, const SceNpId *npId)
{
	SceNpId npIdCopy = *npId;
	NpImpsUtilAsyncRelayMgr *relayMgr = NpImpsUtilAsyncRelayMgr::GetInstance();
	NpImpsAsyncRelayRecord rec;
	if (relayMgr->LookupContextRelay(contextId, &rec) >= 0) {
		if (replySender(rec.session, rec.requestId, 0, &contextId, &npIdCopy, &result) >= 0)
			npImpsUtilGetIpmiServer()->signalCallback(rec.session, callbackIndex);
		SceShell_794BF5BE(rec.netLockToken);
		relayMgr->UnregisterContextRelay(contextId);
	}
}

/* 0x812F5FEA */
static void onRequestFriendComplete(int result, SceUInt32 contextId, const SceNpId *npId)
{
	finishRosterAsyncReply(npImpsUtilSendRequestFriendReply, 0, result, contextId, npId);
}

/* 0x812F6146 */
static void onAcceptFriendComplete(int result, SceUInt32 contextId, const SceNpId *npId)
{
	finishRosterAsyncReply(npImpsUtilSendAcceptFriendReply, 1, result, contextId, npId);
}

/* 0x812F6098 */
static void onDeleteFriendComplete(int result, SceUInt32 contextId, const SceNpId *npId)
{
	finishRosterAsyncReply(npImpsUtilSendDeleteFriendReply, 2, result, contextId, npId);
}

/* 0x812F61F4 */
static void onAddBlockComplete(int result, SceUInt32 contextId, const SceNpId *npId)
{
	finishRosterAsyncReply(npImpsUtilSendAddBlockReply, 3, result, contextId, npId);
}

/* 0x812F62A2 */
static void onDeleteBlockComplete(int result, SceUInt32 contextId, const SceNpId *npId)
{
	finishRosterAsyncReply(npImpsUtilSendDeleteBlockReply, 4, result, contextId, npId);
}

/* 0x812F5CA2 */
int npImpsUtilHandleRequestFriendAsync(IPMI::Session *session, SceUInt32 requestId,
				       const SceUInt32 *ctxId, const SceNpId *npId,
				       const char *comment)
{
	NpImpsUtilAsyncRelayMgr *relayMgr = NpImpsUtilAsyncRelayMgr::GetInstance();
	int lockToken = SceShell_6B8772A2(session->getProcessId());
	if (lockToken < 0)
		return lockToken;

	NpImpsAsyncRelayRecord rec;
	rec.session = session;
	rec.requestId = requestId;
	rec.netLockToken = lockToken;

	int ret = relayMgr->RegisterContextRelay(*ctxId, &rec);
	if (ret < 0) {
		SceShell_794BF5BE(lockToken);
		return ret;
	}

	ret = npImpsSvcRequestFriend(*ctxId, npId, comment, onRequestFriendComplete);
	if (ret < 0) {
		ret = relayMgr->UnregisterContextRelay(*ctxId);
		SceShell_794BF5BE(lockToken);
	}
	return ret;
}

/* 0x812F5D36 */
int npImpsUtilHandleAcceptFriendAsync(IPMI::Session *session, SceUInt32 requestId,
				      const SceUInt32 *ctxId, const SceNpId *npId)
{
	NpImpsUtilAsyncRelayMgr *relayMgr = NpImpsUtilAsyncRelayMgr::GetInstance();
	int lockToken = SceShell_6B8772A2(session->getProcessId());
	if (lockToken < 0)
		return lockToken;

	NpImpsAsyncRelayRecord rec;
	rec.session = session;
	rec.requestId = requestId;
	rec.netLockToken = lockToken;

	int ret = relayMgr->RegisterContextRelay(*ctxId, &rec);
	if (ret < 0) {
		SceShell_794BF5BE(lockToken);
		return ret;
	}

	ret = npImpsSvcAcceptFriend(*ctxId, npId, onAcceptFriendComplete);
	if (ret < 0) {
		ret = relayMgr->UnregisterContextRelay(*ctxId);
		SceShell_794BF5BE(lockToken);
	}
	return ret;
}

/* 0x812F5DC0 */
int npImpsUtilHandleDeleteFriendAsync(IPMI::Session *session, SceUInt32 requestId,
				      const SceUInt32 *ctxId, const SceNpId *npId)
{
	NpImpsUtilAsyncRelayMgr *relayMgr = NpImpsUtilAsyncRelayMgr::GetInstance();
	int lockToken = SceShell_6B8772A2(session->getProcessId());
	if (lockToken < 0)
		return lockToken;

	NpImpsAsyncRelayRecord rec;
	rec.session = session;
	rec.requestId = requestId;
	rec.netLockToken = lockToken;

	int ret = relayMgr->RegisterContextRelay(*ctxId, &rec);
	if (ret < 0) {
		SceShell_794BF5BE(lockToken);
		return ret;
	}

	ret = npImpsSvcDeleteFriend(*ctxId, npId, onDeleteFriendComplete);
	if (ret < 0) {
		ret = relayMgr->UnregisterContextRelay(*ctxId);
		SceShell_794BF5BE(lockToken);
	}
	return ret;
}

/* 0x812F5E4A */
int npImpsUtilHandleAddBlockAsync(IPMI::Session *session, SceUInt32 requestId,
				  const SceUInt32 *ctxId, const SceNpId *npId)
{
	NpImpsUtilAsyncRelayMgr *relayMgr = NpImpsUtilAsyncRelayMgr::GetInstance();
	int lockToken = SceShell_6B8772A2(session->getProcessId());
	if (lockToken < 0)
		return lockToken;

	NpImpsAsyncRelayRecord rec;
	rec.session = session;
	rec.requestId = requestId;
	rec.netLockToken = lockToken;

	int ret = relayMgr->RegisterContextRelay(*ctxId, &rec);
	if (ret < 0) {
		SceShell_794BF5BE(lockToken);
		return ret;
	}

	if (npImpsSvcAddBlock(*ctxId, npId, onAddBlockComplete) >= 0)
		return 0;

	ret = relayMgr->UnregisterContextRelay(*ctxId);
	SceShell_794BF5BE(lockToken);
	return ret;
}

/* 0x812F5ED6 */
int npImpsUtilHandleDeleteBlockAsync(IPMI::Session *session, SceUInt32 requestId,
				     const SceUInt32 *ctxId, const SceNpId *npId)
{
	NpImpsUtilAsyncRelayMgr *relayMgr = NpImpsUtilAsyncRelayMgr::GetInstance();
	int lockToken = SceShell_6B8772A2(session->getProcessId());
	if (lockToken < 0)
		return lockToken;

	NpImpsAsyncRelayRecord rec;
	rec.session = session;
	rec.requestId = requestId;
	rec.netLockToken = lockToken;

	int ret = relayMgr->RegisterContextRelay(*ctxId, &rec);
	if (ret < 0) {
		SceShell_794BF5BE(lockToken);
		return ret;
	}

	ret = npImpsSvcDeleteBlock(*ctxId, npId, onDeleteBlockComplete);
	if (ret < 0) {
		ret = relayMgr->UnregisterContextRelay(*ctxId);
		SceShell_794BF5BE(lockToken);
	}
	return ret;
}

/* 0x812F6350 */
void npImpsUtilHandleSessionClosedCleanup(SceUID processId)
{
	NpImpsUtilAsyncRelayMgr *relayMgr = NpImpsUtilAsyncRelayMgr::GetInstance();
	if (relayMgr == NULL)
		return;

	SceUIntPtr opKey = reinterpret_cast<SceUIntPtr>(&npImpsCoreConnectProcess);
	relayMgr->Lock();
	NpImpsAsyncRelayRecord rec;
	if (relayMgr->LookupProcessOpRelay(processId, opKey, &rec) >= 0) {
		SceShell_794BF5BE(rec.netLockToken);
		relayMgr->UnregisterProcessOpRelay(processId, opKey);
	}
	relayMgr->Unlock();
}

/* 0x812F63B6 */
static __attribute__((noinline)) int completeEnterOnlineAsync(SceUID processId, int errorCode)
{
	NpImpsUtilAsyncRelayMgr *relayMgr = NpImpsUtilAsyncRelayMgr::GetInstance();
	if (relayMgr == NULL)
		return 0;

	SceUIntPtr opKey = reinterpret_cast<SceUIntPtr>(&npImpsCoreConnectProcess);
	relayMgr->Lock();

	NpImpsAsyncRelayRecord rec;
	int resultCode = errorCode;
	if (relayMgr->LookupProcessOpRelay(processId, opKey, &rec) >= 0) {
		npImpsUtilSendEnterOnlineReply(rec.session, rec.requestId, 0, &resultCode);
		npImpsUtilGetIpmiServer()->signalCallback(rec.session, 0);
	}

	if (relayMgr->LookupProcessOpRelay(processId, opKey, &rec) >= 0) {
		SceShell_794BF5BE(rec.netLockToken);
		relayMgr->UnregisterProcessOpRelay(processId, opKey);
	}

	relayMgr->Unlock();
	return 0;
}

/* 0x812F66F4 */
static void onCoreConnectComplete(SceUID processId, int errorCode)
{
	if (s_mpStateThread != NULL) {
		s_mpStateThread->SetConnectError(processId, errorCode);
		if (errorCode != 0)
			s_mpStateThread->PostEvent(NP_IMPS_MP_EVT_ENTER_ONLINE_FAIL, processId, 0);
	}
}

/* 0x812F64D2 */
void npImpsUtilHandleEnterOnlineAsync(IPMI::Session *session, SceUInt32 requestId,
				      SceUInt8 requireAlreadyOnline)
{
	SceUID processId = session->getProcessId();
	NpImpsUtilAsyncRelayMgr *relayMgr = NpImpsUtilAsyncRelayMgr::GetInstance();
	SceUIntPtr opKey = reinterpret_cast<SceUIntPtr>(&npImpsCoreConnectProcess);
	int zeroResult = 0;

	int lockToken = SceShell_6B8772A2(processId);
	if (lockToken < 0) {
		npImpsUtilSendEnterOnlineReply(session, requestId, lockToken, &zeroResult);
		npImpsUtilGetIpmiServer()->signalCallback(session, 0);
		return;
	}

	NpImpsAsyncRelayRecord rec;
	rec.session = session;
	rec.requestId = requestId;
	rec.netLockToken = lockToken;

	int ret = relayMgr->RegisterProcessOpRelay(processId, opKey, &rec);
	if (ret < 0) {
		SceShell_794BF5BE(lockToken);
		npImpsUtilSendEnterOnlineReply(session, requestId, ret, &zeroResult);
		npImpsUtilGetIpmiServer()->signalCallback(session, 0);
		return;
	}

	int globalState = 0;
	ret = npImpsSvcGetServiceState(&globalState);
	if (ret >= 0) {
		NpImpsCoreConnectCallback connectCb = onCoreConnectComplete;
		if (requireAlreadyOnline != 0) {
			if (globalState != NP_IMPS_SVC_STATE_ONLINE) {
				ret = NP_IMPS_UTIL_ERROR_NOT_ONLINE;
			} else {
				s_mpStateThread->SetConnectError(processId, 0);
				connectCb = onCoreConnectNoop;
			}
		}

		if (ret >= 0) {
			ret = s_mpStateThread->PostEvent(NP_IMPS_MP_EVT_ENTER_ONLINE_REQ,
							 processId, 0);
			if (ret >= 0) {
				ret = npImpsCoreConnectProcess(processId, connectCb);
				if (ret >= 0)
					return;
				s_mpStateThread->PostEvent(NP_IMPS_MP_EVT_ENTER_ONLINE_FAIL,
							   processId, 0);
			}
		}
	}

	relayMgr->UnregisterProcessOpRelay(processId, opKey);
	SceShell_794BF5BE(lockToken);
	npImpsUtilSendEnterOnlineReply(session, requestId, ret, &zeroResult);
	npImpsUtilGetIpmiServer()->signalCallback(session, 0);
}

/* 0x812F646C & 0x812F649C */
static __attribute__((noinline)) int leaveOnlineForProcess(SceUID processId)
{
	int ret = 0;
	int postRet = s_mpStateThread->PostEvent(NP_IMPS_MP_EVT_LEAVE_ONLINE_REQ, processId, 0);
	if (postRet < 0)
		ret = postRet;
	int discRet = npImpsCoreDisconnectProcess(processId);
	if (discRet < 0 && ret == 0)
		ret = discRet;
	return ret;
}

int npImpsUtilHandleLeaveOnline(IPMI::Session *session)
{
	SceUID processId = session->getProcessId();
	int ret = 0;
	int postRet = s_mpStateThread->PostEvent(NP_IMPS_MP_EVT_LEAVE_ONLINE_REQ, processId, 0);
	if (postRet < 0)
		ret = postRet;
	int discRet = npImpsCoreDisconnectProcess(processId);
	if (discRet < 0 && ret == 0)
		ret = discRet;
	return ret;
}

/* 0x812F6628 */
int npImpsUtilHandleConnectCore(IPMI::Session *session)
{
	SceUID processId = session->getProcessId();
	int lockToken = SceShell_6B8772A2(processId);
	if (lockToken < 0)
		return lockToken;

	NpImpsUtilAsyncRelayMgr *relayMgr = NpImpsUtilAsyncRelayMgr::GetInstance();
	SceUIntPtr opKey = reinterpret_cast<SceUIntPtr>(&npImpsCoreConnectProcess);

	NpImpsAsyncRelayRecord rec;
	rec.session = session;
	rec.requestId = 0;
	rec.netLockToken = lockToken;

	int ret = relayMgr->RegisterProcessOpRelay(processId, opKey, &rec);
	if (ret < 0) {
		SceShell_794BF5BE(lockToken);
		return ret;
	}

	ret = npImpsCoreConnectProcess(processId, onCoreConnectNoop);
	if (ret < 0) {
		relayMgr->UnregisterProcessOpRelay(processId, opKey);
		SceShell_794BF5BE(lockToken);
	}
	return ret;
}

/* 0x812F6CB2 */
int npImpsUtilHandleDisconnectCore(IPMI::Session *session)
{
	return leaveOnlineForProcess(session->getProcessId());
}

/* 0x812F66B0 */
int npImpsUtilHandleIsGlobalOnline(IPMI::Session *session, SceUInt8 *outOnline)
{
	(void)session;
	int globalState = 0;
	int ret = npImpsSvcGetServiceState(&globalState);
	if (ret >= 0)
		*outOnline = (globalState == NP_IMPS_SVC_STATE_ONLINE) ? 1 : 0;
	return ret;
}

/* 0x812F6C90 */
int npImpsUtilHandleGetServiceState(IPMI::Session *session, int *outState)
{
	return s_mpStateThread->GetServiceState(session->getProcessId(), outState, 0);
}

/* 0x812F6CC0 */
int npImpsUtilHandleGetRawServiceState(IPMI::Session *session, int *outState)
{
	return s_mpStateThread->GetServiceState(session->getProcessId(), outState, 1);
}

/* 0x812F6724..0x812F689D & 0x812F5F60..0x812F5FE9 */
int npImpsUtilHandleGetAcceptedFriendCount(IPMI::Session *session, SceUInt32 *outCount,
					   SceUInt8 *outLoaded)
{
	(void)session;
	return npImpsSvcGetAcceptedFriendCount(outCount, outLoaded);
}

int npImpsUtilHandleGetAcceptedFriendList(IPMI::Session *session, SceUInt32 startIndex,
					  SceNpId *outEntries, SceUInt32 maxCount,
					  SceUInt32 *outCount, SceUInt8 *outLoaded)
{
	(void)session;
	return npImpsSvcGetAcceptedFriendEntries(startIndex, outEntries, maxCount,
						 outCount, outLoaded);
}

int npImpsUtilHandleGetPendingFriendCount(IPMI::Session *session, SceUInt32 *outCount,
					  SceUInt8 *outLoaded)
{
	(void)session;
	return npImpsSvcGetPendingFriendCount(outCount, outLoaded);
}

int npImpsUtilHandleGetPendingFriendList(IPMI::Session *session, SceUInt32 startIndex,
					 SceNpId *outEntries, SceUInt32 maxCount,
					 SceUInt32 *outCount, SceUInt8 *outLoaded)
{
	(void)session;
	return npImpsSvcGetPendingFriendEntries(startIndex, outEntries, maxCount,
						outCount, outLoaded);
}

int npImpsUtilHandleGetRequestedFriendCount(IPMI::Session *session, SceUInt32 *outCount,
					    SceUInt8 *outLoaded)
{
	(void)session;
	return npImpsSvcGetRequestedFriendCount(outCount, outLoaded);
}

int npImpsUtilHandleGetRequestedFriendList(IPMI::Session *session, SceUInt32 startIndex,
					   SceNpId *outEntries, SceUInt32 maxCount,
					   SceUInt32 *outCount, SceUInt8 *outLoaded)
{
	(void)session;
	return npImpsSvcGetRequestedFriendEntries(startIndex, outEntries, maxCount,
						  outCount, outLoaded);
}

int npImpsUtilHandleGetAllFriendCount(IPMI::Session *session, SceUInt32 *outCount)
{
	(void)session;
	return npImpsSvcGetFriendCount(outCount);
}

int npImpsUtilHandleGetAllFriendList(IPMI::Session *session, SceUInt32 startIndex,
				     SceNpId *outEntries, SceUInt32 maxCount, SceUInt32 *outCount)
{
	(void)session;
	return npImpsSvcGetFriendEntries(startIndex, outEntries, maxCount, outCount);
}

int npImpsUtilHandleIsOnline(IPMI::Session *session, SceUInt8 *outOnline)
{
	(void)session;
	int online = 0;
	int ret = npImpsSvcIsOnline(&online);
	if (ret >= 0) {
		*outOnline = (online != 0) ? 1 : 0;
		return 0;
	}
	return ret;
}

/* 0x812F6796 */
int npImpsUtilHandleGetFriendContextGame(IPMI::Session *session, const SceNpId *npId,
					 int *outContext)
{
	int procState = 0;
	s_mpStateThread->GetServiceState(session->getProcessId(), &procState, 0);
	if (procState != NP_IMPS_SVC_STATE_ONLINE) {
		*outContext = 0;
		return NP_IMPS_UTIL_ERROR_OFFLINE;
	}
	return npImpsSvcGetFriendContextByNpId(npId, outContext);
}

/* 0x812F5FBC */
int npImpsUtilHandleGetFriendContextSys(IPMI::Session *session, const SceNpId *npId,
					int defaultVal, int *outContext)
{
	(void)session;
	*outContext = defaultVal;
	return npImpsSvcGetFriendContextByNpId(npId, outContext);
}

/* 0x812F67F8 */
int npImpsUtilHandleGetFriendPresenceGame(IPMI::Session *session, const SceNpId *npId,
					  NpImpsSvcPresenceSnapshot *outSnap)
{
	int ret = npImpsSvcGetFriendPresenceByNpId(npId, outSnap);
	if (ret < 0)
		return ret;

	int procState = 0;
	ret = s_mpStateThread->GetServiceState(session->getProcessId(), &procState, 0);
	if (procState != NP_IMPS_SVC_STATE_ONLINE) {
		sce_paf_memset(outSnap, 0, sizeof(*outSnap));
		outSnap->onlineStatus = 0;
		return NP_IMPS_UTIL_ERROR_OFFLINE;
	}
	return ret;
}

/* 0x812F5FCA */
int npImpsUtilHandleGetFriendPresenceSys(IPMI::Session *session, const SceNpId *npId,
					 NpImpsSvcPresenceSnapshot *outSnap)
{
	(void)session;
	return npImpsSvcGetFriendPresenceByNpId(npId, outSnap);
}

/* 0x812F6BCE */
int npImpsUtilHandleGetFriendGamePresence(IPMI::Session *session, const SceNpId *npId,
					  NpImpsGamePresenceWithTitle *outPresence)
{
	int procState = 0;
	s_mpStateThread->GetServiceState(session->getProcessId(), &procState, 0);
	if (procState != NP_IMPS_SVC_STATE_ONLINE)
		return NP_IMPS_UTIL_ERROR_OFFLINE;
	return npImpsSvcGetFriendGamePresence(npId, outPresence);
}

int npImpsUtilHandleGetBlockListCount(IPMI::Session *session, SceUInt32 *outCount,
				      SceUInt8 *outLoaded)
{
	(void)session;
	return npImpsSvcGetBlockListCount(outCount, outLoaded);
}

int npImpsUtilHandleGetBlockListEntries(IPMI::Session *session, SceUInt32 startIndex,
					SceNpId *outEntries, SceUInt32 maxCount,
					SceUInt32 *outCount, SceUInt8 *outLoaded)
{
	(void)session;
	return npImpsSvcGetBlockListEntries(startIndex, outEntries, maxCount, outCount, outLoaded);
}

int npImpsUtilHandleIsBlocked(IPMI::Session *session, const SceNpId *npId,
			      bool *outBlocked, SceUInt8 *outLoaded)
{
	(void)session;
	return npImpsSvcIsBlocked(npId, outBlocked, outLoaded);
}

/* 0x812F689E */
int npImpsUtilHandleSetPartyPresence(IPMI::Session *session, const NpImpsPartyPresence *party)
{
	(void)session;
	if (party->partyDataSize > 128u)
		return NP_IMPS_UTIL_ERROR_INVALID_SIZE;
	return npImpsSvcSetPartyPresence(party);
}

/* 0x812F68BA */
int npImpsUtilHandleClearPartyPresence(IPMI::Session *session)
{
	(void)session;
	return npImpsSvcClearPartyPresence();
}

/* 0x812F68C2 */
int npImpsUtilHandleSetCommId(IPMI::Session *session, const SceNpCommunicationId *commId)
{
	SceUID processId = session->getProcessId();
	int ret = npImpsSvcSetCommId(processId, commId);
	if (ret < 0)
		return ret;

	ret = s_mpStateThread->PostEvent(NP_IMPS_MP_EVT_SET_COMM_ID, processId, 0);
	if (ret >= 0 && commId != NULL) {
		char commIdStr[13];
		sce_paf_memset(commIdStr, 0, sizeof(commIdStr));
		if (SceNpCommon_E426FEE8(commId, commIdStr, sizeof(commIdStr)) >= 0) {
			char tagBuf[32];
			sce_paf_memset(tagBuf, 0, sizeof(tagBuf));
			sceClibStrlcpy(tagBuf, "NpBasic", sizeof(tagBuf));
			SceNpManager_9554802B("NpBasic", commIdStr, tagBuf);
		}
	}
	return ret;
}

/* 0x812F6964 */
int npImpsUtilHandleClearCommId(IPMI::Session *session)
{
	int ret = npImpsSvcClearCommId();
	if (ret >= 0)
		return s_mpStateThread->PostEvent(NP_IMPS_MP_EVT_CLEAR_COMM_ID,
						  session->getProcessId(), 0);
	return ret;
}

/* 0x812F698E */
int npImpsUtilHandleSetGamePresence(IPMI::Session *session, const NpImpsGamePresenceInput *input)
{
	if (input->gameDataSize > 128u)
		return NP_IMPS_UTIL_ERROR_INVALID_SIZE;

	int ret = s_mpStateThread->SetPendingGamePresence(session->getProcessId(), input);
	if (ret >= 0)
		SceNpManager_9554802B("NpBasic", "Set presence", NULL);
	return ret;
}

/* 0x812F69DE */
int npImpsUtilHandleClearGamePresence(IPMI::Session *session)
{
	return s_mpStateThread->ClearPendingGamePresence(session->getProcessId());
}

/* 0x812F69FA */
int npImpsUtilHandleSendInGameData(IPMI::Session *session, const SceNpId *targetNpId,
				   const void *msgData, const SceNpCommunicationId *commId)
{
	SceUID processId = session->getProcessId();
	int procState = 0;
	s_mpStateThread->GetServiceState(processId, &procState, 0);

	if (procState == NP_IMPS_SVC_STATE_SIGNED_OUT)
		return NP_IMPS_UTIL_ERROR_SIGNED_OUT;
	if (procState == NP_IMPS_SVC_STATE_SIGNED_IN)
		return NP_IMPS_UTIL_ERROR_OFFLINE;
	if (procState != NP_IMPS_SVC_STATE_ONLINE)
		return NP_IMPS_UTIL_ERROR_STATE_INVALID;

	SceUInt32 sdkVersion = 0;
	int ret = vshKernelGetCompiledSdkVersionByPid(processId, &sdkVersion);
	if (ret < 0)
		return ret;

	struct ModernInGameData {
		SceUInt8 bytes[512];
		SceSize size;
	};
	struct LegacyInGameData {
		SceUInt8 bytes[128];
		SceSize size;
	};

	SceSize payloadSize = (sdkVersion >= 0x02000000u)
		? static_cast<const ModernInGameData *>(msgData)->size
		: static_cast<const LegacyInGameData *>(msgData)->size;

	NpImpsCoreDataNode dataNode;
	sce_paf_memset(&dataNode, 0, sizeof(dataNode));
	dataNode.valid = 1;
	dataNode.dataPtr = const_cast<void *>(msgData);
	dataNode.dataSize = payloadSize;
	dataNode.commId = *commId;
	dataNode.targetCommId = *commId;

	NpImpsCoreMessage coreMsg;
	sce_paf_memset(&coreMsg, 0, sizeof(coreMsg));
	coreMsg.extData = &dataNode;

	SceNpId resolvedNpId = *targetNpId;
	if (sdkVersion >= 0x01600000u) {
		int platRet = sceNpGetPlatformType(&resolvedNpId);
		if (platRet < 0)
			return platRet;
		if (platRet == 0) {
			ret = SceNpCommon_256670D6(&resolvedNpId, 1);
			if (ret < 0)
				return ret;
		}
	} else {
		ret = SceNpCommon_256670D6(&resolvedNpId, 1);
		if (ret < 0)
			return ret;
	}

	int sendResultToken = 0;
	return npImpsCoreSendInGameMessage(&resolvedNpId, &coreMsg,
					   onCoreSendInGameMsgNoop, &sendResultToken);
}

/* 0x812F6B7E */
int npImpsUtilHandleAddPlayLog(IPMI::Session *session, const paf::rtc::Tick *date,
			       const SceNpId *npId, const SceNpCommunicationId *commId,
			       const char *description)
{
	return npFriendSessionLogAdd(date, npId, commId, description, session->getAppId());
}

/* 0x812F6BA2 */
int npImpsUtilHandleGetPlayLogCount(IPMI::Session *session, int queryKind,
				    const SceNpCommunicationId *commId, SceUInt32 *outCount)
{
	(void)session;
	return npFriendSessionLogGetCount(queryKind, commId, outCount);
}

/* 0x812F6BB0 */
int npImpsUtilHandleGetPlayLogList(IPMI::Session *session, int queryKind,
				   const SceNpCommunicationId *commId, SceUInt32 startIndex,
				   void *outEntries, SceUInt32 maxCount, SceUInt32 *outCount)
{
	(void)session;
	return npFriendSessionLogGetList(queryKind, commId, startIndex,
					 static_cast<NpFriendSessionLogEntry *>(outEntries),
					 maxCount, outCount);
}

/* 0x812F5FD6 */
int npImpsUtilHandleDeletePlayLog(IPMI::Session *session, SceUInt32 dateLow, SceUInt32 dateHigh)
{
	(void)session;
	return npFriendSessionLogDelete(static_cast<SceInt64>(
		static_cast<SceUInt64>(dateLow) | (static_cast<SceUInt64>(dateHigh) << 32)));
}

/* 0x812F5FE2 */
int npImpsUtilHandleDeleteAllPlayLog(IPMI::Session *session)
{
	(void)session;
	return npFriendSessionLogDeleteAll();
}

/* 0x812F6C2A */
int npImpsUtilHandleForceRosterSync(IPMI::Session *session, int syncFlags)
{
	(void)session;
	return npImpsSvcForceRosterSync(syncFlags);
}

/* 0x812F6C34 */
int npImpsUtilHandleGetMyStatusAndPresence(IPMI::Session *session, int *outStatus,
					   NpImpsSvcPresenceSnapshot *outSnap)
{
	(void)session;
	*outStatus = 0;
	sce_paf_memset(outSnap, 0, sizeof(*outSnap));
	int ret = npImpsSvcGetMyOnlineStatus(outStatus);
	if (ret >= 0)
		ret = npImpsSvcGetMyPresence(outSnap);
	return ret;
}

/* 0x812F6C5C */
int npImpsUtilHandleGetPlayerPlayLogCount(IPMI::Session *session, const SceNpId *npId,
					  SceUInt32 *outCount)
{
	(void)session;
	*outCount = 0;
	return npFriendPlayerSessionLogGetCount(npId->handle.data, outCount);
}

/* 0x812F6C6C */
int npImpsUtilHandleGetPlayerPlayLog(IPMI::Session *session, const SceNpId *npId,
				     SceUInt32 index, void *outEntry)
{
	(void)session;
	sce_paf_memset(outEntry, 0, 0x2B8u);
	return npFriendPlayerSessionLogGet(npId->handle.data, index,
					   static_cast<NpFriendPlayerSessionLogEntry *>(outEntry));
}
