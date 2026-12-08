/*
 * np_push_get_server_addr_trans.cpp: HTTP GET /np/serveraddr transaction and streaming
 * JSON response parser for obtaining the push WebSocket server FQDN and retry interval.
 * Sony path: vsh/app/common/src/np/np_push_vsh/core/np_push_get_server_addr_trans.cpp
 * 3.650.011-CEX: 0x813B6204..0x813B6927
 */
#include "../np_push_internal.h"

namespace sce {
namespace Np {
namespace Push {

/* JSON schema for GET /np/serveraddr:
 *   { "fqdn": "...", "error": { "code": N, "message": "...", "retryInterval": N } }
 */
static const NpPushJsonLexerNode kServerAddrRootNodes[] = {
	{ NP_PUSH_LEXER_NODE_KEY, NULL, 1 },
	{ NP_PUSH_LEXER_NODE_END, "",   0 }
};

static const NpPushJsonLexerNode kServerAddrTopNodes[] = {
	{ NP_PUSH_LEXER_NODE_KEY, "fqdn",  0 },
	{ NP_PUSH_LEXER_NODE_KEY, "error", 1 },
	{ NP_PUSH_LEXER_NODE_END, "",      0 }
};

static const NpPushJsonLexerNode kServerAddrErrorNodes[] = {
	{ NP_PUSH_LEXER_NODE_KEY, "code",          0 },
	{ NP_PUSH_LEXER_NODE_KEY, "message",       0 },
	{ NP_PUSH_LEXER_NODE_KEY, "retryInterval", 0 },
	{ NP_PUSH_LEXER_NODE_END, "",              0 }
};

static const NpPushJsonLexerNode *const kServerAddrParseLevels[] = {
	kServerAddrRootNodes,
	kServerAddrTopNodes,
	kServerAddrErrorNodes
};

static const NpPushJsonLexerConfig kServerAddrParseConfig = {
	kServerAddrParseLevels,
	3
};

/* ============================================================================
 * ServerAddr (0x813B6204..0x813B62FF)
 * ============================================================================ */

/* 0x813B6204 */
ServerAddr::ServerAddr() : m_fqdn(NULL) {}

/* 0x813B6218 / 0x813B623E */
ServerAddr::~ServerAddr()
{
	Clear();
}

inline __attribute__((always_inline)) int ServerAddr::SetFqdn(const char *fqdn)
{
	Clear();
	if (fqdn == NULL)
		return SCE_NP_PUSH_ERROR_INVALID_ARGUMENT;

	m_fqdn = SceNpCommonPs4_1CAB4A2E(GetAllocator(), fqdn);
	if (m_fqdn == NULL)
		return SCE_NP_PUSH_ERROR_OUT_OF_MEMORY;
	return 0;
}

inline __attribute__((always_inline)) void ServerAddr::Clear(void)
{
	if (m_fqdn != NULL) {
		SceNpCommonPs4_6B428829(GetAllocator(), m_fqdn);
		m_fqdn = NULL;
	}
}

/* ============================================================================
 * Streaming JSON Observer for ServerAddr Response
 * ============================================================================ */

class ServerAddrJsonObserver {
public:
	virtual int OnArrayStart(void) { return 0; }
	virtual int OnArrayEnd(void) { return 0; }
	virtual int OnObjectStart(void) { return 0; }
	virtual int OnObjectValue(int depth, int nodeIndex, const char *name,
				  int valueType, const char *value) = 0;
	virtual int OnObjectEnd(void) { return 0; }
	virtual int OnArrayValue(void) { return 0; }
	virtual int OnError(void) { return 0; }
};

struct ServerAddrParserBase {
	NpPushAllocator *allocator;
	unsigned char lexerBytes[1856];
	char *buffer;
	SceSize bufferSize;
	const void *const *const *handler;

	virtual ~ServerAddrParserBase() {}
};

struct ServerAddrResponseParser : public ServerAddrParserBase, public ServerAddrJsonObserver {
	ServerAddr *outServerAddr;
	bool hasFqdn;
	bool hasErrorCode;
	SceInt32 serverErrorCode;
	bool hasRetryInterval;
	SceUInt32 retryIntervalSec;

	ServerAddrResponseParser()
		: outServerAddr(NULL),
		  hasFqdn(false),
		  hasErrorCode(false),
		  serverErrorCode(0),
		  hasRetryInterval(false),
		  retryIntervalSec(0)
	{
		allocator = NULL;
		sceClibMemset(lexerBytes, 0, sizeof(lexerBytes));
		buffer = NULL;
		bufferSize = 0;
		handler = NULL;
	}

	virtual ~ServerAddrResponseParser()
	{
		SceNpCommonPs4_0A3AA2EF(reinterpret_cast<NpPushJsonParser *>(this));
	}

	virtual int OnObjectValue(int depth, int nodeIndex, const char *name,
				  int valueType, const char *value);
};

int ServerAddrResponseParser::OnObjectValue(int depth, int nodeIndex, const char *name,
					    int valueType, const char *value)
{
	if (depth == 1 && nodeIndex == 0) {
		NP_PUSH_ASSERT(sceClibStrncmp(name, "fqdn", sizeof("fqdn")) == 0,
			       "onObjectValue", "core\\np_push_get_server_addr_trans.cpp", 118,
			       "sceClibStrncmp((name), (\"fqdn\"), (sizeof(\"fqdn\")))==0");
		if (value == NULL || valueType != NP_PUSH_LEXER_TOKEN_STRING)
			return SCE_NP_PUSH_ERROR_JSON_PARSE;
		int ret = outServerAddr->SetFqdn(value);
		if (ret < 0)
			return ret;
		hasFqdn = true;
		return 0;
	}

	if (depth == 2 && nodeIndex == 0) {
		NP_PUSH_ASSERT(sceClibStrncmp(name, "code", sizeof("code")) == 0,
			       "onObjectValue", "core\\np_push_get_server_addr_trans.cpp", 132,
			       "sceClibStrncmp((name), (\"code\"), (sizeof(\"code\")))==0");
		if (value == NULL || valueType != NP_PUSH_LEXER_TOKEN_NUMBER)
			return SCE_NP_PUSH_ERROR_JSON_PARSE;
		SceInt32 parsedCode = 0;
		if (SceNpCommonPs4_3AE5ABF3(value, &parsedCode, 10, NULL) < 0)
			return SCE_NP_PUSH_ERROR_JSON_PARSE;
		serverErrorCode = parsedCode;
		hasErrorCode = true;
		return 0;
	}

	if (depth == 2 && nodeIndex == 2) {
		NP_PUSH_ASSERT(sceClibStrncmp(name, "retryInterval", sizeof("retryInterval")) == 0,
			       "onObjectValue", "core\\np_push_get_server_addr_trans.cpp", 146,
			       "sceClibStrncmp((name), (\"retryInterval\"), (sizeof(\"retryInterval\")))==0");
		if (value == NULL || valueType != NP_PUSH_LEXER_TOKEN_NUMBER)
			return SCE_NP_PUSH_ERROR_JSON_PARSE;
		SceUInt32 parsedInterval = 0;
		if (SceNpCommonPs4_D5B30475(value, &parsedInterval, 10, NULL) < 0)
			return SCE_NP_PUSH_ERROR_JSON_PARSE;
		retryIntervalSec = parsedInterval;
		hasRetryInterval = true;
		return 0;
	}

	return 0;
}

/* ============================================================================
 * GetServerAddrTrans (0x813B6310..0x813B6927)
 * ============================================================================ */

/* 0x813B62F0 */
GetServerAddrTrans::GetServerAddrTrans(NpPushAllocator *allocator,
				       const NpPushOnlineId *onlineId)
	: m_allocator(allocator)
{
	SceNpCommonPs4_3FC6688C(&m_npTrans, allocator, onlineId);
}

/* 0x813B6310 / 0x813B6332 */
GetServerAddrTrans::~GetServerAddrTrans()
{
	SceNpCommonPs4_47D94EF0(&m_npTrans);
}

/* 0x813B626A */
int GetServerAddrTrans::FetchServerAddr(NpPushHandle *cancelHandle, const char *baseUrl,
					const NpPushOnlineId *onlineId,
					ServerAddr *outServerAddr,
					SceUInt32 *outRetryIntervalSec)
{
	GetServerAddrTrans trans(GetAllocator(), onlineId);
	int ret = trans.Execute(cancelHandle, GetNpHttpClient(), baseUrl,
				outServerAddr, outRetryIntervalSec);
	return (ret >= 0) ? 0 : ret;
}

/* 0x813B64A8 */
int GetServerAddrTrans::ReceiveAndParseResponse(NpPushHandle *cancelHandle,
						ServerAddr *outServerAddr,
						SceUInt32 *outRetryIntervalSec)
{
	char *chunkBuf = static_cast<char *>(SceNpCommonPs4_AA980113(m_allocator, 1024));
	if (chunkBuf == NULL) {
		if (outRetryIntervalSec != NULL)
			*outRetryIntervalSec = NP_PUSH_DEFAULT_RETRY_INTERVAL_SEC;
		return SCE_NP_PUSH_ERROR_OUT_OF_MEMORY;
	}

	SceInt32 statusCode = 0;
	int ret = SceNpCommonPs4_6B6E813E(&m_npTrans.httpTrans, cancelHandle, &statusCode);
	if (ret < 0) {
		if (outRetryIntervalSec != NULL)
			*outRetryIntervalSec = NP_PUSH_DEFAULT_RETRY_INTERVAL_SEC;
		SceNpCommonPs4_6B428829(m_allocator, chunkBuf);
		return ret;
	}

	void *rawParser = SceNpCommonPs4_0C922423(sizeof(ServerAddrResponseParser), m_allocator);
	if (rawParser == NULL) {
		if (outRetryIntervalSec != NULL)
			*outRetryIntervalSec = NP_PUSH_DEFAULT_RETRY_INTERVAL_SEC;
		SceNpCommonPs4_6B428829(m_allocator, chunkBuf);
		return SCE_NP_PUSH_ERROR_OUT_OF_MEMORY;
	}

	ServerAddrResponseParser *respParser = new (rawParser) ServerAddrResponseParser();
	NpPushJsonParser *jsonParser = reinterpret_cast<NpPushJsonParser *>(respParser);
	SceNpCommonPs4_4F720AFD(jsonParser, m_allocator);
	respParser->outServerAddr = outServerAddr;

	ServerAddrJsonObserver *observer = respParser;
	ret = SceNpCommonPs4_89322005(jsonParser,
				      const_cast<NpPushJsonLexerConfig *>(&kServerAddrParseConfig),
				      reinterpret_cast<const void *const *const *>(observer));

	while (ret >= 0) {
		SceSize received = 0;
		ret = SceNpCommonPs4_C80B0275(&m_npTrans.httpTrans, cancelHandle,
					      chunkBuf, 1024, &received);
		if (ret < 0)
			break;
		ret = SceNpCommonPs4_FE98E2A7(jsonParser, chunkBuf,
					      static_cast<int>(received));
		if (ret < 0)
			break;
		if (received == 0) {
			if (statusCode == 200) {
				ret = respParser->hasFqdn ? 0 : SCE_NP_PUSH_ERROR_ABORTED;
			} else {
				if (respParser->hasRetryInterval && outRetryIntervalSec != NULL)
					*outRetryIntervalSec = respParser->retryIntervalSec;
				else if (outRetryIntervalSec != NULL)
					*outRetryIntervalSec = NP_PUSH_DEFAULT_RETRY_INTERVAL_SEC;
				if (respParser->hasErrorCode) {
					SceNpCommonPs4_6DA866D5(0, respParser->serverErrorCode);
					ret = SCE_NP_PUSH_ERROR_SERVER_RESPONSE;
				} else if (statusCode == 503) {
					ret = SCE_NP_PUSH_ERROR_SERVICE_UNAVAILABLE;
				} else {
					ret = SCE_NP_PUSH_ERROR_SERVER_RESPONSE;
				}
			}
			break;
		}
	}

	respParser->~ServerAddrResponseParser();
	SceNpCommonPs4_6B428829(m_allocator, respParser);
	SceNpCommonPs4_6B428829(m_allocator, chunkBuf);
	return ret;
}

int GetServerAddrTrans::Execute(NpPushHandle *cancelHandle, NpPushHttpContext *httpContext,
				const char *baseUrl, ServerAddr *outServerAddr,
				SceUInt32 *outRetryIntervalSec)
{
	if (httpContext == NULL || baseUrl == NULL || outServerAddr == NULL)
		return SCE_NP_PUSH_ERROR_INVALID_ARGUMENT;

	if (outRetryIntervalSec != NULL)
		*outRetryIntervalSec = 0;

	ProtocolVersion protoVer;
	int ret = GetServerAddrProtocolVersion(&protoVer);
	if (ret < 0)
		return ret;

	char pathBuf[64];
	ProtocolVersion ver10(0x00010000U, 0);
	if (protoVer.Equals(ver10)) {
		sceClibSnprintf(pathBuf, sizeof(pathBuf), "/np/serveraddr");
	} else {
		sceClibSnprintf(pathBuf, sizeof(pathBuf), "/np/serveraddr?version=%u.%u",
				protoVer.majorVersion, protoVer.minorVersion);
	}

	SceSize urlBufSize = 256;
	char *fullUrl = static_cast<char *>(SceNpCommonPs4_AA980113(m_allocator, urlBufSize));
	if (fullUrl == NULL)
		return SCE_NP_PUSH_ERROR_OUT_OF_MEMORY;

	SceSize required = 0;
	ret = SceNpCommonPs4_D9298357(baseUrl, pathBuf, fullUrl, urlBufSize, &required);
	if (ret < 0 && required > urlBufSize) {
		SceNpCommonPs4_6B428829(m_allocator, fullUrl);
		urlBufSize = required + 1;
		fullUrl = static_cast<char *>(SceNpCommonPs4_AA980113(m_allocator, urlBufSize));
		if (fullUrl == NULL)
			return SCE_NP_PUSH_ERROR_OUT_OF_MEMORY;
		ret = SceNpCommonPs4_D9298357(baseUrl, pathBuf, fullUrl, urlBufSize, &required);
	}

	if (ret >= 0) {
		ret = SceNpCommonPs4_D30A8E84(&m_npTrans.httpTrans, httpContext->httpTemplate,
					      httpContext->connPool, 0, fullUrl, 0);
	}
	SceNpCommonPs4_6B428829(m_allocator, fullUrl);
	if (ret < 0)
		return ret;

	ret = SceNpCommonPs4_57B14D22(&m_npTrans, cancelHandle);
	if (ret < 0)
		return ret;

	if (protoVer.useTitleToken != 0) {
		ret = SceNpCommonPs4_060EB06B(&m_npTrans, cancelHandle);
		if (ret < 0)
			return ret;
	}

	ret = SceNpCommonPs4_3FC1A88F(&m_npTrans.httpTrans, cancelHandle, NULL, 0);
	if (ret < 0)
		return ret;

	return ReceiveAndParseResponse(cancelHandle, outServerAddr, outRetryIntervalSec);
}

} /* namespace Push */
} /* namespace Np */
} /* namespace sce */
