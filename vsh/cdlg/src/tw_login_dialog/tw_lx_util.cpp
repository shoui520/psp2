/*
 * SceTwLoginDialogPlugin / SceTwitterDialogPlugin: Lx utility implementations.
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <libkernel/libkernel.h>
#include <appmgr.h>
#include <regmgr/regmgr.h>
#include <rtc.h>
#include <std/string.h>
#include <std/stdio.h>
#include <std/stdlib.h>
#include <std/ctype.h>
#include <common/main_thread_call_list.h>
#include <common/string_util.h>
#include <memory/heap_allocator.h>
#include <vsh/paf/include/rtc/rtc.h>
#include <thread/thread.h>
#include "tw_lx.h"

extern "C" {
paf::memory::HeapAllocator *GetGlobalHeapAllocator();
SceUInt64 sceKernelGetProcessTimeWide(void);
SceUInt64 sceRtcGetAccumulativeTime(void);
int _sceAppMgrGetAppState(SceAppMgrAppState *appState, SceSize size, SceUInt32 version);
int sceAppMgrReceiveSystemEvent(SceAppMgrSystemEvent *systemEvent);
}

using namespace paf;

/* Global state */
static memory::HeapAllocator *s_lxHeap = NULL;
static LxNodeList *s_lxTaskRoot = NULL;
static LxNodeList *s_lxRootParent = NULL;
static LxRegistry *s_lxRegistry = NULL;
static Plugin *s_lxPlugin = NULL;
static void *s_lxSystemInterface = NULL;
static uint64_t s_rtcBaseTime = 0;
static uint64_t s_rtcBaseAccum = 0;

static char s_lxEmptyStr[1] = { '\0' };
static wchar_t s_lxEmptyWStr[1] = { L'\0' };
static thread::Mutex s_fileBlockResumeMutex("SceLxFileBlockResumeOpen", 0);

/* Registry parameter mapping */
struct LxRegKeyEntry {
	int keyId;
	int regParamId;
};

static const LxRegKeyEntry s_regKeyTable[] = {
	{ 1, 0x005F6737 },
	{ 2, 0x0091F34F },
	{ 0, 0 },
};

/* Base64 alphabet */
static const char s_base64Chars[] =
	"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

/* Heap allocator */
memory::HeapAllocator *LxGetHeapAllocator()
{
	return s_lxHeap;
}

void LxInitHeapAllocator()
{
	s_lxHeap = GetGlobalHeapAllocator();
}

void LxTermHeapAllocator()
{
	s_lxHeap = NULL;
}

void *LxMalloc(SceSize size)
{
	if (s_lxHeap == NULL)
		return NULL;
	return s_lxHeap->sce_paf_malloc(size);
}

void *LxRealloc(void *ptr, SceSize size)
{
	if (s_lxHeap == NULL)
		return NULL;
	return s_lxHeap->sce_paf_realloc(ptr, size);
}

void LxFree(void *ptr)
{
	if (s_lxHeap != NULL && ptr != NULL)
		s_lxHeap->sce_paf_free(ptr);
}

/* LxRefCounted */
void LxRefCounted::AddRef()
{
	unsigned int val;

	__builtin_dmb();
	do {
		val = __builtin_ldrex(&m_refCount);
	} while (__builtin_strex(val + 1, &m_refCount) != 0);
	__builtin_dmb();
}

void LxRefCounted::Release()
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

/* LxBuffer */
bool LxBuffer::Resize(SceSize len)
{
	if (len == 0) {
		if (begin != NULL) {
			LxFree(begin);
			begin = NULL;
			end = NULL;
		}
		return true;
	}
	uint8_t *buf = (uint8_t *)LxRealloc(begin, len);

	if (buf == NULL)
		return false;
	begin = buf;
	end = buf + len;
	return true;
}

bool LxBuffer::Grow(SceSize len)
{
	SceSize curCap = Capacity();

	if (len <= curCap)
		return true;
	uint8_t *newBuf = NULL;
	uint8_t *newEnd = NULL;

	if (len != 0) {
		newBuf = (uint8_t *)LxRealloc(NULL, len);
		if (newBuf == NULL)
			return false;
		newEnd = newBuf + len;
	}
	if (begin != NULL && curCap != 0)
		sce_paf_memcpy(newBuf, begin, curCap);
	uint8_t *oldBuf = begin;

	begin = newBuf;
	end = newEnd;
	if (oldBuf != NULL)
		LxFree(oldBuf);
	return true;
}

/* LxString */
LxString::LxString()
	: m_data(s_lxEmptyStr), m_length(0), m_reserved(0)
{
}

LxString::LxString(const char *str)
	: m_data(s_lxEmptyStr), m_length(0), m_reserved(0)
{
	if (str != NULL)
		Assign(str, sce_paf_strlen(str));
}

LxString::LxString(const char *str, SceSize len)
	: m_data(s_lxEmptyStr), m_length(0), m_reserved(0)
{
	Assign(str, len);
}

LxString::LxString(const LxString &other)
	: m_data(s_lxEmptyStr), m_length(0), m_reserved(0)
{
	Assign(other.m_data, other.m_length);
}

LxString::~LxString()
{
	if (m_data != s_lxEmptyStr)
		LxFree(m_data);
	m_data = NULL;
	m_length = 0;
}

LxString &LxString::operator=(const LxString &other)
{
	if (this == &other)
		return *this;
	if (m_data != s_lxEmptyStr)
		LxFree(m_data);
	if (other.m_length != 0) {
		char *buf = (char *)LxMalloc(other.m_length + 1);

		if (buf != NULL) {
			sce_paf_memcpy(buf, other.m_data, other.m_length);
			buf[other.m_length] = '\0';
			m_data = buf;
			m_length = other.m_length;
			return *this;
		}
	}
	m_data = s_lxEmptyStr;
	m_length = 0;
	return *this;
}

LxString &LxString::Assign(const char *str, SceSize len)
{
	if (m_data == str)
		return *this;
	if (m_data != s_lxEmptyStr)
		LxFree(m_data);
	if (str != NULL && len > 0) {
		char *buf = (char *)LxMalloc(len + 1);

		if (buf != NULL) {
			sce_paf_memcpy(buf, str, len);
			buf[len] = '\0';
			m_data = buf;
			m_length = len;
			return *this;
		}
	}
	m_data = s_lxEmptyStr;
	m_length = 0;
	return *this;
}

LxString &LxString::Append(const char *str, SceSize len)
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
		if (m_data != s_lxEmptyStr)
			LxFree(m_data);
		m_data = buf;
		m_length = newLen;
	}
	return *this;
}

LxString &LxString::AppendChar(char ch)
{
	return Append(&ch, 1);
}

LxString LxString::Substr(SceSize pos, SceSize count) const
{
	if (pos >= m_length)
		return LxString();
	SceSize avail = m_length - pos;

	if (count > avail)
		count = avail;
	return LxString(m_data + pos, count);
}

bool LxString::operator==(const LxString &other) const
{
	if (m_length != other.m_length)
		return false;
	return sce_paf_strcmp(m_data, other.m_data) == 0;
}

/* LxWString */
LxWString::LxWString()
	: m_data(s_lxEmptyWStr), m_length(0), m_reserved(0)
{
}

LxWString::LxWString(const wchar_t *str, SceSize len)
	: m_data(s_lxEmptyWStr), m_length(0), m_reserved(0)
{
	Assign(str, len);
}

LxWString::LxWString(const LxWString &other)
	: m_data(s_lxEmptyWStr), m_length(0), m_reserved(0)
{
	Assign(other.m_data, other.m_length);
}

LxWString::~LxWString()
{
	if (m_data != s_lxEmptyWStr)
		LxFree(m_data);
	m_data = NULL;
	m_length = 0;
}

LxWString &LxWString::Assign(const wchar_t *str, SceSize len)
{
	if (m_data == str)
		return *this;
	if (m_data != s_lxEmptyWStr)
		LxFree(m_data);
	if (str != NULL && len > 0) {
		wchar_t *buf = (wchar_t *)LxMalloc((len + 1) * sizeof(wchar_t));

		if (buf != NULL) {
			sce_paf_memcpy(buf, str, len * sizeof(wchar_t));
			buf[len] = L'\0';
			m_data = buf;
			m_length = len;
			return *this;
		}
	}
	m_data = s_lxEmptyWStr;
	m_length = 0;
	return *this;
}

/* LxVariant */
LxVariant::LxVariant()
	: m_type(TYPE_NULL), m_padding(0)
{
	m_value.uintVal = 0;
}

LxVariant::LxVariant(const LxVariant &other)
	: m_type(TYPE_NULL), m_padding(0)
{
	m_value.uintVal = 0;
	CopyFrom(other);
}

LxVariant::~LxVariant()
{
	SetType(TYPE_NULL);
}

void LxVariant::SetType(int type)
{
	if (m_type == type)
		return;
	if (m_type == TYPE_STRING) {
		delete m_value.strVal;
	} else if (m_type == TYPE_LIST) {
		delete m_value.listVal;
	} else if (m_type == TYPE_MAP) {
		delete m_value.mapVal;
	}
	m_type = type;
	m_value.uintVal = 0;
	switch (type) {
	case TYPE_BOOL:
		m_value.boolVal = false;
		break;
	case TYPE_INT64:
	case TYPE_UINT64:
	case TYPE_DOUBLE:
		m_value.uintVal = 0;
		break;
	case TYPE_STRING:
		m_value.strVal = new LxString();
		break;
	case TYPE_LIST:
		m_value.listVal = new list<LxVariant>();
		break;
	case TYPE_MAP:
		m_value.mapVal = new map<LxString, LxVariant>();
		break;
	default:
		break;
	}
}

void LxVariant::SetString(const LxString &value)
{
	SetType(TYPE_STRING);
	if (m_value.strVal != NULL)
		*m_value.strVal = value;
}

void LxVariant::CopyFrom(const LxVariant &other)
{
	switch (other.m_type) {
	case TYPE_NULL:
		SetType(TYPE_NULL);
		break;
	case TYPE_BOOL:
		SetType(TYPE_BOOL);
		m_value.boolVal = other.m_value.boolVal;
		break;
	case TYPE_INT64:
		SetType(TYPE_INT64);
		m_value.intVal = other.m_value.intVal;
		break;
	case TYPE_UINT64:
		SetType(TYPE_UINT64);
		m_value.uintVal = other.m_value.uintVal;
		break;
	case TYPE_DOUBLE:
		SetType(TYPE_DOUBLE);
		m_value.doubleVal = other.m_value.doubleVal;
		break;
	case TYPE_STRING:
		SetType(TYPE_STRING);
		if (m_value.strVal != NULL && other.m_value.strVal != NULL)
			*m_value.strVal = *other.m_value.strVal;
		break;
	case TYPE_LIST:
		SetType(TYPE_LIST);
		if (m_value.listVal != NULL && other.m_value.listVal != NULL)
			*m_value.listVal = *other.m_value.listVal;
		break;
	case TYPE_MAP:
		SetType(TYPE_MAP);
		if (m_value.mapVal != NULL && other.m_value.mapVal != NULL)
			*m_value.mapVal = *other.m_value.mapVal;
		break;
	default:
		break;
	}
}

/* LxNode */
LxNode::LxNode(LxNode *parent, int tag)
	: m_tag(tag), m_parent(NULL), m_children(), m_reserved(0), m_active(0)
{
	if (parent != NULL)
		parent->InsertChild(this, 0x7FFFFFFF);
}

LxNode::~LxNode()
{
	DestroyChildren();
	if (m_parent != NULL)
		m_parent->RemoveChild(this);
}

void LxNode::DestroyChildren()
{
	for (int i = (int)m_children.size() - 1; i >= 0; --i) {
		LxNode *child = m_children[i];

		if (child != NULL) {
			child->m_parent = NULL;
			delete child;
		}
	}
	m_children.clear();
	OnChildrenCleared();
}

void LxNode::InsertChild(LxNode *child, int index)
{
	if (child == NULL)
		return;
	if (child->m_parent == this) {
		int curIdx = -1;

		for (size_t i = 0; i < m_children.size(); ++i) {
			if (m_children[i] == child) {
				curIdx = (int)i;
				break;
			}
		}
		if (curIdx < 0)
			return;
		int target = index;

		if (target < 0)
			target = 0;
		if (target >= (int)m_children.size())
			target = (int)m_children.size() - 1;
		if (curIdx != target) {
			if (curIdx < target) {
				for (int i = curIdx; i < target; ++i)
					m_children[i] = m_children[i + 1];
			} else {
				for (int i = curIdx; i > target; --i)
					m_children[i] = m_children[i - 1];
			}
			m_children[target] = child;
			OnChildAdded(child);
		}
		return;
	}
	if (child->m_parent != NULL)
		child->m_parent->RemoveChild(child);
	child->m_parent = this;
	int target = index;

	if (target < 0)
		target = 0;
	if (target > (int)m_children.size())
		target = (int)m_children.size();
	m_children.insert(m_children.begin() + target, child);
	OnChildAdded(child);
}

void LxNode::RemoveChild(LxNode *child)
{
	if (child == NULL || child->m_parent != this)
		return;
	for (size_t i = 0; i < m_children.size(); ++i) {
		if (m_children[i] == child) {
			m_children.erase(m_children.begin() + i);
			LxNode *next = (i < m_children.size()) ? m_children[i] : NULL;

			OnChildRemoved(child, next);
			break;
		}
	}
	child->m_parent = NULL;
}

/* LxNodeList */
LxNodeList::LxNodeList(LxNode *parent, int tag)
	: LxNode(parent, tag), m_iter(NULL)
{
}

void LxNodeList::OnUpdate()
{
	IterState state;

	state.item = NULL;
	state.adjusted = 0;
	state.current = (m_children.size() > 0) ? &m_children[0] : NULL;
	m_iter = &state;
	while (state.current != NULL && state.current != &m_children[0] + m_children.size()) {
		state.item = *state.current;
		state.item->OnUpdate();
		if (state.adjusted != 0)
			state.adjusted = 0;
		else
			++state.current;
	}
	m_iter = NULL;
}

void LxNodeList::OnChildAdded(LxNode *child)
{
	(void)child;
	if (m_iter == NULL || m_children.size() == 0)
		return;
	LxNode **base = &m_children[0];
	LxNode **end = base + m_children.size();
	LxNode **it = base;

	while (it != end && *it != m_iter->item)
		++it;
	m_iter->current = it;
}

void LxNodeList::OnChildRemoved(LxNode *child, LxNode *next)
{
	if (m_iter == NULL)
		return;
	LxNode **base = (m_children.size() > 0) ? &m_children[0] : NULL;
	LxNode **end = base + m_children.size();

	if (m_iter->item == child) {
		if (next != NULL && base != NULL) {
			LxNode **it = base;

			while (it != end && *it != next)
				++it;
			m_iter->current = it;
			m_iter->adjusted = 1;
			m_iter->item = next;
		} else {
			m_iter->current = end;
			m_iter->adjusted = 1;
			m_iter->item = NULL;
		}
	} else if (base != NULL) {
		LxNode **it = base;

		while (it != end && *it != m_iter->item)
			++it;
		m_iter->current = it;
	}
}

void LxNodeList::OnChildrenCleared()
{
	if (m_iter == NULL)
		return;
	m_iter->current = (m_children.size() > 0) ? &m_children[0] + m_children.size() : NULL;
	m_iter->adjusted = 1;
	m_iter->item = NULL;
}

/* LxAbortWatcher */
LxAbortWatcher::LxAbortWatcher(LxAbortCondition *condition, AbortCallback callback, void *userData,
			       bool oneShot)
	: m_condition(condition), m_callback(callback), m_userData(userData), m_oneShot(oneShot)
{
	common::MainThreadCallList::Register(OnMainThreadUpdate, this);
}

LxAbortWatcher::~LxAbortWatcher()
{
	common::MainThreadCallList::Unregister(OnMainThreadUpdate, this);
}

void LxAbortWatcher::OnMainThreadUpdate(void *arg)
{
	LxAbortWatcher *self = (LxAbortWatcher *)arg;

	if (self->m_condition->IsAborted() != 0) {
		if (self->m_oneShot)
			common::MainThreadCallList::Unregister(OnMainThreadUpdate, self);
		self->m_callback(self->m_userData);
	}
}

/* LxRegistry */
LxRegistry::LxRegistry()
	: m_reserved(0), m_mutex("SceTwitterLxRegMutexRegistry", 0), m_cache()
{
}

LxRegistry::~LxRegistry()
{
}

void LxRegistry::Init()
{
	s_lxRegistry = new LxRegistry();
}

void LxRegistry::Term()
{
	if (s_lxRegistry != NULL) {
		delete s_lxRegistry;
		s_lxRegistry = NULL;
	}
}

int LxRegistry::WriteSystemParam(int keyId, const char *value)
{
	for (int i = 0; s_regKeyTable[i].regParamId != 0; ++i) {
		if (s_regKeyTable[i].keyId == keyId)
			return sceRegMgrSystemParamSetStr(s_regKeyTable[i].regParamId, value, 64);
	}
	return 0;
}

LxString LxRegistry::ReadSystemParam(int keyId)
{
	LxString out;

	for (int i = 0; s_regKeyTable[i].regParamId != 0; ++i) {
		if (s_regKeyTable[i].keyId == keyId) {
			char buf[64];

			sce_paf_memset(buf, 0, sizeof(buf));
			if (sceRegMgrSystemParamGetStr(s_regKeyTable[i].regParamId, buf,
						       sizeof(buf)) >= 0) {
				out.Assign(buf, sce_paf_strlen(buf));
			}
			break;
		}
	}
	return out;
}

int LxRegistry::SetValue(int keyId, const char *value)
{
	m_mutex.Lock();
	if (m_cache.m_type != LxVariant::TYPE_MAP)
		m_cache.SetType(LxVariant::TYPE_MAP);
	if (m_cache.m_value.mapVal != NULL) {
		LxString keyStr = LxIntToString(keyId);
		LxString valStr((value != NULL) ? value : "");

		(*m_cache.m_value.mapVal)[keyStr].SetString(valStr);
	}
	int ret = WriteSystemParam(keyId, value);

	m_mutex.Unlock();
	return ret;
}

LxString LxRegistry::GetValue(int keyId, bool *found)
{
	m_mutex.Lock();
	LxString result;

	if (m_cache.m_type == LxVariant::TYPE_MAP && m_cache.m_value.mapVal != NULL) {
		LxString keyStr = LxIntToString(keyId);
		map<LxString, LxVariant>::iterator it = m_cache.m_value.mapVal->find(keyStr);

		if (it != m_cache.m_value.mapVal->end() &&
		    it->second.m_type == LxVariant::TYPE_STRING &&
		    it->second.m_value.strVal != NULL) {
			if (found != NULL)
				*found = true;
			result = *it->second.m_value.strVal;
			m_mutex.Unlock();
			return result;
		}
	}
	if (found != NULL)
		*found = false;
	m_mutex.Unlock();
	return result;
}

int LxRegistry::SetParamString(int keyId, const char *value)
{
	for (int i = 0; s_regKeyTable[i].regParamId != 0; ++i) {
		if (s_regKeyTable[i].keyId == keyId)
			return sceRegMgrSystemParamSetStr(s_regKeyTable[i].regParamId, value, 64);
	}
	return 0;
}

/* Application event monitor */
static thread::Mutex s_lxEventMutex("SceTwitterLxEventDataListMutex", 0);
static list<LxEventData> s_lxEventQueue;

void LxPostAppEvent(const LxEventData &ev)
{
	s_lxEventMutex.Lock();
	s_lxEventQueue.push_back(ev);
	s_lxEventMutex.Unlock();
}

LxAppEventMonitor::LxAppEventMonitor()
	: m_mutex("SceTwitterLxMonitorMutex", 0), m_overlaid(0), m_lastResumeTime(0)
{
	sce_paf_memset(m_pad, 0, sizeof(m_pad));
}

LxAppEventMonitor::~LxAppEventMonitor()
{
}

void LxAppEventMonitor::Poll()
{
	SceAppMgrAppState appState;
	SceAppMgrSystemEvent systemEvent;

	if (_sceAppMgrGetAppState(&appState, sizeof(appState), 0x3650000u) >= 0) {
		uint8_t overlaid = (appState.isSystemUiOverlaid != 0) ? 1 : 0;

		if (overlaid != m_overlaid) {
			m_overlaid = overlaid;
			LxEventData ev;

			ev.eventType = (overlaid != 0) ? 73 : 74;
			ev.padding = 0;
			LxPostAppEvent(ev);
		}
		for (SceUInt32 i = 0; i < appState.systemEventNum; ++i) {
			if (sceAppMgrReceiveSystemEvent(&systemEvent) < 0)
				break;
			if (systemEvent.systemEvent == 0x10000003) {
				m_lastResumeTime = LxGetProcessTime();
				LxEventData ev;

				ev.eventType = 75;
				ev.padding = 0;
				LxPostAppEvent(ev);
			}
		}
	}
}

/* URL encoding / decoding (RFC 3986) */
static bool IsUrlUnreserved(unsigned char ch)
{
	if ((ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z') || (ch >= '0' && ch <= '9'))
		return true;
	return ch == '-' || ch == '.' || ch == '_' || ch == '~';
}

static bool AppendBytesToBuffer(LxBuffer &buf, SceSize &used, const void *data, SceSize len)
{
	SceSize cap = buf.Capacity();

	if (len > cap - used) {
		SceSize newCap = (len > cap) ? (cap + len) : (cap * 2);

		if (!buf.Grow(newCap))
			return false;
	}
	sce_paf_memcpy(buf.begin + used, data, len);
	used += len;
	return true;
}

struct LxUrlEncodeEntry {
	const char *str;
	SceSize len;
};

static const LxUrlEncodeEntry s_urlEncodeTable[256] = {
	{"%00", 3}, {"%01", 3}, {"%02", 3}, {"%03", 3}, {"%04", 3}, {"%05", 3}, {"%06", 3}, {"%07", 3},
	{"%08", 3}, {"%09", 3}, {"%0A", 3}, {"%0B", 3}, {"%0C", 3}, {"%0D", 3}, {"%0E", 3}, {"%0F", 3},
	{"%10", 3}, {"%11", 3}, {"%12", 3}, {"%13", 3}, {"%14", 3}, {"%15", 3}, {"%16", 3}, {"%17", 3},
	{"%18", 3}, {"%19", 3}, {"%1A", 3}, {"%1B", 3}, {"%1C", 3}, {"%1D", 3}, {"%1E", 3}, {"%1F", 3},
	{"%20", 3}, {"%21", 3}, {"%22", 3}, {"%23", 3}, {"%24", 3}, {"%25", 3}, {"%26", 3}, {"%27", 3},
	{"%28", 3}, {"%29", 3}, {"%2A", 3}, {"%2B", 3}, {"%2C", 3}, {"-", 1}, {".", 1}, {"%2F", 3},
	{"0", 1}, {"1", 1}, {"2", 1}, {"3", 1}, {"4", 1}, {"5", 1}, {"6", 1}, {"7", 1},
	{"8", 1}, {"9", 1}, {"%3A", 3}, {"%3B", 3}, {"%3C", 3}, {"%3D", 3}, {"%3E", 3}, {"%3F", 3},
	{"%40", 3}, {"A", 1}, {"B", 1}, {"C", 1}, {"D", 1}, {"E", 1}, {"F", 1}, {"G", 1},
	{"H", 1}, {"I", 1}, {"J", 1}, {"K", 1}, {"L", 1}, {"M", 1}, {"N", 1}, {"O", 1},
	{"P", 1}, {"Q", 1}, {"R", 1}, {"S", 1}, {"T", 1}, {"U", 1}, {"V", 1}, {"W", 1},
	{"X", 1}, {"Y", 1}, {"Z", 1}, {"%5B", 3}, {"%5C", 3}, {"%5D", 3}, {"%5E", 3}, {"_", 1},
	{"%60", 3}, {"a", 1}, {"b", 1}, {"c", 1}, {"d", 1}, {"e", 1}, {"f", 1}, {"g", 1},
	{"h", 1}, {"i", 1}, {"j", 1}, {"k", 1}, {"l", 1}, {"m", 1}, {"n", 1}, {"o", 1},
	{"p", 1}, {"q", 1}, {"r", 1}, {"s", 1}, {"t", 1}, {"u", 1}, {"v", 1}, {"w", 1},
	{"x", 1}, {"y", 1}, {"z", 1}, {"%7B", 3}, {"%7C", 3}, {"%7D", 3}, {"~", 1}, {"%7F", 3},
	{"%80", 3}, {"%81", 3}, {"%82", 3}, {"%83", 3}, {"%84", 3}, {"%85", 3}, {"%86", 3}, {"%87", 3},
	{"%88", 3}, {"%89", 3}, {"%8A", 3}, {"%8B", 3}, {"%8C", 3}, {"%8D", 3}, {"%8E", 3}, {"%8F", 3},
	{"%90", 3}, {"%91", 3}, {"%92", 3}, {"%93", 3}, {"%94", 3}, {"%95", 3}, {"%96", 3}, {"%97", 3},
	{"%98", 3}, {"%99", 3}, {"%9A", 3}, {"%9B", 3}, {"%9C", 3}, {"%9D", 3}, {"%9E", 3}, {"%9F", 3},
	{"%A0", 3}, {"%A1", 3}, {"%A2", 3}, {"%A3", 3}, {"%A4", 3}, {"%A5", 3}, {"%A6", 3}, {"%A7", 3},
	{"%A8", 3}, {"%A9", 3}, {"%AA", 3}, {"%AB", 3}, {"%AC", 3}, {"%AD", 3}, {"%AE", 3}, {"%AF", 3},
	{"%B0", 3}, {"%B1", 3}, {"%B2", 3}, {"%B3", 3}, {"%B4", 3}, {"%B5", 3}, {"%B6", 3}, {"%B7", 3},
	{"%B8", 3}, {"%B9", 3}, {"%BA", 3}, {"%BB", 3}, {"%BC", 3}, {"%BD", 3}, {"%BE", 3}, {"%BF", 3},
	{"%C0", 3}, {"%C1", 3}, {"%C2", 3}, {"%C3", 3}, {"%C4", 3}, {"%C5", 3}, {"%C6", 3}, {"%C7", 3},
	{"%C8", 3}, {"%C9", 3}, {"%CA", 3}, {"%CB", 3}, {"%CC", 3}, {"%CD", 3}, {"%CE", 3}, {"%CF", 3},
	{"%D0", 3}, {"%D1", 3}, {"%D2", 3}, {"%D3", 3}, {"%D4", 3}, {"%D5", 3}, {"%D6", 3}, {"%D7", 3},
	{"%D8", 3}, {"%D9", 3}, {"%DA", 3}, {"%DB", 3}, {"%DC", 3}, {"%DD", 3}, {"%DE", 3}, {"%DF", 3},
	{"%E0", 3}, {"%E1", 3}, {"%E2", 3}, {"%E3", 3}, {"%E4", 3}, {"%E5", 3}, {"%E6", 3}, {"%E7", 3},
	{"%E8", 3}, {"%E9", 3}, {"%EA", 3}, {"%EB", 3}, {"%EC", 3}, {"%ED", 3}, {"%EE", 3}, {"%EF", 3},
	{"%F0", 3}, {"%F1", 3}, {"%F2", 3}, {"%F3", 3}, {"%F4", 3}, {"%F5", 3}, {"%F6", 3}, {"%F7", 3},
	{"%F8", 3}, {"%F9", 3}, {"%FA", 3}, {"%FB", 3}, {"%FC", 3}, {"%FD", 3}, {"%FE", 3}, {"%FF", 3},
};

LxString LxUrlEncode(const char *src)
{
	LxBuffer buf;
	SceSize used = 0;

	buf.Resize(256);
	if (src != NULL) {
		for (const unsigned char *p = (const unsigned char *)src; *p != 0; ++p) {
			const LxUrlEncodeEntry &entry = s_urlEncodeTable[*p];

			AppendBytesToBuffer(buf, used, entry.str, entry.len);
		}
	}
	return LxString((const char *)buf.begin, used);
}

LxString LxUrlDecode(const char *src)
{
	LxBuffer buf;
	SceSize used = 0;

	buf.Resize(256);
	if (src != NULL) {
		const char *p = src;

		while (*p != '\0') {
			char outCh;

			if (*p == '%' && (sce_paf_look_ctype_table((unsigned char)p[1]) & 0x44) != 0 &&
			    (sce_paf_look_ctype_table((unsigned char)p[2]) & 0x44) != 0) {
				char hex[3];

				hex[0] = p[1];
				hex[1] = p[2];
				hex[2] = '\0';
				outCh = (char)sce_paf_strtoul(hex, NULL, 16);
				p += 3;
			} else {
				outCh = *p++;
			}
			AppendBytesToBuffer(buf, used, &outCh, 1);
		}
	}
	return LxString((const char *)buf.begin, used);
}

LxString LxFormEncode(const char *src)
{
	static const char hexDigits[] = "0123456789ABCDEF";
	LxBuffer buf;
	SceSize used = 0;

	buf.Resize(256);
	if (src != NULL) {
		for (const unsigned char *p = (const unsigned char *)src; *p != 0; ++p) {
			unsigned char ch = *p;

			if (ch == ' ') {
				char plus = '+';

				AppendBytesToBuffer(buf, used, &plus, 1);
			} else if (IsUrlUnreserved(ch)) {
				AppendBytesToBuffer(buf, used, &ch, 1);
			} else {
				char encoded[3];

				encoded[0] = '%';
				encoded[1] = hexDigits[(ch >> 4) & 0x0F];
				encoded[2] = hexDigits[ch & 0x0F];
				AppendBytesToBuffer(buf, used, encoded, 3);
			}
		}
	}
	return LxString((const char *)buf.begin, used);
}

/* Base64 encoding */
size_t LxBase64Encode(char *dst, const uint8_t *src, size_t len)
{
	char *out = dst;
	uint32_t triple = 0;

	while (len >= 3) {
		triple = ((uint32_t)src[0] << 16) | ((uint32_t)src[1] << 8) | src[2];
		out[0] = s_base64Chars[(triple >> 18) & 0x3F];
		out[1] = s_base64Chars[(triple >> 12) & 0x3F];
		out[2] = s_base64Chars[(triple >> 6) & 0x3F];
		out[3] = s_base64Chars[triple & 0x3F];
		src += 3;
		out += 4;
		len -= 3;
	}
	if (len != 0) {
		triple = (uint32_t)src[0] << 16;
		if (len > 1)
			triple |= (uint32_t)src[1] << 8;
		out[0] = s_base64Chars[(triple >> 18) & 0x3F];
		out[1] = s_base64Chars[(triple >> 12) & 0x3F];
		out[2] = (len > 1) ? s_base64Chars[(triple >> 6) & 0x3F] : '=';
		out[3] = '=';
		out += 4;
	}
	return (size_t)(out - dst);
}

/* Time and number formatting */
SceUInt64 LxGetProcessTime()
{
	return sceKernelGetProcessTimeWide();
}

LxString LxIntToString(int value)
{
	char buf[32];

	sce_paf_snprintf(buf, sizeof(buf), "%d", value);
	return LxString(buf, sce_paf_strlen(buf));
}

LxString LxUInt64ToString(SceUInt64 value)
{
	char buf[64];

	sce_paf_snprintf(buf, sizeof(buf), "%llu", (unsigned long long)value);
	return LxString(buf, sce_paf_strlen(buf));
}

void LxUtf8ToWString(LxWString &dst, const LxString &src)
{
	wstring wide;

	common::Utf8ToUtf16(src.CStr(), &wide, 0);
	dst.Assign(wide.c_str(), wide.size());
}

/* String splitting and key=value parsing */
void LxSplitString(list<LxString> &outList, const LxString &src, SceSize startPos, char delim)
{
	const char *str = src.CStr();
	SceSize len = src.Length();
	SceSize pos = startPos;

	while (pos < len && str[pos] == delim)
		++pos;
	while (pos < len) {
		const char *found = sce_paf_strchr(str + pos, delim);

		if (found == NULL) {
			outList.push_back(src.Substr(pos, len - pos));
			break;
		}
		SceSize nextPos = (SceSize)(found - str);

		outList.push_back(src.Substr(pos, nextPos - pos));
		pos = nextPos + 1;
		while (pos < len && str[pos] == delim)
			++pos;
	}
}

void LxParseKeyValue(map<LxString, LxString> &outMap, const LxString &src, SceSize startPos,
		     char pairDelim, char kvDelim)
{
	list<LxString> parts;

	LxSplitString(parts, src, startPos, pairDelim);
	for (list<LxString>::iterator it = parts.begin(); it != parts.end(); ++it) {
		const char *itemStr = it->CStr();
		const char *eq = sce_paf_strchr(itemStr, kvDelim);

		if (eq != NULL) {
			SceSize eqPos = (SceSize)(eq - itemStr);
			LxString key = it->Substr(0, eqPos);
			LxString val = it->Substr(eqPos + 1, it->Length() - eqPos - 1);

			outMap[key] = val;
		} else {
			outMap[*it] = LxString();
		}
	}
}

/* RTC helpers */
int LxConvertDateTimeToTick(const void *dateTime, SceUInt64 *tick)
{
	return ::paf::rtc::ConvertDateTimeToTick((const ::paf::rtc::DateTime *)dateTime,
						 (::paf::rtc::Tick *)tick);
}

int LxTickAddSeconds(SceUInt64 *dstTick, const SceUInt64 *srcTick, SceInt64 seconds)
{
	return ::paf::rtc::TickAddSeconds((::paf::rtc::Tick *)dstTick,
					  (const ::paf::rtc::Tick *)srcTick, seconds);
}

int LxGetCurrentTick(SceUInt64 *tick)
{
	if (s_rtcBaseAccum == 0)
		return ::paf::rtc::GetCurrentTick((::paf::rtc::Tick *)tick);
	if (tick != NULL)
		*tick = s_rtcBaseTime + sceRtcGetAccumulativeTime() - s_rtcBaseAccum;
	return 0;
}

/* System plugin and task root */
void LxInitSystemPlugin(Plugin *plugin)
{
	s_lxPlugin = plugin;
	Plugin *sysPlugin = Plugin::Find("system_plugin");

	s_lxSystemInterface = (sysPlugin != NULL) ? sysPlugin->GetInterface(1) : NULL;
}

void LxTermSystemPlugin()
{
	s_lxPlugin = NULL;
}

const wchar_t *LxGetLocalizedString(const IDParam &id)
{
	return s_lxPlugin->GetString(id);
}

void LxInitTaskRoot()
{
	if (s_lxTaskRoot == NULL)
		s_lxTaskRoot = new LxNodeList(s_lxRootParent, 0);
}

void LxTermTaskRoot()
{
	if (s_lxTaskRoot != NULL) {
		delete s_lxTaskRoot;
		s_lxTaskRoot = NULL;
	}
}
