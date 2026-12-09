/*
 * SceInvitationDlgImplPlugin (vs0:sys/external/libcdlg_invitation_impl.suprx):
 * Core Session Invitation WebAPI client (SceSiCoreImpl), sync primitives,
 * data models, and IO/JSON helpers.
 */
#ifndef INVITATION_IMPL_SI_CORE_H
#define INVITATION_IMPL_SI_CORE_H

#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <sce_atomic.h>
#include <kernel/iofilemgr.h>
#include <kernel/threadmgr.h>
#include <np/np_common.h>
#include <np/np_webapi.h>
#include <std/list>
#include <std/string>
#include <std/vector>
#include <common/shared_ptr.h>
#include <file/file.h>
#include <thread/thread.h>

namespace si_core {

/* Core error codes (Sony 0x80102c01..0x80102c07) */
static const SceInt32 kErrStreamItem   = static_cast<SceInt32>(0x80102C01u);
static const SceInt32 kErrAlreadyInit  = static_cast<SceInt32>(0x80102C02u);
static const SceInt32 kErrInvalidArg   = static_cast<SceInt32>(0x80102C03u);
static const SceInt32 kErrOutOfMemory  = static_cast<SceInt32>(0x80102C04u);
static const SceInt32 kErrCanceled     = static_cast<SceInt32>(0x80102C05u);
static const SceInt32 kErrTooLarge     = static_cast<SceInt32>(0x80102C06u);
static const SceInt32 kErrIoFailed     = static_cast<SceInt32>(0x80102C07u);

/* Platform bitmask values matching Sony's platform codec */
enum PlatformBit {
	PLATFORM_NONE   = 0,
	PLATFORM_PSVITA = 1,
	PLATFORM_PS4    = 2
};

/* Session type / privacy enums matching SiSession */
enum SessionType {
	SESSION_TYPE_NONE            = 0,
	SESSION_TYPE_OWNER_BIND      = 1,
	SESSION_TYPE_OWNER_MIGRATION = 2
};

enum SessionPrivacy {
	SESSION_PRIVACY_NONE    = 0,
	SESSION_PRIVACY_PUBLIC  = 1,
	SESSION_PRIVACY_PRIVATE = 2
};

/* Data source descriptor (12 bytes: memory buffer or file path) */
enum DataSourceType {
	DATA_SOURCE_MEMORY = 0,
	DATA_SOURCE_FILE   = 1
};

struct DataSource {
	SceInt32 type;
	const void *ptr;
	SceSize size;
};

/* --- Thread-safe intrusive reference-counted base --- */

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

protected:
	volatile SceInt32 m_refCount;
};

template <typename T>
class IntrusivePtr {
public:
	IntrusivePtr(T *p = NULL, bool addRef = true) : m_ptr(p)
	{
		if (m_ptr != NULL && addRef)
			m_ptr->AddRef();
	}

	IntrusivePtr(const IntrusivePtr &rhs) : m_ptr(rhs.m_ptr)
	{
		if (m_ptr != NULL)
			m_ptr->AddRef();
	}

	template <typename U>
	IntrusivePtr(const IntrusivePtr<U> &rhs) : m_ptr(rhs.Get())
	{
		if (m_ptr != NULL)
			m_ptr->AddRef();
	}

	~IntrusivePtr()
	{
		if (m_ptr != NULL)
			m_ptr->Release();
	}

	IntrusivePtr &operator=(const IntrusivePtr &rhs)
	{
		if (m_ptr != rhs.m_ptr) {
			T *old = m_ptr;
			m_ptr = rhs.m_ptr;
			if (m_ptr != NULL)
				m_ptr->AddRef();
			if (old != NULL)
				old->Release();
		}
		return *this;
	}

	IntrusivePtr &operator=(T *p)
	{
		if (m_ptr != p) {
			T *old = m_ptr;
			m_ptr = p;
			if (m_ptr != NULL)
				m_ptr->AddRef();
			if (old != NULL)
				old->Release();
		}
		return *this;
	}

	T *Get() const { return m_ptr; }
	T *operator->() const { return m_ptr; }
	T &operator*() const { return *m_ptr; }
	bool operator==(const IntrusivePtr &rhs) const { return m_ptr == rhs.m_ptr; }
	bool operator!=(const IntrusivePtr &rhs) const { return m_ptr != rhs.m_ptr; }

	void Reset(T *p = NULL)
	{
		*this = p;
	}

private:
	T *m_ptr;
};

/* --- Kernel synchronization wrappers (0x81035c4a..0x81035fdc) --- */

class SyncBase {
public:
	virtual ~SyncBase() {}
	virtual SceInt32 Lock(SceUInt32 *timeout = NULL) = 0;
	virtual SceInt32 TryLock() = 0;
	virtual SceInt32 Unlock() = 0;
};

class LwMutex : public SyncBase {
public:
	LwMutex();
	virtual ~LwMutex();

	SceInt32 Create(const char *name);
	SceInt32 Destroy();
	virtual SceInt32 Lock(SceUInt32 *timeout = NULL);
	virtual SceInt32 TryLock();
	virtual SceInt32 Unlock();

private:
	bool m_created;
	SceKernelLwMutexWork m_work;
};

class Sema : public SyncBase {
public:
	Sema();
	virtual ~Sema();

	SceInt32 Create(const char *name, SceInt32 initCount, SceInt32 maxCount);
	SceInt32 Destroy();
	virtual SceInt32 Lock(SceUInt32 *timeout = NULL);
	virtual SceInt32 TryLock();
	virtual SceInt32 Unlock();

private:
	bool m_created;
	SceUID m_uid;
};

class ScopedLock {
public:
	explicit ScopedLock(SyncBase *sync);
	~ScopedLock();

private:
	SyncBase *m_sync;
};

/* --- Low-level file & text helpers (0x810358d0..0x81035c4a, 0x8103f000..0x8103f140) --- */

void *CoreAlloc(SceSize size);
void CoreFree(void *ptr);

paf::string FormatString(const char *fmt, ...);
SceInt32 FormatStringV(paf::string &out, const char *fmt, ...);
SceInt32 FormatWStringV(paf::wstring &out, const wchar_t *fmt, ...);
bool GetFileSizePath(const paf::string &path, SceSize *outSize);
bool CheckMessagesDbCorrupt();
paf::string Utf16ToUtf8(const paf::wstring &src);
paf::wstring Utf8ToUtf16(const paf::string &src);
SceUInt64 GetCurrentTickUs();

class IoFile {
public:
	IoFile();
	virtual ~IoFile()
	{
		if (m_fd >= 0) {
			sceIoClose(m_fd);
			m_fd = -1;
		}
	}

	SceInt32 Open(const char *path, SceInt32 mode);
	virtual SceSSize Read(void *buf, SceSize size);
	virtual SceSSize Write(const void *buf, SceSize size);
	virtual SceOff Seek(SceInt32 offset, SceInt32 whence);
	virtual SceOff Tell();

private:
	SceInt32 m_reserved;
	SceUID m_fd;
};

/* --- Data model interfaces & implementations (0x8103c504..0x8103ea9c) --- */

class ISiNpTitleDetail {
public:
	virtual ~ISiNpTitleDetail() {}
	virtual const char *GetNpTitleId() const = 0;
	virtual const char *GetNpTitleName() const = 0;
	virtual const char *GetNpTitleIconUrl() const = 0;
	virtual const char *GetNpCommunicationId() const = 0;
	virtual const char *GetContentId() const = 0;
};

class SiNpTitleDetail : public ISiNpTitleDetail, public RefObj {
public:
	SiNpTitleDetail();
	virtual ~SiNpTitleDetail();

	virtual const char *GetNpTitleId() const { return m_npTitleId.c_str(); }
	virtual const char *GetNpTitleName() const { return m_npTitleName.c_str(); }
	virtual const char *GetNpTitleIconUrl() const { return m_npTitleIconUrl.c_str(); }
	virtual const char *GetNpCommunicationId() const { return m_npCommunicationId.c_str(); }
	virtual const char *GetContentId() const { return m_contentId.c_str(); }

	void SetNpTitleId(const char *str, SceSize len);
	void SetNpTitleName(const char *str, SceSize len);
	void SetNpTitleIconUrl(const char *str, SceSize len);
	void SetNpCommunicationId(const char *str, SceSize len);
	void SetContentId(const char *str, SceSize len);

	paf::string m_npTitleId;
	paf::string m_npTitleName;
	paf::string m_npTitleIconUrl;
	paf::string m_npCommunicationId;
	paf::string m_contentId;
};

class SiMember : public RefObj {
public:
	SiMember();
	virtual ~SiMember();

	const char *GetOnlineId() const;
	SceInt32 GetPlatform() const;
	void SetOnlineId(const char *str, SceSize len);
	void SetPlatformString(const char *str, SceSize len);

	paf::string m_onlineId;
	SceInt32 m_platform;
};

class SiSessionSummary : public RefObj {
public:
	SiSessionSummary();
	virtual ~SiSessionSummary();

	virtual const char *GetNpTitleType() const { return m_npTitleType.c_str(); }
	virtual SceInt32 GetPlatform() const { return m_platform; }
	virtual const char *GetSessionId() const { return m_sessionId.c_str(); }
	virtual ISiNpTitleDetail *GetNpTitleDetail() const { return m_npTitleDetail.Get(); }

	void SetNpTitleType(const char *str, SceSize len);
	void SetPlatformString(const char *str, SceSize len);
	void SetSessionId(const char *str, SceSize len);
	void SetNpTitleDetail(SiNpTitleDetail *detail);

	paf::string m_npTitleType;
	SceInt32 m_platform;
	paf::string m_sessionId;
	IntrusivePtr<SiNpTitleDetail> m_npTitleDetail;
};

class SiSession : public RefObj {
public:
	SiSession();
	virtual ~SiSession();

	virtual const char *GetSessionId() const { return m_sessionId.c_str(); }
	virtual const char *GetNpTitleType() const { return m_npTitleType.c_str(); }
	virtual SceInt32 GetSessionType() const { return m_sessionType; }
	virtual SceInt32 GetSessionPrivacy() const { return m_sessionPrivacy; }
	virtual SceUInt32 GetSessionMaxUser() const { return m_sessionMaxUser; }
	virtual const wchar_t *GetSessionName() const { return m_sessionName.c_str(); }
	virtual const wchar_t *GetSessionStatus() const { return m_sessionStatus.c_str(); }
	virtual SceUInt64 GetSessionCreateTick() const { return m_sessionCreateTick; }
	virtual const char *GetCreatorOnlineId() const { return m_creatorOnlineId.c_str(); }
	virtual SceSize GetAvailablePlatformCount() const { return m_availablePlatforms.size(); }
	virtual SceInt32 GetAvailablePlatform(SceSize idx) const { return m_availablePlatforms[idx]; }
	virtual SceUInt32 GetPlatformMask() const { return m_platformMask; }
	virtual ISiNpTitleDetail *GetNpTitleDetail() const { return m_npTitleDetail.Get(); }
	virtual SceSize GetMemberCount() const { return m_members.size(); }
	virtual const char *GetMemberOnlineId(SceSize idx) const;
	virtual SceInt32 GetMemberPlatform(SceSize idx) const;
	virtual bool GetSessionLockFlag() const { return m_sessionLockFlag; }

	void SetSessionId(const char *str, SceSize len);
	void SetNpTitleType(const char *str, SceSize len);
	void SetSessionTypeString(const char *str, SceSize len);
	void SetSessionPrivacyString(const char *str, SceSize len);
	void SetSessionMaxUserString(const char *str, SceSize len);
	void SetSessionNameUtf8(const char *str);
	void SetSessionStatusUtf8(const char *str);
	void SetSessionCreateTimeMs(const char *str, SceSize len);
	void SetCreatorOnlineId(const char *str, SceSize len);
	void AddAvailablePlatform(const char *str, SceSize len);
	void SetSessionLockFlagString(const char *str, SceSize len);
	void SetNpTitleDetail(SiNpTitleDetail *detail);
	void AddMember(SiMember *member);

	paf::string m_sessionId;
	paf::string m_npTitleType;
	SceInt32 m_sessionType;
	SceInt32 m_sessionPrivacy;
	SceUInt32 m_sessionMaxUser;
	paf::wstring m_sessionName;
	paf::wstring m_sessionStatus;
	SceUInt64 m_sessionCreateTick;
	paf::string m_creatorOnlineId;
	paf::vector<SceInt32> m_availablePlatforms;
	SceUInt32 m_platformMask;
	bool m_sessionLockFlag;
	IntrusivePtr<SiNpTitleDetail> m_npTitleDetail;
	paf::vector<IntrusivePtr<SiMember> > m_members;
};

class SiInvitation : public RefObj {
public:
	SiInvitation();
	virtual ~SiInvitation();

	virtual const char *GetInvitationId() const { return m_invitationId.c_str(); }
	virtual bool IsSeen() const { return m_seenFlag; }
	virtual bool IsUsed() const { return m_usedFlag; }
	virtual const char *GetSessionId() const { return m_sessionId.c_str(); }
	virtual const wchar_t *GetSubject() const { return m_subject.c_str(); }
	virtual SceUInt64 GetReceivedDateTick() const { return m_receivedDateTick; }
	virtual SceUInt64 GetUpdateDateTick() const { return m_updateDateTick; }
	virtual bool IsInvalid() const { return m_invalidFlag; }
	virtual const wchar_t *GetMessage() const { return m_message.c_str(); }
	virtual SceSize GetAvailablePlatformCount() const { return m_availablePlatforms.size(); }
	virtual SceInt32 GetAvailablePlatform(SceSize idx) const { return m_availablePlatforms[idx]; }
	virtual SceUInt32 GetPlatformMask() const { return m_platformMask; }
	virtual const char *GetFromOnlineId() const { return m_fromOnlineId.c_str(); }
	virtual SiSession *GetSession() const { return m_session.Get(); }
	virtual ISiNpTitleDetail *GetNpTitleDetail() const { return m_npTitleDetail.Get(); }
	virtual SceUInt64 GetExpiredDateTick() const { return m_expiredDateTick; }
	virtual bool HasIndexIcon() const { return m_hasIndexIcon; }
	virtual SceInt32 GetPostType() const { return m_postType; }

	void SetInvitationId(const char *str, SceSize len);
	void SetSeenFlagString(const char *str, SceSize len);
	void SetUsedFlagString(const char *str, SceSize len);
	void SetSessionId(const char *str, SceSize len);
	void SetSubjectUtf8(const char *str);
	void SetReceivedDateIso(const char *str, SceSize len);
	void SetUpdateDateIso(const char *str, SceSize len);
	void SetInvalidFlagString(const char *str, SceSize len);
	void SetMessageUtf8(const char *str);
	void AddAvailablePlatform(const char *str, SceSize len);
	void SetFromOnlineId(const char *str, SceSize len);
	void SetSession(SiSession *session);
	void SetNpTitleDetail(SiNpTitleDetail *detail);
	void SetExpiredDateIso(const char *str, SceSize len);
	void SetHasIndexIconString(const char *str, SceSize len);
	void SetPostTypeString(const char *str, SceSize len);

	paf::string m_invitationId;
	bool m_seenFlag;
	bool m_usedFlag;
	paf::string m_sessionId;
	paf::wstring m_subject;
	SceUInt64 m_receivedDateTick;
	SceUInt64 m_updateDateTick;
	bool m_invalidFlag;
	paf::wstring m_message;
	paf::vector<SceInt32> m_availablePlatforms;
	paf::string m_fromOnlineId;
	SceUInt64 m_expiredDateTick;
	bool m_hasIndexIcon;
	SceInt32 m_postType;
	SceUInt32 m_platformMask;
	IntrusivePtr<SiSession> m_session;
	IntrusivePtr<SiNpTitleDetail> m_npTitleDetail;
};

/* --- Parameter interfaces for WebAPI requests --- */

class ISiCreateSessionParam {
public:
	virtual ~ISiCreateSessionParam() {}
	virtual SceInt32 GetSessionType() const = 0;
	virtual SceInt32 GetSessionPrivacy() const = 0;
	virtual SceUInt32 GetSessionMaxUser() const = 0;
	virtual const char *GetSessionName() const = 0;
	virtual SceSize GetLocalizedSessionNameCount() const = 0;
	virtual SceInt32 GetLocalizedSessionNameLang(SceSize idx) const = 0;
	virtual const char *GetLocalizedSessionName(SceSize idx) const = 0;
	virtual const char *GetSessionStatus() const = 0;
	virtual SceSize GetLocalizedSessionStatusCount() const = 0;
	virtual SceInt32 GetLocalizedSessionStatusLang(SceSize idx) const = 0;
	virtual const char *GetLocalizedSessionStatus(SceSize idx) const = 0;
	virtual SceSize GetAvailablePlatformCount() const = 0;
	virtual SceInt32 GetAvailablePlatform(SceSize idx) const = 0;
	virtual bool GetSessionLockFlag() const = 0;
	virtual const DataSource *GetSessionImage() const = 0;
	virtual const DataSource *GetSessionData() const = 0;
	virtual const DataSource *GetChangeableSessionData() const = 0;
};

class ISiUpdateSessionParam {
public:
	virtual ~ISiUpdateSessionParam() {}
	virtual const char *GetSessionName() const = 0;
	virtual SceSize GetLocalizedSessionNameCount() const = 0;
	virtual SceInt32 GetLocalizedSessionNameLang(SceSize idx) const = 0;
	virtual const char *GetLocalizedSessionName(SceSize idx) const = 0;
	virtual const char *GetSessionStatus() const = 0;
	virtual SceSize GetLocalizedSessionStatusCount() const = 0;
	virtual SceInt32 GetLocalizedSessionStatusLang(SceSize idx) const = 0;
	virtual const char *GetLocalizedSessionStatus(SceSize idx) const = 0;
	virtual bool HasSessionLockFlag() const = 0;
	virtual bool GetSessionLockFlag() const = 0;
};

class ISiSendInvitationParam {
public:
	virtual ~ISiSendInvitationParam() {}
	virtual SceSize GetRecipientCount() const = 0;
	virtual const char *GetRecipient(SceSize idx) const = 0;
	virtual const char *GetMessage() const = 0;
	virtual const DataSource *GetInvitationData() const = 0;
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
	SI_REQ_CREATE_SESSION        = 0,
	SI_REQ_UPDATE_SESSION        = 1,
	SI_REQ_DELETE_SESSION        = 2,
	SI_REQ_JOIN_SESSION          = 3,
	SI_REQ_LEAVE_SESSION         = 4,
	SI_REQ_SESSION_LIST          = 5,
	SI_REQ_SESSION_INFO          = 6,
	SI_REQ_SESSION_DATA          = 7,
	SI_REQ_SESSION_IMAGE         = 8,
	SI_REQ_CHANGEABLE_DATA       = 9,
	SI_REQ_UPLOAD_SESSION_IMAGE  = 10,
	SI_REQ_UPLOAD_CHANGEABLE     = 11,
	SI_REQ_SEND_INVITATION       = 12,
	SI_REQ_UPDATE_INVITATION     = 13,
	SI_REQ_DELETE_INVITATION     = 14,
	SI_REQ_LAST_INVITATION_ID    = 15,
	SI_REQ_INVITATION_LIST       = 16,
	SI_REQ_INVITATION_DETAIL     = 17,
	SI_REQ_INVITATION_DATA       = 18,
	SI_REQ_INDEX_ICON            = 19,
	SI_REQ_PUSH                  = 20
};

struct SiCallbackEvent {
	SceInt32 reqId;
	SceInt32 kind;
	SceInt32 result;
	void *argA;
	void *argB;
};

typedef void (*SiCoreCallback)(const SiCallbackEvent *ev, void *userData);

/* --- Abstract core interface (25-slot vtable matching 0x8105a584 / 0x8105a5f0) --- */

class ISiCore {
public:
	virtual ~ISiCore() {}
	virtual SceInt32 Initialize(SceInt32 libCtxId, const SiWebApiOps *ops,
				    SiCoreCallback cb, void *userData) = 0;
	virtual SceInt32 Terminate() = 0;
	virtual void AbortRequest(SceInt32 reqId) = 0;
	virtual SceInt32 RequestCreateSession(const ISiCreateSessionParam *param) = 0;
	virtual SceInt32 RequestUpdateSession(const char *sessionId,
					      const ISiUpdateSessionParam *param) = 0;
	virtual SceInt32 RequestDeleteSession(const char *sessionId) = 0;
	virtual SceInt32 RequestJoinSession(const char *sessionId) = 0;
	virtual SceInt32 RequestLeaveSession(const char *sessionId, const char *onlineId) = 0;
	virtual SceInt32 RequestSessionList(SceUInt32 fieldsMask) = 0;
	virtual SceInt32 RequestSessionInfo(const char *sessionId, SceUInt32 fieldsMask) = 0;
	virtual SceInt32 RequestSessionData(const char *sessionId, const DataSource *dest) = 0;
	virtual SceInt32 RequestSessionImage(const char *sessionId, const DataSource *dest) = 0;
	virtual SceInt32 RequestChangeableSessionData(const char *sessionId,
						      const DataSource *dest) = 0;
	virtual SceInt32 RequestUploadSessionImage(const char *sessionId,
						   const DataSource *src) = 0;
	virtual SceInt32 RequestUploadChangeableSessionData(const char *sessionId,
							    const DataSource *src) = 0;
	virtual SceInt32 RequestSendInvitation(const char *sessionId,
					       const ISiSendInvitationParam *param,
					       bool forward) = 0;
	virtual SceInt32 RequestUpdateInvitationFlag(const char *invitationId,
						     SceUInt32 flagMask) = 0;
	virtual SceInt32 RequestDeleteInvitation(const char *invitationId) = 0;
	virtual SceInt32 RequestLastInvitationId() = 0;
	virtual SceInt32 RequestInvitationList(SceUInt32 fieldsMask, SceUInt64 sinceUpdateTick,
					       SceInt32 seenFilter) = 0;
	virtual SceInt32 RequestInvitationDetail(const char *invitationId,
						 SceUInt32 fieldsMask) = 0;
	virtual SceInt32 RequestInvitationData(const char *invitationId,
					       const DataSource *dest) = 0;
	virtual SceInt32 RequestIndexIcon(const char *invitationId,
					  const DataSource *dest) = 0;
};

SceInt32 CreateSiCore(ISiCore **outCore);
SceInt32 DestroySiCore(ISiCore **core);

/* Streaming JSON parser & utilities */
const char *GetNpLanguageString(SceInt32 langId);
const char *GetNpSystemLanguage();
void GenerateMultipartBoundary(paf::string &outBoundary);
void UnescapeJsonRange(const char *begin, const char *end, paf::string &out);

} /* namespace si_core */

PAF_VECTOR_NOINLINE_PUSH_BACK(si_core::IntrusivePtr<si_core::SiMember>, paf::allocator<si_core::IntrusivePtr<si_core::SiMember> >)

#endif /* INVITATION_IMPL_SI_CORE_H */
