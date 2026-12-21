/*
 * np_push_get_server_addr_trans.cpp
 * Reimplementation of SceShell np_push_vsh server address lookup transaction.
 */
#include "../np_push_internal.h"
#include <libkernel/libkernel.h>

extern "C" {

extern int SceNpCommonPs4_3AE5ABF3(const char *str, int *outVal, int base, char **endPtr);
extern int SceNpCommonPs4_D5B30475(const char *str, int *outVal, int base, char **endPtr);
extern char *SceNpCommonPs4_1CAB4A2E(void *allocator, const char *src);

extern void SceNpCommonPs4_3FC6688C(void *trans, void *allocator, void *info);
extern void SceNpCommonPs4_47D94EF0(void *trans);
extern void SceNpCommonPs4_47443DCE(void *trans);
extern void SceNpCommonPs4_F81085EE(void *trans);
extern void SceNpCommonPs4_8EBA83E1(void *trans);
extern int SceNpCommonPs4_D9298357(void *httpCtx, const char *path, char *outBuf, SceSize bufSize, SceSize *outLen);
extern int SceNpCommonPs4_D30A8E84(void *trans, int reqId, int flags, int option, const char *path);
extern int SceNpCommonPs4_57B14D22(void *trans, void *httpClient);
extern int SceNpCommonPs4_060EB06B(void *trans, void *httpClient);
extern int SceNpCommonPs4_3FC1A88F(void *trans, void *httpClient, int flags, int option);
extern int SceNpCommonPs4_6B6E813E(void *trans, void *httpClient, int *outStatus);
extern int SceNpCommonPs4_C80B0275(void *trans, void *httpClient, void *buf, SceSize bufSize, SceSize *outLen);
extern void SceNpCommonPs4_6DA866D5(void *trans, int err);

extern void SceNpCommonPs4_4F720AFD(void *parser, void *allocator);
extern void SceNpCommonPs4_0A3AA2EF(void *parser);
extern int SceNpCommonPs4_89322005(void *parser, const void *schema, void *listener);
extern int SceNpCommonPs4_FE98E2A7(void *parser, const void *buf, SceSize len);
extern void SceNpCommonPs4_BB5282C8(void *ptr);

} /* extern "C" */

namespace sce {
namespace Np {
namespace Push {

struct JsonSchemaField {
	int flags;
	const char *name;
	int type;
};

struct JsonSchemaTable {
	const JsonSchemaField *const *objects;
	SceUInt32 count;
};

static const JsonSchemaField kSchemaRoot[] = {
	{ 1, 0,  1 },
	{ 0, "", 0 },
};

static const JsonSchemaField kSchemaBody[] = {
	{ 1, "fqdn",  0 },
	{ 1, "error", 1 },
	{ 0, "",      0 },
};

static const JsonSchemaField kSchemaError[] = {
	{ 1, "code",          0 },
	{ 1, "message",       0 },
	{ 1, "retryInterval", 0 },
	{ 0, "",              0 },
};

static const JsonSchemaField *const kSchemaObjects[] = {
	kSchemaRoot,
	kSchemaBody,
	kSchemaError,
};

static const JsonSchemaTable kGetServerAddrJsonSchema = {
	kSchemaObjects,
	3,
};

ServerAddr::ServerAddr() : m_fqdn(0) {}

ServerAddr::~ServerAddr() {
	HeapFree(m_fqdn);
}

struct JsonObjectListener {
	virtual int onBeginDocument() { return 0; }
	virtual int onEndDocument() { return 0; }
	virtual int onBeginObject() { return 0; }
	virtual int onObjectValue(int objId, int fieldId, const char *name, int valueType, const char *value) = 0;
	virtual int onEndObject() { return 0; }
	virtual int onBeginArray() { return 0; }
	virtual int onEndArray() { return 0; }
};

struct JsonParserBase {
	virtual ~JsonParserBase() {}
	char m_base[0x750];
};

struct GetServerAddrParser : public JsonParserBase, public JsonObjectListener {
	int m_code;
	int m_retryInterval;
	char *m_fqdn;

	GetServerAddrParser();
	virtual ~GetServerAddrParser();
	virtual int onObjectValue(int objId, int fieldId, const char *name, int valueType, const char *value);
	static inline void *operator new(size_t, void *ptr) {
		return ptr;
	}
	static void operator delete(void *ptr) {
		SceNpCommonPs4_BB5282C8(ptr);
	}
};

GetServerAddrParser::GetServerAddrParser()
	: m_code(0)
	, m_retryInterval(0)
	, m_fqdn(0)
{
	SceNpCommonPs4_4F720AFD(this, GetAllocatorWithError());
}

GetServerAddrParser::~GetServerAddrParser() {
	HeapFree(m_fqdn);
	SceNpCommonPs4_0A3AA2EF(this);
}

int GetServerAddrParser::onObjectValue(int objId, int fieldId, const char *name, int valueType, const char *value) {
	if (objId == 1 && fieldId == 0) {
		if (sceClibStrncmp(name, "fqdn", 5) != 0) {
			SceNpCommonPs4_F50BD96A(sceClibPrintf(
				"Assertion in %s(%s:%d): %s(%s)\n",
				"onObjectValue",
				"W:\\Build\\" NP_PUSH_BUILD_ID "\\vsh\\app\\common\\src\\np\\np_push_vsh\\core\\np_push_get_server_addr_trans.cpp",
				75,
				"ASSERT",
				"sceClibStrncmp((name), (\"fqdn\"), (sizeof(\"fqdn\")))==0"));
		}
		if (value == 0) {
			SceNpCommonPs4_F50BD96A(sceClibPrintf(
				"Assertion in %s(%s:%d): %s(%s)\n",
				"onObjectValue",
				"W:\\Build\\" NP_PUSH_BUILD_ID "\\vsh\\app\\common\\src\\np\\np_push_vsh\\core\\np_push_get_server_addr_trans.cpp",
				76,
				"ASSERT",
				"value != 0"));
		}
		if (valueType != 4) {
			return (int)0x8055A205u;
		}
		m_fqdn = SceNpCommonPs4_1CAB4A2E(GetAllocator(), value);
		if (m_fqdn == 0) {
			return NP_PUSH_ERROR_OUT_OF_MEMORY;
		}
	}

	if (objId == 2 && fieldId == 0) {
		if (sceClibStrncmp(name, "code", 5) != 0) {
			SceNpCommonPs4_F50BD96A(sceClibPrintf(
				"Assertion in %s(%s:%d): %s(%s)\n",
				"onObjectValue",
				"W:\\Build\\" NP_PUSH_BUILD_ID "\\vsh\\app\\common\\src\\np\\np_push_vsh\\core\\np_push_get_server_addr_trans.cpp",
				91,
				"ASSERT",
				"sceClibStrncmp((name), (\"code\"), (sizeof(\"code\")))==0"));
		}
		if (value == 0) {
			SceNpCommonPs4_F50BD96A(sceClibPrintf(
				"Assertion in %s(%s:%d): %s(%s)\n",
				"onObjectValue",
				"W:\\Build\\" NP_PUSH_BUILD_ID "\\vsh\\app\\common\\src\\np\\np_push_vsh\\core\\np_push_get_server_addr_trans.cpp",
				92,
				"ASSERT",
				"value != 0"));
		}
		int ret = SceNpCommonPs4_3AE5ABF3(value, &m_code, 10, 0);
		if (ret < 0) {
			return ret;
		}
	}

	if (objId == 2 && fieldId == 2) {
		if (sceClibStrncmp(name, "retryInterval", 14) != 0) {
			SceNpCommonPs4_F50BD96A(sceClibPrintf(
				"Assertion in %s(%s:%d): %s(%s)\n",
				"onObjectValue",
				"W:\\Build\\" NP_PUSH_BUILD_ID "\\vsh\\app\\common\\src\\np\\np_push_vsh\\core\\np_push_get_server_addr_trans.cpp",
				102,
				"ASSERT",
				"sceClibStrncmp((name), (\"retryInterval\"), (sizeof(\"retryInterval\")))==0"));
		}
		if (value == 0) {
			SceNpCommonPs4_F50BD96A(sceClibPrintf(
				"Assertion in %s(%s:%d): %s(%s)\n",
				"onObjectValue",
				"W:\\Build\\" NP_PUSH_BUILD_ID "\\vsh\\app\\common\\src\\np\\np_push_vsh\\core\\np_push_get_server_addr_trans.cpp",
				103,
				"ASSERT",
				"value != 0"));
		}
		SceNpCommonPs4_D5B30475(value, &m_retryInterval, 10, 0);
	}
	return 0;
}

struct VerInfo {
	SceUInt32 pad;
	SceUInt32 version;
};

struct HttpTransBase0 {
	virtual ~HttpTransBase0();
	virtual void OnTransStart();
	virtual void OnTransEnd();
};

struct HttpTransListenerBase {
	virtual ~HttpTransListenerBase();
	virtual void OnTransCallback();
};

struct HttpTransBase : public HttpTransBase0, public HttpTransListenerBase {
	HttpTransBase(void *allocator, void *info);
	virtual ~HttpTransBase();
};

struct GetServerAddrTrans : public HttpTransBase {
	char m_base[0x38];
	SceUInt32 m_protocolVer;

	__attribute__((noinline)) GetServerAddrTrans(void *allocator, void *info);
	__attribute__((noinline)) virtual ~GetServerAddrTrans();

	int SendRequest(void *httpClient, const void *info, void *httpCtx);
	int ReceiveResponse(void *httpClient, ServerAddr *outAddr, int *outRetrySec);
	static void operator delete(void *ptr) {
		SceNpCommonPs4_BB5282C8(ptr);
	}
};

GetServerAddrTrans::GetServerAddrTrans(void *allocator, void *info)
	: HttpTransBase(allocator, info)
{
}

GetServerAddrTrans::~GetServerAddrTrans() {
}

int GetServerAddrTrans::SendRequest(void *httpClient, const void *info, void *httpCtx) {
	bool isBeta = false;
	ProtocolVersion verInfo = GetServerAddrProtocolVersion(&isBeta);
	m_protocolVer = verInfo.version;

	const char *path = 0;
	if (verInfo == ProtocolVersion(0x10000)) {
		path = "/np/serveraddr";
	} else if (verInfo == ProtocolVersion(0x10001)) {
		path = "/np/serveraddr?version=1.1";
	} else {
		return (int)0x8055A200u;
	}

	SceSize pathLen = 0;
	int ret = SceNpCommonPs4_D9298357(httpCtx, path, 0, 0, &pathLen);
	if (ret < 0) {
		return ret;
	}

	char *fullPath = static_cast<char *>(HeapAlloc(pathLen));
	if (fullPath == 0) {
		ret = NP_PUSH_ERROR_OUT_OF_MEMORY;
	} else {
		ret = SceNpCommonPs4_D9298357(httpCtx, path, fullPath, pathLen, 0);
		if (ret >= 0) {
			int reqId = static_cast<const int *>(info)[2];
			ret = SceNpCommonPs4_D30A8E84(this, reqId, 0, 0, fullPath);
		}
		if (ret >= 0) {
			ret = SceNpCommonPs4_57B14D22(this, httpClient);
		}
		if (ret >= 0 && isBeta) {
			ret = SceNpCommonPs4_060EB06B(this, httpClient);
		}
		if (ret >= 0) {
			ret = SceNpCommonPs4_3FC1A88F(this, httpClient, 0, 0);
		}
		if (ret >= 0) {
			ret = 0;
		}
	}
	HeapFree(fullPath);
	return ret;
}

int GetServerAddrTrans::ReceiveResponse(void *httpClient, ServerAddr *outAddr, int *outRetrySec) {
	int httpStatus = 0;
	void *buf = HeapAlloc(1024);
	int ret;
	if (buf == 0) {
		ret = (int)0x8055A204u;
		*outRetrySec = 60;
		HeapFree(buf);
		SceNpCommonPs4_6DA866D5(this, ret);
		return ret;
	}

	ret = SceNpCommonPs4_6B6E813E(this, httpClient, &httpStatus);
	if (ret < 0) {
		*outRetrySec = 60;
		HeapFree(buf);
		SceNpCommonPs4_6DA866D5(this, ret);
		return ret;
	}

	void *raw = SceNpCommonPs4_0C922423(sizeof(GetServerAddrParser), GetAllocator());
	GetServerAddrParser *parser = 0;
	if (raw != 0) {
		parser = new (raw) GetServerAddrParser();
	}
	if (parser == 0) {
		ret = (int)0x8055A204u;
	} else {
		ret = SceNpCommonPs4_89322005(parser, &kGetServerAddrJsonSchema, static_cast<JsonObjectListener *>(parser));
		if (ret >= 0) {
			for (;;) {
				SceSize readLen = 0;
				ret = SceNpCommonPs4_C80B0275(this, httpClient, buf, 1024, &readLen);
				if (ret < 0) {
					break;
				}
				ret = SceNpCommonPs4_FE98E2A7(parser, buf, readLen);
				if (ret < 0) {
					break;
				}
				if (readLen == 0) {
					if (httpStatus == 200) {
						if (parser->m_fqdn != 0) {
							if (outAddr->m_fqdn != 0) {
								HeapFree(outAddr->m_fqdn);
								outAddr->m_fqdn = 0;
							}
							outAddr->m_fqdn = parser->m_fqdn;
							parser->m_fqdn = 0;
							ret = 0;
						} else {
							ret = (int)0x8055A205u;
						}
					} else if (m_protocolVer == 0x10000) {
						ret = (int)0x8055A20Eu;
					} else if (parser->m_code == -1) {
						SceUInt32 mapped = (httpStatus >= 100 && httpStatus <= 599)
							? (static_cast<SceUInt32>(httpStatus) | 0x82F00000u)
							: 0x82FFFFFFu;
						ret = static_cast<int>(mapped);
					} else {
						int code = parser->m_code;
						SceUInt32 mapped = (code >= 0 && code <= 0x00BFFFFF)
							? (static_cast<SceUInt32>(code) | 0x82000000u)
							: 0x82FFFFFFu;
						ret = static_cast<int>(mapped);
					}
					break;
				}
			}
		}
	}

	if (parser != 0) {
		*outRetrySec = parser->m_retryInterval;
		delete parser;
	} else {
		*outRetrySec = 60;
	}
	HeapFree(buf);
	SceNpCommonPs4_6DA866D5(this, ret);
	return ret;
}

extern int GetPushProtocolType(void);

int ResolveServerAddr(void *httpClient, int httpTmplId, void *info, void *serverAddr, void *outRetrySec) {
	GetServerAddrTrans trans(GetAllocatorWithError(), info);
	int ret = trans.SendRequest(
		httpClient,
		reinterpret_cast<const void *>(static_cast<uintptr_t>(GetPushProtocolType())),
		reinterpret_cast<void *>(static_cast<uintptr_t>(httpTmplId)));
	if (ret < 0) {
		return ret;
	}
	ret = trans.ReceiveResponse(
		httpClient,
		static_cast<ServerAddr *>(serverAddr),
		static_cast<int *>(outRetrySec));
	return (ret < 0) ? ret : 0;
}

} /* namespace Push */
} /* namespace Np */
} /* namespace sce */
