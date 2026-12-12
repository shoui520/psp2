/*
 * DTCPIP-SW OSAL C++ implementation: SwNetAddress, SwListBase,
 * SwMutex, SwCondition, SwSocket hierarchy, SwThread, and utilities.
 */

#include "sw_osal_cpp.h"
#include "../ake/sw_ake_transport.h"
#include "../ake/sw_ake_packet.h"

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

SwListIterator SwListBase::erase(SwListIterator it)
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
	return out.set(host, swHtons(sa.in.sin_port));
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
	return out.set(host, swHtons(sa.in.sin_port));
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
	sa.in.sin_port = swHtons(port);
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
		sa.in.sin_port = swHtons(addr.port());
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

/* a no-op here: the priority comes from the thread type at spawn time */
int SwThread::setPriority(int priority)
{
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

uint32_t swHtonl(uint32_t val)
{
	return (val << 24) | ((val & 0x0000FF00u) << 8) |
	       ((val & 0x00FF0000u) >> 8) | (val >> 24);
}

uint16_t swHtons(uint16_t val)
{
	return (uint16_t)(((val << 8) & 0xff00u) | ((val >> 8) & 0xffu));
}

uint32_t swNtohl(uint32_t val)
{
	return (val << 24) | ((val & 0x0000FF00u) << 8) |
	       ((val & 0x00FF0000u) >> 8) | (val >> 24);
}

uint16_t swNtohs(uint16_t val)
{
	return (uint16_t)(((val << 8) & 0xff00u) | ((val >> 8) & 0xffu));
}

static int swOsalSleepMs(int ms)
{
	return sceKernelDelayThread((SceUInt32)(1000 * ms));
}

extern "C" int g_swTimeoutPollMs = 50;

int swSleepMs(int ms)
{
	return swOsalSleepMs(ms);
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

static uint32_t swOsalGetTickMs(void)
{
	SceRtcTick tick;
	sceRtcGetCurrentTick(&tick);
	return (uint32_t)(tick.tick / 1000ULL);
}

uint32_t swGetTickMs(void)
{
	uint32_t ms = swOsalGetTickMs();

	return ms;
}

/* platform layer start-up and shutdown, run by a static object */
int swOsalInit(void);
void swOsalTerm(void);

class SwOsalInitializer {
public:
	SwOsalInitializer()
	{
		m_initialized = 1;
		if (swOsalInit() != 0)
			m_initialized = 0;
	}

	~SwOsalInitializer()
	{
		if (m_initialized)
			swOsalTerm();
	}

private:
	int m_initialized;
};

static SwOsalInitializer s_swOsalInitializer;

int swOsalInit(void)
{
	return 0;
}

void swOsalTerm(void)
{
}

/* timeout table: 12 start/end pairs with a per-slot enable byte */
extern "C" const uint32_t g_swTimeoutDurations[12];
extern "C" const uint32_t g_swTimeoutUnit;


/* AKE frame and packet constants, in the order Sony laid them out */
const uint16_t g_swAkeControlLength = 8;
extern "C" const uint32_t g_swAkeAkeHeaderSize = 7;
const uint32_t g_swAkeControlMinLength = 2;
const uint64_t SW_AKE_CHALLENGE_CMD = 0x1ull;
const uint64_t SW_AKE_RESPONSE_CMD = 0x2ull;
const uint64_t SW_AKE_EXCHANGE_KEY_CMD = 0x4ull;
const uint64_t SW_AKE_SRM_CMD = 0x8ull;
const uint64_t SW_AKE_AKE_CANCEL_CMD = 0x10ull;
const uint64_t SW_AKE_CONTENT_KEY_REQ_CMD = 0x20ull;
const uint64_t SW_AKE_STATUS_CMD = 0x40ull;
const uint64_t SW_AKE_RTT_READY_CMD = 0x80ull;
const uint64_t SW_AKE_RTT_SETUP_CMD = 0x100ull;
const uint64_t SW_AKE_RTT_TEST_CMD = 0x200ull;
const uint64_t SW_AKE_RTT_VERIFY_CMD = 0x400ull;
const uint64_t SW_AKE_BG_RTT_INITIATE_CMD = 0x800ull;
const uint64_t SW_AKE_CONT_KEY_CONF_CMD = 0x1000ull;
const uint64_t SW_AKE_CHALLENGE_RSP = 0x10000ull;
const uint64_t SW_AKE_RESPONSE_RSP = 0x20000ull;
const uint64_t SW_AKE_EXCHANGE_KEY_RSP = 0x40000ull;
const uint64_t SW_AKE_SRM_RSP = 0x80000ull;
const uint64_t SW_AKE_AKE_CANCEL_RSP = 0x100000ull;
const uint64_t SW_AKE_CONTENT_KEY_REQ_RSP = 0x200000ull;
const uint64_t SW_AKE_STATUS_RSP = 0x400000ull;
const uint64_t SW_AKE_REJECTED_RSP = 0x1000000ull;
const uint64_t SW_AKE_RTT_READY_RSP = 0x2000000ull;
const uint64_t SW_AKE_RTT_SETUP_RSP = 0x4000000ull;
const uint64_t SW_AKE_RTT_TEST_RSP = 0x8000000ull;
const uint64_t SW_AKE_RTT_VERIFY_RSP = 0x10000000ull;
const uint64_t SW_AKE_BG_RTT_INITIATE_RSP = 0x20000000ull;
const uint64_t SW_AKE_CONT_KEY_CONF_RSP = 0x40000000ull;
const uint64_t SW_AKE_RESPONSE2_CMD = 0x2000ull;
const uint64_t SW_AKE_CAPABILITY_REQ_CMD = 0x4000ull;
const uint64_t SW_AKE_RESPONSE2_RSP = 0x8000ull;
const uint64_t SW_AKE_CAPABILITY_REQ_RSP = 0x80000000ull;
const uint64_t SW_AKE_MV_INITIATE_RSP_CMD = 0x100000000ull;
const uint64_t SW_AKE_MV_EXCHANGE_KEY_CMD = 0x200000000ull;
const uint64_t SW_AKE_MV_CONT_KEY_CONF_CMD = 0x400000000ull;
const uint64_t SW_AKE_MV_CANCEL_CMD = 0x800000000ull;
const uint64_t SW_AKE_MV_FINALIZE_CMD = 0x1000000000ull;
const uint64_t SW_AKE_MV_COMPLETE_CMD = 0x2000000000ull;
const uint64_t SW_AKE_MV_INITIATE_RSP_RSP = 0x4000000000ull;
const uint64_t SW_AKE_MV_EXCHANGE_KEY_RSP = 0x8000000000ull;
const uint64_t SW_AKE_MV_CONT_KEY_CONF_RSP = 0x10000000000ull;
const uint64_t SW_AKE_MV_CANCEL_RSP = 0x20000000000ull;
const uint64_t SW_AKE_MV_FINALIZE_RSP = 0x40000000000ull;
const uint64_t SW_AKE_MV_COMPLETE_RSP = 0x80000000000ull;
const uint64_t SW_AKE_MV_INITIATE_CMD = 0x100000000000ull;
const uint8_t SwAkeFrameBase::TYPE = 1;
extern "C" const uint32_t g_swAkeFrameHeaderSize = 4;
const uint8_t SwAkeCommand::STATUS = 0xf;
const uint16_t SwAkeStatusCmd::LENGTH = 8;
const uint8_t SwAkeStatusCmd::CTYPE = 1;
const uint16_t SwAkeBgRttInitiateCmd::LENGTH = 8;
const uint8_t SwAkeBgRttInitiateCmd::SUBFUNCTION = 0x90;
const uint16_t SwAkeCancelCmd::LENGTH = 8;
const uint8_t SwAkeCancelCmd::SUBFUNCTION = 0xc0;
const uint16_t SwAkeMvInitiateCmd::LENGTH = 0x34;
const uint8_t SwAkeMvInitiateCmd::SUBFUNCTION = 0x20;
const uint16_t SwAkeCapabilityReqCmd::LENGTH = 8;
const uint8_t SwAkeCapabilityReqCmd::SUBFUNCTION = 0x82;
const uint16_t SwAkeChallengeCmd::LENGTH = 0x70;
const uint8_t SwAkeChallengeCmd::SUBFUNCTION = 1;
const uint32_t SwAkeChallengeCmd::BODY_LENGTH = 0x68;
const uint16_t SwAkeContKeyConfCmd::LENGTH = 0x22;
const uint8_t SwAkeContKeyConfCmd::SUBFUNCTION = 0x13;
const uint32_t SwAkeContKeyConfCmd::BODY_LENGTH = 0x1a;
const uint16_t SwAkeContentKeyReqCmd::LENGTH = 8;
const uint8_t SwAkeContentKeyReqCmd::SUBFUNCTION = 0x80;
const uint16_t SwAkeExchangeKeyCmd::LENGTH = 0x16;
const uint8_t SwAkeExchangeKeyCmd::SUBFUNCTION = 3;
const uint32_t SwAkeExchangeKeyCmd::LABEL_SIZE = 1;
const uint32_t SwAkeExchangeKeyCmd::CIPHER_ALGORITHM_SIZE = 1;
const uint32_t SwAkeExchangeKeyCmd::KEY_SIZE = 12;
const uint32_t SwAkeExchangeKeyCmd::BODY_LENGTH = 0xe;
const uint16_t SwAkeMvCancelCmd::LENGTH = 9;
const uint8_t SwAkeMvCancelCmd::SUBFUNCTION = 0x28;
const uint32_t SwAkeMvCancelCmd::BODY_LENGTH = 1;
const uint16_t SwAkeMvContKeyConfCmd::LENGTH = 0x23;
const uint8_t SwAkeMvContKeyConfCmd::SUBFUNCTION = 0x24;
const uint32_t SwAkeMvContKeyConfCmd::BODY_LENGTH = 0x1b;
const uint16_t SwAkeMvCompleteCmd::LENGTH = 9;
const uint8_t SwAkeMvCompleteCmd::SUBFUNCTION = 0x23;
const uint32_t SwAkeMvCompleteCmd::BODY_LENGTH = 1;
const uint16_t SwAkeMvExchangeKeyCmd::LENGTH = 0x16;
const uint8_t SwAkeMvExchangeKeyCmd::SUBFUNCTION = 0x21;
const uint32_t SwAkeMvExchangeKeyCmd::LABEL_SIZE = 1;
const uint32_t SwAkeMvExchangeKeyCmd::CIPHER_ALGORITHM_SIZE = 1;
const uint32_t SwAkeMvExchangeKeyCmd::KEY_SIZE = 12;
const uint32_t SwAkeMvExchangeKeyCmd::BODY_LENGTH = 0xe;
const uint16_t SwAkeMvFinalizeCmd::LENGTH = 0x1b;
const uint8_t SwAkeMvFinalizeCmd::SUBFUNCTION = 0x22;
const uint32_t SwAkeMvFinalizeCmd::BODY_LENGTH = 0x13;
const uint16_t SwAkeMvInitiateRspCmd::LENGTH = 8;
const uint8_t SwAkeMvInitiateRspCmd::SUBFUNCTION = 0xa0;
const uint16_t SwAkeResponseCmd::LENGTH = 0x5b;
const uint8_t SwAkeResponseCmd::SUBFUNCTION = 2;
const uint32_t SwAkeResponseCmd::BODY_LENGTH = 0x53;
const uint16_t SwAkeResponse2Cmd::LENGTH = 0x64;
const uint8_t SwAkeResponse2Cmd::SUBFUNCTION = 5;
const uint32_t SwAkeResponse2Cmd::BODY_LENGTH = 0x5c;
const uint16_t SwAkeRttReadyCmd::LENGTH = 8;
const uint8_t SwAkeRttReadyCmd::SUBFUNCTION = 0x91;
const uint16_t SwAkeRttSetupCmd::LENGTH = 0xa;
const uint8_t SwAkeRttSetupCmd::SUBFUNCTION = 0x11;
const uint32_t SwAkeRttSetupCmd::BODY_LENGTH = 2;
const uint16_t SwAkeRttTestCmd::LENGTH = 0x12;
const uint8_t SwAkeRttTestCmd::SUBFUNCTION = 0x12;
const uint32_t SwAkeRttTestCmd::BODY_LENGTH = 0xa;
const uint16_t SwAkeRttVerifyCmd::LENGTH = 8;
const uint8_t SwAkeRttVerifyCmd::SUBFUNCTION = 0x92;
const uint8_t SwAkeSrmCmd::SUBFUNCTION = 4;
const uint8_t SwAkeResponse::CTYPE = 9;
const uint16_t SwAkeStatusRsp::LENGTH = 8;
const uint8_t SwAkeStatusRsp::CTYPE = 0xc;
const uint8_t SwAkeStatusRsp::SUBFUNCTION = 0xff;
const uint8_t SwAkeStatusRsp::DEPENDENT = 0xff;
const uint8_t SwAkeStatusRsp::AKE_LABEL = 0xff;
const uint8_t SwAkeStatusRsp::NUMBER = 0xf;
const uint8_t SwAkeStatusRsp::STATUS = 1;
const uint16_t SwAkeBgRttInitiateRsp::LENGTH = 8;
const uint8_t SwAkeBgRttInitiateRsp::SUBFUNCTION = 0x90;
const uint8_t SwAkeBgRttInitiateRsp::DEPENDENT = 1;
const uint16_t SwAkeCancelRsp::LENGTH = 8;
const uint8_t SwAkeCancelRsp::SUBFUNCTION = 0xc0;
const uint8_t SwAkeCancelRsp::DEPENDENT = 1;
const uint16_t SwAkeCapabilityReqRsp::LENGTH = 0xc;
const uint8_t SwAkeCapabilityReqRsp::SUBFUNCTION = 0x82;
const uint16_t SwAkeChallengeRsp::LENGTH = 8;
const uint8_t SwAkeChallengeRsp::SUBFUNCTION = 1;
const uint8_t SwAkeChallengeRsp::DEPENDENT = 1;
const uint16_t SwAkeContKeyConfRsp::LENGTH = 0x22;
const uint8_t SwAkeContKeyConfRsp::SUBFUNCTION = 0x13;
const uint16_t SwAkeContentKeyReqRsp::LENGTH = 0x14;
const uint8_t SwAkeContentKeyReqRsp::SUBFUNCTION = 0x80;
const uint16_t SwAkeExchangeKeyRsp::LENGTH = 8;
const uint8_t SwAkeExchangeKeyRsp::SUBFUNCTION = 3;
const uint16_t SwAkeMvCancelRsp::LENGTH = 9;
const uint8_t SwAkeMvCancelRsp::SUBFUNCTION = 0x28;
const uint8_t SwAkeMvCancelRsp::DEPENDENT = 1;
const uint16_t SwAkeMvContKeyConfRsp::LENGTH = 0x23;
const uint8_t SwAkeMvContKeyConfRsp::SUBFUNCTION = 0x24;
const uint32_t SwAkeMvContKeyConfRsp::BODY_LENGTH = 27;
const uint32_t SwAkeMvContKeyConfRsp::COUNTER_SIZE = 8;
const uint32_t SwAkeMvContKeyConfRsp::CONTENT_NONCE_SIZE = 8;
const uint32_t SwAkeMvContKeyConfRsp::MAC_SIZE = 10;
const uint32_t SwAkeMvContKeyConfRsp::MOVE_FLAG_SIZE = 1;
const uint16_t SwAkeMvCompleteRsp::LENGTH = 9;
const uint8_t SwAkeMvCompleteRsp::SUBFUNCTION = 0x23;
const uint16_t SwAkeMvExchangeKeyRsp::LENGTH = 8;
const uint8_t SwAkeMvExchangeKeyRsp::SUBFUNCTION = 0x21;
const uint16_t SwAkeMvFinalizeRsp::LENGTH = 0x1b;
const uint8_t SwAkeMvFinalizeRsp::SUBFUNCTION = 0x22;
const uint16_t SwAkeMvInitiateRspRsp::LENGTH = 8;
const uint8_t SwAkeMvInitiateRspRsp::SUBFUNCTION = 0xa0;
const uint8_t SwAkeControlFrame::CTYPE = 8;
const uint16_t SwAkeRejectedRsp::LENGTH = 8;
const uint8_t SwAkeRejectedRsp::CTYPE = 0xa;
const uint8_t SwAkeRejectedRsp::ANY_OTHER_ERROR = 7;
const uint8_t SwAkeRejectedRsp::NO_MORE_AUTHENTICATION = 1;
const uint8_t SwAkeRejectedRsp::AUTHENTICATION_FAILED = 2;
const uint8_t SwAkeRejectedRsp::NO_INFORMATION = 15;
const uint16_t SwAkeResponseRsp::LENGTH = 8;
const uint8_t SwAkeResponseRsp::SUBFUNCTION = 2;
const uint8_t SwAkeResponseRsp::DEPENDENT = 1;
const uint16_t SwAkeResponse2Rsp::LENGTH = 8;
const uint8_t SwAkeResponse2Rsp::SUBFUNCTION = 5;
const uint8_t SwAkeResponse2Rsp::DEPENDENT = 1;
const uint16_t SwAkeRttReadyRsp::LENGTH = 8;
const uint8_t SwAkeRttReadyRsp::SUBFUNCTION = 0x91;
const uint8_t SwAkeRttReadyRsp::EXCHANGE_KEY = 8;
const uint8_t SwAkeRttReadyRsp::DEPENDENT = 1;
const uint16_t SwAkeRttSetupRsp::LENGTH = 0xa;
const uint8_t SwAkeRttSetupRsp::SUBFUNCTION = 0x11;
const uint8_t SwAkeRttSetupRsp::EXCHANGE_KEY = 8;
const uint16_t SwAkeRttTestRsp::LENGTH = 0x12;
const uint8_t SwAkeRttTestRsp::SUBFUNCTION = 0x12;
const uint8_t SwAkeRttTestRsp::EXCHANGE_KEY = 8;
const uint16_t SwAkeRttVerifyRsp::LENGTH = 0x12;
const uint8_t SwAkeRttVerifyRsp::SUBFUNCTION = 0x92;
const uint8_t SwAkeRttVerifyRsp::EXCHANGE_KEY = 8;
const uint16_t SwAkeSrmRsp::LENGTH = 8;
const uint8_t SwAkeSrmRsp::SUBFUNCTION = 4;
const uint8_t SwAkeSrmRsp::AKE_PROCEDURE = 4;
const uint8_t SwAkeSrmRsp::DEPENDENT = 1;
const uint8_t SwAkePacket::CATEGORY = 0;
const uint8_t SwAkePacket::AKE_ID = 0;
uint8_t g_swAkeStrictCheck = 0;
const uint64_t SW_AKE_NO_PACKET = 0;
const uint8_t SwAkeFrameBase::RESERVED = 0;
const uint8_t SwAkeCommand::CTYPE = 0;
const uint8_t SwAkeCommand::NUMBER = 0;
const uint32_t SwAkeStatusCmd::BODY_LENGTH = 0;
const uint32_t SwAkeBgRttInitiateCmd::BODY_LENGTH = 0;
const uint8_t SwAkeCancelCmd::DEPENDENT_HIGH = 0;
const uint32_t SwAkeCancelCmd::BODY_LENGTH = 0;
const uint32_t SwAkeCapabilityReqCmd::BODY_LENGTH = 0;
const uint8_t SwAkeChallengeCmd::DEPENDENT_HIGH = 0;
const uint8_t SwAkeContKeyConfCmd::AKE_PROCEDURE = 0;
const uint8_t SwAkeContKeyConfCmd::EXCHANGE_KEY = 0;
const uint8_t SwAkeContKeyConfCmd::DEPENDENT = 0;
const uint8_t SwAkeContKeyConfCmd::AKE_LABEL = 0;
const uint8_t SwAkeMvCancelCmd::AKE_PROCEDURE = 0;
const uint8_t SwAkeMvCancelCmd::EXCHANGE_KEY = 0;
const uint8_t SwAkeMvCancelCmd::DEPENDENT_HIGH = 0;
const uint8_t SwAkeMvCancelCmd::AKE_LABEL = 0;
const uint8_t SwAkeMvContKeyConfCmd::AKE_PROCEDURE = 0;
const uint8_t SwAkeMvContKeyConfCmd::EXCHANGE_KEY = 0;
const uint8_t SwAkeMvContKeyConfCmd::DEPENDENT = 0;
const uint8_t SwAkeMvContKeyConfCmd::AKE_LABEL = 0;
const uint8_t SwAkeMvCompleteCmd::AKE_PROCEDURE = 0;
const uint8_t SwAkeMvCompleteCmd::EXCHANGE_KEY = 0;
const uint8_t SwAkeMvCompleteCmd::DEPENDENT = 0;
const uint8_t SwAkeMvCompleteCmd::AKE_LABEL = 0;
const uint8_t SwAkeMvFinalizeCmd::AKE_PROCEDURE = 0;
const uint8_t SwAkeMvFinalizeCmd::EXCHANGE_KEY = 0;
const uint8_t SwAkeMvFinalizeCmd::DEPENDENT = 0;
const uint8_t SwAkeMvFinalizeCmd::AKE_LABEL = 0;
const uint8_t SwAkeMvInitiateRspCmd::AKE_PROCEDURE = 0;
const uint8_t SwAkeMvInitiateRspCmd::EXCHANGE_KEY = 0;
const uint8_t SwAkeMvInitiateRspCmd::DEPENDENT = 0;
const uint32_t SwAkeMvInitiateRspCmd::BODY_LENGTH = 0;
const uint8_t SwAkeResponseCmd::DEPENDENT_HIGH = 0;
const uint8_t SwAkeResponseCmd::RESERVED_BITS = 0;
const uint8_t SwAkeResponse2Cmd::DEPENDENT_HIGH = 0;
const uint8_t SwAkeResponse2Cmd::RESERVED_BITS = 0;
const uint32_t SwAkeResponse2Cmd::CAPABILITY_HIGH = 0;
const uint8_t SwAkeRttReadyCmd::DEPENDENT_HIGH = 0;
const uint32_t SwAkeRttReadyCmd::BODY_LENGTH = 0;
const uint32_t SwAkeRttVerifyCmd::BODY_LENGTH = 0;
const uint8_t SwAkeSrmCmd::EXCHANGE_KEY = 0;
const uint8_t SwAkeSrmCmd::DEPENDENT_HIGH = 0;
const uint8_t SwAkeResponse::NUMBER = 0;
const uint8_t SwAkeResponse::STATUS = 0;
const uint8_t SwAkeStatusRsp::STATUS_NONE = 0;
const uint8_t SwAkeBgRttInitiateRsp::AKE_PROCEDURE = 0;
const uint8_t SwAkeBgRttInitiateRsp::EXCHANGE_KEY = 0;
const uint8_t SwAkeBgRttInitiateRsp::DEPENDENT_NONE = 0;
const uint8_t SwAkeCancelRsp::DEPENDENT_NONE = 0;
const uint8_t SwAkeCapabilityReqRsp::AKE_PROCEDURE = 0;
const uint8_t SwAkeCapabilityReqRsp::EXCHANGE_KEY = 0;
const uint8_t SwAkeCapabilityReqRsp::DEPENDENT_HIGH = 0;
const uint8_t SwAkeCapabilityReqRsp::AKE_LABEL = 0;
const uint32_t SwAkeCapabilityReqRsp::CAPABILITY_HIGH = 0;
const uint8_t SwAkeChallengeRsp::DEPENDENT_NONE = 0;
const uint8_t SwAkeContKeyConfRsp::AKE_PROCEDURE = 0;
const uint8_t SwAkeContKeyConfRsp::EXCHANGE_KEY = 0;
const uint8_t SwAkeContKeyConfRsp::DEPENDENT = 0;
const uint8_t SwAkeContKeyConfRsp::AKE_LABEL = 0;
const uint8_t SwAkeContentKeyReqRsp::AKE_PROCEDURE = 0;
const uint8_t SwAkeContentKeyReqRsp::EXCHANGE_KEY = 0;
const uint8_t SwAkeContentKeyReqRsp::DEPENDENT = 0;
const uint8_t SwAkeContentKeyReqRsp::AKE_LABEL = 0;
const uint8_t SwAkeContentKeyReqRsp::CIPHER_ALGORITHM = 0;
const uint8_t SwAkeContentKeyReqRsp::RESERVED_BYTE = 0;
const uint8_t SwAkeContentKeyReqRsp::RESERVED_FLAGS = 0;
const uint8_t SwAkeExchangeKeyRsp::DEPENDENT = 0;
const uint8_t SwAkeMvCancelRsp::AKE_PROCEDURE = 0;
const uint8_t SwAkeMvCancelRsp::EXCHANGE_KEY = 0;
const uint8_t SwAkeMvCancelRsp::DEPENDENT_NONE = 0;
const uint8_t SwAkeMvCancelRsp::AKE_LABEL = 0;
const uint8_t SwAkeMvContKeyConfRsp::AKE_PROCEDURE = 0;
const uint8_t SwAkeMvContKeyConfRsp::EXCHANGE_KEY = 0;
const uint8_t SwAkeMvContKeyConfRsp::DEPENDENT = 0;
const uint8_t SwAkeMvContKeyConfRsp::AKE_LABEL = 0;
const uint8_t SwAkeMvCompleteRsp::AKE_PROCEDURE = 0;
const uint8_t SwAkeMvCompleteRsp::EXCHANGE_KEY = 0;
const uint8_t SwAkeMvCompleteRsp::DEPENDENT = 0;
const uint8_t SwAkeMvCompleteRsp::AKE_LABEL = 0;
const uint8_t SwAkeMvExchangeKeyRsp::DEPENDENT = 0;
const uint8_t SwAkeMvFinalizeRsp::AKE_PROCEDURE = 0;
const uint8_t SwAkeMvFinalizeRsp::EXCHANGE_KEY = 0;
const uint8_t SwAkeMvFinalizeRsp::DEPENDENT = 0;
const uint8_t SwAkeMvFinalizeRsp::AKE_LABEL = 0;
const uint8_t SwAkeMvInitiateRspRsp::AKE_PROCEDURE = 0;
const uint8_t SwAkeMvInitiateRspRsp::EXCHANGE_KEY = 0;
const uint8_t SwAkeMvInitiateRspRsp::DEPENDENT = 0;
const uint8_t SwAkeResponseRsp::DEPENDENT_NONE = 0;
const uint8_t SwAkeRttReadyRsp::EXCHANGE_KEY_NONE = 0;
const uint8_t SwAkeRttReadyRsp::DEPENDENT_NONE = 0;
const uint8_t SwAkeRttSetupRsp::EXCHANGE_KEY_NONE = 0;
const uint8_t SwAkeRttSetupRsp::DEPENDENT = 0;
const uint8_t SwAkeRttTestRsp::EXCHANGE_KEY_NONE = 0;
const uint8_t SwAkeRttTestRsp::DEPENDENT = 0;
const uint8_t SwAkeRttVerifyRsp::EXCHANGE_KEY_NONE = 0;
const uint8_t SwAkeRttVerifyRsp::DEPENDENT = 0;
const uint8_t SwAkeSrmRsp::EXCHANGE_KEY = 0;
const uint8_t SwAkeSrmRsp::DEPENDENT_NONE = 0;



extern const int g_swInvalidFd = -1;
