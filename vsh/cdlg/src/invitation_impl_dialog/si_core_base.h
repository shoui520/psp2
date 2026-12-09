/*
 * SceInvitationDlgImplPlugin (vs0:sys/external/libcdlg_invitation_impl.suprx):
 * Shared internal base classes (StreamingJsonParser, SiIoStream, SiRequestBase,
 * SiWebApiFile) split out so SNC emits the exact Sony C2Ev/D2Ev base constructors
 * and destructors called by the concrete request TUs.
 */
#ifndef INVITATION_IMPL_SI_CORE_BASE_H
#define INVITATION_IMPL_SI_CORE_BASE_H

#include <stddef.h>
#include <stdarg.h>
#include <stdint.h>
#include <scetypes.h>
#include <std/stdio.h>
#include <std/stdlib.h>
#include <std/string.h>
#include <common/shared_ptr.h>
#include <file/file.h>
#include "si_core.h"

namespace si_core {

SceInt32 SiCoreCreateRequestViaOps(void *core, SceInt32 libCtxId,
				   const char *apiGroup, const char *path,
				   SceNpWebApiHttpMethod method,
				   const SceNpWebApiContentParameter *content,
				   const void *extraData, SceInt64 *outReqId);
void SiCoreInvokeCallback(void *core, const SiCallbackEvent &ev);

enum JsonTokenKind {
	JSON_TOK_OBJECT_BEGIN = 0,
	JSON_TOK_OBJECT_END   = 1,
	JSON_TOK_ARRAY_BEGIN  = 2,
	JSON_TOK_ARRAY_END    = 3,
	JSON_TOK_KEY          = 4,
	JSON_TOK_STRING       = 5,
	JSON_TOK_PRIMITIVE    = 6
};

enum JsonValKind {
	JSON_VAL_NONE   = 0,
	JSON_VAL_KEY    = 1,
	JSON_VAL_STRING = 2,
	JSON_VAL_PRIM   = 3
};

struct JsonToken {
	SceInt32 kind;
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

private:
	void EmitSimple(SceInt32 kind, void *ctx);
	void EmitAccum(SceInt32 kind, void *ctx);

	bool m_inString;
	SceInt32 m_valKind;
	paf::string m_accum;
	char m_prevChar;
};

class SiIoStream {
public:
	virtual ~SiIoStream() {}
	virtual SceInt32 Read(void *buf, SceSize size) = 0;
	virtual SceInt32 Write(const void *buf, SceSize size) = 0;
};

class NullIoStream : public SiIoStream {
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

class SiRequestBase : public RefObj, public SiIoStream {
public:
	SiRequestBase();
	virtual ~SiRequestBase();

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
	SceInt32 CreateWebRequest(SceInt32 libCtxId, void *core);
	SceInt32 GetHttpStatus(int *outStatus);
	SceInt32 GetContentLengthHeader(SceSize *outLen);
	SceInt32 GetContentTypeHeader(paf::string &outType);
	void InitEvent(SiCallbackEvent *dst);
	void SetPathFmt(const char *fmt, ...);
	paf::common::SharedPtr<paf::File> CreateStreamFile();
	__attribute__((always_inline)) inline SceInt32 ReadResponseToBuffer(char **outBuf, SceSize *outLen)
	{
		*outBuf = NULL;
		*outLen = 0;
		SceSize cap = 0x1000;
		char *buf = static_cast<char *>(CoreAlloc(cap));
		if (buf == NULL)
			return kErrOutOfMemory;

		SceSize total = 0;
		for (;;) {
			if (total + 0x400 > cap) {
				SceSize newCap = cap * 2;
				char *nb = static_cast<char *>(CoreAlloc(newCap));
				if (nb == NULL) {
					CoreFree(buf);
					return kErrOutOfMemory;
				}
				sce_paf_memcpy(nb, buf, total);
				CoreFree(buf);
				buf = nb;
				cap = newCap;
			}
			SceInt32 rd = Read(buf + total, cap - total);
			if (rd < 0) {
				CoreFree(buf);
				return rd;
			}
			if (rd == 0)
				break;
			total += static_cast<SceSize>(rd);
		}
		*outBuf = buf;
		*outLen = total;
		return 0;
	}
	SceInt32 SaveBinaryToDest(const DataSource *dest);
	void DispatchEvent(const SiCallbackEvent &ev);

protected:
	bool m_aborted;
	SceInt32 m_reqId;
	SceInt64 m_webReqId;
	void *m_core;
	paf::string m_path;
	SceUInt32 m_flags;
	SceSize m_sentBytes;
	LwMutex m_sendSizeLock;
};

class SiWebApiFile : public paf::File {
public:
	explicit SiWebApiFile(SiRequestBase *req);
	virtual ~SiWebApiFile()
	{
		Close();
	}

	virtual int32_t GetFileType() const { return 3; }
	virtual int32_t GetCapability() const { return 87; }
	virtual int64_t GetFileSize() const;
	virtual int32_t Open(const OpenArg *arg) { (void)arg; return 0; }
	virtual int32_t OpenAsync(const OpenArg *arg) { (void)arg; return 0; }
	virtual int32_t Close();
	virtual int32_t CloseAsync() { return static_cast<int32_t>(0x80AF5004u); }
	virtual bool IsOpened() const { return m_opened; }
	virtual bool IsEof() { return m_totalSize != 0 && m_pos >= m_totalSize; }
	virtual int32_t Abort();
	virtual int32_t Read(void *buf, size_t nbyte);
	virtual int32_t ReadAsync(void *buf, size_t nbyte) { (void)buf; (void)nbyte; return static_cast<int32_t>(0x80AF5004u); }
	virtual int32_t Write(const void *buf, size_t nbyte) { (void)buf; (void)nbyte; return static_cast<int32_t>(0x80AF5004u); }
	virtual int32_t WriteAsync(const void *buf, size_t nbyte) { (void)buf; (void)nbyte; return static_cast<int32_t>(0x80AF5004u); }
	virtual int64_t Seek(int64_t offset, int32_t whence);
	virtual int32_t SeekAsync(int64_t offset, int32_t whence) { (void)offset; (void)whence; return static_cast<int32_t>(0x80AF5004u); }
	virtual int32_t Flush() { return static_cast<int32_t>(0x80AF5004u); }
	virtual int32_t FlushAsync() { return static_cast<int32_t>(0x80AF5004u); }
	virtual int32_t WaitAsync(int64_t *result) { (void)result; return static_cast<int32_t>(0x80AF5004u); }
	virtual int32_t PollAsync(int64_t *result) { (void)result; return static_cast<int32_t>(0x80AF5004u); }

private:
	bool m_opened;
	SceSize m_totalSize;
	SceSize m_pos;
	IntrusivePtr<SiRequestBase> m_req;
};

} /* namespace si_core */

#endif /* INVITATION_IMPL_SI_CORE_BASE_H */
