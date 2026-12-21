/*
 * np_websocket_http.cpp: SceNpWebSocket RFC 6455 HTTP upgrade handshake and recv stream
 * (3.650.011-CEX: 0x813FC8EE..0x813FD54E, compiled at -O0).
 */
#include <stddef.h>
#include <scetypes.h>
#include <libkernel/libkernel.h>
#include <http/http.h>

#include "np_websocket_internal.h"

struct SceSfmt19937Context {
	unsigned char state[2500];
};

extern "C" {
SceUInt32 sceKernelGetProcessTimeLow(void);
int sceSfmt19937InitGenRand(void *ctx, unsigned int seed);
unsigned int sceSfmt19937GenRand32(void *ctx);
int sceHttpParseStatusLine(const char *header, SceSize headerLen,
			   int *httpMajorVer, int *httpMinorVer,
			   int *responseCode, const char **reasonPhrase,
			   SceSize *reasonPhraseLen);
int sceHttpParseResponseHeader(const char *header, SceSize headerLen,
			       const char *fieldStr, const char **fieldValue,
			       SceSize *valueLen);
int sceSha1Digest(const void *data, SceSize size, unsigned char *digest);
int SceNpCommonPs4_EC456A83(const void *inBuf, char *outBuf, SceSize size);
}

#define NP_WS_ERROR_BAD_STATUS			(-2141871865)	/* 0x8055A107 */
#define NP_WS_ERROR_BAD_HEADER			(-2141871864)	/* 0x8055A108 */
#define NP_WS_ERROR_NO_STATUS_LINE		(-2141871863)	/* 0x8055A109 */
#define NP_WS_ERROR_NO_RESPONSE			(-2141871858)	/* 0x8055A10E */

#define NP_WS_GUID				"258EAFA5-E914-47DA-95CA-C5AB0DC85B11"
#define NP_WS_HTTP_RESPONSE_BUF_SIZE		0x800
#define NP_WS_RECV_BUF_DEFAULT_SIZE		0x2000

extern int SceNpCommonPs4_F56B0EAB(SceUInt64 *outTick);

static int wsAppendRequestLine(char *dst, unsigned int cap,
			       const char *method, const char *path,
			       const char *version, SceSize *outRemaining)
{
	SceSize methodLen = sceClibStrnlen(method, 0xFFFFFFFFu);
	SceSize pathLen = sceClibStrnlen(path, 0xFFFFFFFFu);
	SceSize verLen = sceClibStrnlen(version, 0xFFFFFFFFu);
	SceSize rem = cap;

	if (methodLen + pathLen + verLen + 3 > rem)
		return NP_WS_ERROR_OUT_OF_MEMORY;

	*dst = '\0';
	--rem;
	sceClibStrncat(dst, method, rem);
	rem -= methodLen;
	sceClibStrncat(dst, " ", rem);
	--rem;
	sceClibStrncat(dst, path, rem);
	rem -= pathLen;
	sceClibStrncat(dst, " ", rem);
	--rem;
	sceClibStrncat(dst, version, rem);
	rem -= verLen;
	*outRemaining = rem;
	return 0;
}

static int wsAppendHeaderLine(char *dst, SceSize cap,
			      const char *name, const char *value,
			      SceSize *outRemaining)
{
	SceSize nameLen = sceClibStrnlen(name, 0xFFFFFFFFu);
	SceSize valLen = sceClibStrnlen(value, 0xFFFFFFFFu);
	SceSize rem = cap;

	if (nameLen + valLen + 4 > rem)
		return NP_WS_ERROR_OUT_OF_MEMORY;

	sceClibStrncat(dst, "\r\n", rem);
	rem -= 2;
	sceClibStrncat(dst, name, rem);
	rem -= nameLen;
	sceClibStrncat(dst, ": ", rem);
	rem -= 2;
	sceClibStrncat(dst, value, rem);
	rem -= valLen;
	*outRemaining = rem;
	return 0;
}

static int wsAppendHeaderEnd(char *dst, SceSize cap, SceSize *outRemaining)
{
	if (cap < 4)
		return NP_WS_ERROR_OUT_OF_MEMORY;
	sceClibStrncat(dst, "\r\n\r\n", cap);
	*outRemaining = cap - 4;
	return 0;
}

/* WsHttpHandshake layout helper (2192B total) */
struct WsHttpHandshakeData {
	void *vtable;					/* +0x000 */
	char key[64];					/* +0x004 */
	int hasResponse;				/* +0x044 */
	char responseBuf[NP_WS_HTTP_RESPONSE_BUF_SIZE];	/* +0x048 */
	int hasProtocol;				/* +0x848 (2120) */
	char protocol[65];				/* +0x84C (2124) */
};

int wsHttpGenerateKey(WsHttpHandshakeData *self);

/* 0x813FCA8A */
int wsHttpBuildRequest(WsHttpHandshakeData *self, const char *host, const char *path,
		       const char *origin, const char *protocol,
		       char *outBuf, unsigned int outBufSize)
{
	int ret;
	SceSize remaining = 0;
	const char *reqPath;

	if (host == NULL || outBuf == NULL)
		return NP_WS_ERROR_INVALID_ARGUMENT;

	reqPath = (path != NULL) ? path : "/";
	ret = wsAppendRequestLine(outBuf, outBufSize, "GET", reqPath, "HTTP/1.1", &remaining);
	if (ret < 0)
		return ret;
	ret = wsAppendHeaderLine(outBuf, remaining, "Host", host, &remaining);
	if (ret < 0)
		return ret;
	ret = wsAppendHeaderLine(outBuf, remaining, "Upgrade", "websocket", &remaining);
	if (ret < 0)
		return ret;
	ret = wsAppendHeaderLine(outBuf, remaining, "Connection", "Upgrade", &remaining);
	if (ret < 0)
		return ret;
	if (origin != NULL) {
		ret = wsAppendHeaderLine(outBuf, remaining, "Origin", origin, &remaining);
		if (ret < 0)
			return ret;
	}
	ret = wsHttpGenerateKey(self);
	if (ret < 0)
		return ret;
	ret = wsAppendHeaderLine(outBuf, remaining, "Sec-WebSocket-Key", self->key, &remaining);
	if (ret < 0)
		return ret;
	if (protocol != NULL) {
		if (sceClibStrnlen(protocol, 0xFFFFFFFFu) > 0x40u)
			return NP_WS_ERROR_OUT_OF_MEMORY;
		sceClibStrncpy(self->protocol, protocol, 0x41u);
		self->hasProtocol = 1;
		ret = wsAppendHeaderLine(outBuf, remaining, "Sec-WebSocket-Protocol",
					 protocol, &remaining);
		if (ret < 0)
			return ret;
	} else {
		self->hasProtocol = 0;
	}
	ret = wsAppendHeaderLine(outBuf, remaining, "Sec-WebSocket-Version", "13", &remaining);
	if (ret < 0)
		return ret;
	return 0;
}

/* 0x813FCCE4 */
int wsHttpAddCustomHeader(WsHttpHandshakeData *self, const char *name, const char *value,
			  char *buf, SceSize bufSize)
{
	(void)self;
	if (name == NULL || value == NULL || buf == NULL)
		return NP_WS_ERROR_INVALID_ARGUMENT;

	SceSize used = sceClibStrnlen(buf, bufSize);
	if (bufSize <= used)
		return NP_WS_ERROR_INVALID_ARGUMENT;

	SceSize remaining = bufSize - used - 1;
	int ret = wsAppendHeaderLine(buf, remaining, name, value, &remaining);
	return (ret >= 0) ? 0 : ret;
}

/* 0x813FCDDA */
int wsHttpFinalizeRequest(WsHttpHandshakeData *self, char *buf, SceSize bufSize)
{
	(void)self;
	if (buf == NULL)
		return NP_WS_ERROR_INVALID_ARGUMENT;

	SceSize used = sceClibStrnlen(buf, bufSize);
	if (bufSize <= used)
		return NP_WS_ERROR_INVALID_ARGUMENT;

	SceSize remaining = bufSize - used - 1;
	int ret = wsAppendHeaderEnd(buf, remaining, &remaining);
	return (ret >= 0) ? 0 : ret;
}

/* 0x813FCE62 */
int wsHttpParseStatusCode(WsHttpHandshakeData *self)
{
	char line[256];
	int found = 0;
	int httpMajor = 0;
	int httpMinor = 0;
	int responseCode = 0;
	const char *reason = NULL;
	unsigned int phraseLen = 0;
	int ret = 0;

	sceClibMemset(line, 0, sizeof(line));
	for (unsigned int i = 0; i < 0xFFu; ++i) {
		line[i] = self->responseBuf[i];
		if (i > 1 && line[i - 1] == '\r' && line[i] == '\n') {
			line[i + 1] = '\0';
			found = 1;
		}
	}
	if (!found)
		return NP_WS_ERROR_NO_STATUS_LINE;

	SceSize lineLen = sceClibStrnlen(line, sizeof(line));
	ret = sceHttpParseStatusLine(line, lineLen, &httpMajor, &httpMinor,
				     &responseCode, &reason, &phraseLen);
	if (ret < 0)
		return ret;
	return responseCode;
}

/* 0x813FCF80 */
int wsHttpFindResponseHeader(WsHttpHandshakeData *self, const char *fieldName,
			     const char **fieldValue, unsigned int *valueLen)
{
	if (!self->hasResponse)
		return NP_WS_ERROR_NO_RESPONSE;
	int ret = sceHttpParseResponseHeader(self->responseBuf, NP_WS_HTTP_RESPONSE_BUF_SIZE,
					     fieldName, fieldValue, valueLen);
	return (ret >= 0) ? 0 : ret;
}

/* 0x813FCFD2 */
int wsHttpFindHeaderEnd(WsHttpHandshakeData *self)
{
	const char *buf = self->responseBuf;
	for (unsigned int i = 0; i < 0x7FEu; ++i) {
		if (buf[i] == '\n' && buf[i + 1] == '\r' && buf[i + 2] == '\n')
			return (int)(i + 3);
	}
	for (unsigned int j = 0; j < 0x7FFu; ++j) {
		if (buf[j] == '\n' && buf[j + 1] == '\n')
			return (int)(j + 2);
	}
	return -1;
}

/* 0x813FD318 */
int wsHttpVerifyAcceptKey(WsHttpHandshakeData *self, const char *acceptKey)
{
	int ret = 0;
	SceSize remaining = 128;
	unsigned char digest[20];
	char combined[128];
	char expected[128];

	sceClibMemset(combined, 0, sizeof(combined));
	sceClibMemset(digest, 0, sizeof(digest));
	sceClibStrncpy(combined, self->key, sizeof(combined));
	remaining -= sceClibStrnlen(self->key, sizeof(self->key));
	sceClibStrncat(combined, NP_WS_GUID, remaining);
	remaining -= sizeof(NP_WS_GUID);

	SceSize combinedLen = sceClibStrnlen(combined, sizeof(combined));
	ret = sceSha1Digest(combined, combinedLen, digest);
	if (ret < 0)
		return ret;

	sceClibMemset(expected, 0, sizeof(expected));
	ret = SceNpCommonPs4_EC456A83(digest, expected, sizeof(digest));
	if (ret < 0)
		return ret;

	if (sceClibStrncmp(acceptKey, expected, sizeof(expected)) != 0)
		return NP_WS_ERROR_BAD_HEADER;
	return ret;
}

/* 0x813FD078 */
int wsHttpVerifyResponse(WsHttpHandshakeData *self)
{
	const char *acceptPtr = NULL;
	unsigned int acceptLen = 0;
	const char *hdrPtr = NULL;
	unsigned int hdrLen = 0;
	char acceptCopy[64];
	int ret;

	ret = wsHttpParseStatusCode(self);
	if (ret < 0)
		return ret;
	if (ret != 101)
		return NP_WS_ERROR_BAD_STATUS;

	ret = wsHttpFindResponseHeader(self, "Upgrade", &hdrPtr, &hdrLen);
	if (ret < 0)
		return ret;
	if (sceClibStrncasecmp("websocket", hdrPtr, hdrLen) != 0)
		return NP_WS_ERROR_BAD_HEADER;

	ret = wsHttpFindResponseHeader(self, "Connection", &hdrPtr, &hdrLen);
	if (ret < 0)
		return ret;
	if (sceClibStrncasecmp("Upgrade", hdrPtr, hdrLen) != 0)
		return NP_WS_ERROR_BAD_HEADER;

	if (self->hasProtocol != 0) {
		ret = wsHttpFindResponseHeader(self, "Sec-WebSocket-Protocol", &hdrPtr, &hdrLen);
		if (ret < 0)
			return ret;
		if (sceClibStrncasecmp(self->protocol, hdrPtr, hdrLen) != 0)
			return NP_WS_ERROR_BAD_HEADER;
	}

	ret = wsHttpFindResponseHeader(self, "Sec-WebSocket-Accept", &acceptPtr, &acceptLen);
	if (ret < 0)
		return ret;
	if (acceptLen >= sizeof(acceptCopy))
		return NP_WS_ERROR_BAD_HEADER;

	sceClibMemset(acceptCopy, 0, sizeof(acceptCopy));
	sceClibStrncpy(acceptCopy, acceptPtr, acceptLen);
	return wsHttpVerifyAcceptKey(self, acceptCopy);
}

/* 0x813FD212 */
int wsHttpGenerateKey(WsHttpHandshakeData *self)
{
	int ret = 0;
	SceUInt64 tick = 0;
	SceSfmt19937Context rng;
	unsigned char nonce[16];

	sceClibMemset(self->key, 0, sizeof(self->key));
	SceNpCommonPs4_F56B0EAB(&tick);
	SceUInt32 seed = (SceUInt32)((SceUInt64)sceKernelGetProcessTimeLow() * tick);
	ret = sceSfmt19937InitGenRand(&rng, seed);
	if (ret < 0)
		return ret;

	for (unsigned int i = 0; i < sizeof(nonce); ++i) {
		unsigned int r = sceSfmt19937GenRand32(&rng);
		nonce[i] = (unsigned char)((r % 0xFFu) + 1u);
	}
	return SceNpCommonPs4_EC456A83(nonce, self->key, sizeof(nonce));
}

/* 0x813FD414 */
WsRecvStream::WsRecvStream(NpWsAllocator *allocator, void *netPool, WsNet *net)
	: m_net(net),
	  m_allocator(allocator),
	  m_bufSize(reinterpret_cast<SceSize>(netPool)),
	  m_buf(NULL),
	  m_writeIndex(0),
	  m_readIndex(0),
	  m_hasData(0)
{
}

/* 0x813FD470 */
WsRecvStream::~WsRecvStream()
{
	Term();
}

/* 0x813FD4AE */
int WsRecvStream::Init()
{
	if (m_allocator == NULL) {
		Term();
		return NP_WS_ERROR_OUT_OF_MEMORY;
	}
	if (m_bufSize == 0)
		m_bufSize = NP_WS_RECV_BUF_DEFAULT_SIZE;

	m_buf = static_cast<unsigned char *>(
		SceNpCommonPs4_AA980113(m_allocator, m_bufSize));
	if (m_buf == NULL) {
		Term();
		return NP_WS_ERROR_OUT_OF_MEMORY;
	}
	m_writeIndex = 0;
	return 0;
}

/* 0x813FD514 */
void WsRecvStream::Term()
{
	if (m_allocator != NULL && m_buf != NULL)
		SceNpCommonPs4_6B428829(m_allocator, m_buf);
	m_buf = NULL;
	m_allocator = NULL;
}

int npWsHttpReset(WsHttpHandshake *http)
{
	WsHttpHandshakeData *data = reinterpret_cast<WsHttpHandshakeData *>(http);
	data->hasResponse = 0;
	data->hasProtocol = 0;
	sceClibMemset(data->responseBuf, 0, sizeof(data->responseBuf));
	return 0;
}

int npWsHttpAppendHeader(WsHttpHandshake *http, const char *name, const char *value,
			 char *dst, SceSize dstSize)
{
	return wsHttpAddCustomHeader(reinterpret_cast<WsHttpHandshakeData *>(http),
				     name, value, dst, dstSize);
}

int npWsHttpPrepareRecv(WsHttpHandshake *http)
{
	WsHttpHandshakeData *data = reinterpret_cast<WsHttpHandshakeData *>(http);
	data->hasResponse = 0;
	return 0;
}

int npWsHttpGetRecvBuffer(WsHttpHandshake *http, void **outBuf, SceSize *outSize)
{
	WsHttpHandshakeData *data = reinterpret_cast<WsHttpHandshakeData *>(http);
	*outBuf = data->responseBuf;
	*outSize = sizeof(data->responseBuf);
	return 0;
}

int npWsHttpFinishRecv(WsHttpHandshake *http)
{
	(void)http;
	return 0;
}
