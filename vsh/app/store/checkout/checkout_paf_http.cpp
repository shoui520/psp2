/*
 * SceStoreCheckoutPlugin: paf::HttpFile-backed HTTP buffer client
 * (0x81040DCC..0x81041C14).
 */
#include "checkout_paf_http.h"
#include "checkout_string.h"
#include "checkout_psm_xml.h"

#include <std/stdlib.h>
#include <std/string.h>
#include <allocator/heap_allocator.h>
#include <common/shared_ptr.h>

extern "C" {
int32_t ScePafMisc_ED1839C2(paf::HttpFile::OpenArg *self, int32_t value,
	paf::HttpFile::OpenArg::OptionType type);
void ScePafMisc_28BE7C38(paf::HttpFile *self,
	const paf::common::SharedPtr<paf::HttpFileReaderContext> &context);
paf::common::SharedPtr<paf::HttpFileReaderContext> ScePafMisc_84A50E1F(size_t capacity);
}

#define CHECKOUT_HTTP_ERROR_NOMEM	((int32_t)0x80102281)
#define CHECKOUT_HTTP_ERROR_SIZE	((int32_t)0x8010228D)
#define CHECKOUT_HTTP_CHUNK_SIZE	0x4000u
#define CHECKOUT_HTTP_DEFAULT_MAX_SIZE	0x20000u

paf::memory::HeapAllocator *g_pafHttpHeap = NULL;
static char s_emptyHttpBuf = 0;

CheckoutHttpBuffer::CheckoutHttpBuffer()
	: m_buf(&s_emptyHttpBuf),
	  m_size(0),
	  m_capacity(0),
	  m_minAllocSize(0)
{
}

void CheckoutHttpBuffer::Clear()
{
	if (m_capacity != 0)
		Free(m_buf);
	m_buf = &s_emptyHttpBuf;
	m_size = 0;
	m_capacity = 0;
}

CheckoutHttpBuffer::~CheckoutHttpBuffer()
{
	if (m_capacity != 0)
		Free(m_buf);
	m_buf = &s_emptyHttpBuf;
	m_size = 0;
	m_capacity = 0;
}

bool CheckoutHttpBuffer::Reset()
{
	Clear();
	m_minAllocSize = 0;
	return true;
}

__attribute__((noinline))
bool CheckoutHttpBuffer::Reserve(size_t size)
{
	if (size == 0)
		return true;
	if (size <= m_capacity)
		return true;
	if (size < m_minAllocSize)
		size = m_minAllocSize;

	void *newBuf = Alloc(size);
	if (newBuf == NULL)
		return false;

	sce_paf_memcpy(newBuf, m_buf, m_size);
	size_t oldSize = m_size;
	if (m_capacity != 0)
		Free(m_buf);
	m_buf = newBuf;
	m_size = oldSize;
	m_capacity = size;
	return true;
}

void *CheckoutHttpBuffer::Alloc(size_t len)
{
	if (len == 0)
		return NULL;
	if (g_pafHttpHeap != NULL)
		return g_pafHttpHeap->sce_paf_malloc(len);
	return sce_paf_malloc(len);
}

void CheckoutHttpBuffer::Free(void *ptr)
{
	if (ptr == NULL)
		return;
	if (g_pafHttpHeap != NULL)
		g_pafHttpHeap->sce_paf_free(ptr);
	else
		sce_paf_free(ptr);
}

CheckoutPafHttpClient::CheckoutPafHttpClient()
	: m_httpFile(),
	  m_lastModified(""),
	  m_responseCode(0),
	  m_headers()
{
}

void CheckoutPafHttpClient::Clear()
{
	if (m_httpFile.IsOpened())
		m_httpFile.Close();

	{
		paf::common::SharedPtr<paf::HttpFileReaderContext> emptyCtx;
		ScePafMisc_28BE7C38(&m_httpFile, emptyCtx);
	}

	if (m_capacity != 0)
		Free(m_buf);
	m_buf = &s_emptyHttpBuf;
	m_size = 0;
	m_capacity = 0;
}

CheckoutPafHttpClient::~CheckoutPafHttpClient()
{
	Clear();
}

bool CheckoutPafHttpClient::Reset()
{
	Clear();
	CheckoutHttpBuffer::Reset();
	paf::common::SharedPtr<paf::HttpFileReaderContext> ctx = ScePafMisc_84A50E1F(3);
	ScePafMisc_28BE7C38(&m_httpFile, ctx);
	return true;
}

int32_t CheckoutPafHttpClient::Read(size_t size, size_t *outRead, bool append)
{
	if (!append) {
		if (Reserve(0))
			m_size = 0;
	}

	size_t startSize = m_size;
	size_t targetSize = size + startSize;
	if (targetSize < CHECKOUT_HTTP_CHUNK_SIZE)
		targetSize = CHECKOUT_HTTP_CHUNK_SIZE;

	if (!Reserve(targetSize))
		return CHECKOUT_HTTP_ERROR_NOMEM;

	size_t totalSize = startSize;
	while (totalSize < targetSize) {
		int32_t rd = m_httpFile.Read(static_cast<char *>(m_buf) + totalSize,
			targetSize - totalSize);
		if (rd < 0)
			return rd;
		if (rd == 0)
			break;
		totalSize += static_cast<size_t>(rd);
	}

	if (Reserve(totalSize))
		m_size = totalSize;
	if (outRead != NULL)
		*outRead = totalSize - startSize;
	return 0;
}

void CheckoutPafHttpClient::AppendCountryQuery(paf::string &outUrl, const paf::string &url)
{
	paf::string query = CheckoutFormatString("?country=%s", g_checkoutCountryCode);
	outUrl = url + query;
}

int32_t CheckoutPafHttpClient::OpenRequest(const paf::string &url, uint32_t *outSize,
	uint32_t openFlag, uint32_t httpsFlag,
	const void *postBody, size_t postBodyLen)
{
	if (Reserve(0))
		m_size = 0;
	m_httpFile.Close();

	paf::string fullUrl;
	AppendCountryQuery(fullUrl, url);

	paf::HttpFile::OpenArg arg;
	arg.ParseUrl(fullUrl.c_str());
	ScePafMisc_ED1839C2(&arg, 20000000,
		static_cast<paf::HttpFile::OpenArg::OptionType>(15));
	arg.https_flag = httpsFlag;
	arg.open_flag = openFlag | paf::HttpFile::OpenArg::IGNORE_PROXY_SETTING;
	arg.user_agent = "PSVITAHTTP/0.1 STORE/0.1";

	if (postBody != NULL) {
		arg.method = "POST";
		arg.msg_body = postBody;
		arg.msg_body_len = postBodyLen;
	}

	for (paf::map<paf::string, paf::string>::iterator it = m_headers.begin();
	     it != m_headers.end(); ++it) {
		paf::string hdr;
		hdr.append(it->first);
		hdr.append(": ");
		hdr.append(it->second);
		arg.header.push_back(hdr);
	}

	if (arg.scheme == "https") {
		paf::string domain("playstation.net");
		if (arg.host.substr(arg.host.size() - domain.size(), paf::string::npos) == domain) {
			arg.user = "r246";
			arg.passwd = "GPoEfbda";
		}
	}

	int32_t ret = m_httpFile.Open(&arg);
	if (ret < 0) {
		m_httpFile.Close();
		return ret;
	}

	ret = m_httpFile.GetResponseCode(m_responseCode);
	if (ret < 0 || m_responseCode != 200) {
		m_httpFile.Close();
		return ret;
	}

	int64_t fileSize = m_httpFile.GetFileSize();
	if ((fileSize >= 0 ||
	     static_cast<int32_t>(fileSize) == static_cast<int32_t>(0x80AF5051) ||
	     static_cast<int32_t>(fileSize) == static_cast<int32_t>(0x80AF5052)) &&
	    fileSize < 0xFFFFFFFELL) {
		if (outSize != NULL)
			*outSize = 0;
		m_httpFile.GetResponseHeader("Last-Modified", m_lastModified);
		return 0;
	}

	m_httpFile.Close();
	return CHECKOUT_HTTP_ERROR_SIZE;
}

int32_t CheckoutPafHttpClient::Get(const paf::string &url, uint32_t maxSize,
	uint32_t openFlag, uint32_t httpsFlag)
{
	if (maxSize == 0)
		maxSize = CHECKOUT_HTTP_DEFAULT_MAX_SIZE;

	uint32_t contentSize;
	int32_t ret = OpenRequest(url, &contentSize, openFlag, httpsFlag, NULL, 0);
	if (ret != 0)
		return ret;

	if (maxSize != 0 && maxSize < contentSize) {
		m_httpFile.Close();
		return CHECKOUT_HTTP_ERROR_SIZE;
	}

	size_t chunkSize = (contentSize != 0) ? contentSize : CHECKOUT_HTTP_CHUNK_SIZE;
	size_t bytesRead;
	int32_t readRet;
	do {
		readRet = Read(chunkSize, &bytesRead, true);
	} while (readRet == 0 && contentSize == 0 && bytesRead != 0);

	m_httpFile.Close();
	return readRet;
}

int32_t CheckoutPafHttpClient::Post(const paf::string &url,
	const void *postBody, size_t postBodyLen,
	uint32_t maxSize, uint32_t openFlag, uint32_t httpsFlag)
{
	if (maxSize == 0)
		maxSize = CHECKOUT_HTTP_DEFAULT_MAX_SIZE;

	uint32_t contentSize;
	int32_t ret = OpenRequest(url, &contentSize, openFlag, httpsFlag,
		postBody, postBodyLen);
	if (ret != 0)
		return ret;

	if (maxSize != 0 && maxSize < contentSize) {
		m_httpFile.Close();
		return CHECKOUT_HTTP_ERROR_SIZE;
	}

	size_t chunkSize = (contentSize != 0) ? contentSize : CHECKOUT_HTTP_CHUNK_SIZE;
	size_t bytesRead;
	int32_t readRet;
	do {
		readRet = Read(chunkSize, &bytesRead, true);
	} while (readRet == 0 && contentSize == 0 && bytesRead != 0);

	m_httpFile.Close();
	return readRet;
}
