/*
 * Internal declarations for SceNpTrophy (vs0:sys/external/np_trophy.suprx).
 */
#ifndef NP_TROPHY_INTERNAL_H
#define NP_TROPHY_INTERNAL_H

#include <stddef.h>
#include <fw.h>
#include <scetypes.h>
#include <kernel/threadmgr.h>
#include <kernel/sysmem.h>
#include <libkernel/libkernel.h>
#include <np/np_common.h>
#include <np/np_manager.h>
#include <np/np_trophy.h>
#include <vsh/app/common/include/np_common/np_common.h>
#include "../../../../../lowlayer/src/blocking_ipc/blocking_ipc_client.h"

extern "C" {
#if !FW_TYPE_TOOL
#include <kernel/regmgr.h>
#endif

/* SceNpManager internal exports */
int SceNpManager_96DF1B76(SceNpCommunicationConfig *commConf);
void SceNpManager_9554802B(const void *data1, const void *data2, const void *data3);

/* SceIpmi BlockingIpc::Client exports */
SceSize SceIpmi_296D44D4(const BlockingIpc::Client::Config *pConfig);
int _ZN11BlockingIpc6Client6createEPPS0_PKNS0_6ConfigEPv(BlockingIpc::Client **ppClient,
		     const BlockingIpc::Client::Config *pConfig, void *pMemory);
int _ZN11BlockingIpc6Client7connectEv(BlockingIpc::Client *pClient);
int _ZN11BlockingIpc6Client10disconnectEv(BlockingIpc::Client *pClient);
int _ZN11BlockingIpc6Client7destroyEv(BlockingIpc::Client *pClient);
IPMI::Client *SceIpmi_1372C7B7(BlockingIpc::Client *pClient);
int _ZN11BlockingIpc6Client13createRequestEPiPKvj(BlockingIpc::Client *pClient, int *pRequestId,
		     const void *pParam, SceSize paramSize);
int _ZN11BlockingIpc6Client14destroyRequestEi(BlockingIpc::Client *pClient, int requestId);
int _ZN11BlockingIpc6Client12abortRequestEi(BlockingIpc::Client *pClient, int requestId);
int SceIpmi_7C002FEC(BlockingIpc::Client *pClient, int requestId,
		     BlockingIpc::Client::Handle *pHandle);
int SceIpmi_7E079E19(BlockingIpc::Client *pClient,
		     const BlockingIpc::Client::Handle *pHandle, SceUInt32 *pTimeout);
int _ZN11BlockingIpc6Client14endBlockingIpcEi(BlockingIpc::Client *pClient, int requestId);
}

/* SceNpTrophy error codes (0x805516xx) */
#define NP_TROPHY_ERR_UNKNOWN			-2141907456	/* 0x80551600 */
#define NP_TROPHY_ERR_NOT_INIT			-2141907455	/* 0x80551601 */
#define NP_TROPHY_ERR_ALREADY_INIT		-2141907454	/* 0x80551602 */
#define NP_TROPHY_ERR_OUT_OF_MEMORY		-2141907453	/* 0x80551603 */
#define NP_TROPHY_ERR_INVALID_ARGUMENT		-2141907452	/* 0x80551604 */
#define NP_TROPHY_ERR_INSUFFICIENT		-2141907451	/* 0x80551605 */
#define NP_TROPHY_ERR_EXCEEDS_MAX		-2141907450	/* 0x80551606 */
#define NP_TROPHY_ERR_ABORT			-2141907449	/* 0x80551607 */
#define NP_TROPHY_ERR_INVALID_HANDLE		-2141907448	/* 0x80551608 */
#define NP_TROPHY_ERR_INVALID_CONTEXT		-2141907447	/* 0x80551609 */
#define NP_TROPHY_ERR_CONTEXT_ALREADY_EXISTS	-2141907434	/* 0x80551616 */
#define NP_TROPHY_ERR_SESSION_BUSY		-2141907302	/* 0x8055169A */
#define NP_TROPHY_ERR_BUSY			-2141907297	/* 0x8055169F */
#define NP_TROPHY_ERR_SESSION_EXPIRED		-2141907265	/* 0x805516BF */
#define IPMI_ERR_SESSION_BUSY			-2147351286	/* 0x8002050A */

#define NP_TROPHY_MEMBLOCK_TYPE			0x0C20D060U
#define NP_TROPHY_HEAP_SIZE			0x80000U
#define NP_TROPHY_INIT_MAGIC			0x01000003U
#define NP_TROPHY_MAX_GROUPS			32U
#define NP_TROPHY_MAX_TROPHIES			128U
#define NP_TROPHY_STREAM_CHUNK_SIZE		2048U

/* IPC method IDs (0x090000..0x090046) */
enum NpTrophyIpcCmd {
	NP_TROPHY_CMD_CREATE_CONTEXT		= 0x090000,
	NP_TROPHY_CMD_DESTROY_CONTEXT		= 0x090001,
	NP_TROPHY_CMD_CREATE_TITLE_SESSION	= 0x090002,
	NP_TROPHY_CMD_DESTROY_TITLE_SESSION	= 0x090003,
	NP_TROPHY_CMD_GET_HANDLE_PROGRESS	= 0x090004,
	NP_TROPHY_CMD_REGISTER_CONTEXT_DATA	= 0x090005,
	NP_TROPHY_CMD_READ_CONTEXT_DATA		= 0x090006,
	NP_TROPHY_CMD_UPDATE_CONTEXT_DATA	= 0x090007,
	NP_TROPHY_CMD_REMOVE_ALL_TITLES		= 0x090008,
	NP_TROPHY_CMD_REMOVE_ALL_TITLES_RES	= 0x090009,
	NP_TROPHY_CMD_CHECK_RECOVERY		= 0x09000A,
	NP_TROPHY_CMD_CHECK_RECOVERY_RES	= 0x09000B,
	NP_TROPHY_CMD_PERFORM_RECOVERY		= 0x09000C,
	NP_TROPHY_CMD_PERFORM_RECOVERY_RES	= 0x09000D,
	NP_TROPHY_CMD_GET_USER_FILE_STATUS	= 0x09000E,
	NP_TROPHY_CMD_GET_USER_FILE_STATUS_RES	= 0x09000F,
	NP_TROPHY_CMD_GET_USER_TITLE_INFO	= 0x090010,
	NP_TROPHY_CMD_GET_USER_TITLE_INFO_RES	= 0x090011,
	NP_TROPHY_CMD_GET_NEXT_TITLE_STATUS	= 0x090012,
	NP_TROPHY_CMD_GET_NEXT_TITLE_STATUS_RES	= 0x090013,
	NP_TROPHY_CMD_GET_TITLE_FOR_REMOVAL	= 0x090014,
	NP_TROPHY_CMD_GET_TITLE_FOR_REMOVAL_RES	= 0x090015,
	NP_TROPHY_CMD_CHECK_NET_SYNC		= 0x090016,
	NP_TROPHY_CMD_CHECK_NET_SYNC_RES	= 0x090017,
	NP_TROPHY_CMD_NET_SYNC_TITLES		= 0x090018,
	NP_TROPHY_CMD_NET_SYNC_TITLES_RES	= 0x090019,
	NP_TROPHY_CMD_GET_TITLE_STATUS_GAME	= 0x09001A,
	NP_TROPHY_CMD_GET_TITLE_STATUS_GAME_RES	= 0x09001B,
	NP_TROPHY_CMD_INSTALL_TITLE		= 0x09001C,
	NP_TROPHY_CMD_INSTALL_TITLE_RES		= 0x09001D,
	NP_TROPHY_CMD_UPDATE_TITLE		= 0x09001E,
	NP_TROPHY_CMD_UPDATE_TITLE_RES		= 0x09001F,
	NP_TROPHY_CMD_SETUP_TITLE		= 0x090020,
	NP_TROPHY_CMD_SETUP_TITLE_RES		= 0x090021,
	NP_TROPHY_CMD_REMOVE_TITLE		= 0x090022,
	NP_TROPHY_CMD_REMOVE_TITLE_RES		= 0x090023,
	NP_TROPHY_CMD_GET_TITLE_FILE_STATUS	= 0x090024,
	NP_TROPHY_CMD_GET_TITLE_FILE_STATUS_RES	= 0x090025,
	NP_TROPHY_CMD_GET_TITLE_SYNC_STATUS	= 0x090026,
	NP_TROPHY_CMD_GET_TITLE_SYNC_STATUS_RES	= 0x090027,
	NP_TROPHY_CMD_GET_UNLOCKED_FLAG_ARRAY	= 0x090028,
	NP_TROPHY_CMD_GET_UNLOCKED_FLAG_ARR_RES	= 0x090029,
	NP_TROPHY_CMD_GET_TROPHY_TITLE_DATA	= 0x09002A,
	NP_TROPHY_CMD_GET_TROPHY_TITLE_DATA_RES	= 0x09002B,
	NP_TROPHY_CMD_GET_TROPHY_GROUP_DATA	= 0x09002C,
	NP_TROPHY_CMD_GET_TROPHY_GROUP_DATA_RES	= 0x09002D,
	NP_TROPHY_CMD_GET_TROPHY_DATA		= 0x09002E,
	NP_TROPHY_CMD_GET_TROPHY_DATA_RES	= 0x09002F,
	NP_TROPHY_CMD_GET_GAME_INFO		= 0x090030,
	NP_TROPHY_CMD_GET_GAME_INFO_RES		= 0x090031,
	NP_TROPHY_CMD_GET_GROUP_INFO		= 0x090032,
	NP_TROPHY_CMD_GET_GROUP_INFO_RES	= 0x090033,
	NP_TROPHY_CMD_GET_TROPHY_INFO		= 0x090034,
	NP_TROPHY_CMD_GET_TROPHY_INFO_RES	= 0x090035,
	NP_TROPHY_CMD_DEBUG_UNLOCK_TROPHY	= 0x090036,
	NP_TROPHY_CMD_DEBUG_UNLOCK_TROPHY_RES	= 0x090037,
	NP_TROPHY_CMD_DEBUG_LOCK_TROPHY		= 0x090038,
	NP_TROPHY_CMD_DEBUG_LOCK_TROPHY_RES	= 0x090039,
	NP_TROPHY_CMD_UNLOCK_TROPHY		= 0x09003A,
	NP_TROPHY_CMD_UNLOCK_TROPHY_RES		= 0x09003B,
	NP_TROPHY_CMD_OPEN_TITLE_ICON_STREAM	= 0x09003E,
	NP_TROPHY_CMD_OPEN_TITLE_ICON_RES	= 0x09003F,
	NP_TROPHY_CMD_OPEN_GROUP_ICON_STREAM	= 0x090040,
	NP_TROPHY_CMD_OPEN_GROUP_ICON_RES	= 0x090041,
	NP_TROPHY_CMD_OPEN_TROPHY_ICON_STREAM	= 0x090042,
	NP_TROPHY_CMD_OPEN_TROPHY_ICON_RES	= 0x090043,
	NP_TROPHY_CMD_READ_STREAM		= 0x090044,
	NP_TROPHY_CMD_READ_STREAM_RES		= 0x090045,
	NP_TROPHY_CMD_CLOSE_STREAM		= 0x090046
};

/* Allocator callback table (0x81013018) */
struct TrophyAllocator {
	void *(*mallocFn)(SceSize size, void *userdata);
	void *(*reallocFn)(void *ptr, SceSize size, void *userdata);
	void (*freeFn)(void *ptr, void *userdata);
	void *userdata;
};

/* Base class for allocator-backed objects */
class TrophyHeapObject {
public:
	virtual ~TrophyHeapObject() {}
	static void *operator new(size_t size, const TrophyAllocator *alloc);
	static void operator delete(void *ptr);
};

/* 12-byte trophy communication ID wrapper */
class TrophyCommId {
public:
	TrophyCommId(const TrophyCommId &other);
	~TrophyCommId();
	bool equals(const TrophyCommId &other) const;

	SceUInt8 data[12];
};

/* Lightweight mutex wrapper (32 bytes) */
class TrophyLwMutex {
public:
	TrophyLwMutex();
	~TrophyLwMutex();

	void term();
	int init(const char *name, int flags);
	void lock();
	void unlock();

private:
	SceKernelLwMutexWork m_work;
};

/* Scoped RAII lock holding a pointer to a TrophyLwMutex */
class ScopedLock {
public:
	inline explicit ScopedLock(TrophyLwMutex *mtx) : m_mutex(mtx)
	{
		m_mutex->lock();
	}
	inline ~ScopedLock()
	{
		m_mutex->unlock();
	}

private:
	TrophyLwMutex *m_mutex;
};

/* Heap mspace wrapper */
class TrophyMspace {
public:
#if defined(NP_TROPHY_NAMED_HEAP)
	int create(void *memblock, SceSize size, const char *);
#else
	int create(void *memblock, SceSize size);
#endif
	void destroy();
	void *alloc(SceSize size);
	void *realloc(void *ptr, SceSize size);
	void free(void *ptr);

private:
	void *m_mspace;
};

template <typename T, int Capacity>
class ObjectPool;

/* Refcounted object stored in an ObjectPool<T, Capacity> */
template <typename T, int Capacity>
class PoolObjectBase : public TrophyHeapObject {
public:
	PoolObjectBase()
		: m_id(0), m_forceDestroy(false), m_keepAlive(true),
		  m_idleNotified(false), m_reserved(0), m_active(false),
		  m_refCount(0), m_pool(NULL), m_slotPtr(NULL)
	{
	}

	virtual ~PoolObjectBase()
	{
		if (m_slotPtr != NULL) {
			*m_slotPtr = NULL;
			m_slotPtr = NULL;
		}
	}

	virtual bool equals(const T *other) const
	{
		return m_id == other->m_id;
	}

	virtual void onAdd() {}
	virtual void onRemove() {}
	virtual void onIdle() {}

	inline int getId() const { return m_id; }

	inline void addRef()
	{
		TrophyLwMutex *mtx = m_pool->m_mutex;
		mtx->lock();
		++m_refCount;
		mtx->unlock();
	}

	inline void release()
	{
		TrophyLwMutex *mtx = m_pool->m_mutex;
		mtx->lock();
		int rc = --m_refCount;
		if (rc <= 0) {
			if (m_active && !m_forceDestroy) {
				if (!m_keepAlive) {
					if (!m_idleNotified)
						onIdle();
					m_idleNotified = true;
				}
			} else {
				--m_pool->m_count;
				onRemove();
				delete this;
			}
		}
		mtx->unlock();
	}

	inline void detach()
	{
		TrophyLwMutex *mtx = m_pool->m_mutex;
		mtx->lock();
		m_active = false;
		if (m_refCount <= 0) {
			--m_pool->m_count;
			onRemove();
			delete this;
		}
		mtx->unlock();
	}

	int m_id;			/* +0x04 */
	bool m_forceDestroy;		/* +0x08 */
	bool m_keepAlive;		/* +0x09 */
	bool m_idleNotified;		/* +0x0A */
	int m_reserved;			/* +0x0C */
	bool m_active;			/* +0x10 */
	int m_refCount;			/* +0x14 */
	ObjectPool<T, Capacity> *m_pool;/* +0x18 */
	T **m_slotPtr;			/* +0x1C */
};

/* Smart pointer to a PoolObjectBase<T, Capacity> */
template <typename T>
class RefPtr {
public:
	inline RefPtr() : m_ptr(NULL) {}
	inline ~RefPtr()
	{
		reset();
	}

	inline void assign(T *obj)
	{
		if (obj != NULL) {
			if (m_ptr != NULL)
				m_ptr->release();
			m_ptr = obj;
			obj->addRef();
		} else {
			if (m_ptr != NULL) {
				m_ptr->release();
				m_ptr = NULL;
			}
		}
	}

	inline void reset()
	{
		if (m_ptr != NULL) {
			m_ptr->release();
			m_ptr = NULL;
		}
	}

	inline T *get() const { return m_ptr; }
	inline T *operator->() const { return m_ptr; }

	T *m_ptr;
};

/* Fixed-size pool of PoolObjectBase<T, Capacity> objects */
template <typename T, int Capacity>
class ObjectPool {
public:
	TrophyLwMutex *m_mutex;		/* +0x00 */
	T *m_slots[Capacity];		/* +0x04 */
	int m_reserved;			/* +0x04 + 4*Capacity */
	int m_capacity;			/* +0x08 + 4*Capacity */
	int m_count;			/* +0x0C + 4*Capacity */
	SceUInt32 m_kindCounts[2];	/* +0x10 + 4*Capacity */
};

class NpTrophyContextPool;
class NpTrophyHandlePool;

/* Context entry (52 bytes) */
class NpTrophyContextObj : public PoolObjectBase<NpTrophyContextObj, 4> {
public:
	NpTrophyContextObj(int kind, const TrophyCommId &commId, NpTrophyContextPool *owner)
		: m_kind(kind), m_commId(commId), m_ownerPool(owner)
	{
	}
	virtual ~NpTrophyContextObj();
	virtual bool equals(const NpTrophyContextObj *other) const;
	virtual void onAdd();
	virtual void onRemove();

	bool isGameContext() const;
	bool isSystemContext() const;

	int m_kind;			/* +0x20: 0=game, 1=system */
	TrophyCommId m_commId;		/* +0x24 */
	NpTrophyContextPool *m_ownerPool;/* +0x30 */
};

/* Handle entry (48 bytes) */
class NpTrophyHandleObj : public PoolObjectBase<NpTrophyHandleObj, 16> {
public:
	NpTrophyHandleObj(int kind, NpTrophyHandlePool *owner)
		: m_kind(kind), m_abortError(0), m_progress(0), m_ownerPool(owner)
	{
	}
	virtual ~NpTrophyHandleObj();
	virtual void onAdd();
	virtual void onRemove();

	bool isGameHandle() const;
	bool isSystemHandle() const;

	int m_kind;			/* +0x20: 0=game, 1=system */
	int m_abortError;		/* +0x24 */
	int m_progress;			/* +0x28 */
	NpTrophyHandlePool *m_ownerPool;/* +0x2C */
};

class NpTrophyContextPool : public ObjectPool<NpTrophyContextObj, 4> {
public:
	NpTrophyContextPool();
	int add(int kind, int ctxId, const TrophyCommId *commId, RefPtr<NpTrophyContextObj> *out);
	int find(int ctxId, RefPtr<NpTrophyContextObj> *out);
};

class NpTrophyHandlePool : public ObjectPool<NpTrophyHandleObj, 16> {
public:
	NpTrophyHandlePool();
	int add(int kind, int handleId, RefPtr<NpTrophyHandleObj> *out);
	int find(int handleId, RefPtr<NpTrophyHandleObj> *out);
};

/* Client handle/context manager (168 bytes) */
class NpTrophyClientManager : public TrophyHeapObject {
public:
	NpTrophyClientManager();
	virtual ~NpTrophyClientManager();

	int init();
	int term();
	int addHandle(int kind, int handleId, RefPtr<NpTrophyHandleObj> *out);
	int findHandle(int handleId, RefPtr<NpTrophyHandleObj> *out);
	int addContext(int kind, int ctxId, const TrophyCommId *commId,
		       RefPtr<NpTrophyContextObj> *out);
	int findContext(int ctxId, RefPtr<NpTrophyContextObj> *out);

	int m_initialized;		/* +0x04 */
	TrophyLwMutex m_mutex;		/* +0x08 */
	NpTrophyHandlePool m_handlePool;/* +0x28 */
	NpTrophyContextPool m_contextPool;/* +0x80 */
};

/* BlockingIpc async call guard (12 bytes) */
struct AsyncOp {
	BlockingIpc::Client::Handle ipcHandle;	/* +0x00 */
	int requestId;				/* +0x08 */

	AsyncOp();
	~AsyncOp();
	int begin(int handleId);
	int wait(int handleId, int *progressOut);
	int end(int handleId, int *progressOut);
};

/* Global state */
extern SceUID g_trophyMemBlockId;
extern SceUInt32 g_trophyInitState;
extern NpTrophyClientManager *g_trophyManager;
extern BlockingIpc::Client *g_trophyIpcClient;

/* Runtime / heap helpers (np_trophy_runtime.cpp) */
int npTrophyRuntimeInit(void *base, SceSize size);
int npTrophyRuntimeTerm(void);
int npTrophyHeapInit(void *base, SceSize size);
int npTrophyHeapTerm(void);
void *npTrophyHeapAlloc(SceSize size);
void npTrophyHeapFree(void *ptr);
const TrophyAllocator *npTrophyGetAllocator(void);
int npTrophyCountBits(const void *flagBits);

/* Sync IPC helpers (np_trophy_runtime.cpp) */
int npTrophyIpcInit(void);
int npTrophyIpcTerm(void);
int npTrophyIpcCheckInit(void);
IPMI::Client *npTrophyIpcGetClient(void);
int npTrophyIpcCreateContext(int *outCtxId, int mode, const void *commId,
			     const void *commSign, SceUInt64 options);
int npTrophyIpcDestroyContext(int ctxId);
int npTrophyIpcRegisterContextData(const char *key, const void *buf, SceSize size);
int npTrophyIpcReadContextData(const char *key, void *outBuf, SceSize size);
int npTrophyIpcUpdateContextData(int ctxId, const void *buf, SceSize size);
int npTrophyIpcCreateHandle(int kind, int *outHandleId);
int npTrophyIpcDestroyHandle(int handleId);
int npTrophyIpcAbortHandle(int handleId);
int npTrophyIpcGetHandleProgress(int handleId, int *outProgress);

/* High-level async & session IPC wrappers (np_trophy_ipc.cpp) */
int npTrophyIpcCheckNetSync(int handleId, int titleSession, SceUInt64 options, int *outNeedSync);
int npTrophyIpcNetSyncTitles(int handleId, int titleSession, SceUInt64 options, int *progressOut);
int npTrophyIpcCheckRecovery(int handleId, int titleSession, int *outRequired);
int npTrophyIpcPerformRecovery(int handleId, int titleSession);
int npTrophyIpcGetTitleForRemoval(int handleId, int titleSession, void *outInfo,
				  void *outExtra, void *outDetails);
int npTrophyIpcRemoveTitle(int handleId, int titleSession, int ctxId);
int npTrophyIpcRemoveAllTitles(int handleId, int titleSession);
int npTrophyIpcCreateTitleSession(int handleId, int sessionFlags, int limit,
				  SceUInt64 options, int *outTitleSession);
int npTrophyIpcDestroyTitleSession(int titleSession);
int npTrophyIpcGetUserFileStatus(int handleId, int titleSession, void *outStatus);
int npTrophyIpcGetUserTitleInfo(int handleId, int titleSession, void *outInfo);
int npTrophyIpcReadStream(int handleId, int streamId, void *buf, SceSize bufSize,
			  SceSize *outReadSize);
int npTrophyIpcCloseStream(int streamId);
int npTrophyIpcGetTrophyTitleData(int handleId, int titleSession, int ctxId,
				  void *outInfo, void *outStats);
int npTrophyIpcGetTrophyGroupData(int handleId, int titleSession, int ctxId, int groupId,
				  void *outInfo, void *outStats);
int npTrophyIpcGetTrophyData(int handleId, int titleSession, int ctxId, int trophyId,
			     void *outInfo, void *outStats);
int npTrophyIpcGetNextTitleStatus(int handleId, int titleSession, int cursor,
				  int *outNextCursor, void *outEntry);
int npTrophyIpcOpenTitleIconStream(int handleId, int titleSession, int ctxId,
				   SceUInt64 options, int *outStreamId, SceUInt64 *outSize);
int npTrophyIpcOpenGroupIconStream(int handleId, int titleSession, int ctxId, int groupId,
				   SceUInt64 options, int *outStreamId, SceUInt64 *outSize);
int npTrophyIpcOpenTrophyIconStream(int handleId, int titleSession, int ctxId, int trophyId,
				    SceUInt64 options, int *outStreamId, SceUInt64 *outSize);
int npTrophyIpcGetGameInfo(int handleId, int titleSession, int ctxId, SceUInt64 options,
			   void *outDetails, void *outData);
int npTrophyIpcGetGroupInfo(int handleId, int titleSession, int ctxId, int groupId,
			    SceUInt64 options, void *outDetails, void *outData);
int npTrophyIpcGetTrophyInfo(int handleId, int titleSession, int ctxId, int trophyId,
			     SceUInt64 options, void *outDetails, void *outData);
int npTrophyIpcGetTitleStatusForGame(int handleId, int titleSession, int ctxId, int *outStatus);
int npTrophyIpcInstallTitle(int handleId, int titleSession, int ctxId, int *outResult);
int npTrophyIpcUpdateTitle(int handleId, int titleSession, int ctxId, int *outResult);
int npTrophyIpcSetupTitle(int handleId, int titleSession, int ctxId, int *outResult);
int npTrophyIpcGetTitleFileStatus(int handleId, int titleSession, int ctxId, void *outStatus);
int npTrophyIpcGetTitleSyncStatus(int handleId, int titleSession, int ctxId, void *outStatus);
int npTrophyIpcDebugUnlockTrophy(int handleId, int titleSession, int ctxId,
				 const void *target, int *outPlatinumId);
int npTrophyIpcDebugLockTrophy(int handleId, int titleSession, int ctxId,
			       const void *target, int *outPlatinumId);
int npTrophyIpcUnlockTrophy(int handleId, int titleSession, int ctxId, int trophyId,
			    int *ioPlatinumId, int *ioFlag);
int npTrophyIpcGetUnlockedFlagArray(int handleId, int titleSession, int ctxId,
				    void *outFlags, SceUInt32 *outCount);

/* Low-level IPMI RPC stubs (np_trophy_rpc.cpp) */
int npTrophyRpcCreateContext(IPMI::Client *client, int *outCtxId, int mode,
			     const void *commId, SceSize signSize, const void *commSign,
			     SceUInt64 options);
int npTrophyRpcDestroyContext(IPMI::Client *client, int ctxId);
int npTrophyRpcCreateTitleSession(IPMI::Client *client, int handleId, int sessionFlags,
				  int limit, SceUInt64 options, int *outTitleSession);
int npTrophyRpcDestroyTitleSession(IPMI::Client *client, int titleSession);
int npTrophyRpcGetHandleProgress(IPMI::Client *client, int handleId, int *outProgress);
int npTrophyRpcRegisterContextData(IPMI::Client *client, const char *key,
				   const void *buf, SceSize size);
int npTrophyRpcReadContextData(IPMI::Client *client, const char *key,
			       void *outBuf, SceSize size);
int npTrophyRpcUpdateContextData(IPMI::Client *client, int ctxId,
				 const void *buf, SceSize size);
int npTrophyRpcRemoveAllTitlesReq(IPMI::Client *client, int *reqId,
				  const BlockingIpc::Client::Handle *ev,
				  int handleId, int titleSession);
int npTrophyRpcRemoveAllTitlesRes(IPMI::Client *client, int reqId);
int npTrophyRpcCheckRecoveryReq(IPMI::Client *client, int *reqId,
				const BlockingIpc::Client::Handle *ev,
				int handleId, int titleSession);
int npTrophyRpcCheckRecoveryRes(IPMI::Client *client, int reqId, int *outRequired);
int npTrophyRpcPerformRecoveryReq(IPMI::Client *client, int *reqId,
				  const BlockingIpc::Client::Handle *ev,
				  int handleId, int titleSession);
int npTrophyRpcPerformRecoveryRes(IPMI::Client *client, int reqId);
int npTrophyRpcGetUserFileStatusReq(IPMI::Client *client, int *reqId,
				    const BlockingIpc::Client::Handle *ev,
				    int handleId, int titleSession);
int npTrophyRpcGetUserFileStatusRes(IPMI::Client *client, int reqId, void *outStatus);
int npTrophyRpcGetUserTitleInfoReq(IPMI::Client *client, int *reqId,
				   const BlockingIpc::Client::Handle *ev,
				   int handleId, int titleSession);
int npTrophyRpcGetUserTitleInfoRes(IPMI::Client *client, int reqId, void *outInfo);
int npTrophyRpcGetNextTitleStatusReq(IPMI::Client *client, int *reqId,
				     const BlockingIpc::Client::Handle *ev,
				     int handleId, int titleSession, int cursor);
int npTrophyRpcGetNextTitleStatusRes(IPMI::Client *client, int reqId,
				     int *outNextCursor, void *outEntry);
int npTrophyRpcGetTitleForRemovalReq(IPMI::Client *client, int *reqId,
				     const BlockingIpc::Client::Handle *ev,
				     int handleId, int titleSession);
int npTrophyRpcGetTitleForRemovalRes(IPMI::Client *client, int reqId,
				     void *outInfo, void *outExtra, void *outDetails);
int npTrophyRpcCheckNetSyncReq(IPMI::Client *client, int *reqId,
			       const BlockingIpc::Client::Handle *ev,
			       int handleId, int titleSession, SceUInt64 options);
int npTrophyRpcCheckNetSyncRes(IPMI::Client *client, int reqId, int *outNeedSync);
int npTrophyRpcNetSyncTitlesReq(IPMI::Client *client, int *reqId,
				const BlockingIpc::Client::Handle *ev,
				int handleId, int titleSession, SceUInt64 options);
int npTrophyRpcNetSyncTitlesRes(IPMI::Client *client, int reqId);
int npTrophyRpcGetTitleStatusForGameReq(IPMI::Client *client, int *reqId,
					const BlockingIpc::Client::Handle *ev,
					int handleId, int titleSession, int ctxId);
int npTrophyRpcGetTitleStatusForGameRes(IPMI::Client *client, int reqId, int *outStatus);
int npTrophyRpcInstallTitleReq(IPMI::Client *client, int *reqId,
			       const BlockingIpc::Client::Handle *ev,
			       int handleId, int titleSession, int ctxId);
int npTrophyRpcInstallTitleRes(IPMI::Client *client, int reqId, int *outResult);
int npTrophyRpcUpdateTitleReq(IPMI::Client *client, int *reqId,
			      const BlockingIpc::Client::Handle *ev,
			      int handleId, int titleSession, int ctxId);
int npTrophyRpcUpdateTitleRes(IPMI::Client *client, int reqId, int *outResult);
int npTrophyRpcSetupTitleReq(IPMI::Client *client, int *reqId,
			     const BlockingIpc::Client::Handle *ev,
			     int handleId, int titleSession, int ctxId);
int npTrophyRpcSetupTitleRes(IPMI::Client *client, int reqId, int *outResult);
int npTrophyRpcRemoveTitleReq(IPMI::Client *client, int *reqId,
			      const BlockingIpc::Client::Handle *ev,
			      int handleId, int titleSession, int ctxId);
int npTrophyRpcRemoveTitleRes(IPMI::Client *client, int reqId);
int npTrophyRpcGetTitleFileStatusReq(IPMI::Client *client, int *reqId,
				     const BlockingIpc::Client::Handle *ev,
				     int handleId, int titleSession, int ctxId);
int npTrophyRpcGetTitleFileStatusRes(IPMI::Client *client, int reqId, void *outStatus);
int npTrophyRpcGetTitleSyncStatusReq(IPMI::Client *client, int *reqId,
				     const BlockingIpc::Client::Handle *ev,
				     int handleId, int titleSession, int ctxId);
int npTrophyRpcGetTitleSyncStatusRes(IPMI::Client *client, int reqId, void *outStatus);
int npTrophyRpcGetUnlockedFlagArrayReq(IPMI::Client *client, int *reqId,
				       const BlockingIpc::Client::Handle *ev,
				       int handleId, int titleSession, int ctxId);
int npTrophyRpcGetUnlockedFlagArrayRes(IPMI::Client *client, int reqId,
				       void *outFlags, SceUInt32 *outCount);
int npTrophyRpcGetTrophyTitleDataReq(IPMI::Client *client, int *reqId,
				     const BlockingIpc::Client::Handle *ev,
				     int handleId, int titleSession, int ctxId);
int npTrophyRpcGetTrophyTitleDataRes(IPMI::Client *client, int reqId,
				     void *outInfo, void *outStats);
int npTrophyRpcGetTrophyGroupDataReq(IPMI::Client *client, int *reqId,
				     const BlockingIpc::Client::Handle *ev,
				     int handleId, int titleSession, int ctxId, int groupId);
int npTrophyRpcGetTrophyGroupDataRes(IPMI::Client *client, int reqId,
				     void *outInfo, void *outStats);
int npTrophyRpcGetTrophyDataReq(IPMI::Client *client, int *reqId,
				const BlockingIpc::Client::Handle *ev,
				int handleId, int titleSession, int ctxId, int trophyId);
int npTrophyRpcGetTrophyDataRes(IPMI::Client *client, int reqId,
				void *outInfo, void *outStats);
int npTrophyRpcGetGameInfoReq(IPMI::Client *client, int *reqId,
			      const BlockingIpc::Client::Handle *ev,
			      int handleId, int titleSession, int ctxId, SceUInt64 options);
int npTrophyRpcGetGameInfoRes(IPMI::Client *client, int reqId,
			      void *outDetails, void *outData);
int npTrophyRpcGetGroupInfoReq(IPMI::Client *client, int *reqId,
			       const BlockingIpc::Client::Handle *ev,
			       int handleId, int titleSession, int ctxId, int groupId,
			       SceUInt64 options);
int npTrophyRpcGetGroupInfoRes(IPMI::Client *client, int reqId,
			       void *outDetails, void *outData);
int npTrophyRpcGetTrophyInfoReq(IPMI::Client *client, int *reqId,
				const BlockingIpc::Client::Handle *ev,
				int handleId, int titleSession, int ctxId, int trophyId,
				SceUInt64 options);
int npTrophyRpcGetTrophyInfoRes(IPMI::Client *client, int reqId,
				void *outDetails, void *outData);
int npTrophyRpcDebugUnlockTrophyReq(IPMI::Client *client, int *reqId,
				    const BlockingIpc::Client::Handle *ev,
				    int handleId, int titleSession, int ctxId,
				    const void *target);
int npTrophyRpcDebugUnlockTrophyRes(IPMI::Client *client, int reqId, int *outPlatinumId);
int npTrophyRpcDebugLockTrophyReq(IPMI::Client *client, int *reqId,
				  const BlockingIpc::Client::Handle *ev,
				  int handleId, int titleSession, int ctxId,
				  const void *target);
int npTrophyRpcDebugLockTrophyRes(IPMI::Client *client, int reqId, int *outPlatinumId);
int npTrophyRpcUnlockTrophyReq(IPMI::Client *client, int *reqId,
			       const BlockingIpc::Client::Handle *ev,
			       int handleId, int titleSession, int ctxId, int trophyId,
			       int platinumId, const int *inFlag);
int npTrophyRpcUnlockTrophyRes(IPMI::Client *client, int reqId,
			       int *outPlatinumId, int *outFlag);
int npTrophyRpcOpenTitleIconStreamReq(IPMI::Client *client, int *reqId,
				      const BlockingIpc::Client::Handle *ev,
				      int handleId, int titleSession, int ctxId,
				      SceUInt64 options, int wantSize);
int npTrophyRpcOpenTitleIconStreamRes(IPMI::Client *client, int reqId,
				      int *outStreamId, SceUInt64 *outSize);
int npTrophyRpcOpenGroupIconStreamReq(IPMI::Client *client, int *reqId,
				      const BlockingIpc::Client::Handle *ev,
				      int handleId, int titleSession, int ctxId, int groupId,
				      SceUInt64 options, int wantSize);
int npTrophyRpcOpenGroupIconStreamRes(IPMI::Client *client, int reqId,
				      int *outStreamId, SceUInt64 *outSize);
int npTrophyRpcOpenTrophyIconStreamReq(IPMI::Client *client, int *reqId,
				       const BlockingIpc::Client::Handle *ev,
				       int handleId, int titleSession, int ctxId, int trophyId,
				       SceUInt64 options, int wantSize);
int npTrophyRpcOpenTrophyIconStreamRes(IPMI::Client *client, int reqId,
				       int *outStreamId, SceUInt64 *outSize);
int npTrophyRpcReadStreamReq(IPMI::Client *client, int *reqId,
			     const BlockingIpc::Client::Handle *ev,
			     int handleId, int streamId, SceSize readSize);
int npTrophyRpcReadStreamRes(IPMI::Client *client, int reqId,
			     SceSize readSize, SceSize *outReadSize, void *outBuf);
int npTrophyRpcCloseStream(IPMI::Client *client, int streamId);

#endif /* NP_TROPHY_INTERNAL_H */
