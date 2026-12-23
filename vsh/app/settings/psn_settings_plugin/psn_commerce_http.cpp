/*
 * SceSettings psn_settings_plugin — Commerce2, HttpXml, HTTP job client,
 * NetCtl callback, and signin_plugin launcher (0x8106ec4c..0x81072026 CEX).
 */
#include "psn_settings_internal.h"
#include <file/httpfile.h>
#include <buffer/buffer.h>
#include <inputdevice/pad.h>
#include <inputdevice/touchscreen.h>

namespace psn_http_detail {
struct PsnCommerce2Ctx;
struct PsnHttpXmlCtx;
}
using psn_http_detail::PsnCommerce2Ctx;
using psn_http_detail::PsnHttpXmlCtx;

namespace {

static const SceInt32 kPsnErrNotInit     = static_cast<SceInt32>(0x80AF0001u);
static const SceInt32 kPsnErrBusy        = static_cast<SceInt32>(0x80AF0021u);
static const SceInt32 kPsnErrNoMem       = static_cast<SceInt32>(0x80AF0022u);
static const SceInt32 kPsnErrAuthFailed  = static_cast<SceInt32>(0x80AF0080u);
static const SceInt32 kPsnErrServerFlags = static_cast<SceInt32>(0x80550F93u);

static PsnCommerce2Ctx *s_commerce2Ctx = NULL;
static PsnHttpXmlCtx *s_httpXmlCtx = NULL;
static bool s_netCtlRegistered = false;
static SceInt32 s_netCtlCid = -1;
static SceInt32 s_netCtlInitResult = 0;
static SceInt32 s_busyDialogId = -1;

/* ---- Commerce2 async job engine (0x8106f070..0x8106f724) ---- */

class Commerce2JobItem : public paf::job::JobItem {
public:
	Commerce2JobItem(PsnCommerce2Request *req, PsnCommerce2Callback *cb)
		: paf::job::JobItem("Commerce2JobItem", NULL),
		  m_req(req), m_cb(cb)
	{
		if (m_req != NULL)
			++m_req->m_refCount;
		if (m_cb != NULL)
			++m_cb->m_refCount;
	}

	virtual ~Commerce2JobItem()
	{
		if (m_cb != NULL) {
			if (m_cb->m_refCount == 1)
				delete m_cb;
			else
				--m_cb->m_refCount;
		}
		if (m_req != NULL) {
			if (m_req->m_refCount == 1)
				delete m_req;
			else
				--m_req->m_refCount;
		}
	}

	virtual SceInt32 Run();
	virtual void Finish(SceInt32 result);

	PsnCommerce2Request *m_req;
	PsnCommerce2Callback *m_cb;
};

} // anonymous namespace

namespace psn_http_detail {

struct PsnCommerce2Ctx {
	SceUInt32 ctxId;
	SceUInt32 reqId;
	SceInt32 state;
	paf::common::SharedPtr<paf::job::JobItem> activeJob;
	paf::thread::Semaphore sema;
	void *recvBuf;
	SceSize recvSize;
	SceUInt32 errorFlags;

	PsnCommerce2Ctx()
		: ctxId(0), reqId(0), state(1),
		  sema("SceVshSettingsPsnCommerce2JobSema", 1, 1, 0),
		  recvSize(0)
	{
		if (sceNpCommerce2Init() >= 0)
			recvBuf = sce_paf_malloc(0x10000u);
	}

	~PsnCommerce2Ctx()
	{
		sema.Acquire();
		sce_paf_free(recvBuf);
		recvBuf = NULL;
		sceNpCommerce2Term();
	}

	void enqueue(PsnCommerce2Request *req, PsnCommerce2Callback *cb)
	{
		if (state != 1) {
			if (req != NULL)
				delete req;
			if (cb != NULL) {
				SceInt32 err = (state == 3) ? -1023 : kPsnErrBusy;
				cb->onCommerce2Complete(err, req, NULL, 0);
				delete cb;
			}
			return;
		}

		state = 2;
		recvSize = 0;
		activeJob = paf::common::SharedPtr<paf::job::JobItem>(
			static_cast<paf::job::JobItem *>(new Commerce2JobItem(req, cb)));
		if (activeJob.get() != NULL) {
			paf::job::JobQueue::default_queue->Enqueue(activeJob);
			sema.Acquire();
		} else {
			state = 1;
		}
	}

	SceInt32 executeRequest(PsnCommerce2Request *req)
	{
		SceSize gotSize = 0;
		SceInt32 ret = 0;
		if (ctxId == 0) {
			SceUInt32 newCtx = 0;
			ret = SceNpCommerce2_AA090F5E(2, &newCtx);
			if (ret >= 0) {
				ret = SceNpCommerce2_8ECAE666(newCtx, 6);
				if (ret >= 0)
					ctxId = newCtx;
			}
		}
		if (ret >= 0) {
			ret = req->m_createFn(ctxId, &reqId);
			if (ret >= 0) {
				ret = req->send(reqId);
				if (ret >= 0)
					ret = req->m_recvFn(reqId, recvBuf, 0x10000u, &gotSize);
			}
		}
		if (reqId != 0) {
			sceNpCommerce2DestroyReq(reqId);
			reqId = 0;
		}
		recvSize = gotSize;
		return ret;
	}

	void parseServerErrorFlags()
	{
		struct ErrorResult {
			SceUInt8 pad[0x5C];
			SceUInt32 count;
		};
		struct ErrorItem {
			SceUInt8 pad[0x5C];
			SceUInt32 kind;
			SceUInt32 code;
		};
		ErrorResult res;
		ErrorItem item;
		errorFlags = 0;
		SceNpCommerce2_8F24F115(&res, recvBuf, recvSize);
		for (SceUInt32 i = 0; i < res.count; ++i) {
			if (SceNpCommerce2_1B0B5798(&res, i, &item) >= 0 && item.kind == 15) {
				switch (item.code) {
				case 0x23:
					errorFlags |= 0x100u;
					break;
				case 0x24:
					errorFlags |= 0x200u;
					break;
				case 0x27:
					errorFlags |= 0x002u;
					break;
				case 0x28:
					errorFlags |= 0x008u;
					break;
				case 0x2B:
					errorFlags |= 0x004u;
					break;
				case 0x2C:
					errorFlags |= 0x010u;
					break;
				case 0x75:
					errorFlags |= 0x400u;
					break;
				default:
					break;
				}
			}
		}
	}

	void finishRequest(SceInt32 result, PsnCommerce2Request *req, PsnCommerce2Callback *cb)
	{
		if (state == 0 && ctxId != 0) {
			SceNpCommerce2_1EC16D19(ctxId);
			ctxId = 0;
		}
		if (state != 3)
			state = 1;
		if (result == kPsnErrServerFlags)
			parseServerErrorFlags();

		paf::common::SharedPtr<paf::job::JobItem> hold = activeJob;
		activeJob.reset();
		sema.Release();
		if (cb != NULL)
			cb->onCommerce2Complete(result, req, recvBuf, recvSize);
	}
};

} // namespace psn_http_detail

namespace {

SceInt32 Commerce2JobItem::Run()
{
	if (s_commerce2Ctx != NULL)
		return s_commerce2Ctx->executeRequest(m_req);
	return kPsnErrNotInit;
}

void Commerce2JobItem::Finish(SceInt32 result)
{
	if (IsCanceled())
		result = -1023;
	if (s_commerce2Ctx != NULL) {
		s_commerce2Ctx->finishRequest(result, m_req, m_cb);
		return;
	}
	if (m_cb != NULL)
		m_cb->onCommerce2Complete(kPsnErrNotInit, m_req, NULL, 0);
}

/* ---- PAF HttpFile job client (0x8106fa50..0x81070870) ---- */

class PsnHttpJobItem : public paf::job::JobItem {
public:
	PsnHttpJobItem(PsnHttpClient *owner, const char *url, SceInt32 flags, PsnHttpCallback *cb)
		: paf::job::JobItem("ScePSNSettingsHttp", NULL),
		  m_owner(owner),
		  m_alloc(owner->m_alloc),
		  m_url(url),
		  m_flags(flags),
		  m_cb(cb)
	{
	}

	virtual ~PsnHttpJobItem()
	{
		if (m_cb != NULL) {
			delete m_cb;
			m_cb = NULL;
		}
	}

	virtual void Cancel();
	SceInt32 readChunked();
	SceInt32 readFixed(SceSize size);
	SceInt32 executeHttp();
	virtual SceInt32 Run();
	virtual void Finish(SceInt32 result);
	virtual void notifyCallback(SceInt32 result);

	PsnHttpClient *m_owner;
	paf::memory::HeapAllocator *m_alloc;
	paf::string m_url;
	SceInt32 m_flags;
	PsnHttpCallback *m_cb;
	paf::common::SharedPtr<paf::HttpFile> m_httpFile;
	paf::common::SharedPtr<paf::Buffer> m_buffer;
};

void PsnHttpJobItem::Cancel()
{
	if (m_httpFile.get() != NULL)
		m_httpFile->Abort();
	paf::job::JobItem::Cancel();
}

SceInt32 PsnHttpJobItem::readChunked()
{
	SceSize totalSize = 0;
	paf::vector<paf::common::SharedPtr<paf::Buffer> > chunks;
	for (;;) {
		paf::common::SharedPtr<paf::Buffer> chunk =
			paf::HeapAllocBuffer::Allocate(0x4000u, m_alloc);
		if (chunk.get() == NULL)
			return kPsnErrNoMem;
		SceInt32 rd = m_httpFile->Read(chunk->GetAddr(), 0x4000u);
		if (rd < 0)
			return rd;
		if (rd == 0)
			break;
		chunks.push_back(chunk);
		totalSize += static_cast<SceSize>(rd);
	}

	SceSize allocSize = (m_flags == 0) ? (totalSize + 1u) : totalSize;
	m_buffer = paf::HeapAllocBuffer::Allocate(allocSize, m_alloc);
	if (m_buffer.get() == NULL)
		return kPsnErrNoMem;

	char *dst = static_cast<char *>(m_buffer->GetAddr());
	SceSize remain = totalSize;
	for (paf::vector<paf::common::SharedPtr<paf::Buffer> >::iterator it = chunks.begin();
	     it != chunks.end(); ++it) {
		SceSize copyLen = (remain > 0x4000u) ? 0x4000u : remain;
		sce_paf_memcpy(dst, (*it)->GetAddr(), copyLen);
		dst += copyLen;
		remain -= copyLen;
	}
	return 0;
}

SceInt32 PsnHttpJobItem::readFixed(SceSize size)
{
	SceSize allocSize = (m_flags == 0) ? (size + 1u) : size;
	m_buffer = paf::HeapAllocBuffer::Allocate(allocSize, m_alloc);
	if (m_buffer.get() == NULL)
		return kPsnErrNoMem;
	SceInt32 rd = m_httpFile->Read(m_buffer->GetAddr(), size);
	return (rd >= 0) ? 0 : rd;
}

SceInt32 PsnHttpJobItem::executeHttp()
{
	SceInt32 ret = 0;
	{
		paf::HttpFile::OpenArg arg;
		arg.ParseUrl(m_url.c_str());
		arg.user = "r246";
		arg.passwd = "GPoEfbda";
		arg.https_flag = 37;

		m_httpFile = paf::common::SharedPtr<paf::HttpFile>(new paf::HttpFile());
		ret = m_httpFile->Open(&arg);
		if (ret >= 0) {
			SceInt64 fileSize = m_httpFile->GetFileSize();
			if (fileSize >= 0 && static_cast<SceUInt64>(fileSize) >= 0xFFFFFFFFULL) {
				ret = kPsnErrNoMem;
			} else {
				if (fileSize >= 0)
					ret = readFixed(static_cast<SceSize>(fileSize));
				else
					ret = readChunked();
				if (ret >= 0 && m_flags == 0) {
					char *buf = static_cast<char *>(m_buffer->GetAddr());
					buf[m_buffer->GetSize() - 1] = '\0';
				}
			}
		}
	}

	if (m_httpFile.get() != NULL) {
		m_httpFile->Close();
		m_httpFile.reset();
	}
	if (ret < 0)
		m_buffer.reset();
	return ret;
}

SceInt32 PsnHttpJobItem::Run()
{
	if (IsCanceled())
		return -1023;
	return executeHttp();
}

void PsnHttpJobItem::Finish(SceInt32 result)
{
	if (IsCanceled())
		result = -1023;
	for (paf::list<paf::common::SharedPtr<paf::job::JobItem> >::iterator it =
		     m_owner->m_jobs.begin();
	     it != m_owner->m_jobs.end(); ++it) {
		if (it->get() == this) {
			m_owner->m_jobs.erase(it);
			break;
		}
	}
	notifyCallback(result);
}

void PsnHttpJobItem::notifyCallback(SceInt32 result)
{
	PsnHttpCallback *cb = m_cb;
	if (cb != NULL) {
		m_cb = NULL;
		const void *data = m_buffer.get() ? m_buffer->GetAddr() : NULL;
		SceSize size = m_buffer.get() ? m_buffer->GetSize() : 0;
		cb->onHttpComplete(result, data, size);
		delete cb;
	}
}

/* ---- HttpXml async job engine (0x81070872..0x81071410) ---- */

class HttpXmlJobItem : public paf::job::JobItem {
public:
	HttpXmlJobItem(PsnHttpXmlRequest *req, PsnHttpXmlCallback *cb)
		: paf::job::JobItem("HttpXmlJobItem", NULL),
		  m_req(req), m_cb(cb)
	{
	}

	virtual ~HttpXmlJobItem()
	{
		if (m_req != NULL) {
			delete m_req;
			m_req = NULL;
		}
		if (m_cb != NULL) {
			delete m_cb;
			m_cb = NULL;
		}
	}

	virtual SceInt32 Run();
	virtual void Finish(SceInt32 result);

	PsnHttpXmlRequest *m_req;
	PsnHttpXmlCallback *m_cb;
};

} // anonymous namespace

namespace psn_http_detail {

struct PsnHttpXmlCtx {
	SceInt32 state;
	bool authReady;
	void *ticketBuf;
	SceSize ticketSize;
	void *extraBuf;
	SceNpId npId;
	SceInt32 activeReqId;
	SceUInt32 reserved;
	SceUInt8 infoBuf[0x1C8];
	paf::common::SharedPtr<paf::job::JobItem> activeJob;
	paf::thread::Semaphore sema;
	SceUInt32 tailReserved;

	PsnHttpXmlCtx()
		: state(3), authReady(false), ticketBuf(NULL), extraBuf(NULL),
		  sema("SceVshSettingsPsnHttpxmlJobSema", 1, 1, 0)
	{
	}

	~PsnHttpXmlCtx()
	{
		sema.Acquire();
		delete[] static_cast<char *>(extraBuf);
		extraBuf = NULL;
		delete[] static_cast<char *>(ticketBuf);
		ticketBuf = NULL;
	}

	void enqueue(PsnHttpXmlRequest *req, PsnHttpXmlCallback *cb)
	{
		if (state != 1) {
			if (req != NULL)
				delete req;
			if (cb != NULL) {
				SceInt32 err = (state == 3) ? -1023 : kPsnErrBusy;
				cb->onHttpXmlComplete(err, NULL);
				delete cb;
			}
			return;
		}

		state = 2;
		activeJob = paf::common::SharedPtr<paf::job::JobItem>(
			static_cast<paf::job::JobItem *>(new HttpXmlJobItem(req, cb)));
		if (activeJob.get() != NULL) {
			paf::job::JobQueue::default_queue->Enqueue(activeJob);
			sema.Acquire();
		} else {
			state = 1;
		}
	}

	SceInt32 ensureAuth()
	{
		if (authReady)
			return 0;
		SceInt32 ctx = SceNpManager_8D7981D4();
		if (ctx == -1)
			return kPsnErrAuthFailed;

		SceInt32 ret = SceNpManager_82DA7CFD(ctx, &npId);
		if (ret == 0) {
			ret = SceNpManager_7CE94530(ctx, NULL, &ticketSize);
			if (ret == 0) {
				delete[] static_cast<char *>(ticketBuf);
				ticketBuf = new char[ticketSize];
				ret = SceNpManager_7CE94530(ctx, ticketBuf, &ticketSize);
				if (ret == 0) {
					SceUInt8 tmpInfo[0x1C8];
					SceUInt8 tmpExtra[0x20];
					ret = SceNpManager_2FE3625C(ctx, tmpInfo, tmpExtra);
					if (ret == 0)
						sce_paf_memcpy(infoBuf, tmpInfo, sizeof(infoBuf));
				}
			}
		}
		SceNpManager_80036A44(ctx);
		if (ret == 0)
			authReady = true;
		return ret;
	}

	void finishRequest(SceInt32 result, PsnHttpXmlRequest *req, PsnHttpXmlCallback *cb)
	{
		if (state == 0)
			authReady = false;
		if (state != 3)
			state = 1;

		paf::common::SharedPtr<paf::job::JobItem> hold = activeJob;
		activeJob.reset();
		sema.Release();
		if (cb != NULL)
			cb->onHttpXmlComplete(result, req);
	}
};

} // namespace psn_http_detail

namespace {

SceInt32 HttpXmlJobItem::Run()
{
	PsnHttpXmlCtx *ctx = s_httpXmlCtx;
	SceInt32 ret = kPsnErrNotInit;
	if (ctx != NULL) {
		ret = ctx->ensureAuth();
		if (ret == 0) {
			SceInt32 reqId = SceNpManager_21F1D18E();
			ret = reqId;
			if (reqId >= 0) {
				ctx->activeReqId = reqId;
				ret = m_req->execute(reqId);
			}
		}
		if (ctx->activeReqId > 0) {
			SceInt32 termRet = SceNpManager_A3E472B8(ctx->activeReqId);
			if (ret >= 0)
				ret = termRet;
			ctx->activeReqId = 0;
		}
	}
	return ret;
}

void HttpXmlJobItem::Finish(SceInt32 result)
{
	if (IsCanceled())
		result = -1023;
	if (s_httpXmlCtx != NULL) {
		s_httpXmlCtx->finishRequest(result, m_req, m_cb);
		return;
	}
	if (m_cb != NULL)
		m_cb->onHttpXmlComplete(kPsnErrNotInit, NULL);
}

/* ---- Concrete HttpXml request types (0x81070c5a..0x8107140f) ---- */

class GetAvatarCategoriesRequest : public PsnHttpXmlRequest {
public:
	explicit GetAvatarCategoriesRequest(SceInt32 param)
		: PsnHttpXmlRequest("GetAvatarCategories"),
		  m_param(param), m_count(0), m_data(NULL) {}
	virtual ~GetAvatarCategoriesRequest()
	{
		delete[] static_cast<char *>(m_data);
	}
	virtual SceInt32 execute(SceInt32 reqId)
	{
		struct AvatarCategoryRaw {
			SceUInt8 data[412];
		};
		SceUInt32 total = 0;
		SceUInt32 got = 0;
		AvatarCategoryRaw *probe = new AvatarCategoryRaw;
		SceInt32 ret = SceNpManager_6D13F55F(reqId, m_param, 1, probe, 1, &total);
		if (ret < 0)
			ret = SceNpManager_A5F0BD9C(reqId, m_param, 1, probe, 1, &total);
		delete probe;
		if (ret >= 0) {
			char *buf = new char[412 * total];
			ret = SceNpManager_6D13F55F(reqId, m_param, 1, buf, total, &got);
			if (ret >= 0 || (ret = SceNpManager_A5F0BD9C(reqId, m_param, 1, buf, total, &got)) >= 0) {
				m_count = total;
				m_data = buf;
			} else {
				delete[] buf;
			}
		}
		return ret;
	}

	SceInt32 m_param;
	SceUInt32 m_count;
	void *m_data;
	SceUInt32 m_reserved;
};

class GetAvatarListRequest : public PsnHttpXmlRequest {
public:
	GetAvatarListRequest(SceInt32 catId, SceInt32 locale, SceInt32 startIndex,
			     SceUInt32 maxCount, SceInt32 authReqId, SceInt32 entitlementId)
		: PsnHttpXmlRequest("GetAvatarList"),
		  m_authReqId(authReqId), m_entitlementId(entitlementId), m_catId(catId),
		  m_locale(locale), m_startIndex(startIndex), m_maxCount(maxCount),
		  m_ids(NULL), m_urls(NULL), m_outCount(0), m_outHasMore(0) {}
	virtual ~GetAvatarListRequest()
	{
		delete[] m_ids;
		delete[] m_urls;
	}
	virtual SceInt32 execute(SceInt32 reqId)
	{
		m_ids = new SceInt32[m_maxCount];
		m_urls = new char[m_maxCount * 128];
		if (m_entitlementId != 0)
			return SceNpManager_557D5CC1(reqId, m_authReqId, m_entitlementId, &m_catId,
						     m_locale, m_startIndex + 1, m_ids, m_urls, 0,
						     m_maxCount, &m_outCount, &m_outHasMore);
		return SceNpManager_D6C54CC2(reqId, &m_catId, m_locale, m_startIndex + 1, m_ids,
					     m_urls, m_maxCount, &m_outCount);
	}

	SceInt32 m_authReqId;
	SceInt32 m_entitlementId;
	SceInt32 m_catId;
	SceInt32 m_locale;
	SceInt32 m_startIndex;
	SceUInt32 m_maxCount;
	SceInt32 *m_ids;
	char *m_urls;
	SceUInt32 m_outCount;
	SceInt32 m_outHasMore;
};

class GetPanelCategoriesRequest : public PsnHttpXmlRequest {
public:
	explicit GetPanelCategoriesRequest(SceInt32 locale)
		: PsnHttpXmlRequest("GetPanelCategories"),
		  m_locale(locale), m_count(0), m_data(NULL) {}
	virtual ~GetPanelCategoriesRequest()
	{
		delete[] static_cast<char *>(m_data);
	}
	virtual SceInt32 execute(SceInt32 reqId)
	{
		SceUInt32 total = 0;
		SceUInt32 got = 0;
		char *probe = new char[412];
		SceInt32 ret = SceNpManager_89E693FB(reqId, m_locale, 1, probe, 1, &total);
		delete[] probe;
		if (ret >= 0) {
			char *buf = new char[412 * total];
			ret = SceNpManager_89E693FB(reqId, m_locale, 1, buf, total, &got);
			if (ret >= 0) {
				m_count = total;
				m_data = buf;
			} else {
				delete[] buf;
			}
		}
		return ret;
	}

	SceInt32 m_locale;
	SceUInt32 m_count;
	void *m_data;
	SceUInt32 m_reserved;
};

class GetPanelListRequest : public PsnHttpXmlRequest {
public:
	GetPanelListRequest(SceInt32 catId, SceInt32 locale, SceInt32 startIndex, SceUInt32 maxCount)
		: PsnHttpXmlRequest("GetPanelList"),
		  m_catId(catId), m_locale(locale), m_startIndex(startIndex), m_maxCount(maxCount),
		  m_ids(NULL), m_urls(NULL), m_colors(NULL), m_outCount(0) {}
	virtual ~GetPanelListRequest()
	{
		delete[] m_ids;
		delete[] m_urls;
		delete[] m_colors;
	}
	virtual SceInt32 execute(SceInt32 reqId)
	{
		m_ids = new SceInt32[m_maxCount];
		m_urls = new char[m_maxCount * 128];
		m_colors = new SceUInt32[m_maxCount];
		SceInt32 ret = SceNpManager_28DED5D1(reqId, &m_catId, m_locale, m_startIndex + 1,
						     m_ids, m_colors, m_urls, m_maxCount,
						     &m_outCount);
		if (ret >= 0)
			m_maxCount = static_cast<SceUInt32>(ret);
		return ret;
	}

	SceInt32 m_catId;
	SceInt32 m_locale;
	SceInt32 m_startIndex;
	SceUInt32 m_maxCount;
	SceInt32 *m_ids;
	char *m_urls;
	SceUInt32 *m_colors;
	SceUInt32 m_outCount;
};

class GetProfileRequest : public PsnHttpXmlRequest {
public:
	explicit GetProfileRequest(SceInt32 flags)
		: PsnHttpXmlRequest("GetProfile"), m_flags(flags) {}
	virtual ~GetProfileRequest() {}
	virtual SceInt32 execute(SceInt32 reqId)
	{
		if (s_httpXmlCtx != NULL)
			return SceNpManager_FF0D6501(reqId, &s_httpXmlCtx->npId, m_flags, m_profile);
		return 0;
	}

	SceInt32 m_flags;
	SceUInt32 m_reserved;
	SceUInt8 m_profile[456];
};

class UpdateProfileRequest : public PsnHttpXmlRequest {
public:
	UpdateProfileRequest(const char *aboutMe, const SceInt32 *langIds, const char *statusMsg,
			     const SceInt32 *avatarId, const void *panelColor,
			     SceInt32 platformType, const SceInt32 *panelId)
		: PsnHttpXmlRequest("UpdateProfile"),
		  m_aboutMePtr(NULL), m_langIdsPtr(NULL), m_statusMsgPtr(NULL),
		  m_avatarIdPtr(NULL), m_panelColorPtr(NULL), m_panelIdPtr(NULL),
		  m_platformType(platformType)
	{
		if (aboutMe != NULL) {
			sce_paf_memcpy(m_aboutMeBuf, aboutMe, 52);
			m_aboutMePtr = m_aboutMeBuf;
		}
		if (langIds != NULL) {
			for (int i = 0; i < 4; ++i)
				m_langIdsBuf[i] = langIds[i];
			m_langIdsPtr = m_langIdsBuf;
		}
		if (statusMsg != NULL) {
			sce_paf_memcpy(m_statusMsgBuf, statusMsg, 64);
			m_statusMsgPtr = m_statusMsgBuf;
		}
		if (avatarId != NULL) {
			m_avatarIdVal = *avatarId;
			m_avatarIdPtr = &m_avatarIdVal;
		}
		if (panelColor != NULL) {
			sce_paf_memcpy(m_panelColorBuf, panelColor, 8);
			m_panelColorPtr = m_panelColorBuf;
		}
		if (panelId != NULL) {
			m_panelIdVal = *panelId;
			m_panelIdPtr = &m_panelIdVal;
		}
	}
	virtual ~UpdateProfileRequest() {}
	virtual SceInt32 execute(SceInt32 reqId)
	{
		if (s_httpXmlCtx == NULL)
			return 0;
		SceUInt32 outFlagA = 0, outFlagB = 0, outFlagC = 0;
		return SceNpManager_2BB7D844(reqId, m_aboutMePtr, m_langIdsPtr, m_statusMsgPtr,
					     m_avatarIdPtr, m_panelColorPtr, m_platformType,
					     m_panelIdPtr, 0, 0, m_outProfile, &outFlagA,
					     &outFlagB, &outFlagC, s_httpXmlCtx->ticketBuf,
					     s_httpXmlCtx->ticketSize);
	}

	const char *m_aboutMePtr;
	const SceInt32 *m_langIdsPtr;
	const char *m_statusMsgPtr;
	const SceInt32 *m_avatarIdPtr;
	const void *m_panelColorPtr;
	const SceInt32 *m_panelIdPtr;
	char m_aboutMeBuf[52];
	SceInt32 m_langIdsBuf[4];
	char m_statusMsgBuf[64];
	SceInt32 m_avatarIdVal;
	SceUInt8 m_panelColorBuf[8];
	SceInt32 m_platformType;
	SceInt32 m_panelIdVal;
	SceUInt8 m_outProfile[456];
};

class SetAvatarRequest : public PsnHttpXmlRequest {
public:
	SetAvatarRequest(SceInt32 avatarId, const char *url, SceInt32 platformType,
			 SceInt32 authReqId, SceInt32 entitlementId)
		: PsnHttpXmlRequest("SetAvatar"),
		  m_authReqId(authReqId), m_entitlementId(entitlementId), m_avatarId(avatarId),
		  m_platformType(platformType)
	{
		sce_paf_memset(m_url, 0, sizeof(m_url));
		sce_paf_strncpy(m_url, url, sizeof(m_url) - 1);
	}
	virtual ~SetAvatarRequest() {}
	virtual SceInt32 execute(SceInt32 reqId)
	{
		if (s_httpXmlCtx != NULL)
			return SceNpManager_D891AB9A(reqId, m_authReqId, m_entitlementId,
						     m_avatarId, m_platformType, m_url);
		return 0;
	}

	SceInt32 m_authReqId;
	SceInt32 m_entitlementId;
	SceInt32 m_avatarId;
	char m_url[128];
	SceInt32 m_platformType;
};

static void onNetCtlInetEvent(SceInt32 eventType, void *)
{
	SceInt32 state = 0;
	SceInt32 errCode = 0;
	if (sceNetCtlInetGetState(&state) >= 0 && eventType == 1)
		sceNetCtlInetGetResult(eventType, &errCode);
}

static void onSigninSetParam(paf::Plugin::InitParam2 *param)
{
	param->surface_pool_size = 0x40000;
	param->graphics_flag = 6;
}

static void onSigninLoaded(paf::Plugin *)
{
	paf::Plugin *p = paf::Plugin::Find("signin_plugin");
	if (p == NULL)
		return;
	struct SigninPluginIface {
		void *reserved;
		SceInt32 (*start)(void (*cb)(SceInt32, void *), void *user);
	};
	SigninPluginIface *iface = static_cast<SigninPluginIface *>(p->GetInterface(1));
	if (iface != NULL) {
		if (iface->start(psnOnSigninComplete, NULL) != 0)
			paf::Plugin::UnloadAsync("signin_plugin", NULL, 0);
	}
}

} /* anonymous namespace */

PsnHttpClient::PsnHttpClient(paf::memory::HeapAllocator *alloc, paf::job::JobQueue *queue)
	: m_alloc(alloc), m_queue(queue)
{
	if (m_queue == NULL)
		m_queue = paf::job::JobQueue::default_queue;
}

PsnHttpClient::~PsnHttpClient()
{
}

void PsnHttpClient::request(const char *url, SceInt32 flags, PsnHttpCallback *cb)
{
	paf::common::SharedPtr<paf::job::JobItem> job(
		static_cast<paf::job::JobItem *>(new PsnHttpJobItem(this, url, flags, cb)));
	m_jobs.push_back(job);
	m_queue->Enqueue(job);
}

void PsnHttpClient::cancelAll(void)
{
	for (paf::list<paf::common::SharedPtr<paf::job::JobItem> >::iterator it = m_jobs.begin();
	     it != m_jobs.end(); ++it) {
		(*it)->Cancel();
	}
}

void psnCommerce2Init(void)
{
	s_commerce2Ctx = new PsnCommerce2Ctx();
}

void psnCommerce2ResetState(void)
{
	if (s_commerce2Ctx != NULL && s_commerce2Ctx->state != 0)
		s_commerce2Ctx->state = 1;
}

void psnCommerce2Abort(void)
{
	PsnCommerce2Ctx *ctx = s_commerce2Ctx;
	if (ctx == NULL)
		return;
	if (ctx->state == 1 || ctx->state == 3)
		return;
	if (ctx->state == 2) {
		ctx->state = 0;
		ctx->activeJob->Cancel();
		if (ctx->reqId != 0)
			sceNpCommerce2AbortReq(ctx->reqId);
	} else {
		ctx->state = 3;
		if (ctx->ctxId != 0) {
			SceNpCommerce2_1EC16D19(ctx->ctxId);
			ctx->ctxId = 0;
		}
	}
}

void psnCommerce2Term(void)
{
	PsnCommerce2Ctx *ctx = s_commerce2Ctx;
	s_commerce2Ctx = NULL;
	delete ctx;
}

bool psnCommerce2IsBusy(void)
{
	return s_commerce2Ctx != NULL && s_commerce2Ctx->state == 2;
}

void psnCommerce2Enqueue(PsnCommerce2Request *req, PsnCommerce2Callback *cb)
{
	if (s_commerce2Ctx != NULL) {
		s_commerce2Ctx->enqueue(req, cb);
		return;
	}
	if (cb != NULL) {
		cb->onCommerce2Complete(kPsnErrNotInit, req, NULL, 0);
		delete cb;
	}
}

SceInt32 psnAccountManagerGetLastServerError(void)
{
	return (s_commerce2Ctx != NULL) ? static_cast<SceInt32>(s_commerce2Ctx->errorFlags) : 0;
}

SceInt32 psnCommerce2GetSessionInfo(void)
{
	if (s_commerce2Ctx == NULL)
		return 0;
	SceInt32 val = 0;
	if (SceNpCommerce2_71ADF5A6(s_commerce2Ctx->ctxId, &val) < 0)
		return 0;
	return val;
}

void psnHttpXmlInit(void)
{
	s_httpXmlCtx = new PsnHttpXmlCtx();
}

void psnHttpXmlResetState(void)
{
	if (s_httpXmlCtx != NULL && s_httpXmlCtx->state != 0)
		s_httpXmlCtx->state = 1;
}

void psnHttpXmlAbort(void)
{
	PsnHttpXmlCtx *ctx = s_httpXmlCtx;
	if (ctx == NULL)
		return;
	if (ctx->state == 1 || ctx->state == 3)
		return;
	if (ctx->state == 2) {
		ctx->state = 0;
		if (ctx->activeJob.get() != NULL)
			ctx->activeJob->Cancel();
		if (ctx->activeReqId != 0)
			SceNpManager_6EA27D2A(ctx->activeReqId);
	} else {
		ctx->state = 3;
		ctx->authReady = false;
	}
}

void psnHttpXmlTerm(void)
{
	PsnHttpXmlCtx *ctx = s_httpXmlCtx;
	s_httpXmlCtx = NULL;
	delete ctx;
}

bool psnHttpXmlIsBusy(void)
{
	return s_httpXmlCtx != NULL && s_httpXmlCtx->state == 2;
}

void psnHttpXmlEnqueue(PsnHttpXmlRequest *req, PsnHttpXmlCallback *cb)
{
	if (s_httpXmlCtx != NULL) {
		s_httpXmlCtx->enqueue(req, cb);
		return;
	}
	if (cb != NULL) {
		cb->onHttpXmlComplete(kPsnErrNotInit, req);
		delete cb;
	}
}

PsnHttpXmlRequest *psnHttpXmlCreateGetAvatarCategories(SceInt32 locale)
{
	return new GetAvatarCategoriesRequest(locale);
}

void psnHttpXmlGetCategoriesResult(PsnHttpXmlRequest *req, SceUInt32 *outCount, void **outData)
{
	GetAvatarCategoriesRequest *r = static_cast<GetAvatarCategoriesRequest *>(req);
	*outCount = r->m_count;
	*outData = r->m_data;
}

PsnHttpXmlRequest *psnHttpXmlCreateGetAvatarList(SceInt32 catId, SceInt32 locale,
						 SceInt32 startIndex, SceUInt32 maxCount,
						 SceInt32 authReqId, SceInt32 entitlementId)
{
	return new GetAvatarListRequest(catId, locale, startIndex, maxCount, authReqId,
					entitlementId);
}

void psnHttpXmlGetAvatarListResult(PsnHttpXmlRequest *req, SceInt32 *outCatId, SceInt32 *outStart,
				   void **outIds, void **outUrls, SceUInt32 *outMax,
				   SceUInt32 *outCount, SceInt32 *outHasMore)
{
	GetAvatarListRequest *r = static_cast<GetAvatarListRequest *>(req);
	*outCatId = r->m_catId;
	*outStart = r->m_startIndex;
	*outIds = r->m_ids;
	*outUrls = r->m_urls;
	*outMax = r->m_maxCount;
	*outCount = r->m_outCount;
	*outHasMore = r->m_outHasMore;
}

PsnHttpXmlRequest *psnHttpXmlCreateGetPanelCategories(SceInt32 locale)
{
	return new GetPanelCategoriesRequest(locale);
}

PsnHttpXmlRequest *psnHttpXmlCreateGetPanelList(SceInt32 catId, SceInt32 locale,
						SceInt32 startIndex, SceUInt32 maxCount)
{
	return new GetPanelListRequest(catId, locale, startIndex, maxCount);
}

void psnHttpXmlGetPanelListResult(PsnHttpXmlRequest *req, SceInt32 *outCatId, SceInt32 *outStart,
				  void **outIds, void **outUrls, void **outColors,
				  SceUInt32 *outMax, SceUInt32 *outCount)
{
	GetPanelListRequest *r = static_cast<GetPanelListRequest *>(req);
	*outCatId = r->m_catId;
	*outStart = r->m_startIndex;
	*outIds = r->m_ids;
	*outUrls = r->m_urls;
	*outColors = r->m_colors;
	*outMax = r->m_maxCount;
	*outCount = r->m_outCount;
}

PsnHttpXmlRequest *psnHttpXmlCreateGetProfile(SceInt32 flags)
{
	return new GetProfileRequest(flags);
}

void psnHttpXmlGetProfileResult(PsnHttpXmlRequest *req, void **outProfile)
{
	GetProfileRequest *r = static_cast<GetProfileRequest *>(req);
	*outProfile = r->m_profile;
}

PsnHttpXmlRequest *psnHttpXmlCreateUpdateProfile(const char *aboutMe, const SceInt32 *langIds,
						 const char *statusMsg, const SceInt32 *avatarId,
						 const void *panelColor, SceInt32 platformType,
						 const SceInt32 *panelId)
{
	return new UpdateProfileRequest(aboutMe, langIds, statusMsg, avatarId, panelColor,
					platformType, panelId);
}

void psnHttpXmlGetUpdateProfileResult(PsnHttpXmlRequest *req, void **outProfile)
{
	UpdateProfileRequest *r = static_cast<UpdateProfileRequest *>(req);
	*outProfile = r->m_outProfile;
}

PsnHttpXmlRequest *psnHttpXmlCreateSetAvatar(SceInt32 avatarId, const char *url,
					     SceInt32 platformType, SceInt32 authReqId,
					     SceInt32 entitlementId)
{
	return new SetAvatarRequest(avatarId, url, platformType, authReqId, entitlementId);
}

void psnHttpXmlGetSetAvatarResult(PsnHttpXmlRequest *req, SceInt32 *outAvatarId,
				  const char **outUrl)
{
	SetAvatarRequest *r = static_cast<SetAvatarRequest *>(req);
	*outAvatarId = r->m_avatarId;
	*outUrl = r->m_url;
}

void psnNetCtlInit(void)
{
	SceInt32 ret = sceNetCtlInetRegisterCallback(onNetCtlInetEvent, NULL, &s_netCtlCid);
	if (ret < 0) {
		if (s_netCtlRegistered) {
			sceNetCtlInetUnregisterCallback(s_netCtlCid);
			s_netCtlRegistered = false;
		}
	} else {
		s_netCtlRegistered = true;
		ret = 0;
	}
	s_netCtlInitResult = ret;
}

void psnNetCtlTerm(void)
{
	if (s_netCtlRegistered) {
		sceNetCtlInetUnregisterCallback(s_netCtlCid);
		s_netCtlRegistered = false;
	}
}

SceInt32 psnNetCtlGetInitResult(void)
{
	return s_netCtlInitResult;
}

void psnCloseBusyDialog(void)
{
	if (s_busyDialogId >= 0) {
		SceCommonGuiDialog_BC311DC0(s_busyDialogId);
		s_busyDialogId = -1;
	}
}

void psnLaunchSigninPlugin(void (*notifyCb)(SceInt32, void *))
{
	paf::Plugin::InitParam param;
	param.name = "signin_plugin";
	param.resource_file = "vs0:data/external/cdlg/signin_plugin.rco";
	param.caller_name = "psn_settings_plugin";
	param.init_func = nc_dlg::SigninPluginInit;
	param.start_func = nc_dlg::SigninPluginStart;
	param.stop_func = nc_dlg::SigninPluginStop;
	param.exit_func = nc_dlg::SigninPluginExit;
	param.draw_priority = static_cast<SceInt32>(reinterpret_cast<intptr_t>(notifyCb));
	param.set_param_func = onSigninSetParam;
	param.private_heap_size = 307200;
	param.param = NULL;
	paf::Plugin::LoadAsync(param, onSigninLoaded, 0);
}

void psnAbortAllJobs(void)
{
	if (paf::inputdevice::pad::IsLocked())
		paf::inputdevice::pad::Unlock();
	if (paf::inputdevice::touchscreen::IsLocked(0))
		paf::inputdevice::touchscreen::Unlock(0);
}
