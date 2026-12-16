/*
 * SceStoreCheckoutPlugin: paf::HttpFile-backed HTTP buffer client
 * (0x81040DCC..0x81041C14).
 */
#ifndef STORE_CHECKOUT_PAF_HTTP_H
#define STORE_CHECKOUT_PAF_HTTP_H

#include <stddef.h>
#include <stdint.h>
#include <file/httpfile.h>
#include <std/map>
#include <std/string>

class CheckoutHttpBuffer {
public:
	CheckoutHttpBuffer();
	virtual ~CheckoutHttpBuffer();
	virtual bool Reset();
	virtual void Clear();
	virtual void *Alloc(size_t len);
	virtual void Free(void *ptr);

	bool Reserve(size_t size);

	void *m_buf;
	size_t m_size;
	size_t m_capacity;
	size_t m_minAllocSize;
};

class CheckoutPafHttpClient : public CheckoutHttpBuffer {
public:
	CheckoutPafHttpClient();
	virtual ~CheckoutPafHttpClient();
	virtual bool Reset();
	virtual void Clear();

	int32_t Read(size_t size, size_t *outRead, bool append);
	int32_t OpenRequest(const paf::string &url, uint32_t *outSize,
		uint32_t openFlag, uint32_t httpsFlag,
		const void *postBody, size_t postBodyLen);
	int32_t Get(const paf::string &url, uint32_t maxSize,
		uint32_t openFlag, uint32_t httpsFlag);
	int32_t Post(const paf::string &url, const void *postBody, size_t postBodyLen,
		uint32_t maxSize, uint32_t openFlag, uint32_t httpsFlag);

	static void AppendCountryQuery(paf::string &outUrl, const paf::string &url);

	paf::HttpFile m_httpFile;
	paf::string m_lastModified;
	uint16_t m_responseCode;
	paf::map<paf::string, paf::string> m_headers;
};

#endif
