#pragma once

#include <stdint.h>
#include <buffer/buffer.h>
#include <common/shared_ptr.h>
#include <graphics/surface/surface.h>
#include <graphics/surface/surface_pool.h>
#include <image/image.h>
#include <job/job.h>
#include <std/list>
#include <std/string>
#include <url/url.h>
#include "signup_internal.h"

class SignupHttpClient;

extern "C" int32_t sceHttpDeleteConnection(int32_t connId);

class SignupHttpConnection {
public:
	SignupHttpConnection(int32_t templateId, const paf::Url &url);
	virtual ~SignupHttpConnection()
	{
		if (m_connId >= 0)
			sceHttpDeleteConnection(m_connId);
	}

	paf::string m_baseUrl;
	int32_t m_connId;
	bool m_isHttps;
};

class SignupHttpRequestJob : public paf::job::JobItem {
public:
	SignupHttpRequestJob(SignupHttpClient *client, const char *url, int32_t responseMode,
			     uint32_t flags,
			     Callback2<SignupHttpRequestJob *, int32_t> *callback,
			     const char *jobName = NULL);
	virtual ~SignupHttpRequestJob();
	virtual void Cancel();
	virtual int32_t Run();
	virtual void Finish(int32_t result);
	virtual void OnFinished(int32_t result);

	int32_t ReadFixedLength(uint32_t contentLength);
	int32_t ReadChunked();
	int32_t ExecuteHttp();

	SignupHttpClient *m_client;
	paf::Url m_url;
	int32_t m_responseMode;
	uint32_t m_flags;
	Callback2<SignupHttpRequestJob *, int32_t> *m_callback;
	int32_t m_reqId;
	paf::common::SharedPtr<paf::HeapAllocBuffer> m_buffer;
	int32_t m_statusCode;
};

class SignupHttpClient {
public:
	explicit SignupHttpClient(paf::job::JobQueue *queue);
	virtual ~SignupHttpClient();

	paf::common::SharedPtr<SignupHttpConnection> AcquireConnection(const paf::Url &url);
	inline void ReleaseConnection(paf::common::SharedPtr<SignupHttpConnection> &conn);
	void Enqueue(const char *url, int32_t responseMode,
		     Callback2<SignupHttpRequestJob *, int32_t> *callback);
	void CancelAll();
	bool HasActiveJobs() const;

	paf::job::JobQueue *m_jobQueue;
	paf::list<paf::common::SharedPtr<paf::job::JobItem> > m_activeJobs;
	int32_t m_maxHttpConns;
	int32_t m_maxHttpsConns;
	paf::list<paf::common::SharedPtr<SignupHttpConnection> > m_httpPool;
	paf::list<paf::common::SharedPtr<SignupHttpConnection> > m_httpsPool;
	uint32_t m_responseMode;
};

struct SignupImageRequestOption {
	int32_t width;
	int32_t height;
	paf::graph::SurfacePool *surfacePool;
	SignupFuncCallback3<paf::intrusive_ptr<paf::graph::Surface>,
		      paf::graph::SurfacePool *,
		      const paf::common::SharedPtr<paf::image::Image> &,
		      int32_t> *surfaceCreator;
	paf::common::SharedPtr<paf::HeapAllocBuffer> preloadedBuffer;

	SignupImageRequestOption()
		: width(0), height(0), surfacePool(NULL), surfaceCreator(NULL), preloadedBuffer()
	{
	}
};

class SignupImageFetchJob : public SignupHttpRequestJob {
public:
	SignupImageFetchJob(SignupHttpClient *client, const char *url, int32_t responseMode,
			    Callback2<SignupImageFetchJob *, int32_t> *callback,
			    const SignupImageRequestOption *opt);
	virtual ~SignupImageFetchJob();
	virtual int32_t Run();
	virtual void OnFinished(int32_t result);

	int32_t DecodeImage();

	Callback2<SignupImageFetchJob *, int32_t> *m_imageCallback;
	int32_t m_width;
	int32_t m_height;
	paf::graph::SurfacePool *m_surfacePool;
	SignupFuncCallback3<paf::intrusive_ptr<paf::graph::Surface>,
		      paf::graph::SurfacePool *,
		      const paf::common::SharedPtr<paf::image::Image> &,
		      int32_t> *m_surfaceCreator;
	paf::intrusive_ptr<paf::graph::Surface> m_surface;
};

class SignupImageClient : public SignupHttpClient {
public:
	explicit SignupImageClient(paf::job::JobQueue *queue);
	virtual ~SignupImageClient() {}

	void EnqueueImage(const char *url,
			  Callback2<SignupImageFetchJob *, int32_t> *callback,
			  const SignupImageRequestOption *opt);
};

void SignupHttpInit();
void SignupHttpTerm();
