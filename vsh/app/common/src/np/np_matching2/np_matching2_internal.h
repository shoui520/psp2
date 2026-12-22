/*
 * np_matching2_internal.h: the classes and internal calls of SceNpMatching2
 * (vs0:sys/external/np_matching2.suprx). Sony's class names are unknown except where its
 * strings name them (SceNpMatching2CtxMgr, SceNpMatching2Ctx, SceNpMatching2NpAdapter); the
 * others are named by what they do.
 */
#ifndef NP_MATCHING2_INTERNAL_H
#define NP_MATCHING2_INTERNAL_H

#include <stddef.h>
#include <sce_atomic.h>
#include <scetypes.h>
#include <kernel/threadmgr.h>
#include <kernel/processmgr.h>
#include <np/np_common.h>
#include <np/np_error.h>
#include <np/np_matching2.h>
#include <net/in.h>
#include <net/socket.h>
#include <libkernel/libkernel.h>
#include <libhttp/https.h>
#include <libnetctl.h>

/* the SDK version (sdkVersion of the calling process) from which the peer address queue runs */
#define NP_MATCHING2_SDK_VER_180		0x01800000

#define NP_MATCHING2_POOL_SIZE_DEFAULT		0x20000
#define NP_MATCHING2_THREAD_PRIORITY_DEFAULT	0x10000100
#define NP_MATCHING2_THREAD_STACK_SIZE_DEFAULT	0x4000

/* the option word handed in by SceNpMatching2_28CF3F83: bit 0 moves signaling to its own port */
#define NP_MATCHING2_OPTION_SIGNALING_PORT	0x00000001
#define NP_MATCHING2_SIGNALING_PORT_OPTION	9307

/* member ids: slot number above, team number below */
#define NP_MATCHING2_MEMBER_ID_SLOT(id)		((SceUShort16)((id) >> 4))
#define NP_MATCHING2_MEMBER_ID_TEAM(id)		((id) & 0xF)

/* the ids packed into world, lobby and room ids */
#define NP_MATCHING2_WORLD_ID_SERVER(id)	((SceNpMatching2ServerId)((id) >> 16))
#define NP_MATCHING2_ID_SERVER(id)		((SceNpMatching2ServerId)((id) >> 48))
#define NP_MATCHING2_ID_WORLD(id)		((SceNpMatching2WorldNumber)((id) >> 32))
#define NP_MATCHING2_ID_LOBBY(id)		((SceNpMatching2LobbyNumber)((SceUInt32)(id) >> 16))
#define NP_MATCHING2_ID_ROOM(id)		((SceNpMatching2RoomNumber)(id))
#define NP_MATCHING2_MAKE_LOBBY_ID(server, world, lobby) \
	(((SceUInt64)(SceUShort16)(server) << 48) | ((SceUInt64)(SceUShort16)(world) << 32) | \
	((SceUInt64)(SceUShort16)(lobby) << 16))
#define NP_MATCHING2_MAKE_ROOM_ID(server, world, lobby, room) \
	(NP_MATCHING2_MAKE_LOBBY_ID(server, world, lobby) | (SceUInt64)(SceUShort16)(room))

#define NP_MATCHING2_CONTEXT_MAX		4

/* the library's own errors, never handed to the title */
#define NP_MATCHING2_ERROR_NULL_POINTER		(int)0x80558601
#define NP_MATCHING2_ERROR_NOT_HANDLED		(int)0x80558602	/* the query is for another level */

/* who a request is for, in bits 28.. of its id (names ours): the title, or signaling's own */
#define NP_MATCHING2_REQUEST_SOURCE_TITLE	0
#define NP_MATCHING2_REQUEST_SOURCE_SIGNALING	3
#define NP_MATCHING2_ERROR_BAD_STATE		(int)0x80558603
#define NP_MATCHING2_ERROR_FAILED		(int)0x80558604	/* no buffer, a bad server list or reply */
#define NP_MATCHING2_ERROR_NULL_OUTPUT		(int)0x80558605
#define NP_MATCHING2_ERROR_SHORT_DATA		(int)0x80558606	/* also: a message of no known kind */
#define NP_MATCHING2_ERROR_NO_MORE_SERVER	(int)0x80558608
#define NP_MATCHING2_ERROR_NOT_FOUND		(int)0x80558609	/* no such entry in a cache (name ours) */
#define NP_MATCHING2_ERROR_INVALID_ARGUMENT	(int)0x8055860A
/* the message headers: too short, a protocol version not 1 */
#define NP_MATCHING2_ERROR_PACKET_SHORT		(int)0x80558684
#define NP_MATCHING2_ERROR_PACKET_VERSION	(int)0x80558685
#define NP_MATCHING2_ERROR_REPLY_SHORT		(int)0x80558687
#define NP_MATCHING2_ERROR_NOTIFY_SHORT		(int)0x80558688
/* the codec: no room for a message header or an element, an element shorter than its type
 * allows, a required element missing, no room for a message, an element of no known type */
#define NP_MATCHING2_ERROR_HEADER_NO_SPACE	(int)0x80558681
#define NP_MATCHING2_ERROR_ELEMENT_NO_SPACE	(int)0x8055868A
#define NP_MATCHING2_ERROR_ELEMENT_SHORT	(int)0x8055868B
#define NP_MATCHING2_ERROR_ELEMENT_MISSING	(int)0x8055868C
#define NP_MATCHING2_ERROR_MESSAGE_NO_SPACE	(int)0x8055868D
#define NP_MATCHING2_ERROR_SERVER_STATUS_NONE	(int)0x805586A0
/* a slot past the end of a slot mask (name ours) */
#define NP_MATCHING2_ERROR_SLOT_RANGE		(int)0x805586AD
#define NP_MATCHING2_ERROR_ELEMENT_TYPE		(int)0x805586AE
#define NP_MATCHING2_ERROR_ATTR_SIZE		(int)0x805586AF
/* a request encoder handed a command it does not encode */
#define NP_MATCHING2_ERROR_BAD_COMMAND		(int)0x805586B0

/* the error a reply carries, in the low byte of this */
#define NP_MATCHING2_SERVER_ERROR_BASE		(int)0x80550D00
#define NP_MATCHING2_SERVER_ERROR_CODE(error)	((error) & 0xFF)
#define NP_MATCHING2_SERVER_ERROR(code)		(NP_MATCHING2_SERVER_ERROR_BASE | ((code) & 0xFF))

/* a lightweight mutex that knows whether it was created */
class Mutex {
public:
	Mutex(void);
	~Mutex();
	int create(const char *name, SceUInt32 attr);
	int destroy(void);
	int lock(void);
	int unlock(void);

	SceKernelLwMutexWork m_work;
	bool m_created;
};

/* the hosts (with their ports) a connection tries in turn */
#define NP_MATCHING2_HOST_NAME_LEN		128

struct NpMatching2Host {
	char name[NP_MATCHING2_HOST_NAME_LEN + 2];
	SceUShort16 port;
};

class HostList {
public:
	HostList(void);
	~HostList();
	/* hostNum names; a port each while ports last, then the first port */
	int init(const char **hostName, SceUInt32 hostNum, const SceUShort16 *port,
		SceUInt32 portNum);
	int copy(const HostList *other);
	void setPort(SceUShort16 port);
	const char *getHostName(void);
	SceUShort16 getPort(void);
	bool isEmpty(void);
	/* the current host is the last one */
	bool isLast(void);
	/* moves on to the next host, after the last back to the first */
	void next(void);
	void rewind(void);
	int clear(void);

	SceUInt32 m_hostNum;
	struct NpMatching2Host *m_host;
	SceUInt32 m_index;
};

/* a deadline some microseconds after it is started */
class Timer {
public:
	Timer(void) : m_interval(0), m_deadline(0)
	{
	}
	void restart(void);
	void start(SceUInt64 interval);
	void startSeconds(SceUInt32 seconds);
	/* once: true when the deadline has passed, then not until it is restarted */
	bool isExpired(void);

	SceUInt64 m_interval;
	SceUInt64 m_deadline;
};

/* WorkBuffer's results */
#define WORK_BUFFER_OK			0
#define WORK_BUFFER_BUSY		1	/* in use, or init while in use */
#define WORK_BUFFER_NULL_ARGUMENT	2
#define WORK_BUFFER_INVALID_STATE	3
#define WORK_BUFFER_NO_MEMORY		4

/* one buffer, the caller's or allocated, lent to one user at a time */
class WorkBuffer {
public:
	WorkBuffer(void);
	int init(void *buffer, SceSize size);
	int acquire(void **buffer);
	void release(void);
	SceSize getSize(void);

	void *(*m_allocFunc)(SceSize size);
	void (*m_freeFunc)(void *ptr);
	void *m_external;		/* the caller's buffer */
	void *m_allocated;		/* the buffer allocated here */
	void *m_buffer;			/* the one lent */
	SceSize m_size;
	int m_useCount;
	int m_maxUse;
};

/* owns one object for a scope; release() hands it on */
template <class T> class ScopedPtr {
public:
	explicit ScopedPtr(T *object)
	{
		m_object = object;
	}
	~ScopedPtr()
	{
		delete m_object;
	}
	T *get(void) const
	{
		return m_object;
	}
	T *operator->(void) const
	{
		return m_object;
	}
	T *release(void)
	{
		T *object = m_object;

		m_object = NULL;
		return object;
	}

	T *m_object;
};

/* the object SharedPtrs share and how many of them share it */
template <class T> class SharedRef {
public:
	explicit SharedRef(ScopedPtr<T> &object)
	{
		m_count = 1;
		m_object = object.release();
	}
	~SharedRef()
	{
		delete m_object;
	}

	int m_count;
	T *m_object;
};

/* shares one object; the last one deletes it */
template <class T> class SharedPtr {
public:
	explicit SharedPtr(ScopedPtr<SharedRef<T> > &ref)
	{
		m_ref = ref.release();
		m_ref->m_count = 1;
	}
	SharedPtr(const SharedPtr &other)
	{
		m_ref = other.m_ref;
		sceAtomicIncrement32AcqRel(&m_ref->m_count);
	}
	~SharedPtr()
	{
		if (m_ref != NULL) {
			if (sceAtomicDecrement32AcqRel(&m_ref->m_count) == 1)
				delete m_ref;
			m_ref = NULL;
		}
	}
	T *get(void) const
	{
		return m_ref != NULL ? m_ref->m_object : NULL;
	}
	T *operator->(void) const
	{
		return m_ref->m_object;
	}

	SharedRef<T> *m_ref;
};

class Ctx;
class Server;
class Session;
class Transaction;
class CtxVisitor;
class Lobby;
class Room;
class Ticket;
class ServerDataSet;
class JoinMessage;
class MessageContext;

/* owns one object; the owner of a copy source loses it */
template <class T> class AutoPtr {
public:
	explicit AutoPtr(T *object = NULL)
	{
		m_object = object;
	}
	/* takes the object over, also from an AutoPtr returned by value */
	AutoPtr(const AutoPtr &other)
	{
		m_object = other.m_object;
		other.m_object = NULL;
	}
	virtual ~AutoPtr()
	{
		if (m_object != NULL)
			delete m_object;
	}
	/* drops the object held, then takes over the one of other */
	AutoPtr &operator=(const AutoPtr &other)
	{
		if (m_object != NULL)
			delete m_object;
		m_object = other.m_object;
		other.m_object = NULL;
		return *this;
	}
	/* drops the object held for object */
	void reset(T *object)
	{
		if (m_object != NULL)
			delete m_object;
		m_object = object;
	}
	T *get(void) const
	{
		return m_object;
	}
	T *operator->(void) const
	{
		return m_object;
	}
	T *release(void)
	{
		T *object = m_object;

		m_object = NULL;
		return object;
	}

	mutable T *m_object;
};

/* owns one object; a subclass frees what the object points to */
template <class T> class OwnedPtr {
public:
	explicit OwnedPtr(T *object)
	{
		m_object = object;
	}
	/* takes the object over from other */
	OwnedPtr(OwnedPtr &other)
	{
		m_object = other.m_object;
		other.m_object = NULL;
	}
	virtual ~OwnedPtr()
	{
		if (m_object != NULL)
			delete m_object;
	}

	T *m_object;
};

/* shares one object with the copies linked to it; the last of them deletes it (name ours) */
template <class T> class LinkedPtr {
public:
	explicit LinkedPtr(T *object = NULL) : m_object(object), m_prev(NULL), m_next(NULL)
	{
	}
	/* links this copy in after other */
	LinkedPtr(LinkedPtr &other)
	{
		m_object = other.m_object;
		m_prev = &other;
		m_next = other.m_next;
		if (other.m_next != NULL)
			other.m_next->m_prev = this;
		other.m_next = this;
	}
	virtual ~LinkedPtr()
	{
		reset();
	}
	/* drops the object: deletes it when no other copy holds it */
	virtual void reset(void)
	{
		if (m_object != NULL) {
			if (m_prev == NULL && m_next == NULL) {
				delete m_object;
			} else {
				if (m_prev != NULL)
					m_prev->m_next = m_next;
				if (m_next != NULL)
					m_next->m_prev = m_prev;
			}
			m_object = NULL;
		}
	}
	T *get(void) const
	{
		return m_object;
	}
	T *operator->(void) const
	{
		return m_object;
	}

	T *m_object;
	LinkedPtr *m_prev;
	LinkedPtr *m_next;
};

/* values copied in from source values of another type (name ours) */
template <class T, class S> class ConvertArray {
public:
	ConvertArray(void)
	{
		m_data = NULL;
		m_num = 0;
		m_capacity = 0;
	}
	virtual ~ConvertArray()
	{
		clear();
	}
	virtual void destroy(T *data, SceUInt32 num)
	{
	}
	/* false: dst then holds nothing to free */
	virtual bool copy(const S *src, SceUInt32 num, T *dst)
	{
		sceClibMemcpy_safe(dst, src, sizeof(S) * num);
		return true;
	}
	void clear(void)
	{
		if (m_data != NULL) {
			destroy(m_data, m_num);
			m_num = 0;
			npMatching2Free(m_data);
			m_data = NULL;
			m_capacity = 0;
		}
	}
	/* the values of src; none when there is no memory for them */
	void set(const S *src, SceUInt32 num)
	{
		T *data;

		destroy(m_data, m_num);
		m_num = 0;
		if (src == NULL || num == 0)
			return;
		if (m_capacity < num) {
			data = (T *)npMatching2Realloc(m_data, sizeof(T) * num);
			if (data == NULL)
				return;
			sceClibMemset(data + m_capacity, 0, sizeof(T) * (num - m_capacity));
			m_data = data;
			m_capacity = num;
		}
		if (copy(src, num, m_data))
			m_num = num;
	}

	T *m_data;
	SceUInt32 m_num;
	SceUInt32 m_capacity;
};

/* a copy of an array of parameters; a subclass copies and frees what the elements point to */
template <class T> class Array {
public:
	Array(void)
	{
		m_data = NULL;
		m_num = 0;
		m_capacity = 0;
	}
	virtual ~Array()
	{
		clear();
	}
	virtual void destroy(T *data, SceUInt32 num)
	{
	}
	/* false: out of memory, dst then holds nothing to free */
	virtual bool copy(const T *src, SceUInt32 num, T *dst)
	{
		sceClibMemcpy_safe(dst, src, sizeof(T) * num);
		return true;
	}
	void clear(void)
	{
		if (m_data != NULL) {
			destroy(m_data, m_num);
			m_num = 0;
			npMatching2Free(m_data);
			m_data = NULL;
			m_capacity = 0;
		}
	}

	/* false: out of memory */
	bool set(const T *src, SceUInt32 num)
	{
		T *data;

		destroy(m_data, m_num);
		m_num = 0;
		if (src == NULL || num == 0)
			return true;
		if (m_capacity < num) {
			data = (T *)npMatching2Realloc(m_data, sizeof(T) * num);
			if (data == NULL)
				return false;
			sceClibMemset(data + m_capacity, 0, sizeof(T) * (num - m_capacity));
			m_data = data;
			m_capacity = num;
		} else {
			data = m_data;
		}
		if (!copy(src, num, data))
			return false;
		m_num = num;
		return true;
	}
	/* room for num elements in all; false: out of memory */
	bool reserve(SceUInt32 num)
	{
		T *data;

		if (m_capacity < num) {
			data = (T *)npMatching2Realloc(m_data, sizeof(T) * num);
			if (data == NULL)
				return false;
			sceClibMemset(data + m_capacity, 0, sizeof(T) * (num - m_capacity));
			m_data = data;
			m_capacity = num;
		}
		return true;
	}
	/* src after the elements already held; false: out of memory */
	bool append(const T *src, SceUInt32 num)
	{
		if (!reserve(m_num + num))
			return false;
		if (!copy(src, num, m_data + m_num))
			return false;
		m_num += num;
		return true;
	}

	T *m_data;
	SceUInt32 m_num;
	SceUInt32 m_capacity;
};

/* a queue of values, each in a node of its own */
template <class T> class List {
public:
	struct Node {
		Node(T &value) : m_next(NULL), m_prev(NULL), m_value(value)
		{
		}

		Node *m_next;
		Node *m_prev;
		T m_value;
	};

	List(void) : m_head(NULL), m_tail(NULL), m_count(0)
	{
	}
	~List()
	{
		clear();
	}
	bool isEmpty(void) const
	{
		return m_head == NULL;
	}
	T &front(void)
	{
		return m_head->m_value;
	}
	/* false: no memory for the node */
	bool pushBack(T &value)
	{
		Node *node = new Node(value);

		if (node != NULL) {
			node->m_prev = m_tail;
			if (m_tail != NULL)
				m_tail->m_next = node;
			m_tail = node;
			if (m_head == NULL)
				m_head = node;
			m_count++;
			return true;
		}
		return false;
	}
	void popFront(void)
	{
		Node *node = m_head;
		Node *next;

		if (node == NULL)
			return;
		if (node == m_tail) {
			next = NULL;
			m_tail = NULL;
		} else {
			next = node->m_next;
			next->m_prev = NULL;
		}
		m_head = next;
		delete node;
		m_count--;
	}
	void erase(Node *node)
	{
		if (node == m_head)
			m_head = node->m_next;
		if (node == m_tail)
			m_tail = node->m_prev;
		if (node->m_prev != NULL)
			node->m_prev->m_next = node->m_next;
		if (node->m_next != NULL)
			node->m_next->m_prev = node->m_prev;
		delete node;
		m_count--;
	}
	void clear(void)
	{
		Node *node = m_head;

		while (node != NULL) {
			Node *next = node->m_next;

			delete node;
			node = next;
		}
		m_count = 0;
	}

	Node *m_head;
	Node *m_tail;
	int m_count;
};

/*
 * The tree a CtxVisitor walks: the context at the root, its servers below it, the lobbies and
 * rooms joined on a server below the server.
 */
class ChildNode;

class Visitable {
public:
	virtual ~Visitable()
	{
	}
	virtual int accept(CtxVisitor *visitor) = 0;
};

class ParentNode {
public:
	virtual ~ParentNode()
	{
	}
	/* a child hands the visitor up */
	virtual int acceptFromChild(ChildNode *child, CtxVisitor *visitor) = 0;
};

class ChildNode {
public:
	virtual ~ChildNode()
	{
	}
	virtual void setParent(ParentNode *parent)
	{
		m_parent = parent;
	}
	virtual void clearParent(void)
	{
		m_parent = NULL;
	}
	virtual int acceptParent(CtxVisitor *visitor)
	{
		if (m_parent == NULL)
			return 0;
		return m_parent->acceptFromChild(this, visitor);
	}

	ParentNode *m_parent;
};

class TreeNode : public Visitable, public ParentNode, public ChildNode {
public:
	TreeNode(void);
	virtual ~TreeNode() = 0;
	/* visits this node, then hands the visitor up to the parent */
	virtual int acceptFromChild(ChildNode *child, CtxVisitor *visitor);
};

/* a spin lock on one word, yielding now and then */
class SpinLock {
public:
	SpinLock(void);
	~SpinLock();
	void lock(void);
	void unlock(void);

	volatile int32_t m_locked;
};

/* memory.cpp: the library's heap, a mspace over one memory block */
#define NP_MATCHING2_MEMBLOCK_TYPE		0x0C20D060

int npMatching2MemoryInit(SceSize poolSize);
int npMatching2MemoryTerm(void);
void *npMatching2Malloc(SceSize size);
void npMatching2Free(void *ptr);
int npMatching2MemoryGetInfo(SceNpMatching2MemoryInfo *memInfo);
void *npMatching2Realloc(void *ptr, SceSize size);
int npMatching2AllocZero(SceSize size, void **ptr);

/* the C++ runtime hooks next to __cxa_pure_virtual */
int npMatching2CxxInit(void);
int npMatching2CxxTerm(void);

/* the peer address queue run for titles built with SDK 1.80 or later */
int npMatching2PeerAddrInit(void);
int npMatching2PeerAddrTerm(void);
/* runs the peer address queue once */
void npMatching2PeerAddrUpdate(void);
/*
 * A room peer's address as GetRoomPeerAddr reports it and signaling pings it (field names ours: the
 * ping call takes them in the order addr, port, mappedAddr, mappedPort).
 */
struct NpMatching2PeerAddr {
	SceNetInAddr addr;
	SceNetInPort_t port;
	SceNetInPort_t mappedPort;
	SceNetInAddr mappedAddr;
};

/* GetRoomPeerAddr's reply data (names ours) */
struct NpMatching2RoomPeerAddrResponse {
	SceSize size;
	struct NpMatching2PeerAddr peerAddr;
};

/* the peer address cache (names ours): store at an entry, store for a room, look a room up */
int npMatching2PeerAddrCacheStore(int index, SceNpMatching2RoomId roomId,
	const struct NpMatching2PeerAddr *peerAddr);
int npMatching2PeerAddrCacheUpdate(SceNpMatching2RoomId roomId,
	const struct NpMatching2PeerAddr *peerAddr);
int npMatching2PeerAddrCacheLookup(SceNpMatching2RoomId roomId, struct NpMatching2PeerAddr *peerAddr);

/* the signaling ping's answer: its result and round trip time, with the argument the ping took */
typedef void (*NpMatching2PingCallback)(int result, const SceUInt32 *rtt, void *arg);

/* the one ping callback signaling calls (name ours) */
void npMatching2SignalingSetPingCallback(NpMatching2PingCallback callback);
/* pings a room peer; the callback gets arg and rtt, which it fills in (name ours) */
int npMatching2SignalingPing(SceNpMatching2ContextId ctxId, SceNetInAddr addr, SceNetInPort_t port,
	SceNetInAddr mappedAddr, SceNetInPort_t mappedPort, void *arg, SceUInt32 *rtt);

/* queues a ping information request for a room; its answer comes through the queue (name ours) */
int npMatching2PeerAddrRequestPingInfo(SceNpMatching2ContextId ctxId, SceNpMatching2RoomId roomId,
	SceNpMatching2RequestId requestId, const SceNpMatching2RequestOptParam *optParam);

/* SceNpManager: the communication id and passphrase the title was packaged with */
struct NpTitleCommunication {
	const SceNpCommunicationId *commId;
	const SceNpCommunicationPassphrase *passPhrase;
};

extern "C" {
int SceNpManager_96DF1B76(struct NpTitleCommunication *title);
int SceNpManager_9554802B(const char *category, const char *commIdString, const char *name);
int SceNpManager_8D7981D4(void);
int SceNpManager_80036A44(int ticketRequestId);
int SceNpManager_29C9B8A5(int ticketRequestId, int abortFlag);
int SceNpManager_7CE94530(int ticketRequestId, void *buffer, SceSize *size);
}

/* signaling */
extern "C" {
int SceNpMatching2_B096B7A9(SceUShort16 port);
int SceNpMatching2_40585786(SceUShort16 *port);
}
int _sce_net_i5_signaling_matching2_init(SceInt32 threadPriority, SceInt32 cpuAffinityMask);
int _sce_net_i5_signaling_matching2_term(void);
int _sce_net_i5_signaling_matching2_create_context(const SceNpId *npId, SceNpMatching2ContextId ctxId);
int _sce_net_i5_signaling_matching2_destroy_context(SceNpMatching2ContextId ctxId);
int npMatching2SignalingSetOption(int option);
/* the port signaling runs on (name ours) */
int npMatching2SignalingGetPort(SceUShort16 *port);

/* the request behind sceNpMatching2SendRoomMessage, also sent by the library itself */
int npMatching2SendRoomMessage(SceNpMatching2ContextId ctxId,
	const SceNpMatching2SendRoomMessageRequest *reqParam,
	const SceNpMatching2RequestOptParam *optParam, SceNpMatching2RequestId *assignedReqId,
	SceUInt8 internal);

/* the request the peer address queue sends for a room */
int npMatching2GetRoomPeerAddr(SceNpMatching2ContextId ctxId, SceNpMatching2RoomId roomId,
	const SceNpMatching2RequestOptParam *optParam, SceNpMatching2RequestId *assignedReqId);

/* param_check.cpp: the request parameter checks of the exports */
int npMatching2CheckGetWorldInfoList(const SceNpMatching2GetWorldInfoListRequest *reqParam);
int npMatching2CheckSetUserInfo(const SceNpMatching2SetUserInfoRequest *reqParam);
int npMatching2CheckGetUserInfoList(const SceNpMatching2GetUserInfoListRequest *reqParam);
int npMatching2CheckCreateJoinRoom(const SceNpMatching2CreateJoinRoomRequest *reqParam);
int npMatching2CheckSearchRoom(const SceNpMatching2SearchRoomRequest *reqParam);
int npMatching2CheckJoinRoom(const SceNpMatching2JoinRoomRequest *reqParam);
int npMatching2CheckLeaveRoom(const SceNpMatching2LeaveRoomRequest *reqParam);
int npMatching2CheckGetRoomDataInternal(const SceNpMatching2GetRoomDataInternalRequest *reqParam);
int npMatching2CheckSetRoomDataInternal(const SceNpMatching2SetRoomDataInternalRequest *reqParam);
int npMatching2CheckSetSignalingOptParam(
	const SceNpMatching2SetSignalingOptParamRequest *reqParam);
int npMatching2CheckGetRoomDataExternalList(
	const SceNpMatching2GetRoomDataExternalListRequest *reqParam);
int npMatching2CheckSetRoomDataExternal(const SceNpMatching2SetRoomDataExternalRequest *reqParam);
int npMatching2CheckGetRoomMemberDataInternal(
	const SceNpMatching2GetRoomMemberDataInternalRequest *reqParam);
int npMatching2CheckSetRoomMemberDataInternal(
	const SceNpMatching2SetRoomMemberDataInternalRequest *reqParam);
int npMatching2CheckGetRoomMemberIdListLocal(SceNpMatching2RoomId roomId, int sortMethod);
int npMatching2CheckGetRoomMemberDataExternalList(
	const SceNpMatching2GetRoomMemberDataExternalListRequest *reqParam);
int npMatching2CheckKickoutRoomMember(const SceNpMatching2KickoutRoomMemberRequest *reqParam);
int npMatching2CheckGrantRoomOwner(const SceNpMatching2GrantRoomOwnerRequest *reqParam);
int npMatching2CheckSendRoomChatMessage(
	const SceNpMatching2SendRoomChatMessageRequest *reqParam);
int npMatching2CheckSendRoomMessage(const SceNpMatching2SendRoomMessageRequest *reqParam);
int npMatching2CheckGetLobbyInfoList(const SceNpMatching2GetLobbyInfoListRequest *reqParam);
int npMatching2CheckJoinLobby(const SceNpMatching2JoinLobbyRequest *reqParam);
int npMatching2CheckLeaveLobby(const SceNpMatching2LeaveLobbyRequest *reqParam);
int npMatching2CheckSendLobbyChatMessage(
	const SceNpMatching2SendLobbyChatMessageRequest *reqParam);
int npMatching2CheckSignalingGetPingInfo(
	const SceNpMatching2SignalingGetPingInfoRequest *reqParam);

/*
 * A request to the matching server: built on the caller's stack by an export, then handed down
 * the context, server and lobby or room it is for by a RequestQuery, which runs it.
 */
class AbstractRequest {
public:
	virtual ~AbstractRequest() = 0;
	virtual bool setCtx(Ctx *ctx) = 0;
	virtual bool setServer(Server *server) = 0;
	virtual bool setTarget(void *target) = 0;
	virtual int run(void) = 0;
	virtual SceNpMatching2RequestId getRequestId(void) const = 0;
};

class Request : public AbstractRequest {
public:
	Request();
	virtual ~Request() = 0;
	virtual bool setCtx(Ctx *ctx);
	virtual bool setServer(Server *server);
	virtual bool setTarget(void *target);
	virtual int run(void) = 0;
	virtual SceNpMatching2RequestId getRequestId(void) const
	{
		return m_requestId;
	}

	/* has the context number the transaction and fill in the callback, its argument and timeout */
	void setupTransaction(AutoPtr<Transaction> &transaction);
	/* the option parameters the request runs with: its own, else the context's defaults */
	void resolveOptParam(SceNpMatching2RequestOptParam *optParam);

	const SceNpMatching2RequestOptParam *m_optParam;
	SceNpMatching2RequestId m_requestId;
	SceUInt8 m_internal;	/* who sent it: NP_MATCHING2_REQUEST_SOURCE_* */
	Ctx *m_ctx;
	Server *m_server;
	void *m_target;			/* the lobby or room */
};

/* reports the session the target is to the server (name ours) */
class SessionUpdateRequest : public Request {
public:
	SessionUpdateRequest(SceUShort16 command, AutoPtr<ServerDataSet> &data);
	virtual ~SessionUpdateRequest();
	virtual int run(void);

	SceUShort16 m_command;		/* NP_MATCHING2_COMMAND_* */
	AutoPtr<ServerDataSet> m_data;
};

class GetWorldInfoListRequest : public Request {
public:
	GetWorldInfoListRequest(void);
	virtual ~GetWorldInfoListRequest();
	virtual int run(void);
};

class SetUserInfoRequest : public Request {
public:
	SetUserInfoRequest(const SceNpMatching2SetUserInfoRequest *param);
	virtual ~SetUserInfoRequest();
	virtual int run(void);

	const SceNpMatching2SetUserInfoRequest *m_param;
};

class GetUserInfoListRequest : public Request {
public:
	GetUserInfoListRequest(const SceNpMatching2GetUserInfoListRequest *param);
	virtual ~GetUserInfoListRequest();
	virtual int run(void);

	const SceNpMatching2GetUserInfoListRequest *m_param;
};

class CreateJoinRoomRequest : public Request {
public:
	CreateJoinRoomRequest(const SceNpMatching2CreateJoinRoomRequest *param);
	virtual ~CreateJoinRoomRequest();
	virtual int run(void);

	/* the steps of the create and join, each the parent of the next (names ours) */
	AutoPtr<Transaction> makeConnectTransaction(LinkedPtr<JoinMessage> &message,
		MessageContext *context);
	AutoPtr<Transaction> makeCreateTransaction(LinkedPtr<JoinMessage> &message,
		MessageContext *context, AutoPtr<Transaction> &parent);
	AutoPtr<Transaction> makeGetHostListTransaction(LinkedPtr<JoinMessage> &message,
		MessageContext *context, AutoPtr<Transaction> &parent);
	AutoPtr<Transaction> makeJoinTransaction(LinkedPtr<JoinMessage> &message,
		MessageContext *context, AutoPtr<Transaction> &parent);

	const SceNpMatching2CreateJoinRoomRequest *m_param;
};

class SearchRoomRequest : public Request {
public:
	SearchRoomRequest(const SceNpMatching2SearchRoomRequest *param);
	virtual ~SearchRoomRequest();
	virtual int run(void);

	const SceNpMatching2SearchRoomRequest *m_param;
};

class JoinRoomRequest : public Request {
public:
	JoinRoomRequest(const SceNpMatching2JoinRoomRequest *param);
	virtual ~JoinRoomRequest();
	virtual int run(void);

	/* the steps of the join, each the parent of the next (names ours) */
	AutoPtr<Transaction> makeJoinedTransaction(LinkedPtr<JoinMessage> &message, MessageContext *context);
	AutoPtr<Transaction> makeEnterTransaction(LinkedPtr<JoinMessage> &message, MessageContext *context,
		AutoPtr<Transaction> &parent);
	AutoPtr<Transaction> makeJoinTransaction(LinkedPtr<JoinMessage> &message, MessageContext *context,
		AutoPtr<Transaction> &parent);

	const SceNpMatching2JoinRoomRequest *m_param;
};

class LeaveRoomRequest : public Request {
public:
	LeaveRoomRequest(const SceNpMatching2LeaveRoomRequest *param);
	virtual ~LeaveRoomRequest();
	virtual int run(void);

	const SceNpMatching2LeaveRoomRequest *m_param;
};

class SendRoomChatMessageRequest : public Request {
public:
	SendRoomChatMessageRequest(const SceNpMatching2SendRoomChatMessageRequest *param);
	virtual ~SendRoomChatMessageRequest();
	virtual int run(void);

	const SceNpMatching2SendRoomChatMessageRequest *m_param;
};

class SendRoomMessageRequest : public Request {
public:
	SendRoomMessageRequest(const SceNpMatching2SendRoomMessageRequest *param);
	virtual ~SendRoomMessageRequest();
	virtual int run(void);

	const SceNpMatching2SendRoomMessageRequest *m_param;
};

/* SetRoomDataInternal and SetSignalingOptParam send the same request, each with one part */
class SetRoomDataInternalRequest : public Request {
public:
	SetRoomDataInternalRequest(const SceNpMatching2SetRoomDataInternalRequest *param,
		const SceNpMatching2SetSignalingOptParamRequest *sigOptParam);
	virtual ~SetRoomDataInternalRequest();
	virtual int run(void);

	const SceNpMatching2SetRoomDataInternalRequest *m_param;
	const SceNpMatching2SetSignalingOptParamRequest *m_sigOptParam;
};

class GetRoomDataExternalListRequest : public Request {
public:
	GetRoomDataExternalListRequest(const SceNpMatching2GetRoomDataExternalListRequest *param);
	virtual ~GetRoomDataExternalListRequest();
	virtual int run(void);

	const SceNpMatching2GetRoomDataExternalListRequest *m_param;
};

class SetRoomDataExternalRequest : public Request {
public:
	SetRoomDataExternalRequest(const SceNpMatching2SetRoomDataExternalRequest *param);
	virtual ~SetRoomDataExternalRequest();
	virtual int run(void);

	const SceNpMatching2SetRoomDataExternalRequest *m_param;
};

class GetRoomDataInternalRequest : public Request {
public:
	GetRoomDataInternalRequest(const SceNpMatching2GetRoomDataInternalRequest *param);
	virtual ~GetRoomDataInternalRequest();
	virtual int run(void);

	const SceNpMatching2GetRoomDataInternalRequest *m_param;
};

class GetRoomMemberDataInternalRequest : public Request {
public:
	GetRoomMemberDataInternalRequest(
		const SceNpMatching2GetRoomMemberDataInternalRequest *param);
	virtual ~GetRoomMemberDataInternalRequest();
	virtual int run(void);

	const SceNpMatching2GetRoomMemberDataInternalRequest *m_param;
};

class SetRoomMemberDataInternalRequest : public Request {
public:
	SetRoomMemberDataInternalRequest(
		const SceNpMatching2SetRoomMemberDataInternalRequest *param);
	virtual ~SetRoomMemberDataInternalRequest();
	virtual int run(void);

	const SceNpMatching2SetRoomMemberDataInternalRequest *m_param;
};

class GetRoomMemberDataExternalListRequest : public Request {
public:
	GetRoomMemberDataExternalListRequest(
		const SceNpMatching2GetRoomMemberDataExternalListRequest *param);
	virtual ~GetRoomMemberDataExternalListRequest();
	virtual int run(void);

	const SceNpMatching2GetRoomMemberDataExternalListRequest *m_param;
};

class GetRoomPeerAddrRequest : public Request {
public:
	GetRoomPeerAddrRequest(SceNpMatching2RoomId roomId);
	virtual ~GetRoomPeerAddrRequest();
	virtual int run(void);

	SceNpMatching2RoomId m_roomId;
};

class KickoutRoomMemberRequest : public Request {
public:
	KickoutRoomMemberRequest(const SceNpMatching2KickoutRoomMemberRequest *param);
	virtual ~KickoutRoomMemberRequest();
	virtual int run(void);

	const SceNpMatching2KickoutRoomMemberRequest *m_param;
};

class GrantRoomOwnerRequest : public Request {
public:
	GrantRoomOwnerRequest(const SceNpMatching2GrantRoomOwnerRequest *param);
	virtual ~GrantRoomOwnerRequest();
	virtual int run(void);

	const SceNpMatching2GrantRoomOwnerRequest *m_param;
};

class GetLobbyInfoListRequest : public Request {
public:
	GetLobbyInfoListRequest(const SceNpMatching2GetLobbyInfoListRequest *param);
	virtual ~GetLobbyInfoListRequest();
	virtual int run(void);

	const SceNpMatching2GetLobbyInfoListRequest *m_param;
};

class JoinLobbyRequest : public Request {
public:
	JoinLobbyRequest(const SceNpMatching2JoinLobbyRequest *param);
	virtual ~JoinLobbyRequest();
	virtual int run(void);

	/* the steps of the join, each the parent of the next (names ours) */
	AutoPtr<Transaction> makeConnectTransaction(LinkedPtr<JoinMessage> &message, MessageContext *context);
	AutoPtr<Transaction> makeEnterTransaction(LinkedPtr<JoinMessage> &message, MessageContext *context,
		AutoPtr<Transaction> &parent);
	AutoPtr<Transaction> makeJoinTransaction(LinkedPtr<JoinMessage> &message, MessageContext *context,
		AutoPtr<Transaction> &parent);

	const SceNpMatching2JoinLobbyRequest *m_param;
};

class LeaveLobbyRequest : public Request {
public:
	LeaveLobbyRequest(const SceNpMatching2LeaveLobbyRequest *param);
	virtual ~LeaveLobbyRequest();
	virtual int run(void);

	const SceNpMatching2LeaveLobbyRequest *m_param;
};

class SendLobbyChatMessageRequest : public Request {
public:
	SendLobbyChatMessageRequest(const SceNpMatching2SendLobbyChatMessageRequest *param);
	virtual ~SendLobbyChatMessageRequest();
	virtual int run(void);

	const SceNpMatching2SendLobbyChatMessageRequest *m_param;
};

class SignalingGetPingInfoRequest : public Request {
public:
	SignalingGetPingInfoRequest(SceNpMatching2RoomId roomId);
	virtual ~SignalingGetPingInfoRequest();
	virtual int run(void);

	SceNpMatching2RoomId m_roomId;
};

/*
 * A walk down a context: the context hands it to its server, the server to the lobby or room it
 * names. Each query does its work at the level it is for.
 */
class CtxVisitor {
public:
	CtxVisitor(void);
	virtual ~CtxVisitor();
	virtual int visitCtx(Ctx *ctx) = 0;
	virtual int visitServer(Server *server) = 0;
	virtual int visitLobby(Lobby *lobby) = 0;
	virtual int visitRoom(Room *room) = 0;
};

/* has the server report a lobby or room session joined, left, closed or updated (name ours) */
class SessionUpdateVisitor : public CtxVisitor {
public:
	SessionUpdateVisitor(SceUShort16 command, AutoPtr<ServerDataSet> &data);
	virtual ~SessionUpdateVisitor();
	virtual int visitCtx(Ctx *ctx);
	virtual int visitServer(Server *server);
	virtual int visitLobby(Lobby *lobby);
	virtual int visitRoom(Room *room);

	SceUShort16 m_command;		/* NP_MATCHING2_COMMAND_* */
	AutoPtr<ServerDataSet> m_data;
	Server *m_server;
	void *m_target;			/* the lobby or room */
};

/* has the server of a session drop it */
class DetachVisitor : public CtxVisitor {
public:
	DetachVisitor(Session *session);
	virtual ~DetachVisitor();
	virtual int visitCtx(Ctx *ctx);
	virtual int visitServer(Server *server);
	virtual int visitLobby(Lobby *lobby);
	virtual int visitRoom(Room *room);

	Session *m_session;
};

class Query : public CtxVisitor {
public:
	virtual ~Query() = 0;
};

/* sceNpMatching2GetRoomMemberIdListLocal */
class RoomMemberIdListQuery : public Query {
public:
	RoomMemberIdListQuery(SceNpMatching2RoomId roomId, int sortMethod,
		SceNpMatching2RoomMemberId *memberId, SceUInt32 memberIdNum);
	virtual ~RoomMemberIdListQuery();
	virtual int visitCtx(Ctx *ctx);
	virtual int visitServer(Server *server);
	virtual int visitLobby(Lobby *lobby);
	virtual int visitRoom(Room *room);

	SceNpMatching2RoomId m_roomId;
	int m_sortMethod;
	SceNpMatching2RoomMemberId *m_memberId;
	SceUInt32 m_memberIdNum;
	int m_result;			/* the number of member ids */
};

/* sceNpMatching2GetRoomPasswordLocal */
class RoomPasswordQuery : public Query {
public:
	RoomPasswordQuery(SceNpMatching2RoomId roomId);
	virtual ~RoomPasswordQuery();
	virtual int visitCtx(Ctx *ctx);
	virtual int visitServer(Server *server);
	virtual int visitLobby(Lobby *lobby);
	virtual int visitRoom(Room *room);

	SceNpMatching2RoomId m_roomId;
	const SceNpMatching2SessionPassword *m_password;	/* NULL: the room has none */
};

/* SceNpMatching2_54692CAA: the ids of the servers the context knows */
class ServerIdListQuery : public Query {
public:
	ServerIdListQuery(SceNpMatching2ServerId *serverId, SceUShort16 serverIdNum);
	virtual ~ServerIdListQuery();
	virtual int visitCtx(Ctx *ctx);
	virtual int visitServer(Server *server);
	virtual int visitLobby(Lobby *lobby);
	virtual int visitRoom(Room *room);

	SceNpMatching2ServerId *m_serverId;
	SceUShort16 m_result;		/* the number of server ids */
	SceUShort16 m_serverIdNum;
};

/* sceNpMatching2GetSignalingOptParamLocal */
class SignalingOptParamQuery : public Query {
public:
	SignalingOptParamQuery(SceNpMatching2RoomId roomId,
		SceNpMatching2SignalingOptParam *signalingOptParam);
	virtual ~SignalingOptParamQuery();
	virtual int visitCtx(Ctx *ctx);
	virtual int visitServer(Server *server);
	virtual int visitLobby(Lobby *lobby);
	virtual int visitRoom(Room *room);

	SceNpMatching2RoomId m_roomId;
	SceNpMatching2SignalingOptParam *m_signalingOptParam;
};

/* hands a request down to the server, lobby or room it names, then runs it */
class RequestQuery : public Query {
public:
	RequestQuery(Request *request);
	virtual ~RequestQuery();
	virtual int visitCtx(Ctx *ctx);
	virtual int visitServer(Server *server);
	virtual int visitLobby(Lobby *lobby);
	virtual int visitRoom(Room *room);

	SceNpMatching2ServerId m_serverId;
	SceNpMatching2WorldNumber m_worldNumber;
	SceNpMatching2LobbyNumber m_lobbyNumber;
	SceNpMatching2RoomNumber m_roomNumber;
	Request *m_request;
};

/* SceNpMatching2CtxMgr: the contexts (at most four) and the thread that drives them */
class CtxMgr {
public:
	int init(bool withThread, SceInt32 threadPriority, SceInt32 cpuAffinityMask,
		SceSize threadStackSize);
	int term(void);
	int createContext(const SceNpId *npId, const SceNpCommunicationId *commId,
		const SceNpCommunicationPassphrase *passPhrase, SceNpMatching2ContextId *ctxId);
	int contextStart(SceNpMatching2ContextId ctxId, SceUInt64 timeout);
	int abortContextStart(SceNpMatching2ContextId ctxId);
	int contextStop(SceNpMatching2ContextId ctxId);
	int destroyContext(SceNpMatching2ContextId ctxId);
	int setDefaultRequestOptParam(SceNpMatching2ContextId ctxId,
		const SceNpMatching2RequestOptParam *optParam);
	int registerSignalingCallback(SceNpMatching2ContextId ctxId,
		SceNpMatching2SignalingCallback cbFunc, void *cbFuncArg);
	/* SceNpMatching2SignalingCallback of the signaling library: queued on the context */
	int postSignalingEvent(SceNpMatching2ContextId ctxId, SceNpMatching2RoomId roomId,
		SceNpMatching2RoomMemberId peerMemberId, SceNpMatching2Event event, int errorCode);
	int getServerLocal(SceNpMatching2ContextId ctxId, SceNpMatching2Server *server);
	int getWorldIdList(SceNpMatching2ContextId ctxId, const SceNpMatching2World *world,
		SceNpMatching2WorldId *worldId, SceUInt32 *worldIdNum);
	int query(SceNpMatching2ContextId ctxId, CtxVisitor *visitor);
	/* runs every context once: the manager thread's work */
	int update(void);
	static CtxMgr *getInstance(void);
	static void destroyInstance(void);
	CtxMgr(void);
	~CtxMgr();
	int findContext(SceNpMatching2ContextId ctxId, Ctx **ctx);
	void wakeThread(void);
	int startThread(SceInt32 threadPriority, SceInt32 cpuAffinityMask, SceSize threadStackSize);
	void stopThread(void);
	int setEvent(SceUInt32 bits);
	static int threadMain(SceSize argSize, void *argBlock);

	static SceUID s_threadId;	/* the manager thread, -1 when there is none */
	SceUID m_eventFlagId;
	Mutex m_mutex;
	bool m_initialized;
	SharedPtr<Ctx> *m_ctx[NP_MATCHING2_CONTEXT_MAX];
};

/* SceNpMatching2NpAdapter */
class NpAdapter {
public:
	NpAdapter(void);
	~NpAdapter();
	/* the adapter, made on first use */
	static NpAdapter *create(void);
	static void destroy(void);
	/* reads the NP environment the console is signed in to */
	int updateEnvironment(void);
	/* aborts the ticket request in flight */
	void abort(void);
	/* requests an NP ticket into buffer; *size in: the buffer's size, out: the ticket's */
	int getTicket(const char *serviceId, void *buffer, SceSize *size);

	int32_t m_ticketRequestId;		/* -1: none in flight */
	int32_t m_aborted;
	char m_environment[17];
	char m_reserved[16];
	Mutex m_mutex;
};

/*
 * The request messages, their reply handlers and the transactions that carry them (class names
 * ours: the binary names none of them). A request's run() makes a message that knows the
 * context, server and lobby or room it is sent through, a reply handler that encodes the request
 * and decodes the reply with what the message knows, and a transaction that the server or
 * session queues until the reply comes.
 */
class AbstractCtx;
class AbstractServer;
class AbstractSession;
struct NpMatching2ServerData;

/* where a message is sent from */
class AbstractMessage {
public:
	virtual ~AbstractMessage() = 0;
	virtual void setCtx(AbstractCtx *ctx) = 0;
	virtual void setServer(AbstractServer *server) = 0;
	virtual void setTarget(AbstractSession *target) = 0;
};

/* what a reply handler encodes a request and decodes its reply with */
class MessageContext {
public:
	virtual ~MessageContext() = 0;
	virtual SceNpMatching2ServerId getServerId(void) = 0;
	virtual SceUInt32 getUserId(void) = 0;
	virtual NpMatching2ServerData *getServerSessionKey(void) = 0;
	virtual NpMatching2ServerData *getSessionData(void) = 0;
	virtual NpMatching2ServerData *getKeepAliveData(void) = 0;
	virtual SceUShort16 getNotifyType(void) = 0;
	virtual SceUShort16 getReplyType(void) = 0;
	virtual NpMatching2ServerData *getSessionKey(void) = 0;
	/* the console's address as the STUN server sees it; NULL: unknown */
	virtual SceNetInAddr *getMappedAddr(void) = 0;
	virtual SceUShort16 getSignalingPort(void) = 0;
	virtual SceUChar8 getNatType(void) = 0;
	virtual const SceNpId *getNpId(void) = 0;
	virtual const SceNpCommunicationId *getCommunicationId(void) = 0;
	virtual const SceNpCommunicationPassphrase *getPassphrase(void) = 0;
};

class Transaction;

/* the connections a transaction can be queued on */
class MessageSender {
public:
	virtual ~MessageSender() = 0;
	virtual int sendToServer(AutoPtr<Transaction> &transaction) = 0;
	virtual int sendToSession(AutoPtr<Transaction> &transaction) = 0;
};

/* the NAT type a message reports when the NAT information cannot be read */
#define MESSAGE_NAT_TYPE_UNKNOWN	3

class Message : public AbstractMessage, public MessageContext, public MessageSender {
public:
	Message(void);
	virtual ~Message();
	virtual void setCtx(AbstractCtx *ctx)
	{
		m_ctx = ctx;
	}
	virtual void setServer(AbstractServer *server)
	{
		m_server = server;
	}
	virtual void setTarget(AbstractSession *target)
	{
		m_target = target;
	}
	virtual SceNpMatching2ServerId getServerId(void);
	virtual SceUInt32 getUserId(void);
	virtual NpMatching2ServerData *getServerSessionKey(void);
	virtual NpMatching2ServerData *getSessionData(void);
	virtual NpMatching2ServerData *getKeepAliveData(void);
	virtual SceUShort16 getNotifyType(void);
	virtual SceUShort16 getReplyType(void);
	virtual NpMatching2ServerData *getSessionKey(void);
	virtual SceUChar8 getNatType(void);
	virtual SceNetInAddr *getMappedAddr(void);
	virtual SceUShort16 getSignalingPort(void);
	virtual const SceNpId *getNpId(void);
	virtual const SceNpCommunicationId *getCommunicationId(void);
	virtual const SceNpCommunicationPassphrase *getPassphrase(void);
	virtual int sendToServer(AutoPtr<Transaction> &transaction);
	virtual int sendToSession(AutoPtr<Transaction> &transaction);

	/* reads the NAT information once */
	int updateNatInfo(void);

	AbstractCtx *m_ctx;
	AbstractServer *m_server;
	AbstractSession *m_target;
	SceNetCtlNatInfo m_natInfo;
	bool m_natInfoValid;
};

/* the message of a request sent as it is */
class RequestMessage : public Message {
public:
	RequestMessage(void);
	virtual ~RequestMessage();
};


/* sends the transaction that follows one whose reply came */
class TransactionSender {
public:
	virtual ~TransactionSender() = 0;
	virtual int send(AutoPtr<Transaction> &transaction) = 0;
};

class ServerTransactionSender : public TransactionSender {
public:
	ServerTransactionSender(MessageSender *sender);
	virtual ~ServerTransactionSender();
	virtual int send(AutoPtr<Transaction> &transaction);

	MessageSender *m_sender;
};

class SessionTransactionSender : public TransactionSender {
public:
	SessionTransactionSender(MessageSender *sender);
	virtual ~SessionTransactionSender();
	virtual int send(AutoPtr<Transaction> &transaction);

	MessageSender *m_sender;
};

/* what a reply handler tells its transaction when the reply is decoded */
class TransactionListener {
public:
	virtual ~TransactionListener() = 0;
	/* calls the title back with the reply data */
	virtual void complete(const void *data) = 0;
};

/* encodes a request and decodes its reply */
class ReplyHandler {
public:
	virtual ~ReplyHandler() = 0;
	/* the SCE_NP_MATCHING2_REQUEST_EVENT_* of the request */
	virtual SceUShort16 getEvent(void) = 0;
	virtual SceNpMatching2RequestId getRequestId(void) = 0;
	virtual void setRequestId(SceNpMatching2RequestId requestId) = 0;
	virtual void setListener(TransactionListener *listener) = 0;
	/* the request message into buf; its size */
	virtual int encode(void *buf, SceSize size) = 0;
	/* the reply message */
	virtual int decode(const void *data, SceSize size) = 0;
	virtual void fail(int errorCode) = 0;
};

class RequestHandler : public ReplyHandler {
public:
	RequestHandler(SceUShort16 event);
	virtual ~RequestHandler() = 0;
	virtual SceUShort16 getEvent(void)
	{
		return m_event;
	}
	virtual SceNpMatching2RequestId getRequestId(void)
	{
		return m_requestId;
	}
	virtual void setRequestId(SceNpMatching2RequestId requestId)
	{
		m_requestId = requestId;
	}
	virtual void setListener(TransactionListener *listener)
	{
		m_listener = listener;
	}
	virtual void fail(int errorCode)
	{
	}

	/* hands the reply data to the transaction */
	void complete(const void *data);

	TransactionListener *m_listener;
	SceUShort16 m_event;
	SceNpMatching2RequestId m_requestId;
};

/* a world of the GetWorldInfoList reply as the decoder leaves it */
struct NpMatching2WorldInfo {
	struct NpMatching2WorldInfo *next;
	SceNpMatching2WorldNumber worldNumber;
	SceUShort16 numOfLobby;
	SceUInt32 maxNumOfTotalLobbyMember;
	SceUInt32 curNumOfTotalLobbyMember;
	SceUShort16 curNumOfRoom;
	SceUInt32 curNumOfTotalRoomMember;
	int withEntitlementId;
	SceNpEntitlementId entitlementId;
	SceUChar8 padding[4];
};

/* codec.cpp: the request and reply messages of the protocol, encoded and decoded */
/* decrypts src into dst with the AES key: the server's data, a block at a time (name ours) */
int npMatching2DecryptServerData(const NpMatching2ServerData *key, const NpMatching2ServerData *src,
	NpMatching2ServerData *dst);
int _sceNpMatching2CreateSetUserInfo(void *buf, SceSize size, SceNpMatching2RequestId requestId,
	SceUInt32 userId, const NpMatching2ServerData *sessionKey,
	const SceNpMatching2BinAttr *userBinAttr);
int _sceNpMatching2ParseSetUserInfo(void);
int _sceNpMatching2CreateGetUserInfoList(void *buf, SceSize size,
	SceNpMatching2RequestId requestId, SceUInt32 userId,
	const SceNpCommunicationPassphrase *passPhrase, const SceNpCommunicationId *commId,
	SceNpMatching2ServerId serverId, const SceNpOnlineId *onlineId, SceUInt32 onlineIdNum,
	const SceNpMatching2AttributeId *attrId, SceUInt32 attrIdNum);
int _sceNpMatching2CreateGetRoomMemberInfoList(void *buf, SceSize size,
	SceNpMatching2RequestId requestId, SceUInt32 userId, const NpMatching2ServerData *sessionKey,
	SceNpMatching2WorldNumber worldNumber, SceNpMatching2RoomNumber roomNumber,
	const SceNpMatching2AttributeId *attrId, SceUInt32 attrIdNum);
/* the members in one array, *member, to be freed with npMatching2FreeRoomMemberDataExternalArray */
int _sceNpMatching2ParseGetRoomMemberInfoList(const void *data, SceSize size,
	SceUShort16 *memberNum, SceNpMatching2RoomMemberDataExternal **member);
void npMatching2FreeRoomMemberDataExternalArray(SceNpMatching2RoomMemberDataExternal *member,
	SceUShort16 memberNum);
/* room.cpp: a copy of the decoded members, linked as the title's response lists them (name ours) */
int _sce_np_matching2_alloc_room_member_data_external(const SceNpMatching2RoomMemberDataExternal *member,
	SceUShort16 memberNum, SceNpMatching2RoomMemberDataExternal **list);
/* reply_handler.cpp: frees of the responses, each freeing the object itself when freeSelf is 1 (names ours) */
void npMatching2FreeNpId(SceNpId *npId, int freeSelf);
void npMatching2FreeIntAttr(SceNpMatching2IntAttr *attr);
void npMatching2FreeIntAttrList(SceNpMatching2IntAttr *attr, int attrNum);
void npMatching2FreeBinAttr(SceNpMatching2BinAttr *attr, int freeSelf);
void npMatching2FreeBinAttrList(SceNpMatching2BinAttr *attr, int attrNum);
void npMatching2FreeRoomBinAttrInternal(SceNpMatching2RoomBinAttrInternal *attr, int freeSelf);
void npMatching2FreeRoomBinAttrInternalList(SceNpMatching2RoomBinAttrInternal *attr, int attrNum);
void npMatching2FreeRoomMemberBinAttrInternal(SceNpMatching2RoomMemberBinAttrInternal *attr,
	int freeSelf);
void npMatching2FreeRoomMemberBinAttrInternalList(SceNpMatching2RoomMemberBinAttrInternal *attr,
	int attrNum);
void npMatching2FreeRoomGroup(SceNpMatching2RoomGroup *group);
void npMatching2FreeRoomGroupList(SceNpMatching2RoomGroup *group, int groupNum);
void npMatching2FreeJoinedSessionInfo(SceNpMatching2JoinedSessionInfo *info);
void npMatching2FreeJoinedSessionInfoList(SceNpMatching2JoinedSessionInfo *info, int infoNum);
void npMatching2FreeUserInfo(SceNpMatching2UserInfo *user, int freeSelf);
void npMatching2FreeUserInfoList(SceNpMatching2UserInfo *user);
void npMatching2FreeRoomDataExternal(SceNpMatching2RoomDataExternal *room, int freeSelf);
void npMatching2FreeRoomDataExternalList(SceNpMatching2RoomDataExternal *room);
void npMatching2FreeRoomMemberDataExternal(SceNpMatching2RoomMemberDataExternal *member,
	int freeSelf);
void npMatching2FreeRoomMemberDataExternalList(SceNpMatching2RoomMemberDataExternal *member,
	int memberNum);
void npMatching2FreeLobbyBinAttrInternal(SceNpMatching2LobbyBinAttrInternal *attr, int freeSelf);
void npMatching2FreeLobbyBinAttrInternalList(SceNpMatching2LobbyBinAttrInternal *attr,
	int attrNum);
void npMatching2FreeLobbyDataExternal(SceNpMatching2LobbyDataExternal *lobby, int freeSelf);
void npMatching2FreeLobbyDataExternalList(SceNpMatching2LobbyDataExternal *lobby);
void npMatching2FreeLobbyMemberBinAttrInternal(SceNpMatching2LobbyMemberBinAttrInternal *attr,
	int freeSelf);
void npMatching2FreeLobbyMemberBinAttrInternalList(
	SceNpMatching2LobbyMemberBinAttrInternal *attr, int attrNum);
void npMatching2FreeLobbyDataInternal(SceNpMatching2LobbyDataInternal *lobby, int freeSelf);
void npMatching2FreeLobbyMemberDataInternal(SceNpMatching2LobbyMemberDataInternal *member,
	int freeSelf);
void npMatching2FreeRoomMemberDataInternal(SceNpMatching2RoomMemberDataInternal *member,
	int freeGroup, int freeSelf);
void npMatching2FreeRoomMemberDataInternalList(SceNpMatching2RoomMemberDataInternal *member,
	int freeGroup);
void npMatching2FreeRoomDataInternal(SceNpMatching2RoomDataInternal *room, int freeSelf);
void npMatching2FreeUserInfoListResponse(SceNpMatching2GetUserInfoListResponse *response,
	int freeSelf);
void npMatching2FreeSearchRoomResponse(SceNpMatching2SearchRoomResponse *response, int freeSelf);
void npMatching2FreeRoomDataInternalResponse(SceNpMatching2GetRoomDataInternalResponse *response,
	int freeSelf);
void npMatching2FreeRoomMemberDataInternalResponse(
	SceNpMatching2GetRoomMemberDataInternalResponse *response, int freeGroup, int freeSelf);
void npMatching2FreeRoomDataExternalListResponse(
	SceNpMatching2GetRoomDataExternalListResponse *response, int freeSelf);
void npMatching2FreeRoomMemberDataExternalListResponse(
	SceNpMatching2GetRoomMemberDataExternalListResponse *response, int freeSelf);
void npMatching2FreeLobbyInfoListResponse(SceNpMatching2GetLobbyInfoListResponse *response,
	int freeSelf);
void npMatching2FreeRoomMessageDestination(SceNpMatching2RoomMessageDestination *dst,
	SceNpMatching2CastType castType, int freeSelf);
void npMatching2FreeLobbyMessageDestination(SceNpMatching2LobbyMessageDestination *dst,
	SceNpMatching2CastType castType, int freeSelf);
int npMatching2CopyBinAttr(SceNpMatching2BinAttr *dst, const SceNpMatching2BinAttr *src,
	SceSize *padding);
int npMatching2CopyBinAttrList(SceNpMatching2BinAttr **dst, SceUInt32 *dstNum,
	const SceNpMatching2BinAttr *src, int srcNum, SceSize *padding);

/* the members of a room that are not in it themselves can see */
class GetRoomMemberDataExternalListHandler : public RequestHandler {
public:
	GetRoomMemberDataExternalListHandler(AutoPtr<Message> &message, MessageContext *context);
	virtual ~GetRoomMemberDataExternalListHandler();
	virtual int encode(void *buf, SceSize size);
	virtual int decode(const void *data, SceSize size);

	bool setParam(const SceNpMatching2GetRoomMemberDataExternalListRequest *param);

	SceNpMatching2WorldNumber m_worldNumber;
	SceNpMatching2RoomNumber m_roomNumber;
	AutoPtr<Message> m_message;
	MessageContext *m_context;
};

int _sceNpMatching2CreateGetWorldInfoList(void *buf, SceSize size,
	SceNpMatching2RequestId requestId, SceUInt32 userId, const NpMatching2ServerData *sessionKey);
/* the worlds in one block, *world, to be freed with npMatching2Free */
int _sceNpMatching2ParseGetWorldInfoList(const void *data, SceSize size, SceUInt32 *worldNum,
	struct NpMatching2WorldInfo **world, SceNpMatching2ServerId serverId);

/* frees the worlds of a GetWorldInfoList response, and the response itself when freeSelf is 1 */
void npMatching2FreeWorldInfoListResponse(SceNpMatching2GetWorldInfoListResponse *response,
	int freeSelf);

class GetWorldInfoListHandler : public RequestHandler {
public:
	GetWorldInfoListHandler(SceNpMatching2ServerId serverId, AutoPtr<Message> &message,
		MessageContext *context);
	virtual ~GetWorldInfoListHandler();
	virtual int encode(void *buf, SceSize size);
	virtual int decode(const void *data, SceSize size);

	SceNpMatching2ServerId m_serverId;
	AutoPtr<Message> m_message;
	MessageContext *m_context;
};

int npMatching2EncodeKeepAliveRequest(void *buf, SceSize size, SceNpMatching2RequestId requestId,
	SceUInt32 userId, const NpMatching2ServerData *sessionKey,
	const SceNpMatching2WorldNumber *worldNumber, SceUInt32 worldNum);
/* the server's answer into keepAliveData */
int npMatching2DecodeKeepAliveReply(const void *data, SceSize size,
	NpMatching2ServerData *keepAliveData);

int npMatching2EncodeConnectRequest(void *buf, SceSize size, SceNpMatching2RequestId requestId,
	const SceNpCommunicationPassphrase *passPhrase, const SceNpCommunicationId *commId,
	SceNpMatching2ServerId serverId);
int npMatching2DecodeConnectReply(const void *data, SceSize size,
	SceNpMatching2ServerId *serverId, SceNpMatching2ServerStatus *status);
int npMatching2EncodeLoginRequest(void *buf, SceSize size, SceNpMatching2RequestId requestId,
	const char *environment, const SceNpCommunicationId *commId, SceNpMatching2ServerId serverId,
	const SceNpId *npId, const SceNpCommunicationPassphrase *passPhrase, const void *ticket,
	SceSize ticketSize, const char *reserved);
/* the login reply into the server's session data */
int npMatching2DecodeLoginReply(const void *data, SceSize size, SceUInt32 *userId,
	NpMatching2ServerData *sessionData, NpMatching2ServerData *sessionKey,
	NpMatching2ServerData *keepAliveData, SceUShort16 *keepAliveInterval);

/* the server's connect request; the title's callback gets an SceNpMatching2Server */
class ConnectHandler : public RequestHandler {
public:
	ConnectHandler(SceNpMatching2ServerId serverId, const SceNpCommunicationId *commId,
		const SceNpCommunicationPassphrase *passPhrase);
	virtual ~ConnectHandler();
	virtual int encode(void *buf, SceSize size);
	virtual int decode(const void *data, SceSize size);

	SceNpMatching2ServerId m_serverId;
	const SceNpCommunicationId *m_commId;
	const SceNpCommunicationPassphrase *m_passPhrase;
};

/* the login request; its reply is written straight into the server */
class LoginHandler : public RequestHandler {
public:
	LoginHandler(SceNpMatching2ServerId serverId, const char *environment,
		const SceNpCommunicationId *commId, const SceNpId *npId,
		const SceNpCommunicationPassphrase *passPhrase, const char *reserved,
		SceUInt32 *userId, NpMatching2ServerData *sessionKey,
		NpMatching2ServerData *sessionData, NpMatching2ServerData *keepAliveData,
		SceUShort16 *keepAliveInterval);
	virtual ~LoginHandler();
	virtual int encode(void *buf, SceSize size);
	virtual int decode(const void *data, SceSize size);

	SceNpMatching2ServerId m_serverId;
	const char *m_environment;
	const SceNpCommunicationId *m_commId;
	const SceNpId *m_npId;
	const SceNpCommunicationPassphrase *m_passPhrase;
	SceUChar8 m_ticket[0x600];
	const char *m_reserved;
	SceUInt32 *m_userId;
	NpMatching2ServerData *m_sessionKey;
	NpMatching2ServerData *m_sessionData;
	NpMatching2ServerData *m_keepAliveData;
	SceUShort16 *m_keepAliveInterval;
};

/* tells the server the user no longer has a lobby or room session: the number set is the one */
class UpdateSessionHandler : public RequestHandler {
public:
	UpdateSessionHandler(SceUInt32 userId, NpMatching2ServerData *sessionKey,
		SceNpMatching2WorldNumber worldNumber);
	virtual ~UpdateSessionHandler();
	virtual int encode(void *buf, SceSize size);
	virtual int decode(const void *data, SceSize size);

	SceUInt32 m_userId;
	NpMatching2ServerData *m_sessionKey;
	SceNpMatching2WorldNumber m_worldNumber;
	SceNpMatching2RoomNumber m_roomNumber;
	SceNpMatching2LobbyNumber m_lobbyNumber;
};

/* the server's keep-alive request, sent by the library itself */
class KeepAliveHandler : public RequestHandler {
public:
	KeepAliveHandler(AutoPtr<Message> &message, MessageContext *context);
	virtual ~KeepAliveHandler();
	virtual int encode(void *buf, SceSize size);
	virtual int decode(const void *data, SceSize size);

	void setKeepAliveData(NpMatching2ServerData *keepAliveData);
	/* the worlds of the idle sessions */
	bool setWorldNumbers(const SceNpMatching2WorldNumber *worldNumber, SceUShort16 worldNum);

	SceNpMatching2WorldNumber *m_worldNumber;
	SceUShort16 m_worldNum;
	NpMatching2ServerData *m_keepAliveData;
	AutoPtr<Message> m_message;
	MessageContext *m_context;
};

/* the hook another library sets to watch the requests: hands it a request's end */
void npMatching2TraceRequest(SceNpMatching2ContextId ctxId, SceNpMatching2RequestId requestId,
	SceUShort16 event, int errorCode, const void *data);

/* the request id as the title sees it: the two halves swapped */
#define NP_MATCHING2_REQUEST_ID_SWAP(id)	(((id) << 16) | ((id) >> 16))

/* the least timeout of a request */
#define TRANSACTION_TIMEOUT_MIN		3000000

class AbstractTransaction {
public:
	virtual ~AbstractTransaction() = 0;
	virtual SceNpMatching2RequestId getRequestId(void) = 0;
	virtual SceNpMatching2RequestCallback getCallback(void) = 0;
	virtual void *getCallbackArg(void) = 0;
	virtual SceUInt64 getDeadline(void) = 0;
	virtual SceNpMatching2ContextId getContextId(void) = 0;
	virtual void setRequestId(SceNpMatching2RequestId requestId) = 0;
	virtual void setCallback(SceNpMatching2RequestCallback cbFunc) = 0;
	virtual void setCallbackArg(void *cbFuncArg) = 0;
	/* microseconds from now; 0: the default, at least the minimum */
	virtual void setTimeout(SceUInt32 timeout) = 0;
	virtual void setContextId(SceNpMatching2ContextId ctxId) = 0;
	/* the request message into buf; its size */
	virtual int encode(void *buf, SceSize size) = 0;
	/* the reply message */
	virtual int decode(const void *data, SceSize size) = 0;
	/* calls back with errorCode */
	virtual void fail(int errorCode) = 0;
	virtual bool isExpired(void) = 0;
};

/*
 * A request in flight: the reply handler of its message, and the callback, argument and
 * deadline of the title's request. A transaction made to follow another takes those over, and
 * once its reply is decoded has the sender send the one it follows.
 */
class Transaction : public AbstractTransaction, public TransactionListener {
public:
	Transaction(const AutoPtr<TransactionSender> &sender, const AutoPtr<Transaction> &parent,
		AutoPtr<ReplyHandler> &handler);
	virtual ~Transaction();
	virtual SceNpMatching2RequestId getRequestId(void);
	virtual SceNpMatching2RequestCallback getCallback(void)
	{
		return m_callback;
	}
	virtual void *getCallbackArg(void)
	{
		return m_callbackArg;
	}
	virtual SceUInt64 getDeadline(void)
	{
		return m_deadline;
	}
	virtual SceNpMatching2ContextId getContextId(void)
	{
		return m_ctxId;
	}
	virtual void setRequestId(SceNpMatching2RequestId requestId);
	virtual void setCallback(SceNpMatching2RequestCallback cbFunc)
	{
		m_callback = cbFunc;
	}
	virtual void setCallbackArg(void *cbFuncArg)
	{
		m_callbackArg = cbFuncArg;
	}
	virtual void setTimeout(SceUInt32 timeout);
	virtual void setContextId(SceNpMatching2ContextId ctxId)
	{
		m_ctxId = ctxId;
	}
	virtual int encode(void *buf, SceSize size);
	virtual int decode(const void *data, SceSize size);
	virtual void fail(int errorCode);
	virtual bool isExpired(void);
	virtual void complete(const void *data);

	SceNpMatching2ContextId m_ctxId;
	SceNpMatching2RequestCallback m_callback;
	void *m_callbackArg;
	SceUInt64 m_deadline;
	AutoPtr<TransactionSender> m_sender;
	AutoPtr<Transaction> m_parent;
	AutoPtr<ReplyHandler> m_handler;
};

/* a byte string of the server's login reply, kept to be sent back */
#define NP_MATCHING2_SERVER_DATA_MAX		512

struct NpMatching2ServerData {
	SceUInt32 size;
	SceUChar8 data[NP_MATCHING2_SERVER_DATA_MAX];
};

/* Socket::m_state */
#define SOCKET_STATE_CLOSED		0
#define SOCKET_STATE_CONNECTING		1
#define SOCKET_STATE_CONNECTED		2

/* a SceNet error from an errno */
#define NET_ERROR_BASE			0x80410100

/* the malloc, realloc and free a socket's resolver allocates with */
#define ALLOCATOR_STATE_READY		0
#define ALLOCATOR_STATE_NONE		2	/* no functions set */

class Allocator {
public:
	Allocator(void);
	~Allocator();
	/* false: already set */
	bool init(void *(*allocFunc)(SceSize size), void *(*reallocFunc)(void *ptr, SceSize size),
		void (*freeFunc)(void *ptr));
	void *alloc(SceSize size);
	void *realloc(void *ptr, SceSize size);
	void free(void *ptr);

	int m_state;
	void *(*m_allocFunc)(SceSize size);
	void *(*m_reallocFunc)(void *ptr, SceSize size);
	void (*m_freeFunc)(void *ptr);
};

/* a socket to one host, resolved by name, polled through an epoll */
class Socket {
public:
	Socket(void);
	virtual ~Socket()
	{
	}
	virtual int send(const void *buf, SceSize len) = 0;
	/* without blocking */
	virtual int recv(void *buf, SceSize len) = 0;
	/* the name the SSL session checks the server's certificate against */
	virtual void setHostName(const char *hostName)
	{
	}
	/* false: no memory */
	virtual bool setup(void) = 0;
	virtual int open(void) = 0;
	virtual int connect(const SceNetSockaddrIn *addr) = 0;
	virtual int close(void) = 0;
	/* true: set up, its resolver allocating with those functions */
	bool init(const char *name, void *(*allocFunc)(SceSize size),
		void *(*reallocFunc)(void *ptr, SceSize size), void (*freeFunc)(void *ptr));
	/* what the socket is ready for, without waiting; a socket error as a SceNet error */
	int poll(bool *writable, bool *readable);
	/* connects within timeout microseconds and polls the socket from then on */
	int connectAddress(const SceNetSockaddrIn *addr, int timeout);
	/* resolves the host and connects to it */
	int connectHost(const char *hostName, SceUShort16 port, int timeout, int retry);
	/* closes the socket and drops the epoll and resolver */
	void term(void);
	/* aborts the resolver and the socket */
	int abort(void);
	static void *resolverAlloc(SceSize size, SceNetId rid, const char *name, void *user);
	static void resolverFree(void *ptr, SceNetId rid, const char *name, void *user);

	volatile int32_t m_aborted;
	const char *m_name;
	volatile int32_t m_sock;		/* -1: none */
	SceNetSockaddrIn m_addr;
	volatile int32_t m_resolverId;	/* -1: none */
	int m_epollId;			/* -1: none */
	int m_state;
	Allocator m_allocator;
};

class TcpSocket : public Socket {
public:
	TcpSocket(void);
	virtual ~TcpSocket();
	virtual int send(const void *buf, SceSize len);
	virtual int recv(void *buf, SceSize len);
	virtual bool setup(void);
	virtual int open(void);
	virtual int connect(const SceNetSockaddrIn *addr);
	virtual int close(void);
	int setNoDelay(void);
};

/* a TCP socket with an SSL session over it */
/*
 * What SceHttp_A9A39BA1 checks the server's certificate chain with: libhttp's SSL context
 * without its lock functions.
 */
struct NpMatching2SslVerify {
	SceUInt32 sslFlags;		/* SCE_HTTPS_FLAG_*, SSL_FLAG_* */
	const char *hostName;
	int *sslError;
	SceUInt32 *sslErrorDetail;
	SceHttpsCallback callback;
	void *userArg;
	void *(*alloc)(void *arg, SceSize size);
	void *(*realloc)(void *arg, void *ptr, SceSize size);
	void (*free)(void *arg, void *ptr);
	void *allocatorArg;
};

/* libhttp's own flags: look the issuer up in the CA lists, only in the system's store */
#define SSL_FLAG_CA_SEARCH		0x40
#define SSL_FLAG_SYSTEM_CA_ONLY		0x100

/* an SSL context and connection over a socket */
struct NpMatching2SslSession {
	void *ctx;
	struct ssl_st *ssl;
	int sslError;
	SceUInt32 sslErrorDetail;
	struct NpMatching2SslVerify verify;
};

/* the handshake over sock, the context made first if there is none */
int npMatching2SslConnect(struct NpMatching2SslSession *session, SceNetId sock);
void npMatching2SslTerm(struct NpMatching2SslSession *session);
int npMatching2SslWrite(struct NpMatching2SslSession *session, const void *buf, SceSize len);
int npMatching2SslRead(struct NpMatching2SslSession *session, void *buf, SceSize len);

class SslSocket : public TcpSocket {
public:
	SslSocket(void);
	virtual ~SslSocket();
	virtual int send(const void *buf, SceSize len);
	virtual int recv(void *buf, SceSize len);
	virtual void setHostName(const char *hostName);
	virtual bool setup(void);
	virtual int connect(const SceNetSockaddrIn *addr);
	virtual int close(void);
	/* the SSL library's allocator, arg the socket */
	static void *allocCallback(void *arg, SceSize size);
	static void *reallocCallback(void *arg, void *ptr, SceSize size);
	static void freeCallback(void *arg, void *ptr);

	struct NpMatching2SslSession *m_ssl;
};

/*
 * The messages of the matching protocol: a 4-byte header with the protocol version, the kind
 * of message and the length of the whole message, then for a request, a reply or a notification
 * a 28-byte header of its own, then the body. Both headers are in network byte order on the wire.
 */
#define NP_MATCHING2_PACKET_VERSION		0x10	/* in the high nibble of the first byte */
#define NP_MATCHING2_PACKET_VERSION_MASK	0xF0
#define NP_MATCHING2_PACKET_REVISION		0x03	/* in the low nibble: what the library sends */
#define NP_MATCHING2_PACKET_REVISION_MASK	0x0F
#define NP_MATCHING2_PACKET_REQUEST		1
#define NP_MATCHING2_PACKET_REPLY		2
#define NP_MATCHING2_PACKET_NOTIFY		4

struct NpMatching2PacketHeader {
	SceChar8 version;
	SceUChar8 kind;
	SceUShort16 length;		/* the header included */
};

/* a notification's option, in the top bits of the word a reply has its request id in */
#define NP_MATCHING2_NOTIFY_OPTION_SHIFT	28

struct NpMatching2MessageHeader {
	SceUShort16 command;		/* of a notification: its type */
	SceUChar8 errorCode;		/* of a reply: the server's error, 0 for none */
	SceUChar8 flags;
	SceUInt32 requestId;
	SceUChar8 session[4];		/* the lobby or room a session request is for */
	SceUChar8 digest[16];		/* the request signed with the session key */
};

/* packet.cpp: the headers from the wire; their size, else an error */
int npMatching2DecodePacketHeader(const void *data, SceSize size,
	struct NpMatching2PacketHeader *header);
int npMatching2DecodeReplyHeader(const void *data, SceSize size,
	struct NpMatching2MessageHeader *header);
int npMatching2DecodeNotifyHeader(const void *data, SceSize size,
	struct NpMatching2MessageHeader *header);

/* the digest a request is signed with: HMAC-SHA1 of data with key */
#define NP_MATCHING2_DIGEST_SIZE		20
void npMatching2HmacSha1(const void *key, SceSize keySize, const void *data, SceSize dataSize,
	SceUChar8 *digest);
/* the packet header of a message length bytes long, the header included; its size */
int npMatching2EncodePacketHeader(void *buf, SceUChar8 kind, SceUShort16 length);
/*
 * Both headers of a request into buf, in front of the body already there; their size. A lobby
 * or room request but the create and join ones has the number in session[1] byte-swapped in
 * place. With a key the message is signed: its digest goes in the header.
 */
/* the user a request is from, in the session field of its header */
union NpMatching2MessageUser {
	SceUInt32 userId;
	SceUShort16 half[2];
};

/* the commands of the requests */
#define NP_MATCHING2_COMMAND_CONNECT		0x1001
#define NP_MATCHING2_COMMAND_LOGIN		0x1002
#define NP_MATCHING2_COMMAND_KEEP_ALIVE		0x1003
#define NP_MATCHING2_COMMAND_SET_USER_INFO	0x1006
#define NP_MATCHING2_COMMAND_GET_USER_INFO_LIST	0x1007
#define NP_MATCHING2_COMMAND_GET_WORLD_INFO_LIST	0x1008
#define NP_MATCHING2_COMMAND_GET_LOBBY_INFO_LIST	0x1100
#define NP_MATCHING2_COMMAND_CONNECT_LOBBY	0x1102
/* what the client reports back to the server, with the ticket the lobby server sent */
#define NP_MATCHING2_COMMAND_LOBBY_JOINED	0x1103
#define NP_MATCHING2_COMMAND_LOBBY_LEFT		0x1104
#define NP_MATCHING2_COMMAND_LOBBY_CLOSED	0x1105
#define NP_MATCHING2_COMMAND_JOIN_LOBBY		0x1109
#define NP_MATCHING2_COMMAND_LOBBY_UPDATED	0x110A
#define NP_MATCHING2_COMMAND_UPDATE_LOBBY_SESSION	0x110B
#define NP_MATCHING2_COMMAND_SEARCH_ROOM	0x1200
#define NP_MATCHING2_COMMAND_CONNECT_ROOM	0x1202
#define NP_MATCHING2_COMMAND_ROOM_JOINED	0x1203
#define NP_MATCHING2_COMMAND_ROOM_LEFT		0x1204
#define NP_MATCHING2_COMMAND_ROOM_CLOSED	0x1205
#define NP_MATCHING2_COMMAND_GET_ROOM_MEMBER_DATA_EXTERNAL_LIST	0x1206
#define NP_MATCHING2_COMMAND_SET_ROOM_DATA_EXTERNAL	0x1207
#define NP_MATCHING2_COMMAND_GET_ROOM_DATA_EXTERNAL_LIST	0x1208
#define NP_MATCHING2_COMMAND_JOIN_ROOM		0x1209
#define NP_MATCHING2_COMMAND_ROOM_UPDATED	0x120A
#define NP_MATCHING2_COMMAND_UPDATE_ROOM_SESSION	0x120B
/* SearchRoom with SCE_NP_MATCHING2_SEARCH_ROOM_OPTION_RANDOM */
#define NP_MATCHING2_COMMAND_SEARCH_ROOM_RANDOM	0x120C
/* the hosts of a lobby or room connection, as named ids */
#define NP_MATCHING2_COMMAND_GET_HOST_LIST	0x2001
/* on the lobby's own connection: entering it as the user, or with the session's notify type */
#define NP_MATCHING2_COMMAND_ENTER_LOBBY	0x3100
#define NP_MATCHING2_COMMAND_REENTER_LOBBY	0x3101
#define NP_MATCHING2_COMMAND_LEAVE_LOBBY	0x3102
#define NP_MATCHING2_COMMAND_SEND_LOBBY_CHAT_MESSAGE	0x3108
/* on the room's own connection, named after the request events that send them */
#define NP_MATCHING2_COMMAND_CREATE_JOIN_ROOM	0x3200
#define NP_MATCHING2_COMMAND_ENTER_ROOM		0x3201
#define NP_MATCHING2_COMMAND_LEAVE_ROOM		0x3202
#define NP_MATCHING2_COMMAND_SET_ROOM_DATA_INTERNAL	0x3204
#define NP_MATCHING2_COMMAND_GET_ROOM_DATA_INTERNAL	0x3205
#define NP_MATCHING2_COMMAND_SET_ROOM_MEMBER_DATA_INTERNAL	0x3206
#define NP_MATCHING2_COMMAND_GET_ROOM_MEMBER_DATA_INTERNAL	0x3207
#define NP_MATCHING2_COMMAND_SEND_ROOM_CHAT_MESSAGE	0x3208
#define NP_MATCHING2_COMMAND_SEND_ROOM_MESSAGE	0x320A
#define NP_MATCHING2_COMMAND_GRANT_ROOM_OWNER	0x3210
#define NP_MATCHING2_COMMAND_KICKOUT_ROOM_MEMBER	0x3211

/* the notifications of a lobby's or room's own connection */
#define NP_MATCHING2_COMMAND_LOBBY_CHAT_MESSAGE	0x3109
#define NP_MATCHING2_COMMAND_LOBBY_MESSAGE	0x310B
#define NP_MATCHING2_COMMAND_LOBBY_MEMBER_JOINED	0x310C
#define NP_MATCHING2_COMMAND_LOBBY_MEMBER_DATA_INTERNAL_UPDATED	0x310D
#define NP_MATCHING2_COMMAND_LOBBY_DATA_INTERNAL_UPDATED	0x310E
#define NP_MATCHING2_COMMAND_LOBBY_MEMBER_LEFT	0x310F
#define NP_MATCHING2_COMMAND_LOBBY_LEFT_NOTIFY	0x3112
#define NP_MATCHING2_COMMAND_LOBBY_DESTROYED	0x3113
#define NP_MATCHING2_COMMAND_ROOM_CHAT_MESSAGE	0x3209
#define NP_MATCHING2_COMMAND_ROOM_MESSAGE	0x320B
#define NP_MATCHING2_COMMAND_ROOM_MEMBER_JOINED	0x320C
#define NP_MATCHING2_COMMAND_ROOM_MEMBER_DATA_INTERNAL_UPDATED	0x320D
#define NP_MATCHING2_COMMAND_ROOM_DATA_INTERNAL_UPDATED	0x320E
#define NP_MATCHING2_COMMAND_ROOM_MEMBER_LEFT	0x320F
#define NP_MATCHING2_COMMAND_ROOM_OWNER_CHANGED	0x3212
#define NP_MATCHING2_COMMAND_ROOM_DESTROYED	0x3213

/* the flag of a request that opens a session on a lobby or room's own connection */
#define NP_MATCHING2_MESSAGE_FLAG_SESSION	2

/* what an encoded request starts with: the packet header, then the message header */
#define NP_MATCHING2_REQUEST_HEADER_SIZE	32
/* the size of the key a request without a session is signed with */
#define NP_MATCHING2_SIGNATURE_KEY_SIZE		16

int npMatching2EncodeMessageHeader(void *buf, SceSize size, SceUShort16 command,
	SceUChar8 errorCode, SceUChar8 flags, SceUInt32 requestId, union NpMatching2MessageUser *user,
	SceUShort16 length, const void *key, SceSize keySize);

/*
 * The body of a message is a run of elements: a 16-bit word with the type in the low 12 bits
 * and its kind in the high 4, a 16-bit size, then the data. An element of one type may hold
 * elements of others. The table below gives each type its least and greatest size (0: no
 * greatest, the size is fixed) and kind.
 */
#define NP_MATCHING2_ELEMENT_HEADER_SIZE	4
#define NP_MATCHING2_ELEMENT_TYPE_MASK		0xFFF
#define NP_MATCHING2_ELEMENT_KIND_SHIFT		12
#define NP_MATCHING2_ELEMENT_TYPE_NUM		119

struct NpMatching2ElementInfo {
	SceUShort16 minSize;
	SceUShort16 maxSize;
	SceUChar8 kind;
	SceUChar8 padding[3];
};

/* the element types the codec knows by name (names ours) */
#define NP_MATCHING2_ELEMENT_DATA		1
#define NP_MATCHING2_ELEMENT_LIST		2	/* a header of the type and number of the elements in it */
#define NP_MATCHING2_ELEMENT_RANGE_LIST		3	/* a list header, then a 16-bit start index and total */
#define NP_MATCHING2_ELEMENT_RANGE_FILTER	4
#define NP_MATCHING2_ELEMENT_ATTRIBUTE_ID	5
#define NP_MATCHING2_ELEMENT_FLAG_FILTER	6
#define NP_MATCHING2_ELEMENT_INT_FILTER		7
#define NP_MATCHING2_ELEMENT_BIN_FILTER		8
#define NP_MATCHING2_ELEMENT_STRING		9
#define NP_MATCHING2_ELEMENT_NAMED_ID		10
#define NP_MATCHING2_ELEMENT_NP_ID		11
#define NP_MATCHING2_ELEMENT_ONLINE_NAME	12
#define NP_MATCHING2_ELEMENT_AVATAR_URL		13
#define NP_MATCHING2_ELEMENT_ONLINE_ID		14
#define NP_MATCHING2_ELEMENT_ENVIRONMENT	15
#define NP_MATCHING2_ELEMENT_COMMUNICATION_ID	16
#define NP_MATCHING2_ELEMENT_TICKET		17
#define NP_MATCHING2_ELEMENT_ENTITLEMENT_ID	18
#define NP_MATCHING2_ELEMENT_USER_ID		20
#define NP_MATCHING2_ELEMENT_PASSPHRASE		21
/* the NAT type of the console, as the signaling library found it */
#define NP_MATCHING2_ELEMENT_NAT_TYPE		19
#define NP_MATCHING2_ELEMENT_MEMBER_ID		22
#define NP_MATCHING2_ELEMENT_BLOCK_KICK_FLAG	23
/* the kind of the servers a host list is asked for */
#define NP_MATCHING2_ELEMENT_HOST_KIND		25
#define NP_MATCHING2_ELEMENT_MESSAGE		26
/* the message of SendRoomMessage; 26 is the chat message */
#define NP_MATCHING2_ELEMENT_ROOM_MESSAGE	27
#define NP_MATCHING2_ELEMENT_TEAM_ID		28
#define NP_MATCHING2_ELEMENT_CONNECT_RESULT	29
#define NP_MATCHING2_ELEMENT_SESSION		30
#define NP_MATCHING2_ELEMENT_ADDRESS		31
/* the key of the lobby or room joined */
#define NP_MATCHING2_ELEMENT_TARGET_KEY		32
/* what the lobby server hands back with the key; the library keeps none of it */
#define NP_MATCHING2_ELEMENT_TARGET_DATA	33
#define NP_MATCHING2_ELEMENT_SESSION_KEY	34
#define NP_MATCHING2_ELEMENT_SESSION_DATA	35
/* the key of the session on the lobby or room's own connection */
#define NP_MATCHING2_ELEMENT_TARGET_SESSION_KEY	36
#define NP_MATCHING2_ELEMENT_PRESENCE_OPT_DATA	40
#define NP_MATCHING2_ELEMENT_WORLD_NUMBER	41
#define NP_MATCHING2_ELEMENT_WORLD_INFO		42
#define NP_MATCHING2_ELEMENT_LOBBY_SESSION_TICKET	43
#define NP_MATCHING2_ELEMENT_LOBBY_NUMBER	46
#define NP_MATCHING2_ELEMENT_NOTIFY_TYPE	47
#define NP_MATCHING2_ELEMENT_LOBBY_MEMBER_ID	48
#define NP_MATCHING2_ELEMENT_LOBBY_MEMBER_FLAG_ATTR	49
#define NP_MATCHING2_ELEMENT_LOBBY_DATA		50
#define NP_MATCHING2_ELEMENT_LOBBY_INFO		51
#define NP_MATCHING2_ELEMENT_LOBBY_MEMBER_DATA_INTERNAL	54
#define NP_MATCHING2_ELEMENT_ROOM_SESSION_TICKET	58
#define NP_MATCHING2_ELEMENT_ROOM_NUMBER	61
/* the room's counterpart of NOTIFY_TYPE */
#define NP_MATCHING2_ELEMENT_ROOM_NOTIFY_TYPE	62
#define NP_MATCHING2_ELEMENT_MAX_SLOT		63
#define NP_MATCHING2_ELEMENT_ROOM_FLAG_ATTR	64
#define NP_MATCHING2_ELEMENT_ROOM_GROUP		65
#define NP_MATCHING2_ELEMENT_BLOCKED_USER	66
#define NP_MATCHING2_ELEMENT_ALLOWED_USER	67
/* where a room message goes, as the protocol sends it */
#define NP_MATCHING2_ELEMENT_ROOM_MESSAGE_DESTINATION	68
#define NP_MATCHING2_ELEMENT_ROOM_DATA_EXTERNAL	69
#define NP_MATCHING2_ELEMENT_ROOM_PASSWORD	70
#define NP_MATCHING2_ELEMENT_GROUP_LABEL	72
#define NP_MATCHING2_ELEMENT_ROOM_MEMBER_DATA_EXTERNAL	74
#define NP_MATCHING2_ELEMENT_ROOM_MEMBER_DATA_INTERNAL	75
#define NP_MATCHING2_ELEMENT_GROUP_CONFIG	71
#define NP_MATCHING2_ELEMENT_MEMBER_FLAG_ATTR	73
#define NP_MATCHING2_ELEMENT_KEEP_ALIVE_DATA	93
#define NP_MATCHING2_ELEMENT_USER_INFO		94
#define NP_MATCHING2_ELEMENT_USER_BIN_ATTR	95
#define NP_MATCHING2_ELEMENT_MESSAGE_DESTINATION	96
#define NP_MATCHING2_ELEMENT_EVENT_CAUSE	98
#define NP_MATCHING2_ELEMENT_OPTION		100
/* 1 from every caller */
#define NP_MATCHING2_ELEMENT_UPDATE_NOTIFY	105
#define NP_MATCHING2_ELEMENT_PASSWORD_SLOT_MASK	106
#define NP_MATCHING2_ELEMENT_ROOM_OPT_DATA	108
#define NP_MATCHING2_ELEMENT_ROOM_INTERNAL_OPT_DATA	109
/* the console's address as the STUN server sees it */
#define NP_MATCHING2_ELEMENT_MAPPED_ADDR	110
#define NP_MATCHING2_ELEMENT_SIGNATURE		111
/* when the server made the change asked for */
#define NP_MATCHING2_ELEMENT_UPDATE_DATE	112
#define NP_MATCHING2_ELEMENT_ROOM_DATA_INTERNAL	113
#define NP_MATCHING2_ELEMENT_LOBBY_DATA_INTERNAL	114
#define NP_MATCHING2_ELEMENT_SERVER_ID		115
#define NP_MATCHING2_ELEMENT_KEEP_ALIVE_INTERVAL	116
#define NP_MATCHING2_ELEMENT_MESSAGE_FILTERED	117
#define NP_MATCHING2_ELEMENT_JOINED_SESSION	118

/* an element a decoder takes: its type, and whether a message without it is bad */
struct NpMatching2ElementSpec {
	SceUShort16 type;
	SceUInt32 required;
};

/* called for each element of the spec found: its data, the size clamped to the type's */
typedef int (*NpMatching2ElementCallback)(const struct NpMatching2ElementSpec *spec,
	const void *data, SceUShort16 size, void *arg);
/* called for each element of an array: item is where it goes; the size of an item */
typedef int (*NpMatching2ArrayCallback)(SceUShort16 type, const void *data, SceUShort16 size,
	void *item, void *arg);

/* the most a range of a list request may give */
#define NP_MATCHING2_LIST_RANGE_MAX	0xFFFF
/* the 16-bit range of a list request */
struct NpMatching2ListRange {
	SceUShort16 startIndex;
	SceUShort16 max;
};

/* a room group as the protocol sends it */
struct NpMatching2GroupConfigElement {
	SceUChar8 slotNum;
	SceUChar8 withPassword;
	SceNpMatching2GroupLabel label;
};

/* a room group's label as a room's internal data carries it */
struct NpMatching2GroupLabelElement {
	SceNpMatching2RoomGroupId groupId;
	SceUChar8 withLabel;
	SceNpMatching2GroupLabel label;
};

/* a joined session as the protocol sends it */
struct NpMatching2JoinedSessionElement {
	SceNpMatching2SessionType sessionType;
	SceUShort16 serverId;
	SceUShort16 worldNumber;
	SceUShort16 lobbyNumber;
	SceUShort16 roomNumber;
	SceRtcTick joinDate;
};

/* the option of a member's event: a byte, and the member's NP id when there is one */
struct NpMatching2OptionElement {
	SceUChar8 data;
	SceUInt32 withNpId;
	SceNpId npId;
};

/* a binary attribute as the decoders leave it, the data in its own block */
struct NpMatching2BinAttrElement {
	SceNpMatching2AttributeId id;
	void *ptr;
	SceSize size;
};

/* a string with a 16-bit id, the string first */
struct NpMatching2NamedIdElement {
	char name[130];
	SceUShort16 id;
};

/* an address the server hands out: the port as it is on the wire, then a named id */
struct NpMatching2AddressElement {
	SceUChar8 family;
	SceUShort16 port;
	SceUChar8 flags;
	SceUShort16 id;
	char name[130];
};

/* a binary blob the decoder copies into a buffer it grows */
struct NpMatching2BlobTarget {
	void **ptr;
	SceSize *size;
};

int npMatching2EncodeElementHeader(void *buf, SceSize size, SceUShort16 type, SceUShort16 dataSize);
int npMatching2EncodeElement(void *buf, SceSize size, SceUShort16 type, SceUShort16 dataSize,
	const void *data);
/* the elements of spec found in data passed to callback; the size read, else an error */
int npMatching2DecodeElements(const void *data, SceSize size,
	const struct NpMatching2ElementSpec *spec, SceUInt32 specNum,
	NpMatching2ElementCallback callback, void *arg);
/* num elements of type into an array of arraySize bytes, *array; the number read */
int npMatching2DecodeElementArray(SceUShort16 type, const void *data, SceUShort16 size,
	SceUShort16 num, void **array, SceSize arraySize, NpMatching2ArrayCallback callback,
	void *arg);

int npMatching2EncodeCommunicationId(void *buf, SceSize size, const SceNpCommunicationId *commId);
int npMatching2EncodeNpId(void *buf, SceSize size, const SceNpId *npId);
int npMatching2EncodeIntAttrs(void *buf, SceSize size, const SceNpMatching2IntAttr *attr,
	SceUInt32 attrNum);
int npMatching2EncodeBinAttrs(void *buf, SceSize size, const SceNpMatching2BinAttr *attr,
	SceUInt32 attrNum);
int npMatching2EncodeOnlineIds(void *buf, SceSize size, SceUShort16 type,
	const SceNpOnlineId *onlineId, SceUInt32 num);
int npMatching2EncodeRangeFilter(void *buf, SceSize size, const struct NpMatching2ListRange *range);
int npMatching2EncodeFlagFilter(void *buf, SceSize size, SceNpMatching2FlagAttr flagFilter,
	SceUShort16 attrType, SceNpMatching2FlagAttr flagAttr);
int npMatching2EncodeIntSearchFilters(void *buf, SceSize size,
	const SceNpMatching2IntSearchFilter *filter, SceUInt32 filterNum);
int npMatching2EncodeBinSearchFilters(void *buf, SceSize size,
	const SceNpMatching2BinSearchFilter *filter, SceUInt32 filterNum);
int npMatching2EncodeAttributeIds(void *buf, SceSize size, const SceNpMatching2AttributeId *attrId,
	SceUInt32 attrIdNum);
int npMatching2EncodeUInt32(void *buf, SceSize size, SceUShort16 type, SceUInt32 value);
int npMatching2EncodeGroupConfigs(void *buf, SceSize size,
	const struct NpMatching2GroupConfigElement *config, SceUInt32 configNum);
int npMatching2EncodeBinAttrInternal(void *buf, SceSize size, const SceNpMatching2BinAttr *attr);
int npMatching2EncodeMemberBinAttrsInternal(void *buf, SceSize size,
	const SceNpMatching2BinAttr *attr, SceUInt32 attrNum);
int npMatching2EncodeJoinedSession(void *buf, SceSize size,
	const struct NpMatching2JoinedSessionElement *session);
int npMatching2EncodeOption(void *buf, SceSize size, const struct NpMatching2OptionElement *option);
int npMatching2EncodeMemberIds(void *buf, SceSize size, const SceNpMatching2RoomMemberId *memberId,
	SceUInt32 memberIdNum);
int npMatching2EncodeWorldNumbers(void *buf, SceSize size,
	const SceNpMatching2WorldNumber *worldNumber, SceUInt32 worldNum);

int npMatching2DecodeNpId(const void *data, SceUShort16 size, SceNpId *npId);
int npMatching2DecodeNamedId(const void *data, SceSize size, SceUShort16 *id, char *name);
int npMatching2DecodeNamedIds(const void *data, SceUShort16 size, SceUInt32 *num,
	struct NpMatching2NamedIdElement **array);
int npMatching2DecodeAddress(const void *data, SceSize size,
	struct NpMatching2AddressElement *address);
int npMatching2DecodeFlagFilter(const void *data, SceSize size, SceUShort16 attrType,
	SceNpMatching2FlagAttr *flagFilter, SceNpMatching2FlagAttr *flagAttr);
int npMatching2DecodeDate(const void *data, SceUShort16 size, SceRtcTick *date);
int npMatching2DecodeBinAttr(const void *data, SceSize size, SceNpMatching2AttributeId id,
	struct NpMatching2BinAttrElement *attr);
int npMatching2DecodeGroupConfig(const void *data, SceUShort16 size,
	struct NpMatching2GroupConfigElement *config);
int npMatching2DecodeBlob(const void *data, SceUShort16 size, void **ptr, SceSize *blobSize);
int npMatching2DecodeLobbySession(const void *data, SceUShort16 size,
	struct NpMatching2JoinedSessionElement *session);
int npMatching2DecodeJoinedSession(const void *data, SceUShort16 size,
	struct NpMatching2JoinedSessionElement *session);
int npMatching2DecodeJoinedSessions(const void *data, SceUShort16 size, SceUInt32 *num,
	struct NpMatching2JoinedSessionElement **array);
int npMatching2DecodeOption(const void *data, SceUShort16 size,
	struct NpMatching2OptionElement *option);

/* codec.cpp */
/* a user of a GetUserInfoList reply, before it is made the title's */
struct NpMatching2UserInfoElement {
	SceNpId npId;
	struct NpMatching2BinAttrElement userBinAttr;
	struct NpMatching2JoinedSessionElement *joinedSession;
	SceUInt32 joinedSessionNum;
};
/* the users in one array, *user, to be freed with npMatching2FreeUserInfoArray */
int _sceNpMatching2ParseGetUserInfoList(const void *data, SceSize size, SceUShort16 *userNum,
	struct NpMatching2UserInfoElement **user);
void npMatching2FreeUserInfoArray(struct NpMatching2UserInfoElement *user, SceUShort16 userNum);

/* codec_lobby.cpp */
/* a lobby of a GetLobbyInfoList reply; slot: two bits a slot of the lobby's members */
struct NpMatching2LobbyInfoElement {
	SceNpMatching2WorldNumber worldNumber;
	SceNpMatching2LobbyNumber lobbyNumber;
	SceNpMatching2FlagAttr flagAttr;
	SceUShort16 maxSlot;
	SceUChar8 slot[64];
	SceUChar8 padding[2];
	void *data;
	SceSize dataSize;
};
/* the named ids of a reply, in one block */
struct NpMatching2NamedIdList {
	SceUInt32 num;
	struct NpMatching2NamedIdElement *array;
};
int _sceNpMatching2CreateGetLobbyInfoList(void *buf, SceSize size,
	SceNpMatching2RequestId requestId, SceUInt32 userId, const NpMatching2ServerData *sessionKey,
	SceNpMatching2WorldNumber worldNumber, const struct NpMatching2ListRange *range,
	const SceNpMatching2AttributeId *attrId, SceUInt32 attrIdNum);
/* the lobbies in one array, *lobby, to be freed with npMatching2FreeLobbyInfoArray */
int _sceNpMatching2ParseGetLobbyInfoList(const void *data, SceSize size, SceUInt32 *startIndex,
	SceUInt32 *total, SceUInt32 *lobbyNum, struct NpMatching2LobbyInfoElement **lobby,
	SceNpEntitlementId *entitlementId, int *withEntitlementId, SceNpMatching2ServerId serverId,
	void *reserved);
void npMatching2FreeLobbyInfoArray(struct NpMatching2LobbyInfoElement *lobby,
	SceUShort16 lobbyNum);
int npMatching2EncodeConnectLobbyRequest(void *buf, SceSize size,
	SceNpMatching2RequestId requestId, SceUInt32 userId, const NpMatching2ServerData *sessionKey,
	const NpMatching2ServerData *ticket, const void *data, SceSize dataSize);
/* the address of the lobby server, *withAddress 1 when the reply has one */
int npMatching2DecodeConnectLobbyReply(const void *data, SceSize size,
	struct NpMatching2AddressElement *address, int *withAddress);
int npMatching2EncodeLobbyJoinedRequest(void *buf, SceSize size,
	SceNpMatching2RequestId requestId, SceUInt32 userId, const NpMatching2ServerData *sessionKey,
	const NpMatching2ServerData *ticket);
int npMatching2DecodeLobbyJoinedReply(void);
int npMatching2EncodeLobbyLeftRequest(void *buf, SceSize size,
	SceNpMatching2RequestId requestId, SceUInt32 userId, const NpMatching2ServerData *sessionKey,
	const NpMatching2ServerData *ticket);
int npMatching2DecodeLobbyLeftReply(void);
int npMatching2EncodeLobbyClosedRequest(void *buf, SceSize size,
	SceNpMatching2RequestId requestId, SceUInt32 userId, const NpMatching2ServerData *sessionKey,
	const NpMatching2ServerData *ticket);
int npMatching2DecodeLobbyClosedReply(void);
/* lobbyNumber 0: any lobby of the world */
int npMatching2EncodeJoinLobbyRequest(void *buf, SceSize size, SceNpMatching2RequestId requestId,
	SceUInt32 userId, const NpMatching2ServerData *sessionKey,
	SceNpMatching2WorldNumber worldNumber, SceNpMatching2LobbyNumber lobbyNumber);
/* the named ids in one block, namedId->array, to be freed with npMatching2Free */
int npMatching2DecodeJoinLobbyReply(const void *data, SceSize size,
	SceNpMatching2LobbyNumber *lobbyNumber, struct NpMatching2AddressElement *address,
	NpMatching2ServerData *sessionKey, struct NpMatching2NamedIdList *namedId,
	SceNpEntitlementId *entitlementId, int *withEntitlementId);
int npMatching2EncodeLobbyUpdatedRequest(void *buf, SceSize size,
	SceNpMatching2RequestId requestId, SceUInt32 userId, const NpMatching2ServerData *sessionKey,
	const NpMatching2ServerData *ticket);
int npMatching2DecodeLobbyUpdatedReply(void);
/* a number 0 is left out */
int npMatching2EncodeUpdateLobbySessionRequest(void *buf, SceSize size,
	SceNpMatching2RequestId requestId, SceUInt32 userId, const NpMatching2ServerData *sessionKey,
	SceNpMatching2WorldNumber worldNumber, SceNpMatching2LobbyNumber lobbyNumber);
int npMatching2DecodeUpdateLobbySessionReply(void);

/* codec_room.cpp */
/* the data a room's connection and its external data may carry */
struct NpMatching2RoomOptData {
	SceSize size;
	SceUChar8 data[64];
};
/* a room of a SearchRoom or GetRoomDataExternalList reply; slot: two bits a slot */
struct NpMatching2RoomDataExternalElement {
	SceNpMatching2WorldNumber worldNumber;
	SceNpMatching2LobbyNumber lobbyNumber;
	SceNpMatching2RoomNumber roomNumber;
	SceNpMatching2FlagAttr flagAttr;
	SceUShort16 maxSlot;
	SceUChar8 slot[16];
	SceUChar8 group[32];
	SceNpMatching2RoomPasswordSlotMask passwordSlotMask;
	SceNpMatching2IntAttr searchableIntAttr[SCE_NP_MATCHING2_ROOM_SEARCHABLE_INT_ATTR_EXTERNAL_NUM];
	struct NpMatching2BinAttrElement searchableBinAttr;
	struct NpMatching2BinAttrElement binAttr[SCE_NP_MATCHING2_ROOM_BIN_ATTR_EXTERNAL_NUM];
	SceNpId *owner;
	SceUChar8 reserved[8];
	struct NpMatching2RoomOptData optData;
};
int _sceNpMatching2CreateSearchRoomInfoList(void *buf, SceSize size, SceNpMatching2RequestId requestId,
	SceUInt32 userId, const NpMatching2ServerData *sessionKey, SceUShort16 command,
	SceNpMatching2WorldNumber worldNumber, SceNpMatching2LobbyNumber lobbyNumber,
	const struct NpMatching2ListRange *range, SceNpMatching2FlagAttr flagFilter,
	SceNpMatching2FlagAttr flagAttr, const SceNpMatching2IntSearchFilter *intFilter,
	SceUInt32 intFilterNum, const SceNpMatching2BinSearchFilter *binFilter,
	SceUInt32 binFilterNum, const SceNpMatching2AttributeId *attrId, SceUInt32 attrIdNum);
/* the rooms in one array, *room, to be freed with npMatching2FreeRoomDataExternalArray */
int _sceNpMatching2ParseSearchRoomInfoList(const void *data, SceSize size, SceUInt32 *startIndex,
	SceUInt32 *total, SceUInt32 *roomNum, struct NpMatching2RoomDataExternalElement **room);
void npMatching2FreeRoomDataExternalArray(struct NpMatching2RoomDataExternalElement *room,
	SceUShort16 roomNum);
int npMatching2EncodeConnectRoomRequest(void *buf, SceSize size,
	SceNpMatching2RequestId requestId, SceUInt32 userId, const NpMatching2ServerData *sessionKey,
	const NpMatching2ServerData *ticket, const SceNpMatching2IntAttr *intAttr,
	SceUInt32 intAttrNum, const SceNpMatching2BinAttr *binAttr, SceUInt32 binAttrNum,
	const struct NpMatching2RoomOptData *optData);
/* the address of the room server, *withAddress 1 when the reply has one */
int npMatching2DecodeConnectRoomReply(const void *data, SceSize size,
	struct NpMatching2AddressElement *address, int *withAddress);
int npMatching2EncodeRoomJoinedRequest(void *buf, SceSize size,
	SceNpMatching2RequestId requestId, SceUInt32 userId, const NpMatching2ServerData *sessionKey,
	const NpMatching2ServerData *ticket);
int npMatching2DecodeRoomJoinedReply(void);
int npMatching2EncodeRoomLeftRequest(void *buf, SceSize size,
	SceNpMatching2RequestId requestId, SceUInt32 userId, const NpMatching2ServerData *sessionKey,
	const NpMatching2ServerData *ticket);
int npMatching2DecodeRoomLeftReply(void);
int npMatching2EncodeRoomClosedRequest(void *buf, SceSize size,
	SceNpMatching2RequestId requestId, SceUInt32 userId, const NpMatching2ServerData *sessionKey,
	const NpMatching2ServerData *ticket);
int npMatching2DecodeRoomClosedReply(void);
int _sceNpMatching2CreateSetRoomInfo(void *buf, SceSize size,
	SceNpMatching2RequestId requestId, SceUInt32 userId, const NpMatching2ServerData *sessionKey,
	SceNpMatching2WorldNumber worldNumber, SceNpMatching2RoomNumber roomNumber,
	const SceNpMatching2IntAttr *intAttr, SceUInt32 intAttrNum,
	const SceNpMatching2BinAttr *binAttr, SceUInt32 binAttrNum,
	const struct NpMatching2RoomOptData *optData);
int _sceNpMatching2ParseSetRoomInfo(void);
int _sceNpMatching2CreateGetRoomInfoList(void *buf, SceSize size,
	SceNpMatching2RequestId requestId, SceUInt32 userId, const NpMatching2ServerData *sessionKey,
	SceNpMatching2WorldNumber worldNumber, const SceNpMatching2RoomNumber *roomNumber,
	SceUInt32 roomNumberNum, const SceNpMatching2AttributeId *attrId, SceUInt32 attrIdNum);
/* the rooms in one array, *room, to be freed with npMatching2FreeRoomDataExternalArray */
int _sceNpMatching2ParseGetRoomInfoList(const void *data, SceSize size,
	SceUShort16 *roomNum, struct NpMatching2RoomDataExternalElement **room);
/* lobbyNumber or roomNumber 0: left out */
int npMatching2EncodeJoinRoomRequest(void *buf, SceSize size, SceNpMatching2RequestId requestId,
	SceUInt32 userId, const NpMatching2ServerData *sessionKey,
	SceNpMatching2WorldNumber worldNumber, SceNpMatching2LobbyNumber lobbyNumber,
	SceNpMatching2RoomNumber roomNumber);
/* the named ids in one block, namedId->array, to be freed with npMatching2Free */
int npMatching2DecodeJoinRoomReply(const void *data, SceSize size,
	SceNpMatching2RoomNumber *roomNumber, struct NpMatching2AddressElement *address,
	NpMatching2ServerData *sessionKey, struct NpMatching2NamedIdList *namedId,
	SceNpEntitlementId *entitlementId, int *withEntitlementId);
int npMatching2EncodeRoomUpdatedRequest(void *buf, SceSize size,
	SceNpMatching2RequestId requestId, SceUInt32 userId, const NpMatching2ServerData *sessionKey,
	const NpMatching2ServerData *ticket);
int npMatching2DecodeRoomUpdatedReply(void);
/* a number 0 is left out */
int npMatching2EncodeUpdateRoomSessionRequest(void *buf, SceSize size,
	SceNpMatching2RequestId requestId, SceUInt32 userId, const NpMatching2ServerData *sessionKey,
	SceNpMatching2WorldNumber worldNumber, SceNpMatching2RoomNumber roomNumber);
int npMatching2DecodeUpdateRoomSessionReply(void);

/* codec_lobby_session.cpp */
/* a lobby as its own connection reports it */
struct NpMatching2LobbyDataInternalElement {
	SceUShort16 notifyType;		/* as the server sent it */
	SceNpMatching2FlagAttr flagAttr;
	SceUShort16 maxSlot;
	SceUChar8 memberSlot[64];
	SceNpMatching2LobbyBinAttrInternal binAttr[SCE_NP_MATCHING2_LOBBY_BIN_ATTR_INTERNAL_NUM];
};
/* a member of a lobby as its own connection reports it */
struct NpMatching2LobbyMemberDataInternalElement {
	SceNpMatching2LobbyMemberId memberId;
	SceRtcTick joinDate;
	SceNpMatching2FlagAttr flagAttr;
	SceNpId npId;
	SceNpMatching2LobbyMemberBinAttrInternal binAttr;
	struct NpMatching2JoinedSessionElement *joinedSession;
};
/* the members a lobby chat message is for */
#define NP_MATCHING2_MESSAGE_DESTINATION_SIZE	64
/* the members of a lobby a message goes to, a bit each (name ours) */
struct NpMatching2LobbyMessageDestination {
	SceUChar8 memberSlot[NP_MATCHING2_MESSAGE_DESTINATION_SIZE];
};
int npMatching2EncodeEnterLobbyRequest(void *buf, SceSize size, SceNpMatching2RequestId requestId,
	SceUInt32 userId, const NpMatching2ServerData *sessionKey,
	const NpMatching2ServerData *sessionData, const NpMatching2ServerData *keepAliveData,
	const NpMatching2ServerData *targetKey, SceNpMatching2FlagAttr flagAttr, int withFlagAttr,
	SceNpMatching2LobbyMemberId memberId, const SceNpMatching2BinAttr *memberBinAttr,
	SceUInt32 memberBinAttrNum, const SceNpMatching2BinAttr *binAttr,
	const struct NpMatching2JoinedSessionElement *joinedSession);
/* on failure the lobby and the member are freed */
int npMatching2DecodeEnterLobbyReply(const void *data, SceSize size,
	SceNpMatching2LobbyMemberId memberId, NpMatching2ServerData *targetSessionKey,
	NpMatching2ServerData *ticket, NpMatching2ServerData *targetData,
	struct NpMatching2LobbyDataInternalElement *lobby,
	struct NpMatching2LobbyMemberDataInternalElement *member);
void npMatching2FreeLobbyBinAttrInternalArray(SceNpMatching2LobbyBinAttrInternal *attr,
	SceUShort16 attrNum);
void npMatching2FreeLobbyDataInternal(struct NpMatching2LobbyDataInternalElement *lobby);
int npMatching2EncodeReenterLobbyRequest(void *buf, SceSize size,
	SceNpMatching2RequestId requestId, SceUShort16 notifyType,
	const NpMatching2ServerData *sessionKey, const NpMatching2ServerData *sessionData,
	const NpMatching2ServerData *keepAliveData, const NpMatching2ServerData *targetData,
	const SceNpMatching2BinAttr *binAttr, const struct NpMatching2JoinedSessionElement *joinedSession,
	const NpMatching2ServerData *targetKey, const SceNpMatching2PresenceOptionData *optData);
int npMatching2DecodeReenterLobbyReply(const void *data, SceSize size,
	SceNpMatching2LobbyMemberId *memberId, NpMatching2ServerData *targetSessionKey,
	NpMatching2ServerData *ticket, NpMatching2ServerData *targetData,
	struct NpMatching2LobbyDataInternalElement *lobby,
	struct NpMatching2LobbyMemberDataInternalElement *member);
int _sceNpMatching2CreateLeaveLobby(void *buf, SceSize size, SceNpMatching2RequestId requestId,
	SceUShort16 notifyType, SceUShort16 requestType, const NpMatching2ServerData *sessionKey,
	const SceNpMatching2PresenceOptionData *optData);
int _sceNpMatching2ParseLeaveLobby(const void *data, SceSize size,
	NpMatching2ServerData *ticket);
void npMatching2FreeLobbyMemberDataInternal(struct NpMatching2LobbyMemberDataInternalElement *member);
int _sceNpMatching2CreateSendLobbyChatMessage(void *buf, SceSize size,
	SceNpMatching2RequestId requestId, SceUShort16 notifyType, SceUShort16 requestType,
	const NpMatching2ServerData *sessionKey, const void *destination, const void *msg,
	SceSize msgLen, const struct NpMatching2OptionElement *option);
int _sceNpMatching2ParseSendLobbyChatMessage(const void *data, SceSize size, void *destination,
	SceUChar8 *filtered);
/* the message in a block of its own, *msg, to be freed with npMatching2Free */
int _sceNpMatching2ParsePushLobbyChatMessage(const void *data, SceSize size, SceNpId *npId,
	SceNpMatching2LobbyMemberId *memberId, void *destination, int *withDestination, void **msg,
	SceSize *msgLen, struct NpMatching2OptionElement *option, SceUChar8 *filtered);
int _sceNpMatching2ParsePushLobbyMemberJoinPresence(const void *data, SceSize size,
	SceNpMatching2LobbyMemberId memberId, struct NpMatching2LobbyMemberDataInternalElement *member,
	NpMatching2ServerData *ticket, SceNpMatching2PresenceOptionData *optData);
void npMatching2FreeLobbyMemberBinAttrInternalArray(SceNpMatching2LobbyMemberBinAttrInternal *attr,
	SceUInt32 attrNum);
int _sceNpMatching2ParsePushLobbyMemberLeavePresence(const void *data, SceSize size,
	SceNpMatching2LobbyMemberId memberId, struct NpMatching2LobbyMemberDataInternalElement *member,
	SceNpMatching2EventCause *cause, NpMatching2ServerData *ticket,
	SceNpMatching2PresenceOptionData *optData);
/* the console itself out of the lobby */
int npMatching2DecodeLobbyLeftNotify(const void *data, SceSize size,
	SceNpMatching2LobbyMemberId *memberId, SceNpId *npId, SceNpMatching2EventCause *cause,
	NpMatching2ServerData *ticket, SceNpMatching2PresenceOptionData *optData);
int _sceNpMatching2ParsePushLobbyDeletePresence(const void *data, SceSize size,
	SceNpMatching2EventCause *cause, NpMatching2ServerData *ticket,
	SceNpMatching2PresenceOptionData *optData);

/* codec_host_list.cpp */
int npMatching2EncodeGetHostListRequest(void *buf, SceSize size, SceNpMatching2RequestId requestId,
	SceUInt32 userId, const NpMatching2ServerData *sessionKey,
	const NpMatching2ServerData *sessionData, const NpMatching2ServerData *keepAliveData,
	SceUChar8 kind);
/* the hosts in one block, host->array, to be freed with npMatching2Free */
int npMatching2DecodeGetHostListReply(const void *data, SceSize size,
	struct NpMatching2NamedIdList *host);

/* codec_room_session.cpp */
#define NP_MATCHING2_ROOM_MESSAGE_DESTINATION_SIZE	16
/* the members of a room a message goes to, a bit each (name ours) */
struct NpMatching2RoomMessageDestination {
	SceUChar8 memberSlot[NP_MATCHING2_ROOM_MESSAGE_DESTINATION_SIZE];
};
/* a room's internal data as the decoders leave it; slot: as in the external data */
struct NpMatching2RoomDataInternalElement {
	SceUShort16 notifyType;
	SceNpMatching2FlagAttr flagAttr;
	SceUShort16 maxSlot;
	SceUChar8 slot[16];
	SceNpMatching2RoomPasswordSlotMask passwordSlotMask;
	SceUChar8 group[32];
	SceNpMatching2RoomBinAttrInternal binAttr[SCE_NP_MATCHING2_ROOM_BIN_ATTR_INTERNAL_NUM];
	SceUShort16 binAttrNum;
	struct NpMatching2RoomOptData optData;
	struct NpMatching2GroupLabelElement *groupLabel;
	SceUInt32 groupLabelNum;
};
/* a member's mapped address as the protocol sends it */
struct NpMatching2MappedAddrElement {
	SceSize size;
	SceUChar8 data[8];
};
/* a room member's internal data as the decoders leave it */
struct NpMatching2RoomMemberDataInternalElement {
	SceNpMatching2RoomMemberId memberId;
	SceRtcTick joinDate;
	SceNpMatching2FlagAttr flagAttr;
	SceNpMatching2TeamId teamId;
	SceNpMatching2NatType natType;
	SceNpId npId;
	SceNpMatching2RoomMemberBinAttrInternal binAttr;
	struct NpMatching2MappedAddrElement mappedAddr;
};
int _sceNpMatching2CreateCreateAndJoinRoom(void *buf, SceSize size,
	SceNpMatching2RequestId requestId, SceUInt32 userId, const NpMatching2ServerData *sessionKey,
	const NpMatching2ServerData *sessionData, const NpMatching2ServerData *keepAliveData,
	const NpMatching2ServerData *targetKey, SceNpMatching2FlagAttr flagAttr, int withFlagAttr,
	SceUInt32 maxSlot, const SceUChar8 *group, const SceNpMatching2BinAttr *binAttr,
	SceUInt32 binAttrNum, const SceNpMatching2SessionPassword *password,
	const SceNpMatching2RoomPasswordSlotMask *passwordSlotMask,
	const struct NpMatching2GroupConfigElement *groupConfig, SceUInt32 groupConfigNum,
	const SceNpOnlineId *allowedUser, SceUInt32 allowedUserNum, const SceNpOnlineId *blockedUser,
	SceUInt32 blockedUserNum, const struct NpMatching2RoomOptData *optData,
	SceNpMatching2TeamId teamId, SceNpMatching2NatType natType,
	const SceNpMatching2BinAttr *memberBinAttr, const struct NpMatching2MappedAddrElement *mappedAddr,
	const SceNpMatching2GroupLabel *groupLabel);
int _sceNpMatching2ParseCreateAndJoinRoom(const void *data, SceSize size,
	NpMatching2ServerData *targetSessionKey, NpMatching2ServerData *ticket,
	NpMatching2ServerData *targetData, struct NpMatching2RoomDataInternalElement *room,
	struct NpMatching2RoomMemberDataInternalElement *member);
void npMatching2FreeRoomBinAttrInternalArray(SceNpMatching2RoomBinAttrInternal *attr,
	SceUShort16 attrNum);
void npMatching2FreeRoomDataInternal(struct NpMatching2RoomDataInternalElement *room);
int npMatching2EncodeEnterRoomRequest(void *buf, SceSize size, SceNpMatching2RequestId requestId,
	SceUShort16 notifyType, const NpMatching2ServerData *sessionKey,
	const NpMatching2ServerData *sessionData, const NpMatching2ServerData *keepAliveData,
	const NpMatching2ServerData *targetData, SceNpMatching2TeamId teamId,
	SceNpMatching2NatType natType, const SceNpMatching2BinAttr *memberBinAttr,
	const struct NpMatching2MappedAddrElement *mappedAddr,
	const SceNpMatching2SessionPassword *password, const SceNpMatching2GroupLabel *groupLabel,
	const NpMatching2ServerData *targetKey, const SceNpMatching2PresenceOptionData *optData,
	const SceNpOnlineId *blockedUser, SceUInt32 blockedUserNum);
/* the members in one array, *member, to be freed with npMatching2FreeRoomMemberDataInternalArray */
int npMatching2DecodeEnterRoomReply(const void *data, SceSize size,
	SceNpMatching2RoomMemberId *memberId, NpMatching2ServerData *targetSessionKey,
	NpMatching2ServerData *ticket, NpMatching2ServerData *targetData,
	struct NpMatching2RoomDataInternalElement *room, SceUShort16 *memberNum,
	struct NpMatching2RoomMemberDataInternalElement **member);
void npMatching2FreeRoomMemberDataInternalArray(struct NpMatching2RoomMemberDataInternalElement *member,
	SceUShort16 memberNum);
int _sceNpMatching2CreateLeaveRoom(void *buf, SceSize size, SceNpMatching2RequestId requestId,
	SceUShort16 notifyType, SceUShort16 requestType, const NpMatching2ServerData *sessionKey,
	const SceNpMatching2PresenceOptionData *optData);
int _sceNpMatching2ParseLeaveRoom(const void *data, SceSize size, NpMatching2ServerData *ticket);
int _sceNpMatching2CreateGetRoomData(void *buf, SceSize size,
	SceNpMatching2RequestId requestId, SceUShort16 notifyType, SceUShort16 requestType,
	const NpMatching2ServerData *sessionKey, const SceNpMatching2AttributeId *attrId,
	SceUInt32 attrIdNum);
int _sceNpMatching2ParseGetRoomData(const void *data, SceSize size,
	struct NpMatching2RoomDataInternalElement *room);
int _sceNpMatching2CreateSetRoomData(void *buf, SceSize size,
	SceNpMatching2RequestId requestId, SceUShort16 notifyType, SceUShort16 requestType,
	const NpMatching2ServerData *sessionKey, SceNpMatching2FlagAttr flagFilter,
	SceNpMatching2FlagAttr flagAttr, const SceNpMatching2BinAttr *binAttr, SceUInt32 binAttrNum,
	const SceNpMatching2RoomPasswordSlotMask *passwordSlotMask,
	const struct NpMatching2RoomOptData *optData, SceUChar8 updateNotify,
	const SceNpMatching2RoomMemberId *ownerPrivilegeRank, SceUInt32 ownerPrivilegeRankNum);
int _sceNpMatching2ParseSetRoomData(const void *data, SceSize size,
	NpMatching2ServerData *ticket, SceRtcTick *updateDate);
int _sceNpMatching2CreateSetRoomMemberData(void *buf, SceSize size,
	SceNpMatching2RequestId requestId, SceUShort16 notifyType, SceUShort16 requestType,
	const NpMatching2ServerData *sessionKey, SceNpMatching2RoomMemberId memberId,
	SceNpMatching2FlagAttr flagFilter, SceNpMatching2FlagAttr flagAttr,
	SceNpMatching2TeamId teamId, SceNpMatching2NatType natType,
	const SceNpMatching2BinAttr *memberBinAttr, const struct NpMatching2MappedAddrElement *mappedAddr,
	SceUChar8 updateNotify);
int _sceNpMatching2ParseSetRoomMemberData(const void *data, SceSize size,
	SceRtcTick *updateDate);
int _sceNpMatching2CreateGetRoomMemberData(void *buf, SceSize size,
	SceNpMatching2RequestId requestId, SceUShort16 notifyType, SceUShort16 requestType,
	const NpMatching2ServerData *sessionKey, SceNpMatching2RoomMemberId memberId,
	const SceNpMatching2AttributeId *attrId, SceUInt32 attrIdNum);
int _sceNpMatching2ParseGetRoomMemberData(const void *data, SceSize size,
	struct NpMatching2RoomMemberDataInternalElement *member);
void npMatching2FreeRoomMemberDataInternal(struct NpMatching2RoomMemberDataInternalElement *member);
int _sceNpMatching2CreateSendRoomChatMessage(void *buf, SceSize size,
	SceNpMatching2RequestId requestId, SceUShort16 notifyType, SceUShort16 requestType,
	const NpMatching2ServerData *sessionKey, const void *destination, const void *msg,
	SceSize msgLen, const struct NpMatching2OptionElement *option);
int _sceNpMatching2ParseSendRoomChatMessage(const void *data, SceSize size, void *destination,
	SceUChar8 *filtered);
/* the message in its own block, *msg, to be freed with npMatching2Free */
int _sceNpMatching2ParsePushRoomChatMessage(const void *data, SceSize size,
	SceNpMatching2RoomMemberId *memberId, void *destination, int *withDestination, void **msg,
	SceSize *msgLen, struct NpMatching2OptionElement *option, SceUChar8 *filtered);
int _sceNpMatching2CreateSendRoomMessage(void *buf, SceSize size, bool flag,
	SceNpMatching2RequestId requestId, SceUShort16 notifyType, SceUShort16 requestType,
	const NpMatching2ServerData *sessionKey, const void *destination, const void *msg,
	SceSize msgLen, const struct NpMatching2OptionElement *option);
int _sceNpMatching2ParseSendRoomMessage(const void *data, SceSize size, void *destination);
int _sceNpMatching2ParsePushRoomMessage(const void *data, SceSize size,
	SceNpMatching2RoomMemberId *memberId, void *destination, int *withDestination, void **msg,
	SceSize *msgLen, struct NpMatching2OptionElement *option);
int _sceNpMatching2ParsePushRoomMemberJoinPresence(const void *data, SceSize size,
	struct NpMatching2RoomMemberDataInternalElement *member, NpMatching2ServerData *ticket,
	struct NpMatching2GroupConfigElement *groupConfig, int *withGroupConfig,
	SceNpMatching2PresenceOptionData *optData);
int _sceNpMatching2ParsePushRoomMemberDataPresence(const void *data, SceSize size,
	SceNpMatching2RoomMemberId *memberId, SceNpMatching2FlagAttr *flagFilter,
	SceNpMatching2FlagAttr *flagAttr, SceNpMatching2TeamId *teamId,
	SceNpMatching2NatType *natType, SceNpMatching2RoomMemberBinAttrInternal *binAttr,
	SceUShort16 *binAttrNum, struct NpMatching2MappedAddrElement *mappedAddr);
void npMatching2FreeRoomMemberBinAttrInternalArray(SceNpMatching2RoomMemberBinAttrInternal *attr,
	SceUInt32 attrNum);
/* the attributes changed: into attr, and a pointer to each in updated */
int _sceNpMatching2ParsePushRoomDataPresence(const void *data, SceSize size,
	NpMatching2ServerData *ticket, SceNpMatching2FlagAttr *flagFilter,
	SceNpMatching2FlagAttr *flagAttr, SceUShort16 attrNum, SceNpMatching2RoomBinAttrInternal *attr,
	SceUShort16 *binAttrNum, SceNpMatching2RoomBinAttrInternal **updated,
	SceUShort16 *updatedNum, struct NpMatching2RoomOptData *optData, int *withOptData,
	SceNpMatching2RoomPasswordSlotMask *passwordSlotMask, int *withPasswordSlotMask);
int _sceNpMatching2ParsePushRoomMemberLeavePresence(const void *data, SceSize size,
	SceNpMatching2RoomMemberId *memberId, SceNpId *npId, SceNpMatching2EventCause *cause,
	NpMatching2ServerData *ticket, SceNpMatching2PresenceOptionData *optData,
	struct NpMatching2GroupConfigElement *groupConfig, int *withGroupConfig);
int _sceNpMatching2CreateGrantRoomOwner(void *buf, SceSize size,
	SceNpMatching2RequestId requestId, SceUShort16 notifyType, SceUShort16 requestType,
	const NpMatching2ServerData *sessionKey, SceNpMatching2RoomMemberId newOwner,
	const SceNpMatching2PresenceOptionData *optData);
int _sceNpMatching2ParseGrantRoomOwner(void);
int _sceNpMatching2CreateKickRoomMember(void *buf, SceSize size,
	SceNpMatching2RequestId requestId, SceUShort16 notifyType, SceUShort16 requestType,
	const NpMatching2ServerData *sessionKey, SceNpMatching2RoomMemberId target,
	SceNpMatching2BlockKickFlag blockKickFlag, int withBlockKickFlag,
	const SceNpMatching2PresenceOptionData *optData);
int _sceNpMatching2ParseKickRoomMember(void);
int _sceNpMatching2ParsePushRoomChangeOwnerPresence(const void *data, SceSize size,
	SceNpMatching2RoomMemberId *memberId, SceNpId *npId, SceNpMatching2EventCause *cause,
	NpMatching2ServerData *ticket, SceNpMatching2SessionPassword *password, int *withPassword,
	SceNpMatching2PresenceOptionData *optData);
int _sceNpMatching2ParsePushRoomDeletePresence(const void *data, SceSize size,
	SceNpMatching2EventCause *cause, NpMatching2ServerData *ticket,
	SceNpMatching2PresenceOptionData *optData);

/* transaction.cpp: the same, and the size of the body after the header in *bodySize */
int npMatching2ReadPacketHeader(const void *data, SceSize size,
	struct NpMatching2PacketHeader *header, SceUShort16 *bodySize);
int npMatching2ReadReplyHeader(const void *data, SceSize size,
	struct NpMatching2MessageHeader *header, SceUShort16 *bodySize);
int npMatching2ReadNotifyHeader(const void *data, SceSize size,
	struct NpMatching2MessageHeader *header, SceUShort16 *bodySize);
/* false for the errors a reply may well carry: nothing to trace (the release build has none) */
bool npMatching2IsUnexpectedError(SceUShort16 command, SceUChar8 errorCode);

/* handles a notification a connection received */
class Handler {
public:
	virtual ~Handler() = 0;
	virtual int handle(const void *data, SceSize size) = 0;
};

/* the handler of a notification nobody needs: drops it */
class NullHandler : public Handler {
public:
	virtual ~NullHandler()
	{
	}
	virtual int handle(const void *data, SceSize size)
	{
		return 0;
	}
};

/* makes the handlers a connection hands the messages it receives to */
class HandlerFactory {
public:
	HandlerFactory(void);
	virtual ~HandlerFactory() = 0;
	/* the handler of a message of that type */
	virtual Handler *create(SceUShort16 type, SceUChar8 option) = 0;
};

class ServerHandlerFactory : public HandlerFactory {
public:
	ServerHandlerFactory(Server *server);
	virtual ~ServerHandlerFactory();
	virtual Handler *create(SceUShort16 type, SceUChar8 option);

	Server *m_server;
};

class SessionHandlerFactory : public HandlerFactory {
public:
	SessionHandlerFactory(Session *session);
	virtual ~SessionHandlerFactory();
	virtual Handler *create(SceUShort16 type, SceUChar8 option);

	Session *m_session;
};

/* hands a notification of a session's connection to the session */
class SessionHandler : public Handler {
public:
	SessionHandler(Session *session);
	virtual ~SessionHandler();
	virtual int handle(const void *data, SceSize size);
	virtual int handleNotify(const void *data, SceSize size) = 0;

	Session *m_session;
};

/* a room's owner changed; in a lobby, the user left it */
class OwnerChangedHandler : public SessionHandler {
public:
	OwnerChangedHandler(Session *session);
	virtual ~OwnerChangedHandler();
	virtual int handleNotify(const void *data, SceSize size);

	SceUShort16 m_reserved;
};

class ChatMessageHandler : public SessionHandler {
public:
	ChatMessageHandler(Session *session, SceUShort16 type);
	virtual ~ChatMessageHandler();
	virtual int handleNotify(const void *data, SceSize size);

	SceUShort16 m_type;
};

class DataInternalUpdatedHandler : public SessionHandler {
public:
	DataInternalUpdatedHandler(Session *session);
	virtual ~DataInternalUpdatedHandler();
	virtual int handleNotify(const void *data, SceSize size);
};

class DestroyedHandler : public SessionHandler {
public:
	DestroyedHandler(Session *session);
	virtual ~DestroyedHandler();
	virtual int handleNotify(const void *data, SceSize size);
};

class MemberDataInternalUpdatedHandler : public SessionHandler {
public:
	MemberDataInternalUpdatedHandler(Session *session);
	virtual ~MemberDataInternalUpdatedHandler();
	virtual int handleNotify(const void *data, SceSize size);
};

class MemberJoinedHandler : public SessionHandler {
public:
	MemberJoinedHandler(Session *session);
	virtual ~MemberJoinedHandler();
	virtual int handleNotify(const void *data, SceSize size);
};

class MemberLeftHandler : public SessionHandler {
public:
	MemberLeftHandler(Session *session);
	virtual ~MemberLeftHandler();
	virtual int handleNotify(const void *data, SceSize size);
};

/* a room message; option: the message's option bits */
class RoomMessageHandler : public SessionHandler {
public:
	RoomMessageHandler(Session *session, SceUChar8 option);
	virtual ~RoomMessageHandler();
	virtual int handleNotify(const void *data, SceSize size);

	SceUChar8 m_option;
};

/*
 * A connection to a matching server, over a TCP socket or an SSL one: the transactions waiting
 * to be sent, those waiting for their reply, and the timers that keep it alive.
 */
template <class SocketType> class Connection {
public:
	Connection(HandlerFactory *handlerFactory);
	virtual ~Connection();
	virtual int update(void);
	virtual int abort(void);
	/* fails every transaction with error and closes the socket */
	virtual void close(int error);

	/* the hosts to try, a copy of hostList */
	int init(const HostList *hostList);
	/* closes the socket; the hosts to try from then on, a copy of hostList */
	int setHostList(const HostList *hostList);
	void setPort(SceUShort16 port);
	void setPingInterval(SceUInt64 interval);
	/* queues the transaction to be sent */
	int send(AutoPtr<Transaction> &transaction);
	/* sends a one-byte ping when the ping timer runs out */
	int ping(void);
	/* fails the transactions whose time is up */
	void expireTransactions(void);
	/* takes the transaction of that request id off the reply queue; none: an empty one */
	AutoPtr<Transaction> takeReply(SceNpMatching2RequestId requestId);
	/* hands the messages in data to their handlers; what is left of a message in *rest */
	int parse(const char *data, SceSize size, const char **rest, SceSize *restSize);
	/* one message; its length, 0 when it is not all there (then left in *rest) */
	int parseMessage(const char *data, SceSize size, const char **rest, SceSize *restSize);
	/* the number of zero bytes (the server's pings) data starts with */
	int skipPings(const char *data, SceSize size);
	/* hands a message body to the reply or notification handling */
	int dispatch(SceUChar8 kind, const char *data, SceSize size);
	/* decodes a reply into its transaction, or fails it with the server's error */
	int handleReply(const char *data, SceSize size);
	/* hands a notification to the handler the factory makes for it */
	int handleNotify(const char *data, SceSize size);
	/* takes transactions again after an abort */
	void resume(void)
	{
		sceAtomicExchange32AcqRel(&m_aborted, 0);
	}

	SceUChar8 m_errorCause;
	volatile int32_t m_aborted;
	SpinLock m_lock;
	HostList m_hostList;
	HandlerFactory *m_handlerFactory;
	List<AutoPtr<Transaction> > m_sendQueue;
	List<AutoPtr<Transaction> > m_replyQueue;
	WorkBuffer *m_sendBuffer;
	WorkBuffer *m_recvBuffer;
	SceSize m_recvLength;
	void *m_recvData;
	SocketType m_socket;
	bool m_persistent;		/* kept open while idle */
	Timer m_idleTimer;
	bool m_pinging;
	SceUInt64 m_pingInterval;
	Timer m_pingTimer;
	SceUInt64 m_recvTimeout;
	Timer m_recvTimer;
};

/* why a server stopped */
struct NpMatching2ServerFailure {
	int reserved;
	int errorCode;
	SceUChar8 cause;		/* SCE_NP_MATCHING2_EVENT_CAUSE_* */
};

/* a lobby or room joined on a server */
class AbstractSession {
public:
	virtual ~AbstractSession() = 0;
	virtual SceNpMatching2WorldNumber getWorldNumber(void) = 0;
	virtual SceNpMatching2LobbyNumber getLobbyNumber(void) = 0;
	virtual SceNpMatching2RoomNumber getRoomNumber(void) = 0;
	virtual SceUShort16 getNotifyType(void) = 0;
	virtual SceUShort16 getReplyType(void) = 0;
	virtual SceUShort16 getRequestType(void) = 0;
	virtual NpMatching2ServerData *getSessionKey(void) = 0;
	virtual int send(AutoPtr<Transaction> &transaction) = 0;
	/* stops the session, failing everything in flight with errorCode */
	virtual void abort(int errorCode, SceUChar8 cause) = 0;
	/* has the server drop the session */
	virtual void detach(void) = 0;
	/* takes the hosts of a GetHostList reply for the session's connection */
	virtual int handleGetHostListReply(const void *data, SceSize size) = 0;
	/* the replies of the session's own connection */
	virtual int handleCreateJoinReply(const void *data, SceSize size,
		const NpMatching2ServerData *key, ServerDataSet *serverData) = 0;
	virtual int handleEnterReply(const void *data, SceSize size,
		const NpMatching2ServerData *key, SceNpMatching2ServerId serverId, void **roomData,
		void **lobbyData, ServerDataSet *serverData) = 0;
	virtual int handleConnectReply(const void *data, SceSize size,
		SceNpMatching2ServerId serverId, void **roomData, void **lobbyData) = 0;
	virtual int handleJoinedReply(const void *data, SceSize size) = 0;
	virtual int handleLeaveReply(const void *data, SceSize size, ServerDataSet *serverData) = 0;
	virtual int handleSetDataInternalReply(const void *data, SceSize size, void *param,
		SceUInt32 paramNum, ServerDataSet *serverData) = 0;
	/* the notifications */
	virtual int handleDataInternalUpdated(const void *data, SceSize size) = 0;
	virtual int handleMemberDataInternalUpdated(const void *data, SceSize size) = 0;
	virtual int handleMemberJoined(const void *data, SceSize size) = 0;
	virtual int handleMemberLeft(const void *data, SceSize size) = 0;
	virtual int handleOwnerChanged(const void *data, SceSize size) = 0;
	virtual int handleMessage(const void *data, SceSize size, SceUShort16 type,
		SceUChar8 option) = 0;
	virtual int handleDestroyed(const void *data, SceSize size) = 0;
	/* a leave request failed: the session is gone all the same */
	virtual void leaveFailed(int errorCode) = 0;
};

/* Session::m_kind */
#define SESSION_KIND_LOBBY		1
#define SESSION_KIND_ROOM		2

/* the lobby and room sessions; each has its own connection to the server */
class Session : public AbstractSession, public TreeNode {
public:
	Session(SceUChar8 kind, SceNpMatching2WorldNumber worldNumber,
		SceNpMatching2LobbyNumber lobbyNumber, SceNpMatching2RoomNumber roomNumber);
	virtual ~Session() = 0;
	virtual SceNpMatching2WorldNumber getWorldNumber(void)
	{
		return m_worldNumber;
	}
	virtual SceNpMatching2LobbyNumber getLobbyNumber(void)
	{
		return m_lobbyNumber;
	}
	virtual SceNpMatching2RoomNumber getRoomNumber(void)
	{
		return m_roomNumber;
	}
	virtual SceUShort16 getNotifyType(void)
	{
		return m_notifyType;
	}
	virtual SceUShort16 getReplyType(void)
	{
		return m_replyType;
	}
	virtual SceUShort16 getRequestType(void)
	{
		return m_requestType;
	}
	virtual NpMatching2ServerData *getSessionKey(void)
	{
		return &m_sessionKey;
	}
	virtual int send(AutoPtr<Transaction> &transaction)
	{
		return m_connection.send(transaction);
	}
	virtual void abort(int errorCode, SceUChar8 cause);
	virtual void detach(void);
	virtual int handleGetHostListReply(const void *data, SceSize size);
	virtual void leaveFailed(int errorCode);
	/* hands the visitor to this lobby or room */
	virtual int visit(CtxVisitor *visitor) = 0;
	/* tells the title the lobby or room is gone, when the session is still active */
	virtual int notifyDestroyed(SceUChar8 cause, int errorCode) = 0;

	/* the hosts of the session's connection */
	int init(const HostList *hostList);
	/* runs the connection once; its error, else the one the session left with */
	int update(void);
	/* aborts what the connection is waiting for */
	void cancel(void);
	/* the session key of a reply, decrypted with key */
	int setSessionKey(const NpMatching2ServerData *key, const NpMatching2ServerData *sessionKey);
	/* the session is over: update() closes the connection with errorCode */
	void leave(int errorCode);

	SessionHandlerFactory m_handlerFactory;
	Connection<TcpSocket> m_connection;
	volatile int32_t m_active;
	int m_leaveError;		/* why the session was left, 0: not left */
	SceUChar8 m_kind;
	SceNpMatching2WorldNumber m_worldNumber;
	SceNpMatching2LobbyNumber m_lobbyNumber;
	SceNpMatching2RoomNumber m_roomNumber;
	SceUShort16 m_notifyType;
	SceUShort16 m_replyType;	/* of the last reply */
	SceUShort16 m_requestType;	/* of the last request */
	NpMatching2ServerData m_sessionKey;
};

/* a matching server as the requests see it */
class AbstractServer {
public:
	virtual ~AbstractServer() = 0;
	virtual SceNpMatching2ServerId getServerId(void) = 0;
	virtual SceUInt32 getUserId(void) = 0;
	virtual NpMatching2ServerData *getSessionKey(void) = 0;
	virtual NpMatching2ServerData *getSessionData(void) = 0;
	virtual NpMatching2ServerData *getKeepAliveData(void) = 0;
	virtual int send(AutoPtr<Transaction> &transaction) = 0;
	virtual int addSession(Session *session) = 0;
	virtual int removeSession(SceNpMatching2WorldNumber worldNumber,
		SceNpMatching2LobbyNumber lobbyNumber, SceNpMatching2RoomNumber roomNumber) = 0;
	/* kind 2: about a room, else about a lobby */
	virtual int sendSessionUpdate(SceUChar8 kind, SceNpMatching2WorldNumber worldNumber,
		SceNpMatching2LobbyNumber lobbyNumber, SceNpMatching2RoomNumber roomNumber) = 0;
	virtual int findSession(SceNpMatching2WorldNumber worldNumber,
		SceNpMatching2LobbyNumber lobbyNumber, SceNpMatching2RoomNumber roomNumber,
		Session **session) = 0;
};

#define NP_MATCHING2_SESSION_MAX		10

/* a matching server of a context, and the lobbies and rooms joined on it */
class Server : public AbstractServer, public TreeNode {
public:
	Server(void);
	virtual ~Server();
	virtual SceNpMatching2ServerId getServerId(void)
	{
		return m_serverId;
	}
	virtual SceUInt32 getUserId(void)
	{
		return m_userId;
	}
	virtual NpMatching2ServerData *getSessionKey(void)
	{
		return &m_sessionKey;
	}
	virtual NpMatching2ServerData *getSessionData(void)
	{
		return &m_sessionData;
	}
	virtual NpMatching2ServerData *getKeepAliveData(void)
	{
		return &m_keepAliveData;
	}
	virtual int send(AutoPtr<Transaction> &transaction);
	virtual int addSession(Session *session);
	virtual int removeSession(SceNpMatching2WorldNumber worldNumber,
		SceNpMatching2LobbyNumber lobbyNumber, SceNpMatching2RoomNumber roomNumber);
	virtual int sendSessionUpdate(SceUChar8 kind, SceNpMatching2WorldNumber worldNumber,
		SceNpMatching2LobbyNumber lobbyNumber, SceNpMatching2RoomNumber roomNumber);
	virtual int findSession(SceNpMatching2WorldNumber worldNumber,
		SceNpMatching2LobbyNumber lobbyNumber, SceNpMatching2RoomNumber roomNumber,
		Session **session)
	{
		Session *found = NULL;
		int ret;

		ret = lookupSession(worldNumber, lobbyNumber, roomNumber, &found);
		if (ret >= 0) {
			ret = 0;
			*session = found;
		}
		return ret;
	}
	virtual int accept(CtxVisitor *visitor);

	int lookupSession(SceNpMatching2WorldNumber worldNumber,
		SceNpMatching2LobbyNumber lobbyNumber, SceNpMatching2RoomNumber roomNumber,
		Session **session);
	int init(SceNpMatching2ServerId serverId, SceNpMatching2ServerStatus status,
		const SceNpCommunicationId *commId, const SceNpCommunicationPassphrase *passPhrase,
		const SceNpId *npId, const HostList *hostList, WorkBuffer *sendBuffer,
		WorkBuffer *recvBuffer);
	/* runs the server once; its status after that in *status */
	int connect(SceNpMatching2ServerStatus *status);
	int update(void);
	/* stops the server, failing everything in flight with errorCode */
	void abort(int errorCode, SceUChar8 cause);
	/* aborts what its connections and sessions are waiting for */
	void cancel(void);
	/* connects to the server */
	int requestConnect(void);
	/* logs the user in over SSL */
	int requestLogin(void);
	int sendConnect(SceNpMatching2ContextId ctxId, SceNpMatching2RequestId requestId,
		const SceNpMatching2RequestOptParam *optParam);
	int sendLogin(SceNpMatching2ContextId ctxId, SceNpMatching2RequestId requestId,
		const char *environment, const SceNpCommunicationId *commId, const SceNpId *npId,
		const SceNpCommunicationPassphrase *passPhrase, const char *reserved);
	/* pings the server while the keep-alive timer runs out */
	int updateKeepAlive(void);
	/* hands the visitor to the server itself */
	int acceptServer(CtxVisitor *visitor);
	/* hands the visitor to the lobby or room of those numbers */
	int acceptTarget(SceNpMatching2WorldNumber worldNumber,
		SceNpMatching2LobbyNumber lobbyNumber, SceNpMatching2RoomNumber roomNumber,
		CtxVisitor *visitor);
	void deleteLeftSessions(void);
	void deleteSessions(void);

	const SceNpCommunicationId *m_commId;
	const SceNpCommunicationPassphrase *m_passPhrase;
	const SceNpId *m_npId;
	SceNpMatching2ServerId m_serverId;
	SceNpMatching2ServerStatus m_status;
	int m_state;
	SceUInt32 m_userId;
	NpMatching2ServerData m_sessionKey;
	NpMatching2ServerData m_sessionData;
	NpMatching2ServerData m_keepAliveData;
	SceUShort16 m_keepAliveInterval;	/* seconds */
	Timer m_keepAliveTimer;
	NpMatching2ServerFailure m_failure;
	ServerHandlerFactory m_handlerFactory;
	Connection<TcpSocket> m_connection;
	Connection<SslSocket> m_sslConnection;
	Session *m_session[NP_MATCHING2_SESSION_MAX];
	Session *m_leftSession[NP_MATCHING2_SESSION_MAX];
};

/* the server's state */
#define SERVER_STATE_NONE		0
#define SERVER_STATE_CONNECT		1
#define SERVER_STATE_CONNECTING		2
#define SERVER_STATE_CONNECTED		3
#define SERVER_STATE_LOGIN		4
#define SERVER_STATE_LOGGING_IN		5
#define SERVER_STATE_LOGGED_IN		6
#define SERVER_STATE_READY		7

/* the events of the server's own requests (names ours) */
#define SERVER_EVENT_KEEP_ALIVE		0
#define SERVER_EVENT_CONNECT		1
#define SERVER_EVENT_LOGIN		9
/* how long a login may take, in microseconds */
#define SERVER_LOGIN_TIMEOUT		10000000

/* the context's state */
#define CTX_STATE_NONE			0
#define CTX_STATE_STOPPED		1
#define CTX_STATE_STARTING		2
#define CTX_STATE_CONNECTING		3
#define CTX_STATE_STARTED		4
#define CTX_STATE_STOPPING		5
#define CTX_STATE_STOP_REQUESTED	6

/* the context's flags */
#define CTX_FLAG_ABORT			0x00000001

/* the timeout of a request with none */
#define CTX_REQUEST_TIMEOUT_DEFAULT	10000000

#define CTX_SERVER_MAX			4

/* the matching servers of the title, read from its matching XML over HTTP */
struct NpMatching2ServerEntry {
	const char *hostName;
	SceUShort16 port;
	SceNpMatching2ServerId serverId;
	int status;	/* NP_MATCHING2_SERVER_ENTRY_* */
	struct NpMatching2ServerEntry *next;
};

/* the status attribute of a server in the matching XML (names ours) */
#define NP_MATCHING2_SERVER_ENTRY_ALIVE		3
#define NP_MATCHING2_SERVER_ENTRY_MAINTENANCE	4

struct NpMatching2ServerList {
	int templateId;
	int connectionId;
	int requestId;
	SceUChar8 aborted;	/* 1: the reads stop */
	const SceNpCommunicationId *commId;
	struct NpMatching2ServerEntry *entry;
};

int npMatching2ServerListCreate(const SceNpCommunicationId *commId, const char *environment,
	struct NpMatching2ServerList *list);
int npMatching2ServerListLoad(struct NpMatching2ServerList *list);
int npMatching2ServerListAbort(struct NpMatching2ServerList *list);
int npMatching2ServerListDestroy(struct NpMatching2ServerList *list);

/* a signaling event waiting for the title's signaling callback */
struct NpMatching2SignalingEvent {
	SceNpMatching2RoomId roomId;
	SceNpMatching2RoomMemberId peerMemberId;
	SceNpMatching2Event event;
	int errorCode;
};

/* a context as the requests see it */
class AbstractCtx {
public:
	virtual ~AbstractCtx() = 0;
	virtual SceNpMatching2ContextId getContextId(void) const = 0;
	virtual const SceNpId *getNpId(void) const = 0;
	virtual const SceNpCommunicationId *getCommunicationId(void) const = 0;
	virtual const SceNpCommunicationPassphrase *getPassphrase(void) const = 0;
	/* numbers a request's transaction and sets its callback, argument and timeout */
	virtual void setupTransaction(const SceNpMatching2RequestOptParam *optParam, SceUInt8 internal,
		SceNpMatching2RequestId *requestId, AutoPtr<Transaction> &transaction) = 0;
	/* numbers a request run without a transaction and resolves its option parameters */
	virtual void resolveOptParam(const SceNpMatching2RequestOptParam *optParam,
		SceNpMatching2RequestId *requestId, SceNpMatching2RequestOptParam *resolved) = 0;
};

/* SceNpMatching2Ctx: one context, the servers it knows and what the title joined on them */
class Ctx : public AbstractCtx, public ParentNode {
public:
	static void registerCallback(SceNpMatching2ContextCallback cbFunc, void *cbFuncArg);

	/* the title's context callback, one for all contexts */
	static SceNpMatching2ContextCallback s_callback;
	static void *s_callbackArg;

	virtual ~Ctx();
	virtual SceNpMatching2ContextId getContextId(void) const
	{
		return m_ctxId;
	}
	virtual const SceNpId *getNpId(void) const
	{
		return &m_npId;
	}
	virtual const SceNpCommunicationId *getCommunicationId(void) const
	{
		return &m_commId;
	}
	virtual const SceNpCommunicationPassphrase *getPassphrase(void) const
	{
		return &m_passPhrase;
	}
	virtual void setupTransaction(const SceNpMatching2RequestOptParam *optParam, SceUInt8 internal,
		SceNpMatching2RequestId *requestId, AutoPtr<Transaction> &transaction);
	virtual void resolveOptParam(const SceNpMatching2RequestOptParam *optParam,
		SceNpMatching2RequestId *requestId, SceNpMatching2RequestOptParam *resolved);
	virtual int acceptFromChild(ChildNode *child, CtxVisitor *visitor);

	/* the ids of the servers it knows, at most serverIdNum; the number written */
	int getServerIdList(SceNpMatching2ServerId *serverId, SceUShort16 serverIdNum);
	/* hands the visitor to the server of that id */
	int acceptServer(SceNpMatching2ServerId serverId, CtxVisitor *visitor);

	Ctx(SceNpMatching2ContextId ctxId, const SceNpId *npId, const SceNpCommunicationId *commId,
		const SceNpCommunicationPassphrase *passPhrase);
	int init(void);
	int start(SceUInt64 timeout);
	int stop(void);
	int abortStart(void);
	int getServerLocal(SceNpMatching2Server *server);
	int getWorldIdList(const SceNpMatching2World *world, SceNpMatching2WorldId *worldId,
		SceUInt32 *worldIdNum);
	void term(void);
	/* the context of this user and title */
	bool isFor(const SceNpId *npId, const SceNpCommunicationId *commId);
	void setSignalingCallback(SceNpMatching2SignalingCallback cbFunc);
	void setSignalingCallbackArg(void *cbFuncArg);
	int queueSignalingEvent(SceNpMatching2RoomId roomId, SceNpMatching2RoomMemberId peerMemberId,
		SceNpMatching2Event event, int errorCode);
	int setDefaultRequestOptParam(const SceNpMatching2RequestOptParam *optParam);
	int update(void);
	int accept(CtxVisitor *visitor);
	int visit(CtxVisitor *visitor);
	int run(void);
	/* stops every server and tells the title the context stopped */
	void notifyStopped(void);
	/* stops every server and tells the title */
	void notifyError(SceNpMatching2Event event, SceUChar8 cause, int errorCode);
	int getState(void);
	void setState(int state);
	bool testFlag(int flag);
	void setFlag(int flag);
	void clearFlag(int flag);
	/* reads the title's servers and sets them up */
	int setupServers(void);
	void abortServerList(void);
	/* connects to the current server; the next one when it is not available */
	int connectServer(void);
	int nextServer(void);
	int disconnect(void);
	SceNpMatching2RequestId makeRequestId(SceUInt8 internal, SceUShort16 appReqId);
	int findServer(SceNpMatching2ServerId serverId, Server **server);

	SceNpMatching2ContextId m_ctxId;
	SceNpCommunicationId m_commId;
	SceNpCommunicationPassphrase m_passPhrase;
	SceNpId m_npId;
	struct NpMatching2ServerList m_serverList;
	SceNpMatching2RequestOptParam *m_defaultOptParam;
	SceNpMatching2SignalingCallback m_signalingCallback;
	void *m_signalingCallbackArg;
	List<struct NpMatching2SignalingEvent> m_signalingEvent;
	SceUChar8 m_requestSerial;
	int m_state;
	int m_flags;
	char m_sendArea[0x2000];
	char m_recvArea[0x6000];
	WorkBuffer m_sendBuffer;
	WorkBuffer m_recvBuffer;
	Mutex m_updateMutex;
	Mutex m_mutex;
	Timer m_startTimer;
	Server m_server[CTX_SERVER_MAX];
	SceUShort16 m_serverIndex;
	SceUShort16 m_serverNum;
};

/* request_data.cpp: the copies of request parameters a handler keeps */
class BinSearchFilterArray : public Array<SceNpMatching2BinSearchFilter> {
public:
	virtual ~BinSearchFilterArray();
	static bool copyElement(SceNpMatching2BinSearchFilter *dst,
		const SceNpMatching2BinSearchFilter *src);
	virtual void destroy(SceNpMatching2BinSearchFilter *data, SceUInt32 num);
	virtual bool copy(const SceNpMatching2BinSearchFilter *src, SceUInt32 num,
		SceNpMatching2BinSearchFilter *dst);
};

class BinAttrArray : public Array<SceNpMatching2BinAttr> {
public:
	virtual ~BinAttrArray();
	virtual void destroy(SceNpMatching2BinAttr *data, SceUInt32 num);
	virtual bool copy(const SceNpMatching2BinAttr *src, SceUInt32 num, SceNpMatching2BinAttr *dst);
	static bool copyElement(SceNpMatching2BinAttr *dst, const SceNpMatching2BinAttr *src);
};

/* the online ids of an array of NP ids */
class OnlineIdList {
public:
	OnlineIdList(void);
	~OnlineIdList();
	void clear(void);
	/* 1: done, 0: out of memory */
	int set(const SceNpId *npId, SceUInt32 num);

	SceNpOnlineId *m_onlineId;
	SceUInt32 m_num;
};

class AttributeIdList {
public:
	AttributeIdList(void);
	~AttributeIdList();
	void clear(void);
	bool set(const SceNpMatching2AttributeId *attrId, SceUInt32 num);

	SceNpMatching2AttributeId *m_attrId;
	SceUInt32 m_num;
};

class RoomMemberIdList {
public:
	RoomMemberIdList(void);
	~RoomMemberIdList();
	void clear(void);
	bool set(const SceNpMatching2RoomMemberId *memberId, SceUInt32 num);

	SceNpMatching2RoomMemberId *m_memberId;
	SceUInt32 m_num;
};

/* a decoded room member and the attribute data it points to */
class RoomMemberElementPtr : public OwnedPtr<struct NpMatching2RoomMemberDataInternalElement> {
public:
	RoomMemberElementPtr(struct NpMatching2RoomMemberDataInternalElement *member);
	virtual ~RoomMemberElementPtr();
};

int _sce_np_matching2_alloc_room_member_data_internal_list(List<RoomMemberElementPtr> *member,
	SceNpMatching2RoomMemberId myMemberId, SceNpMatching2RoomGroup *group, SceUInt32 groupNum,
	SceNpMatching2RoomMemberDataInternalList *list);
int _sce_np_matching2_get_roomslotmask(List<RoomMemberElementPtr> *member, SceUChar8 castType,
	const SceNpMatching2RoomMessageDestination *dst, SceUChar8 *memberSlotMask);
int npMatching2MakeRoomMemberIdList(
	struct NpMatching2RoomMemberDataInternalElement *const *slotMember,
	const SceUChar8 *memberSlotMask, SceNpMatching2RoomMemberId **memberId, SceUInt32 *memberIdNum);

/* the server data a reply carries back to the session that sent the request */
class ServerDataSet {
public:
	virtual ~ServerDataSet() = 0;
	virtual NpMatching2ServerData *getSessionKey(void)
	{
		return NULL;
	}
	virtual NpMatching2ServerData *getTargetSessionKey(void)
	{
		return NULL;
	}
	virtual NpMatching2ServerData *getTargetData(void)
	{
		return NULL;
	}
	virtual NpMatching2ServerData *getTicket(void)
	{
		return NULL;
	}
};

class SessionKeyData : public ServerDataSet {
public:
	SessionKeyData(void);
	virtual ~SessionKeyData();
	virtual NpMatching2ServerData *getSessionKey(void)
	{
		return &m_data;
	}
	virtual NpMatching2ServerData *getTargetSessionKey(void)
	{
		return &m_data;
	}

	NpMatching2ServerData m_data;
};

class Ticket : public ServerDataSet {
public:
	Ticket(void)
	{
		sceClibMemset(&m_data, 0, sizeof(m_data));
	}
	virtual ~Ticket()
	{
	}
	virtual NpMatching2ServerData *getTargetData(void)
	{
		return &m_data;
	}
	virtual NpMatching2ServerData *getTicket(void)
	{
		return &m_data;
	}

	NpMatching2ServerData m_data;
};

/* a decoded lobby member and the attribute data it points to */
class LobbyMemberElementPtr
	: public OwnedPtr<struct NpMatching2LobbyMemberDataInternalElement> {
public:
	LobbyMemberElementPtr(struct NpMatching2LobbyMemberDataInternalElement *member);
	virtual ~LobbyMemberElementPtr();
};

/* builds a room's groups from the slot masks and labels of its decoded data */
int _sce_np_matching2_create_roomgroup(const SceUChar8 *memberSlotMask, const SceUChar8 *groupSlotMask,
	const struct NpMatching2GroupLabelElement *label, SceUInt32 labelNum,
	SceNpMatching2RoomPasswordSlotMask passwordSlotMask,
	SceNpMatching2RoomGroup **group, SceUInt32 *groupNum);
int _sce_np_matching2_search_room_group(SceNpMatching2RoomGroup *group, SceUInt32 groupNum,
	SceUShort16 groupId, SceNpMatching2RoomGroup **found);

/* the bits of slot `index` (from 1) in a mask of `bitNum` bits a slot, counted from the mask's end */
int npMatching2GetSlotBits(const SceUChar8 *mask, SceSize size, SceUInt32 bitNum, SceUInt32 index,
	SceUInt32 *value);
int npMatching2SetSlotBits(SceUInt32 value, SceUInt32 bitNum, SceUInt32 index, SceUChar8 *mask,
	SceSize size);
int _sce_np_matching2_roomslotjoin2membernum(const SceUChar8 *memberSlotMask, SceUShort16 *memberNum);

/* room.cpp: a room's data as the title sees it, built from the decoded data */
int _sce_np_matching2_alloc_room_data_external(struct NpMatching2RoomDataExternalElement *room,
	SceUShort16 roomNum, const SceNpMatching2AttributeId *attrId, SceUShort16 attrIdNum,
	SceNpMatching2RoomDataExternal **list, SceNpMatching2ServerId serverId);
int npMatching2DestroyBinAttrArray(SceNpMatching2BinAttr *attr, SceUInt32 attrNum);
void npMatching2DestroyRoomDataExternalArray(SceNpMatching2RoomDataExternal *room,
	SceUShort16 roomNum);
int _sce_np_matching2_convert_room_slot_info(const SceUChar8 *memberSlotMask,
	SceNpMatching2RoomPasswordSlotMask passwordSlotMask, SceUShort16 maxSlot,
	SceUShort16 *publicSlotNum, SceUShort16 *privateSlotNum, SceUShort16 *openPublicSlotNum,
	SceUShort16 *openPrivateSlotNum, SceNpMatching2RoomJoinedSlotMask *joinedSlotMask);
void npMatching2ClearRoomMemberBinAttrInternalArray(SceNpMatching2RoomMemberBinAttrInternal *attr,
	SceUInt32 attrNum);
void npMatching2DestroyRoomMemberDataInternal(SceNpMatching2RoomMemberDataInternal *member);
int _sce_np_matching2_alloc_room_member_data_internal(const struct NpMatching2RoomMemberDataInternalElement *element,
	SceNpMatching2RoomGroup *group, SceNpMatching2RoomMemberDataInternal *member);
int _sce_np_matching2_add_room_member_to_list(SceNpMatching2RoomMemberDataInternal *member,
	SceNpMatching2RoomMemberDataInternalList *list);
int _sce_np_matching2_add_member_to_list(const struct NpMatching2RoomMemberDataInternalElement *element,
	SceNpMatching2RoomMemberId myMemberId, SceNpMatching2RoomGroup *group,
	SceNpMatching2RoomMemberDataInternalList *list);
int _sce_np_matching2_alloc_room_data_internal(SceNpMatching2RoomId roomId,
	const struct NpMatching2RoomDataInternalElement *room, SceNpMatching2RoomDataInternal *data);
int npMatching2CreateRoomDataInternal(SceNpMatching2RoomId roomId,
	const struct NpMatching2RoomDataInternalElement *room, SceNpMatching2RoomDataInternal **data);
int npMatching2SetMemberSlot(SceNpMatching2RoomMemberId memberId, SceUChar8 *memberSlotMask);
/* lobby.cpp: the internal data of a lobby, *data to be freed with npMatching2FreeLobbyDataInternal */
int _sce_np_matching2_alloc_lobby_data_internal(SceNpMatching2LobbyId lobbyId,
	SceNpMatching2LobbyMemberId me, const struct NpMatching2LobbyDataInternalElement *lobby,
	SceNpMatching2LobbyDataInternal **data);
int npMatching2SetLobbyMemberSlot(SceNpMatching2LobbyMemberId memberId, SceUChar8 *memberSlotMask);
int _sce_np_matching2_get_lobbyslotmask(SceNpMatching2CastType castType,
	const SceNpMatching2LobbyMessageDestination *dst, SceUChar8 *memberSlotMask);
int npMatching2MakeRoomGroupConfig(const SceNpMatching2RoomGroupConfig *config, int configNum,
	SceUChar8 *groupSlotMask, SceNpMatching2RoomPasswordSlotMask *passwordSlotMask,
	struct NpMatching2GroupLabelElement **label, int *labelNum);
int npMatching2MakeGroupPasswordSlotMask(const SceNpMatching2RoomGroupPasswordConfig *config,
	int configNum, SceNpMatching2RoomPasswordSlotMask *passwordSlotMask);

/* a room's groups */
class RoomGroupList {
public:
	RoomGroupList(void);
	~RoomGroupList();
	int init(const SceUChar8 *memberSlotMask, const SceUChar8 *groupSlotMask,
		const struct NpMatching2GroupLabelElement *label, SceUInt32 labelNum,
		const SceNpMatching2RoomPasswordSlotMask *passwordSlotMask);
	SceNpMatching2RoomGroup *find(SceUShort16 groupId);

	SceNpMatching2RoomGroup *m_group;
	SceUInt32 m_groupNum;
};

/* event.cpp: what a lobby or room event or message hands the title's callback */
class EventData {
public:
	EventData(SceNpMatching2WorldNumber worldNumber, SceNpMatching2LobbyNumber lobbyNumber,
		SceNpMatching2RoomNumber roomNumber);
	virtual ~EventData() = 0;
	virtual const void *get(void) = 0;
	/* completes the lobby or room id once the server is known */
	void setServerId(SceNpMatching2ServerId serverId);

	SceNpMatching2WorldNumber m_worldNumber;
	SceNpMatching2LobbyNumber m_lobbyNumber;
	SceNpMatching2RoomNumber m_roomNumber;
	SceUInt64 m_id;
};

#define NP_MATCHING2_ROOM_GROUP_MAX	15

class RoomDataInternalUpdateEvent : public EventData {
public:
	RoomDataInternalUpdateEvent(SceNpMatching2WorldNumber worldNumber,
		SceNpMatching2LobbyNumber lobbyNumber, SceNpMatching2RoomNumber roomNumber);
	virtual ~RoomDataInternalUpdateEvent();
	int init(const struct NpMatching2RoomDataInternalElement *room,
		List<RoomMemberElementPtr> *member, SceNpMatching2RoomMemberId myMemberId,
		const SceNpMatching2RoomBinAttrInternal *const *newBinAttr, SceUShort16 newBinAttrNum,
		SceNpMatching2FlagAttr prevFlagAttr,
		SceNpMatching2RoomPasswordSlotMask prevPasswordSlotMask, int withPrevPasswordSlotMask);
	virtual const void *get(void);

	SceNpMatching2FlagAttr m_prevFlagAttr;
	SceNpMatching2RoomPasswordSlotMask m_prevPasswordSlotMask;
	const SceNpMatching2RoomGroup *m_newRoomGroup[NP_MATCHING2_ROOM_GROUP_MAX];
	SceNpMatching2RoomDataInternal m_room;
	SceNpMatching2RoomDataInternalUpdateInfo m_info;
};

class RoomMemberDataInternalUpdateEvent : public EventData {
public:
	RoomMemberDataInternalUpdateEvent(SceNpMatching2WorldNumber worldNumber,
		SceNpMatching2LobbyNumber lobbyNumber, SceNpMatching2RoomNumber roomNumber);
	virtual ~RoomMemberDataInternalUpdateEvent();
	int init(const struct NpMatching2RoomMemberDataInternalElement *member,
		const SceNpMatching2RoomMemberBinAttrInternal *const *newBinAttr,
		SceUShort16 newBinAttrNum, SceNpMatching2FlagAttr prevFlagAttr, int teamIdUpdated,
		const struct NpMatching2RoomDataInternalElement *room);
	virtual const void *get(void)
	{
		return &m_info;
	}

	SceNpMatching2FlagAttr m_prevFlagAttr;
	SceNpMatching2RoomMemberDataInternal m_member;
	SceNpMatching2RoomMemberDataInternalUpdateInfo m_info;
	RoomGroupList m_group;
};

class RoomUpdateEvent : public EventData {
public:
	RoomUpdateEvent(SceNpMatching2WorldNumber worldNumber, SceNpMatching2LobbyNumber lobbyNumber,
		SceNpMatching2RoomNumber roomNumber);
	virtual ~RoomUpdateEvent();
	int init(SceNpMatching2EventCause eventCause, int errorCode,
		const SceNpMatching2PresenceOptionData *optData);
	virtual const void *get(void)
	{
		return &m_info;
	}

	SceNpMatching2RoomUpdateInfo m_info;
};

class RoomMemberUpdateEvent : public EventData {
public:
	RoomMemberUpdateEvent(SceNpMatching2WorldNumber worldNumber,
		SceNpMatching2LobbyNumber lobbyNumber, SceNpMatching2RoomNumber roomNumber);
	virtual ~RoomMemberUpdateEvent();
	int init(SceNpMatching2EventCause eventCause,
		const struct NpMatching2RoomMemberDataInternalElement *member,
		const struct NpMatching2RoomDataInternalElement *room,
		const SceNpMatching2PresenceOptionData *optData);
	virtual const void *get(void)
	{
		return &m_info;
	}

	SceNpMatching2RoomMemberDataInternal m_member;
	SceNpMatching2RoomMemberUpdateInfo m_info;
	RoomGroupList m_group;
};

class RoomOwnerUpdateEvent : public EventData {
public:
	RoomOwnerUpdateEvent(SceNpMatching2WorldNumber worldNumber,
		SceNpMatching2LobbyNumber lobbyNumber, SceNpMatching2RoomNumber roomNumber);
	virtual ~RoomOwnerUpdateEvent();
	int init(SceNpMatching2EventCause eventCause, SceNpMatching2RoomMemberId prevOwner,
		SceNpMatching2RoomMemberId newOwner, int withPassword,
		const SceNpMatching2SessionPassword *password,
		const SceNpMatching2PresenceOptionData *optData);
	virtual const void *get(void)
	{
		return &m_info;
	}

	SceNpMatching2SessionPassword m_password;
	SceNpMatching2RoomOwnerUpdateInfo m_info;
};

class SignalingOptParamUpdateEvent : public EventData {
public:
	SignalingOptParamUpdateEvent(SceNpMatching2WorldNumber worldNumber,
		SceNpMatching2LobbyNumber lobbyNumber, SceNpMatching2RoomNumber roomNumber);
	virtual ~SignalingOptParamUpdateEvent();
	int init(const struct NpMatching2RoomOptData *optData);
	virtual const void *get(void)
	{
		return &m_info;
	}

	SceNpMatching2SignalingOptParamUpdateInfo m_info;
};

class RoomMessageEvent : public EventData {
public:
	RoomMessageEvent(SceNpMatching2WorldNumber worldNumber,
		SceNpMatching2LobbyNumber lobbyNumber, SceNpMatching2RoomNumber roomNumber);
	virtual ~RoomMessageEvent();
	int init(SceNpMatching2CastType castType, SceNpMatching2RoomMemberId unicastTarget,
		SceNpMatching2TeamId teamId,
		struct NpMatching2RoomMemberDataInternalElement *const *slotMember,
		const SceUChar8 *memberSlotMask, bool filtered, const void *msg, SceSize msgLen,
		const SceNpId *srcMember);
	virtual const void *get(void)
	{
		return &m_info;
	}

	SceNpMatching2RoomMessageDestination m_dst;
	SceNpMatching2RoomMessageInfo m_info;
};

class LobbyUpdateEvent : public EventData {
public:
	LobbyUpdateEvent(SceNpMatching2WorldNumber worldNumber, SceNpMatching2LobbyNumber lobbyNumber);
	virtual ~LobbyUpdateEvent();
	int init(SceNpMatching2EventCause eventCause, int errorCode);
	virtual const void *get(void)
	{
		return &m_info;
	}

	SceNpMatching2LobbyUpdateInfo m_info;
};

class LobbyMemberUpdateEvent : public EventData {
public:
	LobbyMemberUpdateEvent(SceNpMatching2WorldNumber worldNumber,
		SceNpMatching2LobbyNumber lobbyNumber);
	virtual ~LobbyMemberUpdateEvent();
	int init(SceNpMatching2EventCause eventCause,
		const struct NpMatching2LobbyMemberDataInternalElement *member,
		const SceNpMatching2PresenceOptionData *optData);
	virtual const void *get(void)
	{
		return &m_info;
	}

	SceNpMatching2LobbyMemberDataInternal m_member;
	SceNpMatching2LobbyMemberUpdateInfo m_info;
};

class LobbyMessageEvent : public EventData {
public:
	LobbyMessageEvent(SceNpMatching2WorldNumber worldNumber,
		SceNpMatching2LobbyNumber lobbyNumber);
	virtual ~LobbyMessageEvent();
	int init(SceNpMatching2CastType castType, SceNpMatching2LobbyMemberId unicastTarget,
		const void *multicastTarget, bool filtered, const void *msg, SceSize msgLen,
		const SceNpId *srcMember);
	virtual const void *get(void)
	{
		return &m_info;
	}

	SceNpMatching2LobbyMessageDestination m_dst;
	SceNpMatching2LobbyMessageInfo m_info;
};

/* hands an event to the title's callback of the context it is accepted by */
class EventVisitor : public CtxVisitor {
public:
	virtual ~EventVisitor() = 0;
	virtual int visitCtx(Ctx *ctx);
	virtual int visitServer(Server *server)
	{
		return 0;
	}
	virtual int visitLobby(Lobby *lobby)
	{
		return 0;
	}
	virtual int visitRoom(Room *room)
	{
		return 0;
	}
	virtual int post(SceNpMatching2ContextId ctxId) = 0;
};

class LobbyEventVisitor : public EventVisitor {
public:
	LobbyEventVisitor(SceNpMatching2Event event, EventData *data,
		SceNpMatching2LobbyEventCallback callback, void *arg);
	virtual ~LobbyEventVisitor()
	{
	}
	virtual int visitServer(Server *server);
	virtual int post(SceNpMatching2ContextId ctxId);

	SceNpMatching2Event m_event;
	EventData *m_data;
	void *m_arg;
	SceNpMatching2LobbyEventCallback m_callback;
};

class LobbyMessageVisitor : public EventVisitor {
public:
	LobbyMessageVisitor(SceUChar8 source, SceNpMatching2LobbyMemberId srcMemberId,
		SceNpMatching2Event event, EventData *data,
		SceNpMatching2LobbyMessageCallback callback, void *arg);
	virtual ~LobbyMessageVisitor()
	{
	}
	virtual int visitServer(Server *server);
	virtual int post(SceNpMatching2ContextId ctxId);

	SceUChar8 m_source;
	SceNpMatching2LobbyMemberId m_srcMemberId;
	SceNpMatching2Event m_event;
	EventData *m_data;
	void *m_arg;
	SceNpMatching2LobbyMessageCallback m_callback;
};

/* also tells signaling */
class RoomEventVisitor : public EventVisitor {
public:
	RoomEventVisitor(SceNpMatching2Event event, EventData *data,
		SceNpMatching2RoomEventCallback callback, void *arg);
	virtual ~RoomEventVisitor()
	{
	}
	virtual int visitServer(Server *server);
	virtual int post(SceNpMatching2ContextId ctxId);

	SceNpMatching2Event m_event;
	EventData *m_data;
	void *m_arg;
	SceNpMatching2RoomEventCallback m_callback;
};

/* a message title and signaling both see (name ours) */
#define NP_MATCHING2_REQUEST_SOURCE_SHARED	2

class RoomMessageVisitor : public EventVisitor {
public:
	RoomMessageVisitor(SceUChar8 source, SceNpMatching2RoomMemberId srcMemberId,
		SceNpMatching2Event event, EventData *data,
		SceNpMatching2RoomMessageCallback callback, void *arg);
	virtual ~RoomMessageVisitor()
	{
	}
	virtual int visitServer(Server *server);
	virtual int post(SceNpMatching2ContextId ctxId);

	SceUChar8 m_source;
	SceNpMatching2RoomMemberId m_srcMemberId;
	SceNpMatching2Event m_event;
	EventData *m_data;
	void *m_arg;
	SceNpMatching2RoomMessageCallback m_callback;
};

/* the message of a request on a lobby or room session, with the server data it is sent with */
class SessionMessage : public Message {
public:
	SessionMessage(void);
	virtual ~SessionMessage();

	/* the session's own replies, decoded with the server data */
	int handleLeaveReply(const void *data, SceSize size);
	void leaveFailed(int errorCode);
	int handleSetDataInternalReply(const void *data, SceSize size, void *param,
		SceUInt32 paramNum);

	AutoPtr<ServerDataSet> m_data;
};

/*
 * the message of a JoinLobby or JoinRoom request: makes the lobby or room session the reply
 * names, then has the session connect, enter and report back (name ours)
 */
class JoinMessage : public Message {
public:
	JoinMessage(void);
	virtual ~JoinMessage();
	virtual SceUShort16 getNotifyType(void)
	{
		return m_notifyType;
	}
	/* a lobby still to be connected to has the connect request sent first */
	virtual int sendToSession(AutoPtr<Transaction> &transaction);

	int joinRoom(const void *data, SceSize size, SceNpMatching2WorldNumber worldNumber,
		SceNpMatching2LobbyNumber lobbyNumber, SceNpMatching2RoomNumber roomNumber);
	int joinLobby(const void *data, SceSize size, SceNpMatching2WorldNumber worldNumber,
		SceNpMatching2LobbyNumber lobbyNumber);
	/* the replies of the session's connection */
	int handleGetHostListReply(const void *data, SceSize size);
	int handleCreateJoinReply(const void *data, SceSize size);
	int handleConnectReply(const void *data, SceSize size, SceNpMatching2ServerId serverId,
		void **roomData, void **lobbyData);
	int handleEnterReply(const void *data, SceSize size, void **roomData, void **lobbyData);
	/* the session failed: tells the server, then aborts and drops it with errorCode */
	void abortSession(int errorCode);
	/* tells the server the session is over, then drops it */
	void closeSession(void);
	/* drops the session the message is sent on */
	void removeSession(void);

	SceNpMatching2WorldNumber m_worldNumber;
	SceNpMatching2LobbyNumber m_lobbyNumber;
	SceNpMatching2RoomNumber m_roomNumber;
	SceUChar8 m_kind;		/* SESSION_KIND_*, 0: none made yet */
	bool m_connectLobby;		/* the lobby is to be connected to first */
	ServerDataSet *m_serverData;
	SceUShort16 m_notifyType;	/* from the address the reply named */
	NpMatching2ServerData m_sessionKey;
};

class JoinMessage;
class SessionMessage;

/* the lobbies of a world */
class GetLobbyInfoListHandler : public RequestHandler {
public:
	GetLobbyInfoListHandler(SceNpMatching2ServerId serverId,
		SceNpMatching2WorldNumber worldNumber, AutoPtr<Message> &message,
		MessageContext *context);
	virtual ~GetLobbyInfoListHandler();
	virtual int encode(void *buf, SceSize size);
	virtual int decode(const void *data, SceSize size);

	bool setParam(const SceNpMatching2GetLobbyInfoListRequest *param);

	SceNpMatching2ServerId m_serverId;
	SceNpMatching2WorldNumber m_worldNumber;
	struct NpMatching2ListRange m_range;
	AutoPtr<Message> m_message;
	MessageContext *m_context;
};

/* joins a lobby: the reply makes the lobby session */
class JoinLobbyHandler : public RequestHandler {
public:
	JoinLobbyHandler(SceUShort16 event, LinkedPtr<JoinMessage> &message,
		MessageContext *context);
	virtual ~JoinLobbyHandler();
	virtual int encode(void *buf, SceSize size);
	virtual int decode(const void *data, SceSize size);

	SceNpMatching2WorldNumber m_worldNumber;
	SceNpMatching2LobbyNumber m_lobbyNumber;
	SceUShort16 m_type;
	LinkedPtr<JoinMessage> m_message;
	MessageContext *m_context;
};

/*
 * the first step of joining a lobby (name ours): connects to the lobby server with the ticket
 * the reply brings, or, once the session has its notify type, reports the lobby joined
 */
class ConnectLobbyHandler : public RequestHandler {
public:
	ConnectLobbyHandler(LinkedPtr<JoinMessage> &message, MessageContext *context);
	virtual ~ConnectLobbyHandler();
	virtual int encode(void *buf, SceSize size);
	virtual int decode(const void *data, SceSize size);
	virtual void fail(int errorCode);

	Ticket m_ticket;
	LinkedPtr<JoinMessage> m_message;
	MessageContext *m_context;
};

/* enters the lobby on its server, or enters it again (name ours) */
class EnterLobbyHandler : public RequestHandler {
public:
	EnterLobbyHandler(LinkedPtr<JoinMessage> &message, MessageContext *context);
	virtual ~EnterLobbyHandler();
	virtual int encode(void *buf, SceSize size);
	virtual int decode(const void *data, SceSize size);

	bool setParam(const SceNpMatching2JoinLobbyRequest *param);

	struct NpMatching2JoinedSessionElement m_joinedSession;
	bool m_hasJoinedSession;
	BinAttrArray m_binAttr;
	SceNpMatching2PresenceOptionData m_optData;
	LinkedPtr<JoinMessage> m_message;
	MessageContext *m_context;
};

/* the first step of joining a room (name ours): reports the room joined with its session key */
class RoomJoinedHandler : public RequestHandler {
public:
	RoomJoinedHandler(LinkedPtr<JoinMessage> &message, MessageContext *context);
	virtual ~RoomJoinedHandler();
	virtual int encode(void *buf, SceSize size);
	virtual int decode(const void *data, SceSize size);
	virtual void fail(int errorCode);

	SessionKeyData m_sessionKey;
	LinkedPtr<JoinMessage> m_message;
	MessageContext *m_context;
};

/* enters the room on its server (name ours) */
class EnterRoomHandler : public RequestHandler {
public:
	EnterRoomHandler(LinkedPtr<JoinMessage> &message, MessageContext *context);
	virtual ~EnterRoomHandler();
	virtual int encode(void *buf, SceSize size);
	virtual int decode(const void *data, SceSize size);
	virtual void fail(int errorCode);

	bool setParam(const SceNpMatching2JoinRoomRequest *param);

	SceNpMatching2SessionPassword m_password;
	bool m_hasPassword;
	OnlineIdList m_blockedUser;
	SceNpMatching2TeamId m_teamId;
	BinAttrArray m_binAttr;
	struct NpMatching2MappedAddrElement m_mappedAddr;	/* sent when its size is not 0 */
	SceNpMatching2GroupLabel m_groupLabel;
	bool m_hasGroupLabel;
	SceNpMatching2PresenceOptionData m_optData;
	LinkedPtr<JoinMessage> m_message;
	MessageContext *m_context;
};

/* creates a room and joins it on the room server (name ours) */
class CreateJoinRoomHandler : public RequestHandler {
public:
	CreateJoinRoomHandler(LinkedPtr<JoinMessage> &message, MessageContext *context);
	virtual ~CreateJoinRoomHandler();
	virtual int encode(void *buf, SceSize size);
	virtual int decode(const void *data, SceSize size);
	virtual void fail(int errorCode);

	bool setParam(const SceNpMatching2CreateJoinRoomRequest *param);

	SceNpMatching2FlagAttr m_flagAttr;
	SceUInt32 m_maxSlot;
	SceUChar8 m_groupSlot[32];	/* the group of each slot, four bits a slot */
	bool m_hasGroup;
	BinAttrArray m_binAttr;
	SceNpMatching2SessionPassword m_password;
	bool m_hasPassword;
	SceNpMatching2RoomPasswordSlotMask m_passwordSlotMask;
	struct NpMatching2GroupLabelElement *m_groupConfig;
	int m_groupConfigNum;
	OnlineIdList m_allowedUser;
	OnlineIdList m_blockedUser;
	struct NpMatching2RoomOptData m_optData;	/* sent when its size is not 0 */
	SceNpMatching2TeamId m_teamId;
	BinAttrArray m_memberBinAttr;
	struct NpMatching2MappedAddrElement m_mappedAddr;	/* sent when its size is not 0 */
	SceNpMatching2GroupLabel m_joinGroupLabel;
	bool m_hasJoinGroupLabel;
	LinkedPtr<JoinMessage> m_message;
	MessageContext *m_context;
};

/*
 * connects to the server of the room just created (name ours): sends the room's searchable and
 * external attributes, and the peer address the room's members reach the console at
 */
class ConnectRoomHandler : public RequestHandler {
public:
	ConnectRoomHandler(LinkedPtr<JoinMessage> &message, MessageContext *context);
	virtual ~ConnectRoomHandler();
	virtual int encode(void *buf, SceSize size);
	virtual int decode(const void *data, SceSize size);
	virtual void fail(int errorCode);

	bool setParam(const SceNpMatching2IntAttr *intAttr, SceUInt32 intAttrNum,
		const SceNpMatching2BinAttr *binAttr, SceUInt32 binAttrNum,
		const SceNpMatching2BinAttr *searchableBinAttr, SceUInt32 searchableBinAttrNum);

	Array<SceNpMatching2IntAttr> m_intAttr;
	BinAttrArray m_binAttr;
	struct NpMatching2RoomOptData m_peerAddr;	/* a NpMatching2PeerAddr; sent when set */
	SessionKeyData m_sessionKey;
	LinkedPtr<JoinMessage> m_message;
	MessageContext *m_context;
};

/* the room numbers of room ids (name ours) */
class RoomNumberArray : public ConvertArray<SceNpMatching2RoomNumber, SceNpMatching2RoomId> {
public:
	virtual bool copy(const SceNpMatching2RoomId *src, SceUInt32 num,
		SceNpMatching2RoomNumber *dst)
	{
		for (; num != 0; num--)
			*dst++ = (SceNpMatching2RoomNumber)*src++;
		return true;
	}
};

#define NP_MATCHING2_ATTRIBUTE_ID_SET_MAX	12
/* the attribute every external room list asks the server for besides the title's (name ours) */
#define NP_MATCHING2_ATTRIBUTE_ID_ROOM_LIST	11

/* the attribute ids a request asks for (name ours) */
class AttributeIdSet {
public:
	AttributeIdSet(void);
	~AttributeIdSet();
	int add(SceNpMatching2AttributeId attrId);

	SceNpMatching2AttributeId m_attrId[NP_MATCHING2_ATTRIBUTE_ID_SET_MAX];
	SceUShort16 m_num;
};

/* the external data of rooms by their ids */
class GetRoomDataExternalListHandler : public RequestHandler {
public:
	GetRoomDataExternalListHandler(AutoPtr<Message> &message, MessageContext *context);
	virtual ~GetRoomDataExternalListHandler();
	virtual int encode(void *buf, SceSize size);
	virtual int decode(const void *data, SceSize size);

	bool setParam(const SceNpMatching2GetRoomDataExternalListRequest *param);

	SceNpMatching2WorldNumber m_worldNumber;
	RoomNumberArray m_roomNumber;
	AttributeIdSet m_attrId;
	AutoPtr<Message> m_message;
	MessageContext *m_context;
};

/* joins a room: the reply makes the room session */
class JoinRoomHandler : public RequestHandler {
public:
	JoinRoomHandler(SceUShort16 event, LinkedPtr<JoinMessage> &message,
		MessageContext *context);
	virtual ~JoinRoomHandler();
	virtual int encode(void *buf, SceSize size);
	virtual int decode(const void *data, SceSize size);

	SceNpMatching2WorldNumber m_worldNumber;
	SceNpMatching2LobbyNumber m_lobbyNumber;
	SceNpMatching2RoomNumber m_roomNumber;
	SceUShort16 m_type;
	LinkedPtr<JoinMessage> m_message;
	MessageContext *m_context;
};

/* reports a lobby or room joined, left, closed or updated back to the server */
/* searches the rooms of a world or lobby */
class SearchRoomHandler : public RequestHandler {
public:
	/* the attribute ids asked for */
	class AttributeIdSet {
	public:
		enum { MAX = 12 };

		AttributeIdSet(void);
		~AttributeIdSet();
		int add(SceNpMatching2AttributeId attrId);

		SceNpMatching2AttributeId m_attrId[MAX];
		SceUShort16 m_num;
	};

	SearchRoomHandler(AutoPtr<Message> &message, MessageContext *context);
	virtual ~SearchRoomHandler();
	virtual int encode(void *buf, SceSize size);
	virtual int decode(const void *data, SceSize size);

	bool setParam(const SceNpMatching2SearchRoomRequest *param);

	int m_option;			/* SCE_NP_MATCHING2_SEARCH_ROOM_OPTION_* */
	SceNpMatching2WorldNumber m_worldNumber;
	SceNpMatching2LobbyNumber m_lobbyNumber;
	struct NpMatching2ListRange m_range;
	SceNpMatching2FlagAttr m_flagFilter;
	SceNpMatching2FlagAttr m_flagAttr;
	Array<SceNpMatching2IntSearchFilter> m_intFilter;
	BinSearchFilterArray m_binFilter;
	AttributeIdSet m_attrId;
	AutoPtr<Message> m_message;
	MessageContext *m_context;
};

/* sets the external data of a room */
class SetRoomDataExternalHandler : public RequestHandler {
public:
	SetRoomDataExternalHandler(AutoPtr<Message> &message, MessageContext *context);
	virtual ~SetRoomDataExternalHandler();
	virtual int encode(void *buf, SceSize size);
	virtual int decode(const void *data, SceSize size);

	bool setParam(const SceNpMatching2SetRoomDataExternalRequest *param);

	SceNpMatching2WorldNumber m_worldNumber;
	SceNpMatching2RoomNumber m_roomNumber;
	Array<SceNpMatching2IntAttr> m_intAttr;
	BinAttrArray m_binAttr;			/* the searchable ones first */
	NpMatching2RoomOptData m_optData;	/* sent when its size is not 0 */
	AutoPtr<Message> m_message;
	MessageContext *m_context;
};

/* sets the title's own binary attributes */
class SetUserInfoHandler : public RequestHandler {
public:
	SetUserInfoHandler(AutoPtr<Message> &message, MessageContext *context);
	virtual ~SetUserInfoHandler();
	virtual int encode(void *buf, SceSize size);
	virtual int decode(const void *data, SceSize size);

	bool setParam(const SceNpMatching2SetUserInfoRequest *param);

	BinAttrArray m_userBinAttr;
	AutoPtr<Message> m_message;
	MessageContext *m_context;
};

/* the event of the request GetRoomPeerAddr sends: not one of the title's (name ours) */
#define NP_MATCHING2_REQUEST_EVENT_GET_ROOM_PEER_ADDR	0xFF01

/* a room's peer address: the optional data of its external data */
class GetRoomPeerAddrHandler : public RequestHandler {
public:
	GetRoomPeerAddrHandler(AutoPtr<Message> &message, MessageContext *context);
	virtual ~GetRoomPeerAddrHandler();
	virtual int encode(void *buf, SceSize size);
	virtual int decode(const void *data, SceSize size);

	bool setParam(SceNpMatching2RoomId roomId);

	SceNpMatching2WorldNumber m_worldNumber;
	SceNpMatching2RoomNumber m_roomNumber;
	SceNpMatching2AttributeId m_attrId;
	AutoPtr<Message> m_message;
	MessageContext *m_context;
};

/* other users' information */
class GetUserInfoListHandler : public RequestHandler {
public:
	GetUserInfoListHandler(AutoPtr<Message> &message, MessageContext *context);
	virtual ~GetUserInfoListHandler();
	virtual int encode(void *buf, SceSize size);
	virtual int decode(const void *data, SceSize size);

	bool setParam(const SceNpMatching2GetUserInfoListRequest *param);

	AttributeIdList m_attrId;
	OnlineIdList m_onlineId;
	AutoPtr<Message> m_message;
	MessageContext *m_context;
};

/* the internal data of the room the title is in */
class GetRoomDataInternalHandler : public RequestHandler {
public:
	/* the attribute ids asked for */
	class AttributeIdSet {
	public:
		enum { MAX = 2 };

		AttributeIdSet(void);
		~AttributeIdSet();
		int add(SceNpMatching2AttributeId attrId);

		SceNpMatching2AttributeId m_attrId[MAX];
		SceUShort16 m_num;
	};

	GetRoomDataInternalHandler(SceNpMatching2RoomId roomId, AutoPtr<Message> &message,
		MessageContext *context);
	virtual ~GetRoomDataInternalHandler();
	virtual int encode(void *buf, SceSize size);
	virtual int decode(const void *data, SceSize size);

	bool setParam(const SceNpMatching2GetRoomDataInternalRequest *param);

	SceNpMatching2RoomId m_roomId;
	AttributeIdSet m_attrId;
	AutoPtr<Message> m_message;
	MessageContext *m_context;
};

/* the internal data of a member of the room the title is in */
class GetRoomMemberDataInternalHandler : public RequestHandler {
public:
	/* the attribute ids asked for */
	class AttributeIdSet {
	public:
		enum { MAX = 2 };

		AttributeIdSet(void);
		~AttributeIdSet();
		int add(SceNpMatching2AttributeId attrId);

		SceNpMatching2AttributeId m_attrId[MAX];
		SceUShort16 m_num;
	};

	GetRoomMemberDataInternalHandler(const struct NpMatching2RoomDataInternalElement *room,
		AutoPtr<Message> &message, MessageContext *context);
	virtual ~GetRoomMemberDataInternalHandler();
	virtual int encode(void *buf, SceSize size);
	virtual int decode(const void *data, SceSize size);

	bool setParam(const SceNpMatching2GetRoomMemberDataInternalRequest *param);

	const struct NpMatching2RoomDataInternalElement *m_room;	/* for the member's group */
	SceNpMatching2RoomMemberId m_memberId;
	AttributeIdSet m_attrId;
	AutoPtr<Message> m_message;
	MessageContext *m_context;
};

/* hands the room's ownership to another member */
class GrantRoomOwnerHandler : public RequestHandler {
public:
	GrantRoomOwnerHandler(AutoPtr<Message> &message, MessageContext *context);
	virtual ~GrantRoomOwnerHandler();
	virtual int encode(void *buf, SceSize size);
	virtual int decode(const void *data, SceSize size);

	bool setParam(const SceNpMatching2GrantRoomOwnerRequest *param);

	SceNpMatching2RoomMemberId m_newOwner;
	SceNpMatching2PresenceOptionData m_optData;
	AutoPtr<Message> m_message;
	MessageContext *m_context;
};

/* kicks a member out of the room */
class KickoutRoomMemberHandler : public RequestHandler {
public:
	KickoutRoomMemberHandler(AutoPtr<Message> &message, MessageContext *context);
	virtual ~KickoutRoomMemberHandler();
	virtual int encode(void *buf, SceSize size);
	virtual int decode(const void *data, SceSize size);

	bool setParam(const SceNpMatching2KickoutRoomMemberRequest *param);

	SceNpMatching2RoomMemberId m_target;
	SceNpMatching2BlockKickFlag m_blockKickFlag;
	SceNpMatching2PresenceOptionData m_optData;
	AutoPtr<Message> m_message;
	MessageContext *m_context;
};

/* sends a chat message to the members of a lobby */
class SendLobbyChatMessageHandler : public RequestHandler {
public:
	SendLobbyChatMessageHandler(AutoPtr<Message> &message, MessageContext *context);
	virtual ~SendLobbyChatMessageHandler();
	virtual int encode(void *buf, SceSize size);
	virtual int decode(const void *data, SceSize size);

	bool setParam(const SceNpMatching2SendLobbyChatMessageRequest *param);

	void *m_msg;
	SceSize m_msgLen;
	SceUChar8 m_memberSlotMask[64];	/* the members it goes to, unless broadcast */
	struct NpMatching2OptionElement m_option;	/* data: the cast type */
	AutoPtr<Message> m_message;
	MessageContext *m_context;
};

/* sends a chat message to the members of a room */
class SendRoomChatMessageHandler : public RequestHandler {
public:
	SendRoomChatMessageHandler(AutoPtr<Message> &message, MessageContext *context);
	virtual ~SendRoomChatMessageHandler();
	virtual int encode(void *buf, SceSize size);
	virtual int decode(const void *data, SceSize size);

	bool setParam(const SceNpMatching2SendRoomChatMessageRequest *param,
		List<RoomMemberElementPtr> *member);

	void *m_msg;
	SceSize m_msgLen;
	SceUChar8 m_memberSlotMask[16];	/* the members it goes to, unless broadcast */
	struct NpMatching2OptionElement m_option;	/* data: the cast type */
	AutoPtr<Message> m_message;
	MessageContext *m_context;
};

/* sends a message to the members of a room */
class SendRoomMessageHandler : public RequestHandler {
public:
	SendRoomMessageHandler(SceUInt8 internal, AutoPtr<Message> &message, MessageContext *context);
	virtual ~SendRoomMessageHandler();
	virtual int encode(void *buf, SceSize size);
	virtual int decode(const void *data, SceSize size);

	bool setParam(const SceNpMatching2SendRoomMessageRequest *param,
		List<RoomMemberElementPtr> *member);

	SceUInt8 m_internal;		/* who sent it: NP_MATCHING2_REQUEST_SOURCE_* */
	void *m_msg;
	SceSize m_msgLen;
	SceUChar8 m_memberSlotMask[16];	/* the members it goes to, unless broadcast */
	struct NpMatching2OptionElement m_option;	/* data: the cast type */
	AutoPtr<Message> m_message;
	MessageContext *m_context;
};

/*
 * sets the internal data of the room, or its signaling option; sent after the session's
 * room update so that the reply is decoded with the server data that update brought
 */
class SetRoomDataInternalHandler : public RequestHandler {
public:
	SetRoomDataInternalHandler(SceNpMatching2Event event, LinkedPtr<SessionMessage> &message,
		MessageContext *context);
	virtual ~SetRoomDataInternalHandler();
	virtual int encode(void *buf, SceSize size);
	virtual int decode(const void *data, SceSize size);

	bool setParam(const SceNpMatching2SetRoomDataInternalRequest *param);
	bool setParam(const SceNpMatching2SetSignalingOptParamRequest *param);

	SceNpMatching2FlagAttr m_flagFilter;
	SceNpMatching2FlagAttr m_flagAttr;
	BinAttrArray m_binAttr;
	SceNpMatching2RoomPasswordSlotMask m_passwordSlotMask;
	bool m_hasPasswordSlotMask;
	struct NpMatching2RoomOptData m_optData;	/* sent when its size is not 0 */
	RoomMemberIdList m_ownerPrivilegeRank;
	LinkedPtr<SessionMessage> m_message;
	MessageContext *m_context;
};

/* leaves the lobby the session is in; the session is gone either way */
class LeaveLobbyHandler : public RequestHandler {
public:
	LeaveLobbyHandler(SceNpMatching2LobbyId lobbyId, LinkedPtr<SessionMessage> &message,
		MessageContext *context);
	virtual ~LeaveLobbyHandler();
	virtual int encode(void *buf, SceSize size);
	virtual int decode(const void *data, SceSize size);
	virtual void fail(int errorCode);

	bool setParam(const SceNpMatching2PresenceOptionData *optData);

	SceNpMatching2LobbyId m_lobbyId;
	SceNpMatching2PresenceOptionData m_optData;
	LinkedPtr<SessionMessage> m_message;
	MessageContext *m_context;
};

/* leaves the room the session is in; the session is gone either way */
class LeaveRoomHandler : public RequestHandler {
public:
	LeaveRoomHandler(SceNpMatching2RoomId roomId, LinkedPtr<SessionMessage> &message,
		MessageContext *context);
	virtual ~LeaveRoomHandler();
	virtual int encode(void *buf, SceSize size);
	virtual int decode(const void *data, SceSize size);
	virtual void fail(int errorCode);

	bool setParam(const SceNpMatching2PresenceOptionData *optData);

	SceNpMatching2RoomId m_roomId;
	SceNpMatching2PresenceOptionData m_optData;
	LinkedPtr<SessionMessage> m_message;
	MessageContext *m_context;
};

/* sets the internal data of a member of the room, the title's own by default */
class SetRoomMemberDataInternalHandler : public RequestHandler {
public:
	SetRoomMemberDataInternalHandler(AutoPtr<Message> &message, MessageContext *context);
	virtual ~SetRoomMemberDataInternalHandler();
	virtual int encode(void *buf, SceSize size);
	virtual int decode(const void *data, SceSize size);

	bool setParam(const SceNpMatching2SetRoomMemberDataInternalRequest *param);

	SceNpMatching2FlagAttr m_flagFilter;
	SceNpMatching2FlagAttr m_flagAttr;
	SceNpMatching2RoomMemberId m_memberId;	/* 0: the title's own */
	SceNpMatching2TeamId m_teamId;
	SceNpMatching2NatType m_natType;
	struct NpMatching2MappedAddrElement m_mappedAddr;	/* sent when its size is not 0 */
	BinAttrArray m_binAttr;
	AutoPtr<Message> m_message;
	MessageContext *m_context;
};

class SessionUpdateHandler : public RequestHandler {
public:
	SessionUpdateHandler(SceUShort16 command, LinkedPtr<SessionMessage> &message,
		MessageContext *context);
	virtual ~SessionUpdateHandler();
	virtual int encode(void *buf, SceSize size);
	virtual int decode(const void *data, SceSize size);

	SceUShort16 m_command;		/* NP_MATCHING2_COMMAND_* */
	LinkedPtr<SessionMessage> m_message;
	MessageContext *m_context;
};

/* the hosts of the connection of a lobby or room session */
class GetHostListHandler : public RequestHandler {
public:
	GetHostListHandler(SceUChar8 kind, SceUShort16 event, JoinMessage *message,
		MessageContext *context);
	virtual ~GetHostListHandler();
	virtual int encode(void *buf, SceSize size);
	virtual int decode(const void *data, SceSize size);

	SceUChar8 m_kind;		/* SESSION_KIND_* */
	SceUShort16 m_type;
	JoinMessage *m_message;
	MessageContext *m_context;
};

/* lobby.cpp: a lobby joined, its own session */
class Lobby : public Session {
public:
	Lobby(SceNpMatching2WorldNumber worldNumber, SceNpMatching2LobbyNumber lobbyNumber);
	virtual ~Lobby();
	virtual int handleCreateJoinReply(const void *data, SceSize size,
		const NpMatching2ServerData *key, ServerDataSet *serverData);
	virtual int handleEnterReply(const void *data, SceSize size,
		const NpMatching2ServerData *key, SceNpMatching2ServerId serverId, void **roomData,
		void **lobbyData, ServerDataSet *serverData);
	virtual int handleConnectReply(const void *data, SceSize size,
		SceNpMatching2ServerId serverId, void **roomData, void **lobbyData);
	virtual int handleJoinedReply(const void *data, SceSize size);
	virtual int handleLeaveReply(const void *data, SceSize size, ServerDataSet *serverData);
	virtual int handleSetDataInternalReply(const void *data, SceSize size, void *param,
		SceUInt32 paramNum, ServerDataSet *serverData);
	virtual int handleDataInternalUpdated(const void *data, SceSize size);
	virtual int handleMemberDataInternalUpdated(const void *data, SceSize size);
	virtual int handleMemberJoined(const void *data, SceSize size);
	virtual int handleMemberLeft(const void *data, SceSize size);
	virtual int handleOwnerChanged(const void *data, SceSize size);
	virtual int handleMessage(const void *data, SceSize size, SceUShort16 type,
		SceUChar8 option);
	virtual int handleDestroyed(const void *data, SceSize size);
	virtual int visit(CtxVisitor *visitor);
	virtual int notifyDestroyed(SceUChar8 cause, int errorCode);
	virtual int accept(CtxVisitor *visitor);

	static void registerEventCallback(SceNpMatching2LobbyEventCallback cbFunc,
		void *cbFuncArg);
	static void registerMessageCallback(SceNpMatching2LobbyMessageCallback cbFunc,
		void *cbFuncArg);

	struct NpMatching2LobbyDataInternalElement m_lobby;
	SceUChar8 m_state;		/* set to 0 only */

	/* the title's message callback gets the message the member sent */
	int postMessage(SceNpMatching2LobbyMemberId srcMemberId, const SceNpId *srcMember,
		SceNpMatching2Event event, SceNpMatching2CastType castType,
		const void *multicastTarget, bool filtered, const void *msg, SceSize msgLen,
		SceUChar8 source);

	static SceNpMatching2LobbyEventCallback s_eventCallback;
	static void *s_eventCallbackArg;
	static SceNpMatching2LobbyMessageCallback s_messageCallback;
	static void *s_messageCallbackArg;
};

#define NP_MATCHING2_ROOM_SLOT_MAX	64

/* room.cpp: a room joined, its own session */
class Room : public Session {
public:
	Room(SceNpMatching2WorldNumber worldNumber, SceNpMatching2LobbyNumber lobbyNumber,
		SceNpMatching2RoomNumber roomNumber);
	virtual ~Room();
	virtual int handleCreateJoinReply(const void *data, SceSize size,
		const NpMatching2ServerData *key, ServerDataSet *serverData);
	virtual int handleEnterReply(const void *data, SceSize size,
		const NpMatching2ServerData *key, SceNpMatching2ServerId serverId, void **roomData,
		void **lobbyData, ServerDataSet *serverData);
	virtual int handleConnectReply(const void *data, SceSize size,
		SceNpMatching2ServerId serverId, void **roomData, void **lobbyData);
	virtual int handleJoinedReply(const void *data, SceSize size);
	virtual int handleLeaveReply(const void *data, SceSize size, ServerDataSet *serverData);
	virtual int handleSetDataInternalReply(const void *data, SceSize size, void *param,
		SceUInt32 paramNum, ServerDataSet *serverData);
	virtual int handleDataInternalUpdated(const void *data, SceSize size);
	virtual int handleMemberDataInternalUpdated(const void *data, SceSize size);
	virtual int handleMemberJoined(const void *data, SceSize size);
	virtual int handleMemberLeft(const void *data, SceSize size);
	virtual int handleOwnerChanged(const void *data, SceSize size);
	virtual int handleMessage(const void *data, SceSize size, SceUShort16 type,
		SceUChar8 option);
	virtual int handleDestroyed(const void *data, SceSize size);
	virtual int visit(CtxVisitor *visitor);
	virtual int notifyDestroyed(SceUChar8 cause, int errorCode);
	virtual int accept(CtxVisitor *visitor);

	static void registerEventCallback(SceNpMatching2RoomEventCallback cbFunc,
		void *cbFuncArg);
	static void registerMessageCallback(SceNpMatching2RoomMessageCallback cbFunc,
		void *cbFuncArg);

	void getMemberIdList(SceNpMatching2RoomMemberId *memberId, SceUInt32 memberIdNum,
		int sortMethod);
	int getMemberIdNum(void);

	/* the member lists and the title's room events */
	int joinMember(RoomMemberElementPtr &member, const SceNpMatching2PresenceOptionData *optData);
	int removeMember(SceNpMatching2RoomMemberId memberId, SceNpMatching2EventCause cause,
		const SceNpMatching2PresenceOptionData *optData);
	int changeOwner(SceNpMatching2RoomMemberId newOwner, SceNpMatching2EventCause cause,
		const SceNpMatching2SessionPassword *password, int withPassword,
		const SceNpMatching2PresenceOptionData *optData);
	int postMessage(SceNpMatching2RoomMemberId srcMemberId, const SceNpId *srcMember,
		SceNpMatching2Event event, SceNpMatching2CastType castType,
		const SceUChar8 *memberSlotMask, bool filtered, const void *msg, SceSize msgLen,
		SceUChar8 source);
	int postSignalingOptParamUpdated(const struct NpMatching2RoomOptData *optData);
	int setBinAttr(SceNpMatching2AttributeId id, const void *ptr, SceSize size,
		SceNpMatching2RoomMemberId memberId, const SceRtcTick *updateDate);
	int kickedOut(SceNpMatching2EventCause cause, const SceNpMatching2PresenceOptionData *optData);
	int insertMember(RoomMemberElementPtr &member);
	int addMember(const struct NpMatching2RoomMemberDataInternalElement *member);
	int setSlotMember(SceUInt32 index, struct NpMatching2RoomMemberDataInternalElement *member);
	int clearSlotMember(SceUInt32 index);
	int postDestroyed(SceNpMatching2EventCause cause, int errorCode,
		const SceNpMatching2PresenceOptionData *optData);

	struct NpMatching2RoomDataInternalElement m_room;
	SceNpMatching2SessionPassword *m_password;
	List<RoomMemberElementPtr> m_member;		/* in the order they joined */
	struct NpMatching2RoomMemberDataInternalElement *m_slotMember[NP_MATCHING2_ROOM_SLOT_MAX];

	static SceNpMatching2RoomEventCallback s_eventCallback;
	static void *s_eventCallbackArg;
	static SceNpMatching2RoomMessageCallback s_messageCallback;
	static void *s_messageCallbackArg;
};

#endif /* NP_MATCHING2_INTERNAL_H */
