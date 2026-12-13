/*
 * DTCPIP-SW OSAL C++ foundation: strings, network addresses, lists,
 * mutex/condition primitives, TCP sockets, threads, and time utilities.
 */

#ifndef SW_OSAL_CPP_H
#define SW_OSAL_CPP_H

#include <stddef.h>
#include <stdint.h>
namespace std {
using ::size_t;
}
#include <new>
#include <scetypes.h>
#include <kernel/threadmgr.h>
#include <net.h>
#include "../dep/sw_dep_osal.h"

/* ---- C network and TTL helpers (sw_net_vita.c) ---- */
extern "C" {

struct SwFdSet {
	uint32_t bits[32];
};

int swNetSocketCreate(int *outSock, int domain, int type);
int swNetSocketCreateWithEpoll(int *outSock, int domain, int type, int *outEpoll);
int swNetSocketClose(int sock);
int swNetSocketCloseWithEpoll(int sock, int epollId);
int swNetSocketBind(int sock, const SceNetSockaddr *addr, unsigned int addrLen, int reuseAddr);
int swNetSocketListen(int sock, int backlog);
int swNetSocketAccept(int sock, SceNetSockaddr *addr, unsigned int *addrLen, int *outSock);
int swNetSocketSend(int sock, const void *buf, unsigned int len, int *outSent);
int swNetSocketRecv(int sock, void *buf, unsigned int len, int *outRecv);
int swNetSocketConnect(int sock, const SceNetSockaddr *addr, unsigned int addrLen);
int swNetSocketConnectTimeout(int sock, const SceNetSockaddr *addr, unsigned int addrLen,
			      int timeoutMs, int epollId, const int *cancelFlag);
int swNetGetSockName(int sock, SceNetSockaddr *addr, unsigned int *addrLen);
int swNetGetPeerName(int sock, SceNetSockaddr *addr, unsigned int *addrLen);
int swNetSetTcpNoDelay(int sock, int enable);
int swNetSetIpTtl(int sock, int ttl);
int SwMwNetResolveName(const char *text, unsigned short size, int kind, void *address);
int SwMwNetParseAddress(int kind, const char *text, void *address);
int SwMwNetFormatAddress(int kind, const void *address, char *text, int size);
int swNetWaitReadable(int sock, int timeoutMs, int epollId, const int *cancelFlag);
int swNetWaitWritable(int sock, int timeoutMs, int epollId, const int *cancelFlag);
int swNetSelect(int nfds, struct SwFdSet *readFds, struct SwFdSet *writeFds,
		int timeoutMs, const int *cancelFlag);

int swTtlOpenSink(int *outHandle, int sock);
int swTtlCloseSink(int handle);
int swTtlOpenSource(int *outHandle, int sock);
int swTtlOpenSourceWithCtx(void *unusedCtx, int *outHandle, int sock);
int swTtlGetPeerTtl(int handle, int *outTtl);
int swTtlCloseSource(int handle, int reserved);

} /* extern "C" */

class SwStringBuf;

/* ---- SwString (12 bytes) ---- */

class SwString {
public:
	friend bool operator==(const SwString &lhs, const SwString &rhs);

	SwString();
	SwString(const char *src);
	explicit SwString(size_t capacity);
	SwString(const SwString &other);
	virtual ~SwString();

	SwString &assign(const SwString &other);
	SwString &operator=(const char *src);
	SwString &operator+=(const SwString &other);
	SwString &operator+=(const char *src);
	const char *data() const;
	int reserve(size_t capacity);
	void swap(SwString &other);
	SwString &operator=(const SwString &other);
	SwString &assign(const char *src);
	SwString &assign(const char *src, size_t len);
	SwString &append(const char *src);
	SwString &append(const char *src, size_t len);
	char &operator[](size_t pos);
	const char &operator[](size_t pos) const;
	SwString &erase(size_t pos, size_t count);
	int compare(const char *other) const;
	size_t find(const char *needle, size_t pos) const;
	size_t find(char ch, size_t pos) const;
	SwString substr(size_t pos, size_t count) const;
	size_t find_last_of(const SwString &set, size_t pos) const;
	SwString &replace(size_t pos, size_t count, const char *src);
	SwString &replace(size_t pos, size_t count, const SwString &src,
			  size_t subpos, size_t sublen);
	SwString &insert(size_t pos, const SwString &src);
	size_t rfind(const SwString &needle, size_t pos) const;

	const char *c_str() const;
	size_t length() const;
	size_t size() const { return length(); }
	bool empty() const;
	bool hasBuf() const { return m_buf != NULL; }

private:
	void init(const char *src, size_t len);

	SwStringBuf *m_buf;
	char m_nul;
};

bool operator==(const SwString &lhs, const char *rhs);
bool operator==(const char *lhs, const SwString &rhs);
bool operator!=(const SwString &lhs, const SwString &rhs);
bool operator!=(const SwString &lhs, const char *rhs);
bool operator!=(const char *lhs, const SwString &rhs);
bool operator<(const SwString &lhs, const SwString &rhs);
bool operator<(const SwString &lhs, const char *rhs);
bool operator<(const char *lhs, const SwString &rhs);
bool operator<=(const SwString &lhs, const SwString &rhs);
bool operator<=(const SwString &lhs, const char *rhs);
bool operator<=(const char *lhs, const SwString &rhs);
bool operator>(const SwString &lhs, const SwString &rhs);
bool operator>(const SwString &lhs, const char *rhs);
bool operator>(const char *lhs, const SwString &rhs);
bool operator>=(const SwString &lhs, const SwString &rhs);
bool operator>=(const SwString &lhs, const char *rhs);
bool operator>=(const char *lhs, const SwString &rhs);
SwString operator+(const SwString &lhs, const SwString &rhs);
SwString operator+(const SwString &lhs, const char *rhs);
SwString operator+(const char *lhs, const SwString &rhs);

/* ---- SwStringBuf (28 bytes, 15-byte small-string optimization) ---- */

class SwStringBuf {
	friend class SwString;
	friend bool operator==(const SwString &lhs, const SwString &rhs);

public:
	SwStringBuf(const char *src, size_t len);
	SwStringBuf(size_t cap, const char *src, size_t len);

private:
	void init(size_t cap, const char *src, size_t len);

public:
	virtual ~SwStringBuf();

	SwStringBuf *clone() const;
	void assign(const char *src, size_t len);
	bool isInline() const { return m_capacity <= 15; }
	char *data() const { return isInline() ? const_cast<char *>(m_inline) : m_heap; }

private:
	size_t m_capacity;
	size_t m_length;
	union {
		char *m_heap;
		char m_inline[16];
	};
};

inline const char *SwString::c_str() const
{
	const char *result = NULL;

	if (m_buf != NULL)
		return m_buf->data();
	return result;
}

inline size_t SwString::length() const
{
	size_t result = 0;

	if (m_buf != NULL)
		return m_buf->m_length;
	return result;
}

inline bool SwString::empty() const
{
	bool result = true;

	if (m_buf != NULL)
		return m_buf->m_length == 0;
	return result;
}

/* ---- SwNetAddress (20 bytes) ---- */

class SwNetAddress {
public:
	SwNetAddress();
	__attribute__((always_inline)) SwNetAddress(const SwString &host,
						    uint16_t port)
		: m_host(host), m_port(port) {}
	SwNetAddress(const SwNetAddress &other)
		: m_host(other.m_host), m_port(other.m_port) {}
	virtual ~SwNetAddress();

	SwNetAddress &operator=(const SwNetAddress &other);

	int set(const SwString &host, uint16_t port);
	int get(SwString &outHost, uint16_t &outPort) const;
	SwString toString() const;
	int setHost(const SwString &host);
	int getHost(SwString &outHost) const;
	int setPort(uint16_t port);
	int getPort(uint16_t &outPort) const;
	bool isValid() const;
	bool isAnyHost() const;
	bool isLoopback() const;
	bool operator==(const SwNetAddress &other) const;
	__attribute__((always_inline)) uint16_t port() const { return m_port; }
	__attribute__((always_inline)) const SwString &host() const { return m_host; }

private:
	SwString m_host;
	uint16_t m_port;
	uint16_t m_reserved;
};

/* ---- SwScopedArray ---- */

template <typename T>
class SwScopedArray {
public:
	explicit SwScopedArray(size_t count);
	~SwScopedArray();
	T *get() const;

private:
	SwScopedArray(const SwScopedArray &);
	SwScopedArray &operator=(const SwScopedArray &);
	T *m_ptr;
};

/* ---- SwList<T> (doubly-linked circular sentinel list, pointer/uint32 elements) ---- */

/* ---- SwListBase: doubly-linked circular list of words with a sentinel
 * node, std::list-style, with four iterator classes. Everything is out of
 * line in sw_osal_cpp.cpp except the implicit iterator copy constructors. ---- */

/* list node (vtable 0x8109CED8) */
class SwListNode {
public:
	SwListNode();
	explicit SwListNode(const uintptr_t &value);
	virtual ~SwListNode() {}

	SwListNode *next;	/* 0x04 */
	SwListNode *prev;	/* 0x08 */
	uintptr_t value;	/* 0x0C */
};

/* link pair of the plain intrusive containers that embed the node first */
struct SwListLink {
	SwListLink *next;	/* 0x00 */
	SwListLink *prev;	/* 0x04 */
};

/* iterator (vtable 0x8109CEF8) */
class SwListIterator {
public:
	SwListIterator();
	explicit SwListIterator(SwListNode *node);
	virtual ~SwListIterator();

	bool operator==(const SwListIterator &other) const;
	bool operator!=(const SwListIterator &other) const;
	uintptr_t &operator*() const;
	SwListIterator &operator++();
	SwListIterator operator++(int);
	SwListIterator &operator--();
	SwListIterator operator--(int);
	SwListIterator &operator=(const SwListIterator &other);

	SwListNode *m_node;	/* 0x04 */
};

/* const iterator (vtable 0x8109CF08) */
class SwListConstIterator {
public:
	SwListConstIterator();
	explicit SwListConstIterator(SwListNode *node);
	SwListConstIterator(const SwListIterator &other);
	virtual ~SwListConstIterator();

	bool operator==(const SwListConstIterator &other) const;
	bool operator!=(const SwListConstIterator &other) const;
	const uintptr_t &operator*() const;
	SwListConstIterator &operator++();
	SwListConstIterator operator++(int);
	SwListConstIterator &operator--();
	SwListConstIterator operator--(int);
	SwListConstIterator &operator=(const SwListConstIterator &other);

	SwListNode *m_node;	/* 0x04 */
};

/* reverse iterator (vtable 0x8109CF18): ++ walks prev */
class SwListReverseIterator {
public:
	SwListReverseIterator();
	explicit SwListReverseIterator(SwListNode *node);
	virtual ~SwListReverseIterator();

	bool operator==(const SwListReverseIterator &other) const;
	bool operator!=(const SwListReverseIterator &other) const;
	uintptr_t &operator*() const;
	SwListReverseIterator &operator++();
	SwListReverseIterator operator++(int);
	SwListReverseIterator &operator--();
	SwListReverseIterator operator--(int);
	SwListReverseIterator &operator=(const SwListReverseIterator &other);

	SwListNode *m_node;	/* 0x04 */
};

/* const reverse iterator (vtable 0x8109CF28) */
class SwListConstReverseIterator {
public:
	SwListConstReverseIterator();
	explicit SwListConstReverseIterator(SwListNode *node);
	SwListConstReverseIterator(const SwListReverseIterator &other);
	virtual ~SwListConstReverseIterator();

	bool operator==(const SwListConstReverseIterator &other) const;
	bool operator!=(const SwListConstReverseIterator &other) const;
	const uintptr_t &operator*() const;
	SwListConstReverseIterator &operator++();
	SwListConstReverseIterator operator++(int);
	SwListConstReverseIterator &operator--();
	SwListConstReverseIterator operator--(int);
	SwListConstReverseIterator &operator=(const SwListConstReverseIterator &other);

	SwListNode *m_node;	/* 0x04 */
};

/* the DTCP move message the content object fills for MV_FINALIZE: the kxm label and
 * the three payload blocks (0x24 bytes, vtable 0x8109CF30) */
class SwMwMoveMessage {
public:
	SwMwMoveMessage();
	virtual ~SwMwMoveMessage();

	unsigned char label;		/* 0x04 */
	unsigned char key[8];		/* 0x05 */
	unsigned char first[10];	/* 0x0D */
	unsigned char second[10];	/* 0x17 */
};

/* list (vtable 0x8109CEE8) */
class SwListBase {
public:
	SwListBase();
	SwListBase(size_t count, uintptr_t value);
	explicit SwListBase(size_t count);
	SwListBase(const SwListBase &other);
	SwListBase(const SwListIterator &first, const SwListIterator &last);
	virtual ~SwListBase();
	SwListBase &operator=(const SwListBase &other);

	void assign(size_t count, const uintptr_t &value);
	void assign(const SwListIterator &first, const SwListIterator &last);
	SwListIterator begin();
	SwListConstIterator begin() const;
	SwListIterator end();
	SwListConstIterator end() const;
	SwListReverseIterator rbegin();
	SwListConstReverseIterator rbegin() const;
	SwListReverseIterator rend();
	SwListConstReverseIterator rend() const;
	bool empty() const;
	size_t size() const;
	size_t maxSize() const;
	void resize(int count, const uintptr_t &value);
	void resize(int count);
	uintptr_t &front();
	const uintptr_t &front() const;
	uintptr_t &back();
	const uintptr_t &back() const;
	int pushFront(const uintptr_t &val);
	int popFront();
	int pushBack(const uintptr_t &val);
	int popBack();
	SwListIterator insert(const SwListIterator &pos, const uintptr_t &value);
	void insertFill(const SwListIterator &pos, size_t count,
			const uintptr_t &value);
	void insertRange(const SwListIterator &pos, const SwListIterator &first,
			 const SwListIterator &last);
	SwListIterator erase(SwListIterator it);
	SwListIterator eraseRange(SwListIterator first,
				  const SwListIterator &last);
	void swap(SwListBase &other);
	void clear();
	void splice(const SwListIterator &pos, SwListBase &other);
	void splice(const SwListIterator &pos, SwListBase &other,
		    const SwListIterator &it);
	void splice(const SwListIterator &pos, SwListBase &other,
		    const SwListIterator &first, const SwListIterator &last);
	void remove(const uintptr_t &value);
	void unique();
	void merge(SwListBase &other);
	void reverse();

	bool less(const SwListBase &other) const;
	bool equals(const SwListBase &other) const;
	bool notEquals(const SwListBase &other) const;
	bool greater(const SwListBase &other) const;
	bool greaterOrEqual(const SwListBase &other) const;
	bool lessOrEqual(const SwListBase &other) const;

private:
	static void checkConsistency();
	SwListNode *allocNode();
	void destroyNode(SwListNode *node, bool sentinel);
	void linkSelf(SwListNode *node);
	void swapLinks(SwListNode *node);

	SwListNode *m_sentinel;	/* 0x04 */
};

void swap(SwListBase &lhs, SwListBase &rhs);

/* owned-object list with a value word and three state flags (vtable 0x8109CB04) */
class SwSinkAuthThread;

/* the authenticated sessions of one AKE id: the peers (SwAkeSessionEntry)
 * that completed under it, with the move label and key-expiry word of a
 * move session (vtable 0x8109CB04) */
class SwObjectList {
public:
	SwObjectList();
	explicit SwObjectList(int id);
	SwObjectList(int id, uint8_t label);
	SwObjectList(int id, uint8_t label, int keyExpire);
	virtual ~SwObjectList();

	uint32_t id() const;
	int add(const SwNetAddress &addr, uint8_t label, SwSinkAuthThread *session);
	int insert(const SwNetAddress &addr, uint8_t label, SwSinkAuthThread *session);
	int create(const SwNetAddress &addr, uint8_t label, SwSinkAuthThread *session);
	int release(const SwNetAddress &addr);
	int releaseIfKeyExpire(const SwNetAddress &addr, const uint32_t &keyExpire);
	int releaseFirst(const SwNetAddress &addr);
	int releaseIfLabel(const SwNetAddress &addr, const uint8_t &label);
	int find(const SwNetAddress &addr, uint8_t *outLabel,
		 SwSinkAuthThread **outSession) const;
	int findIfLabel(const SwNetAddress &addr, uint8_t label, uint8_t *outLabel,
			SwSinkAuthThread **outSession) const;
	size_t count() const;
	int collectAddresses(SwListBase &out) const;
	int setLabel(const SwNetAddress &addr, uint8_t label);
	int setLabelIfLabel(const SwNetAddress &addr, uint8_t label, uint8_t entryLabel);
	int attach(const SwNetAddress &addr, SwSinkAuthThread *session);
	int attachIfLabel(const SwNetAddress &addr, uint8_t label,
			  SwSinkAuthThread *session);
	int deactivate(const SwNetAddress &addr, uint8_t label);
	int detachAll();
	bool contains(const SwNetAddress &addr) const;
	virtual int sum() const;
	int releaseSession(SwSinkAuthThread *session) const;
	void abortSessions() const;
	int allStopped() const;
	uint8_t isActive() const;
	uint8_t getLabel(uint8_t *outLabel) const;
	bool labelMatches(const uint8_t &label) const;
	bool keyExpireMatches(const uint32_t &keyExpire) const;
	uint8_t state() const;

private:
	int m_id;		/* +0x04 */
	SwListBase m_entries;	/* +0x08 */
	uint8_t m_active;	/* +0x10 */
	uint8_t m_label;	/* +0x11 */
	int m_keyExpire;	/* +0x14 */
	uint8_t m_state;	/* +0x18 */
};

/* ---- SwMutex (48 bytes) & SwCondition (72 bytes) ---- */

class SwCondition;

class SwMutex {
public:
	SwMutex();
	virtual ~SwMutex();

	bool lock();
	bool unlock();
	int createCondition(SwCondition **outCond);
	SceKernelLwMutexWork *nativeWork() { return &m_work; }

private:
	SceKernelLwMutexWork m_work;
	uint8_t m_error;
};

class SwCondition {
public:
	explicit SwCondition(SceKernelLwMutexWork *extMutex);
	virtual ~SwCondition();

	int destroy();
	int signal();
	int wait(int timeoutMs);

private:
	SceKernelLwMutexWork *m_extMutex;
	struct SwDepEvent m_event;
	uint8_t m_destroyed;
};

class SwScopedLock {
public:
	SwScopedLock() : m_mutex(NULL), m_locked(0) {}
	~SwScopedLock()
	{
		if (m_mutex != NULL && m_locked != 0)
			m_mutex->unlock();
	}

	bool lock(SwMutex &mtx)
	{
		if (m_mutex != NULL)
			return false;
		m_mutex = &mtx;
		bool locked = m_mutex->lock();
		if (locked)
			m_locked = 1;
		return locked;
	}

private:
	SwMutex *m_mutex;
	uint8_t m_locked;
	uint8_t m_reserved[3];
};

/* ---- SwSocket hierarchy ---- */

class SwSocket {
public:
	SwSocket();
	SwSocket(int fd, bool ownsFd);
	virtual ~SwSocket();

	virtual int close();
	virtual bool waitReadable(int timeoutMs, const int *cancelFlag);
	virtual bool waitWritable(int timeoutMs, const int *cancelFlag);
	virtual int setSendBufferSize(int size);
	virtual int getSendBufferSize();
	virtual int setRecvBufferSize(int size);
	virtual int getLocalAddressString(SwString &out);
	virtual int getLocalAddress(SwNetAddress &out);
	virtual int getPeerAddressString(SwString &out);
	virtual int getPeerAddress(SwNetAddress &out);
	virtual bool setIpTtl(uint8_t ttl);
	virtual int fd() const;

	int rawFd() const { return m_fd; }

protected:
	int m_fd;
	int m_epollId;
	uint8_t m_ownsFd;
	uint8_t m_reserved[3];
};

class SwTcpSocket : public SwSocket {
public:
	SwTcpSocket();
	explicit SwTcpSocket(int fd);
	virtual ~SwTcpSocket();

	virtual int setKeepAlive();
	virtual int getKeepAlive();
	virtual int send(const void *buf, unsigned int len);
	virtual int recv(void *buf, unsigned int len);
	virtual bool setNoDelay(uint8_t enable);
};

class SwTcpClientSocket : public SwTcpSocket {
public:
	SwTcpClientSocket() {}
	virtual ~SwTcpClientSocket() {}

	virtual int open();
	virtual int connect(const SwNetAddress &addr, const int *cancelFlag, int timeoutMs);
};

class SwTcpServerSocket : public SwTcpSocket {
public:
	SwTcpServerSocket() {}
	virtual ~SwTcpServerSocket() {}

	virtual int listen(const SwNetAddress &addr, uint8_t flag, int backlog);
	virtual int accept(SwTcpSocket **outClient);
};

/* ---- SwThread (132 bytes) ---- */

struct SwThreadStartArg {
	int (*entry)(void *);
	SceUID thid;
	void *arg;
};

class SwThread {
public:
	enum Type {
		TYPE_ANONYMOUS = 0,
		TYPE_AKE_CMD_TIMER = 1,
		TYPE_KX_EXP = 2,
		TYPE_SINK_AUTH = 3,
		TYPE_SINK_AKE_TIMER = 4,
		TYPE_SINK_CKC = 5,
		TYPE_SRC_AUTH = 6,
		TYPE_SRC_AUTH_SERVER = 7,
		TYPE_SRC_AKE_TIMER = 8,
		TYPE_RTT_REG = 9,
		TYPE_TTL_CHECK = 10,
		TYPE_MEDIA_DISCONNECT = 11,
		TYPE_SW_TIMER = 16,
		TYPE_SW_DEP = 17,
		TYPE_TOOL = 18,
		TYPE_ANONYMOUS_AFFINITY = 19
	};

	explicit SwThread(int threadType);
	virtual ~SwThread();

	virtual int getResult();
	virtual void stop();
	virtual bool isStopped();
	virtual int getState();
	virtual int join();
	virtual int run();

	int start();
	static int joinNative(SwThreadStartArg *arg);
	int setPriority(int priority);

protected:
	static int threadMain(void *self);
	static int spawnNative(SwThreadStartArg *outArg, int (*entry)(void *),
			       void *arg, int threadType);

	int m_threadType;
	int m_state;
	SwThreadStartArg m_native;
	SwMutex m_stateMutex;
	uint32_t m_reserved;
	int m_result;
	SwMutex m_condMutex;
	SwCondition *m_cond;
};

/* ---- OSAL utility functions ---- */

struct SwLocalTime {
	uint32_t year;
	uint32_t month;
	uint32_t day;
	uint32_t hour;
	uint32_t minute;
	uint32_t second;
	uint32_t microsecond;
};

int swStringToUpper(SwString &str);
int swStringToLower(SwString &str);
void swStringTrim(SwString &str);
uint32_t swHtonl(uint32_t val);
uint16_t swHtons(uint16_t val);
uint32_t swNtohl(uint32_t val);
uint16_t swNtohs(uint16_t val);
int swSleepMs(int ms);
int swYield(void);
void swSleepCancelable(int stepMs, unsigned int totalMs, const volatile uint8_t *runFlag);
int swGetLocalTime(SwLocalTime *out);
void swFormatTimestamp(SwString &out);
uint32_t swGetTickMs(void);

#endif /* SW_OSAL_CPP_H */
