/*
 * signup_http.cpp: pooled HTTP/HTTPS GET client and image fetch/decode jobs
 * (SceSignupHttp / SceSignupImage, 0x8102fea4..0x810313c2).
 */
#define PAF_LIST_NOINLINE_CLEAR
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <buffer/buffer.h>
#include <common/shared_ptr.h>
#include <graphics/surface/surface.h>
#include <graphics/surface/surface_pool.h>
#include <image/image.h>
#include <job/job.h>
#include <libhttp.h>
#include <std/list>
#include <std/string>
#include <std/string.h>
#include <std/vector>
#include <url/url.h>
#include "signup_http.h"

extern "C" {
int sceHttpsEnableOptionPrivate(int tmplId, int option);
int sceHttpsDisableOptionPrivate(int tmplId, int option);
int SceHttp_F30073EC(int reqId, uint32_t flags);
}

using namespace paf;
using namespace paf::common;
using namespace paf::graph;
using namespace paf::image;
using namespace paf::job;

static inline bool StringEquals(const string &left, const string &right)
{
	return sce_paf_strcmp(left.c_str(), right.c_str()) == 0;
}


PAF_VECTOR_NOINLINE_PUSH_BACK(paf::common::SharedPtr<paf::HeapAllocBuffer>,
			      paf::allocator<paf::common::SharedPtr<paf::HeapAllocBuffer> >)

#define SCE_HTTP_ERROR_NO_CONTENT_LEN	(-2143088527)
#define SCE_HTTP_ERROR_CHUNK_ENC	(-2143088526)

static int32_t s_httpTemplateId = -1;

static SceInt32 SignupHttpAuthInfoCallback(SceInt32 request, SceHttpAuthType authType,
					   const char *realm, char *username, char *password,
					   SceBool needEntity, SceUChar8 **entityBody,
					   SceSize *entitySize, SceBool *save, void *userArg)
{
	(void)request;
	(void)authType;
	(void)realm;
	(void)needEntity;
	(void)entityBody;
	(void)entitySize;
	(void)save;
	(void)userArg;
	sce_paf_strncpy(username, "r246", 0x100);
	sce_paf_strncpy(password, "GPoEfbda", 0x100);
	return 0;
}

void SignupHttpInit()
{
	int32_t tmplId = sceHttpCreateTemplate("PSVHTTP/1.0 REG/1.0", 2, 0);
	if (tmplId < 0)
		return;

	if (sceHttpsEnableOptionPrivate(tmplId, 101) < 0 ||
	    sceHttpsDisableOptionPrivate(tmplId, 24) < 0 ||
	    sceHttpSetAuthInfoCallback(tmplId, SignupHttpAuthInfoCallback, NULL) < 0) {
		if (tmplId >= 0)
			sceHttpDeleteTemplate(tmplId);
		return;
	}

	s_httpTemplateId = tmplId;
}

void SignupHttpTerm()
{
	if (s_httpTemplateId >= 0) {
		sceHttpDeleteTemplate(s_httpTemplateId);
		s_httpTemplateId = -1;
	}
}

SignupHttpConnection::SignupHttpConnection(int32_t templateId, const Url &url)
	: m_baseUrl(url.GetBaseUrlString()), m_connId(-1), m_isHttps(false)
{
	(void)templateId;
	if (sce_paf_strcmp(url.GetSchemeString().c_str(), string("https").c_str()) == 0)
		m_isHttps = true;

	string host = url.GetHostString();
	string schemeStr = url.GetSchemeString();
	uint16_t port = url.GetPort();
	m_connId = sceHttpCreateConnection(s_httpTemplateId, host.c_str(), schemeStr.c_str(),
					   port, 1);
}

SignupHttpRequestJob::SignupHttpRequestJob(SignupHttpClient *client, const char *url,
					   int32_t responseMode, uint32_t flags,
					   Callback2<SignupHttpRequestJob *, int32_t> *callback,
					   const char *jobName)
	: JobItem(jobName != NULL ? jobName : "SceSignupHttp", NULL),
	  m_client(client),
	  m_url(string(url)),
	  m_responseMode(responseMode),
	  m_flags(flags),
	  m_callback(callback),
	  m_reqId(-1),
	  m_buffer(),
	  m_statusCode(0)
{
}

SignupHttpRequestJob::~SignupHttpRequestJob()
{
	if (m_callback != NULL) {
		delete m_callback;
		m_callback = NULL;
	}
}

void SignupHttpRequestJob::Cancel()
{
	if (m_reqId >= 0)
		sceHttpAbortRequest(m_reqId);
	JobItem::Cancel();
}

int32_t SignupHttpRequestJob::ReadFixedLength(uint32_t contentLength)
{
	uint32_t allocSize = (m_responseMode == 0) ? (contentLength + 1) : contentLength;
	m_buffer = SignupAllocBuffer(allocSize);
	if (m_buffer.get() == NULL)
		return SIGNUP_ERROR_NOMEM;

	int32_t ret = sceHttpReadData(m_reqId, m_buffer->GetAddr(), contentLength);
	if (ret >= 0)
		return 0;
	return ret;
}

int32_t SignupHttpRequestJob::ReadChunked()
{
	uint32_t totalLen = 0;
	vector<SharedPtr<HeapAllocBuffer> > chunks;

	for (;;) {
		SharedPtr<HeapAllocBuffer> chunk = SignupAllocBuffer(0x4000);
		if (chunk.get() == NULL)
			return SIGNUP_ERROR_NOMEM;

		int32_t n = sceHttpReadData(m_reqId, chunk->GetAddr(), 0x4000);
		if (n < 0)
			return n;
		if (n == 0)
			break;

		chunks.push_back(chunk);
		totalLen += static_cast<uint32_t>(n);
	}

	uint32_t allocSize = (m_responseMode == 0) ? (totalLen + 1) : totalLen;
	m_buffer = SignupAllocBuffer(allocSize);
	if (m_buffer.get() == NULL)
		return SIGNUP_ERROR_NOMEM;

	char *dst = static_cast<char *>(m_buffer->GetAddr());
	for (vector<SharedPtr<HeapAllocBuffer> >::iterator it = chunks.begin();
	     it != chunks.end(); ++it) {
		uint32_t copyLen = (totalLen > 0x4000) ? 0x4000 : totalLen;
		sce_paf_memcpy(dst, (*it)->GetAddr(), copyLen);
		dst += copyLen;
		totalLen -= copyLen;
	}
	return 0;
}

int32_t SignupHttpRequestJob::ExecuteHttp()
{
	SharedPtr<SignupHttpConnection> conn;
	conn = m_client->AcquireConnection(m_url);
	int32_t ret = conn->m_connId;

	if (ret >= 0) {
		string urlStr = m_url.GetUrlString();
		ret = sceHttpCreateRequestWithURL(ret, 0, urlStr.c_str(), 0);
	}
	if (ret >= 0) {
		m_reqId = ret;
		if (IsCanceled()) {
			ret = -1;
		} else {
			uint32_t flags = 0;
			if (m_flags & 1)
				flags |= 1;
			if (m_flags & 2)
				flags |= 2;
			if (m_flags & 4)
				flags |= 4;
			ret = SceHttp_F30073EC(m_reqId, flags);
			if (ret >= 0) {
				ret = sceHttpSendRequest(m_reqId, NULL, 0);
				if (ret >= 0) {
					ret = sceHttpGetStatusCode(m_reqId, &m_statusCode);
					if (ret >= 0) {
						if (m_statusCode == 200) {
							uint64_t contentLen = 0;
							int32_t lenRet = sceHttpGetResponseContentLength(
								m_reqId, &contentLen);
							ret = lenRet;
							if (lenRet >= 0 ||
							    lenRet == SCE_HTTP_ERROR_NO_CONTENT_LEN ||
							    lenRet == SCE_HTTP_ERROR_CHUNK_ENC) {
								if (contentLen <= 0xFFFFFFFEULL) {
									if (lenRet == SCE_HTTP_ERROR_NO_CONTENT_LEN ||
									    lenRet == SCE_HTTP_ERROR_CHUNK_ENC)
										ret = ReadChunked();
									else
										ret = ReadFixedLength(
											static_cast<uint32_t>(contentLen));

									if (ret >= 0 && m_responseMode == 0) {
										char *addr = static_cast<char *>(
											m_buffer->GetAddr());
										addr[m_buffer->GetSize() - 1] = '\0';
									}
								} else {
									ret = SIGNUP_ERROR_NOMEM;
								}
							}
						} else {
							ret = SIGNUP_ERROR_HTTP_STATUS;
						}
					}
				}
			}
		}
	}

	if (m_reqId >= 0) {
		sceHttpDeleteRequest(m_reqId);
		m_reqId = -1;
	}

	if (conn.get() != NULL) {
		m_client->ReleaseConnection(conn);
		conn.reset();
	}

	if (ret < 0)
		m_buffer.reset();

	return ret;
}

int32_t SignupHttpRequestJob::Run()
{
	if (IsCanceled())
		return -1;
	return ExecuteHttp();
}

void SignupHttpRequestJob::Finish(int32_t result)
{
	if (IsCanceled())
		result = -1;

	list<SharedPtr<JobItem> > &jobs = m_client->m_activeJobs;
	for (list<SharedPtr<JobItem> >::iterator it = jobs.begin(); it != jobs.end(); ++it) {
		if (it->get() == this) {
			jobs.erase(it);
			break;
		}
	}

	OnFinished(result);
}

void SignupHttpRequestJob::OnFinished(int32_t result)
{
	if (m_callback != NULL) {
		Callback2<SignupHttpRequestJob *, int32_t> *cb = m_callback;
		m_callback = NULL;
		cb->Invoke(this, result);
		delete cb;
	}
}

SignupHttpClient::SignupHttpClient(JobQueue *queue)
	: m_jobQueue(queue),
	  m_activeJobs(),
	  m_maxHttpConns(0),
	  m_maxHttpsConns(0),
	  m_httpPool(),
	  m_httpsPool(),
	  m_responseMode(0)
{
	if (m_jobQueue == NULL)
		m_jobQueue = SignupGetJobQueue();
}


SharedPtr<SignupHttpConnection> SignupHttpClient::AcquireConnection(const Url &url)
{
	list<SharedPtr<SignupHttpConnection> > *pool = &m_httpPool;
	if (StringEquals(url.GetSchemeString(), string("https")))
		pool = &m_httpsPool;

	for (list<SharedPtr<SignupHttpConnection> >::iterator it = pool->begin();
	     it != pool->end(); ++it) {
		SignupHttpConnection *conn = it->get();
		if (conn->m_connId >= 0) {
			if (StringEquals(conn->m_baseUrl, url.GetBaseUrlString())) {
				SharedPtr<SignupHttpConnection> found = *it;
				pool->erase(it);
				return found;
			}
		}
	}

	return SharedPtr<SignupHttpConnection>(new SignupHttpConnection(s_httpTemplateId, url));
}

inline void SignupHttpClient::ReleaseConnection(SharedPtr<SignupHttpConnection> &conn)
{
	list<SharedPtr<SignupHttpConnection> > &pool = conn->m_isHttps ? m_httpsPool : m_httpPool;
	int32_t limit = conn->m_isHttps ? m_maxHttpsConns : m_maxHttpConns;

	if (limit > 0) {
		pool.push_back(conn);
		while (pool.size() > static_cast<uint32_t>(limit))
			pool.pop_front();
	}
}

void SignupHttpClient::Enqueue(const char *url, int32_t responseMode,
			       Callback2<SignupHttpRequestJob *, int32_t> *callback)
{
	SharedPtr<JobItem> item(
		new SignupHttpRequestJob(this, url, responseMode, m_responseMode, callback));
	m_activeJobs.push_back(item);
	m_jobQueue->Enqueue(item);
}

void SignupHttpClient::CancelAll()
{
	for (list<SharedPtr<JobItem> >::iterator it = m_activeJobs.begin();
	     it != m_activeJobs.end(); ++it) {
		(*it)->Cancel();
	}
}

bool SignupHttpClient::HasActiveJobs() const
{
	return m_activeJobs.size() != 0;
}

static bool ImageDecodeIsCanceled(void *userData)
{
	return static_cast<SignupImageFetchJob *>(userData)->IsCanceled();
}

static intrusive_ptr<Surface> ImageDecodeAllocSurface(SurfacePool *pool,
						      const SharedPtr<Image> &image,
						      int32_t numPage, int32_t numLevel,
						      void *userData)
{
	(void)numPage;
	SignupImageFetchJob *job = static_cast<SignupImageFetchJob *>(userData);
	if (job->m_surfaceCreator != NULL)
		return job->m_surfaceCreator->Invoke(pool, image, numLevel);
	return intrusive_ptr<Surface>();
}

SignupImageFetchJob::SignupImageFetchJob(SignupHttpClient *client, const char *url,
					 int32_t responseMode,
					 Callback2<SignupImageFetchJob *, int32_t> *callback,
					 const SignupImageRequestOption *opt)
	: SignupHttpRequestJob(client, url, 1, responseMode, NULL, "SceSignupImage"),
	  m_imageCallback(callback),
	  m_width(opt->width),
	  m_height(opt->height),
	  m_surfacePool(opt->surfacePool),
	  m_surfaceCreator(opt->surfaceCreator),
	  m_surface()
{
	m_buffer = opt->preloadedBuffer;
	if (m_surfacePool == NULL)
		m_surfacePool = SignupGetSurfacePool();
}

SignupImageFetchJob::~SignupImageFetchJob()
{
	if (m_imageCallback != NULL) {
		delete m_imageCallback;
		m_imageCallback = NULL;
	}
	if (m_surfaceCreator != NULL) {
		delete m_surfaceCreator;
		m_surfaceCreator = NULL;
	}
}

int32_t SignupImageFetchJob::DecodeImage()
{
	Surface::LoadOption loadOpt;
	loadOpt.scale = image::ImageExtent(m_width, m_height);
	loadOpt.cancel = ImageDecodeIsCanceled;
	loadOpt.cancel_userdata = this;
	if (m_surfaceCreator != NULL) {
		loadOpt.alloc_surface = ImageDecodeAllocSurface;
		loadOpt.alloc_surface_userdata = this;
	}

	m_surface = Surface::Load(m_surfacePool, m_buffer->GetAddr(),
				  static_cast<int64_t>(m_buffer->GetSize()), &loadOpt);
	if (m_surface.get() != NULL)
		return 0;
	return loadOpt.error;
}

int32_t SignupImageFetchJob::Run()
{
	if (IsCanceled())
		return -1;
	if (m_buffer.get() != NULL)
		return DecodeImage();
	int32_t ret = ExecuteHttp();
	if (ret >= 0)
		return DecodeImage();
	return ret;
}

void SignupImageFetchJob::OnFinished(int32_t result)
{
	if (m_imageCallback != NULL) {
		Callback2<SignupImageFetchJob *, int32_t> *cb = m_imageCallback;
		m_imageCallback = NULL;
		cb->Invoke(this, result);
		delete cb;
	}
}

SignupImageClient::SignupImageClient(JobQueue *queue) : SignupHttpClient(queue)
{
}

void SignupImageClient::EnqueueImage(const char *url,
				     Callback2<SignupImageFetchJob *, int32_t> *callback,
				     const SignupImageRequestOption *opt)
{
	SignupImageRequestOption defaultOpt;
	if (opt == NULL)
		opt = &defaultOpt;
	SharedPtr<JobItem> item(new SignupImageFetchJob(this, url, m_responseMode, callback, opt));
	m_activeJobs.push_back(item);
	m_jobQueue->Enqueue(item);
}
