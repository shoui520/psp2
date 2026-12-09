/*
 * Shared types, error codes, reference-counted base, intrusive smart pointer,
 * and data structures for SceNpMessage / SceNpMessageDialogImpl (msg_api).
 */
#ifndef MSG_API_TYPES_H
#define MSG_API_TYPES_H

#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <sce_atomic.h>
#include <np/np_common.h>
#include <np/np_message.h>

namespace msg_api {

/* Internal msg_api error codes (0x806862xx) */
enum {
	MSG_API_OK                         = 0,
	MSG_API_ERROR_OUT_OF_MEMORY        = (int)0x80686201u,
	MSG_API_ERROR_INVALID_ARGUMENT     = (int)0x80686202u,
	MSG_API_ERROR_NOT_INITIALIZED      = (int)0x80686204u,
	MSG_API_ERROR_ALREADY_INITIALIZED  = (int)0x80686205u,
	MSG_API_ERROR_INVALID_STATE        = (int)0x80686206u,
	MSG_API_ERROR_NOT_FOUND            = (int)0x8068620Eu,
	MSG_API_ERROR_DB_NOT_OPEN          = (int)0x80686214u,
	MSG_API_ERROR_NOT_SIGNED_IN        = (int)0x80686215u,
	MSG_API_ERROR_CANCELED             = (int)0x80686216u,
	MSG_API_ERROR_INTERNAL             = (int)0x80686219u,
	MSG_API_ERROR_IO                   = (int)0x8068621Au,
	MSG_API_ERROR_BUSY                 = (int)0x8068621Cu,
	MSG_API_ERROR_IPMI_DISCONNECTED    = (int)0x80686222u,
	MSG_API_ERROR_NO_SPACE             = (int)0x80686228u,
	MSG_API_ERROR_ALREADY_USED         = (int)0x80686281u
};

/* Virtual / special local group IDs */
static const SceInt64 GROUP_ID_OFFER_MASK   = (SceInt64)0xFFFFFFFFFFFE0000LL;
static const SceInt64 GROUP_ID_OFFER        = (SceInt64)0xFFFFFFFFFFFE0001LL;
static const SceInt64 GROUP_ID_INVITE_MASK  = (SceInt64)0xFFFFFFFFFFFD0000LL;
static const SceInt64 GROUP_ID_INVITE       = (SceInt64)0xFFFFFFFFFFFD0001LL;
static const SceInt64 GROUP_ID_LOCAL_MASK   = (SceInt64)0xFFFFFFFFFFFC0000LL;
static const SceInt64 GROUP_ID_LOCAL        = (SceInt64)0xFFFFFFFFFFFC0001LL;
static const SceInt64 GROUP_ID_SENT_MASK    = (SceInt64)0xFFFFFFFFFFFB0000LL;
static const SceInt64 GROUP_ID_SENT         = (SceInt64)0xFFFFFFFFFFFB0001LL;
static const SceInt64 GROUP_ID_SMAPS_MASK   = (SceInt64)0xFFFFFFFFFFF90000LL;
static const SceInt64 GROUP_ID_KIND_MASK    = (SceInt64)0xFFFFFFFFFFFF0000LL;

/* Callback event / task types */
enum MsgApiTaskType {
	TASK_RECV_SYNC_ALL          = 256,
	TASK_RECV_SYNC_GROUP        = 257,
	TASK_RECV_GET_ATTACHMENT    = 258,
	TASK_RECV_GET_THUMBNAIL     = 259,
	TASK_RECV_DELETE_MESSAGE    = 260,
	TASK_RECV_DELETE_GROUP      = 261,
	TASK_RECV_MARK_SEEN         = 262,
	TASK_RECV_MARK_USED         = 263,
	TASK_RECV_UPDATE_GROUP      = 264,

	TASK_SEND_MESSAGE           = 512,
	TASK_SEND_INVITE            = 513,
	TASK_SEND_GAMEDATA          = 514,

	TASK_SEARCH_GROUPS          = 768,
	TASK_SEARCH_MESSAGES        = 769,

	TASK_NOTIFY_RESIDENT        = 1024,

	TASK_MASTER_CANCEL_NOTIFY   = 1280,
	TASK_MASTER_DB_CORRUPT      = 1282
};

/* Platform flags */
enum MsgApiPlatformFlag {
	PLATFORM_NONE   = 0,
	PLATFORM_PS3    = 2,
	PLATFORM_PS4    = 4,
	PLATFORM_PSVITA = 8
};

/* Attachment file extension types */
enum MsgApiAttachFileType {
	ATTACH_TYPE_UNKNOWN = 0,
	ATTACH_TYPE_TXT     = 1,
	ATTACH_TYPE_JPG     = 2,
	ATTACH_TYPE_GIF     = 3,
	ATTACH_TYPE_PNG     = 4,
	ATTACH_TYPE_BMP     = 5,
	ATTACH_TYPE_TIFF    = 6,
	ATTACH_TYPE_MPO     = 7,
	ATTACH_TYPE_3GPP    = 8,
	ATTACH_TYPE_BIN     = 9,
	ATTACH_TYPE_ICS     = 10,
	ATTACH_TYPE_JSON    = 11
};

/* Reference-counted object base (8 bytes: vptr + refCount) */
class RefObj {
public:
	RefObj() : m_refCount(0) {}
	virtual ~RefObj() {}

	void AddRef()
	{
		sceAtomicMemoryBarrier();
		sceAtomicIncrement32Relaxed(&m_refCount);
		sceAtomicMemoryBarrier();
	}

	void Release()
	{
		sceAtomicMemoryBarrier();
		SceInt32 prev = sceAtomicDecrement32Relaxed(&m_refCount);
		sceAtomicMemoryBarrier();
		if (prev - 1 <= 0)
			delete this;
	}

	volatile SceInt32 m_refCount;
};

/* Intrusive smart pointer matching Sony's atomic AddRef/Release sequence */
template<typename T>
class IntrusivePtr {
public:
	IntrusivePtr() : m_ptr(NULL) {}

#ifdef PSM_PROXY_BUILD
	explicit IntrusivePtr(T *p, bool addRef = true) : m_ptr(p)
	{
		if (m_ptr != NULL && addRef)
			m_ptr->AddRef();
	}
#else
	explicit IntrusivePtr(T *p) : m_ptr(p)
	{
		if (m_ptr != NULL)
			m_ptr->AddRef();
	}
#endif

	IntrusivePtr(const IntrusivePtr<T> &other) : m_ptr(other.m_ptr)
	{
		if (m_ptr != NULL)
			m_ptr->AddRef();
	}

	template<typename U>
#ifdef PSM_PROXY_BUILD
	IntrusivePtr(const IntrusivePtr<U> &other) : m_ptr(static_cast<T *>(other.Get()))
#else
	IntrusivePtr(const IntrusivePtr<U> &other) : m_ptr(other.Get())
#endif
	{
		if (m_ptr != NULL)
			m_ptr->AddRef();
	}

	~IntrusivePtr()
	{
		Reset(NULL);
	}

	IntrusivePtr<T> &operator=(const IntrusivePtr<T> &other)
	{
		if (m_ptr != other.m_ptr)
			Reset(other.m_ptr);
		return *this;
	}

	IntrusivePtr<T> &operator=(T *p)
	{
		if (m_ptr != p)
			Reset(p);
		return *this;
	}

	void Reset(T *p = NULL)
	{
		if (p != NULL)
			p->AddRef();
		T *old = m_ptr;
		m_ptr = p;
		if (old != NULL)
			old->Release();
	}

	T *Get() const { return m_ptr; }
	T *operator->() const { return m_ptr; }
	T &operator*() const { return *m_ptr; }
	operator bool() const { return m_ptr != NULL; }
	bool operator!() const { return m_ptr == NULL; }

	T *m_ptr;
};

/* Abstract byte stream base (used by MemoryStream, FileStream, SqliteBlobStream) */
class IStream : public RefObj {
public:
	virtual ~IStream() {}
	virtual SceInt32 Read(void *buf, SceSize size) = 0;
	virtual SceInt32 Write(const void *buf, SceSize size) = 0;
	virtual SceInt32 Seek(SceInt32 offset, SceInt32 whence) = 0;
	virtual SceInt32 GetSize() = 0;
};

/* Callback payload passed to MsgApiCore::InvokeCallback (24 bytes) */
struct MsgApiCallbackData {
	SceInt32 eventType;      /* +0x00 */
	SceInt32 taskId;         /* +0x04 */
	SceInt32 result;         /* +0x08 */
	SceInt32 count;          /* +0x0C: progress or item count */
	void *data;              /* +0x10: pointer to item / payload */
	SceSize dataSize;        /* +0x14 */
};

typedef void (*MsgApiCallback)(const MsgApiCallbackData *event, void *userData);

/* Group record returned by MsgApiDb::GetGroups (2072 bytes = 0x818) */
struct MsgApiGroupInfo {
	SceInt64 groupId;                /* +0x000 */
	SceInt32 groupType;              /* +0x008 */
	SceUInt32 padding;               /* +0x00C */
	SceUInt64 updateTime;            /* +0x010 */
	char members[100][17];           /* +0x018 (1700B) */
	wchar_t groupName[129];          /* +0x6BC (258B) */
	SceUInt16 padName;               /* +0x7BE */
	SceInt32 unseenCount;            /* +0x7C0 */
	SceUInt32 paddingAfterUnseen;    /* +0x7C4 */
	SceUInt64 latestRecvDate;        /* +0x7C8 */
	char latestMessageId[72];        /* +0x7D0 (72B) */
};

/* Per-kind message extensions at +0x588 inside MsgApiMessageInfo */
struct MsgApiOfferExt {
	wchar_t titleName[129];          /* +0x588 (+0x000, 258B) */
	char titleId[10];                /* +0x68A (+0x102, 10B) */
	char npCommId[14];               /* +0x694 (+0x10C, 14B) */
	char contentId[49];              /* +0x6A2 (+0x11A, 49B) */
	char offerId[71];                /* +0x6D3 (+0x14B, 71B) */
	char dataName[101];              /* +0x71A (+0x192, 101B) */
	char padding;                    /* +0x77F (+0x1F7) */
	SceInt32 gameDataType;           /* +0x780 (+0x1F8) */
};

struct MsgApiInviteExt {
	wchar_t titleName[129];          /* +0x588 (+0x000, 258B) */
	char titleId[10];                /* +0x68A (+0x102, 10B) */
	char npCommId[14];               /* +0x694 (+0x10C, 14B) */
	char contentId[49];              /* +0x6A2 (+0x11A, 49B) */
	char padding[5];                 /* +0x6D3 -> +0x6D8 */
	SceUInt64 expiredDate;           /* +0x6D8 (+0x150) */
	SceInt32 fromPlatform;           /* +0x6E0 (+0x158) */
	SceUInt32 targetPlatformFlags;   /* +0x6E4 (+0x15C) */
};

struct MsgApiSmapsExt {
	wchar_t titleName[129];          /* +0x588 (+0x000, 258B) */
	char titleId[10];                /* +0x68A (+0x102, 10B) */
	char npCommId[14];               /* +0x694 (+0x10C, 14B) */
	char contentId[49];              /* +0x6A2 (+0x11A, 49B) */
	char padding[5];                 /* +0x6D3 -> +0x6D8 */
	SceUInt64 expiredDate;           /* +0x6D8 (+0x150) */
	SceUInt32 targetPlatformFlags;   /* +0x6E0 (+0x158) */
	char dataName[101];              /* +0x6E4 (+0x15C) */
};

struct MsgApiSimpleExt {
	wchar_t titleName[129];          /* +0x588 (+0x000, 258B) */
	char titleId[10];                /* +0x68A (+0x102, 10B) */
	char padding[4];                 /* +0x694 -> +0x698 */
	SceUInt64 extraValue;            /* +0x698 (+0x110) */
};

struct MsgApiLocalExt {
	wchar_t titleName[129];          /* +0x588 (+0x000, 258B) */
	char titleId[10];                /* +0x68A (+0x102, 10B) */
	char npCommId[14];               /* +0x694 (+0x10C, 14B) */
	char contentId[49];              /* +0x6A2 (+0x11A, 49B) */
	char padding[5];                 /* +0x6D3 -> +0x6D8 */
	SceUInt64 expiredDate;           /* +0x6D8 (+0x150) */
	wchar_t urlTitle[129];           /* +0x6E0 (+0x158, 258B) */
	char url[1025];                  /* +0x7E2 (+0x25A, 1025B) */
	char paddingTail[5];             /* +0xBE3 -> +0xBE8 */
};

/* Message record returned by MsgApiDb (3048 bytes = 0xBE8) */
struct MsgApiMessageInfo {
	SceInt64 groupId;                /* +0x000 */
	char messageId[72];              /* +0x008 (72B) */
	wchar_t subject[129];            /* +0x050 (258B) */
	wchar_t body[513];               /* +0x152 (1026B) */
	SceUInt32 padding;               /* +0x554 */
	SceUInt64 recvDate;              /* +0x558 */
	SceUInt64 flags;                 /* +0x560 */
	SceNpOnlineId fromOnlineId;      /* +0x568 (20B) */
	SceInt32 messageKind;            /* +0x57C */
	SceInt64 states;                 /* +0x580 */
	union {
		MsgApiOfferExt offer;
		MsgApiInviteExt invite;
		MsgApiSmapsExt smaps;
		MsgApiSimpleExt simple;
		MsgApiLocalExt local;
	} ext;                           /* +0x588 (1632B) */
};

/* Check exact struct sizes at compile time */
typedef char msg_api_check_group_size[(sizeof(MsgApiGroupInfo) == 2072) ? 1 : -1];
typedef char msg_api_check_msg_size[(sizeof(MsgApiMessageInfo) == 3048) ? 1 : -1];

/* Global allocator hooks (default to sce_paf_malloc / realloc / free) */
void *Alloc(SceSize size);
void *Realloc(void *ptr, SceSize size);
void Free(void *ptr);

} /* namespace msg_api */

#endif
