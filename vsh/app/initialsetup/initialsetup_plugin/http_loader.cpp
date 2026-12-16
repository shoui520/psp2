/*
 * initialsetup_plugin's asynchronous HTTP loader job queue.
 */
#include <stddef.h>
#include <stdint.h>
#include <std/new>
#include <std/string>
#include <std/string.h>
#include <std/vector>
#include <allocator/heap_allocator.h>
#include <buffer/buffer.h>
#include <common/shared_ptr.h>
#include <file/httpfile.h>
#include <job/job.h>
#include "initialsetup_plugin.h"

extern "C" paf::memory::HeapAllocator *GetGlobalHeapAllocator(void);

PAF_VECTOR_NOINLINE_PUSH_BACK(paf::common::SharedPtr<paf::HeapAllocBuffer>,
			      paf::allocator<paf::common::SharedPtr<paf::HeapAllocBuffer> >)

using namespace paf;

namespace {

job::JobQueue *g_httpQueue = NULL;

class HttpLoadJob : public job::JobItem {
public:
	explicit HttpLoadJob(const HttpLoadParam &param);
	virtual ~HttpLoadJob();
	virtual void Cancel();
	virtual int Run();
	virtual void Finish(int result);

	int32_t ReadChunked();
	int32_t ReadFixed(int32_t size);
	int32_t Load(const char *url);

	HttpLoadParam m_param;
	common::SharedPtr<HeapAllocBuffer> m_buffer;
	common::SharedPtr<HttpFile> m_httpFile;
};

HttpLoadJob::HttpLoadJob(const HttpLoadParam &param) : JobItem("HttpLoad", NULL)
{
	m_param.url = param.url;
	m_param.isBinary = param.isBinary;
	m_param.listener = param.listener;
	m_param.userdata = param.userdata;
	m_buffer.reset();
	m_httpFile.reset();
}

HttpLoadJob::~HttpLoadJob()
{
}

int32_t HttpLoadJob::ReadChunked()
{
	uint32_t totalSize = 0;
	vector<common::SharedPtr<HeapAllocBuffer> > chunks;
	for (;;) {
		common::SharedPtr<HeapAllocBuffer> chunk =
			HeapAllocBuffer::Allocate(0x4000, GetGlobalHeapAllocator());
		if (chunk.get() == NULL)
			return static_cast<int32_t>(0x80AF0022u);
		int32_t readLen = m_httpFile->Read(chunk->GetAddr(), 0x4000);
		if (readLen < 0)
			return readLen;
		if (readLen == 0)
			break;
		chunks.push_back(chunk);
		totalSize += static_cast<uint32_t>(readLen);
	}
	uint32_t allocSize = totalSize;
	if (m_param.isBinary == 0)
		allocSize = totalSize + 1;
	common::SharedPtr<HeapAllocBuffer> out =
		HeapAllocBuffer::Allocate(allocSize, GetGlobalHeapAllocator());
	if (out.get() == NULL)
		return static_cast<int32_t>(0x80AF0022u);
	char *dst = static_cast<char *>(out->GetAddr());
	for (vector<common::SharedPtr<HeapAllocBuffer> >::iterator it = chunks.begin();
	     it != chunks.end(); ++it) {
		size_t copyLen = totalSize > 0x4000u ? 0x4000u : totalSize;
		sce_paf_memcpy(dst, (*it)->GetAddr(), copyLen);
		dst += copyLen;
		totalSize -= static_cast<uint32_t>(copyLen);
	}
	m_buffer = out;
	return 0;
}

int32_t HttpLoadJob::ReadFixed(int32_t size)
{
	int32_t allocSize = size;
	if (m_param.isBinary == 0)
		allocSize = size + 1;
	common::SharedPtr<HeapAllocBuffer> out =
		HeapAllocBuffer::Allocate(allocSize, GetGlobalHeapAllocator());
	if (out.get() == NULL)
		return static_cast<int32_t>(0x80AF0022u);
	int32_t readLen = m_httpFile->Read(out->GetAddr(), size);
	if (readLen < 0)
		return readLen;
	m_buffer = out;
	return 0;
}

int32_t HttpLoadJob::Load(const char *url)
{
	int32_t err = 0;
	if (IsCanceled())
		return err;
	m_httpFile = HttpFile::Open(url, &err, 0);
	if (m_httpFile.get() != NULL) {
		uint16_t statusCode = 0;
		err = m_httpFile->GetResponseCode(statusCode);
		if (err >= 0) {
			if (statusCode == 200) {
				if (!IsCanceled()) {
					int64_t fileSize = m_httpFile->GetFileSize();
					if (fileSize >= 0)
						err = ReadFixed(static_cast<int32_t>(fileSize));
					else
						err = ReadChunked();
					if (err >= 0 && m_param.isBinary == 0) {
						char *buf = static_cast<char *>(m_buffer->GetAddr());
						buf[m_buffer->GetSize() - 1] = '\0';
					}
				}
			} else {
				err = -1;
			}
		}
	}
	if (m_httpFile.get() != NULL) {
		m_httpFile->Close();
		m_httpFile.reset();
	}
	if (err < 0)
		m_buffer.reset();
	return err;
}

int HttpLoadJob::Run()
{
	return Load(m_param.url.c_str());
}

void HttpLoadJob::Finish(int result)
{
	(void)result;
	if (!IsCanceled() && m_param.listener != NULL)
		m_param.listener->OnLoadComplete(m_buffer, m_param.userdata);
}

void HttpLoadJob::Cancel()
{
	if (m_httpFile.get() != NULL && m_httpFile->IsOpened())
		m_httpFile->Abort();
	JobItem::Cancel();
}

} /* namespace */

void initHttpLoader()
{
	job::JobQueue::Option opt;
	opt.numThreads = 1;
	opt.priority = 0x10000104;
	opt.stackSize = 0x2000;
	g_httpQueue = new job::JobQueue("SceInitialsetupHttpLoader", &opt);
}

void termHttpLoader()
{
	if (g_httpQueue != NULL) {
		delete g_httpQueue;
		g_httpQueue = NULL;
	}
}

HttpLoadParam::HttpLoadParam()
{
	url.assign(NULL, 0);
	listener = NULL;
	userdata = NULL;
	isBinary = 1;
}

void requestHttpLoad(const HttpLoadParam &param)
{
	if (g_httpQueue != NULL) {
		common::SharedPtr<job::JobItem> item(new HttpLoadJob(param));
		g_httpQueue->Enqueue(item);
	}
}

void cancelAllHttpLoads()
{
	if (g_httpQueue != NULL)
		g_httpQueue->CancelAllItems();
}
