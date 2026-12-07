/*
 * DTCPIP-SW OSAL C++ implementation: SwString, SwNetAddress, SwListBase,
 * SwMutex, SwCondition, SwSocket hierarchy, SwThread, and utilities.
 */

#include "sw_osal_cpp.h"

#include <rtc.h>
#include <stdio.h>
#include <string.h>

/* ---- SwStringBuf ---- */

SwStringBuf::SwStringBuf(const char *src, size_t len)
	: m_capacity(0), m_length(0)
{
	m_heap = NULL;
	init(len, src, len);
}

SwStringBuf::SwStringBuf(size_t cap, const char *src, size_t len)
	: m_capacity(0), m_length(0)
{
	m_heap = NULL;
	init(cap, src, len);
}

int SwStringBuf::init(size_t cap, const char *src, size_t len)
{
	m_length = len;
	if (cap > 15) {
		m_capacity = cap;
		m_heap = new (std::nothrow) char[m_capacity + 1];
		if (!m_heap)
			return 0;
		if (src && m_length > 0)
			memcpy(m_heap, src, m_length);
		m_heap[m_length] = '\0';
		return 0;
	}
	if (src && m_length > 0)
		memcpy(m_inline, src, m_length);
	m_inline[m_length] = '\0';
	m_capacity = 15;
	return 15;
}

SwStringBuf::~SwStringBuf()
{
	if (!isInline())
		delete[] m_heap;
}

SwStringBuf *SwStringBuf::clone() const
{
	return new (std::nothrow) SwStringBuf(m_capacity, data(), m_length);
}

int SwStringBuf::assign(const char *src, size_t len)
{
	m_length = len;
	if (isInline() && m_length <= 15) {
		if (src && m_length > 0)
			memcpy(m_inline, src, m_length);
		m_inline[m_length] = '\0';
		return 0;
	}
	if (m_length > m_capacity) {
		if (!isInline())
			delete[] m_heap;
		m_capacity = m_length;
		m_heap = new (std::nothrow) char[m_capacity + 1];
	}
	if (!m_heap)
		return 0;
	if (src && m_length > 0)
		memcpy(m_heap, src, m_length);
	m_heap[m_length] = '\0';
	return 0;
}

/* ---- SwString ---- */

SwString::SwString()
	: m_buf(NULL), m_error(0)
{
	m_reserved[0] = 0;
	m_reserved[1] = 0;
	m_reserved[2] = 0;
	initFrom("", 0);
}

SwString::SwString(const char *src)
	: m_buf(NULL), m_error(0)
{
	m_reserved[0] = 0;
	m_reserved[1] = 0;
	m_reserved[2] = 0;
	size_t len = src ? strlen(src) : 0;
	initFrom(src, len);
}

SwString::SwString(const char *src, size_t len)
	: m_buf(NULL), m_error(0)
{
	m_reserved[0] = 0;
	m_reserved[1] = 0;
	m_reserved[2] = 0;
	initFrom(src, len);
}

SwString::SwString(const SwString &other)
	: m_buf(NULL), m_error(0)
{
	if (other.m_buf)
		m_buf = other.m_buf->clone();
}

SwString::~SwString()
{
	delete m_buf;
	m_buf = NULL;
}

int SwString::initFrom(const char *src, size_t len)
{
	if (!src) {
		m_buf = NULL;
		return 0;
	}
	m_buf = new (std::nothrow) SwStringBuf(src, len);
	if (!m_buf || (!m_buf->isInline() && m_buf->data() == NULL)) {
		delete m_buf;
		m_buf = NULL;
		m_error = 1;
		return 0;
	}
	return 1;
}

int SwString::initFromCopy(SwString *self, const char *src, size_t len)
{
	if (!src) {
		self->m_buf = NULL;
		return 0;
	}
	self->m_buf = new (std::nothrow) SwStringBuf(src, len);
	if (!self->m_buf || (!self->m_buf->isInline() && self->m_buf->data() == NULL)) {
		delete self->m_buf;
		self->m_buf = NULL;
		self->m_error = 1;
		return 0;
	}
	return 1;
}

int SwString::assignCStrCopy(SwString *self, const char *src)
{
	const char *data = src;
	size_t len = 0;

	if (src != NULL)
		len = strlen(src);
	return self->initFrom(data, len);
}

extern "C" size_t swStringLengthCopy(const SwString *self)
{
	return self->length();
}

bool SwString::hasBuf() const
{
	return m_buf != NULL;
}

const char *SwString::c_str() const
{
	if (!m_buf)
		return NULL;
	return m_buf->data();
}

size_t SwString::length() const
{
	if (!m_buf)
		return 0;
	return m_buf->length();
}

bool SwString::empty() const
{
	if (!m_buf)
		return true;
	return m_buf->length() == 0;
}

SwString &SwString::operator=(const SwString &other)
{
	if (this != &other && m_buf != other.m_buf) {
		delete m_buf;
		m_buf = other.m_buf ? other.m_buf->clone() : NULL;
	}
	return *this;
}

SwString &SwString::operator=(const char *src)
{
	assign(src);
	return *this;
}

int SwString::assign(const SwString &other)
{
	if (this == &other)
		return 0;
	return assign(other.c_str(), other.length());
}

int SwString::assign(const char *src)
{
	if (!src)
		return assign("", 0);
	return assign(src, strlen(src));
}

int SwString::assign(const char *src, size_t len)
{
	if (!src) {
		delete m_buf;
		m_buf = NULL;
		return 0;
	}
	if (!m_buf)
		return initFrom(src, len) ? 0 : 1;
	m_buf->assign(src, len);
	return 0;
}

int SwString::append(const SwString &other)
{
	if (other.empty())
		return 0;
	return append(other.c_str(), other.length());
}

int SwString::append(const char *src)
{
	if (!src)
		return 0;
	return append(src, strlen(src));
}

int SwString::append(const char *src, size_t len)
{
	if (!src || len == 0)
		return 0;
	size_t oldLen = length();
	size_t newLen = oldLen + len;
	SwScopedArray<char> tmp(newLen + 1);
	if (!tmp.get()) {
		m_error = 1;
		return 1;
	}
	if (oldLen > 0)
		memcpy(tmp.get(), c_str(), oldLen);
	memcpy(tmp.get() + oldLen, src, len);
	tmp.get()[newLen] = '\0';
	return assign(tmp.get(), newLen);
}

int SwString::append(char ch)
{
	return append(&ch, 1);
}

int SwString::erase(size_t pos, size_t count)
{
	size_t curLen = length();
	if (pos >= curLen || count == 0)
		return 0;
	if (count > curLen - pos)
		count = curLen - pos;
	size_t newLen = curLen - count;
	SwScopedArray<char> tmp(newLen + 1);
	if (!tmp.get()) {
		m_error = 1;
		return 1;
	}
	if (pos > 0)
		memcpy(tmp.get(), c_str(), pos);
	if (pos + count < curLen)
		memcpy(tmp.get() + pos, c_str() + pos + count, curLen - (pos + count));
	tmp.get()[newLen] = '\0';
	return assign(tmp.get(), newLen);
}

int SwString::replace(size_t pos, size_t count, const char *src)
{
	size_t curLen = length();
	size_t repLen = src ? strlen(src) : 0;
	if (pos > curLen)
		return 1;
	if (count > curLen - pos)
		count = curLen - pos;
	size_t newLen = curLen - count + repLen;
	SwScopedArray<char> tmp(newLen + 1);
	if (!tmp.get()) {
		m_error = 1;
		return 1;
	}
	if (pos > 0)
		memcpy(tmp.get(), c_str(), pos);
	if (repLen > 0)
		memcpy(tmp.get() + pos, src, repLen);
	if (pos + count < curLen)
		memcpy(tmp.get() + pos + repLen, c_str() + pos + count,
		       curLen - (pos + count));
	tmp.get()[newLen] = '\0';
	return assign(tmp.get(), newLen);
}

SwString SwString::substr(size_t pos, size_t count) const
{
	size_t curLen = length();
	if (pos >= curLen)
		return SwString("");
	if (count > curLen - pos)
		count = curLen - pos;
	return SwString(c_str() + pos, count);
}

char &SwString::at(size_t pos)
{
	static char s_dummy = '\0';
	if (!m_buf || pos >= m_buf->length())
		return s_dummy;
	return m_buf->mutableData()[pos];
}

char SwString::at(size_t pos) const
{
	if (!m_buf || pos >= m_buf->length())
		return '\0';
	return m_buf->data()[pos];
}

int SwString::find(const char *needle, size_t startPos) const
{
	if (!needle || !m_buf)
		return -1;
	size_t len = m_buf->length();
	if (startPos > len)
		return -1;
	const char *found = strstr(m_buf->data() + startPos, needle);
	if (!found)
		return -1;
	return (int)(found - m_buf->data());
}

/* locate a character from startPos */
int swStringFindCharCopy(const SwString *self, char ch, size_t startPos)
{
	char needle[2];

	needle[0] = ch;
	needle[1] = '\0';
	return self->find(needle, startPos);
}

/* src[pos : pos + count], count -1 keeps the tail */
SwString swStringSubstrCopy(const SwString &src, int pos, int count)
{
	SwString out(src);

	out.append("");
	if (count != -1)
		out.erase(pos + count, -1);
	out.erase(0, pos);
	return out;
}

/* replace [pos, pos+len) with src[subpos : subpos+sublen) */
SwString *swStringReplaceRangeCopy(SwString *self, int pos, int len,
				   const SwString &src, int subpos, int sublen)
{
	SwString head(swStringSubstrCopy(*self, 0, pos));
	SwString tail(swStringSubstrCopy(*self, pos + len,
					(int)self->length() - (pos + len)));
	SwString mid(swStringSubstrCopy(src, subpos, sublen));

	head.append(mid);
	head.append(tail);
	*self = head;
	return self;
}

/* insert src before pos */
SwString *swStringInsertCopy(SwString *self, int pos, const SwString &src)
{
	SwString head(swStringSubstrCopy(*self, 0, pos));
	SwString tail(swStringSubstrCopy(*self, pos, (int)self->length() - pos));

	head.append(src);
	head.append(tail);
	*self = head;
	return self;
}

/* find needle at or before pos */
int swStringFindStringCopy(const SwString *self, const SwString &needle, int pos)
{
	int result = -1;

	if ((size_t)pos >= self->length() || pos == -1)
		pos = (int)self->length();
	if (needle.empty()) {
		result = (int)self->length();
		if ((int)self->length() != pos)
			result = pos;
	} else if (self->empty()) {
		result = -1;
	} else {
		int start = pos;

		while (start != -1 && result == -1) {
			result = self->find(needle.c_str(), start);
			if (result != -1 && pos < result)
				result = -1;
			--start;
		}
	}
	return result;
}

int SwString::findChar(char ch, size_t startPos) const
{
	if (!m_buf)
		return -1;
	size_t len = m_buf->length();
	if (startPos > len)
		return -1;
	const char *data = m_buf->data();
	for (size_t i = startPos; i < len; ++i) {
		if (data[i] == ch)
			return (int)i;
	}
	return -1;
}

int SwString::compare(const SwString &other) const
{
	const char *lhs = c_str();
	const char *rhs = other.c_str();
	if (!lhs)
		lhs = "";
	if (!rhs)
		rhs = "";
	return strcmp(lhs, rhs);
}

int SwString::compare(const char *other) const
{
	const char *lhs = c_str();
	if (!lhs)
		lhs = "";
	if (!other)
		other = "";
	return strcmp(lhs, other);
}

void SwString::clear()
{
	assign("", 0);
}

/* ---- SwNetAddress ---- */

SwNetAddress::SwNetAddress()
	: m_host(), m_port(0)
{
}

SwNetAddress::~SwNetAddress()
{
}

/* out-of-line copy-construction thunk for SwNetAddress */
struct SwNetAddressCtorThunk {
	SwNetAddress address;
	SwNetAddressCtorThunk(const SwNetAddress &other);
};

SwNetAddressCtorThunk::SwNetAddressCtorThunk(const SwNetAddress &other)
	: address(other)
{
}

/* destructor thunks */
struct SwListBaseDtorThunk {
	SwListBase list;
	~SwListBaseDtorThunk();
};
SwListBaseDtorThunk::~SwListBaseDtorThunk() {}

struct SwListIteratorDtorThunk {
	SwListIterator iter;
	~SwListIteratorDtorThunk();
};
SwListIteratorDtorThunk::~SwListIteratorDtorThunk() {}

/* three-pointer holder with a virtual destructor (vtable 0x8109CED8) */
class SwTripleHolder {
public:
	SwTripleHolder();
	explicit SwTripleHolder(void *arg);
	virtual ~SwTripleHolder();

private:
	void *m_first;
	void *m_second;
	void *m_third;
};

SwTripleHolder::SwTripleHolder()
	: m_first(NULL), m_second(NULL)
{
}

struct SwPointerSource {
	void *value;
};

SwTripleHolder::SwTripleHolder(void *arg)
	: m_first(NULL), m_second(NULL),
	  m_third(static_cast<SwPointerSource *>(arg)->value)
{
}

SwTripleHolder::~SwTripleHolder()
{
}

SwListNode *SwListIterator::nodeCopy() const
{
	return m_node;
}

SwListIterator::SwListIterator(const SwListIterator &other) : m_node(other.m_node)
{
}

SwListIterator::SwListIterator() : m_node(NULL)
{
}

struct SwMutexDtorThunk {
	SwMutex mutex;
	~SwMutexDtorThunk();
};
SwMutexDtorThunk::~SwMutexDtorThunk() {}

struct SwStringCtorThunk {
	SwString text;
	SwStringCtorThunk();
};
SwStringCtorThunk::SwStringCtorThunk() {}

/* base-object construction thunks */
struct SwListBaseThunk {
	SwListBase list;
	SwListBaseThunk();
};
SwListBaseThunk::SwListBaseThunk() {}

struct SwMutexThunk {
	SwMutex mutex;
	SwMutexThunk();
};
SwMutexThunk::SwMutexThunk() {}


struct SwListIteratorThunk {
	SwListIterator iter;
	explicit SwListIteratorThunk(SwListNode *node);
};

SwListIteratorThunk::SwListIteratorThunk(SwListNode *node) : iter(node)
{
}

struct SwStringBufThunk {
	SwStringBuf buf;
	SwStringBufThunk(size_t cap, const char *src, size_t len);
};

SwStringBufThunk::SwStringBufThunk(size_t cap, const char *src, size_t len)
	: buf(cap, src, len)
{
}

struct SwStringBufBaseThunk {
	SwStringBuf buf;
	SwStringBufBaseThunk(size_t cap, const char *src, size_t len);
};
SwStringBufBaseThunk::SwStringBufBaseThunk(size_t cap, const char *src, size_t len)
	: buf(cap, src, len)
{
}

struct SwConditionThunk {
	SwCondition cond;
	explicit SwConditionThunk(SceKernelLwMutexWork *mutex);
};

SwConditionThunk::SwConditionThunk(SceKernelLwMutexWork *mutex) : cond(mutex)
{
}

extern "C" SwString *swStringAssignCopy(SwString *dest, const SwString *src)
{
	*dest = *src;
	return dest;
}

SwNetAddress &SwNetAddress::operator=(const SwNetAddress &other)
{
	swStringAssignCopy(&m_host, &other.m_host);
	m_port = other.m_port;
	return *this;
}

int SwNetAddress::set(const SwString &host, uint16_t port)
{
	if (host.empty() || port == 0)
		return 5;
	m_host.assign(host);
	m_port = port;
	return 0;
}

int SwNetAddress::get(SwString &outHost, uint16_t &outPort) const
{
	outHost.assign(m_host);
	outPort = m_port;
	return 0;
}

void SwNetAddress::toString(SwString &out) const
{
	char portBuf[8];
	out.assign(m_host);
	out.append(":");
	memset(portBuf, 0, sizeof(portBuf));
	snprintf(portBuf, 6, "%hu", m_port);
	out.append(portBuf);
}

bool SwNetAddress::isAnyHost() const
{
	return m_host.compare("0.0.0.0") == 0;
}

/* ---- C bridge exports used by DTCPIP-MW ---- */

extern "C" int SwMwUriInit(void *uri, const char *text)
{
	SwString tmp(text);
	memcpy(uri, &tmp, sizeof(SwString));
	tmp.detachBuf();
	return 0;
}

extern "C" int SwMwUriDone(void *uri)
{
	reinterpret_cast<SwString *>(uri)->~SwString();
	return 0;
}

extern "C" const char *SwMwUriTextGet(const void *text)
{
	return reinterpret_cast<const SwString *>(text)->c_str();
}

extern "C" unsigned int swStringLessCopy(const SwString *self, const char *other)
{
	if (!self->hasBuf() || other == NULL)
		return 0;
	return (unsigned int)strcmp(SwMwUriTextGet(self), other) >> 31;
}

extern "C" unsigned int swCStrLessCopy(const char *other, const SwString *self)
{
	if (other == NULL || !self->hasBuf())
		return 0;
	return (unsigned int)strcmp(other, SwMwUriTextGet(self)) >> 31;
}

extern "C" unsigned int swStringGreaterCopy(const SwString *self, const char *other)
{
	int cmp;

	if (!self->hasBuf() || other == NULL)
		return 0;
	cmp = strcmp(SwMwUriTextGet(self), other);
	return (unsigned int)((cmp >> 31) - cmp) >> 31;
}

extern "C" unsigned int swCStrGreaterCopy(const char *other, const SwString *self)
{
	int cmp;

	if (other == NULL || !self->hasBuf())
		return 0;
	cmp = strcmp(other, SwMwUriTextGet(self));
	return (unsigned int)((cmp >> 31) - cmp) >> 31;
}

extern "C" int SwMwUriSet(void *uri, const void *text, unsigned short port)
{
	return reinterpret_cast<SwNetAddress *>(uri)->set(
		*reinterpret_cast<const SwString *>(text), port);
}

extern "C" int SwMwUriFormatText(void *outText, const void *uri)
{
	SwString tmp;
	reinterpret_cast<const SwNetAddress *>(uri)->toString(tmp);
	memcpy(outText, &tmp, sizeof(SwString));
	tmp.detachBuf();
	return 0;
}

extern "C" int SwMwUriIsSet(const void *uri)
{
	return reinterpret_cast<const SwNetAddress *>(uri)->isValid() ? 1 : 0;
}

/* text member at +4 of a URI-like object */
struct SwStringMemberView {
	unsigned char gap[4];
	SwString text;
};

struct SwUriTextView {
	void *vptr;
	void *buf;
};

static __attribute__((always_inline)) int swUriHasText(const void *self)
{
	const struct SwUriTextView *view = (const struct SwUriTextView *)self;

	return view->buf != NULL;
}

static __attribute__((always_inline)) const char *swUriText(const void *self)
{
	return SwMwUriTextGet(self);
}

extern "C" int swUriEqCStr(const void *self, const char *other)
{
	if (other == NULL && !swUriHasText(self))
		return 1;
	if (other == NULL || !swUriHasText(self))
		return 0;
	return strcmp(swUriText(self), other) == 0;
}

extern "C" int swCStrEqUri(const char *self, const void *uri)
{
	if (self == NULL && !swUriHasText(uri))
		return 1;
	if (self == NULL || !swUriHasText(uri))
		return 0;
	return strcmp(self, swUriText(uri)) == 0;
}

extern "C" int swUriNeCStr(const void *self, const char *other)
{
	if (other == NULL && !swUriHasText(self))
		return 0;
	if (other == NULL || !swUriHasText(self))
		return 1;
	return strcmp(swUriText(self), other) != 0;
}

extern "C" int swCStrNeUri(const char *self, const void *uri)
{
	if (self == NULL && !swUriHasText(uri))
		return 0;
	if (self == NULL || !swUriHasText(uri))
		return 1;
	return strcmp(self, swUriText(uri)) != 0;
}

extern "C" int swUriLtUri(const void *self, const void *other)
{
	if (!swUriHasText(self) || !swUriHasText(other))
		return 0;
	return strcmp(swUriText(self), swUriText(other)) < 0;
}

extern "C" int swUriLeUri(const void *self, const void *other)
{
	int cmp;

	if (!swUriHasText(self) && !swUriHasText(other))
		return 1;
	if (!swUriHasText(self) || !swUriHasText(other))
		return 0;
	cmp = strcmp(swUriText(self), swUriText(other));
	return (cmp | (cmp - 1)) >> 31;
}

extern "C" int swUriGtUri(const void *self, const void *other)
{
	int cmp;

	if (!swUriHasText(self) || !swUriHasText(other))
		return 0;
	cmp = strcmp(swUriText(self), swUriText(other));
	return ((cmp >> 31) - cmp) >> 31;
}

extern "C" int swUriGeUri(const void *self, const void *other)
{
	if (!swUriHasText(self) && !swUriHasText(other))
		return 1;
	if (!swUriHasText(self) || !swUriHasText(other))
		return 0;
	return strcmp(swUriText(self), swUriText(other)) >= 0;
}

extern "C" int swUriLeCStr(const void *self, const char *other)
{
	int cmp;

	if (other == NULL && !swUriHasText(self))
		return 1;
	if (other == NULL || !swUriHasText(self))
		return 0;
	cmp = strcmp(swUriText(self), other);
	return (cmp | (cmp - 1)) >> 31;
}

extern "C" int swCStrLeUri(const char *self, const void *uri)
{
	int cmp;

	if (self == NULL && !swUriHasText(uri))
		return 1;
	if (self == NULL || !swUriHasText(uri))
		return 0;
	cmp = strcmp(self, swUriText(uri));
	return (cmp | (cmp - 1)) >> 31;
}

extern "C" int swUriGeCStr(const void *self, const char *other)
{
	if (other == NULL && !swUriHasText(self))
		return 1;
	if (other == NULL || !swUriHasText(self))
		return 0;
	return strcmp(swUriText(self), other) >= 0;
}

extern "C" int swCStrGeUri(const char *self, const void *uri)
{
	if (self == NULL && !swUriHasText(uri))
		return 1;
	if (self == NULL || !swUriHasText(uri))
		return 0;
	return strcmp(self, swUriText(uri)) >= 0;
}

extern "C" int swStringMemberSet(void *self, const SwString *src)
{
	struct SwStringMemberView *view = (struct SwStringMemberView *)self;

	if (src->empty())
		return 5;
	swStringAssignCopy(&view->text, src);
	return 0;
}

extern "C" int swStringMemberGet(void *self, SwString *out)
{
	struct SwStringMemberView *view = (struct SwStringMemberView *)self;

	swStringAssignCopy(out, &view->text);
	return 0;
}

/* ---- SwListBase ---- */

extern "C" int swLinkSelfCopy(void *reserved, void *node);
extern "C" void *swLinkSwapCopy(void *reserved, void *node);

extern "C" SwListNode *swListAllocNodeCopy(void *owner)
{
	SwListNode *node = new (std::nothrow) SwListNode;

	(void)owner;
	if (node != NULL) {
		node->vptr = NULL;
		node->next = NULL;
		node->prev = NULL;
	}
	return node;
}

extern "C" int swListDestroyNodeCopy(void *owner, SwListNode *node, int flag)
{
	(void)owner;
	(void)flag;
	delete node;
	return 0;
}

SwListBase::SwListBase()
	: m_sentinel(NULL)
{
	m_sentinel = swListAllocNodeCopy(this);
	swLinkSelfCopy(this, m_sentinel);
}

SwListBase::SwListBase(size_t count, uintptr_t value) : m_sentinel(NULL)
{
	m_sentinel = swListAllocNodeCopy(this);
	swLinkSelfCopy(this, m_sentinel);
	SwListIterator endIt = end();

	insertFill(endIt, count, value);
}

SwListBase::SwListBase(size_t count) : m_sentinel(NULL)
{
	m_sentinel = swListAllocNodeCopy(this);
	swLinkSelfCopy(this, m_sentinel);
	for (size_t i = 0; i < count; ++i)
		pushBack(0);
}

SwListBase::SwListBase(const SwListBase &other) : m_sentinel(NULL)
{
	m_sentinel = swListAllocNodeCopy(this);
	swLinkSelfCopy(this, m_sentinel);
	*this = other;
}

SwListBase &SwListBase::operator=(const SwListBase &other)
{
	if (this == &other)
		return *this;
	clear();
	for (SwListNode *node = other.m_sentinel->next; node != other.m_sentinel;
	     node = node->next)
		pushBack(node->value);
	return *this;
}

SwListBase::SwListBase(const SwListIterator &first, const SwListIterator &last)
	: m_sentinel(NULL)
{
	m_sentinel = swListAllocNodeCopy(this);
	swLinkSelfCopy(this, m_sentinel);
	SwListIterator endIt = end();
	SwListIterator firstCopy(first);
	SwListIterator lastCopy(last);

	insertRange(endIt, firstCopy, lastCopy);
}

SwListBase::~SwListBase()
{
	clear();
	swListDestroyNodeCopy(this, m_sentinel, 1);
	m_sentinel = NULL;
}

bool SwListBase::empty() const
{
	return m_sentinel->next == m_sentinel;
}

size_t SwListBase::size() const
{
	if (!m_sentinel)
		return 0;
	size_t n = 0;
	for (SwListNode *p = m_sentinel->next; p != m_sentinel; p = p->next)
		++n;
	return n;
}

uintptr_t &SwListBase::back()
{
	return m_sentinel->prev->value;
}

SwListIterator SwListBase::begin()
{
	return SwListIterator(m_sentinel->next);
}

SwListIterator SwListBase::end()
{
	return SwListIterator(m_sentinel);
}

int SwListBase::pushFront(const uintptr_t &val)
{
	SwListNode *node = swListAllocNodeCopy(this);
	SwListNode *sentinel;
	SwListNode *first;

	node->value = val;
	sentinel = m_sentinel;
	first = sentinel->next;
	node->prev = sentinel;
	node->next = first;
	sentinel->next = node;
	first->prev = node;
	return 0;
}

int SwListBase::pushBack(const uintptr_t &val)
{
	SwListNode *node = swListAllocNodeCopy(this);
	SwListNode *last;
	SwListNode *sentinel;

	node->value = val;
	last = m_sentinel->prev;
	sentinel = m_sentinel;
	node->prev = last;
	node->next = sentinel;
	last->next = node;
	sentinel->prev = node;
	return 0;
}

int SwListBase::popFront()
{
	SwListNode *first = m_sentinel->next;
	SwListNode *next = first->next;

	next->prev = m_sentinel;
	m_sentinel->next = next;
	swListDestroyNodeCopy(this, first, 0);
	return 0;
}

int SwListBase::popBack()
{
	SwListNode *last = m_sentinel->prev;
	SwListNode *prev = m_sentinel->prev->prev;
	SwListNode *sentinel = m_sentinel;

	prev->next = sentinel;
	sentinel->prev = prev;
	swListDestroyNodeCopy(this, last, 0);
	last = NULL;
	return 0;
}

SwListIterator SwListBase::insert(const SwListIterator &pos,
				  const uintptr_t &value)
{
	SwListNode *node = swListAllocNodeCopy(this);
	SwListNode *current;
	SwListNode *prev;

	node->value = value;
	prev = pos.m_node->prev;
	current = pos.m_node;
	node->next = current;
	node->prev = prev;
	prev->next = node;
	current->prev = node;
	SwListIterator result;
	result.m_node = node;
	return result;
}

void SwListBase::insertFill(const SwListIterator &pos, size_t count,
			    const uintptr_t &value)
{
	SwListIterator tmp;

	for (size_t i = 0; i < count; ++i) {
		SwListIterator posCopy(pos);
		SwListIterator inserted = insert(posCopy, value);

		tmp = inserted;
	}
}

void SwListBase::insertRange(const SwListIterator &pos,
			     const SwListIterator &first,
			     const SwListIterator &last)
{
	SwListIterator tmp;
	SwListIterator it(first);

	while (it != last) {
		SwListIterator posCopy(pos);
		SwListIterator valueIt(it);
		SwListIterator inserted = insert(posCopy, *valueIt);

		++it;
		tmp = inserted;
	}
}

SwListIterator SwListBase::erase(SwListIterator &it)
{
	SwListIterator tmp;
	SwListNode *prev = it.m_node->prev;
	SwListNode *next = it.m_node->next;

	prev->next = next;
	next->prev = prev;
	swListDestroyNodeCopy(this, it.m_node, 0);
	it.m_node = NULL;
	return SwListIterator(next);
}

SwListIterator SwListBase::eraseRange(SwListIterator first,
				     const SwListIterator &last)
{
	while (first != last)
		first = erase(first);
	return SwListIterator(last);
}

void SwListBase::splice(const SwListIterator &pos, SwListBase &other)
{
	SwListIterator posCopy(pos);
	SwListIterator first(other.begin());
	SwListIterator last(other.end());

	insertRange(posCopy, first, last);
	other.clear();
}

void SwListBase::splice(const SwListIterator &pos, SwListBase &other,
			const SwListIterator &it)
{
	SwListIterator posCopy(pos);
	SwListIterator itCopy(it);

	insert(posCopy, *itCopy);
	other.erase(itCopy);
}

void SwListBase::splice(const SwListIterator &pos, SwListBase &other,
			const SwListIterator &first, const SwListIterator &last)
{
	insertRange(pos, first, last);
	other.eraseRange(first, last);
}

void SwListBase::remove(const uintptr_t &value)
{
	if (size() < 2)
		return;
	SwListIterator it = begin();

	while (it != end()) {
		if (value == *it) {
			it = erase(it);
		} else {
			++it;
		}
	}
}

void SwListBase::unique()
{
	if (size() < 2)
		return;
	SwListIterator it = begin();
	SwListIterator prev = it;

	++it;
	while (it != end()) {
		if (*it == *prev) {
			erase(it);
			it = begin();
			prev = it;
			++it;
		} else {
			++prev;
			++it;
		}
	}
}

void SwListBase::reverse()
{
	if (size() < 2)
		return;
	SwListIterator it = begin();
	SwListIterator next = it;

	++it;
	while (next != end()) {
		swLinkSwapCopy(this, next.m_node);
		next = it;
		++it;
	}
	SwListIterator last = end();
	swLinkSwapCopy(this, last.m_node);
}

bool SwListBase::less(const SwListBase &other) const
{
	SwListBase *self = const_cast<SwListBase *>(this);
	SwListBase *rhs = const_cast<SwListBase *>(&other);
	SwListIterator a = self->begin();
	SwListIterator ae = self->end();
	SwListIterator b = rhs->begin();
	SwListIterator be = rhs->end();

	while (a != ae && b != be) {
		if (*a < *b)
			return true;
		if (*a > *b)
			return false;
		++a;
		++b;
	}
	return a == ae && b != be;
}

bool SwListBase::equals(const SwListBase &other) const
{
	SwListBase *self = const_cast<SwListBase *>(this);
	SwListBase *rhs = const_cast<SwListBase *>(&other);
	SwListIterator a = self->begin();
	SwListIterator ae = self->end();
	SwListIterator b = rhs->begin();
	SwListIterator be = rhs->end();

	while (a != ae) {
		if (b == be)
			break;
		if (*a != *b)
			break;
		++a;
		++b;
	}
	return a == ae && b == be;
}

bool SwListBase::notEquals(const SwListBase &other) const
{
	return equals(other) == 0;
}

bool SwListBase::greater(const SwListBase &other) const
{
	return less(other) == 0 && notEquals(other) != 0;
}

bool SwListBase::greaterOrEqual(const SwListBase &other) const
{
	return less(other) == 0;
}

bool SwListBase::lessOrEqual(const SwListBase &other) const
{
	return less(other) != 0 || equals(other) != 0;
}

void SwListBase::assign(size_t count, const uintptr_t &value)
{
	clear();
	SwListIterator endIt = end();

	insertFill(endIt, count, value);
}

void SwListBase::assign(const SwListIterator &first, const SwListIterator &last)
{
	clear();
	SwListIterator endIt = end();
	SwListIterator firstCopy(first);
	SwListIterator lastCopy(last);

	insertRange(endIt, firstCopy, lastCopy);
}

void SwListBase::resize(int count, const uintptr_t &value)
{
	int n = (int)size();

	if (count >= 0 && n != count) {
		if (n <= count) {
			SwListIterator endIt = end();

			insertFill(endIt, count - n, value);
		} else {
			for (int i = 0; i < n - count; ++i)
				popBack();
		}
	}
}

void SwListBase::resize(int count)
{
	uintptr_t value = 0;

	resize(count, value);
}

void SwListBase::clear()
{
	SwListNode *cur = m_sentinel->next;

	while (cur != m_sentinel) {
		SwListNode *entry = cur;

		cur = cur->next;
		swListDestroyNodeCopy(this, entry, 0);
		entry = NULL;
	}
	swLinkSelfCopy(this, m_sentinel);
}

/* ---- SwObjectList ---- */

SwObjectList::SwObjectList()
	: m_value(0), m_flagA(0), m_flagB(0), m_word(0), m_flagC(0)
{
}

SwObjectList::SwObjectList(int value)
	: m_value(value), m_flagA(0), m_flagB(0), m_word(0), m_flagC(0)
{
}

SwObjectList::SwObjectList(int value, uint8_t flag)
	: m_value(value), m_flagA(1), m_flagB(flag), m_word(0), m_flagC(1)
{
}

SwObjectList::SwObjectList(int value, uint8_t flag, int word)
	: m_value(value), m_flagA(1), m_flagB(flag), m_word(word), m_flagC(1)
{
}

struct SwObjectVtable {
	void *completeDtor;
	void (*destroy)(void *);
};

struct SwObjectView {
	struct SwObjectVtable *vtable;
};

SwObjectList::~SwObjectList()
{
	for (SwListIterator it = m_list.begin(); it != m_list.end(); ++it) {
		struct SwObjectView *object = (struct SwObjectView *)*it;

		if (object != NULL)
			object->vtable->destroy(object);
	}
	m_list.clear();
}

/* ---- SwMutex & SwCondition ---- */

SwMutex::SwMutex()
	: m_alignPad(0), m_error(0)
{
	memset(&m_work, 0, sizeof(m_work));
	memset(m_reserved, 0, sizeof(m_reserved));
	if (sceKernelCreateLwMutex(&m_work, "sce_sws_mutex", 0x2000u, 0, NULL) < 0)
		m_error = 1;
}

SwMutex::~SwMutex()
{
	sceKernelDeleteLwMutex(&m_work);
}

bool SwMutex::lock()
{
	if (m_error)
		return false;
	if (sceKernelLockLwMutex(&m_work, 1, NULL) != 0) {
		m_error = 1;
		return false;
	}
	return true;
}

bool SwMutex::unlock()
{
	if (m_error)
		return false;
	if (sceKernelUnlockLwMutex(&m_work, 1) != 0) {
		m_error = 1;
		return false;
	}
	return true;
}

/* ---- SwScopedLock ---- */

int SwMutex::createCondition(SwCondition **outCond)
{
	if (!outCond)
		return 5;
	if (m_error)
		return 1;
	SwCondition *cond = new (std::nothrow) SwCondition(&m_work);
	*outCond = cond;
	return cond ? 0 : 2;
}

__attribute__((always_inline)) static uint32_t swElapsedTickMs(uint32_t now, uint32_t start)
{
	if (start > now)
		return now - start - 1;
	return now - start;
}

SwCondition::SwCondition(SceKernelLwMutexWork *extMutex)
	: m_extMutex(extMutex), m_signaled(0), m_destroyed(0)
{
	memset(&m_cond, 0, sizeof(m_cond));
	memset(&m_innerMutex, 0, sizeof(m_innerMutex));
	memset(m_reserved, 0, sizeof(m_reserved));
	if (sceKernelCreateLwMutex(&m_innerMutex, "sce_sws_event_mutex", 0x2000u, 0, NULL) >= 0) {
		if (sceKernelCreateLwCond(&m_cond, "sce_sws_event_cond", 0x2000u,
					  &m_innerMutex, NULL) < 0) {
			sceKernelDeleteLwMutex(&m_innerMutex);
		}
	}
}

SwCondition::~SwCondition()
{
	if (!m_destroyed) {
		while (destroy() == 8) {
			sceKernelLockLwMutex(&m_innerMutex, 1, NULL);
			m_signaled = 1;
			sceKernelSignalLwCond(&m_cond);
			sceKernelUnlockLwMutex(&m_innerMutex, 1);
			swYield();
		}
	}
}

int SwCondition::destroy()
{
	if (m_destroyed == 1)
		return 1;
	sceKernelDeleteLwCond(&m_cond);
	sceKernelDeleteLwMutex(&m_innerMutex);
	m_destroyed = 1;
	return 0;
}

int SwCondition::signal()
{
	if (m_destroyed == 1)
		return 8;
	sceKernelLockLwMutex(&m_innerMutex, 1, NULL);
	m_signaled = 1;
	sceKernelSignalLwCond(&m_cond);
	sceKernelUnlockLwMutex(&m_innerMutex, 1);
	return 0;
}

int SwCondition::wait(int timeoutMs)
{
	if (m_destroyed == 1)
		return 8;

	sceKernelUnlockLwMutex(m_extMutex, 1);

	int ret = 0;
	if (timeoutMs < 0) {
		if (sceKernelLockLwMutex(&m_innerMutex, 1, NULL) < 0) {
			ret = 22;
		} else {
			while (!m_signaled) {
				if (sceKernelWaitLwCond(&m_cond, NULL) < 0) {
					sceKernelUnlockLwMutex(&m_innerMutex, 1);
					ret = 22;
					break;
				}
			}
			if (ret == 0) {
				m_signaled = 0;
				ret = (sceKernelUnlockLwMutex(&m_innerMutex, 1) != 0) ? 22 : 0;
			}
		}
	} else if (timeoutMs == 0) {
		sceKernelLockLwMutex(&m_innerMutex, 1, NULL);
		if (m_signaled) {
			m_signaled = 0;
			ret = 0;
		} else {
			ret = 116;
		}
		sceKernelUnlockLwMutex(&m_innerMutex, 1);
	} else {
		int remain = timeoutMs;
		sceKernelLockLwMutex(&m_innerMutex, 1, NULL);
		if (m_signaled) {
			m_signaled = 0;
			ret = 0;
		} else {
			for (;;) {
				uint32_t tStart = swGetTickMs();
				SceUInt32 us = (SceUInt32)(1000 * remain);
				int wret = sceKernelWaitLwCond(&m_cond, &us);
				uint32_t tEnd = swGetTickMs();
				if (wret == (int)0x80028005) {
					ret = 116;
					break;
				}
				if (wret != 0) {
					ret = wret;
					break;
				}
				if (m_signaled) {
					m_signaled = 0;
					ret = 0;
					break;
				}
				remain -= (int)swElapsedTickMs(tEnd, tStart);
				if (remain <= 0) {
					ret = 0;
					break;
				}
			}
		}
		sceKernelUnlockLwMutex(&m_innerMutex, 1);
	}

	sceKernelLockLwMutex(m_extMutex, 1, NULL);
	if (ret == 0)
		return 0;
	if (ret == 116)
		return 9;
	return 8;
}

/* ---- SwSocket hierarchy ---- */

SwSocket::SwSocket()
	: m_fd(-1), m_epollId(-1), m_ownsFd(1)
{
	m_reserved[0] = 0;
	m_reserved[1] = 0;
	m_reserved[2] = 0;
}

SwSocket::SwSocket(int fd, bool ownsFd)
	: m_fd(fd), m_epollId(-1), m_ownsFd(ownsFd ? 1 : 0)
{
	m_reserved[0] = 0;
	m_reserved[1] = 0;
	m_reserved[2] = 0;
}

SwSocket::~SwSocket()
{
	if (m_fd != -1)
		SwSocket::close();
}

int SwSocket::close()
{
	if (m_ownsFd && m_fd != -1) {
		if (swNetSocketCloseWithEpoll(m_fd, m_epollId) != 0)
			return 211;
	}
	m_fd = -1;
	return 0;
}

bool SwSocket::waitReadable(int timeoutMs, const int *cancelFlag)
{
	if (m_fd == -1)
		return false;
	if (m_epollId >= 0)
		return swNetWaitReadable(m_fd, timeoutMs, m_epollId, cancelFlag) != 0;

	struct SwFdSet rd;
	memset(&rd, 0, sizeof(rd));
	if ((unsigned int)m_fd < 1024u)
		rd.bits[(unsigned int)m_fd >> 5] |= 1u << ((unsigned int)m_fd & 31u);
	if (swNetSelect(m_fd + 1, &rd, NULL, timeoutMs, cancelFlag) == 0 &&
	    (unsigned int)m_fd < 1024u &&
	    (rd.bits[(unsigned int)m_fd >> 5] & (1u << ((unsigned int)m_fd & 31u))) != 0)
		return true;
	return false;
}

bool SwSocket::waitWritable(int timeoutMs, const int *cancelFlag)
{
	if (m_fd == -1)
		return false;
	if (m_epollId >= 0)
		return swNetWaitWritable(m_fd, timeoutMs, m_epollId, cancelFlag) != 0;

	struct SwFdSet wr;
	memset(&wr, 0, sizeof(wr));
	if ((unsigned int)m_fd < 1024u)
		wr.bits[(unsigned int)m_fd >> 5] |= 1u << ((unsigned int)m_fd & 31u);
	if (swNetSelect(m_fd + 1, NULL, &wr, timeoutMs, cancelFlag) == 0 &&
	    (unsigned int)m_fd < 1024u &&
	    (wr.bits[(unsigned int)m_fd >> 5] & (1u << ((unsigned int)m_fd & 31u))) != 0)
		return true;
	return false;
}

int SwSocket::setSendBufferSize(int) { return 0; }
int SwSocket::getSendBufferSize() { return 0; }
int SwSocket::setRecvBufferSize(int) { return 0; }

int SwSocket::getLocalAddressString(SwString &out)
{
	SwNetAddress addr;
	int ret = getLocalAddress(addr);
	if (ret == 0) {
		SwString formatted;
		addr.toString(formatted);
		out.assign(formatted);
	}
	return ret;
}

int SwSocket::getLocalAddress(SwNetAddress &out)
{
	union {
		SceNetSockaddr generic;
		SceNetSockaddrIn in;
	} sa;
	unsigned int len = sizeof(sa.in);
	char ipStr[16];
	if (swNetGetSockName(m_fd, &sa.generic, &len) != 0)
		return 209;
	SwMwNetFormatAddress(SCE_NET_AF_INET, &sa.in.sin_addr, ipStr, sizeof(ipStr));
	SwString host(ipStr);
	return out.set(host, swSwap16(sa.in.sin_port));
}

int SwSocket::getPeerAddressString(SwString &out)
{
	SwNetAddress addr;
	int ret = getPeerAddress(addr);
	if (ret == 0) {
		SwString formatted;
		addr.toString(formatted);
		out.assign(formatted);
	}
	return ret;
}

int SwSocket::getPeerAddress(SwNetAddress &out)
{
	union {
		SceNetSockaddr generic;
		SceNetSockaddrIn in;
	} sa;
	unsigned int len = sizeof(sa.in);
	char ipStr[16];
	if (swNetGetPeerName(m_fd, &sa.generic, &len) != 0)
		return 209;
	SwMwNetFormatAddress(SCE_NET_AF_INET, &sa.in.sin_addr, ipStr, sizeof(ipStr));
	SwString host(ipStr);
	return out.set(host, swSwap16(sa.in.sin_port));
}

bool SwSocket::setIpTtl(uint8_t ttl)
{
	return (m_fd != -1) && (swNetSetIpTtl(m_fd, ttl) == 0);
}

int SwSocket::fd() const
{
	return m_fd;
}

SwTcpSocket::SwTcpSocket() : SwSocket() {}
SwTcpSocket::SwTcpSocket(int fd) : SwSocket(fd, true) {}
SwTcpSocket::~SwTcpSocket() {}

int SwTcpSocket::setKeepAlive() { return 0; }
int SwTcpSocket::getKeepAlive() { return 0; }

int SwTcpSocket::send(const void *buf, unsigned int len)
{
	int sent = 0;
	if (swNetSocketSend(m_fd, buf, len, &sent) != 0)
		return -1;
	return sent;
}

int SwTcpSocket::recv(void *buf, unsigned int len)
{
	int got = 0;
	if (swNetSocketRecv(m_fd, buf, len, &got) != 0)
		return -1;
	return got;
}

bool SwTcpSocket::setNoDelay(uint8_t enable)
{
	return swNetSetTcpNoDelay(m_fd, enable) == 0;
}

int SwTcpClientSocket::open()
{
	if (m_fd != -1)
		return 8;
	if (swNetSocketCreateWithEpoll(&m_fd, SCE_NET_AF_INET, SCE_NET_SOCK_STREAM,
				       &m_epollId) != 0)
		return 200;
	union {
		SceNetSockaddr generic;
		SceNetSockaddrIn in;
	} sa;
	memset(&sa, 0, sizeof(sa));
	sa.in.sin_family = SCE_NET_AF_INET;
	if (swNetSocketBind(m_fd, &sa.generic, sizeof(sa.in), 0) != 0) {
		close();
		return 201;
	}
	return 0;
}

int SwTcpClientSocket::connect(const SwNetAddress &addr, const int *cancelFlag, int timeoutMs)
{
	SwString host;
	uint16_t port = 0;
	addr.get(host, port);

	union {
		SceNetSockaddr generic;
		SceNetSockaddrIn in;
	} sa;
	memset(&sa, 0, sizeof(sa));
	if (SwMwNetParseAddress(SCE_NET_AF_INET, host.c_str(), &sa.in.sin_addr) != 0)
		return 214;
	sa.in.sin_family = SCE_NET_AF_INET;
	sa.in.sin_port = swSwap16(port);
	if (swNetSocketConnectTimeout(m_fd, &sa.generic, sizeof(sa.in),
				      timeoutMs, m_epollId, cancelFlag) != 0)
		return 205;
	return 0;
}

int SwTcpServerSocket::listen(const SwNetAddress &addr, uint8_t flag, int backlog)
{
	if (!addr.isValid())
		return 5;
	if (m_fd != -1)
		return 8;
	if (swNetSocketCreateWithEpoll(&m_fd, SCE_NET_AF_INET, SCE_NET_SOCK_STREAM,
				       &m_epollId) != 0)
		return 200;

	union {
		SceNetSockaddr generic;
		SceNetSockaddrIn in;
	} sa;
	memset(&sa, 0, sizeof(sa));
	if (addr.isAnyHost()) {
		sa.in.sin_family = SCE_NET_AF_INET;
		sa.in.sin_port = swSwap16(addr.port());
	} else {
		SwString host;
		uint16_t port = 0;
		addr.get(host, port);
		(void)flag;
		if (SwMwNetResolveName(host.c_str(), port, SCE_NET_AF_INET, &sa.in) != 0) {
			close();
			return 214;
		}
	}

	int bindErr = swNetSocketBind(m_fd, &sa.generic, sizeof(sa.in), 1);
	if (bindErr != 0) {
		close();
		return (bindErr == 48) ? 202 : 201;
	}
	if (swNetSocketListen(m_fd, backlog) != 0) {
		close();
		return 203;
	}
	return 0;
}

int SwTcpServerSocket::accept(SwTcpSocket **outClient)
{
	if (!outClient)
		return 5;
	if (m_fd == -1)
		return 4;
	union {
		SceNetSockaddr generic;
		SceNetSockaddrIn in;
	} peer;
	unsigned int peerLen = sizeof(peer.in);
	int clientFd = -1;
	if (swNetSocketAccept(m_fd, &peer.generic, &peerLen, &clientFd) != 0)
		return 204;
	SwTcpSocket *sock = new (std::nothrow) SwTcpSocket(clientFd);
	*outClient = sock;
	return sock ? 0 : 2;
}

/* ---- SwThread ---- */

int SwThread::threadMain(void *selfPtr)
{
	SwThread *self = static_cast<SwThread *>(selfPtr);
	if (self) {
		self->m_result = 0;
		self->m_stateMutex.lock();
		self->m_state = 1;
		self->m_stateMutex.unlock();
		self->run();
		self->m_state = 2;
	}
	return 0;
}

SwThread::SwThread(int threadType)
	: m_threadType(threadType), m_state(0), m_reserved(0), m_result(4), m_cond(NULL)
{
}

SwThread::~SwThread()
{
	SwThread::join();
	delete m_cond;
	m_cond = NULL;
}

int SwThread::getResult() { return m_result; }
bool SwThread::isStopped() { return m_state == 2; }
int SwThread::getState() { return m_state; }
void SwThread::stop() {}
int SwThread::run()
{
	m_result = 4;
	return 4;
}

int SwThread::spawnNative(SwThreadStartArg *outArg, int (*entry)(void *),
			  void *arg, int threadType)
{
	char name[32];
	SceSize stackSize = 0x4000;
	int initPriority = SwsGetToolMode() ? 111 : 0x10000100;
	int cpuAffinityMask = 0;

	outArg->entry = entry;
	outArg->arg = arg;
	memset(name, 0, sizeof(name));
	memcpy(name, "SWS_THREAD_NO_NAME", 19);

	switch (threadType) {
	case TYPE_ANONYMOUS:
		strncpy(name, "SWS_THREAD_TYPE_ANONYMOUS", 31);
		break;
	case TYPE_AKE_CMD_TIMER:
		strncpy(name, "SWS_THREAD_TYPE_AKE_CMD_TIMER", 31);
		break;
	case TYPE_KX_EXP:
		strncpy(name, "SWS_THREAD_TYPE_KX_EXP", 31);
		break;
	case TYPE_SINK_AUTH:
		strncpy(name, "SWS_THREAD_TYPE_SINK_AUTH", 31);
		stackSize = 0x8000;
		break;
	case TYPE_SINK_AKE_TIMER:
		strncpy(name, "SWS_THREAD_TYPE_SINK_AKE_TIMER", 31);
		break;
	case TYPE_SINK_CKC:
		strncpy(name, "SWS_THREAD_TYPE_SINK_CKC", 31);
		break;
	case TYPE_SRC_AUTH:
		strncpy(name, "SWS_THREAD_TYPE_SRC_AUTH", 31);
		stackSize = 0x8000;
		break;
	case TYPE_SRC_AUTH_SERVER:
		strncpy(name, "SWS_THREAD_TYPE_SRC_AUTH_SERVER", 31);
		stackSize = 0x8000;
		break;
	case TYPE_SRC_AKE_TIMER:
		strncpy(name, "SWS_THREAD_TYPE_SRC_AKE_TIMER", 31);
		stackSize = 0x8000;
		break;
	case TYPE_RTT_REG:
		strncpy(name, "SWS_THREAD_TYPE_RTT_REG", 31);
		stackSize = 0x8000;
		break;
	case TYPE_TTL_CHECK:
		strncpy(name, "SWS_THREAD_TYPE_TTL_CHECK", 31);
		break;
	case TYPE_MEDIA_DISCONNECT:
		strncpy(name, "SWS_THREAD_TYPE_MEDIA_DISCONNECT", 31);
		break;
	case TYPE_SW_TIMER:
		strncpy(name, "SWS_THREAD_TYPE_SW_TIMER", 31);
		break;
	case TYPE_SW_DEP:
		strncpy(name, "SWS_THREAD_TYPE_SW_DEP", 31);
		cpuAffinityMask = SwsGetAffinity();
		if (cpuAffinityMask != 0) {
			cpuAffinityMask |= 0x80000;
			if (cpuAffinityMask != 0x80000)
				initPriority = 192;
		}
		break;
	case TYPE_TOOL:
		stackSize = 0x20000;
		strncpy(name, "SWS_THREAD_TYPE_TOOL", 31);
		break;
	case TYPE_ANONYMOUS_AFFINITY:
		strncpy(name, "SWS_THREAD_TYPE_ANONYMOUS", 31);
		cpuAffinityMask = SwsGetAffinity();
		if (cpuAffinityMask != 0) {
			cpuAffinityMask |= 0x80000;
			if (cpuAffinityMask != 0x80000)
				initPriority = 192;
		}
		break;
	default:
		break;
	}
	name[31] = '\0';

	SceUID thid = sceKernelCreateThread(name, SwMwThreadTrampoline, initPriority,
					    stackSize, 0, cpuAffinityMask, NULL);
	if (thid < 0)
		return thid;
	outArg->thid = thid;
	return sceKernelStartThread(thid, sizeof(*outArg), outArg);
}

int SwThread::joinNative(SwThreadStartArg *arg)
{
	int ret = sceKernelWaitThreadEnd(arg->thid, NULL, NULL);
	sceKernelDeleteThread(arg->thid);
	return ret;
}

int SwThread::start()
{
	if (m_state != 0)
		return 8;
	int err = m_condMutex.createCondition(&m_cond);
	if (err != 0)
		return err;
	if (spawnNative(&m_native, threadMain, this, m_threadType) != 0)
		return 3;
	bool waiting = true;
	while (waiting) {
		m_stateMutex.lock();
		if (m_state != 0)
			waiting = false;
		m_stateMutex.unlock();
		if (waiting)
			swYield();
	}
	return 0;
}

int SwThread::join()
{
	if (m_state != 0) {
		joinNative(&m_native);
		m_state = 0;
	}
	return 0;
}

/* the shared activity-flag clear used by thread teardown paths (+0x84) */
struct SwThreadActiveView {
	unsigned char gap[132];
	unsigned char active;
};

extern "C" int swThreadClearActiveCopy(void *self)
{
	((struct SwThreadActiveView *)self)->active = 0;
	return 0;
}

/* ---- Utility helpers ---- */

/* SceLibc character-class and case-conversion tables. */
extern "C" {
extern const int16_t *_Ctype;
extern const int16_t *_Tolotab;
extern const int16_t *_Touptab;
}

extern "C" int swCharTestUpperCopy(int ch)
{
	return _Ctype[ch] & 2;
}

extern "C" int swCharToLowerCopy(int ch)
{
	int result = -1;

	if (ch != -1)
		result = _Tolotab[(unsigned char)ch];
	return result;
}

extern "C" int swCharTestLowerCopy(int ch)
{
	return _Ctype[ch] & 0x10;
}

extern "C" int swCharToUpperCopy(int ch)
{
	int result = -1;

	if (ch != -1)
		result = _Touptab[(unsigned char)ch];
	return result;
}

int swStringToUpper(SwString &str)
{
	char rep[2] = { 0, 0 };
	for (size_t i = 0; i < swStringLengthCopy(&str); ++i) {
		rep[0] = str.at(i);
		if (swCharTestLowerCopy(rep[0]) != 0) {
			rep[0] = (char)swCharToUpperCopy(rep[0]);
			str.replace(i, 1, rep);
		}
	}
	return 0;
}

int swStringToLower(SwString &str)
{
	char rep[2] = { 0, 0 };
	for (size_t i = 0; i < swStringLengthCopy(&str); ++i) {
		rep[0] = str.at(i);
		if (swCharTestUpperCopy(rep[0]) != 0) {
			rep[0] = (char)swCharToLowerCopy(rep[0]);
			str.replace(i, 1, rep);
		}
	}
	return 0;
}

void swStringTrim(SwString &str)
{
	while (!str.empty()) {
		size_t last = str.length() - 1;
		char ch = str.at(last);
		if (ch == ' ' || ch == '\t')
			str.erase(last, 1);
		else
			break;
	}
	if (!str.empty()) {
		size_t lead = 0;
		while (lead < str.length()) {
			char ch = str.at(lead);
			if (ch == ' ' || ch == '\t')
				++lead;
			else
				break;
		}
		if (lead > 0)
			str.erase(0, lead);
	}
}

uint32_t swSwap32(uint32_t val)
{
	return (val << 24) | ((val & 0x0000FF00u) << 8) |
	       ((val & 0x00FF0000u) >> 8) | (val >> 24);
}

uint16_t swSwap16(uint16_t val)
{
	return (uint16_t)(((val << 8) & 0xff00u) | ((val >> 8) & 0xffu));
}

extern "C" unsigned short swSwap16Copy2(unsigned short val)
{
	return (unsigned short)(((val << 8) & 0xff00u) | ((val >> 8) & 0xffu));
}

extern "C" int swSleepMsCopy(int ms)
{
	return sceKernelDelayThread((SceUInt32)(1000 * ms));
}

extern "C" int g_swTimeoutPollMs = 50;

extern "C" void _ZN8SwStringC1EPKc(void *self, const char *text);
extern "C" void _ZN8SwStringD1Ev(void *self);
extern "C" int __aeabi_atexit(void *object, void (*destructor)(void *),
			     void *dso_handle);
extern "C" void *__dso_handle;
extern "C" int *swReturnZeroFlagCopy(int *out);
extern "C" void *swConditionalNoopCopy(void *self);

static unsigned char g_swStaticString[sizeof(SwString)] __attribute__((aligned(4)));
static int g_swStaticFlag;

extern "C" int swStringStaticInitCopy(void)
{
	_ZN8SwStringC1EPKc(g_swStaticString, NULL);
	return __aeabi_atexit(g_swStaticString, _ZN8SwStringD1Ev,
			      &__dso_handle);
}

extern "C" int swFlagStaticInitCopy(void)
{
	swReturnZeroFlagCopy(&g_swStaticFlag);
	return __aeabi_atexit(&g_swStaticFlag,
			      (void (*)(void *))swConditionalNoopCopy,
			      &__dso_handle);
}

int swSleepMs(int ms)
{
	return swSleepMsCopy(ms);
}

int swYield(void)
{
	return swSleepMs(10);
}

void swSleepCancelable(int stepMs, unsigned int totalMs, const volatile uint8_t *runFlag)
{
	for (unsigned int elapsed = 0; *runFlag != 0 && elapsed < totalMs; elapsed += (unsigned int)stepMs)
		swSleepMs(stepMs);
}

int swGetLocalTime(SwLocalTime *out)
{
	SceDateTime time;
	sceRtcGetCurrentClockLocalTime(&time);
	out->year = time.year;
	out->month = time.month;
	out->day = time.day;
	out->hour = time.hour;
	out->minute = time.minute;
	out->second = time.second;
	out->microsecond = time.microsecond;
	return 0;
}

void swFormatTimestamp(SwString &out)
{
	SwLocalTime lt;
	char buf[64];
	if (swGetLocalTime(&lt) != 0) {
		out.assign("");
		return;
	}
	snprintf(buf, sizeof(buf), "%04u/%02u/%02u %02u:%02u:%02u.%03u ",
		 lt.year, lt.month, lt.day, lt.hour, lt.minute, lt.second, lt.microsecond);
	out.assign(buf);
}

uint32_t swGetTickMs(void)
{
	SceRtcTick tick;
	sceRtcGetCurrentTick(&tick);
	return (uint32_t)(tick.tick / 1000ULL);
}

/* the out-of-line length accessor SNC emits next to SwStringBuf */
/* the list subobject sits eight bytes into its owner in this accessor */
struct SwListOwnerAt8 {
	void *lead0;
	void *lead1;
	SwListBase list;
};

extern "C" size_t SwListBaseSizeAt8(void *object)
{
	return ((SwListOwnerAt8 *)object)->list.size();
}

struct SwNetAddressEqualView {
	void *vptr;
	SwString host;
	unsigned short port;
	unsigned short reserved;
};

extern "C" int swNetAddressEqualCopy(void *self, void *other)
{
	struct SwNetAddressEqualView *mine = (struct SwNetAddressEqualView *)self;
	struct SwNetAddressEqualView *theirs = (struct SwNetAddressEqualView *)other;
	unsigned char result = 1;

	if (self != other) {
		if (mine->port != theirs->port ||
		    mine->host.compare(theirs->host) != 0)
			return 0;
	}
	return result;
}

extern "C" unsigned int swGetTickMsCopy01(void *unused)
{
	(void)unused;
	return swGetTickMs();
}

extern "C" unsigned int swGetTickMsCopy03(void)
{
	SceRtcTick tick;

	sceRtcGetCurrentTick(&tick);
	return (unsigned int)(tick.tick / 1000ULL);
}

extern "C" int swTimeWindowInitCopy(void *unused, unsigned int *outNow,
				    int *outEnd, unsigned int *addA,
				    unsigned int *addB)
{
	int result;

	*outNow = swGetTickMsCopy01(unused);
	result = (int)(*outNow + *addA + *addB);
	*outEnd = result;
	return result;
}

extern "C" int swTimeOutsideWindowCopy(void *unused, unsigned int *start,
				       unsigned int *end)
{
	unsigned char result = 0;
	unsigned int now = swGetTickMsCopy01(NULL);

	(void)unused;
	if (*end >= *start) {
		if (*start > now || now >= *end)
			result = 1;
	} else if (now >= *end && *start > now) {
		result = 1;
	}
	return result;
}

/* timeout table: 12 start/end pairs with a per-slot enable byte */
extern "C" const uint32_t g_swTimeoutDurations[12];
extern "C" const uint32_t g_swTimeoutUnit;

extern "C" int swByteClearCopy02(void *self);
extern "C" int swByteClearCopy03(void *self);
extern "C" int swByteClearCopy04(void *self);
extern "C" int swByteClearCopy05(void *self);
extern "C" int swByteClearCopy06(void *self);
extern "C" int swByteClearCopy07(void *self);
extern "C" int swByteClearCopy08(void *self);
extern "C" int swByteClearCopy09(void *self);
extern "C" int swByteClearCopy10(void *self);
extern "C" int swByteClearCopy11(void *self);
extern "C" int swByteClearCopy12(void *self);
extern "C" int swByteClearCopy13(void *self);

struct SwTimeoutSlotTable {
	unsigned char preTimeoutFields[0x90];
	unsigned int start0;		/* 0x90 */
	unsigned int end0;		/* 0x94 */
	unsigned int start1;		/* 0x98 */
	unsigned int end1;		/* 0x9c */
	unsigned int start2;		/* 0xa0 */
	unsigned int end2;		/* 0xa4 */
	unsigned int start3;		/* 0xa8 */
	unsigned int end3;		/* 0xac */
	unsigned int start4;		/* 0xb0 */
	unsigned int end4;		/* 0xb4 */
	unsigned int start5;		/* 0xb8 */
	unsigned int end5;		/* 0xbc */
	unsigned int start6;		/* 0xc0 */
	unsigned int end6;		/* 0xc4 */
	unsigned int start7;		/* 0xc8 */
	unsigned int end7;		/* 0xcc */
	unsigned int start8;		/* 0xd0 */
	unsigned int end8;		/* 0xd4 */
	unsigned char enabled0;		/* 0xd8 */
	unsigned char enabled1;		/* 0xd9 */
	unsigned char enabled2;		/* 0xda */
	unsigned char enabled3;		/* 0xdb */
	unsigned char enabled4;		/* 0xdc */
	unsigned char enabled5;		/* 0xdd */
	unsigned char enabled6;		/* 0xde */
	unsigned char enabled7;		/* 0xdf */
	unsigned char enabled8;		/* 0xe0 */
	unsigned char gapE1[3];	/* 0xe1 */
	unsigned int start9;		/* 0xe4 */
	unsigned int end9;		/* 0xe8 */
	unsigned char enabled9;		/* 0xec */
	unsigned char gapED[3];	/* 0xed */
	unsigned int start10;		/* 0xf0 */
	unsigned int end10;		/* 0xf4 */
	unsigned char enabled10;	/* 0xf8 */
	unsigned char gapF9[3];	/* 0xf9 */
	unsigned int start11;		/* 0xfc */
	unsigned int end11;		/* 0x100 */
	unsigned char enabled11;	/* 0x104 */
};

extern "C" int swTimeoutOutsideWindowCopy01(void *self)
{
	struct SwTimeoutSlotTable *view = (struct SwTimeoutSlotTable *)self;
	unsigned char result = 0;

	if (view->enabled0 != 0)
		result = (unsigned char)swTimeOutsideWindowCopy(self,
				&view->start0, &view->end0);
	return result;
}

extern "C" int swTimeoutOutsideWindowCopy02(void *self)
{
	struct SwTimeoutSlotTable *view = (struct SwTimeoutSlotTable *)self;
	unsigned char result = 0;

	if (view->enabled1 != 0)
		result = (unsigned char)swTimeOutsideWindowCopy(self,
				&view->start1, &view->end1);
	return result;
}

extern "C" int swTimeoutOutsideWindowCopy03(void *self)
{
	struct SwTimeoutSlotTable *view = (struct SwTimeoutSlotTable *)self;
	unsigned char result = 0;

	if (view->enabled2 != 0)
		result = (unsigned char)swTimeOutsideWindowCopy(self,
				&view->start2, &view->end2);
	return result;
}

extern "C" int swTimeoutOutsideWindowCopy04(void *self)
{
	struct SwTimeoutSlotTable *view = (struct SwTimeoutSlotTable *)self;
	unsigned char result = 0;

	if (view->enabled3 != 0)
		result = (unsigned char)swTimeOutsideWindowCopy(self,
				&view->start3, &view->end3);
	return result;
}

extern "C" int swTimeoutOutsideWindowCopy05(void *self)
{
	struct SwTimeoutSlotTable *view = (struct SwTimeoutSlotTable *)self;
	unsigned char result = 0;

	if (view->enabled4 != 0)
		result = (unsigned char)swTimeOutsideWindowCopy(self,
				&view->start4, &view->end4);
	return result;
}

extern "C" int swTimeoutOutsideWindowCopy06(void *self)
{
	struct SwTimeoutSlotTable *view = (struct SwTimeoutSlotTable *)self;
	unsigned char result = 0;

	if (view->enabled5 != 0)
		result = (unsigned char)swTimeOutsideWindowCopy(self,
				&view->start5, &view->end5);
	return result;
}

extern "C" int swTimeoutOutsideWindowCopy07(void *self)
{
	struct SwTimeoutSlotTable *view = (struct SwTimeoutSlotTable *)self;
	unsigned char result = 0;

	if (view->enabled6 != 0)
		result = (unsigned char)swTimeOutsideWindowCopy(self,
				&view->start6, &view->end6);
	return result;
}

extern "C" int swTimeoutOutsideWindowCopy08(void *self)
{
	struct SwTimeoutSlotTable *view = (struct SwTimeoutSlotTable *)self;
	unsigned char result = 0;

	if (view->enabled7 != 0)
		result = (unsigned char)swTimeOutsideWindowCopy(self,
				&view->start7, &view->end7);
	return result;
}

extern "C" int swTimeoutOutsideWindowCopy09(void *self)
{
	struct SwTimeoutSlotTable *view = (struct SwTimeoutSlotTable *)self;
	unsigned char result = 0;

	if (view->enabled8 != 0)
		result = (unsigned char)swTimeOutsideWindowCopy(self,
				&view->start8, &view->end8);
	return result;
}

extern "C" int swTimeoutOutsideWindowCopy10(void *self)
{
	struct SwTimeoutSlotTable *view = (struct SwTimeoutSlotTable *)self;
	unsigned char result = 0;

	if (view->enabled9 != 0)
		result = (unsigned char)swTimeOutsideWindowCopy(self,
				&view->start9, &view->end9);
	return result;
}

extern "C" int swTimeoutOutsideWindowCopy11(void *self)
{
	struct SwTimeoutSlotTable *view = (struct SwTimeoutSlotTable *)self;
	unsigned char result = 0;

	if (view->enabled10 != 0)
		result = (unsigned char)swTimeOutsideWindowCopy(self,
				&view->start10, &view->end10);
	return result;
}

extern "C" int swTimeoutOutsideWindowCopy12(void *self)
{
	struct SwTimeoutSlotTable *view = (struct SwTimeoutSlotTable *)self;
	unsigned char result = 0;

	if (view->enabled11 != 0)
		result = (unsigned char)swTimeOutsideWindowCopy(self,
				&view->start11, &view->end11);
	return result;
}

extern "C" const uint32_t g_swAkeFrameHeaderSize = 4;
extern "C" const uint32_t g_swAkeAkeHeaderSize = 7;

/* per-slot timeout window initializers */
extern "C" int swTimeoutInitCopy01(void *self)
{
	struct SwTimeoutSlotTable *view = (struct SwTimeoutSlotTable *)self;

	swTimeWindowInitCopy(self, &view->start0, (int *)&view->end0,
			     (unsigned int *)&g_swTimeoutDurations[0],
			     (unsigned int *)&g_swTimeoutUnit);
	view->enabled0 = 1;
	return 1;
}

extern "C" int swTimeoutInitCopy02(void *self)
{
	struct SwTimeoutSlotTable *view = (struct SwTimeoutSlotTable *)self;

	swTimeWindowInitCopy(self, &view->start1, (int *)&view->end1,
			     (unsigned int *)&g_swTimeoutDurations[1],
			     (unsigned int *)&g_swTimeoutUnit);
	view->enabled1 = 1;
	return 1;
}

extern "C" int swTimeoutInitCopy03(void *self)
{
	struct SwTimeoutSlotTable *view = (struct SwTimeoutSlotTable *)self;

	swTimeWindowInitCopy(self, &view->start2, (int *)&view->end2,
			     (unsigned int *)&g_swTimeoutDurations[2],
			     (unsigned int *)&g_swTimeoutUnit);
	view->enabled2 = 1;
	return 1;
}

extern "C" int swTimeoutInitCopy04(void *self)
{
	struct SwTimeoutSlotTable *view = (struct SwTimeoutSlotTable *)self;

	swTimeWindowInitCopy(self, &view->start3, (int *)&view->end3,
			     (unsigned int *)&g_swTimeoutDurations[3],
			     (unsigned int *)&g_swTimeoutUnit);
	view->enabled3 = 1;
	return 1;
}

extern "C" int swTimeoutInitCopy05(void *self)
{
	struct SwTimeoutSlotTable *view = (struct SwTimeoutSlotTable *)self;

	swTimeWindowInitCopy(self, &view->start4, (int *)&view->end4,
			     (unsigned int *)&g_swTimeoutDurations[4],
			     (unsigned int *)&g_swTimeoutUnit);
	view->enabled4 = 1;
	return 1;
}

extern "C" int swTimeoutInitCopy06(void *self)
{
	struct SwTimeoutSlotTable *view = (struct SwTimeoutSlotTable *)self;

	swTimeWindowInitCopy(self, &view->start5, (int *)&view->end5,
			     (unsigned int *)&g_swTimeoutDurations[5],
			     (unsigned int *)&g_swTimeoutUnit);
	view->enabled5 = 1;
	return 1;
}

extern "C" int swTimeoutInitCopy07(void *self)
{
	struct SwTimeoutSlotTable *view = (struct SwTimeoutSlotTable *)self;

	swTimeWindowInitCopy(self, &view->start6, (int *)&view->end6,
			     (unsigned int *)&g_swTimeoutDurations[6],
			     (unsigned int *)&g_swTimeoutUnit);
	view->enabled6 = 1;
	return 1;
}

extern "C" int swTimeoutInitCopy08(void *self)
{
	struct SwTimeoutSlotTable *view = (struct SwTimeoutSlotTable *)self;

	swTimeWindowInitCopy(self, &view->start7, (int *)&view->end7,
			     (unsigned int *)&g_swTimeoutDurations[7],
			     (unsigned int *)&g_swTimeoutUnit);
	view->enabled7 = 1;
	return 1;
}

extern "C" int swTimeoutInitCopy09(void *self)
{
	struct SwTimeoutSlotTable *view = (struct SwTimeoutSlotTable *)self;

	swTimeWindowInitCopy(self, &view->start8, (int *)&view->end8,
			     (unsigned int *)&g_swTimeoutDurations[8],
			     (unsigned int *)&g_swTimeoutUnit);
	view->enabled8 = 1;
	return 1;
}

extern "C" int swTimeoutInitCopy10(void *self)
{
	struct SwTimeoutSlotTable *view = (struct SwTimeoutSlotTable *)self;

	swTimeWindowInitCopy(self, &view->start9, (int *)&view->end9,
			     (unsigned int *)&g_swTimeoutDurations[9],
			     (unsigned int *)&g_swTimeoutUnit);
	view->enabled9 = 1;
	return 1;
}

extern "C" int swTimeoutInitCopy11(void *self)
{
	struct SwTimeoutSlotTable *view = (struct SwTimeoutSlotTable *)self;

	swTimeWindowInitCopy(self, &view->start10, (int *)&view->end10,
			     (unsigned int *)&g_swTimeoutDurations[10],
			     (unsigned int *)&g_swTimeoutUnit);
	view->enabled10 = 1;
	return 1;
}

extern "C" int swTimeoutInitCopy12(void *self)
{
	struct SwTimeoutSlotTable *view = (struct SwTimeoutSlotTable *)self;

	swTimeWindowInitCopy(self, &view->start11, (int *)&view->end11,
			     (unsigned int *)&g_swTimeoutDurations[11],
			     (unsigned int *)&g_swTimeoutUnit);
	view->enabled11 = 1;
	return 1;
}

struct SwTimeoutStateView {
	unsigned char gap[136];
	unsigned int state;		/* +0x88 */
};

extern "C" int swTimeoutStateAdvanceCopy01(void *self)
{
	struct SwTimeoutStateView *view = (struct SwTimeoutStateView *)self;
	int result = (int)view->state;

	if (result == 1) {
		swTimeoutInitCopy01(self);
		swTimeoutInitCopy02(self);
		view->state = 0x10000;
		return 0x10000;
	}
	return result;
}

extern "C" int swTimeoutStateAdvanceCopy02(void *self)
{
	struct SwTimeoutStateView *view = (struct SwTimeoutStateView *)self;
	int result = (int)view->state;

	if (result == 4) {
		swTimeoutInitCopy05(self);
		view->state = 0x80000;
		return 0x80000;
	}
	return result;
}

extern "C" int swTimeoutStateAdvanceCopy03(void *self)
{
	struct SwTimeoutStateView *view = (struct SwTimeoutStateView *)self;
	int result = (int)view->state;

	if (result == 0x100000) {
		swByteClearCopy07(self);
		swTimeoutInitCopy07(self);
		view->state = 0x200000;
		return 0x200000;
	}
	return result;
}

extern "C" int swTimeoutStateAdvanceCopy04(void *self)
{
	struct SwTimeoutStateView *view = (struct SwTimeoutStateView *)self;
	int result;

	if (view->state == 0x80000) {
		swByteClearCopy06(self);
		swTimeoutInitCopy06(self);
		view->state = 0x100000;
		return 0x100000;
	}
	result = (int)view->state;
	if (result == 0x200000) {
		swByteClearCopy08(self);
		swTimeoutInitCopy06(self);
		view->state = 0x100000;
		return 0x100000;
	}
	return result;
}

extern "C" int swTimeoutStateAdvanceCopy05(void *self, unsigned char flag)
{
	struct SwTimeoutStateView *view = (struct SwTimeoutStateView *)self;
	int result = (int)view->state;

	if (result == 2) {
		if (flag != 0) {
			swTimeoutInitCopy03(self);
			swTimeoutInitCopy10(self);
			view->state = 0x1000000;
			return 0x1000000;
		}
		swTimeoutInitCopy03(self);
		swTimeoutInitCopy04(self);
		view->state = 0x40000;
		return 0x40000;
	}
	return result;
}

extern "C" int swTimeoutStateAdvanceCopy06(void *self, unsigned char flag)
{
	struct SwTimeoutStateView *view = (struct SwTimeoutStateView *)self;
	int result = (int)view->state;

	if (result == 0x200000) {
		if (flag != 0) {
			swByteClearCopy08(self);
			swTimeoutInitCopy11(self);
			view->state = 0x2000000;
			return 0x2000000;
		}
		swByteClearCopy08(self);
		swTimeoutInitCopy08(self);
		view->state = 0x400000;
		return 0x400000;
	}
	return result;
}

extern "C" int swTimeoutStateAdvanceCopy07(void *self, unsigned char flag)
{
	struct SwTimeoutStateView *view = (struct SwTimeoutStateView *)self;
	int result;

	if (flag != 0) {
		result = (int)view->state;
		if (result == 0x1000000) {
			swByteClearCopy04(self);
			swByteClearCopy11(self);
			view->state = 4;
			return 4;
		}
	} else {
		result = (int)view->state;
		if (result == 0x40000) {
			swByteClearCopy04(self);
			swByteClearCopy05(self);
			view->state = 4;
			return 4;
		}
	}
	return result;
}

extern "C" int swTimeoutStateAdvanceCopy08(void *self)
{
	swByteClearCopy02(self);
	swByteClearCopy03(self);
	swByteClearCopy05(self);
	swByteClearCopy04(self);
	swByteClearCopy06(self);
	swByteClearCopy07(self);
	swByteClearCopy08(self);
	swByteClearCopy09(self);
	swByteClearCopy10(self);
	swByteClearCopy11(self);
	swByteClearCopy12(self);
	return swByteClearCopy13(self);
}

extern const int g_swInvalidFd = -1;

struct SwListIteratorCopyView {
	void *vptr;
	void *node;
};

extern "C" void *swListIteratorCopyDirect(void *self, const void *other)
{
	struct SwListIteratorCopyView *dst = (struct SwListIteratorCopyView *)self;
	const struct SwListIteratorCopyView *src =
		(const struct SwListIteratorCopyView *)other;

	dst->vptr = src->vptr;
	dst->node = src->node;
	return self;
}

extern "C" void *swListIteratorCopyDirectForward(void *self, const void *other)
{
	return swListIteratorCopyDirect(self, other);
}

extern "C" void *swListIteratorCopyDirect2(void *self, const void *other)
{
	struct SwListIteratorCopyView *dst = (struct SwListIteratorCopyView *)self;
	const struct SwListIteratorCopyView *src =
		(const struct SwListIteratorCopyView *)other;

	dst->vptr = src->vptr;
	dst->node = src->node;
	return self;
}

extern "C" void *swListIteratorCopyDirectForward2(void *self, const void *other)
{
	return swListIteratorCopyDirect2(self, other);
}

struct SwListIteratorNodeView {
	unsigned char gap[8];
	void *next;
};

struct SwListIteratorPrevView {
	unsigned char gap[4];
	void *prev;
};

extern "C" void _ZN14SwListIteratorC1ERKS_(void *self, const void *other);

extern "C" void *swListIteratorIncrementCopy(void *self, void *other, int postOpTag)
{
	(void)postOpTag;
	_ZN14SwListIteratorC1ERKS_(self, other);
	return ((struct SwListIteratorCopyView *)other)->node =
		((struct SwListIteratorNodeView *)
		 ((struct SwListIteratorCopyView *)other)->node)->next;
}

struct SwListIteratorBaseThunk {
	SwListIterator iter;
	SwListIteratorBaseThunk(const SwListIterator &other);
};
SwListIteratorBaseThunk::SwListIteratorBaseThunk(const SwListIterator &other)
	: iter(other)
{
}

extern "C" void _ZN23SwListIteratorBaseThunkC1ERK14SwListIterator(void *self, const void *other);

extern "C" void *swListIteratorIncrementCopy2(void *self, void *other, int postOpTag)
{
	(void)postOpTag;
	_ZN23SwListIteratorBaseThunkC1ERK14SwListIterator(self, other);
	return ((struct SwListIteratorCopyView *)other)->node =
		((struct SwListIteratorNodeView *)
		 ((struct SwListIteratorCopyView *)other)->node)->next;
}

struct SwListIteratorDecrementThunk {
	SwListIterator iter;
	SwListIteratorDecrementThunk(const SwListIterator &other);
};
SwListIteratorDecrementThunk::SwListIteratorDecrementThunk(const SwListIterator &other)
	: iter(other)
{
}

extern "C" void _ZN28SwListIteratorDecrementThunkC1ERK14SwListIterator(void *self, const void *other);

extern "C" void *swListIteratorDecrementCopy(void *self, void *other, int postOpTag)
{
	(void)postOpTag;
	_ZN28SwListIteratorDecrementThunkC1ERK14SwListIterator(self, other);
	return ((struct SwListIteratorCopyView *)other)->node =
		((struct SwListIteratorPrevView *)
		 ((struct SwListIteratorCopyView *)other)->node)->prev;
}

struct SwListIteratorMiddleThunk {
	SwListIterator iter;
	SwListIteratorMiddleThunk(const SwListIterator &other);
};
SwListIteratorMiddleThunk::SwListIteratorMiddleThunk(const SwListIterator &other)
	: iter(other)
{
}

extern "C" void _ZN25SwListIteratorMiddleThunkC1ERK14SwListIterator(void *self, const void *other);
extern "C" void *swCursorValueAdvanceCopy1(void *self);
extern "C" void *swCursorValueAdvanceCopy2(void *self);
extern "C" void *swCursorPrevCopy1(void *self);
extern "C" void *swCursorPrevCopy2(void *self);

extern "C" void *swListIteratorValueAdvanceCopy1(void *self, void *other, int postOpTag)
{
	(void)postOpTag;
	_ZN25SwListIteratorMiddleThunkC1ERK14SwListIterator(self, other);
	return swCursorValueAdvanceCopy1(other);
}

extern "C" void *swListIteratorPrevCopy2(void *self, void *other, int postOpTag)
{
	(void)postOpTag;
	_ZN25SwListIteratorMiddleThunkC1ERK14SwListIterator(self, other);
	return swCursorPrevCopy2(other);
}

extern "C" void *swListIteratorValueAdvanceCopy2(void *self, void *other, int postOpTag)
{
	(void)postOpTag;
	_ZN28SwListIteratorDecrementThunkC1ERK14SwListIterator(self, other);
	return swCursorValueAdvanceCopy2(other);
}

extern "C" void *swListIteratorPrevCopy1(void *self, void *other, int postOpTag)
{
	(void)postOpTag;
	_ZN23SwListIteratorBaseThunkC1ERK14SwListIterator(self, other);
	return swCursorPrevCopy1(other);
}

struct SwListIteratorTailThunk {
	SwListIterator iter;
	SwListIteratorTailThunk(SwListNode *node);
};
SwListIteratorTailThunk::SwListIteratorTailThunk(SwListNode *node)
	: iter(node)
{
}

extern "C" void _ZN23SwListIteratorTailThunkC1EP10SwListNode(void *self, void *node);

extern "C" void *swListIteratorFromValueCopy(void *self, void *other)
{
	struct SwListIteratorCopyView *it = (struct SwListIteratorCopyView *)other;
	void *value = ((struct SwListIteratorNodeView *)it->node)->next;

	_ZN23SwListIteratorTailThunkC1EP10SwListNode(self, value);
	return self;
}

extern "C" void *swListIteratorFromNodeCopy(void *self, void *other)
{
	struct SwListIteratorCopyView *it = (struct SwListIteratorCopyView *)other;

	_ZN23SwListIteratorTailThunkC1EP10SwListNode(self, it->node);
	return self;
}
