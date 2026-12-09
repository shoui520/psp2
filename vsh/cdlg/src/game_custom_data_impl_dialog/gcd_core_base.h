/*
 * SceNpGameCustomDataDlgImpl (vs0:sys/external/libcdlg_game_custom_data_impl.suprx):
 * Internal base classes (StreamingJsonParser, GcdIoStream, GcdRequestBase) shared
 * between gcd_core_base.cpp and gcd_core.cpp so cross-TU base C2/D2 entry points
 * are emitted and called authentically.
 */
#ifndef GCD_IMPL_GCD_CORE_BASE_H
#define GCD_IMPL_GCD_CORE_BASE_H

#include "gcd_core.h"

namespace gcd_core {

enum JsonTokenKind {
	JSON_TOK_OBJ_BEGIN = 0,
	JSON_TOK_OBJ_END   = 1,
	JSON_TOK_ARR_BEGIN = 2,
	JSON_TOK_ARR_END   = 3,
	JSON_TOK_KEY       = 4,
	JSON_TOK_VALUE     = 5
};

enum JsonValueKind {
	JSON_VAL_NONE   = 0,
	JSON_VAL_NULL   = 1,
	JSON_VAL_BOOL   = 2,
	JSON_VAL_NUMBER = 3,
	JSON_VAL_STRING = 4
};

struct JsonToken {
	SceInt32 tokenKind;
	SceInt32 valueKind;
	const char *data;
	SceSize length;
};

class StreamingJsonParser {
public:
	__attribute__((noinline)) StreamingJsonParser()
		: m_inString(false),
		  m_valKind(JSON_VAL_NONE),
		  m_prevChar('\0')
	{
	}
	virtual ~StreamingJsonParser();
	virtual void OnJsonToken(const JsonToken *tok, void *ctx) = 0;

	void Feed(const char *buf, SceSize len, void *ctx);

protected:
	bool m_inString;
	SceInt32 m_valKind;
	paf::string m_accum;
	char m_prevChar;
};

class GcdIoStream {
public:
	virtual ~GcdIoStream() {}
	virtual SceInt32 Read(void *buf, SceSize size) = 0;
	virtual SceInt32 Write(const void *buf, SceSize size) = 0;
};

class SceGcdCoreImpl;

class GcdRequestBase : public RefObj, public GcdIoStream {
public:
	GcdRequestBase();
	virtual ~GcdRequestBase();

	virtual SceInt32 Prepare() { return 0; }
	virtual SceInt32 GetKind() const = 0;
	virtual SceInt32 GetReqId() const { return m_reqId; }
	virtual SceNpWebApiHttpMethod GetMethod() const { return SCE_NP_WEBAPI_HTTP_METHOD_GET; }
	virtual const char *GetPath() const { return m_path.c_str(); }
	virtual SceSize GetContentLength() const { return 0; }
	virtual const char *GetContentType() const { return NULL; }
	virtual void SetFlags(SceUInt32 flags) { m_flags = flags; }
	virtual SceUInt32 GetFlags() const { return m_flags; }
	virtual SceInt32 SendBody() { return Write(NULL, 0); }
	virtual SceInt32 ReceiveBody() { return 0; }

	virtual SceInt32 Read(void *buf, SceSize size);
	virtual SceInt32 Write(const void *buf, SceSize size);

	void CloseRequest();
	SceInt32 Abort();
	SceInt32 CreateWebRequest(SceInt32 libCtxId, SceGcdCoreImpl *core);
	SceInt32 GetHttpStatus(int *outStatus);
	SceInt32 GetContentLengthHeader(SceSize *outLen);
	SceInt32 GetContentTypeHeader(paf::string &outType);
	void InitEvent(GcdCallbackEvent &ev);
	void DispatchEvent(const GcdCallbackEvent &ev);
	void SetPathFmt(const char *fmt, ...);
	SceInt32 ReceiveToDataSource(const DataSource *dest);
	paf::common::SharedPtr<paf::File> CreateStreamFile();

	bool m_aborted;
	paf::string m_path;
	SceInt32 m_reqId;
	SceInt64 m_webReqId;
	SceGcdCoreImpl *m_core;
	SceUInt32 m_flags;
	SceSize m_sentBytes;
	LwMutex m_sendSizeLock;
};

} /* namespace gcd_core */

#endif /* GCD_IMPL_GCD_CORE_BASE_H */
