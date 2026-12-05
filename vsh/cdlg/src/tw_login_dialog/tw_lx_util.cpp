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
int _sceAppMgrGetAppState(SceAppMgrAppState *appState, SceSize len, uint32_t version);
int sceAppMgrReceiveSystemEvent(SceAppMgrSystemEvent *systemEvent);
}

using namespace paf;

/* Global state */
memory::HeapAllocator *g_lxHeap = NULL;
static LxRegistry *s_lxRegistry = NULL;
static Plugin *s_lxPlugin = NULL;
static void *s_lxSystemInterface = NULL;
static uint64_t s_rtcBaseTime = 0;
static uint64_t s_rtcBaseAccum = 0;

char g_lxEmptyStr[1] = { '\0' };
wchar_t g_lxEmptyWStr[1] = { L'\0' };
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
	return g_lxHeap;
}

void LxInitHeapAllocator()
{
	g_lxHeap = GetGlobalHeapAllocator();
}

void LxTermHeapAllocator()
{
	g_lxHeap = NULL;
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
	: m_data(g_lxEmptyStr), m_length(0), m_reserved(0)
{
}

LxString::~LxString()
{
	if (m_data != g_lxEmptyStr)
		LxFree(m_data);
	m_data = (char *)-1;
	m_length = (SceSize)-1;
}

LxString &LxString::operator=(const LxString &other)
{
	if (this != &other) {
		if (m_data != g_lxEmptyStr)
			LxFree(m_data);
		if (other.m_length != 0) {
			char *buf = (char *)LxMalloc(other.m_length + 1);

			if (buf != NULL) {
				m_data = buf;
				m_length = other.m_length;
				sce_paf_memcpy(buf, other.m_data, other.m_length + 1);
				return *this;
			}
		}
		m_data = g_lxEmptyStr;
		m_length = 0;
	}
	return *this;
}

LxString &LxString::Assign(const char *str, SceSize len)
{
	if (m_data == str)
		return *this;
	if (m_data != g_lxEmptyStr)
		LxFree(m_data);
	if (str != NULL && len > 0 && *str != '\0') {
		char *buf = (char *)LxMalloc(len + 1);

		if (buf != NULL) {
			sce_paf_memcpy(buf, str, len);
			buf[len] = '\0';
			m_data = buf;
			m_length = len;
			return *this;
		}
	}
	m_data = g_lxEmptyStr;
	m_length = 0;
	return *this;
}

LxString &LxString::Erase(SceSize pos, SceSize count)
{
	if (pos > m_length)
		pos = m_length;
	if (count > m_length - pos)
		count = m_length - pos;
	SceSize newLen = m_length - count;
	char *buf = (char *)LxMalloc(newLen + 1);

	if (buf != NULL) {
		SceSize tailLen = m_length - pos - count;

		if (pos > 0)
			sce_paf_memcpy(buf, m_data, pos);
		if (tailLen > 0)
			sce_paf_memcpy(buf + pos, m_data + pos + count, tailLen);
		buf[newLen] = '\0';
		if (m_data != g_lxEmptyStr)
			LxFree(m_data);
		m_data = buf;
		m_length = newLen;
	}
	return *this;
}

LxString &LxString::Replace(SceSize pos, SceSize count, const char *str, SceSize offset,
			    SceSize len)
{
	if (pos > m_length)
		return *this;
	if (pos < m_length) {
		if (count >= m_length - pos)
			count = m_length - pos;
		SceSize newLen = len + m_length - count;
		SceSize tailLen = m_length - (pos + count);
		char *buf = (char *)LxMalloc(newLen + 1);

		if (buf != NULL) {
			sce_paf_memcpy(buf, m_data, pos);
			sce_paf_memcpy(buf + pos, str + offset, len);
			if (tailLen != 0)
				sce_paf_memcpy(buf + pos + len, m_data + pos + count, tailLen);
			buf[newLen] = '\0';
			if (m_data != g_lxEmptyStr)
				LxFree(m_data);
			m_data = buf;
			m_length = newLen;
		}
	}
	return *this;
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
LxWString &LxWString::Assign(const wchar_t *str, SceSize len)
{
	if (m_data == str)
		return *this;
	if (m_data != g_lxEmptyWStr)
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
	m_data = g_lxEmptyWStr;
	m_length = 0;
	return *this;
}

LxWString LxWString::Substr(SceSize pos, SceSize count) const
{
	if (pos >= m_length)
		return LxWString();
	SceSize avail = m_length - pos;

	if (count == (SceSize)-1 || pos + count > m_length)
		count = avail;
	return LxWString(m_data + pos, count);
}

SceSize LxWString::Find(const wchar_t *needle, SceSize pos, SceSize needleLen) const
{
	if (needleLen == 0 && pos <= m_length)
		return pos;
	if (pos < m_length) {
		SceSize remain = m_length - pos;

		if (needleLen <= remain) {
			const wchar_t *cur = m_data + pos;

			while (remain != 0) {
				const wchar_t *hit = sce_paf_wcschr(cur, needle[0]);

				if (hit == NULL)
					break;
				if (sce_paf_wcsncmp(hit, needle, needleLen) == 0)
					return (SceSize)(hit - m_data);
				remain -= (SceSize)(hit - cur) + 1;
				cur = hit + 1;
			}
		}
	}
	return (SceSize)-1;
}

/* LxNode */
__attribute__((noinline)) LxNode::LxNode(LxNode *parent, int tag)
	: m_tag(tag), m_parent(NULL), m_children(), m_reserved(0), m_active(0)
{
	if (parent != NULL)
		parent->InsertChild(this, 0x7FFFFFFF);
}

__attribute__((noinline)) LxNode::~LxNode()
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

/* LxTimeoutAbortCondition */
LxTimeoutAbortCondition::LxTimeoutAbortCondition(LxAbortCondition *inner, SceInt64 timeoutUs)
	: m_inner(inner), m_deadline(LxGetProcessTime() + (SceUInt64)timeoutUs)
{
}

LxTimeoutAbortCondition::~LxTimeoutAbortCondition()
{
}

int LxTimeoutAbortCondition::IsReady()
{
	if (LxGetProcessTime() >= m_deadline)
		return (m_inner != NULL) ? m_inner->IsReady() : 0;
	return 0;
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

	if (self->m_condition->IsReady() != 0) {
		if (self->m_oneShot)
			common::MainThreadCallList::Unregister(OnMainThreadUpdate, self);
		self->m_callback(self->m_userData);
	}
}

/* LxRegistry */
LxRegistry::~LxRegistry()
{
}

void LxRegistry::Load()
{
}

int LxRegistry::Save()
{
	return 0;
}

int LxRegistry::SetValue(int keyId, const char *value)
{
	m_mutex.Lock();
	if (m_cache.m_type != LxVariant::TYPE_MAP)
		m_cache.SetType(LxVariant::TYPE_MAP);
	LxString key = LxIntToString(keyId);
	LxString val(value);

	(*m_cache.m_value.mapVal)[key].SetString(val);
	int ret = Save();

	m_mutex.Unlock();
	return ret;
}

LxString LxRegistry::GetValue(int keyId, bool *foundOut)
{
	m_mutex.Lock();
	if (m_cache.m_type == LxVariant::TYPE_MAP && m_cache.m_value.mapVal != NULL) {
		LxString key = LxIntToString(keyId);
		map<LxString, LxVariant>::iterator it = m_cache.m_value.mapVal->find(key);

		if (it != m_cache.m_value.mapVal->end()) {
			if (foundOut != NULL)
				*foundOut = true;
			LxString result = (it->second.m_type == LxVariant::TYPE_STRING &&
					   it->second.m_value.strVal != NULL)
						  ? *it->second.m_value.strVal
						  : g_lxEmptyStringObj;

			m_mutex.Unlock();
			return result;
		}
	}
	if (foundOut != NULL)
		*foundOut = false;
	LxString empty(g_lxEmptyStringObj);

	m_mutex.Unlock();
	return empty;
}

int LxRegMgrRegistry::SetValue(int keyId, const char *value)
{
	for (int i = 0; s_regKeyTable[i].regParamId != 0; ++i) {
		if (s_regKeyTable[i].keyId == keyId)
			return sceRegMgrSystemParamSetStr(s_regKeyTable[i].regParamId, value, 64);
	}
	return 0;
}

LxString LxRegMgrRegistry::GetValue(int keyId, bool *foundOut)
{
	(void)foundOut;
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

void LxRegistry::Init()
{
	s_lxRegistry = new LxRegMgrRegistry();
}

void LxRegistry::Term()
{
	if (s_lxRegistry != NULL) {
		delete s_lxRegistry;
		s_lxRegistry = NULL;
	}
}

int LxRegistry::SetParamString(int keyId, const char *value)
{
	for (int i = 0; s_regKeyTable[i].regParamId != 0; ++i) {
		if (s_regKeyTable[i].keyId == keyId)
			return sceRegMgrSystemParamSetStr(s_regKeyTable[i].regParamId, value, 64);
	}
	return 0;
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

LxString LxUrlEncode(const char *src)
{
	static const char hexDigits[] = "0123456789ABCDEF";
	LxBuffer buf;
	SceSize used = 0;

	buf.Resize(256);
	if (src != NULL) {
		for (const unsigned char *p = (const unsigned char *)src; *p != 0; ++p) {
			unsigned char ch = *p;

			if (IsUrlUnreserved(ch)) {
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

void LxSleepMs(int ms)
{
	thread::Sleep(ms);
}

void LxSleepAbortable(int ms, LxAbortCondition *abortCond)
{
	SceUInt64 deadline = LxGetProcessTime() + 1000ULL * (SceUInt64)ms;

	while (abortCond->IsReady() == 0) {
		if (LxGetProcessTime() >= deadline)
			break;
		thread::Sleep(1);
	}
}

__attribute__((noinline)) LxString LxIntToString(int value)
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

LxString LxFloatToString(float value)
{
	char buf[32];

	sce_paf_snprintf(buf, sizeof(buf), "%f", (double)value);
	return LxString(buf, sce_paf_strlen(buf));
}

void LxUtf8ToWString(LxWString &dst, const LxString &src)
{
	wstring wide;

	common::Utf8ToUtf16(src.CStr(), &wide, 0);
	dst.Assign(wide.c_str(), wide.size());
}

void LxWStringToUtf8(LxString &dst, const LxWString &src)
{
	string utf8;

	common::Utf16ToUtf8(src.CStr(), &utf8);
	dst.Assign(utf8.c_str(), utf8.size());
}

void LxUtf8ToPafWString(wstring &dst, const LxString &src)
{
	common::Utf8ToUtf16(src.CStr(), &dst, 0);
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
