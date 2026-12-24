/*
 * SceNpGameCustomDataDlgImpl (vs0:sys/external/libcdlg_game_custom_data_impl.suprx):
 * Shared internal base classes (StreamingJsonParser, GcdIoStream, GcdRequestBase,
 * GcdWebApiFile) split out so SNC emits the exact Sony C2Ev/D2Ev base constructors
 * and destructors called by the concrete request TUs.
 */
#ifndef GCD_IMPL_GCD_CORE_BASE_H
#define GCD_IMPL_GCD_CORE_BASE_H

#include <stddef.h>
#include <stdarg.h>
#include <stdint.h>
#include <scetypes.h>
#include <std/stdio.h>
#include <std/stdlib.h>
#include <std/string.h>
#include <common/shared_ptr.h>
#include <file/file.h>
#include "gcd_core.h"

namespace gcd_core {

class SceGcdCoreImpl;

enum JsonTokenKind {
	JSON_TOK_OBJ_BEGIN = 0,
	JSON_TOK_OBJ_END   = 1,
	JSON_TOK_ARR_BEGIN = 2,
	JSON_TOK_ARR_END   = 3,
	JSON_TOK_KEY       = 4,
	JSON_TOK_VALUE     = 5
};

enum JsonValKind {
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
	StreamingJsonParser();
	virtual ~StreamingJsonParser();
	virtual void OnJsonToken(const JsonToken *tok, void *ctx) = 0;

	void Feed(const char *buf, SceSize len, void *ctx);

private:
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

class NullIoStream : public GcdIoStream {
public:
	virtual ~NullIoStream() {}
	virtual SceInt32 Read(void *buf, SceSize size)
	{
		(void)buf;
		(void)size;
		return 0;
	}
	virtual SceInt32 Write(const void *buf, SceSize size)
	{
		(void)buf;
		return static_cast<SceInt32>(size);
	}
};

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
	virtual void SetFlags(SceUInt32 flags);
	virtual SceUInt32 GetFlags() const { return m_flags; }
	virtual SceInt32 SendBody();
	virtual SceInt32 ReceiveBody();

	virtual SceInt32 Read(void *buf, SceSize size);
	virtual SceInt32 Write(const void *buf, SceSize size);

	void CloseRequest();
	SceInt32 Abort();
	SceInt32 CreateWebRequest(SceInt32 libCtxId, SceGcdCoreImpl *core);
	SceInt32 GetHttpStatus(int *outStatus);
	SceInt32 GetContentLengthHeader(SceSize *outLen);
	SceInt32 GetContentTypeHeader(paf::string &outType);
	void InitEvent(GcdCallbackEvent *dst);
	void SetPathFmt(const char *fmt, ...);
	paf::common::SharedPtr<paf::File> CreateStreamFile();
	SceInt32 ReceiveToDataSource(const DataSource *dest);
	void DispatchEvent(const GcdCallbackEvent &ev);

protected:
	bool m_aborted;
	paf::string m_path;
	SceInt32 m_reqId;
	SceInt64 m_webReqId;
	SceGcdCoreImpl *m_core;
	SceUInt32 m_flags;
	SceSize m_sentBytes;
	Mutex m_sendSizeLock;
};

class GcdWebApiFile : public paf::File {
public:
	explicit GcdWebApiFile(GcdRequestBase *req);
	virtual ~GcdWebApiFile();

	virtual int32_t GetFileType() const { return 3; }
	virtual int32_t GetCapability() const;
	virtual int64_t GetFileSize() const;
	virtual int32_t Open(const OpenArg *arg);
	virtual int32_t OpenAsync(const OpenArg *arg);
	virtual int32_t Close();
	virtual int32_t CloseAsync();
	virtual bool IsOpened() const;
	virtual bool IsEof();
	virtual int32_t Abort();
	virtual int32_t Read(void *buf, size_t nbyte);
	virtual int32_t ReadAsync(void *buf, size_t nbyte);
	virtual int32_t Write(const void *buf, size_t nbyte);
	virtual int32_t WriteAsync(const void *buf, size_t nbyte);
	virtual int64_t Seek(int64_t offset, int32_t whence);
	virtual int32_t SeekAsync(int64_t offset, int32_t whence);
	virtual int32_t Flush();
	virtual int32_t FlushAsync();
	virtual int32_t WaitAsync(int64_t *result);
	virtual int32_t PollAsync(int64_t *result);

private:
	bool m_opened;
	SceInt32 m_totalSize;
	SceInt32 m_pos;
	IntrusivePtr<GcdRequestBase> m_req;
};

/* --- helpers shared by the requests and the data models --- */

struct FieldMaskEntry {
	SceUInt32 mask;
	const char *name;
};

struct JsonKeyState {
	const char *key;
	SceInt32 state;
};

void MatchJsonKey(const JsonToken *tok, SceInt32 *outState, const JsonKeyState *keys, SceSize count);
SceUInt64 ParseIsoDateToTick(const paf::string &iso);
const char *GetNpLanguageString(SceInt32 langId);
const char *GetNpSystemLanguage();
void GenerateMultipartBoundary(paf::string &outBoundary);
SceInt32 WriteStreamFormatted(char **scratch, SceSize *cap, GcdIoStream *stream, const char *fmt, ...);
SceInt32 WriteJsonEscaped(char *scratch, SceSize cap, GcdIoStream *stream, const char *str);
SceInt32 WriteMultipartBinaryPart(SceSize *totalBytes, char **scratch, SceSize *cap,
				  GcdIoStream *stream, const DataSource *src, SceSize chunkHint,
				  const char *boundary, const char *contentType,
				  const char *description, const char *disposition);
void BuildFieldsQuery(const FieldMaskEntry *entries, SceSize count, SceUInt32 fieldsMask,
		      paf::string &out);
PlatformBit ParsePlatformName(const char *str, SceSize len);
const char *FormatPlatformName(SceInt32 platform);
SceUInt32 CountUtf8Chars(const char *str, SceSize byteLen);
SceInt32 MapPushPlatformType(SceInt32 type);

} /* namespace gcd_core */

#endif /* GCD_IMPL_GCD_CORE_BASE_H */
