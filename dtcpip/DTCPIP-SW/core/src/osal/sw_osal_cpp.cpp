/*
 * DTCPIP-SW OSAL C++ implementation: SwNetAddress, SwListBase,
 * SwMutex, SwCondition, SwSocket hierarchy, SwThread, and utilities.
 */

#include "sw_osal_cpp.h"
#include "../ake/sw_ake_transport.h"

#include <rtc.h>
#include <stdio.h>
#include <string.h>

/* ---- SwScopedArray ---- */

template <typename T>
SwScopedArray<T>::SwScopedArray(size_t count)
{
	m_ptr = NULL;
	m_ptr = new (std::nothrow) T[count];
}

template <typename T>
SwScopedArray<T>::~SwScopedArray()
{
	if (m_ptr != NULL)
		delete[] m_ptr;
}

template <typename T>
T *SwScopedArray<T>::get() const
{
	return m_ptr;
}

template class SwScopedArray<uint8_t>;

/* ---- SwNetAddress ---- */

SwNetAddress::SwNetAddress()
	: m_host(), m_port(0)
{
}

SwNetAddress::~SwNetAddress()
{
}

SwNetAddress &SwNetAddress::operator=(const SwNetAddress &other)
{
	m_host.assign(other.m_host);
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

SwString SwNetAddress::toString() const
{
	SwString text(m_host);
	char portText[6];

	text.append(":");
	memset(portText, 0, sizeof(portText));
	snprintf(portText, sizeof(portText), "%hu", m_port);
	text.append(portText);
	return text;
}

int SwNetAddress::setHost(const SwString &host)
{
	if (host.empty())
		return 5;
	m_host.assign(host);
	return 0;
}

int SwNetAddress::getHost(SwString &outHost) const
{
	outHost.assign(m_host);
	return 0;
}

int SwNetAddress::setPort(uint16_t port)
{
	if (port == 0)
		return 5;
	m_port = port;
	return 0;
}

int SwNetAddress::getPort(uint16_t &outPort) const
{
	outPort = m_port;
	return 0;
}

bool SwNetAddress::isValid() const
{
	bool result = true;

	if (m_port == 0 || m_host.empty())
		return false;
	return result;
}

bool SwNetAddress::isAnyHost() const
{
	return m_host == "0.0.0.0";
}

bool SwNetAddress::isLoopback() const
{
	return m_host.find("127.", 0) == 0;
}

bool SwNetAddress::operator==(const SwNetAddress &other) const
{
	bool result = true;

	if (this != &other && (m_port != other.m_port || m_host != other.m_host))
		return false;
	return result;
}

/* ---- SwListBase comparisons ---- */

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

bool SwListBase::greater(const SwListBase &other) const
{
	return less(other) == 0 && notEquals(other) != 0;
}

bool SwListBase::lessOrEqual(const SwListBase &other) const
{
	return less(other) != 0 || equals(other) != 0;
}

bool SwListBase::greaterOrEqual(const SwListBase &other) const
{
	return less(other) == 0;
}

void swap(SwListBase &lhs, SwListBase &rhs)
{
	lhs.swap(rhs);
}

/* ---- SwListBase ---- */

SwListNode *SwListBase::allocNode()
{
	SwListNode *node = new (std::nothrow) SwListNode();
	return node;
}

void SwListBase::destroyNode(SwListNode *node, bool sentinel)
{
	(void)sentinel;
	delete node;
}

void SwListBase::linkSelf(SwListNode *node)
{
	node->next = node;
	node->prev = node;
}

void SwListBase::swapLinks(SwListNode *node)
{
	SwListNode *next = node->next;

	node->next = node->prev;
	node->prev = next;
}

SwListBase::SwListBase()
	: m_sentinel(NULL)
{
	m_sentinel = allocNode();
	linkSelf(m_sentinel);
}

SwListBase::SwListBase(size_t count, uintptr_t value) : m_sentinel(NULL)
{
	m_sentinel = allocNode();
	linkSelf(m_sentinel);
	SwListIterator endIt = end();

	insertFill(endIt, count, value);
}

SwListBase::SwListBase(size_t count) : m_sentinel(NULL)
{
	m_sentinel = allocNode();
	linkSelf(m_sentinel);
	for (size_t i = 0; i < count; ++i)
		pushBack(0);
}

SwListBase::SwListBase(const SwListBase &other) : m_sentinel(NULL)
{
	m_sentinel = allocNode();
	linkSelf(m_sentinel);
	*this = other;
}

SwListBase::SwListBase(const SwListIterator &first, const SwListIterator &last)
	: m_sentinel(NULL)
{
	m_sentinel = allocNode();
	linkSelf(m_sentinel);
	SwListIterator endIt = end();
	SwListIterator firstCopy(first);
	SwListIterator lastCopy(last);

	insertRange(endIt, firstCopy, lastCopy);
}

SwListBase::~SwListBase()
{
	clear();
	destroyNode(m_sentinel, true);
	m_sentinel = NULL;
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

SwListIterator SwListBase::begin()
{
	return SwListIterator(m_sentinel->next);
}

SwListConstIterator SwListBase::begin() const
{
	return SwListConstIterator(m_sentinel->next);
}

SwListIterator SwListBase::end()
{
	return SwListIterator(m_sentinel);
}

SwListConstIterator SwListBase::end() const
{
	return SwListConstIterator(m_sentinel);
}

SwListReverseIterator SwListBase::rbegin()
{
	return SwListReverseIterator(m_sentinel->prev);
}

SwListConstReverseIterator SwListBase::rbegin() const
{
	return SwListConstReverseIterator(m_sentinel->prev);
}

SwListReverseIterator SwListBase::rend()
{
	return SwListReverseIterator(m_sentinel);
}

SwListConstReverseIterator SwListBase::rend() const
{
	return SwListConstReverseIterator(m_sentinel);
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

size_t SwListBase::maxSize() const
{
	return (size_t)-1;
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

uintptr_t &SwListBase::front()
{
	return m_sentinel->next->value;
}

const uintptr_t &SwListBase::front() const
{
	return m_sentinel->next->value;
}

uintptr_t &SwListBase::back()
{
	return m_sentinel->prev->value;
}

const uintptr_t &SwListBase::back() const
{
	return m_sentinel->prev->value;
}

int SwListBase::pushFront(const uintptr_t &val)
{
	SwListNode *node = allocNode();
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

int SwListBase::popFront()
{
	SwListNode *first = m_sentinel->next;
	SwListNode *next = first->next;

	next->prev = m_sentinel;
	m_sentinel->next = next;
	destroyNode(first, false);
	return 0;
}

int SwListBase::pushBack(const uintptr_t &val)
{
	SwListNode *node = allocNode();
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

int SwListBase::popBack()
{
	SwListNode *last = m_sentinel->prev;
	SwListNode *prev = m_sentinel->prev->prev;
	SwListNode *sentinel = m_sentinel;

	prev->next = sentinel;
	sentinel->prev = prev;
	destroyNode(last, false);
	last = NULL;
	return 0;
}

SwListIterator SwListBase::insert(const SwListIterator &pos,
				  const uintptr_t &value)
{
	SwListNode *node = allocNode();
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
	destroyNode(it.m_node, false);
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

void SwListBase::swap(SwListBase &other)
{
	SwListNode *sentinel = m_sentinel;

	m_sentinel = other.m_sentinel;
	other.m_sentinel = sentinel;
}

void SwListBase::clear()
{
	SwListNode *cur = m_sentinel->next;

	while (cur != m_sentinel) {
		SwListNode *entry = cur;

		cur = cur->next;
		destroyNode(entry, false);
		entry = NULL;
	}
	linkSelf(m_sentinel);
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

/* empty in Sony's build; the name is inferred from its place between
 * unique() and reverse() */
void SwListBase::merge(SwListBase &)
{
}

void SwListBase::reverse()
{
	if (size() < 2)
		return;
	SwListIterator it = begin();
	SwListIterator next = it;

	++it;
	while (next != end()) {
		swapLinks(next.m_node);
		next = it;
		++it;
	}
	SwListIterator last = end();
	swapLinks(last.m_node);
}

/* ---- SwListNode ---- */

SwListNode::SwListNode()
	: next(NULL), prev(NULL)
{
}

SwListNode::SwListNode(const uintptr_t &value)
	: next(NULL), prev(NULL), value(value)
{
}

/* ---- SwListIterator ---- */

SwListIterator::SwListIterator()
	: m_node(NULL)
{
}

SwListIterator::SwListIterator(SwListNode *node)
	: m_node(node)
{
}

SwListIterator::~SwListIterator()
{
}

bool SwListIterator::operator==(const SwListIterator &other) const
{
	return m_node == other.m_node;
}

bool SwListIterator::operator!=(const SwListIterator &other) const
{
	return m_node != other.m_node;
}

uintptr_t &SwListIterator::operator*() const
{
	return m_node->value;
}

SwListIterator &SwListIterator::operator++()
{
	m_node = m_node->next;
	return *this;
}

SwListIterator SwListIterator::operator++(int)
{
	SwListIterator tmp(*this);
	++*this;
	return tmp;
}

SwListIterator &SwListIterator::operator--()
{
	m_node = m_node->prev;
	return *this;
}

SwListIterator SwListIterator::operator--(int)
{
	SwListIterator tmp(*this);
	m_node = m_node->prev;
	return tmp;
}

SwListIterator &SwListIterator::operator=(const SwListIterator &other)
{
	m_node = other.m_node;
	return *this;
}

/* ---- SwListConstIterator ---- */

SwListConstIterator::SwListConstIterator()
	: m_node(NULL)
{
}

SwListConstIterator::SwListConstIterator(SwListNode *node)
	: m_node(node)
{
}

SwListConstIterator::SwListConstIterator(const SwListIterator &other)
	: m_node(other.m_node)
{
}

SwListConstIterator::~SwListConstIterator()
{
}

bool SwListConstIterator::operator==(const SwListConstIterator &other) const
{
	return m_node == other.m_node;
}

bool SwListConstIterator::operator!=(const SwListConstIterator &other) const
{
	return m_node != other.m_node;
}

const uintptr_t &SwListConstIterator::operator*() const
{
	return m_node->value;
}

SwListConstIterator &SwListConstIterator::operator++()
{
	m_node = m_node->next;
	return *this;
}

SwListConstIterator SwListConstIterator::operator++(int)
{
	SwListConstIterator tmp(*this);
	++*this;
	return tmp;
}

SwListConstIterator &SwListConstIterator::operator--()
{
	m_node = m_node->prev;
	return *this;
}

SwListConstIterator SwListConstIterator::operator--(int)
{
	SwListConstIterator tmp(*this);
	m_node = m_node->prev;
	return tmp;
}

SwListConstIterator &SwListConstIterator::operator=(const SwListConstIterator &other)
{
	m_node = other.m_node;
	return *this;
}

/* ---- SwListReverseIterator ---- */

SwListReverseIterator::SwListReverseIterator()
	: m_node(NULL)
{
}

SwListReverseIterator::SwListReverseIterator(SwListNode *node)
	: m_node(node)
{
}

SwListReverseIterator::~SwListReverseIterator()
{
}

bool SwListReverseIterator::operator==(const SwListReverseIterator &other) const
{
	return m_node == other.m_node;
}

bool SwListReverseIterator::operator!=(const SwListReverseIterator &other) const
{
	return m_node != other.m_node;
}

uintptr_t &SwListReverseIterator::operator*() const
{
	return m_node->value;
}

SwListReverseIterator &SwListReverseIterator::operator++()
{
	m_node = m_node->prev;
	return *this;
}

SwListReverseIterator SwListReverseIterator::operator++(int)
{
	SwListReverseIterator tmp(*this);
	++*this;
	return tmp;
}

SwListReverseIterator &SwListReverseIterator::operator--()
{
	m_node = m_node->next;
	return *this;
}

SwListReverseIterator SwListReverseIterator::operator--(int)
{
	SwListReverseIterator tmp(*this);
	--*this;
	return tmp;
}

SwListReverseIterator &SwListReverseIterator::operator=(const SwListReverseIterator &other)
{
	m_node = other.m_node;
	return *this;
}

/* ---- SwListConstReverseIterator ---- */

SwListConstReverseIterator::SwListConstReverseIterator()
	: m_node(NULL)
{
}

SwListConstReverseIterator::SwListConstReverseIterator(SwListNode *node)
	: m_node(node)
{
}

SwListConstReverseIterator::SwListConstReverseIterator(const SwListReverseIterator &other)
	: m_node(other.m_node)
{
}

SwListConstReverseIterator::~SwListConstReverseIterator()
{
}

bool SwListConstReverseIterator::operator==(const SwListConstReverseIterator &other) const
{
	return m_node == other.m_node;
}

bool SwListConstReverseIterator::operator!=(const SwListConstReverseIterator &other) const
{
	return m_node != other.m_node;
}

const uintptr_t &SwListConstReverseIterator::operator*() const
{
	return m_node->value;
}

SwListConstReverseIterator &SwListConstReverseIterator::operator++()
{
	m_node = m_node->prev;
	return *this;
}

SwListConstReverseIterator SwListConstReverseIterator::operator++(int)
{
	SwListConstReverseIterator tmp(*this);
	++*this;
	return tmp;
}

SwListConstReverseIterator &SwListConstReverseIterator::operator--()
{
	m_node = m_node->next;
	return *this;
}

SwListConstReverseIterator SwListConstReverseIterator::operator--(int)
{
	SwListConstReverseIterator tmp(*this);
	m_node = m_node->next;
	return tmp;
}

SwListConstReverseIterator &SwListConstReverseIterator::operator=(const SwListConstReverseIterator &other)
{
	m_node = other.m_node;
	return *this;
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

struct SwObjectListItem {
	struct SwObjectVtable *vtable;
};

SwObjectList::~SwObjectList()
{
	for (SwListIterator it = m_list.begin(); it != m_list.end(); ++it) {
		struct SwObjectListItem *object = (struct SwObjectListItem *)*it;

		if (object != NULL)
			object->vtable->destroy(object);
	}
	m_list.clear();
}

/* ---- SwMutex::createCondition ---- */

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
	if (ret == 0)
		out.assign(addr.toString());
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
	if (ret == 0)
		out.assign(addr.toString());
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
extern "C" int swThreadClearActiveCopy(void *self)
{
	((SwActiveThreadBase *)self)->m_active = 0;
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

	for (size_t i = 0; i < str.size(); ++i) {
		rep[0] = str[i];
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

	for (size_t i = 0; i < str.size(); ++i) {
		rep[0] = str[i];
		if (swCharTestUpperCopy(rep[0]) != 0) {
			rep[0] = (char)swCharToLowerCopy(rep[0]);
			str.replace(i, 1, rep);
		}
	}
	return 0;
}

void swStringTrim(SwString &str)
{
	if (!str.empty()) {
		int last = (int)str.size() - 1;
		bool more = true;

		do {
			if (str[last] == ' ' || str[last] == '\t')
				str.erase(last--, 1);
			else
				more = false;
		} while (more);
	}
	if (!str.empty()) {
		bool more = true;
		size_t lead = 0;

		while (more && lead < str.size()) {
			if (str[lead] == ' ' || str[lead] == '\t')
				++lead;
			else
				more = false;
		}
		if (lead != 0)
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

extern "C" int __aeabi_atexit(void *object, void (*destructor)(void *),
			     void *dso_handle);
extern "C" void *__dso_handle;
extern "C" int *swReturnZeroFlagCopy(int *out);
extern "C" void *swConditionalNoopCopy(void *self);

static int g_swStaticFlag;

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

extern "C" unsigned int swGetTickMsCopy01(void *unused)
{
	(void)unused;
	return swGetTickMs();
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

extern "C" int swTimeoutOutsideWindowCopy01(void *self)
{
	SwTimeoutThread *timeout = (SwTimeoutThread *)self;
	unsigned char result = 0;

	if (timeout->m_timeoutFlags[0] != 0)
		result = (unsigned char)swTimeOutsideWindowCopy(self,
				&timeout->m_timeoutWords[0], &timeout->m_timeoutWords[1]);
	return result;
}

extern "C" int swTimeoutOutsideWindowCopy02(void *self)
{
	SwTimeoutThread *timeout = (SwTimeoutThread *)self;
	unsigned char result = 0;

	if (timeout->m_timeoutFlags[1] != 0)
		result = (unsigned char)swTimeOutsideWindowCopy(self,
				&timeout->m_timeoutWords[2], &timeout->m_timeoutWords[3]);
	return result;
}

extern "C" int swTimeoutOutsideWindowCopy03(void *self)
{
	SwTimeoutThread *timeout = (SwTimeoutThread *)self;
	unsigned char result = 0;

	if (timeout->m_timeoutFlags[2] != 0)
		result = (unsigned char)swTimeOutsideWindowCopy(self,
				&timeout->m_timeoutWords[4], &timeout->m_timeoutWords[5]);
	return result;
}

extern "C" int swTimeoutOutsideWindowCopy04(void *self)
{
	SwTimeoutThread *timeout = (SwTimeoutThread *)self;
	unsigned char result = 0;

	if (timeout->m_timeoutFlags[3] != 0)
		result = (unsigned char)swTimeOutsideWindowCopy(self,
				&timeout->m_timeoutWords[6], &timeout->m_timeoutWords[7]);
	return result;
}

extern "C" int swTimeoutOutsideWindowCopy05(void *self)
{
	SwTimeoutThread *timeout = (SwTimeoutThread *)self;
	unsigned char result = 0;

	if (timeout->m_timeoutFlags[4] != 0)
		result = (unsigned char)swTimeOutsideWindowCopy(self,
				&timeout->m_timeoutWords[8], &timeout->m_timeoutWords[9]);
	return result;
}

extern "C" int swTimeoutOutsideWindowCopy06(void *self)
{
	SwTimeoutThread *timeout = (SwTimeoutThread *)self;
	unsigned char result = 0;

	if (timeout->m_timeoutFlags[5] != 0)
		result = (unsigned char)swTimeOutsideWindowCopy(self,
				&timeout->m_timeoutWords[10], &timeout->m_timeoutWords[11]);
	return result;
}

extern "C" int swTimeoutOutsideWindowCopy07(void *self)
{
	SwTimeoutThread *timeout = (SwTimeoutThread *)self;
	unsigned char result = 0;

	if (timeout->m_timeoutFlags[6] != 0)
		result = (unsigned char)swTimeOutsideWindowCopy(self,
				&timeout->m_timeoutWords[12], &timeout->m_timeoutWords[13]);
	return result;
}

extern "C" int swTimeoutOutsideWindowCopy08(void *self)
{
	SwTimeoutThread *timeout = (SwTimeoutThread *)self;
	unsigned char result = 0;

	if (timeout->m_timeoutFlags[7] != 0)
		result = (unsigned char)swTimeOutsideWindowCopy(self,
				&timeout->m_timeoutWords[14], &timeout->m_timeoutWords[15]);
	return result;
}

extern "C" int swTimeoutOutsideWindowCopy09(void *self)
{
	SwTimeoutThread *timeout = (SwTimeoutThread *)self;
	unsigned char result = 0;

	if (timeout->m_timeoutFlags[8] != 0)
		result = (unsigned char)swTimeOutsideWindowCopy(self,
				&timeout->m_timeoutWords[16], &timeout->m_timeoutWords[17]);
	return result;
}

extern "C" int swTimeoutOutsideWindowCopy10(void *self)
{
	SwTimeoutThread *timeout = (SwTimeoutThread *)self;
	unsigned char result = 0;

	if (timeout->m_timeoutExtra[0].flag != 0)
		result = (unsigned char)swTimeOutsideWindowCopy(self,
				&timeout->m_timeoutExtra[0].start, &timeout->m_timeoutExtra[0].end);
	return result;
}

extern "C" int swTimeoutOutsideWindowCopy11(void *self)
{
	SwTimeoutThread *timeout = (SwTimeoutThread *)self;
	unsigned char result = 0;

	if (timeout->m_timeoutExtra[1].flag != 0)
		result = (unsigned char)swTimeOutsideWindowCopy(self,
				&timeout->m_timeoutExtra[1].start, &timeout->m_timeoutExtra[1].end);
	return result;
}

extern "C" int swTimeoutOutsideWindowCopy12(void *self)
{
	SwTimeoutThread *timeout = (SwTimeoutThread *)self;
	unsigned char result = 0;

	if (timeout->m_timeoutExtra[2].flag != 0)
		result = (unsigned char)swTimeOutsideWindowCopy(self,
				&timeout->m_timeoutExtra[2].start, &timeout->m_timeoutExtra[2].end);
	return result;
}

extern "C" const uint32_t g_swAkeFrameHeaderSize = 4;
extern "C" const uint32_t g_swAkeAkeHeaderSize = 7;

/* per-slot timeout window initializers */
extern "C" int swTimeoutInitCopy01(void *self)
{
	SwTimeoutThread *timeout = (SwTimeoutThread *)self;

	swTimeWindowInitCopy(self, &timeout->m_timeoutWords[0], (int *)&timeout->m_timeoutWords[1],
			     (unsigned int *)&g_swTimeoutDurations[0],
			     (unsigned int *)&g_swTimeoutUnit);
	timeout->m_timeoutFlags[0] = 1;
	return 1;
}

extern "C" int swTimeoutInitCopy02(void *self)
{
	SwTimeoutThread *timeout = (SwTimeoutThread *)self;

	swTimeWindowInitCopy(self, &timeout->m_timeoutWords[2], (int *)&timeout->m_timeoutWords[3],
			     (unsigned int *)&g_swTimeoutDurations[1],
			     (unsigned int *)&g_swTimeoutUnit);
	timeout->m_timeoutFlags[1] = 1;
	return 1;
}

extern "C" int swTimeoutInitCopy03(void *self)
{
	SwTimeoutThread *timeout = (SwTimeoutThread *)self;

	swTimeWindowInitCopy(self, &timeout->m_timeoutWords[4], (int *)&timeout->m_timeoutWords[5],
			     (unsigned int *)&g_swTimeoutDurations[2],
			     (unsigned int *)&g_swTimeoutUnit);
	timeout->m_timeoutFlags[2] = 1;
	return 1;
}

extern "C" int swTimeoutInitCopy04(void *self)
{
	SwTimeoutThread *timeout = (SwTimeoutThread *)self;

	swTimeWindowInitCopy(self, &timeout->m_timeoutWords[6], (int *)&timeout->m_timeoutWords[7],
			     (unsigned int *)&g_swTimeoutDurations[3],
			     (unsigned int *)&g_swTimeoutUnit);
	timeout->m_timeoutFlags[3] = 1;
	return 1;
}

extern "C" int swTimeoutInitCopy05(void *self)
{
	SwTimeoutThread *timeout = (SwTimeoutThread *)self;

	swTimeWindowInitCopy(self, &timeout->m_timeoutWords[8], (int *)&timeout->m_timeoutWords[9],
			     (unsigned int *)&g_swTimeoutDurations[4],
			     (unsigned int *)&g_swTimeoutUnit);
	timeout->m_timeoutFlags[4] = 1;
	return 1;
}

extern "C" int swTimeoutInitCopy06(void *self)
{
	SwTimeoutThread *timeout = (SwTimeoutThread *)self;

	swTimeWindowInitCopy(self, &timeout->m_timeoutWords[10], (int *)&timeout->m_timeoutWords[11],
			     (unsigned int *)&g_swTimeoutDurations[5],
			     (unsigned int *)&g_swTimeoutUnit);
	timeout->m_timeoutFlags[5] = 1;
	return 1;
}

extern "C" int swTimeoutInitCopy07(void *self)
{
	SwTimeoutThread *timeout = (SwTimeoutThread *)self;

	swTimeWindowInitCopy(self, &timeout->m_timeoutWords[12], (int *)&timeout->m_timeoutWords[13],
			     (unsigned int *)&g_swTimeoutDurations[6],
			     (unsigned int *)&g_swTimeoutUnit);
	timeout->m_timeoutFlags[6] = 1;
	return 1;
}

extern "C" int swTimeoutInitCopy08(void *self)
{
	SwTimeoutThread *timeout = (SwTimeoutThread *)self;

	swTimeWindowInitCopy(self, &timeout->m_timeoutWords[14], (int *)&timeout->m_timeoutWords[15],
			     (unsigned int *)&g_swTimeoutDurations[7],
			     (unsigned int *)&g_swTimeoutUnit);
	timeout->m_timeoutFlags[7] = 1;
	return 1;
}

extern "C" int swTimeoutInitCopy09(void *self)
{
	SwTimeoutThread *timeout = (SwTimeoutThread *)self;

	swTimeWindowInitCopy(self, &timeout->m_timeoutWords[16], (int *)&timeout->m_timeoutWords[17],
			     (unsigned int *)&g_swTimeoutDurations[8],
			     (unsigned int *)&g_swTimeoutUnit);
	timeout->m_timeoutFlags[8] = 1;
	return 1;
}

extern "C" int swTimeoutInitCopy10(void *self)
{
	SwTimeoutThread *timeout = (SwTimeoutThread *)self;

	swTimeWindowInitCopy(self, &timeout->m_timeoutExtra[0].start, (int *)&timeout->m_timeoutExtra[0].end,
			     (unsigned int *)&g_swTimeoutDurations[9],
			     (unsigned int *)&g_swTimeoutUnit);
	timeout->m_timeoutExtra[0].flag = 1;
	return 1;
}

extern "C" int swTimeoutInitCopy11(void *self)
{
	SwTimeoutThread *timeout = (SwTimeoutThread *)self;

	swTimeWindowInitCopy(self, &timeout->m_timeoutExtra[1].start, (int *)&timeout->m_timeoutExtra[1].end,
			     (unsigned int *)&g_swTimeoutDurations[10],
			     (unsigned int *)&g_swTimeoutUnit);
	timeout->m_timeoutExtra[1].flag = 1;
	return 1;
}

extern "C" int swTimeoutInitCopy12(void *self)
{
	SwTimeoutThread *timeout = (SwTimeoutThread *)self;

	swTimeWindowInitCopy(self, &timeout->m_timeoutExtra[2].start, (int *)&timeout->m_timeoutExtra[2].end,
			     (unsigned int *)&g_swTimeoutDurations[11],
			     (unsigned int *)&g_swTimeoutUnit);
	timeout->m_timeoutExtra[2].flag = 1;
	return 1;
}

extern "C" int swTimeoutStateAdvanceCopy01(void *self)
{
	SwTimeoutThread *timeout = (SwTimeoutThread *)self;
	int result = (int)timeout->m_value;

	if (result == 1) {
		swTimeoutInitCopy01(self);
		swTimeoutInitCopy02(self);
		timeout->m_value = 0x10000;
		return 0x10000;
	}
	return result;
}


extern "C" int swTimeoutStateAdvanceCopy02(void *self)
{
	SwTimeoutThread *timeout = (SwTimeoutThread *)self;
	int result = (int)timeout->m_value;

	if (result == 4) {
		swTimeoutInitCopy05(self);
		timeout->m_value = 0x80000;
		return 0x80000;
	}
	return result;
}

extern "C" int swTimeoutStateAdvanceCopy03(void *self)
{
	SwTimeoutThread *timeout = (SwTimeoutThread *)self;
	int result = (int)timeout->m_value;

	if (result == 0x100000) {
		swByteClearCopy07(self);
		swTimeoutInitCopy07(self);
		timeout->m_value = 0x200000;
		return 0x200000;
	}
	return result;
}

extern "C" int swTimeoutStateAdvanceCopy04(void *self)
{
	SwTimeoutThread *timeout = (SwTimeoutThread *)self;
	int result;

	if (timeout->m_value == 0x80000) {
		swByteClearCopy06(self);
		swTimeoutInitCopy06(self);
		timeout->m_value = 0x100000;
		return 0x100000;
	}
	result = (int)timeout->m_value;
	if (result == 0x200000) {
		swByteClearCopy08(self);
		swTimeoutInitCopy06(self);
		timeout->m_value = 0x100000;
		return 0x100000;
	}
	return result;
}

extern "C" int swTimeoutStateAdvanceCopy05(void *self, unsigned char flag)
{
	SwTimeoutThread *timeout = (SwTimeoutThread *)self;
	int result = (int)timeout->m_value;

	if (result == 2) {
		if (flag != 0) {
			swTimeoutInitCopy03(self);
			swTimeoutInitCopy10(self);
			timeout->m_value = 0x1000000;
			return 0x1000000;
		}
		swTimeoutInitCopy03(self);
		swTimeoutInitCopy04(self);
		timeout->m_value = 0x40000;
		return 0x40000;
	}
	return result;
}

extern "C" int swTimeoutStateAdvanceCopy06(void *self, unsigned char flag)
{
	SwTimeoutThread *timeout = (SwTimeoutThread *)self;
	int result = (int)timeout->m_value;

	if (result == 0x200000) {
		if (flag != 0) {
			swByteClearCopy08(self);
			swTimeoutInitCopy11(self);
			timeout->m_value = 0x2000000;
			return 0x2000000;
		}
		swByteClearCopy08(self);
		swTimeoutInitCopy08(self);
		timeout->m_value = 0x400000;
		return 0x400000;
	}
	return result;
}

extern "C" int swTimeoutStateAdvanceCopy07(void *self, unsigned char flag)
{
	SwTimeoutThread *timeout = (SwTimeoutThread *)self;
	int result;

	if (flag != 0) {
		result = (int)timeout->m_value;
		if (result == 0x1000000) {
			swByteClearCopy04(self);
			swByteClearCopy11(self);
			timeout->m_value = 4;
			return 4;
		}
	} else {
		result = (int)timeout->m_value;
		if (result == 0x40000) {
			swByteClearCopy04(self);
			swByteClearCopy05(self);
			timeout->m_value = 4;
			return 4;
		}
	}
	return result;
}

int SwTimeoutThread::clearTimeoutFlags()
{
	swByteClearCopy02(this);
	swByteClearCopy03(this);
	swByteClearCopy05(this);
	swByteClearCopy04(this);
	swByteClearCopy06(this);
	swByteClearCopy07(this);
	swByteClearCopy08(this);
	swByteClearCopy09(this);
	swByteClearCopy10(this);
	swByteClearCopy11(this);
	swByteClearCopy12(this);
	return swByteClearCopy13(this);
}

extern const int g_swInvalidFd = -1;
