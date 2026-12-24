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

/*
 * msg_api result codes (0x806862xx). Meanings come from where Sony's code
 * raises them and from how its callers react: the np_message library's
 * msg_api -> SCE_NP_MESSAGE_ERROR_* conversion, the mail app's error dialogs
 * and the strings the message dialog shows for them.
 */
enum {
	MSG_API_OK                          = 0,
	/* nothing returned; the mail app treats it like success, np_message as NO_DATA */
	MSG_API_ERROR_NO_DATA               = (int)0x80686201u,
	/* not an error: a callback that reports the transfer's progress */
	MSG_API_ERROR_IN_PROGRESS           = (int)0x80686202u,
	/* generic failure: no account/session, voice engine start-up failed */
	MSG_API_ERROR_FAILED                = (int)0x8068620Au,
	/* the core or one of its workers does not exist */
	MSG_API_ERROR_NOT_INITIALIZED       = (int)0x8068620Bu,
	MSG_API_ERROR_INVALID_ARGUMENT      = (int)0x8068620Cu,
	/* opening, reading or writing a local file failed */
	MSG_API_ERROR_FILE_IO               = (int)0x8068620Du,
	MSG_API_ERROR_NOT_FOUND             = (int)0x8068620Eu,
	MSG_API_ERROR_OUT_OF_MEMORY         = (int)0x8068620Fu,
	/* an IPMI call to the mail server failed */
	MSG_API_ERROR_IPMI                  = (int)0x80686210u,
	/* a request/response IPMI exchange failed (MSG_API_ERROR_IPMI after the retry) */
	MSG_API_ERROR_IPMI_REQUEST_FAILED   = (int)0x80686212u,
	/* the messages database is unusable: the server is told it is corrupt */
	MSG_API_ERROR_DB_CORRUPT            = (int)0x80686214u,
	MSG_API_ERROR_NOT_SIGNED_IN         = (int)0x80686215u,
	MSG_API_ERROR_CANCELED              = (int)0x80686216u,
	/* 0x80686217..0x80686228: the PSN message service refused the request */
	MSG_API_ERROR_SERVER_FIRST          = (int)0x80686217u,
	MSG_API_ERROR_SERVICE_MAINTENANCE   = (int)0x8068621Du,	/* msg_error_this_service_maintenance */
	MSG_API_ERROR_SERVICE_BUSY          = (int)0x80686220u,	/* msg_error_this_service_busy */
	MSG_API_ERROR_INVALID_ATTACHMENT    = (int)0x80686221u,	/* attachment download: invalid file */
	MSG_API_ERROR_SERVICE_CLOSED        = (int)0x80686227u,	/* msg_error_this_service_closed */
	MSG_API_ERROR_SERVER_LAST           = (int)0x80686228u,
	/* adding group members: the mail app shows it as a chat restriction */
	MSG_API_ERROR_CHAT_RESTRICTED       = (int)0x80686229u,
	/* the IPMI server went away during a send or its progress query */
	MSG_API_ERROR_SERVER_DISCONNECTED   = (int)0x80686280u,
	/* waiting for an IPMI reply timed out; the caller waits again */
	MSG_API_ERROR_IPMI_WAIT_TIMEOUT     = (int)0x80686281u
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
	TASK_RECV_SYNC                = 256,
	TASK_RECV_ADD_MEMBERS         = 257,
	TASK_RECV_LEAVE_GROUP         = 258,
	TASK_RECV_UPDATE_GROUP_NAME   = 259,
	TASK_RECV_DOWNLOAD_ATTACHMENT = 260,
	TASK_RECV_SET_FLAGS           = 261,
	TASK_RECV_SET_FLAGS_MULTI     = 262,
	TASK_RECV_UPLOAD_THUMBNAIL    = 263,
	TASK_RECV_DELETE_MESSAGE      = 264,

	TASK_SEND_MESSAGE             = 512,
	TASK_SEND_RETRY               = 513,
	TASK_SEND_DISCARD             = 514,

	TASK_SEARCH_GROUPS            = 768,
	TASK_SEARCH_MESSAGES          = 769,

	TASK_NOTIFY_RESIDENT          = 1024,

	TASK_MASTER_CANCEL_NOTIFY     = 1280,
	TASK_MASTER_DB_CORRUPT        = 1282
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
		if (m_ptr != NULL)
			m_ptr->Release();
	}

	IntrusivePtr<T> &operator=(const IntrusivePtr<T> &other)
	{
		Reset(other.m_ptr);
		return *this;
	}

	template<typename U>
	IntrusivePtr<T> &operator=(const IntrusivePtr<U> &other)
	{
		Reset(other.Get());
		return *this;
	}

	IntrusivePtr<T> &operator=(T *p)
	{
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
	SceInt32 taskId;         /* +0x00 */
	SceInt32 eventType;      /* +0x04: MsgApiTaskType */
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
	SceInt32 voiceSeconds;           /* +0x780 (+0x1F8): MessageExtInfo.voice_seconds */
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
	SceUInt64 bgColor;               /* +0x698 (+0x110): LocalExtInfo.bg_color */
};

struct MsgApiLocalExt {
	wchar_t titleName[129];          /* +0x588 (+0x000, 258B) */
	char titleId[10];                /* +0x68A (+0x102, 10B) */
	char npCommId[14];               /* +0x694 (+0x10C, 14B) */
	char contentId[49];              /* +0x6A2 (+0x11A, 49B) */
	char padding[5];                 /* +0x6D3 -> +0x6D8 */
	SceUInt64 expiredDate;           /* +0x6D8 (+0x150) */
	wchar_t displayName[129];        /* +0x6E0 (+0x158, 258B): SmapsExtInfo.display_name */
	char avatarUrl[1025];            /* +0x7E2 (+0x25A, 1025B): SmapsExtInfo.avatar_url */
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
