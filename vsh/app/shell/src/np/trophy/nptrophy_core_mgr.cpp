/*
 * nptrophy_core_mgr.cpp: core service manager, client sessions, mount point,
 * storage arbiter, ID generators, and debug configuration table for SceNpTrophy.
 */
#include "nptrophy_core_mgr.h"
#include "nptrophy_storage.h"

extern "C" {
extern int sceAppMgrUmount(const char *mountPoint);
extern int sceAppMgrTrophyMount(int mountId, int flags, char *outMountPoint);
extern int sceAppMgrTrophyMountById(int mountId, const char *commIdStr, char *outMountPoint);
}

TrophyServiceManager *g_trophyServiceMgr = 0;		/* 0x81545BC4 */
TrophyStorageArbiter *g_trophyStorageArbiter = 0;	/* 0x81545D80 */
int g_trophyCoreInitFlags = 0;				/* 0x815C3838 */

static int s_nextHandleId = 0x20000;			/* 0x81545BC8 */
static int s_nextContextId = 0x40000;			/* 0x81545BCC */
static int s_nextStreamId = 0x60000;			/* 0x81545BD0 */

TrophyDebugConfigEntry g_trophyDebugConfig[2] = {	/* 0x81545BE0 */
	{ "disable_sync_in_game", 0, 0 },
	{ "fake_trial_flag", 0, 0 },
};

int npTrophyCoreCheckInit()
{
	if (g_trophyCoreInitFlags != 0)
		return 0;
	return NP_TROPHY_ERR_NOT_INITIALIZED;
}

int npTrophyNextHandleId()
{
	int id = 0x20000;
	if (s_nextHandleId != 0x3FFFF)
		id = s_nextHandleId + 1;
	s_nextHandleId = id;
	return id;
}

int npTrophyNextContextId()
{
	int id = 0x40000;
	if (s_nextContextId != 0x5FFFF)
		id = s_nextContextId + 1;
	s_nextContextId = id;
	return id;
}

int npTrophyNextStreamId()
{
	int id = 0x60000;
	if (s_nextStreamId != 0x7FFFF)
		id = s_nextStreamId + 1;
	s_nextStreamId = id;
	return id;
}

int npTrophyDebugSetParam(const char *name, const void *buf, SceSize bufSize)
{
	if (bufSize != 4)
		return NP_TROPHY_ERR_INVALID_ARGUMENT;

	int value = *(const int *)buf;
	for (unsigned int i = 0; i < 2; i++) {
		const char *key = g_trophyDebugConfig[i].name;
		SceSize keyLen = sceClibStrnlen(key, 0x7FFFFFFFu);
		if (sceClibStrncmp(key, name, keyLen) == 0) {
			g_trophyDebugConfig[i].currentVal = value;
			return 0;
		}
	}
	return NP_TROPHY_ERR_INVALID_ARGUMENT;
}

int npTrophyDebugGetParam(const char *name, void *outBuf, SceSize bufSize)
{
	if (bufSize != 4)
		return NP_TROPHY_ERR_INVALID_ARGUMENT;

	for (unsigned int i = 0; i < 2; i++) {
		const char *key = g_trophyDebugConfig[i].name;
		SceSize keyLen = sceClibStrnlen(key, 0x7FFFFFFFu);
		if (sceClibStrncmp(key, name, keyLen) == 0) {
			*(int *)outBuf = g_trophyDebugConfig[i].currentVal;
			return 0;
		}
	}
	return NP_TROPHY_ERR_INVALID_ARGUMENT;
}

int npTrophyDebugUpdateParam(int cmd, const void *buf, SceSize bufSize)
{
	if (cmd == 0) {
		g_trophyDebugConfig[0].currentVal = g_trophyDebugConfig[0].defaultVal;
		g_trophyDebugConfig[1].currentVal = g_trophyDebugConfig[1].defaultVal;
		return 0;
	}
	if (cmd != 1)
		return NP_TROPHY_ERR_INVALID_ARGUMENT;
	if (bufSize != 16)
		return NP_TROPHY_ERR_INVALID_ARGUMENT;
	return npTrophyMarkTitleBroken(buf);
}

/* TrophyHandleEntry (vtable 0x8153AF10, sizeof == 0x28) */
TrophyHandleEntry::TrophyHandleEntry()
	: m_handleType(-1),
	  m_handleObj(0)
{
}

TrophyHandleEntry::~TrophyHandleEntry()
{
	if (m_handleObj != 0) {
		delete m_handleObj;
	}
}

int TrophyHandleEntry::InitHandle(int handleType)
{
	TrophyHandle *obj = new TrophyHandle();
	m_handleObj = obj;
	if (obj == 0)
		return NP_TROPHY_ERR_OUT_OF_MEMORY;

	int ret = obj->Init();
	if (ret >= 0) {
		m_handleType = handleType;
		return 0;
	}
	if (m_handleObj != 0) {
		delete m_handleObj;
		m_handleObj = 0;
	}
	return ret;
}

/* TrophyContextEntry (vtable 0x8153A9D0) */
TrophyContextEntry::TrophyContextEntry()
	: m_titleIdMode(-1),
	  m_contextObj(0),
	  m_isInitialized(0),
	  m_isRegistered(0)
{
}

TrophyContextEntry::~TrophyContextEntry()
{
	if (m_contextObj != 0) {
		delete static_cast<TrophyHeapObject *>(m_contextObj);
	}
}

/* TrophyMountPoint (vtable 0x8153AC6C) */
TrophyMountPoint::TrophyMountPoint()
	: m_mounted(0)
{
	sceClibMemset(m_mountPoint, 0, sizeof(m_mountPoint));
}

TrophyMountPoint::~TrophyMountPoint()
{
	if (m_mounted != 0 && sceAppMgrUmount(m_mountPoint) >= 0) {
		sceClibMemset(m_mountPoint, 0, sizeof(m_mountPoint));
		m_mounted = 0;
	}
}

int TrophyMountPoint::Unmount()
{
	if (m_mounted == 0)
		return NP_TROPHY_ERR_GENERIC;

	int ret = sceAppMgrUmount(m_mountPoint);
	if (ret >= 0) {
		sceClibMemset(m_mountPoint, 0, sizeof(m_mountPoint));
		m_mounted = 0;
		return 0;
	}
	return ret;
}

/* TrophyClientSession (vtable 0x8153AA30) */
TrophyClientSession::TrophyClientSession()
	: m_inUse(0),
	  m_processId(0),
	  m_session(0)
{
}

TrophyClientSession::~TrophyClientSession()
{
	m_pool5.DestroyAll();
	m_pool4.DestroyAll();
	m_pool3.DestroyAll();
	m_pool2.DestroyAll();
	m_contextPool.DestroyAll();
	m_handlePool.DestroyAll();
}

int TrophyClientSession::Open(SceUID pid, IPMI::Session *session, TrophyLwMutex *mutex)
{
	m_processId = pid;
	m_inUse = 1;
	m_session = session;

	m_handlePool.m_unused = 0;
	m_handlePool.m_mutex = mutex;
	sceClibMemset(m_handlePool.m_slots, 0, sizeof(m_handlePool.m_slots));

	m_contextPool.m_unused = 0;
	m_contextPool.m_mutex = mutex;
	sceClibMemset(m_contextPool.m_slots, 0, sizeof(m_contextPool.m_slots));

	m_pool4.m_unused = 0;
	m_pool4.m_mutex = mutex;
	sceClibMemset(m_pool4.m_slots, 0, sizeof(m_pool4.m_slots));

	m_pool2.m_unused = 0;
	m_pool2.m_mutex = mutex;
	sceClibMemset(m_pool2.m_slots, 0, sizeof(m_pool2.m_slots));

	m_pool3.m_unused = 0;
	m_pool3.m_mutex = mutex;
	sceClibMemset(m_pool3.m_slots, 0, sizeof(m_pool3.m_slots));

	m_pool5.m_unused = 0;
	m_pool5.m_mutex = mutex;
	sceClibMemset(m_pool5.m_slots, 0, sizeof(m_pool5.m_slots));

	return 0;
}

int TrophyClientSession::Close()
{
	m_inUse = 0;
	m_processId = 0;
	m_session = 0;

	m_pool5.DeactivateAll();
	m_pool3.DeactivateAll();
	m_pool2.DeactivateAll();
	m_pool4.DeactivateAll();
	m_contextPool.DeactivateAll();
	m_handlePool.DeactivateAll();

	m_mountPoint.Unmount();
	return 0;
}

static __attribute__((noinline)) void abortAllHandles(
	TrophyObjectPool<TrophyPoolEntry, NP_TROPHY_POOL_CAP_LARGE, NP_TROPHY_ERR_INVALID_HANDLE> *pool,
	int err)
{
	TrophyLwMutex *mtx = pool->m_mutex;
	mtx->Lock();
	for (unsigned int i = 0; i < pool->m_capacity; i++) {
		TrophyHandleEntry *entry = static_cast<TrophyHandleEntry *>(pool->m_slots[i]);
		if (entry != 0) {
			entry->m_handleObj->Cancel(err);
		}
	}
	mtx->Unlock();
}

static __attribute__((noinline)) void clearSuspendedHandles(
	TrophyObjectPool<TrophyPoolEntry, NP_TROPHY_POOL_CAP_LARGE, NP_TROPHY_ERR_INVALID_HANDLE> *pool)
{
	TrophyLwMutex *mtx = pool->m_mutex;
	mtx->Lock();
	for (unsigned int i = 0; i < pool->m_capacity; i++) {
		TrophyHandleEntry *entry = static_cast<TrophyHandleEntry *>(pool->m_slots[i]);
		if (entry != 0) {
			entry->m_handleObj->ClearSuspended();
		}
	}
	mtx->Unlock();
}

void TrophyClientSession::SetError(int err)
{
	abortAllHandles(&m_handlePool, err);
}

void TrophyClientSession::ClearError()
{
	clearSuspendedHandles(&m_handlePool);
}

void TrophyClientSession::SetPool2Error(int err)
{
	m_pool2.SetErrorAll(err);
}

void TrophyClientSession::SetPool5Error(int err)
{
	m_pool5.SetErrorAll(err);
}

int TrophyClientSession::HasActiveEntries() const
{
	if (m_handlePool.HasActiveEntries() != 0)
		return 1;
	if (m_contextPool.HasActiveEntries() != 0)
		return 1;
	if (m_pool2.HasActiveEntries() != 0)
		return 1;
	if (m_pool3.HasActiveEntries() != 0)
		return 1;
	if (m_pool4.HasActiveEntries() != 0)
		return 1;
	if (m_pool5.HasActiveEntries() != 0)
		return 1;
	return 0;
}

int TrophyClientSession::CreateHandle(int handleType, TrophyPoolEntry **outEntry)
{
	TrophyHandleEntry *entry = new TrophyHandleEntry();
	if (entry == 0)
		return NP_TROPHY_ERR_OUT_OF_MEMORY;

	int ret = entry->InitHandle(handleType);
	if (ret < 0) {
		delete entry;
		return ret;
	}

	ret = m_handlePool.RegisterEntry(entry, npTrophyNextHandleId, outEntry);
	if (ret < 0) {
		delete entry;
		return ret;
	}
	return 0;
}

int TrophyClientSession::FindHandle(int handleId, TrophyPoolEntry **outEntry)
{
	return m_handlePool.FindById(handleId, outEntry);
}

int TrophyClientSession::FindContextSlot(int ctxId, TrophySmallPoolEntry **outEntry)
{
	return m_contextPool.FindById(ctxId, outEntry);
}

int npTrophyIsSyncInGameDisabled()
{
	for (int i = 0; i < 2; i++) {
		const char *key = g_trophyDebugConfig[i].name;
		SceSize len = sceClibStrnlen(key, 0x7FFFFFFFu);
		if (sceClibStrncmp(key, "disable_sync_in_game", len) == 0)
			return (g_trophyDebugConfig[i].currentVal != 0) ? 1 : 0;
	}
	return 0;
}

int npTrophyIsFakeTrialFlagEnabled()
{
	for (int i = 0; i < 2; i++) {
		const char *key = g_trophyDebugConfig[i].name;
		SceSize len = sceClibStrnlen(key, 0x7FFFFFFFu);
		if (sceClibStrncmp(key, "fake_trial_flag", len) == 0)
			return (g_trophyDebugConfig[i].currentVal != 0) ? 1 : 0;
	}
	return 0;
}

/* TrophyServiceManager (vtable 0x8153A9A0) */
TrophyServiceManager::TrophyServiceManager()
{
}

TrophyServiceManager::~TrophyServiceManager()
{
	Term();
}

int TrophyServiceManager::Init()
{
	int ret = m_mutex.Init("SceNpTrophyService", true);
	if (ret >= 0)
		return 0;
	return ret;
}

__attribute__((noinline)) void TrophyServiceManager::Term()
{
	m_mutex.Term();
}

static TrophyClientSession *findSessionByPidAndIpmi(TrophyClientSession *sessions,
						    SceUID pid,
						    IPMI::Session *session)
{
	for (unsigned int i = 0; i < NP_TROPHY_MAX_CLIENTS; i++) {
		if (sessions[i].m_inUse == 1 &&
		    sessions[i].m_processId == pid &&
		    sessions[i].m_session == session) {
			return &sessions[i];
		}
	}
	return 0;
}

static TrophyClientSession *findSessionByPid(TrophyClientSession *sessions, SceUID pid)
{
	for (unsigned int i = 0; i < NP_TROPHY_MAX_CLIENTS; i++) {
		if (sessions[i].m_inUse == 1 && sessions[i].m_processId == pid)
			return &sessions[i];
	}
	return 0;
}

int TrophyServiceManager::FindSession(TrophyClientSession **outSession,
				      SceUID pid,
				      IPMI::Session *session)
{
	TrophyClientSession *found = findSessionByPidAndIpmi(m_sessions, pid, session);
	*outSession = found;
	if (found != 0)
		return 0;
	return NP_TROPHY_ERR_SESSION_NOT_FOUND;
}

static __attribute__((noinline)) int openClientSessionInTable(TrophyClientSession *sessions,
							      SceUID pid, IPMI::Session *session,
							      TrophyLwMutex *mutex,
							      TrophyClientSession **outSlot)
{
	for (unsigned int i = 0; i < NP_TROPHY_MAX_CLIENTS; i++) {
		if (sessions[i].m_inUse == 1 && sessions[i].m_processId == pid)
			return NP_TROPHY_ERR_SESSION_EXISTS;
	}
	for (unsigned int i = 0; i < NP_TROPHY_MAX_CLIENTS; i++) {
		if (sessions[i].m_inUse == 1 && sessions[i].m_processId == pid &&
		    sessions[i].m_session == session)
			return NP_TROPHY_ERR_SESSION_EXISTS;
	}
	TrophyClientSession *slot = 0;
	for (unsigned int i = 0; i < NP_TROPHY_MAX_CLIENTS; i++) {
		if (sessions[i].m_inUse == 0) {
			slot = &sessions[i];
			break;
		}
	}
	if (slot == 0)
		return NP_TROPHY_ERR_LIMIT_REACHED;
	int ret = slot->Open(pid, session, mutex);
	if (ret >= 0) {
		*outSlot = slot;
		return 0;
	}
	return ret;
}

static __attribute__((noinline)) int closeClientSessionInTable(TrophyClientSession *sessions,
							       SceUID pid, IPMI::Session *session)
{
	TrophyClientSession *found = 0;
	for (unsigned int i = 0; i < NP_TROPHY_MAX_CLIENTS; i++) {
		if (sessions[i].m_inUse == 1 && sessions[i].m_processId == pid &&
		    sessions[i].m_session == session) {
			found = &sessions[i];
			break;
		}
	}
	if (found == 0)
		return NP_TROPHY_ERR_SESSION_NOT_FOUND;
	if (found->HasActiveEntries() != 0)
		return NP_TROPHY_ERR_SESSION_NOT_FOUND;
	found->Close();
	return 0;
}

int TrophyServiceManager::OnClientConnect(SceUID pid, IPMI::Session *session)
{
	m_mutex.Lock();
	TrophyClientSession *slot = 0;
	int ret = openClientSessionInTable(m_sessions, pid, session, &m_mutex, &slot);
	m_mutex.Unlock();
	if (ret >= 0)
		return 0;
	return ret;
}

int TrophyServiceManager::OnClientDisconnect(SceUID pid, IPMI::Session *session, int reason)
{
	for (;;) {
		m_mutex.Lock();
		TrophyClientSession *s = findSessionByPidAndIpmi(m_sessions, pid, session);
		if (s == 0) {
			m_mutex.Unlock();
			return NP_TROPHY_ERR_SESSION_NOT_FOUND;
		}
		s->SetError(reason);
		int ret = closeClientSessionInTable(m_sessions, pid, session);
		m_mutex.Unlock();
		if (ret >= 0)
			return 0;
		sceKernelDelayThread(100000);
	}
}

int TrophyServiceManager::Suspend(SceUID pid)
{
	m_mutex.Lock();
	TrophyClientSession *s = findSessionByPid(m_sessions, pid);
	if (s != 0) {
		s->SetError(NP_TROPHY_ERR_SUSPENDED);
		s->SetPool5Error(NP_TROPHY_ERR_SUSPENDED);
		s->SetPool2Error(NP_TROPHY_ERR_SUSPENDED);
	}
	m_mutex.Unlock();
	return 0;
}

int TrophyServiceManager::Resume(SceUID pid)
{
	m_mutex.Lock();
	TrophyClientSession *s = findSessionByPid(m_sessions, pid);
	if (s != 0) {
		s->ClearError();
	}
	m_mutex.Unlock();
	return 0;
}

/* TrophyRefCountedMount (vtable 0x8153AD18) */
inline __attribute__((always_inline)) TrophyRefCountedMount::TrophyRefCountedMount()
	: m_mounted(0),
	  m_refCount(0)
{
	sceClibMemset(m_mountPoint, 0, sizeof(m_mountPoint));
}

int TrophyRefCountedMount::Unmount()
{
	int ret = sceAppMgrUmount(m_mountPoint);
	if (ret >= 0) {
		m_mounted = 0;
		return 0;
	}
	return ret;
}

const char *TrophyRefCountedMount::GetPath() const
{
	if (m_mounted != 0)
		return m_mountPoint;
	return 0;
}

/* TrophySystemMount (vtable 0x8153AD2C) */
TrophySystemMount::TrophySystemMount()
{
}

int TrophySystemMount::Mount()
{
	if (m_mounted != 0) {
		m_refCount++;
		return 0;
	}
	int ret = sceAppMgrTrophyMount(0x12E, -1, m_mountPoint);
	if (ret < 0)
		return ret;
	m_mounted = 1;
	m_refCount = 0;
	return 0;
}

int TrophySystemMount::Unmount()
{
	if (m_refCount != 0) {
		m_refCount--;
		return 0;
	}
	int ret = sceAppMgrUmount(m_mountPoint);
	if (ret >= 0) {
		m_mounted = 0;
		sceClibMemset(m_mountPoint, 0, sizeof(m_mountPoint));
		return 0;
	}
	return ret;
}

/* TrophyUserMount (vtable 0x8153AD40) */
TrophyUserMount::TrophyUserMount()
{
}

TrophyUserMount::~TrophyUserMount()
{
}

int TrophyUserMount::Unmount()
{
	if (m_refCount != 0) {
		m_refCount--;
		return 0;
	}
	int ret = sceAppMgrUmount(m_mountPoint);
	if (ret >= 0) {
		m_mounted = 0;
		sceClibMemset(m_mountPoint, 0, sizeof(m_mountPoint));
		m_commId.Clear();
		return 0;
	}
	return ret;
}

/* TrophyStorageArbiter (vtable 0x8153ACF8) */
inline __attribute__((always_inline)) TrophyStorageArbiter::TrophyStorageArbiter()
	: m_activeCount(0)
{
	sceClibMemset(m_state, 0, sizeof(m_state));
}

TrophyStorageArbiter::~TrophyStorageArbiter()
{
}

int TrophyStorageArbiter::CreateInstance()
{
	if (g_trophyStorageArbiter != 0)
		return NP_TROPHY_ERR_ALREADY_INITIALIZED;

	TrophyStorageArbiter *arb = new TrophyStorageArbiter();
	g_trophyStorageArbiter = arb;
	if (arb == 0)
		return NP_TROPHY_ERR_OUT_OF_MEMORY;

	int ret = arb->m_mutex.Init("SceNpTrophyStorageArbiter", false);
	if (ret >= 0)
		return 0;

	if (g_trophyStorageArbiter != 0) {
		delete g_trophyStorageArbiter;
	}
	g_trophyStorageArbiter = 0;
	return ret;
}

void TrophyStorageArbiter::DestroyInstance()
{
	if (g_trophyStorageArbiter != 0) {
		delete g_trophyStorageArbiter;
		g_trophyStorageArbiter = 0;
	}
}

__attribute__((noinline)) int TrophyStorageArbiter::GetInstance(TrophyStorageArbiter **outArbiter)
{
	if (g_trophyStorageArbiter == 0)
		return -2141907455; /* 0x80551601 */
	*outArbiter = g_trophyStorageArbiter;
	return 0;
}

__attribute__((noinline)) int TrophyStorageArbiter::CancelLowerPrioritySlots(void *slotPtr)
{
	TrophyMountSlot **slots = reinterpret_cast<TrophyMountSlot **>(m_state);
	TrophyMountSlot *target = static_cast<TrophyMountSlot *>(slotPtr);
	int found = -1;
	for (int i = 0; i < 16; i++) {
		if (slots[i] == target) {
			found = i;
			break;
		}
	}
	if (found < 0)
		return -2141907291; /* 0x805516A5 */

	uint32_t targetPrio = target->lockFlags & 0xFu;
	for (int i = 0; i < found; i++) {
		TrophyMountSlot *other = slots[i];
		if ((other->lockFlags & 0xFu) > targetPrio) {
			if (targetPrio == 1u) {
				other->ownerHandle->GetCancelToken()->Cancel(-2141907294);
			} else if (targetPrio == 2u) {
				other->ownerHandle->GetCancelToken()->Cancel(-2141907293);
			} else if (targetPrio == 3u) {
				other->ownerHandle->GetCancelToken()->Cancel(-2141907292);
			} else {
				return -2141907456; /* 0x80551600 */
			}
		}
	}
	return 0;
}

__attribute__((noinline)) int TrophyStorageArbiter::RegisterMountSlot(void *slotPtr)
{
	TrophyMountSlot **slots = reinterpret_cast<TrophyMountSlot **>(m_state);
	TrophyMountSlot *slot = static_cast<TrophyMountSlot *>(slotPtr);
	m_mutex.Lock();

	for (unsigned int i = 0; i < 16u; i++) {
		if (slots[i] == slot) {
			m_mutex.Unlock();
			return -2141907290; /* 0x805516A6 */
		}
	}

	int freeIdx = -1;
	for (unsigned int i = 0; i < 16u; i++) {
		if (slots[i] == 0) {
			freeIdx = static_cast<int>(i);
			break;
		}
	}
	if (freeIdx < 0) {
		m_mutex.Unlock();
		return -2141907450; /* 0x80551606 */
	}

	slots[freeIdx] = slot;
	m_activeCount++;

	int pos = -1;
	for (unsigned int i = 0; i < 16u; i++) {
		if (slots[i] == slot) {
			pos = static_cast<int>(i);
			break;
		}
	}

	bool canProceed = false;
	if (pos >= 0) {
		if (slot->IsExclusive()) {
			if (pos == 0)
				canProceed = true;
		} else {
			canProceed = true;
			for (int i = 0; i < pos; i++) {
				if (slots[i]->IsExclusive()) {
					canProceed = false;
					break;
				}
			}
		}
	}

	if (canProceed) {
		m_mutex.Unlock();
		return 0;
	}

	int err = -2141907302; /* 0x8055169A */
	if ((slot->lockFlags & 0xF00000u) == 0x200000u) {
		int cancelRet = CancelLowerPrioritySlots(slot);
		if (cancelRet < 0)
			err = cancelRet;
	}

	for (unsigned int i = 0; i < 16u; i++) {
		if (slots[i] == slot) {
			for (int j = static_cast<int>(i); j < 14; j++)
				slots[j] = slots[j + 1];
			slots[15] = 0;
			m_activeCount--;
			break;
		}
	}
	m_mutex.Unlock();
	return err;
}

int TrophyStorageArbiter::AcquireSystemMount(void *owner, int userId,
					       TrophyRefCountedMount **mountSlot)
{
	(void)userId;
	m_mutex.Lock();
	bool found = false;
	for (unsigned int i = 0; i < 16; i++) {
		if (reinterpret_cast<void * const *>(m_state)[i] == owner) {
			found = true;
			break;
		}
	}
	if (!found) {
		m_mutex.Unlock();
		return -2141907291; /* 0x805516A5 */
	}
	if (mountSlot[0] != 0) {
		uintptr_t count = reinterpret_cast<uintptr_t>(mountSlot[1]);
		mountSlot[1] = reinterpret_cast<TrophyRefCountedMount *>(count + 1);
		m_mutex.Unlock();
		return 0;
	}
	int ret = m_systemMount.Mount();
	if (ret < 0) {
		m_mutex.Unlock();
		return ret;
	}
	mountSlot[0] = &m_systemMount;
	m_mutex.Unlock();
	return 0;
}

int TrophyUserMount::CheckCommId(const TrophyCommId *commId) const
{
	if (m_mounted == 0)
		return -2141907251; /* 0x805516CD */
	if (m_commId.Equals(*commId))
		return 0;
	return -2141907251;
}

static inline int mountUserMountById(int mountId, const TrophyCommId *commId,
				     unsigned char *mounted, char *mountPoint,
				     TrophyCommId *storedCommId, int *refCount)
{
	if (*mounted != 0) {
		if (!storedCommId->Equals(*commId))
			return -2141907251; /* 0x805516CD */
		(*refCount)++;
		return 0;
	}
	char commIdStr[16];
	int ret = commId->FormatToString(commIdStr, sizeof(commIdStr));
	if (ret < 0)
		return ret;
	ret = sceAppMgrTrophyMountById(mountId, commIdStr, mountPoint);
	if (ret < 0)
		return ret;
	*storedCommId = *commId;
	*mounted = 1;
	*refCount = 0;
	return 0;
}

int TrophyUserMount::MountPrimary(int userId, const TrophyCommId *commId)
{
	(void)userId;
	return mountUserMountById(303, commId, &m_mounted, m_mountPoint, &m_commId, &m_refCount);
}

int TrophyUserMount::MountSecondary(int userId, const TrophyCommId *commId)
{
	(void)userId;
	return mountUserMountById(304, commId, &m_mounted, m_mountPoint, &m_commId, &m_refCount);
}

int TrophyStorageArbiter::AcquireTitleDataMount(void *owner, int userId,
						const TrophyCommId *commId,
						TrophyRefCountedMount **mountSlot)
{
	m_mutex.Lock();
	bool found = false;
	for (unsigned int i = 0; i < 16; i++) {
		if (reinterpret_cast<void * const *>(m_state)[i] == owner) {
			found = true;
			break;
		}
	}
	if (!found) {
		m_mutex.Unlock();
		return -2141907291; /* 0x805516A5 */
	}
	if (mountSlot[0] != 0) {
		int ret = static_cast<TrophyUserMount *>(mountSlot[0])->CheckCommId(commId);
		if (ret < 0) {
			m_mutex.Unlock();
			return ret;
		}
		uintptr_t count = reinterpret_cast<uintptr_t>(mountSlot[1]);
		mountSlot[1] = reinterpret_cast<TrophyRefCountedMount *>(count + 1);
		m_mutex.Unlock();
		return 0;
	}
	int ret = m_primaryMount.MountPrimary(userId, commId);
	if (ret < 0) {
		m_mutex.Unlock();
		return ret;
	}
	mountSlot[0] = &m_primaryMount;
	m_mutex.Unlock();
	return 0;
}

int TrophyStorageArbiter::AcquireTitleBackupMount(void *owner, int userId,
						  const TrophyCommId *commId,
						  TrophyRefCountedMount **mountSlot)
{
	m_mutex.Lock();
	bool found = false;
	for (unsigned int i = 0; i < 16; i++) {
		if (reinterpret_cast<void * const *>(m_state)[i] == owner) {
			found = true;
			break;
		}
	}
	if (!found) {
		m_mutex.Unlock();
		return -2141907291; /* 0x805516A5 */
	}
	if (mountSlot[0] != 0) {
		int ret = static_cast<TrophyUserMount *>(mountSlot[0])->CheckCommId(commId);
		if (ret < 0) {
			m_mutex.Unlock();
			return ret;
		}
		uintptr_t count = reinterpret_cast<uintptr_t>(mountSlot[1]);
		mountSlot[1] = reinterpret_cast<TrophyRefCountedMount *>(count + 1);
		m_mutex.Unlock();
		return 0;
	}
	int ret = m_secondaryMount.MountSecondary(userId, commId);
	if (ret < 0) {
		m_mutex.Unlock();
		return ret;
	}
	mountSlot[0] = &m_secondaryMount;
	m_mutex.Unlock();
	return 0;
}

int TrophyStorageArbiter::ReleaseMount(void *owner, TrophyRefCountedMount **mountSlot,
				       bool forceUnmount)
{
	m_mutex.Lock();
	bool found = false;
	for (unsigned int i = 0; i < 16; i++) {
		if (reinterpret_cast<void * const *>(m_state)[i] == owner) {
			found = true;
			break;
		}
	}
	if (!found) {
		m_mutex.Unlock();
		return -2141907291; /* 0x805516A5 */
	}
	TrophyRefCountedMount *mnt = mountSlot[0];
	if (mnt == 0) {
		m_mutex.Unlock();
		return -2141907456; /* 0x80551600 */
	}
	if (forceUnmount) {
		int ret = mnt->Unmount();
		if (ret < 0) {
			m_mutex.Unlock();
			return ret;
		}
		mountSlot[0] = 0;
		mountSlot[1] = 0;
	} else {
		uintptr_t count = reinterpret_cast<uintptr_t>(mountSlot[1]);
		if (count != 0) {
			mountSlot[1] = reinterpret_cast<TrophyRefCountedMount *>(count - 1);
		} else {
			int ret = mnt->Unmount();
			if (ret < 0) {
				m_mutex.Unlock();
				return ret;
			}
			mountSlot[0] = 0;
			mountSlot[1] = 0;
		}
	}
	m_mutex.Unlock();
	return 0;
}
