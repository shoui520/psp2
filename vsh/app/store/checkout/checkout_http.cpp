/*
 * SceStoreCheckoutPlugin: HTTP client and heap allocator hooks
 * (0x81010000..0x81010750).
 */
#include "checkout_http.h"

#include <std/stdlib.h>
#include <std/stdio.h>
#include <std/string.h>
#include <std/vector>
#include <url/url.h>
#include <file/httpfile.h>
#include <file/localfile.h>

#include <libhttp.h>

extern "C" {
int sceIoMkdir(const char *dir, int mode);
int sceAppMgrWorkDirMount(int id, char *mountPoint);
int sceAppMgrUmount(const char *mountPoint);
int sceHttpsEnableOptionPrivate(int id, uint32_t opt);
int sceHttpsDisableOptionPrivate(int id, uint32_t opt);
int SceHttp_F30073EC(int id, uint8_t value);
int sceKernelDelayThread(uint32_t delay);
}

static void *CheckoutDefaultAlloc(size_t size)
{
	return sce_paf_malloc(size);
}

static void CheckoutDefaultFree(void *ptr)
{
	sce_paf_free(ptr);
}

static paf::memory::HeapAllocator *s_heapContext = NULL;
static void *(*s_allocFn)(size_t) = CheckoutDefaultAlloc;
static void (*s_freeFn)(void *) = CheckoutDefaultFree;

static void *CheckoutContextAlloc(size_t size)
{
	void *p = NULL;
	if (s_heapContext != NULL)
		p = s_heapContext->sce_paf_malloc(size);
	return p;
}

static void CheckoutContextFree(void *ptr)
{
	if (s_heapContext != NULL)
		s_heapContext->sce_paf_free(ptr);
}

void CheckoutSetHeapContext(paf::memory::HeapAllocator *ctx)
{
	s_heapContext = ctx;
	if (ctx != NULL) {
		s_allocFn = CheckoutContextAlloc;
		s_freeFn = CheckoutContextFree;
	} else {
		s_allocFn = CheckoutDefaultAlloc;
		s_freeFn = CheckoutDefaultFree;
	}
}

paf::memory::HeapAllocator *CheckoutGetHeapContext(void)
{
	return s_heapContext;
}

__attribute__((noinline)) void *CheckoutAlloc(size_t size)
{
	return s_allocFn(size);
}

__attribute__((noinline)) void CheckoutFree(void *ptr)
{
	s_freeFn(ptr);
}

int CheckoutDownloadIconToWorkDir(const char *url, const char *relPath)
{
	paf::HttpFile::OpenArg httpArg;
	paf::HttpFile httpFile;
	paf::LocalFile::OpenArg localArg;
	paf::LocalFile localFile;
	uint16_t responseCode = 0;
	char mountPoint[16];
	char pathBuf[256];

	localArg.file_type = 1;

	sce_paf_snprintf(pathBuf, sizeof(pathBuf), "%s%s", "ur0:", "temp");
	sceIoMkdir(pathBuf, 0606);
	sce_paf_snprintf(pathBuf, sizeof(pathBuf), "%s%s", "ur0:", "temp/checkout");
	sceIoMkdir(pathBuf, 0606);

	int ret = sceAppMgrWorkDirMount(204, mountPoint);
	if (ret == 0) {
		sce_paf_snprintf(pathBuf, sizeof(pathBuf), "%s%s", mountPoint, relPath);
		httpArg.ParseUrl(url);
		ret = httpFile.Open(&httpArg);
		if (ret == 0) {
			ret = httpFile.GetResponseCode(responseCode);
			if (ret >= 0) {
				if (responseCode != 200) {
					ret = (int)0x80102290;
				} else {
					localArg.filename = pathBuf;
					localArg.flag = 0x602;
					localArg.mode = 0606;
					ret = localFile.Open(&localArg);
					if (ret == 0) {
						int64_t fileSize = httpFile.GetFileSize();
						uint32_t low = static_cast<uint32_t>(fileSize);
						uint32_t high = static_cast<uint32_t>(fileSize >> 32);
						if ((fileSize <= 0 && low != 0x80AF5051U && low != 0x80AF5052U) || fileSize >= 0xFFFFFFFFLL) {
							ret = (int)0x80AF0084;
						} else if (high != 0 && (low == 0x80AF5051U || low == 0x80AF5052U)) {
							uint32_t total = 0;
							void *buf = sce_paf_malloc(0x2800);
							if (buf != NULL) {
								for (;;) {
									int n = httpFile.Read(buf, 0x2800);
									if (n < 0) {
										ret = n;
										break;
									}
									if (n == 0)
										break;
									total += static_cast<uint32_t>(n);
									if (total > 0x8000) {
										ret = (int)0x80AF0084;
										break;
									}
									int w = localFile.Write(buf, static_cast<size_t>(n));
									if (w < 0) {
										ret = w;
										break;
									}
									if (w != n) {
										ret = (int)0x80AF0084;
										break;
									}
								}
								sce_paf_free(buf);
							} else {
								ret = (int)0x80AF0022;
							}
						} else {
							if (high == 0 && low > 0x8000) {
								ret = (int)0x80AF0084;
							} else {
								void *buf = sce_paf_malloc(low);
								if (buf != NULL) {
									int n = httpFile.Read(buf, low);
									if (n >= 0) {
										int w = localFile.Write(buf, static_cast<size_t>(n));
										if (w >= 0) {
											if (w != n)
												ret = (int)0x80AF0084;
										} else {
											ret = w;
										}
									} else {
										ret = n;
									}
									sce_paf_free(buf);
								} else {
									ret = (int)0x80AF0022;
								}
							}
						}
					}
				}
			}
		}
	}

	if (httpFile.IsOpened())
		httpFile.Close();
	if (localFile.IsOpened())
		localFile.Close();
	sceAppMgrUmount(mountPoint);
	return ret;
}

bool CheckoutEnsureTempDir(paf::string &outPath)
{
	paf::string dir("ur0:");
	dir.append("temp");
	sceIoMkdir(dir.c_str(), 0606);
	dir = "ur0:temp/checkout/";
	sceIoMkdir(dir.c_str(), 0606);
	outPath = dir;
	return true;
}

CheckoutHttpClient::CheckoutHttpClient()
	: m_proxyTmplId(0),
	  m_directTmplId(0),
	  m_connId(0),
	  m_reqId(0),
	  m_statusCode(0)
{
#if defined(CHECKOUT_HTTP_UPDATER)
	const char *userAgent = "PSVITAHTTP/0.1 UPDATER/0.1";
#else
	const char *userAgent = "PSVITAHTTP/0.1 CHECKOUT/0.1";
#endif
	int tmpl = sceHttpCreateTemplate(userAgent, 2, 1);
	if (tmpl <= 0)
		return;
	m_proxyTmplId = tmpl;

	int directTmpl = sceHttpCreateTemplate(userAgent, 2, 0);
	if (directTmpl <= 0)
		return;
	m_directTmplId = directTmpl;

	for (int i = 0; i < 2; ++i) {
		int id = (i == 0) ? m_proxyTmplId : m_directTmplId;
		if (sceHttpSetConnectTimeOut(id, 10000000) < 0)
			break;
		if (sceHttpSetSendTimeOut(id, 10000000) < 0)
			break;
		if (sceHttpSetRecvTimeOut(id, 10000000) < 0)
			break;
		if (sceHttpSetAuthInfoCallback(id, reinterpret_cast<SceHttpAuthInfoCallback>(AuthInfoCallback), this) < 0)
			break;
		if (sceHttpsEnableOptionPrivate(id, 101) < 0)
			break;
		if (sceHttpsDisableOptionPrivate(id, 24) < 0)
			break;
	}
}

CheckoutHttpClient::~CheckoutHttpClient()
{
	if (m_connId > 0)
		sceHttpDeleteConnection(m_connId);
	if (m_proxyTmplId > 0)
		sceHttpDeleteTemplate(m_proxyTmplId);
	if (m_directTmplId > 0)
		sceHttpDeleteTemplate(m_directTmplId);
}

int CheckoutHttpClient::ReadChunked(void **outBuf, uint32_t *outSize)
{
	paf::vector<void *> chunks;
	uint32_t totalSize = 0;

	for (;;) {
		void *chunk = CheckoutAlloc(0x4000);
		if (chunk == NULL)
			return (int)0x80AF0022;
		int readSize = sceHttpReadData(m_reqId, chunk, 0x4000);
		if (readSize < 0)
			return readSize;
		if (readSize == 0)
			break;
		chunks.push_back(chunk);
		totalSize += static_cast<uint32_t>(readSize);
	}

	uint32_t remaining = totalSize;
	char *buf = static_cast<char *>(CheckoutAlloc(totalSize + 1));
	if (buf == NULL) {
		for (paf::vector<void *>::iterator it = chunks.begin(); it != chunks.end(); ++it) {
			if (*it != NULL)
				CheckoutFree(*it);
		}
		return (int)0x80102281;
	}

	buf[totalSize] = '\0';
	char *dst = buf;
	for (paf::vector<void *>::iterator it = chunks.begin(); it != chunks.end(); ++it) {
		uint32_t copyLen = remaining > 0x4000 ? 0x4000 : remaining;
		void *chunk = *it;
		sce_paf_memcpy(dst, chunk, copyLen);
		if (chunk != NULL)
			CheckoutFree(chunk);
		dst += copyLen;
		remaining -= copyLen;
	}

	*outBuf = buf;
	*outSize = totalSize;
	return 0;
}

int CheckoutHttpClient::Get(const char *url, void **outBuf, uint32_t *outSize,
	uint8_t sockFlags, bool useProxy)
{
	if (m_connId > 0) {
		paf::string newUrlStr;
		newUrlStr.assign(url, url != NULL ? sce_paf_strlen(url) : 0);
		paf::Url newUrl(newUrlStr);
		paf::string oldUrlStr;
		const char *lastStr = m_lastUrl.c_str();
		oldUrlStr.assign(lastStr, lastStr != NULL ? sce_paf_strlen(lastStr) : 0);
		paf::Url oldUrl(oldUrlStr);
		bool sameEndpoint = (newUrl.GetHostString() == oldUrl.GetHostString()
			&& newUrl.GetSchemeString() == oldUrl.GetSchemeString()
			&& newUrl.GetPort() == oldUrl.GetPort());
		if (!sameEndpoint) {
			sceHttpDeleteConnection(m_connId);
			m_connId = 0;
		}
	}

	if (m_connId <= 0) {
		int tmplId = useProxy ? m_proxyTmplId : m_directTmplId;
		int connId = sceHttpCreateConnectionWithURL(tmplId, url, 1);
		if (connId <= 0) {
			m_lastUrl.assign(NULL, 0);
			return connId;
		}
		m_connId = connId;
		m_lastUrl.assign(url, url != NULL ? sce_paf_strlen(url) : 0);
	}

	int reqId = sceHttpCreateRequestWithURL(m_connId, 0, url, 0);
	int ret = reqId;
	if (reqId > 0) {
		m_reqId = reqId;
		SceHttp_F30073EC(reqId, sockFlags);
		ret = sceHttpSendRequest(m_reqId, NULL, 0);
		if (ret >= 0) {
			m_statusCode = 0;
			ret = sceHttpGetStatusCode(m_reqId, &m_statusCode);
			if (ret >= 0) {
				if (m_statusCode == 200) {
					uint64_t contentLength = 0;
					ret = sceHttpGetResponseContentLength(m_reqId, &contentLength);
					if (ret >= 0 || ret == (int)0x80431071 || ret == (int)0x80431072) {
						if (contentLength < 0xFFFFFFFFULL) {
							if (ret == (int)0x80431071 || ret == (int)0x80431072) {
								ret = ReadChunked(outBuf, outSize);
							} else {
								uint32_t len = static_cast<uint32_t>(contentLength);
								char *buf = static_cast<char *>(CheckoutAlloc(len + 1));
								if (buf != NULL) {
									buf[len] = '\0';
									int readRet = sceHttpReadData(m_reqId, buf, len);
									if (readRet >= 0) {
										*outBuf = buf;
										*outSize = len;
										ret = 0;
									} else {
										CheckoutFree(buf);
										ret = readRet;
									}
								} else {
									ret = (int)0x80102281;
								}
							}
						} else {
							ret = (int)0x80102291;
						}
					}
				} else {
					ret = (int)0x80102290;
				}
			}
		}
		sceHttpDeleteRequest(m_reqId);
		m_reqId = 0;
	}
	return ret;
}

void CheckoutHttpClient::Abort()
{
	while (m_reqId > 0) {
		sceHttpAbortRequest(m_reqId);
		sceKernelDelayThread(10000);
	}
}

int CheckoutHttpClient::AuthInfoCallback(int request, int authType, const char *realm,
	char *username, char *password, int needEntity,
	unsigned char **entityBody, unsigned int *entitySize,
	int *save, void *userArg)
{
	(void)request;
	(void)authType;
	(void)realm;
	(void)needEntity;
	(void)entityBody;
	(void)entitySize;
	(void)save;
	(void)userArg;
	sce_paf_memcpy(username, "r246", 5);
	sce_paf_memcpy(password, "GPoEfbda", 9);
	return 0;
}
