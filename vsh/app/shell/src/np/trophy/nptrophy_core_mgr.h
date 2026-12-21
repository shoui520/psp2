/*
 * nptrophy_core_mgr.h: core service manager, client sessions, object pools,
 * mount point, storage arbiter, and debug config table for SceNpTrophy
 * (0x812C7F70..0x812CA000, 0x812CC3E0..0x812CC467, 0x812CDB98..0x812CDC7B).
 */
#ifndef SHELL_NP_TROPHY_CORE_MGR_H
#define SHELL_NP_TROPHY_CORE_MGR_H

#include "nptrophy_runtime.h"
#include "nptrophy_io.h"

#define NP_TROPHY_ERR_LIMIT_REACHED		-2141907450	/* 0x80551606 */
#define NP_TROPHY_ERR_ABORTED			-2141907449	/* 0x80551607 */
#define NP_TROPHY_ERR_INVALID_HANDLE		-2141907448	/* 0x80551608 */
#define NP_TROPHY_ERR_INVALID_CONTEXT		-2141907447	/* 0x80551609 */
#define NP_TROPHY_ERR_INVALID_STREAM		-2141907298	/* 0x8055169E */
#define NP_TROPHY_ERR_HANDLE_IN_USE		-2141907297	/* 0x8055169F */
#define NP_TROPHY_ERR_SESSION_EXISTS		-2141907286	/* 0x805516AA */
#define NP_TROPHY_ERR_SESSION_NOT_FOUND		-2141907285	/* 0x805516AB */

#define NP_TROPHY_MAX_CLIENTS			8
#define NP_TROPHY_POOL_CAP_LARGE		16
#define NP_TROPHY_POOL_CAP_SMALL		4

struct TrophyDebugConfigEntry {
	const char *name;
	int defaultVal;
	int currentVal;
};

struct TrophyPoolBase {
	TrophyLwMutex *m_mutex;
};

template <typename T, unsigned int N, int ErrNotFound = NP_TROPHY_ERR_INVALID_HANDLE>
struct TrophyObjectPool {
	TrophyLwMutex *m_mutex;
	T *m_slots[N];
	unsigned int m_unused;
	unsigned int m_capacity;
	int m_count;

	TrophyObjectPool() : m_mutex(0), m_capacity(N), m_count(0) {}

	void DestroyAll() {
		if (m_mutex != 0) {
			for (unsigned int i = 0; i < N; i++) {
				if (m_slots[i] != 0) {
					delete m_slots[i];
				}
			}
		}
	}

	void DeactivateAll() {
		m_mutex->Lock();
		for (unsigned int i = 0; i < N; i++) {
			T *entry = m_slots[i];
			if (entry != 0) {
				entry->m_active = 0;
				if (entry->m_refCount <= 0) {
					entry->m_pool->m_count--;
					entry->onDestroy();
					delete entry;
				}
			}
		}
		m_mutex->Unlock();
	}

	inline int FindById(int id, T **outEntry) {
		if (m_mutex == 0)
			return ErrNotFound;
		m_mutex->Lock();
		T *found = 0;
		for (unsigned int i = 0; i < N; i++) {
			T *entry = m_slots[i];
			if (entry != 0 && entry->m_id == id && entry->m_active != 0) {
				found = entry;
				break;
			}
		}
		if (found == 0) {
			m_mutex->Unlock();
			return ErrNotFound;
		}
		if (*outEntry != 0) {
			(*outEntry)->Release();
		}
		*outEntry = found;
		found->AddRef();
		m_mutex->Unlock();
		return 0;
	}

	inline __attribute__((always_inline)) void SetErrorAll(int err) {
		TrophyLwMutex *mtx = m_mutex;
		mtx->Lock();
		for (unsigned int i = 0; i < N; i++) {
			T *entry = m_slots[i];
			if (entry != 0) {
				entry->m_lastError = err;
				entry->m_inUse = 0;
				if (entry->m_refCount <= 0 && entry->m_idleNotified == 0) {
					entry->onIdle();
					entry->m_idleNotified = 1;
				}
			}
		}
		mtx->Unlock();
	}

	void ClearErrorAll() {
		m_mutex->Lock();
		for (unsigned int i = 0; i < N; i++) {
			T *entry = m_slots[i];
			if (entry != 0 && entry->m_active != 0) {
				entry->m_destroyed = 0;
				entry->m_lastError = 0;
			}
		}
		m_mutex->Unlock();
	}

	int HasActiveEntries() const {
		if (m_mutex == 0)
			return 0;
		m_mutex->Lock();
		for (unsigned int i = 0; i < N; i++) {
			if (m_slots[i] != 0) {
				m_mutex->Unlock();
				return 1;
			}
		}
		m_mutex->Unlock();
		return 0;
	}

	inline int RegisterEntry(T *entry, int (*nextIdFn)(), T **outEntry) {
		if (m_mutex == 0)
			return NP_TROPHY_ERR_LIMIT_REACHED;
		m_mutex->Lock();
		unsigned int freeIdx = N;
		for (unsigned int i = 0; i < N; i++) {
			if (m_slots[i] == 0) {
				freeIdx = i;
				break;
			}
		}
		if (freeIdx >= N) {
			m_mutex->Unlock();
			return NP_TROPHY_ERR_LIMIT_REACHED;
		}
		int newId = 0;
		bool collision = true;
		while (collision) {
			newId = nextIdFn();
			collision = false;
			for (unsigned int i = 0; i < N; i++) {
				T *existing = m_slots[i];
				if (existing != 0 && existing->m_id == newId && existing->m_active != 0) {
					collision = true;
					break;
				}
			}
		}
		entry->m_id = newId;
		m_slots[freeIdx] = entry;
		entry->m_refCount = 0;
		entry->m_inUse = 1;
		entry->m_idleNotified = 0;
		entry->m_active = 1;
		entry->m_pool = this;
		entry->m_slot = &m_slots[freeIdx];
		m_count++;
		entry->onInit();
		if (outEntry != 0) {
			if (*outEntry != 0) {
				(*outEntry)->Release();
			}
			*outEntry = entry;
			entry->AddRef();
		}
		m_mutex->Unlock();
		return 0;
	}
};

/* Base entry stored inside TrophyObjectPool (vtable 0x8153A9B0, 6 slots) */
template <unsigned int N, int ErrNotFound = NP_TROPHY_ERR_INVALID_HANDLE, int Tag = 0>
class TrophyPoolEntryBase : public TrophyHeapObject {
public:
	TrophyPoolEntryBase()
		: m_id(0),
		  m_destroyed(0),
		  m_inUse(1),
		  m_idleNotified(0),
		  m_lastError(0),
		  m_active(0),
		  m_refCount(0),
		  m_pool(0),
		  m_slot(0)
	{
	}

	virtual ~TrophyPoolEntryBase()
	{
		if (m_slot != 0) {
			*m_slot = 0;
			m_slot = 0;
		}
	}

	/* 0x8143295C */
	virtual bool Equals(const TrophyPoolEntryBase *other) const { return m_id == other->m_id; }
	virtual void onInit() {}
	virtual void onDestroy() {}
	virtual void onIdle() {}

	void AddRef() {
		TrophyLwMutex *mtx = m_pool->m_mutex;
		mtx->Lock();
		m_refCount++;
		mtx->Unlock();
	}

	void Release() {
		TrophyLwMutex *mtx = m_pool->m_mutex;
		mtx->Lock();
		m_refCount--;
		if (m_refCount <= 0) {
			if (m_active != 0 && m_destroyed == 0) {
				if (m_inUse == 0) {
					if (m_idleNotified == 0) {
						onIdle();
					}
					m_idleNotified = 1;
				}
			} else {
				m_pool->m_count--;
				onDestroy();
				delete this;
			}
		}
		mtx->Unlock();
	}

	void Deactivate() {
		TrophyLwMutex *mtx = m_pool->m_mutex;
		mtx->Lock();
		m_active = 0;
		if (m_refCount <= 0) {
			m_pool->m_count--;
			onDestroy();
			delete this;
		}
		mtx->Unlock();
	}

	int m_id;					/* +0x04 */
	unsigned char m_destroyed;			/* +0x08 */
	unsigned char m_inUse;				/* +0x09 */
	unsigned char m_idleNotified;			/* +0x0A */
	int m_lastError;				/* +0x0C */
	unsigned char m_active;				/* +0x10 */
	int m_refCount;					/* +0x14 */
	TrophyObjectPool<TrophyPoolEntryBase<N, ErrNotFound, Tag>, N, ErrNotFound> *m_pool;	/* +0x18 */
	TrophyPoolEntryBase<N, ErrNotFound, Tag> **m_slot;		/* +0x1C */
};

typedef TrophyPoolEntryBase<NP_TROPHY_POOL_CAP_LARGE, NP_TROPHY_ERR_INVALID_HANDLE, 0> TrophyPoolEntry;
typedef TrophyPoolEntryBase<NP_TROPHY_POOL_CAP_SMALL, NP_TROPHY_ERR_INVALID_CONTEXT, 0> TrophySmallPoolEntry;
typedef TrophyPoolEntryBase<NP_TROPHY_POOL_CAP_SMALL, NP_TROPHY_ERR_INVALID_STREAM, 0> TrophyStreamPoolEntry;
typedef TrophyPoolEntryBase<NP_TROPHY_POOL_CAP_LARGE, NP_TROPHY_ERR_INVALID_HANDLE, 1> TrophyTrpPoolEntryBase;
typedef TrophyPoolEntryBase<NP_TROPHY_POOL_CAP_LARGE, NP_TROPHY_ERR_INVALID_HANDLE, 2> TrophyStoragePoolEntryBase;
typedef TrophyPoolEntryBase<NP_TROPHY_POOL_CAP_LARGE, NP_TROPHY_ERR_INVALID_HANDLE, 3> TrophyTitleSessionEntryBase;

template <typename T>
class TrophyPoolEntryRef {
public:
	TrophyPoolEntryRef() : m_ptr(0) {}
	~TrophyPoolEntryRef() {
		if (m_ptr != 0) {
			m_ptr->Release();
			m_ptr = 0;
		}
	}
	T *Get() const { return m_ptr; }
	T **Addr() { return &m_ptr; }
	T *operator->() const { return m_ptr; }
	bool IsNull() const { return m_ptr == 0; }
	void Reset() {
		if (m_ptr != 0) {
			m_ptr->Release();
			m_ptr = 0;
		}
	}

private:
	T *m_ptr;
};

/* Handle pool entry (vtable 0x8153AF10, sizeof == 0x28) */
class TrophyHandleEntry : public TrophyPoolEntry {
public:
	TrophyHandleEntry();
	virtual ~TrophyHandleEntry();
	int InitHandle(int handleType);

	int m_handleType;				/* +0x20 */
	TrophyHandle *m_handleObj;			/* +0x24 */
};

/* Context entry (vtable 0x8153A9D0, sizeof == 0x2C) */
/* Context object owned by TrophyContextEntry (vtable 0x8153AC08, sizeof == 0x78) */
class TrophyConfHandle;
class TrophyContext : public TrophyHeapObject {
public:
	TrophyContext();
	virtual ~TrophyContext();

	int Init(int pid, const TrophyCommId *commId, const void *commSig, uint64_t options);
	int SetGradeMasks(const NpTrophyFlagArray *masks);
	bool HasCommSignature() const { return m_commSignature != 0; }
	int GetCommSignature(const void **outSig) const;
	int GetTrialFlag(bool *outIsTrial) const;
	int GetNetworkFlag(bool *outHasNetwork) const;
	int GetDebugFlag(bool *outIsDebug) const;

	int m_titleIdMode;				/* +0x04 */
	TrophyCommId m_commId;				/* +0x08 */
	void *m_commSignature;				/* +0x14 */
	void *m_titleId;				/* +0x18 */
	TrophyConfHandle *m_confHandle;			/* +0x1C */
	TrophyConfHandle *m_trpConfHandle;		/* +0x20 */
	int m_lang;					/* +0x24 */
	int m_systemLang;				/* +0x28 */
	NpTrophyFlagArray m_gradeMasks[4];		/* +0x2C (0x40) */
	uint64_t m_options;				/* +0x70 */

	TrophyConfHandle *GetConfHandle() const { return m_confHandle; }
	TrophyConfHandle *GetTrpConfHandle() const { return m_trpConfHandle; }
	int SetTrpConfHandle(TrophyConfHandle **ioHandle);
	int SetConfHandle(TrophyConfHandle **ioHandle);
};

class TrophyTitleStorage;
class TrophyConfStorage;
class TrophyContextEntry : public TrophySmallPoolEntry {
public:
	TrophyContextEntry();
	virtual ~TrophyContextEntry();

	int Init(int mode, int pid, const TrophyCommId *commId, const void *commSig,
		 uint64_t options);
	bool IsGameContext() const;
	bool IsSystemContext() const;
	bool IsReady() const;
	int MarkRegistered();
	int SetGradeMasks(const NpTrophyFlagArray *masks);
	int EnsureTrpConfHandle(TrophyHandle *handle, void *trpSource, uint64_t options);
	int EnsureStorageConfHandle(TrophyHandle *handle, TrophyTitleStorage *titleStorage);

	int m_titleIdMode;				/* +0x20 */
	TrophyContext *m_contextObj;			/* +0x24 */
	unsigned char m_isInitialized;			/* +0x28 */
	unsigned char m_isRegistered;			/* +0x29 */
};

/* Mount point wrapper (vtable 0x8153AC6C, sizeof == 0x18) */
class TrophyMountPoint {
public:
	TrophyMountPoint();
	virtual ~TrophyMountPoint();
	int Mount(int userId);
	bool IsMounted() const { return m_mounted != 0; }
	int Unmount();
	const char *GetPath() const { return (m_mounted != 0) ? m_mountPoint : 0; }

private:
	unsigned char m_mounted;			/* +0x04 */
	char m_mountPoint[16];				/* +0x05 */
};

/* Title session entry inside m_pool2 (sizeof >= 0x3C) */
class TrophyUserSession;
class TrophyConfSourceBase;
class TrophyTrpPoolEntry : public TrophyTrpPoolEntryBase {
public:
	TrophyTrpPoolEntry();
	virtual ~TrophyTrpPoolEntry();

	virtual bool Equals(const TrophyTrpPoolEntryBase *other) const;
	int Init(TrophyMountPoint *mountPoint, const TrophyCommId *commId);
	bool IsOpen() const;
	int EnsureOpen(TrophyHandle *handle);
	int Close();
	int CloseIfOpen();

	TrophyConfSourceBase *m_trpSource;		/* +0x20 */
	TrophyCommId m_commId;				/* +0x24 */
	TrophyMountPoint *m_mountPoint;			/* +0x30 */
};

class TrophyConfSource;

class TrophyStoragePoolEntry : public TrophyStoragePoolEntryBase {
public:
	TrophyStoragePoolEntry();
	virtual ~TrophyStoragePoolEntry();

	virtual bool Equals(const TrophyStoragePoolEntryBase *other) const;
	int Init(const TrophyCommId *commId);
	int CloseStorage();
	bool IsStorageOpen() const;
	bool HasOpenStorageFor(int ownerSessionId) const;
	int EnsureStorageOpen(int ownerSessionId, TrophyHandle *handle,
			      TrophyUserSession *userSession);
	int UninstallTitle(TrophyHandle *handle, TrophyUserSession *userSession);
	int SetupTitle(int ownerSessionId, TrophyHandle *handle, TrophyContext *context,
		       TrophyUserSession *userSession);
	int InstallTitle(int ownerSessionId, TrophyHandle *handle, TrophyContext *context,
			 TrophyUserSession *userSession, TrophyConfSource *source,
			 int *outPlatinumId);
	int UpdateTitle(int ownerSessionId, TrophyHandle *handle, TrophyContext *context,
			TrophyUserSession *userSession, TrophyConfSource *source,
			int *outPlatinumId);

	TrophyTitleStorage *m_titleStorage;		/* +0x20 */
	int m_ownerSessionId;				/* +0x24 */
	TrophyCommId m_commId;				/* +0x28 */
};

class TrophyTitleSessionEntry : public TrophyTitleSessionEntryBase {
public:
	TrophyTitleSessionEntry();
	virtual ~TrophyTitleSessionEntry();
	virtual void onIdle();
	int InitUserSession();
	int Open(TrophyHandle *handle, int userId, uint32_t flags);
	int CloseTitleStorage();
	int Close();

	TrophyTitleStorage *m_titleStorage;		/* +0x20 */
	int m_titleStorageFlags;			/* +0x24 */
	void *m_cachedConf;				/* +0x28 */
	int m_cachedFlags;				/* +0x2C */
	TrophyUserSession *m_userSession;		/* +0x30 */
	TrophyStoragePoolEntry *m_storageSlot;		/* +0x34 */
	TrophyTrpPoolEntry *m_mountSlot;		/* +0x38 */
};

/* Stream entry inside m_pool5 (vtable 0x8153AAE0, sizeof == 0x2C) */
class TrophyStreamEntry : public TrophyStreamPoolEntry {
public:
	TrophyStreamEntry();
	int Close();
	int OpenConfStream(TrophyHandle *handle, TrophyTitleStorage *titleStorage,
			   uint64_t *outSize);
	int OpenTitleIconStream(TrophyHandle *handle, TrophyTitleStorage *titleStorage,
				uint64_t *outSize);
	int OpenGroupIconStream(TrophyHandle *handle, TrophyTitleStorage *titleStorage, int groupId,
				uint64_t *outSize);
	int OpenTrophyIconStream(TrophyHandle *handle, TrophyTitleStorage *titleStorage,
				 int trophyId, uint64_t *outSize);
	int OpenTrpTitleIconStream(TrophyHandle *handle, void *trpSource, int lang,
				   uint64_t *outSize);
	int OpenTrpGroupIconStream(TrophyHandle *handle, void *trpSource, int groupId, int lang,
				   uint64_t *outSize);
	int OpenTrpTrophyIconStream(TrophyHandle *handle, void *trpSource, int trophyId,
				    uint64_t *outSize);

	void *m_reader;					/* +0x20 */
	TrophyInputStream *m_stream;			/* +0x24 */
	TrophyHeapObject *m_owner;			/* +0x28 */
};

/* Client session (vtable 0x8153AA30, sizeof == 0x1A8) */
class TrophyClientSession {
public:
	TrophyClientSession();
	virtual ~TrophyClientSession();

	int Open(SceUID pid, IPMI::Session *session, TrophyLwMutex *mutex);
	int Close();
	void SetError(int err);
	void ClearError();
	void SetPool2Error(int err);
	void SetPool5Error(int err);
	int HasActiveEntries() const;
	int CreateHandle(int handleType, TrophyPoolEntry **outEntry);
	int FindHandle(int handleId, TrophyPoolEntry **outEntry);
	int FindContextSlot(int ctxId, TrophySmallPoolEntry **outEntry);
	int CreateContextSlot(int mode, int pid, const TrophyCommId *commId, const void *commSig,
			      uint64_t options, TrophySmallPoolEntry **outSlot);
	int CreateTitleSessionSlot(TrophyTitleSessionEntryBase **outSlot);
	int FindTitleSession(int titleSessionId, TrophyTitleSessionEntryBase **outEntry, bool ignoreError);
	int CreateStreamSlot(TrophyStreamPoolEntry **outSlot);
	int FindStream(int streamId, TrophyStreamPoolEntry **outEntry, bool ignoreError);
	int CreateStorageSlot(const TrophyCommId *commId, TrophyStoragePoolEntry **outSlot);
	int AcquireStorageSlot(TrophyTitleSessionEntry **ioSession, const TrophyCommId *commId);
	int CreateTrpSlot(const TrophyCommId *commId, TrophyTrpPoolEntry **outSlot);
	int AcquireTrpSlot(TrophyTitleSessionEntry **ioSession, const TrophyCommId *commId);
	void CloseAllTitleStorages();

	int m_inUse;								/* +0x04 */
	SceUID m_processId;							/* +0x08 */
	IPMI::Session *m_session;						/* +0x0C */
	TrophyObjectPool<TrophyPoolEntry, NP_TROPHY_POOL_CAP_LARGE, NP_TROPHY_ERR_INVALID_HANDLE> m_handlePool;		/* +0x10 (0x50) */
	TrophyObjectPool<TrophySmallPoolEntry, NP_TROPHY_POOL_CAP_SMALL, NP_TROPHY_ERR_INVALID_CONTEXT> m_contextPool;	/* +0x60 (0x20) */
	TrophyObjectPool<TrophyTitleSessionEntryBase, NP_TROPHY_POOL_CAP_LARGE, NP_TROPHY_ERR_INVALID_HANDLE> m_pool2;	/* +0x80 (0x50) */
	TrophyObjectPool<TrophyStoragePoolEntryBase, NP_TROPHY_POOL_CAP_LARGE, NP_TROPHY_ERR_INVALID_HANDLE> m_pool3;	/* +0xD0 (0x50) */
	TrophyObjectPool<TrophyTrpPoolEntryBase, NP_TROPHY_POOL_CAP_LARGE, NP_TROPHY_ERR_INVALID_HANDLE> m_pool4;	/* +0x120 (0x50) */
	TrophyObjectPool<TrophyStreamPoolEntry, NP_TROPHY_POOL_CAP_SMALL, NP_TROPHY_ERR_INVALID_STREAM> m_pool5;	/* +0x170 (0x20) */
	TrophyMountPoint m_mountPoint;							/* +0x190 (0x18) */
};

/* Service manager singleton (vtable 0x8153A9A0, sizeof == 0xD68) */
class TrophyServiceManager : public TrophyHeapObject {
public:
	TrophyServiceManager();
	virtual ~TrophyServiceManager();

	int Init();
	void Term();
	int FindSession(TrophyClientSession **outSession, SceUID pid, IPMI::Session *session);
	int OnClientConnect(SceUID pid, IPMI::Session *session);
	int OnClientDisconnect(SceUID pid, IPMI::Session *session, int reason);
	int Suspend(SceUID pid);
	int Resume(SceUID pid);

	TrophyLwMutex m_mutex;							/* +0x08 (0x20) */
	TrophyClientSession m_sessions[NP_TROPHY_MAX_CLIENTS];			/* +0x28 (8 * 0x1A8) */
};

extern "C" int sceAppMgrUmount(const char *mountPoint);

/* Ref-counted mount base (vtable 0x8153AD18, sizeof == 0x1C) */
class TrophyRefCountedMount {
public:
	TrophyRefCountedMount();
	virtual ~TrophyRefCountedMount()
	{
		if (m_mounted != 0 && sceAppMgrUmount(m_mountPoint) >= 0) {
			m_mounted = 0;
		}
	}
	virtual int Unmount();
	const char *GetPath() const;

protected:
	unsigned char m_mounted;			/* +0x04 */
	char m_mountPoint[16];				/* +0x05 */
	int m_refCount;					/* +0x18 */
};

/* System trophy mount (vtable 0x8153AD2C, sizeof == 0x1C) */
class TrophySystemMount : public TrophyRefCountedMount {
public:
	TrophySystemMount();
	int Mount();
	virtual int Unmount();
	const char *GetPath() const;
};

/* Per-title trophy mount (vtable 0x8153AD40, sizeof == 0x28) */
class TrophyUserMount : public TrophyRefCountedMount {
public:
	TrophyUserMount();
	virtual ~TrophyUserMount();
	int CheckCommId(const TrophyCommId *commId) const;
	int MountPrimary(int userId, const TrophyCommId *commId);
	int MountSecondary(int userId, const TrophyCommId *commId);
	virtual int Unmount();
	const char *GetPath() const;

private:
	TrophyCommId m_commId;				/* +0x1C */
};

/* Storage arbiter singleton (vtable 0x8153ACF8, sizeof == 0xD8) */
class TrophyStorageArbiter : public TrophyHeapObject {
public:
	TrophyStorageArbiter();
	virtual ~TrophyStorageArbiter();

	static int CreateInstance();
	static void DestroyInstance();
	static int GetInstance(TrophyStorageArbiter **outArbiter);
	int CancelLowerPrioritySlots(void *slot);
	int RegisterMountSlot(void *slot);
	int AcquireSystemMount(void *owner, int userId, TrophyRefCountedMount **mountSlot);
	int AcquireTitleDataMount(void *owner, int userId, const TrophyCommId *commId,
				  TrophyRefCountedMount **mountSlot);
	int AcquireTitleBackupMount(void *owner, int userId, const TrophyCommId *commId,
				    TrophyRefCountedMount **mountSlot);
	int ReleaseMount(void *owner, TrophyRefCountedMount **mountSlot, bool forceUnmount);
	int UnregisterMountSlot(void *slot);

	TrophyLwMutex m_mutex;				/* +0x08 (0x20) */
	unsigned char m_state[0x40];			/* +0x28 (0x40) */
	int m_activeCount;				/* +0x68 */
	TrophySystemMount m_systemMount;		/* +0x6C (0x1C) */
	TrophyUserMount m_primaryMount;			/* +0x88 (0x28) */
	TrophyUserMount m_secondaryMount;		/* +0xB0 (0x28) */
};

extern TrophyServiceManager *g_trophyServiceMgr;
extern TrophyStorageArbiter *g_trophyStorageArbiter;
extern int g_trophyCoreInitFlags;
extern TrophyDebugConfigEntry g_trophyDebugConfig[2];

int npTrophyCoreCheckInit();
int npTrophyNextHandleId();
int npTrophyNextContextId();
int npTrophyNextStreamId();

int npTrophyDebugSetParam(const char *name, const void *buf, SceSize bufSize);
int npTrophyDebugGetParam(const char *name, void *outBuf, SceSize bufSize);
int npTrophyDebugUpdateParam(int cmd, const void *buf, SceSize bufSize);
int npTrophyIsSyncInGameDisabled();
int npTrophyIsFakeTrialFlagEnabled();

#endif /* SHELL_NP_TROPHY_CORE_MGR_H */
