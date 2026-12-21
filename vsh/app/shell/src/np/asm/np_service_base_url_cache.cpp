/*
 * np_service_base_url_cache.cpp: LRU cache of ASM service base URLs
 * (sce::np::NpServiceBaseUrlCache, 64 entries, 12-hour TTL).
 * Sony path: vsh/app/common/src/np/np_common_ps4_vsh/npext_vsh/np_service_base_url/np_service_base_url_cache.cpp
 * 3.650.011-CEX: 0x813B976C..0x813B9D03
 */
#include <stddef.h>
#include <std/new>
#include <fw.h>
#include <scetypes.h>
#include <libkernel/libkernel.h>

#define NP_BASE_URL_CACHE_CAPACITY	64U
#define NP_BASE_URL_CACHE_TTL_USEC	43200000000ULL	/* 12 hours in microseconds */

#if defined(FW_TYPE_CEX)
#define NP_ASM_CACHE_BUILD_ID "J01509657"
#else
#define NP_ASM_CACHE_BUILD_ID "J01509658"
#endif

#define NP_ASM_CACHE_SOURCE_PATH \
	"W:\\Build\\" NP_ASM_CACHE_BUILD_ID \
	"\\vsh\\app\\common\\src\\np\\np_common_ps4_vsh\\npext_vsh\\np_service_base_url\\np_service_base_url_cache.cpp"

#define NP_ASM_CACHE_ASSERT(cond, func, line, expr) \
	do { \
		if (!(cond)) { \
			SceNpCommonPs4_F50BD96A(sceClibPrintf( \
				"Assertion in %s(%s:%d): %s(%s)\n", \
				func, NP_ASM_CACHE_SOURCE_PATH, line, "ASSERT", expr)); \
		} \
	} while (0)

struct NpPushAllocator;
struct NpPushAllocatorWithError;
struct NpPushHandle;
struct NpPushHttpContext;
struct NpPushStringHolder;

struct NpBaseUrlCacheAllocator {
	void *(*allocate)(SceSize size, void *context);
	void *(*reallocate)(void *pointer, SceSize size, void *context);
	void (*deallocate)(void *pointer, void *context);
	void *context;
	int errorCode;
};

struct NpBaseUrlCacheMutex {
	const void *const *vtable;
	SceUID mutexId;
	SceUInt8 initialized;
};

struct NpBaseUrlTitleIdObj {
	const void *const *vtable;
	char titleId[13];
	char padding[3];
};

extern "C" {
extern void *SceNpCommonPs4_D154D84F(SceSize size, NpBaseUrlCacheAllocator *allocator);
extern NpBaseUrlCacheAllocator *SceNpCommonPs4_31DB2D97(NpBaseUrlCacheAllocator *allocator);
extern void *SceNpCommonPs4_AA980113(NpBaseUrlCacheAllocator *allocator, SceSize size);
extern int SceNpCommonPs4_6B428829(NpBaseUrlCacheAllocator *allocator, void *pointer);
extern int SceNpCommonPs4_7B512A98(void *refCount);
extern int SceNpCommonPs4_741F88FE(void *refCount);
extern int SceNpCommonPs4_BB5282C8(void *object);
extern int SceNpCommonPs4_F50BD96A(int printed);
extern NpBaseUrlCacheMutex *SceNpCommonPs4_4266D870(NpBaseUrlCacheMutex *mutex);
extern NpBaseUrlCacheMutex *SceNpCommonPs4_294F0B1A(NpBaseUrlCacheMutex *mutex);
extern int SceNpCommonPs4_8AA7E995(NpBaseUrlCacheMutex *mutex, const char *name, char recursive);
extern int SceNpCommonPs4_63EED478(NpBaseUrlCacheMutex *mutex);
extern int SceNpCommonPs4_A2A8493B(NpBaseUrlCacheMutex *mutex);
extern int SceNpCommonPs4_6BA5A164(NpBaseUrlCacheMutex *mutex);
extern int SceNpCommonPs4_F56B0EAB(SceInt64 *outTick);
extern int SceNpCommonPs4_17EB36C2(void *outTitleId, void *outTitleSecret);
extern NpBaseUrlTitleIdObj *SceNpCommonPs4_DAA742B0(NpBaseUrlTitleIdObj *titleObj,
						    const void *rawTitleId);
extern NpBaseUrlTitleIdObj *SceNpCommonPs4_57005284(NpBaseUrlTitleIdObj *titleObj);
extern int SceNpCommonPs4_0B2A3748(NpPushStringHolder *outUrl, NpPushHandle *handle,
				   NpPushHttpContext *httpContext, const char *onlineId,
				   const char *titleId, const char *serviceName);
extern int SceNpCommonPs4_B0F7DE6E(NpPushStringHolder *holder, const char *url);
extern const char *SceNpCommonPs4_2CE76BE5(const NpPushStringHolder *holder);
}

namespace sce {
namespace Np {
namespace Push {
class CalloutHandlerBase {
public:
	__attribute__((noinline)) CalloutHandlerBase() {}
	virtual ~CalloutHandlerBase() {}
	static void operator delete(void *ptr)
	{
		if (ptr != NULL)
			SceNpCommonPs4_BB5282C8(ptr);
	}
};
}
}
}

namespace sce {
namespace np {

struct BaseUrlCacheRecord {
	SceUInt64 timestampUsec;
	char titleId[13];
	char serviceName[33];
	char url[129];
};

static __attribute__((noinline)) void DeallocateCacheRecord(BaseUrlCacheRecord *record,
							    NpBaseUrlCacheAllocator *allocator)
{
	SceNpCommonPs4_6B428829(allocator, record);
}

struct BaseUrlCacheRefCtrl {
	void *vptr;
	void (*destroyObj)(void *obj, void *ctx);
	void *destroyCtx;
	int strongCount;
	int weakCount;
	void (*destroyCtrl)(void *ctrl, void *ctx);
	void *ctrlCtx;
};

struct BaseUrlCacheRecordRef {
	BaseUrlCacheRecord *ptr;
	BaseUrlCacheRefCtrl *ctrl;

	BaseUrlCacheRecordRef() : ptr(NULL), ctrl(NULL) {}
	explicit BaseUrlCacheRecordRef(BaseUrlCacheRecord *p, BaseUrlCacheRefCtrl *c)
		: ptr(p), ctrl(c)
	{
		if (ptr != NULL && ctrl != NULL)
			SceNpCommonPs4_741F88FE(&ctrl->strongCount);
	}
	BaseUrlCacheRecordRef(const BaseUrlCacheRecordRef &other)
		: ptr(other.ptr), ctrl(other.ctrl)
	{
		if (ptr != NULL && ctrl != NULL)
			SceNpCommonPs4_741F88FE(&ctrl->strongCount);
	}
	~BaseUrlCacheRecordRef()
	{
		if (ptr != NULL && ctrl != NULL) {
			if (SceNpCommonPs4_7B512A98(&ctrl->strongCount) == 1) {
				ctrl->destroyObj(ptr, ctrl->destroyCtx);
				if (SceNpCommonPs4_7B512A98(&ctrl->weakCount) == 1)
					ctrl->destroyCtrl(ctrl, ctrl->ctrlCtx);
			}
		}
	}
};

struct BaseUrlCacheNode {
	BaseUrlCacheNode *prev;
	BaseUrlCacheNode *next;
	BaseUrlCacheRecord *value;
	BaseUrlCacheRefCtrl *ctrl;
};

class BaseUrlCacheList {
public:
	BaseUrlCacheList() : m_sentinel(NULL), m_count(0), m_allocator(NULL)
	{
	}

	__attribute__((noinline)) ~BaseUrlCacheList()
	{
		if (m_sentinel == NULL)
			return;
		BaseUrlCacheNode *cur = m_sentinel->next;
		while (cur != m_sentinel) {
			BaseUrlCacheNode *nextNode = cur->next;
			if (m_allocator != NULL) {
				ReleaseNodeValue(cur);
				SceNpCommonPs4_6B428829(m_allocator, cur);
			}
			cur = nextNode;
		}
		if (m_allocator != NULL) {
			ReleaseNodeValue(m_sentinel);
			SceNpCommonPs4_6B428829(m_allocator, m_sentinel);
		}
	}

	void SetAllocator(NpBaseUrlCacheAllocator *allocator)
	{
		m_allocator = allocator;
	}

	BaseUrlCacheNode *Begin(void) const
	{
		return (m_sentinel != NULL) ? m_sentinel->next : NULL;
	}
	BaseUrlCacheNode *End(void) { return m_sentinel; }
	SceUInt32 Size(void) const { return m_count; }

	__attribute__((noinline)) void Clear(void)
	{
		if (m_sentinel == NULL)
			return;
		BaseUrlCacheNode *cur = m_sentinel->next;
		while (cur != m_sentinel) {
			BaseUrlCacheNode *nextNode = cur->next;
			if (m_allocator != NULL) {
				ReleaseNodeValue(cur);
				SceNpCommonPs4_6B428829(m_allocator, cur);
			}
			cur = nextNode;
		}
		if (m_allocator != NULL) {
			ReleaseNodeValue(m_sentinel);
			SceNpCommonPs4_6B428829(m_allocator, m_sentinel);
		}
		m_sentinel = NULL;
		m_count = 0;
	}

	__attribute__((noinline)) BaseUrlCacheNode *CreateNode(BaseUrlCacheRecordRef ref)
	{
		if (m_sentinel == NULL) {
			BaseUrlCacheNode *head = AllocateNode(NULL, NULL);
			m_sentinel = head;
			if (head == NULL)
				return NULL;
			head->prev = head;
			head->next = head;
		}
		return AllocateNode(ref.ptr, ref.ctrl);
	}

	inline __attribute__((always_inline)) int PushFront(BaseUrlCacheRecord *record)
	{
		BaseUrlCacheRecordRef ref(record, NULL);
		BaseUrlCacheNode *node = CreateNode(ref);
		if (node == NULL)
			return -1;
		node->prev = m_sentinel;
		node->next = m_sentinel->next;
		m_sentinel->next->prev = node;
		m_sentinel->next = node;
		m_count++;
		return 0;
	}

	__attribute__((noinline)) void PopBack(void)
	{
		if (m_count == 0 || m_sentinel == NULL)
			return;
		BaseUrlCacheNode *oldest = m_sentinel->prev;
		oldest->prev->next = m_sentinel;
		m_sentinel->prev = oldest->prev;
		if (m_allocator != NULL) {
			ReleaseNodeValue(oldest);
			SceNpCommonPs4_6B428829(m_allocator, oldest);
		}
		m_count--;
	}

	__attribute__((noinline)) BaseUrlCacheNode *Erase(BaseUrlCacheNode *at)
	{
		if (at == m_sentinel) {
			SceNpCommonPs4_F50BD96A(sceClibPrintf(
				"Assertion in %s(%s:%d): %s(%s)\n",
				"erase",
				"../../../../../app/common/src/np/include/np_common_ps4/npext/list.h",
				364, "HALT_ASSERT", "at != end()"));
		}
		BaseUrlCacheNode *nextNode = at->next;
		at->prev->next = nextNode;
		nextNode->prev = at->prev;
		if (m_allocator != NULL) {
			ReleaseNodeValue(at);
			SceNpCommonPs4_6B428829(m_allocator, at);
		}
		m_count--;
		return nextNode;
	}

private:
	BaseUrlCacheNode *AllocateNode(BaseUrlCacheRecord *value, BaseUrlCacheRefCtrl *ctrl)
	{
		if (m_allocator == NULL)
			return NULL;
		void *mem = SceNpCommonPs4_AA980113(m_allocator, sizeof(BaseUrlCacheNode));
		if (mem == NULL)
			return NULL;
		BaseUrlCacheNode *node = static_cast<BaseUrlCacheNode *>(new (mem) BaseUrlCacheNode);
		node->value = value;
		node->ctrl = ctrl;
		if (value != NULL && ctrl != NULL)
			SceNpCommonPs4_741F88FE(&ctrl->strongCount);
		return node;
	}

	void ReleaseNodeValue(BaseUrlCacheNode *node)
	{
		if (node->value != NULL && node->ctrl != NULL) {
			if (SceNpCommonPs4_7B512A98(&node->ctrl->strongCount) == 1) {
				node->ctrl->destroyObj(node->value, node->ctrl->destroyCtx);
				if (SceNpCommonPs4_7B512A98(&node->ctrl->weakCount) == 1) {
					node->ctrl->destroyCtrl(node->ctrl, node->ctrl->ctrlCtx);
					node->ctrl = NULL;
				}
			}
		} else if (node->value != NULL) {
			DeallocateCacheRecord(node->value, m_allocator);
		}
	}

	BaseUrlCacheNode *m_sentinel;
	SceUInt32 m_count;
	NpBaseUrlCacheAllocator *m_allocator;
};

class NpServiceBaseUrlCache : public sce::Np::Push::CalloutHandlerBase {
public:
	static int Initialize(NpBaseUrlCacheAllocator *allocator);
	static void Terminate(void);
	static NpServiceBaseUrlCache *GetInstance(void);

	inline __attribute__((always_inline)) explicit NpServiceBaseUrlCache(
		NpBaseUrlCacheAllocator *allocator)
		: m_allocator(allocator),
		  m_capacity(NP_BASE_URL_CACHE_CAPACITY),
		  m_ttlUsec(NP_BASE_URL_CACHE_TTL_USEC)
	{
		m_list.SetAllocator(SceNpCommonPs4_31DB2D97(allocator));
		SceNpCommonPs4_4266D870(&m_mutex);
		SceNpCommonPs4_8AA7E995(&m_mutex, "sce::np::NpServiceBaseUrlCache", 0);
	}
	virtual ~NpServiceBaseUrlCache();

	int Lookup(const char *titleId, const char *serviceName, NpPushStringHolder *outUrl);
	int Store(const char *titleId, const char *serviceName, const char *url);

private:
	NpBaseUrlCacheMutex m_mutex;
	NpBaseUrlCacheAllocator *m_allocator;
	SceUInt32 m_capacity;
	SceUInt64 m_ttlUsec;
	BaseUrlCacheList m_list;
};

static NpServiceBaseUrlCache *s_cacheInstance = NULL;

/* 0x813B9858 */
int NpServiceBaseUrlCache::Initialize(NpBaseUrlCacheAllocator *allocator)
{
	NP_ASM_CACHE_ASSERT(s_cacheInstance == NULL, "Initialize", 48, "s_instance == 0");

	void *rawMem = SceNpCommonPs4_D154D84F(sizeof(NpServiceBaseUrlCache), allocator);
	if (rawMem == NULL)
		return allocator->errorCode;

	NpServiceBaseUrlCache *instance = new (rawMem) NpServiceBaseUrlCache(allocator);
	s_cacheInstance = instance;
	return 0;
}

/* 0x813B9912 */
void NpServiceBaseUrlCache::Terminate(void)
{
	if (s_cacheInstance == NULL)
		return;

	delete s_cacheInstance;
	s_cacheInstance = NULL;
}

/* 0x813B9938 */
NpServiceBaseUrlCache *NpServiceBaseUrlCache::GetInstance(void)
{
	NP_ASM_CACHE_ASSERT(s_cacheInstance != NULL, "GetInstance", 78, "s_instance");
	return s_cacheInstance;
}

NpServiceBaseUrlCache::~NpServiceBaseUrlCache()
{
	m_list.Clear();
	SceNpCommonPs4_63EED478(&m_mutex);
	SceNpCommonPs4_294F0B1A(&m_mutex);
}

/* 0x813B998C */
int NpServiceBaseUrlCache::Lookup(const char *titleId, const char *serviceName,
				  NpPushStringHolder *outUrl)
{
	SceNpCommonPs4_A2A8493B(&m_mutex);
	SceInt64 nowSigned = 0;
	if (SceNpCommonPs4_F56B0EAB(&nowSigned) < 0) {
		SceNpCommonPs4_6BA5A164(&m_mutex);
		return 0;
	}
	SceUInt64 nowUsec = static_cast<SceUInt64>(nowSigned);

	for (BaseUrlCacheNode *cur = m_list.Begin(); cur != m_list.End(); cur = cur->next) {
		BaseUrlCacheRecord *rec = cur->value;
		if (sceClibStrncmp(rec->titleId, titleId, sizeof(rec->titleId)) == 0 &&
		    sceClibStrncmp(rec->serviceName, serviceName, sizeof(rec->serviceName)) == 0) {
			if (rec->timestampUsec <= nowUsec &&
			    (nowUsec - rec->timestampUsec) <= m_ttlUsec) {
				SceNpCommonPs4_B0F7DE6E(outUrl, rec->url);
				NpBaseUrlCacheAllocator *pool = SceNpCommonPs4_31DB2D97(m_allocator);
				BaseUrlCacheRecord *copyRec = static_cast<BaseUrlCacheRecord *>(
					SceNpCommonPs4_AA980113(pool, sizeof(BaseUrlCacheRecord)));
				if (copyRec != NULL) {
					sceClibMemcpy_safe(copyRec, rec, sizeof(*copyRec));
					m_list.PushFront(copyRec);
					m_list.Erase(cur);
				}
				SceNpCommonPs4_6BA5A164(&m_mutex);
				return 1;
			}
			m_list.Erase(cur);
			break;
		}
	}

	SceNpCommonPs4_6BA5A164(&m_mutex);
	return 0;
}

/* 0x813B9AB4 */
int NpServiceBaseUrlCache::Store(const char *titleId, const char *serviceName, const char *url)
{
	SceNpCommonPs4_A2A8493B(&m_mutex);
	if (sceClibStrnlen(titleId, (SceSize)-1) > 12U ||
	    sceClibStrnlen(serviceName, (SceSize)-1) > 32U ||
	    sceClibStrnlen(url, (SceSize)-1) > 128U) {
		SceNpCommonPs4_6BA5A164(&m_mutex);
		return 0;
	}

	if (m_list.Size() >= m_capacity)
		m_list.PopBack();

	SceInt64 nowSigned = 0;
	int ret = SceNpCommonPs4_F56B0EAB(&nowSigned);
	if (ret < 0) {
		SceNpCommonPs4_6BA5A164(&m_mutex);
		return ret;
	}

	NpBaseUrlCacheAllocator *pool = SceNpCommonPs4_31DB2D97(m_allocator);
	BaseUrlCacheRecord *record = static_cast<BaseUrlCacheRecord *>(
		SceNpCommonPs4_AA980113(pool, sizeof(BaseUrlCacheRecord)));
	if (record == NULL) {
		SceNpCommonPs4_6BA5A164(&m_mutex);
		return m_allocator->errorCode;
	}

	sceClibMemset(record, 0, sizeof(*record));
	record->timestampUsec = static_cast<SceUInt64>(nowSigned);
	sceClibStrncpy(record->titleId, titleId, sizeof(record->titleId));
	sceClibStrncpy(record->serviceName, serviceName, sizeof(record->serviceName));
	sceClibStrncpy(record->url, url, sizeof(record->url));

	if (m_list.PushFront(record) < 0) {
		DeallocateCacheRecord(record, pool);
		SceNpCommonPs4_6BA5A164(&m_mutex);
		return m_allocator->errorCode;
	}

	SceNpCommonPs4_6BA5A164(&m_mutex);
	return 0;
}

} /* namespace np */
} /* namespace sce */

/* 0x813B976C */
int npAsmServiceCacheInit(NpBaseUrlCacheAllocator *allocator)
{
	return sce::np::NpServiceBaseUrlCache::Initialize(allocator);
}

/* 0x813B9774 */
void npAsmServiceCacheTerm(void)
{
	sce::np::NpServiceBaseUrlCache::Terminate();
}

/* 0x813B977E: Lookup or fetch & cache ASM service base URL */
int npAsmGetServiceBaseUrl(NpPushHandle *handle, NpPushHttpContext *httpContext,
			   const char *onlineId, const char *serviceName,
			   NpPushStringHolder *outUrl)
{
	unsigned char titleIdRaw[16];
	unsigned char titleSecretBuf[128];
	int ret = SceNpCommonPs4_17EB36C2(titleIdRaw, titleSecretBuf);
	if (ret < 0)
		return ret;

	NpBaseUrlTitleIdObj titleObj;
	SceNpCommonPs4_DAA742B0(&titleObj, titleIdRaw);

	sce::np::NpServiceBaseUrlCache *cache = sce::np::NpServiceBaseUrlCache::GetInstance();
	if (cache->Lookup(titleObj.titleId, serviceName, outUrl) == 0) {
		ret = SceNpCommonPs4_0B2A3748(outUrl, handle, httpContext, onlineId,
					      titleObj.titleId, serviceName);
		if (ret >= 0) {
			const char *fetchedUrl = SceNpCommonPs4_2CE76BE5(outUrl);
			cache->Store(titleObj.titleId, serviceName, fetchedUrl);
			ret = 0;
		}
	} else {
		ret = 0;
	}

	SceNpCommonPs4_57005284(&titleObj);
	return (ret >= 0) ? 0 : ret;
}

/* 0x813B9826: Called by np_asm_client_vsh.cpp */
int npAsmServiceCacheGet(const char *titleId, const char *serviceName,
			 NpPushStringHolder *outUrl)
{
	sce::np::NpServiceBaseUrlCache *cache = sce::np::NpServiceBaseUrlCache::GetInstance();
	return cache->Lookup(titleId, serviceName, outUrl);
}

/* 0x813B983E: Called by np_asm_client_vsh.cpp */
int npAsmServiceCachePut(const char *titleId, const char *serviceName, const char *url)
{
	sce::np::NpServiceBaseUrlCache *cache = sce::np::NpServiceBaseUrlCache::GetInstance();
	return cache->Store(titleId, serviceName, url);
}
