/*
 * SceInvitationDlgImplPlugin (vs0:sys/external/libcdlg_invitation_impl.suprx):
 * Session Invitation WebAPI core client (SceSiCoreImpl) interfaces & data models.
 */
#ifndef INVITATION_IMPL_SI_CORE_H
#define INVITATION_IMPL_SI_CORE_H

#include <stddef.h>
#include <scetypes.h>
#include <kernel/threadmgr.h>
#include <np/np_webapi.h>
#include <std/string>
#include <std/string.h>
#include <std/vector>
#include <file/file.h>
#include <common/shared_ptr.h>

namespace si_core {

/* Error codes used by SceSiCoreImpl (0x80102c01..0x80102c07) */
static const SceInt32 kErrCoreInvalidArg   = static_cast<SceInt32>(0x80102C01u);
static const SceInt32 kErrCoreParse        = static_cast<SceInt32>(0x80102C02u);
static const SceInt32 kErrCoreNotInit      = static_cast<SceInt32>(0x80102C03u);
static const SceInt32 kErrCoreStreamItem   = static_cast<SceInt32>(0x80102C04u);
static const SceInt32 kErrCoreAborted      = static_cast<SceInt32>(0x80102C05u);
static const SceInt32 kErrCoreHttpStatus   = static_cast<SceInt32>(0x80102C06u);
static const SceInt32 kErrCoreIo           = static_cast<SceInt32>(0x80102C07u);
static const SceInt32 kErrCoreInvalidState = static_cast<SceInt32>(0x80552909u);

/* PAF File error codes used by SiWebApiFile (0x80af5001/5004/5005/5051) */
static const SceInt32 kErrFileClosed       = static_cast<SceInt32>(0x80AF5001u);
static const SceInt32 kErrFileUnsupported  = static_cast<SceInt32>(0x80AF5004u);
static const SceInt32 kErrFileInvalidArg   = static_cast<SceInt32>(0x80AF5005u);
static const SceInt32 kErrFileNoSize       = static_cast<SceInt32>(0x80AF5051u);

/* --- Atomic intrusive reference-counted base --- */

class RefObj {
public:
	RefObj() : m_refCount(0) {}
	virtual ~RefObj() {}

	void AddRef()
	{
		__sync_fetch_and_add(&m_refCount, 1);
	}

	void Release()
	{
		if (__sync_sub_and_fetch(&m_refCount, 1) <= 0)
			delete this;
	}

private:
	volatile SceInt32 m_refCount;
};

template <typename T>
class IntrusivePtr {
public:
	IntrusivePtr() : m_ptr(NULL) {}

	explicit IntrusivePtr(T *p) : m_ptr(p)
	{
		if (m_ptr != NULL)
			m_ptr->AddRef();
	}

	IntrusivePtr(const IntrusivePtr<T> &other) : m_ptr(other.m_ptr)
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
		if (this != &other) {
			T *old = m_ptr;
			m_ptr = other.m_ptr;
			if (m_ptr != NULL)
				m_ptr->AddRef();
			if (old != NULL)
				old->Release();
		}
		return *this;
	}

	void Reset(T *p = NULL)
	{
		if (m_ptr != p) {
			T *old = m_ptr;
			m_ptr = p;
			if (m_ptr != NULL)
				m_ptr->AddRef();
			if (old != NULL)
				old->Release();
		}
	}

	T *Get() const { return m_ptr; }
	T *operator->() const { return m_ptr; }
	T &operator*() const { return *m_ptr; }
	bool operator==(const T *p) const { return m_ptr == p; }
	bool operator!=(const T *p) const { return m_ptr != p; }

private:
	T *m_ptr;
};

/* --- Kernel LwMutex & Sema wrappers --- */

class SyncBase {
public:
	virtual ~SyncBase() {}
	virtual SceInt32 Lock(SceUInt32 *timeoutUs = NULL) = 0;
	virtual SceInt32 Unlock() = 0;
	virtual SceInt32 TryLock() = 0;
};

class LwMutex : public SyncBase {
public:
	LwMutex();
	virtual ~LwMutex();

	SceInt32 Create(const char *name);
	SceInt32 Destroy();

	virtual SceInt32 Lock(SceUInt32 *timeoutUs = NULL);
	virtual SceInt32 Unlock();
	virtual SceInt32 TryLock();

private:
	SceKernelLwMutexWork m_work;
	bool m_created;
};

class Sema : public SyncBase {
public:
	Sema();
	virtual ~Sema();

	SceInt32 Create(const char *name, SceInt32 initCount, SceInt32 maxCount);
	SceInt32 Destroy();

	virtual SceInt32 Lock(SceUInt32 *timeoutUs = NULL);
	virtual SceInt32 Unlock();
	virtual SceInt32 TryLock();

private:
	SceUID m_semaId;
};

class ScopedLock {
public:
	explicit ScopedLock(SyncBase *sync);
	~ScopedLock();

private:
	SyncBase *m_sync;
};

/* --- Shared core utility helpers --- */

SceInt32 FormatStringV(paf::string &out, const char *fmt, ...);
SceInt32 ConvertUtf16ToUtf8(const wchar_t *src, SceSize srcLen, paf::string &out);
SceInt32 ConvertUtf8ToUtf16(const char *src, SceSize srcLen, paf::wstring &out);
SceInt64 GetCurrentTickUs();
SceInt32 CheckMessagesDbCorrupt();
SceInt32 EscapeJsonString(const char *src, SceSize len, paf::string &out);
SceInt32 UnescapeJsonString(const char *src, SceSize len, paf::string &out);

/* --- Data model objects --- */

struct LocalizedString {
	paf::string npLanguage;
	paf::string value;
};

struct SiMemberInfo {
	paf::string onlineId;
	paf::string platform;
	paf::string joinTimestamp;
};

class SiNpTitleDetail {
public:
	SiNpTitleDetail() {}
	virtual ~SiNpTitleDetail();

	virtual const paf::string &GetNpTitleId() const { return m_npTitleId; }
	virtual const paf::string &GetNpTitleName() const { return m_npTitleName; }
	virtual const paf::string &GetNpTitleIconUrl() const { return m_npTitleIconUrl; }
	virtual const paf::string &GetNpCommunicationId() const { return m_npCommunicationId; }
	virtual const paf::string &GetContentId() const { return m_contentId; }
	virtual const paf::string &GetNpTitleType() const { return m_npTitleType; }

	paf::string m_npTitleId;
	paf::string m_npTitleName;
	paf::string m_npTitleIconUrl;
	paf::string m_npCommunicationId;
	paf::string m_contentId;
	paf::string m_npTitleType;
};

class SiSession : public RefObj {
public:
	SiSession();
	virtual ~SiSession();

	virtual const paf::string &GetSessionId() const { return m_sessionId; }
	virtual const paf::string &GetSessionType() const { return m_sessionType; }
	virtual const paf::string &GetSessionPrivacy() const { return m_sessionPrivacy; }
	virtual const paf::string &GetSessionName() const { return m_sessionName; }
	virtual const paf::string &GetSessionStatus() const { return m_sessionStatus; }
	virtual const paf::string &GetSessionCreator() const { return m_sessionCreator; }
	virtual SceUInt32 GetSessionMaxUser() const { return m_sessionMaxUser; }
	virtual SceUInt64 GetCreateTimestampTick() const { return m_createTimestampTick; }
	virtual bool IsLocked() const { return m_sessionLockFlag; }
	virtual const paf::vector<paf::string> &GetAvailablePlatforms() const { return m_availablePlatforms; }
	virtual const paf::vector<SiMemberInfo> &GetMembers() const { return m_members; }
	virtual const SiNpTitleDetail &GetNpTitleDetail() const { return m_npTitleDetail; }

	paf::string m_sessionId;
	paf::string m_sessionType;
	paf::string m_sessionPrivacy;
	paf::string m_sessionName;
	paf::string m_sessionStatus;
	paf::string m_sessionCreator;
	SceUInt32 m_sessionMaxUser;
	SceUInt64 m_createTimestampTick;
	bool m_sessionLockFlag;
	paf::vector<paf::string> m_availablePlatforms;
	paf::vector<SiMemberInfo> m_members;
	SiNpTitleDetail m_npTitleDetail;
};

class SiInvitation : public RefObj {
public:
	SiInvitation();
	virtual ~SiInvitation();

	virtual const paf::string &GetInvitationId() const { return m_invitationId; }
	virtual const paf::string &GetSessionId() const { return m_sessionId; }
	virtual const paf::string &GetFromOnlineId() const { return m_fromOnlineId; }
	virtual const paf::string &GetFromPlatform() const { return m_fromPlatform; }
	virtual const paf::string &GetReceivedDate() const { return m_receivedDate; }
	virtual SceInt64 GetReceivedDateTick() const { return m_receivedDateTick; }
	virtual const paf::string &GetUpdateDate() const { return m_updateDate; }
	virtual const paf::string &GetSubject() const { return m_subject; }
	virtual const paf::string &GetMessage() const { return m_message; }
	virtual const paf::string &GetPostType() const { return m_postType; }
	virtual bool IsSeen() const { return m_seenFlag; }
	virtual bool IsUsed() const { return m_usedFlag; }
	virtual bool IsExpired() const { return m_expiredFlag; }
	virtual bool IsSessionLocked() const { return m_sessionLockFlag; }
	virtual const SiNpTitleDetail &GetNpTitleDetail() const { return m_npTitleDetail; }
	virtual const IntrusivePtr<SiSession> &GetSession() const { return m_session; }

	paf::string m_invitationId;
	paf::string m_sessionId;
	paf::string m_fromOnlineId;
	paf::string m_fromPlatform;
	paf::string m_receivedDate;
	SceInt64 m_receivedDateTick;
	paf::string m_updateDate;
	paf::string m_subject;
	paf::string m_message;
	paf::string m_postType;
	bool m_seenFlag;
	bool m_usedFlag;
	bool m_expiredFlag;
	bool m_sessionLockFlag;
	SiNpTitleDetail m_npTitleDetail;
	IntrusivePtr<SiSession> m_session;
};

/* --- Send & Create parameter interfaces --- */

struct SiCreateSessionParam {
	paf::string sessionType;
	paf::string sessionPrivacy;
	paf::string sessionName;
	paf::string sessionStatus;
	SceUInt32 sessionMaxUser;
	paf::vector<LocalizedString> localizedNames;
	paf::vector<LocalizedString> localizedStatuses;
	paf::vector<paf::string> availablePlatforms;
	const void *sessionData;
	SceSize sessionDataSize;
	const void *changeableData;
	SceSize changeableDataSize;
	const void *sessionImage;
	SceSize sessionImageSize;
};

struct SiSendInvitationParam {
	paf::string sessionId;
	paf::string npCommunicationId;
	paf::vector<paf::string> recipients;
	paf::string message;
	const void *invitationData;
	SceSize invitationDataSize;
	bool isForward;
};

struct SiUpdateSessionParam {
	paf::string sessionId;
	paf::string sessionName;
	paf::string sessionStatus;
	bool updateName;
	bool updateStatus;
	bool updateMaxUser;
	SceUInt32 sessionMaxUser;
	bool updateLockFlag;
	bool sessionLockFlag;
};

/* --- WebAPI callback table & notification payload --- */

struct SiWebApiOps {
	int (*createRequest)(int libCtxId, const char *apiGroup, const char *path,
			     SceNpWebApiHttpMethod method,
			     const SceNpWebApiContentParameter *content,
			     const void *extraData, SceInt64 *outReqId);
	int (*createHandle)(int libCtxId);
	int (*deleteHandle)(int libCtxId, int handleId);
	int (*createPushFilter)(int libCtxId, int handleId, const char *apiGroup,
				SceInt32 flags, const void *serviceTypes, SceSize count);
	int (*deletePushFilter)(int libCtxId, int filterId);
	int (*registerPushCb)(int libCtxId, int filterId, void *cbFunc, void *userArg);
	int (*unregisterPushCb)(int libCtxId, int cbId);
};

enum SiReqKind {
	SI_REQ_LIST                = 0,
	SI_REQ_DETAIL              = 1,
	SI_REQ_SESSION_INFO        = 2,
	SI_REQ_SEND_INVITATION     = 3,
	SI_REQ_UPDATE_INV_FLAG     = 4,
	SI_REQ_DELETE_INVITATION   = 5,
	SI_REQ_INDEX_ICON          = 6,
	SI_REQ_SESSION_IMAGE       = 7,
	SI_REQ_INVITATION_DATA     = 8,
	SI_REQ_SESSION_DATA        = 9,
	SI_REQ_CHANGEABLE_DATA     = 10,
	SI_REQ_CREATE_SESSION      = 11,
	SI_REQ_DELETE_SESSION      = 12,
	SI_REQ_UPDATE_SESSION      = 13,
	SI_REQ_JOIN_SESSION        = 14,
	SI_REQ_LEAVE_SESSION       = 15,
	SI_REQ_USER_SESSIONS       = 16,
	SI_REQ_LAST_RECEIVED_ID    = 17,
	SI_REQ_PUT_SESSION_IMAGE   = 18,
	SI_REQ_PUT_CHANGEABLE_DATA = 19,
	SI_REQ_PUSH                = 20
};

struct SiCallbackEvent {
	SceInt32 reqId;
	SiReqKind kind;
	SceInt32 result;
	SiInvitation *invitation;
	SiSession *session;
	paf::common::SharedPtr<paf::File> streamFile;
	paf::string textResult;
	const char *mimeType;
};

typedef void (*SiCoreCallback)(const SiCallbackEvent *ev, void *userData);

/* --- Abstract core interface --- */

class ISiCore {
public:
	virtual ~ISiCore() {}

	virtual SceInt32 Initialize(SceInt32 libCtxId, const SiWebApiOps *ops,
				    SiCoreCallback cb, void *userData) = 0;
	virtual SceInt32 Terminate() = 0;
	virtual void AbortAll() = 0;

	virtual SceInt32 RequestInvitationList(const char *sinceDate, SceInt32 seenFilter) = 0;
	virtual SceInt32 RequestInvitationDetail(const char *invitationId, SceUInt32 fieldsMask) = 0;
	virtual SceInt32 RequestSessionInfo(const char *sessionId, SceUInt32 fieldsMask) = 0;
	virtual SceInt32 RequestUserSessions() = 0;
	virtual SceInt32 RequestLastReceivedId() = 0;
	virtual SceInt32 RequestSendInvitation(const SiSendInvitationParam *param, bool withToken) = 0;
	virtual SceInt32 RequestUpdateInvitationFlag(const char *invitationId, SceUInt32 flagsMask) = 0;
	virtual SceInt32 RequestDeleteInvitation(const char *invitationId) = 0;
	virtual SceInt32 RequestIndexIcon(const char *invitationId) = 0;
	virtual SceInt32 RequestInvitationData(const char *invitationId) = 0;
	virtual SceInt32 RequestSessionImage(const char *sessionId) = 0;
	virtual SceInt32 RequestSessionData(const char *sessionId) = 0;
	virtual SceInt32 RequestChangeableData(const char *sessionId) = 0;
	virtual SceInt32 RequestCreateSession(const SiCreateSessionParam *param) = 0;
	virtual SceInt32 RequestDeleteSession(const char *sessionId) = 0;
	virtual SceInt32 RequestUpdateSession(const SiUpdateSessionParam *param) = 0;
	virtual SceInt32 RequestJoinSession(const char *sessionId) = 0;
	virtual SceInt32 RequestLeaveSession(const char *sessionId, const char *onlineId) = 0;
	virtual SceInt32 RequestPutSessionImage(const char *sessionId, const void *data, SceSize size) = 0;
	virtual SceInt32 RequestPutChangeableData(const char *sessionId, const void *data, SceSize size) = 0;
	virtual SceInt32 GetSendProgress(SceSize *outSent, SceSize *outTotal) = 0;
};

SceInt32 CreateSiCore(ISiCore **outCore, SceInt32 priority, SceSize stackSize);
SceInt32 DestroySiCore(ISiCore **core);

} /* namespace si_core */

#endif /* INVITATION_IMPL_SI_CORE_H */
