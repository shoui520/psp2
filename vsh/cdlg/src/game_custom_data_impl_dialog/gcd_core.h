/*
 * SceNpGameCustomDataDlgImpl (vs0:sys/external/libcdlg_game_custom_data_impl.suprx):
 * Core WebAPI client (SceGcdCoreImpl), sync primitives, data models, and IO/JSON helpers.
 */
#ifndef GCD_IMPL_GCD_CORE_H
#define GCD_IMPL_GCD_CORE_H

#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <kernel/threadmgr.h>
#include <np/np_common.h>
#include <np/np_webapi.h>
#include <std/list>
#include <std/string>
#include <std/vector>
#include <common/shared_ptr.h>
#include <file/file.h>
#include <thread/thread.h>

namespace gcd_core {

/* Core error codes (Sony 0x80109001..0x80109007) */
static const SceInt32 kErrStreamItem   = (SceInt32)0x80109001u;
static const SceInt32 kErrAlreadyInit  = (SceInt32)0x80109002u;
static const SceInt32 kErrNotInit      = (SceInt32)0x80109003u;
static const SceInt32 kErrInvalidArg   = (SceInt32)0x80109004u;
static const SceInt32 kErrRequestBusy  = (SceInt32)0x80109005u;
static const SceInt32 kErrOutOfMemory  = (SceInt32)0x80109006u;
static const SceInt32 kErrIoFailed     = (SceInt32)0x80109007u;

/* --- Thread-safe intrusive reference-counted base --- */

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

protected:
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

/* --- Sync primitives (0x810303e2..0x81030738) --- */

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
	void Destroy();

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
	void Destroy();

	virtual SceInt32 Lock(SceUInt32 *timeout = NULL);
	virtual SceInt32 TryLock();
	virtual SceInt32 Unlock();

private:
	bool m_created;
	SceUID m_semaId;
};

class ScopedLock {
public:
	explicit ScopedLock(SyncBase *sync);
	~ScopedLock();

private:
	SyncBase *m_sync;
};

/* --- Low-level file & text helpers (0x810300a8..0x810303e0, 0x81036ab8..0x81036be0) --- */

void *CoreAlloc(SceSize size);
void CoreFree(void *ptr);

bool CheckMessagesDbCorrupt();
SceInt32 FormatStringV(paf::string &out, const char *fmt, ...);
SceInt32 GetFileSizePath(const char *path, SceOff *outSize);
SceInt32 ConvertUtf8ToUtf16(const char *src, SceSize srcLen, paf::wstring &out);
SceInt32 ConvertUtf16ToUtf8(const wchar_t *src, SceSize srcLen, paf::string &out);
SceInt64 GetCurrentTickUs();

class IoFile {
public:
	IoFile();
	~IoFile();

	SceInt32 Open(const char *path, SceInt32 mode);
	SceInt32 Close();
	SceInt32 Read(void *buf, SceSize size);
	SceInt32 Write(const void *buf, SceSize size);

private:
	SceUID m_fd;
};

/* --- Data model classes (0x81034700..0x810365a0) --- */

struct LocalizedString {
	paf::string language;
	paf::string value;
};

class GcdGameDataDetail {
public:
	GcdGameDataDetail();
	virtual ~GcdGameDataDetail();

	virtual const paf::string &GetDataName() const { return m_dataName; }
	virtual const paf::string &GetDataDescription() const { return m_dataDescription; }
	virtual const paf::string &GetExpiredDate() const { return m_expiredDate; }
	virtual const paf::string &GetDataUrl() const { return m_dataUrl; }
	virtual const paf::vector<paf::string> &GetAvailablePlatforms() const { return m_availablePlatforms; }
	virtual bool HasThumbnail() const { return m_hasThumbnail; }
	virtual bool HasData() const { return m_hasData; }
	virtual bool IsExpired() const { return m_expired; }
	virtual SceInt64 GetExpiredDateTick() const { return m_expiredDateTick; }

	paf::string m_dataName;
	paf::string m_dataDescription;
	paf::string m_expiredDate;
	paf::string m_dataUrl;
	paf::vector<paf::string> m_availablePlatforms;
	bool m_hasThumbnail;
	bool m_hasData;
	bool m_expired;
	SceInt64 m_expiredDateTick;
};

class GcdNpTitleDetail {
public:
	GcdNpTitleDetail();
	virtual ~GcdNpTitleDetail();

	virtual const paf::string &GetNpTitleId() const { return m_npTitleId; }
	virtual const paf::string &GetNpTitleName() const { return m_npTitleName; }
	virtual const paf::string &GetNpTitleIconUrl() const { return m_npTitleIconUrl; }
	virtual const paf::string &GetNpCommunicationId() const { return m_npCommunicationId; }
	virtual const paf::string &GetContentId() const { return m_contentId; }
	virtual const paf::string &GetStoreUrl() const { return m_storeUrl; }

	paf::string m_npTitleId;
	paf::string m_npTitleName;
	paf::string m_npTitleIconUrl;
	paf::string m_npCommunicationId;
	paf::string m_contentId;
	paf::string m_storeUrl;
};

class GcdAttachmentDetail {
public:
	GcdAttachmentDetail();
	virtual ~GcdAttachmentDetail();

	virtual const paf::string &GetType() const { return m_type; }
	virtual const paf::string &GetUrl() const { return m_url; }

	paf::string m_type;
	paf::string m_url;
};

class GcdItem : public RefObj {
public:
	GcdItem();
	virtual ~GcdItem();

	virtual const paf::string &GetItemId() const { return m_itemId; }
	virtual const paf::string &GetFromOnlineId() const { return m_fromOnlineId; }
	virtual const paf::vector<paf::string> &GetToOnlineIds() const { return m_toOnlineIds; }
	virtual bool IsTransferredFromPs3() const { return m_transferredFromPs3; }
	virtual bool IsSeen() const { return m_seenFlag; }
	virtual bool IsDataUsed() const { return m_dataUsedFlag; }
	virtual const paf::string &GetMessageSubject() const { return m_messageSubject; }
	virtual const paf::string &GetReceivedDate() const { return m_receivedDate; }
	virtual SceInt64 GetReceivedDateTick() const { return m_receivedDateTick; }
	virtual const paf::string &GetPostType() const { return m_postType; }
	virtual const paf::string &GetSentMessageId() const { return m_sentMessageId; }
	virtual const paf::vector<paf::string> &GetContentKeys() const { return m_contentKeys; }
	virtual const paf::string &GetMessage() const { return m_message; }
	virtual const GcdGameDataDetail &GetGameDataDetail() const { return m_gameDataDetail; }
	virtual const GcdNpTitleDetail &GetNpTitleDetail() const { return m_npTitleDetail; }
	virtual const GcdAttachmentDetail &GetAttachmentDetail() const { return m_attachmentDetail; }

	paf::string m_itemId;
	paf::string m_fromOnlineId;
	paf::vector<paf::string> m_toOnlineIds;
	bool m_transferredFromPs3;
	bool m_seenFlag;
	bool m_dataUsedFlag;
	paf::string m_messageSubject;
	paf::string m_receivedDate;
	SceInt64 m_receivedDateTick;
	paf::string m_postType;
	paf::string m_sentMessageId;
	paf::vector<paf::string> m_contentKeys;
	paf::string m_message;
	GcdGameDataDetail m_gameDataDetail;
	GcdNpTitleDetail m_npTitleDetail;
	GcdAttachmentDetail m_attachmentDetail;
};

/* --- Send parameter interface (21-slot vtable matching 0x8104cbc8 / 0x8104cc24) --- */

class IGcdSendParam {
public:
	virtual ~IGcdSendParam() {}

	virtual const paf::vector<paf::string> &GetRecipients() const = 0;
	virtual const paf::string &GetMessage() const = 0;
	virtual const paf::string &GetDataName() const = 0;
	virtual const paf::vector<LocalizedString> &GetLocalizedDataNames() const = 0;
	virtual const paf::string &GetDataDescription() const = 0;
	virtual const paf::vector<LocalizedString> &GetLocalizedDataDescriptions() const = 0;
	virtual const paf::string &GetDataUrl() const = 0;
	virtual bool GetWithItemId() const = 0;
	virtual bool IsUrlMode() const = 0;
	virtual SceInt32 GetExpireMinutes() const = 0;
	virtual const paf::vector<paf::string> &GetAvailablePlatforms() const = 0;
	virtual const void *GetThumbnail() const = 0;
	virtual SceSize GetThumbnailSize() const = 0;
	virtual const void *GetData() const = 0;
	virtual SceSize GetDataSize() const = 0;
	virtual bool IsForward() const = 0;
	virtual const paf::string &GetNpTitleId() const = 0;
	virtual const paf::string &GetNpCommunicationId() const = 0;
	virtual const paf::string &GetContentId() const = 0;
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
	GCD_REQ_UPDATE     = 3,
	GCD_REQ_INDEX_ICON = 4,
	GCD_REQ_THUMBNAIL  = 5,
	GCD_REQ_DELETE     = 6,
	GCD_REQ_GAME_DATA  = 7,
	GCD_REQ_PUSH       = 8
};

struct GcdCallbackEvent {
	SceInt32 reqId;
	SceInt32 kind;
	SceInt32 result;
	GcdItem *item;
	paf::common::SharedPtr<paf::File> *file;
};

typedef void (*GcdCoreCallback)(const GcdCallbackEvent *ev, void *userData);

/* --- Abstract core interface & SceGcdCoreImpl --- */

class IGcdCore {
public:
	virtual ~IGcdCore() {}
	virtual SceInt32 Initialize(SceInt32 libCtxId, const GcdWebApiOps *ops,
				    GcdCoreCallback cb, void *userData) = 0;
	virtual SceInt32 Terminate() = 0;
	virtual SceInt32 AbortAll() = 0;
	virtual SceInt32 RequestList(const char *npCommId, SceInt32 offset, SceInt32 limit) = 0;
	virtual SceInt32 RequestSend(const IGcdSendParam *param, bool withToken) = 0;
	virtual SceInt32 RequestDetail(const char *itemId, SceUInt32 fieldsMask) = 0;
	virtual SceInt32 RequestUpdateFlag(const char *itemId, SceUInt32 flagsMask) = 0;
	virtual SceInt32 RequestDelete(const char *itemId) = 0;
	virtual SceInt32 RequestIndexIcon(const char *itemId) = 0;
	virtual SceInt32 RequestThumbnail(const char *itemId) = 0;
	virtual SceInt32 RequestGameData(const char *itemId) = 0;
	virtual SceInt32 GetSendProgress(SceSize *outSent, SceSize *outTotal) = 0;
};

SceInt32 CreateGcdCore(IGcdCore **outCore, SceInt32 threadPrio, SceSize stackSize);
void DestroyGcdCore(IGcdCore **core);

/* Streaming JSON parser & utilities */
const char *GetNpSystemLanguage();
void GenerateMultipartBoundary(paf::string &outBoundary);
void EscapeJsonString(const char *src, SceSize len, paf::string &out);
void UnescapeJsonString(const char *src, SceSize len, paf::string &out);

} /* namespace gcd_core */

#endif /* GCD_IMPL_GCD_CORE_H */
