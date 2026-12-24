/*
 * SceNpGameCustomDataDlgImpl (vs0:sys/external/libcdlg_game_custom_data_impl.suprx):
 * Core WebAPI client (SceGcdCoreImpl), sync primitives, data models, and IO/JSON helpers.
 */
#ifndef GCD_IMPL_GCD_CORE_H
#define GCD_IMPL_GCD_CORE_H

#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <sce_atomic.h>
#include <kernel/threadmgr.h>
#include <np/np_common.h>
#include <np/np_webapi.h>
#include <std/list>
#include <std/string>
#include <std/vector>
#include <common/shared_ptr.h>
#include <file/file.h>
#include <thread/thread.h>
#include "vsh/cdlg/src/psn_mail_dialog/src/msg_api/msg_api_sync.h"
#include "vsh/cdlg/src/psn_mail_dialog/src/msg_api/msg_api_util.h"

namespace gcd_core {

/* Core error codes (Sony 0x80109001..0x80109007) */
static const SceInt32 kErrStreamItem   = (SceInt32)0x80109001u;
static const SceInt32 kErrAlreadyInit  = (SceInt32)0x80109002u;
static const SceInt32 kErrInvalidArg   = (SceInt32)0x80109003u;
static const SceInt32 kErrOutOfMemory  = (SceInt32)0x80109004u;
static const SceInt32 kErrCanceled     = (SceInt32)0x80109005u;
static const SceInt32 kErrTooLarge     = (SceInt32)0x80109006u;
static const SceInt32 kErrIoFailed     = (SceInt32)0x80109007u;

/* Platform bitmask values matching Sony's platform codec */
enum PlatformBit {
	PLATFORM_NONE   = 0,
	PLATFORM_PSVITA = 1,
	PLATFORM_PS4    = 2,
	PLATFORM_PS3    = 4
};

/* Attachment type enum matching GcdAttachmentDetail::GetType / IGcdSendParam */
enum AttachmentType {
	ATTACH_TYPE_NONE      = 0,
	ATTACH_TYPE_GAME_DATA = 1,
	ATTACH_TYPE_URL       = 2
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

#ifdef GCD_CORE_PLUGIN
/* the dialog's module has one such class, the library's */
using msg_api::RefObj;
#else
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
#endif

template <typename T>
class IntrusivePtr {
public:
	IntrusivePtr() : m_ptr(NULL) {}

	explicit IntrusivePtr(T *p) : m_ptr(p)
	{
		if (m_ptr != NULL)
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
		return *this = rhs.m_ptr;
	}

	IntrusivePtr &operator=(T *p)
	{
		if (p != NULL)
			p->AddRef();
		T *old = m_ptr;
		m_ptr = p;
		if (old != NULL)
			old->Release();
		return *this;
	}

	void Reset(T *p = NULL)
	{
		*this = p;
	}

	T *Get() const { return m_ptr; }
	T *operator->() const { return m_ptr; }
	T &operator*() const { return *m_ptr; }
	bool operator==(const IntrusivePtr &rhs) const { return m_ptr == rhs.m_ptr; }
	bool operator!=(const IntrusivePtr &rhs) const { return m_ptr != rhs.m_ptr; }
	bool operator==(T *p) const { return m_ptr == p; }
	bool operator!=(T *p) const { return m_ptr != p; }

private:
	T *m_ptr;
};

/* The application's message library also serves this core. */
using msg_api::ScopedLock;
using msg_api::Mutex;
using msg_api::Semaphore;

/* --- Data model interfaces & implementations (0x81034748..0x8103654c) --- */

class IGcdGameDataDetail {
public:
	virtual ~IGcdGameDataDetail() {}
	virtual const wchar_t *GetDataName() const = 0;
	virtual const wchar_t *GetDataDescription() const = 0;
	virtual SceUInt64 GetExpiredDateTick() const = 0;
	virtual SceSize GetAvailablePlatformCount() const = 0;
	virtual SceInt32 GetAvailablePlatform(SceSize idx) const = 0;
	virtual SceUInt32 GetPlatformMask() const = 0;
};

class GcdGameDataDetail : public IGcdGameDataDetail, public RefObj {
public:
	GcdGameDataDetail();
	virtual ~GcdGameDataDetail();

	virtual const wchar_t *GetDataName() const { return m_dataName.c_str(); }
	virtual const wchar_t *GetDataDescription() const { return m_dataDescription.c_str(); }
	virtual SceUInt64 GetExpiredDateTick() const { return m_expiredDateTick; }
	virtual SceSize GetAvailablePlatformCount() const { return m_availablePlatforms.size(); }
	virtual SceInt32 GetAvailablePlatform(SceSize idx) const { return m_availablePlatforms[idx]; }
	virtual SceUInt32 GetPlatformMask() const { return m_platformMask; }

	void SetDataNameUtf8(const char *str);
	void SetDataDescriptionUtf8(const char *str);
	void SetExpiredDateIso(const char *str, SceSize len);
	void AddAvailablePlatform(const char *str, SceSize len);

	paf::wstring m_dataName;
	paf::wstring m_dataDescription;
	SceUInt64 m_expiredDateTick;
	paf::vector<PlatformBit> m_availablePlatforms;
	SceUInt32 m_platformMask;
};

class IGcdNpTitleDetail {
public:
	virtual ~IGcdNpTitleDetail() {}
	virtual const char *GetNpTitleId() const = 0;
	virtual const char *GetNpTitleName() const = 0;
	virtual const char *GetNpTitleIconUrl() const = 0;
	virtual const char *GetNpCommunicationId() const = 0;
	virtual const char *GetContentId() const = 0;
};

class GcdNpTitleDetail : public IGcdNpTitleDetail, public RefObj {
public:
	GcdNpTitleDetail();
	virtual ~GcdNpTitleDetail();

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

class IGcdAttachmentDetail {
public:
	virtual ~IGcdAttachmentDetail() {}
	virtual SceInt32 GetType() const = 0;
	virtual const char *GetUrl() const = 0;
};

class GcdAttachmentDetail : public IGcdAttachmentDetail, public RefObj {
public:
	GcdAttachmentDetail();
	virtual ~GcdAttachmentDetail();

	virtual SceInt32 GetType() const { return m_type; }
	virtual const char *GetUrl() const { return m_url.c_str(); }

	void SetTypeString(const char *str, SceSize len);
	void SetUrl(const char *str, SceSize len);

	SceInt32 m_type;
	paf::string m_url;
};

class GcdItem : public RefObj {
public:
	GcdItem();
	virtual ~GcdItem();

	virtual const char *GetItemId() const { return m_itemId.c_str(); }
	virtual const char *GetFromOnlineId() const { return m_fromOnlineId.c_str(); }
	virtual SceSize GetToOnlineIdCount() const { return m_toOnlineIds.size(); }
	virtual const char *GetToOnlineId(SceSize idx) const { return m_toOnlineIds[idx].c_str(); }
	virtual bool IsTransferredFromPs3() const { return m_transferredFromPs3; }
	virtual bool IsSeen() const { return m_seenFlag; }
	virtual bool IsDataUsed() const { return m_dataUsedFlag; }
	virtual const wchar_t *GetListSubject() const { return m_listSubject.c_str(); }
	virtual const wchar_t *GetMessageSubject() const { return m_messageSubject.c_str(); }
	virtual SceUInt64 GetReceivedDateTick() const { return m_receivedDateTick; }
	virtual const char *GetSentMessageId() const { return m_sentMessageId.c_str(); }
	virtual bool HasGameDataBinary() const { return m_hasGameDataBinary; }
	virtual bool HasThumbnail() const { return m_hasThumbnail; }
	virtual bool HasIndexIcon() const { return m_hasIndexIcon; }
	virtual const wchar_t *GetMessage() const { return m_message.c_str(); }
	virtual SceInt32 GetPostType() const { return m_postType; }
	virtual GcdGameDataDetail *GetGameDataDetail() const { return m_gameDataDetail.Get(); }
	virtual GcdNpTitleDetail *GetNpTitleDetail() const { return m_npTitleDetail.Get(); }
	virtual GcdAttachmentDetail *GetAttachmentDetail() const { return m_attachmentDetail.Get(); }

	void SetItemId(const char *str, SceSize len);
	void SetFromOnlineId(const char *str, SceSize len);
	void AddToOnlineId(const char *str, SceSize len);
	void SetTransferredFromPs3(const char *str, SceSize len);
	void SetSeenFlag(const char *str, SceSize len);
	void SetDataUsedFlag(const char *str, SceSize len);
	void SetListSubjectUtf8(const char *str);
	void SetMessageSubjectUtf8(const char *str);
	void SetReceivedDateIso(const char *str, SceSize len);
	void SetSentMessageId(const char *str, SceSize len);
	__attribute__((noinline)) void MarkHasGameDataBinary() { m_hasGameDataBinary = true; }
	__attribute__((noinline)) void MarkHasThumbnail() { m_hasThumbnail = true; }
	__attribute__((noinline)) void MarkHasIndexIcon() { m_hasIndexIcon = true; }
	void SetMessageUtf8(const char *str);
	void SetPostTypeString(const char *str, SceSize len);
	void SetGameDataDetail(GcdGameDataDetail *detail);
	void SetNpTitleDetail(GcdNpTitleDetail *detail);
	void SetAttachmentDetail(GcdAttachmentDetail *detail);

	paf::string m_itemId;
	paf::string m_fromOnlineId;
	paf::vector<paf::string> m_toOnlineIds;
	bool m_transferredFromPs3;
	bool m_seenFlag;
	bool m_dataUsedFlag;
	paf::wstring m_listSubject;
	paf::wstring m_messageSubject;
	SceUInt64 m_receivedDateTick;
	paf::string m_sentMessageId;
	bool m_hasGameDataBinary;
	bool m_hasThumbnail;
	bool m_hasIndexIcon;
	paf::wstring m_message;
	SceInt32 m_postType;
	IntrusivePtr<GcdGameDataDetail> m_gameDataDetail;
	IntrusivePtr<GcdNpTitleDetail> m_npTitleDetail;
	IntrusivePtr<GcdAttachmentDetail> m_attachmentDetail;
};

/* --- Send parameter interface (21-slot vtable matching 0x8104cbc8 / 0x8104cc2c) --- */

class IGcdSendParam {
public:
	virtual ~IGcdSendParam() {}

	virtual SceSize GetRecipientCount() const = 0;
	virtual const char *GetRecipient(SceSize idx) const = 0;
	virtual const char *GetMessage() const = 0;
	virtual const char *GetDataName() const = 0;
	virtual const char *GetDataDescription() const = 0;
	virtual SceSize GetLocalizedDataNameCount() const = 0;
	virtual SceInt32 GetLocalizedDataNameLang(SceSize idx) const = 0;
	virtual const char *GetLocalizedDataName(SceSize idx) const = 0;
	virtual SceSize GetLocalizedDataDescCount() const = 0;
	virtual SceInt32 GetLocalizedDataDescLang(SceSize idx) const = 0;
	virtual const char *GetLocalizedDataDesc(SceSize idx) const = 0;
	virtual SceInt32 GetExpireMinutes() const = 0;
	virtual SceSize GetAvailablePlatformCount() const = 0;
	virtual SceInt32 GetAvailablePlatform(SceSize idx) const = 0;
	virtual SceInt32 GetAttachmentType() const = 0;
	virtual bool GetWithItemId() const = 0;
	virtual const DataSource *GetDataSource() const = 0;
	virtual const DataSource *GetThumbnailSource() const = 0;
	virtual SceInt32 GetThumbnailFormat() const = 0;
};

/* --- WebAPI callback table & notification payload --- */

struct GcdWebApiOps {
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

enum GcdReqKind {
	GCD_REQ_LIST       = 0,
	GCD_REQ_SEND       = 1,
	GCD_REQ_DETAIL     = 2,
	GCD_REQ_GAME_DATA  = 3,
	GCD_REQ_THUMBNAIL  = 4,
	GCD_REQ_INDEX_ICON = 5,
	GCD_REQ_UPDATE     = 6,
	GCD_REQ_DELETE     = 7,
	GCD_REQ_PUSH       = 8
};

struct GcdCallbackEvent {
	SceInt32 reqId;
	SceInt32 kind;
	SceInt32 result;
	union {
		void *argA;
		SceUInt32 progress;		/* in percent */
		SceInt32 imageType;
	};
	union {
		void *argB;
		SceSize textLength;
	};
};

enum GcdReqFlag {
	GCD_REQ_FLAG_PROGRESS = 1,	/* report the upload's progress */
	GCD_REQ_FLAG_STREAM   = 2	/* hand the response over as a file */
};

typedef void (*GcdCoreCallback)(const GcdCallbackEvent *ev, void *userData);

/* --- Abstract core interface & SceGcdCoreImpl (0x8104f08c) --- */

class IGcdCore {
public:
	virtual ~IGcdCore() {}
	virtual SceInt32 Initialize(SceInt32 libCtxId, const GcdWebApiOps *ops,
				    GcdCoreCallback cb, void *userData) = 0;
	virtual SceInt32 Terminate() = 0;
	virtual void AbortRequest(SceInt32 reqId) = 0;
	virtual SceInt32 RequestList(SceInt32 limit, SceInt32 offset, SceUInt32 fieldsMask) = 0;
	virtual SceInt32 RequestSend(const IGcdSendParam *param, bool forward) = 0;
	virtual SceInt32 RequestDetail(const char *itemId, SceUInt32 fieldsMask) = 0;
	virtual SceInt32 RequestGameData(const char *itemId, const DataSource *dest) = 0;
	virtual SceInt32 RequestThumbnail(const char *itemId, const DataSource *dest) = 0;
	virtual SceInt32 RequestIndexIcon(const char *itemId, const DataSource *dest) = 0;
	virtual SceInt32 RequestUpdateFlag(const char *itemId, SceInt32 flagKind) = 0;
	virtual SceInt32 RequestDelete(const char *itemId) = 0;
};

SceInt32 CreateGcdCore(IGcdCore **outCore, SceInt32 threadPrio, SceSize stackSize);
SceInt32 DestroyGcdCore(IGcdCore **core);

} /* namespace gcd_core */

#endif /* GCD_IMPL_GCD_CORE_H */
