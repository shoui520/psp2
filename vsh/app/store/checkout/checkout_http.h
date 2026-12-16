/*
 * SceStoreCheckoutPlugin: HTTP client, heap allocator hooks, and icon download
 * (0x8100FB94..0x81010750).
 */
#ifndef STORE_CHECKOUT_HTTP_H
#define STORE_CHECKOUT_HTTP_H

#include <stddef.h>
#include <stdint.h>
#include <std/string>
#include <allocator/heap_allocator.h>

void CheckoutSetHeapContext(paf::memory::HeapAllocator *ctx);
paf::memory::HeapAllocator *CheckoutGetHeapContext(void);
void *CheckoutAlloc(size_t size);
void CheckoutFree(void *ptr);

int CheckoutDownloadIconToWorkDir(const char *url, const char *relPath);
bool CheckoutEnsureTempDir(paf::string &outPath);

class CheckoutHttpClient {
public:
	CheckoutHttpClient();
	virtual ~CheckoutHttpClient();

	int ReadChunked(void **outBuf, uint32_t *outSize);
	int Get(const char *url, void **outBuf, uint32_t *outSize,
		uint8_t sockFlags, bool useProxy);
	void Abort();

	static int AuthInfoCallback(int request, int authType, const char *realm,
		char *username, char *password, int needEntity,
		unsigned char **entityBody, unsigned int *entitySize,
		int *save, void *userArg);

	int32_t m_proxyTmplId;
	int32_t m_directTmplId;
	int32_t m_connId;
	int32_t m_reqId;
	int32_t m_statusCode;
	paf::string m_lastUrl;
};

typedef char CheckoutHttpClientSizeCheck[sizeof(CheckoutHttpClient) == 0x24 ? 1 : -1];

#endif
