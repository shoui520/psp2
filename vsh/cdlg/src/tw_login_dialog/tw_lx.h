/*
 * SceTwLoginDialogPlugin / SceTwitterDialogPlugin: shared Lx utility types (heap, strings,
 * buffers, URL/Base64 codecs, variant, tree node, registry, RTC time, abort watcher).
 */
#ifndef TW_LX_H
#define TW_LX_H

#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <plugin.h>
#include <memory/heap_allocator.h>
#include <common/state_check.h>
#include <job/job.h>
#include <thread/thread.h>
#include <std/string.h>
#include <std/string>
#include <std/list>
#include <std/map>
#include <std/vector>

/* Lx error codes (0xA000xxxx) */
#define LX_ERROR_HTTP_STATUS		((SceInt32)0xA0000301)
#define LX_ERROR_HTTP_NO_MEM		((SceInt32)0xA0000302)
#define LX_ERROR_OAUTH_NO_TOKEN		((SceInt32)0xA0000304)
#define LX_ERROR_OAUTH_UNAUTHORIZED	((SceInt32)0xA0000305)
#define LX_ERROR_NET_401		((SceInt32)0xA0000401)
#define LX_ERROR_NET_405		((SceInt32)0xA0000405)
#define LX_ERROR_HTTP_NO_MEM_POOL	((SceInt32)0xA0000801)
#define LX_ERROR_HTTP_ABORTED		((SceInt32)0xA0000804)
#define LX_ERROR_HTTP_NO_TEMPLATE	((SceInt32)0xA0000805)
#define LX_ERROR_HTTP_NO_POOL		((SceInt32)0xA0000806)

/* Global Lx heap allocator (set to paf::GetGlobalHeapAllocator()) */
extern paf::memory::HeapAllocator *g_lxHeap;

paf::memory::HeapAllocator *LxGetHeapAllocator();
void LxInitHeapAllocator();
void LxTermHeapAllocator();

inline void *LxMalloc(SceSize size)
{
	return (g_lxHeap != NULL) ? g_lxHeap->sce_paf_malloc(size) : NULL;
}

inline void *LxRealloc(void *ptr, SceSize size)
{
	return (g_lxHeap != NULL) ? g_lxHeap->sce_paf_realloc(ptr, size) : NULL;
}

inline void LxFree(void *ptr)
{
	if (g_lxHeap != NULL && ptr != NULL)
		g_lxHeap->sce_paf_free(ptr);
}

/* Ref-counted base with atomic Cortex-A9 ldrex/strex increment/decrement */
class LxRefCounted {
public:
	LxRefCounted() : m_refCount(0) {}
	virtual ~LxRefCounted() {}

	void AddRef()
	{
		unsigned int val;

		__builtin_dmb();
		do {
			val = __builtin_ldrex(&m_refCount);
		} while (__builtin_strex(val + 1, &m_refCount) != 0);
		__builtin_dmb();
	}

	void Release()
	{
		unsigned int val;

		__builtin_dmb();
		do {
			val = __builtin_ldrex(&m_refCount);
		} while (__builtin_strex(val - 1, &m_refCount) != 0);
		__builtin_dmb();
		if (val == 1)
			delete this;
	}

	volatile unsigned int m_refCount;
};

template <typename T>
class LxRefPtr {
public:
	LxRefPtr() : m_ptr(NULL) {}
	explicit LxRefPtr(T *ptr) : m_ptr(ptr)
	{
		if (m_ptr != NULL)
			m_ptr->AddRef();
	}
	LxRefPtr(const LxRefPtr &other) : m_ptr(other.m_ptr)
	{
		if (m_ptr != NULL)
			m_ptr->AddRef();
	}
	~LxRefPtr()
	{
		if (m_ptr != NULL)
			m_ptr->Release();
	}

	LxRefPtr &operator=(T *ptr)
	{
		if (m_ptr != ptr) {
			if (ptr != NULL)
				ptr->AddRef();
			T *old = m_ptr;
			m_ptr = ptr;
			if (old != NULL)
				old->Release();
		}
		return *this;
	}

	LxRefPtr &operator=(const LxRefPtr &other) { return (*this = other.m_ptr); }
	T *Get() const { return m_ptr; }
	T *operator->() const { return m_ptr; }
	bool IsNull() const { return m_ptr == NULL; }

	T *m_ptr;
};

/* Heap-backed byte buffer */
struct LxBuffer {
	uint8_t *begin;
	uint8_t *end;

	LxBuffer() : begin(NULL), end(NULL) {}
	~LxBuffer() { Resize(0); }

	bool Resize(SceSize len);
	bool Grow(SceSize len);
	SceSize Capacity() const { return (begin != NULL) ? (SceSize)(end - begin) : 0; }
};

/* Empty string sentinels shared by LxString */
extern char g_lxEmptyStr[1];
class LxString;
extern LxString g_lxEmptyStringObj;

/* C++ string backed by LxMalloc/LxFree */
class LxString {
public:
	LxString();
	LxString(const char *str) : m_data(g_lxEmptyStr), m_length(0), m_reserved(0)
	{
		if (str != NULL)
			Assign(str, sce_paf_strlen(str));
	}
	LxString(const char *str, SceSize len) : m_data(g_lxEmptyStr), m_length(0), m_reserved(0)
	{
		Assign(str, len);
	}
	LxString(const LxString &other)
		: m_data(g_lxEmptyStr), m_length(0), m_reserved(0)
	{
		*this = other;
	}
	~LxString();

	LxString &operator=(const LxString &other);
	LxString &Assign(const char *str, SceSize len);
	LxString &Append(const char *str, SceSize len)
	{
		if (str == NULL || len == 0)
			return *this;
		SceSize newLen = m_length + len;
		char *buf = (char *)LxMalloc(newLen + 1);

		if (buf != NULL) {
			if (m_length > 0)
				sce_paf_memcpy(buf, m_data, m_length);
			sce_paf_memcpy(buf + m_length, str, len);
			buf[newLen] = '\0';
			if (m_data != g_lxEmptyStr)
				LxFree(m_data);
			m_data = buf;
			m_length = newLen;
		}
		return *this;
	}
	LxString &Append(const LxString &other) { return Append(other.m_data, other.m_length); }
	LxString &AppendChar(char ch) { return Append(&ch, 1); }
	LxString &Erase(SceSize pos, SceSize count);
	LxString &Replace(SceSize pos, SceSize count, const char *str, SceSize offset, SceSize len);
	LxString Substr(SceSize pos, SceSize count) const;

	const char *CStr() const { return m_data; }
	SceSize Length() const { return m_length; }
	bool Empty() const { return m_length == 0; }

	bool operator<(const LxString &other) const
	{
		return sce_paf_strcmp(m_data, other.m_data) < 0;
	}
	bool operator==(const LxString &other) const;

	char *m_data;
	SceSize m_length;
	SceSize m_reserved;
};

/* Empty wide string sentinel shared by LxWString */
extern wchar_t g_lxEmptyWStr[1];

/* Wide string backed by LxMalloc/LxFree */
class LxWString {
public:
	LxWString() : m_data(g_lxEmptyWStr), m_length(0), m_reserved(0) {}
	LxWString(const wchar_t *str, SceSize len)
		: m_data(g_lxEmptyWStr), m_length(0), m_reserved(0)
	{
		Assign(str, len);
	}
	LxWString(const LxWString &other)
		: m_data(g_lxEmptyWStr), m_length(0), m_reserved(0)
	{
		Assign(other.m_data, other.m_length);
	}
	~LxWString()
	{
		if (m_data != g_lxEmptyWStr)
			LxFree(m_data);
		m_data = (wchar_t *)(intptr_t)-1;
		m_length = (SceSize)-1;
	}

	LxWString &Assign(const wchar_t *str, SceSize len);
	LxWString Substr(SceSize pos, SceSize count) const;
	SceSize Find(const wchar_t *needle, SceSize pos, SceSize needleLen) const;
	const wchar_t *CStr() const { return m_data; }
	SceSize Length() const { return m_length; }

	wchar_t *m_data;
	SceSize m_length;
	SceSize m_reserved;
};

/* Tagged value (null, bool, int64, uint64, double, string, list, map) */
class LxVariant {
public:
	enum Type {
		TYPE_NULL = 0,
		TYPE_BOOL = 1,
		TYPE_INT64 = 2,
		TYPE_UINT64 = 3,
		TYPE_DOUBLE = 4,
		TYPE_STRING = 5,
		TYPE_LIST = 6,
		TYPE_MAP = 7
	};

	LxVariant();
	LxVariant(const LxVariant &other);
	~LxVariant();

	void SetType(int type);
	void SetString(const LxString &value);
	void SetInt(int64_t value);
	void CopyFrom(const LxVariant &other);

	int m_type;
	uint32_t m_padding;
	union {
		bool boolVal;
		int64_t intVal;
		uint64_t uintVal;
		double doubleVal;
		LxString *strVal;
		paf::list<LxVariant> *listVal;
		paf::map<LxString, LxVariant> *mapVal;
	} m_value;
};

extern LxVariant g_lxEmptyVariantObj;

/* Parent/child tree node (vtable 0x810116C0) */
class LxNode {
public:
	LxNode(LxNode *parent, int tag);
	virtual bool IsType(int type) { return type == 1; }
	virtual int GetType() { return 1; }
	virtual ~LxNode();

	virtual void InsertChild(LxNode *child, int index);
	virtual void RemoveChild(LxNode *child);
	virtual void DestroyChildren();
	virtual void OnChildAdded(LxNode *child) {}
	virtual void OnChildRemoved(LxNode *child, LxNode *next) {}
	virtual void OnChildrenCleared() {}

	int m_tag;
	LxNode *m_parent;
	paf::vector<LxNode *> m_children;
	int m_reserved;
	uint8_t m_active;
};

/* Safe-iteration node container (vtable 0x81011750) */
class LxNodeList : public LxNode {
public:
	struct IterState {
		LxNode **current;
		uint8_t adjusted;
		LxNode *item;
	};

	LxNodeList(LxNode *parent, int tag);
	virtual bool IsType(int type) { return type == 2 || LxNode::IsType(type); }
	virtual int GetType() { return 2; }
	virtual ~LxNodeList() {}

	virtual void OnChildAdded(LxNode *child);
	virtual void OnChildRemoved(LxNode *child, LxNode *next);
	virtual void OnChildrenCleared();
	virtual void OnUpdate();

	IterState *m_iter;
};

/* Application event posted by LxAppEventMonitor */
struct LxEventData {
	int eventId;
	uint32_t reserved;
	LxVariant payload;
};

void LxPostAppEvent(const LxEventData &eventData);

/* AppMgr state & system event polling node (vtable 0x81011620) */
class LxAppEventMonitor : public LxNodeList {
public:
	LxAppEventMonitor(LxNode *parent, int tag)
		: LxNodeList(parent, tag), m_systemUiOverlaid(0), m_lastResumeTime(0)
	{
	}
	virtual bool IsType(int type) { return type == 3 || LxNodeList::IsType(type); }
	virtual int GetType() { return 3; }
	virtual ~LxAppEventMonitor() {}
	virtual void OnUpdate();

	uint8_t m_systemUiOverlaid;
	uint8_t m_pad[7];
	SceUInt64 m_lastResumeTime;
};

/* Abort condition interface (Sony's libpaf ::StateCheck) */
typedef StateCheck LxAbortCondition;

/* Abort condition adapter over paf::job::JobItem */
class LxJobAbortCondition : public StateCheck {
public:
	explicit LxJobAbortCondition(paf::job::JobItem *job) : m_job(job) {}
	virtual ~LxJobAbortCondition() {}
	virtual int IsReady() { return (m_job != NULL) ? (m_job->IsCanceled() ? 1 : 0) : 0; }

	paf::job::JobItem *m_job;
};

/* Abort condition with deadline timeout wrapping an inner condition */
class LxTimeoutAbortCondition : public StateCheck {
public:
	LxTimeoutAbortCondition(LxAbortCondition *inner, SceInt64 timeoutUs);
	virtual ~LxTimeoutAbortCondition();
	virtual int IsReady();

	LxAbortCondition *m_inner;
	SceUInt64 m_deadline;
};

/* Polls LxAbortCondition on MainThreadCallList and invokes callback once aborted */
class LxAbortWatcher {
public:
	typedef void (*AbortCallback)(void *userData);

	LxAbortWatcher(LxAbortCondition *condition, AbortCallback callback, void *userData,
		       bool oneShot);
	~LxAbortWatcher();

	static void OnMainThreadUpdate(void *arg);

	LxAbortCondition *m_condition;
	AbortCallback m_callback;
	void *m_userData;
	bool m_oneShot;
};

/* Twitter registry store base (vtable 0x810116F0, SceTwitterLxRegMutexRegistry) */
class LxRegistry {
public:
	LxRegistry()
		: m_reserved(0), m_mutex("SceTwitterLxRegMutexRegistry", 0), m_cache()
	{
	}
	virtual ~LxRegistry();

	virtual void Load();
	virtual int Save();
	virtual int SetValue(int keyId, const char *value);
	virtual LxString GetValue(int keyId, bool *foundOut);

	static void Init();
	static void Term();
	static int SetParamString(int keyId, const char *value);

	int m_reserved;
	paf::thread::Mutex m_mutex;
	LxVariant m_cache;
};

/* System RegMgr-backed registry store (vtable 0x81011710) */
class LxRegMgrRegistry : public LxRegistry {
public:
	LxRegMgrRegistry() {}
	virtual ~LxRegMgrRegistry() {}

	virtual int SetValue(int keyId, const char *value);
	virtual LxString GetValue(int keyId, bool *foundOut);
};

/* Encoding, string, time, and system plugin helpers */
LxString LxUrlEncode(const char *src);
LxString LxUrlDecode(const char *src);
LxString LxFormEncode(const char *src);
size_t LxBase64Encode(char *dst, const uint8_t *src, size_t len);
SceUInt64 LxGetProcessTime();
void LxSleepMs(int ms);
void LxSleepAbortable(int ms, LxAbortCondition *abortCond);
LxString LxIntToString(int value);
LxString LxUInt64ToString(SceUInt64 value);
LxString LxFloatToString(float value);
void LxUtf8ToWString(LxWString &dst, const LxString &src);
void LxWStringToUtf8(LxString &dst, const LxWString &src);
void LxUtf8ToPafWString(paf::wstring &dst, const LxString &src);

void LxSplitString(paf::list<LxString> &outList, const LxString &src, SceSize startPos,
		   char delim);
void LxParseKeyValue(paf::map<LxString, LxString> &outMap, const LxString &src, SceSize startPos,
		     char pairDelim, char kvDelim);

int LxConvertDateTimeToTick(const void *dateTime, SceUInt64 *tick);
int LxTickAddSeconds(SceUInt64 *dstTick, const SceUInt64 *srcTick, SceInt64 seconds);
int LxGetCurrentTick(SceUInt64 *tick);

void LxInitSystemPlugin(paf::Plugin *plugin);
void LxTermSystemPlugin();
const wchar_t *LxGetLocalizedString(const paf::IDParam &id);

void LxInitTaskRoot();
void LxTermTaskRoot();

#endif /* TW_LX_H */
