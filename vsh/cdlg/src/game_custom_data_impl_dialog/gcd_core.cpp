/*
 * SceNpGameCustomDataDlgImpl (vs0:sys/external/libcdlg_game_custom_data_impl.suprx):
 * Core backend: sync primitives (LwMutex/Sema/ScopedLock), IoFile, UTF conversion,
 * streaming JSON parser/escaper, multipart/mixed builder, GcdWebApiFile, and
 * SceGcdCoreImpl WebAPI worker thread.
 */
#include <stddef.h>
#include <stdarg.h>
#include <string.h>
#include <stdlib.h>
#include <scetypes.h>
#include <kernel/iofilemgr.h>
#include <kernel/threadmgr.h>
#include <kernel/processmgr.h>
#include <rtc.h>
#include <np/np_webapi.h>
#include <std/stdio.h>
#include <std/stdlib.h>
#include <std/string.h>
#include <common/char_encoding.h>
#include "gcd_common.h"

namespace gcd_core {

namespace {

static void *(*s_coreMalloc)(SceSize) = sce_paf_malloc;
static void (*s_coreFree)(void *) = sce_paf_free;

/* Error mapping for kernel sync primitives */
static SceInt32 MapKernelSyncError(SceInt32 err)
{
	switch (err) {
	case SCE_OK:
		return 0;
	case (SceInt32)0x80010074u:
		return -4;
	case (SceInt32)0x8001008Cu:
		return -5;
	default:
		return -7;
	}
}

/* Boundary character set (67 chars matching 0x8104C5EC) */
static const char kBoundaryAlphabet[68] =
	"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz1234567890'+_-.";

/* Message field bitmask table (matching unk_81050D5C) */
struct FieldMaskEntry {
	SceUInt32 mask;
	const char *name;
};

static const FieldMaskEntry kMessageFieldMasks[6] = {
	{ 0x040u, "message" },
	{ 0x010u, "gameDataDetail" },
	{ 0x200u, "postType" },
	{ 0x020u, "npTitleDetail" },
	{ 0x080u, "toOnlineIds" },
	{ 0x100u, "attachmentDetail" }
};

struct JsonKeyState {
	const char *key;
	SceInt32 state;
};

static const JsonKeyState kMessageItemKeys[15] = {
	{ "itemId",             2 },
	{ "fromUser",           3 },
	{ "toOnlineIds",        5 },
	{ "transferredFromPS3", 6 },
	{ "seenFlag",           7 },
	{ "dataUsedFlag",       8 },
	{ "messageSubject",     9 },
	{ "receivedDate",       10 },
	{ "postType",           11 },
	{ "sentMessageId",      12 },
	{ "contentKeys",        13 },
	{ "message",            14 },
	{ "gameDataDetail",     15 },
	{ "npTitleDetail",      20 },
	{ "attachmentDetail",   26 }
};

static const JsonKeyState kListItemKeys[8] = {
	{ "itemId",             2 },
	{ "fromUser",           3 },
	{ "transferredFromPS3", 5 },
	{ "seenFlag",           6 },
	{ "dataUsedFlag",       7 },
	{ "receivedDate",       9 },
	{ "postType",           10 },
	{ "gameDataDetail",     11 }
};

static __attribute__((noinline)) SceUInt64 ParseIsoDateToTick(const paf::string &iso)
{
	SceRtcTick tick;
	tick.tick = 0;
	sceRtcParseDateTime(&tick, iso.c_str());
	return tick.tick;
}

static __attribute__((noinline)) SceInt32 ParsePlatformName(const char *str, SceSize len)
{
	if (sce_paf_strncmp(str, "PSVITA", len) == 0)
		return PLATFORM_PSVITA;
	if (sce_paf_strncmp(str, "PS4", len) == 0)
		return PLATFORM_PS4;
	if (sce_paf_strncmp(str, "PS3", len) == 0)
		return PLATFORM_PS3;
	return PLATFORM_NONE;
}

static __attribute__((noinline)) const char *FormatPlatformName(SceInt32 platform)
{
	if (platform > 2) {
		if (platform == PLATFORM_PS3)
			return "PS3";
	} else if (platform > 0) {
		return (platform <= 1) ? "PSVITA" : "PS4";
	}
	return "";
}

__attribute__((noinline)) static SceInt32 CountUtf8Chars(const char *str, SceSize byteLen)
{
	const char *end = str + byteLen;
	SceInt32 count = 0;
	while (str < end) {
		SceUInt8 ch = static_cast<SceUInt8>(*str);
		SceInt32 lead = 0;
		while ((ch & 0x80u) != 0 && lead < 8) {
			ch = static_cast<SceUInt8>(ch << 1);
			++lead;
		}
		if (lead == 0)
			lead = 1;
		str += lead;
		++count;
	}
	return count;
}

__attribute__((noinline)) static SceInt32 MapPushPlatformType(SceInt32 raw)
{
	if (raw > 1) {
		if (raw <= 2)
			return PLATFORM_PSVITA;
		if (raw <= 3)
			return PLATFORM_PS4;
	} else if (raw > 0) {
		return PLATFORM_PS3;
	}
	return PLATFORM_NONE;
}

static void BuildFieldsQuery(const FieldMaskEntry *entries, SceSize count,
			     SceUInt32 mask, paf::string &out)
{
	if ((mask & 1u) == 0)
		out.assign("@default", sce_paf_strlen("@default"));

	for (SceSize i = 0; i < count; ++i) {
		if ((mask & entries[i].mask) == entries[i].mask) {
			const char *sep = out.empty() ? "" : ",";
			paf::string part = FormatString("%s%s", sep, entries[i].name);
			out.append(part);
		}
	}
}

/* --- Streaming JSON token parser (0x81035c90..0x810363f0) --- */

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

static __attribute__((noinline)) bool MatchJsonKey(const JsonToken *tok, SceInt32 *outState,
			 const JsonKeyState *table, SceSize count)
{
	for (SceSize i = 0; i < count; ++i) {
		SceSize keyLen = sce_paf_strlen(table[i].key);
		SceSize cmpLen = (keyLen >= tok->length) ? keyLen : tok->length;
		if (sce_paf_strncmp(tok->data, table[i].key, cmpLen) == 0) {
			*outState = table[i].state;
			return true;
		}
	}
	return false;
}

class StreamingJsonParser {
public:
	__attribute__((noinline)) StreamingJsonParser()
		: m_inString(false),
		  m_valKind(JSON_VAL_NONE),
		  m_prevChar('\0')
	{
	}

	virtual ~StreamingJsonParser() {}
	virtual void OnJsonToken(const JsonToken *tok, void *ctx) = 0;

	void Feed(const char *buf, SceSize len, void *ctx)
	{
		const char *cur = buf;
		const char *end = buf + len;
		const char *segStart = buf;

		while (cur < end && cur != NULL) {
			char ch = *cur;
			if (m_inString) {
				if (ch == '"' && m_prevChar != '\\') {
					if (cur > segStart)
						m_accum.append(segStart, static_cast<SceSize>(cur - segStart));
					m_inString = false;
					segStart = cur + 1;
				}
				m_prevChar = ch;
				++cur;
				continue;
			}

			switch (ch) {
			case ' ':
			case '\t':
			case '\r':
			case '\n':
				if (cur > segStart)
					m_accum.append(segStart, static_cast<SceSize>(cur - segStart));
				segStart = cur + 1;
				break;
			case '{': {
				JsonToken tok;
				sce_paf_memset(&tok, 0, sizeof(tok));
				tok.tokenKind = JSON_TOK_OBJ_BEGIN;
				OnJsonToken(&tok, ctx);
				segStart = cur + 1;
				break;
			}
			case '[': {
				JsonToken tok;
				sce_paf_memset(&tok, 0, sizeof(tok));
				tok.tokenKind = JSON_TOK_ARR_BEGIN;
				OnJsonToken(&tok, ctx);
				segStart = cur + 1;
				break;
			}
			case ':': {
				JsonToken tok;
				tok.tokenKind = JSON_TOK_KEY;
				tok.valueKind = JSON_VAL_STRING;
				tok.data = m_accum.c_str();
				tok.length = m_accum.size();
				OnJsonToken(&tok, ctx);
				m_accum.assign(NULL, 0);
				m_valKind = JSON_VAL_NUMBER;
				segStart = cur + 1;
				break;
			}
			case '"': {
				m_valKind = JSON_VAL_STRING;
				m_accum.assign(NULL, 0);
				m_inString = true;
				const char *strStart = cur + 1;
				char prev = m_prevChar;
				++cur;
				while (cur < end) {
					if (*cur == '"' && prev != '\\') {
						if (cur > strStart) {
							m_accum.append(strStart,
								       static_cast<SceSize>(cur - strStart));
						}
						m_inString = false;
						segStart = cur + 1;
						break;
					}
					prev = *cur++;
					m_prevChar = prev;
				}
				if (m_inString) {
					if (cur > strStart) {
						m_accum.append(strStart,
							       static_cast<SceSize>(cur - strStart));
					}
					m_prevChar = *(end - 1);
					return;
				}
				break;
			}
			case ',':
			case ']':
			case '}': {
				if (cur > segStart)
					m_accum.append(segStart, static_cast<SceSize>(cur - segStart));
				if (m_valKind != JSON_VAL_NONE) {
					JsonToken tok;
					sce_paf_memset(&tok, 0, sizeof(tok));
					tok.tokenKind = JSON_TOK_VALUE;
					tok.valueKind = m_valKind;
					if (m_valKind == JSON_VAL_STRING) {
						UnescapeJsonRange(m_accum.c_str(),
								  m_accum.c_str() + m_accum.size(),
								  m_accum);
					}
					tok.data = m_accum.c_str();
					tok.length = m_accum.size();
					OnJsonToken(&tok, ctx);
				}
				m_accum.assign(NULL, 0);
				m_valKind = JSON_VAL_NONE;
				if (ch == '}') {
					JsonToken tok;
					sce_paf_memset(&tok, 0, sizeof(tok));
					tok.tokenKind = JSON_TOK_OBJ_END;
					OnJsonToken(&tok, ctx);
				} else if (ch == ']') {
					JsonToken tok;
					sce_paf_memset(&tok, 0, sizeof(tok));
					tok.tokenKind = JSON_TOK_ARR_END;
					OnJsonToken(&tok, ctx);
				}
				segStart = cur + 1;
				break;
			}
			case 't':
			case 'f':
				if (m_valKind == JSON_VAL_NONE) {
					m_valKind = JSON_VAL_BOOL;
					segStart = cur;
				}
				break;
			case 'n':
				if (m_valKind == JSON_VAL_NONE) {
					m_valKind = JSON_VAL_NULL;
					segStart = cur;
				}
				break;
			case '0': case '1': case '2': case '3': case '4':
			case '5': case '6': case '7': case '8': case '9':
				if (m_valKind == JSON_VAL_NONE) {
					m_valKind = JSON_VAL_NUMBER;
					segStart = cur;
				}
				break;
			default:
				break;
			}

			m_prevChar = *cur++;
		}

		if (cur > segStart)
			m_accum.append(segStart, static_cast<SceSize>(cur - segStart));
	}

private:
	bool m_inString;
	SceInt32 m_valKind;
	paf::string m_accum;
	char m_prevChar;
};

/* --- Streaming IO interface & multipart/mixed encoder (0x81034af8..0x810350cc) --- */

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
		return static_cast<SceInt32>(size);
	}
	virtual SceInt32 Write(const void *buf, SceSize size)
	{
		(void)buf;
		return static_cast<SceInt32>(size);
	}
};

static SceInt32 WriteStreamFormatted(char **scratch, SceSize *cap, GcdIoStream *stream,
				     const char *fmt, ...)
{
	va_list ap;
	va_start(ap, fmt);
	int needed = sce_paf_vsnprintf(NULL, 0, fmt, ap);
	va_end(ap);
	if (needed < 0)
		return needed;

	SceSize req = static_cast<SceSize>(needed);
	if (*scratch == NULL)
		return static_cast<SceInt32>(req);

	if (*cap < req) {
		*cap = req + 1;
		*scratch = static_cast<char *>(sce_paf_realloc(*scratch, *cap));
	}
	va_start(ap, fmt);
	sce_paf_vsnprintf(*scratch, *cap, fmt, ap);
	va_end(ap);

	SceInt32 ret = stream->Write(*scratch, req);
	return (ret == 0) ? static_cast<SceInt32>(req) : ret;
}

static SceInt32 WriteStreamJsonEscaped(char *scratch, SceSize cap, GcdIoStream *stream,
				       const char *str)
{
	if (str == NULL)
		return 0;
	SceSize len = sce_paf_strlen(str);
	if (len == 0)
		return 0;

	if (scratch == NULL) {
		SceSize total = 0;
		for (SceSize i = 0; i < len; ) {
			unsigned char ch = static_cast<unsigned char>(str[i]);
			if (ch >= 0x80u) {
				SceSize lead = 0;
				unsigned char tmp = ch;
				while ((tmp & 0x80u) != 0 && lead < 8) {
					tmp = static_cast<unsigned char>(tmp << 1);
					++lead;
				}
				if (lead > 1) {
					total += lead;
					i += lead;
					continue;
				}
			}
			++i;
			switch (ch) {
			case '"': case '/': case '\\':
			case '\b': case '\t': case '\n': case '\f': case '\r':
				total += 2;
				break;
			default:
				total += 1;
				break;
			}
		}
		return static_cast<SceInt32>(total);
	}

	SceSize totalWritten = 0;
	SceSize pos = 0;
	SceSize flushThresh = (cap > 3) ? (cap - 3) : 1;

	for (SceSize i = 0; i < len; ++i) {
		unsigned char ch = static_cast<unsigned char>(str[i]);
		if (ch >= 0x80u) {
			SceSize lead = 0;
			unsigned char tmp = ch;
			while ((tmp & 0x80u) != 0 && lead < 8) {
				tmp = static_cast<unsigned char>(tmp << 1);
				++lead;
			}
			if (lead == 2 && i + 1 < len) {
				scratch[pos++] = str[i++];
				scratch[pos++] = str[i];
			} else if (lead == 3 && i + 2 < len) {
				scratch[pos++] = str[i++];
				scratch[pos++] = str[i++];
				scratch[pos++] = str[i];
			} else if (lead == 0) {
				/* invalid byte skipped */
			} else {
				scratch[pos++] = str[i];
			}
		} else {
			switch (ch) {
			case '"':
			case '/':
			case '\\':
				scratch[pos++] = '\\';
				scratch[pos++] = static_cast<char>(ch);
				break;
			case '\r':
				scratch[pos++] = '\\';
				scratch[pos++] = 'r';
				break;
			case '\n':
				scratch[pos++] = '\\';
				scratch[pos++] = 'n';
				break;
			case '\t':
				scratch[pos++] = '\\';
				scratch[pos++] = 't';
				break;
			case '\f':
			case '\b':
				scratch[pos++] = '\\';
				scratch[pos++] = 'f';
				break;
			default:
				scratch[pos++] = static_cast<char>(ch);
				break;
			}
		}

		if (pos >= flushThresh) {
			SceInt32 wr = stream->Write(scratch, pos);
			if (wr < 0)
				return wr;
			totalWritten += pos;
			pos = 0;
		}
	}

	if (pos > 0) {
		SceInt32 wr = stream->Write(scratch, pos);
		if (wr < 0)
			return wr;
		totalWritten += pos;
	}
	return static_cast<SceInt32>(totalWritten);
}

static __attribute__((noinline)) SceInt32 WriteDataSourcePayload(char **scratch, SceSize *cap, GcdIoStream *stream,
				       const DataSource *src, SceSize chunkHint, SceSize totalSize)
{
	SceSize chunkSize = (chunkHint + 127u) & ~127u;
	if (chunkSize < 1024u)
		chunkSize = 1024u;

	if (src->type == DATA_SOURCE_FILE) {
		if (*scratch != NULL) {
			IoFile file;
			if (file.Open(static_cast<const char *>(src->ptr), 0) == 0)
				return kErrIoFailed;
			SceSize totalRead = 0;
			for (;;) {
				SceSSize n = file.Read(*scratch, *cap);
				if (n == 0)
					break;
				if (n < 0)
					return kErrIoFailed;
				SceInt32 wr = stream->Write(*scratch, static_cast<SceSize>(n));
				if (wr < 0)
					return wr;
				totalRead += static_cast<SceSize>(n);
			}
			if (totalRead != totalSize)
				return kErrIoFailed;
		}
		return static_cast<SceInt32>(totalSize);
	}

	if (src->type == DATA_SOURCE_MEMORY && totalSize != 0) {
		const SceUInt8 *base = static_cast<const SceUInt8 *>(src->ptr);
		SceSize remaining = totalSize;
		while (remaining > 0) {
			SceSize step = (remaining > chunkSize) ? chunkSize : remaining;
			SceInt32 wr = stream->Write(base + (src->size - remaining), step);
			if (wr < 0)
				return wr;
			remaining -= step;
		}
	}
	return static_cast<SceInt32>(totalSize);
}

static SceSize GetDataSourceSize(const DataSource *src)
{
	if (src == NULL)
		return 0;
	if (src->type == DATA_SOURCE_MEMORY)
		return src->size;
	if (src->type == DATA_SOURCE_FILE) {
		SceSize sz = 0;
		paf::string path(src->ptr != NULL ? static_cast<const char *>(src->ptr) : "");
		GetFileSizePath(path, &sz);
		return sz;
	}
	return 0;
}

static bool IsValidDataSource(const DataSource *src)
{
	if (src == NULL)
		return false;
	if (src->type == DATA_SOURCE_MEMORY)
		return src->ptr != NULL && src->size != 0;
	if (src->type == DATA_SOURCE_FILE) {
		SceSize sz = 0;
		paf::string path(src->ptr != NULL ? static_cast<const char *>(src->ptr) : "");
		return GetFileSizePath(path, &sz) && sz != 0;
	}
	return false;
}

static SceInt32 WriteMultipartBinaryPart(SceSize *totalBytes, char **scratch, SceSize *cap,
					 GcdIoStream *stream, const DataSource *src,
					 SceSize chunkHint, const char *boundary,
					 const char *contentType, const char *description,
					 const char *disposition)
{
	SceSize dataSize = 0;
	if (src->type == DATA_SOURCE_MEMORY) {
		dataSize = src->size;
	} else if (src->type == DATA_SOURCE_FILE) {
		paf::string path(src->ptr != NULL ? static_cast<const char *>(src->ptr) : "");
		if (!GetFileSizePath(path, &dataSize) || dataSize == 0)
			return kErrIoFailed;
	} else {
		return kErrInvalidArg;
	}

	if (dataSize == 0)
		return 0;

	SceInt32 ret = WriteStreamFormatted(scratch, cap, stream, "--%s\r\n", boundary);
	if (ret < 0)
		return ret;
	*totalBytes += static_cast<SceSize>(ret);

	if (contentType != NULL) {
		ret = WriteStreamFormatted(scratch, cap, stream, "Content-Type: %s\r\n", contentType);
		if (ret < 0)
			return ret;
		*totalBytes += static_cast<SceSize>(ret);
	}
	if (description != NULL) {
		ret = WriteStreamFormatted(scratch, cap, stream, "Content-Description: %s\r\n", description);
		if (ret < 0)
			return ret;
		*totalBytes += static_cast<SceSize>(ret);
	}
	if (disposition != NULL) {
		ret = WriteStreamFormatted(scratch, cap, stream, "Content-Disposition: %s\r\n", disposition);
		if (ret < 0)
			return ret;
		*totalBytes += static_cast<SceSize>(ret);
	}

	ret = WriteStreamFormatted(scratch, cap, stream, "Content-Length: %u\r\n",
				   static_cast<unsigned int>(dataSize));
	if (ret < 0)
		return ret;
	*totalBytes += static_cast<SceSize>(ret);

	ret = WriteStreamFormatted(scratch, cap, stream, "\r\n");
	if (ret < 0)
		return ret;
	*totalBytes += static_cast<SceSize>(ret);

	ret = WriteDataSourcePayload(scratch, cap, stream, src, chunkHint, dataSize);
	if (ret < 0)
		return ret;
	*totalBytes += dataSize;

	ret = WriteStreamFormatted(scratch, cap, stream, "\r\n");
	if (ret >= 0)
		*totalBytes += static_cast<SceSize>(ret);
	return ret;
}

static SceInt32 EncodeSendMultipart(SceSize *totalBytes, char **scratch, SceSize *cap,
				    GcdIoStream *stream, const char *boundary,
				    const IGcdSendParam *param, SceSize chunkHint,
				    const char *onlineId, bool forward)
{
	if (stream == NULL)
		return kErrOutOfMemory;

	SceInt32 ret = WriteStreamFormatted(scratch, cap, stream, "--%s\r\n", boundary);
	if (ret < 0) return ret;
	*totalBytes += static_cast<SceSize>(ret);

	ret = WriteStreamFormatted(scratch, cap, stream,
				   "Content-Type: application/json; charset=utf-8\r\n");
	if (ret < 0) return ret;
	*totalBytes += static_cast<SceSize>(ret);

	ret = WriteStreamFormatted(scratch, cap, stream, "Content-Description: message\r\n");
	if (ret < 0) return ret;
	*totalBytes += static_cast<SceSize>(ret);

	ret = WriteStreamFormatted(scratch, cap, stream, "\r\n");
	if (ret < 0) return ret;
	*totalBytes += static_cast<SceSize>(ret);

	ret = WriteStreamFormatted(scratch, cap, stream, "{");
	if (ret < 0) return ret;
	*totalBytes += static_cast<SceSize>(ret);

	SceSize recCount = param->GetRecipientCount();
	if (recCount == 0)
		return kErrInvalidArg;

	ret = WriteStreamFormatted(scratch, cap, stream, "\"to\":[");
	if (ret < 0) return ret;
	*totalBytes += static_cast<SceSize>(ret);

	for (SceSize i = 0; i < recCount; ++i) {
		const char *rec = param->GetRecipient(i);
		if (rec == NULL || sce_paf_strlen(rec) > 16u)
			return kErrInvalidArg;
		const char *comma = (i + 1 < recCount) ? "," : "";
		ret = WriteStreamFormatted(scratch, cap, stream, "\"%s\"%s", rec, comma);
		if (ret < 0) return ret;
		*totalBytes += static_cast<SceSize>(ret);
	}

	ret = WriteStreamFormatted(scratch, cap, stream, "],");
	if (ret < 0) return ret;
	*totalBytes += static_cast<SceSize>(ret);

	ret = WriteStreamFormatted(scratch, cap, stream, "\"item\":{");
	if (ret < 0) return ret;
	*totalBytes += static_cast<SceSize>(ret);

	const char *msg = param->GetMessage();
	if (msg != NULL) {
		if (CountUtf8Chars(msg, sce_paf_strlen(msg)) > 512)
			return kErrTooLarge;
		ret = WriteStreamFormatted(scratch, cap, stream, "\"message\":\"");
		if (ret < 0) return ret;
		*totalBytes += static_cast<SceSize>(ret);

		ret = WriteStreamJsonEscaped(*scratch, *cap, stream, msg);
		if (ret < 0) return ret;
		*totalBytes += static_cast<SceSize>(ret);

		ret = WriteStreamFormatted(scratch, cap, stream, "\"");
		if (ret < 0) return ret;
		*totalBytes += static_cast<SceSize>(ret);
	}

	ret = WriteStreamFormatted(scratch, cap, stream, ",\"gameDataDetail\":{");
	if (ret < 0) return ret;
	*totalBytes += static_cast<SceSize>(ret);

	const char *dataName = param->GetDataName();
	if (dataName != NULL) {
		if (CountUtf8Chars(dataName, sce_paf_strlen(dataName)) > 64)
			return kErrTooLarge;
		ret = WriteStreamFormatted(scratch, cap, stream, "\"dataName\":\"");
		if (ret < 0) return ret;
		*totalBytes += static_cast<SceSize>(ret);

		ret = WriteStreamJsonEscaped(*scratch, *cap, stream, dataName);
		if (ret < 0) return ret;
		*totalBytes += static_cast<SceSize>(ret);

		ret = WriteStreamFormatted(scratch, cap, stream, "\",");
		if (ret < 0) return ret;
		*totalBytes += static_cast<SceSize>(ret);
	}

	SceSize locNameCount = param->GetLocalizedDataNameCount();
	if (locNameCount != 0) {
		ret = WriteStreamFormatted(scratch, cap, stream, "\"localizedDataNames\":[");
		if (ret < 0) return ret;
		*totalBytes += static_cast<SceSize>(ret);

		for (SceSize i = 0; i < locNameCount; ++i) {
			const char *val = param->GetLocalizedDataName(i);
			SceSize valLen = (val != NULL) ? sce_paf_strlen(val) : 0;
			if (CountUtf8Chars(val, valLen) > 64)
				return kErrTooLarge;
			const char *langStr = GetNpLanguageString(param->GetLocalizedDataNameLang(i));
			ret = WriteStreamFormatted(scratch, cap, stream,
						   "{\"npLanguage\":\"%s\",\"dataName\":\"", langStr);
			if (ret < 0) return ret;
			*totalBytes += static_cast<SceSize>(ret);

			ret = WriteStreamJsonEscaped(*scratch, *cap, stream, val);
			if (ret < 0) return ret;
			*totalBytes += static_cast<SceSize>(ret);

			const char *comma = (i + 1 < locNameCount) ? "," : "";
			ret = WriteStreamFormatted(scratch, cap, stream, "\"}%s", comma);
			if (ret < 0) return ret;
			*totalBytes += static_cast<SceSize>(ret);
		}
		ret = WriteStreamFormatted(scratch, cap, stream, "],");
		if (ret < 0) return ret;
		*totalBytes += static_cast<SceSize>(ret);
	}

	const char *dataDesc = param->GetDataDescription();
	if (dataDesc != NULL) {
		if (CountUtf8Chars(dataDesc, sce_paf_strlen(dataDesc)) > 512)
			return kErrTooLarge;
		ret = WriteStreamFormatted(scratch, cap, stream, "\"dataDescription\":\"");
		if (ret < 0) return ret;
		*totalBytes += static_cast<SceSize>(ret);

		ret = WriteStreamJsonEscaped(*scratch, *cap, stream, dataDesc);
		if (ret < 0) return ret;
		*totalBytes += static_cast<SceSize>(ret);

		ret = WriteStreamFormatted(scratch, cap, stream, "\",");
		if (ret < 0) return ret;
		*totalBytes += static_cast<SceSize>(ret);
	}

	SceSize locDescCount = param->GetLocalizedDataDescCount();
	if (locDescCount != 0) {
		ret = WriteStreamFormatted(scratch, cap, stream, "\"localizedDataDescriptions\":[");
		if (ret < 0) return ret;
		*totalBytes += static_cast<SceSize>(ret);

		for (SceSize i = 0; i < locDescCount; ++i) {
			const char *val = param->GetLocalizedDataDesc(i);
			SceSize valLen = (val != NULL) ? sce_paf_strlen(val) : 0;
			if (CountUtf8Chars(val, valLen) > 512)
				return kErrTooLarge;
			const char *langStr = GetNpLanguageString(param->GetLocalizedDataDescLang(i));
			ret = WriteStreamFormatted(scratch, cap, stream,
						   "{\"npLanguage\":\"%s\",\"dataDescription\":\"",
						   langStr);
			if (ret < 0) return ret;
			*totalBytes += static_cast<SceSize>(ret);

			ret = WriteStreamJsonEscaped(*scratch, *cap, stream, val);
			if (ret < 0) return ret;
			*totalBytes += static_cast<SceSize>(ret);

			const char *comma = (i + 1 < locDescCount) ? "," : "";
			ret = WriteStreamFormatted(scratch, cap, stream, "\"}%s", comma);
			if (ret < 0) return ret;
			*totalBytes += static_cast<SceSize>(ret);
		}
		ret = WriteStreamFormatted(scratch, cap, stream, "],");
		if (ret < 0) return ret;
		*totalBytes += static_cast<SceSize>(ret);
	}

	ret = WriteStreamFormatted(scratch, cap, stream, "\"expireMinutes\":\"%d\",",
				   param->GetExpireMinutes());
	if (ret < 0) return ret;
	*totalBytes += static_cast<SceSize>(ret);

	SceSize platCount = param->GetAvailablePlatformCount();
	if (platCount == 0)
		return kErrInvalidArg;

	ret = WriteStreamFormatted(scratch, cap, stream, "\"availablePlatforms\":[");
	if (ret < 0) return ret;
	*totalBytes += static_cast<SceSize>(ret);

	for (SceSize i = 0; i < platCount; ++i) {
		const char *platStr = FormatPlatformName(param->GetAvailablePlatform(i));
		const char *comma = (i + 1 < platCount) ? "," : "";
		ret = WriteStreamFormatted(scratch, cap, stream, "\"%s\"%s", platStr, comma);
		if (ret < 0) return ret;
		*totalBytes += static_cast<SceSize>(ret);
	}

	ret = WriteStreamFormatted(scratch, cap, stream, "]");
	if (ret < 0) return ret;
	*totalBytes += static_cast<SceSize>(ret);

	ret = WriteStreamFormatted(scratch, cap, stream, "}");
	if (ret < 0) return ret;
	*totalBytes += static_cast<SceSize>(ret);

	if (param->GetAttachmentType() == ATTACH_TYPE_URL) {
		const DataSource *urlSrc = param->GetDataSource();
		ret = WriteStreamFormatted(scratch, cap, stream, ",\"attachmentDetail\":{");
		if (ret < 0) return ret;
		*totalBytes += static_cast<SceSize>(ret);

		ret = WriteStreamFormatted(scratch, cap, stream, "\"type\":\"url\",");
		if (ret < 0) return ret;
		*totalBytes += static_cast<SceSize>(ret);

		const char *urlStr = (urlSrc != NULL) ? static_cast<const char *>(urlSrc->ptr) : NULL;
		if (urlStr == NULL || sce_paf_strlen(urlStr) > 1128u)
			return kErrInvalidArg;

		ret = WriteStreamFormatted(scratch, cap, stream, "\"value\":\"%s\"", urlStr);
		if (ret < 0) return ret;
		*totalBytes += static_cast<SceSize>(ret);

		if (param->GetWithItemId()) {
			ret = WriteStreamFormatted(scratch, cap, stream, ",\"withItemId\":true");
			if (ret < 0) return ret;
			*totalBytes += static_cast<SceSize>(ret);
		}

		ret = WriteStreamFormatted(scratch, cap, stream, "}");
		if (ret < 0) return ret;
		*totalBytes += static_cast<SceSize>(ret);
	}

	ret = WriteStreamFormatted(scratch, cap, stream, "}");
	if (ret < 0) return ret;
	*totalBytes += static_cast<SceSize>(ret);

	if (forward) {
		SceUInt8 ctxBuf[8];
		char idBuf[20];
		char tokenBuf[1040];
		sce_paf_memset(ctxBuf, 0, sizeof(ctxBuf));
		sce_paf_memset(idBuf, 0, sizeof(idBuf));
		sce_paf_strncpy(idBuf, onlineId, 16u);
		sce_paf_memset(tokenBuf, 0, sizeof(tokenBuf));

		int handle = SceNpCommonPs4_639086A3(ctxBuf);
		if (handle < 0)
			return handle;
		int tokRet = SceNpCommonPs4_13798894(handle, idBuf, tokenBuf, 0);
		SceNpCommonPs4_530CAFDA(handle);
		if (tokRet < 0)
			return tokRet;
		if (sce_paf_strlen(tokenBuf) != 0) {
			ret = WriteStreamFormatted(scratch, cap, stream, ",\"token\":\"%s\"", tokenBuf);
			if (ret < 0) return ret;
			*totalBytes += static_cast<SceSize>(ret);
		}
	}

	ret = WriteStreamFormatted(scratch, cap, stream, "}");
	if (ret < 0) return ret;
	*totalBytes += static_cast<SceSize>(ret);

	ret = WriteStreamFormatted(scratch, cap, stream, "\r\n");
	if (ret < 0) return ret;
	*totalBytes += static_cast<SceSize>(ret);

	if (param->GetAttachmentType() == ATTACH_TYPE_GAME_DATA) {
		const DataSource *dataSrc = param->GetDataSource();
		if (dataSrc != NULL) {
			WriteMultipartBinaryPart(totalBytes, scratch, cap, stream, dataSrc,
						 chunkHint, boundary,
						 "application/octet-stream",
						 "game-data-binary-0", "attachment");
		}
	}

	const DataSource *thumbSrc = param->GetThumbnailSource();
	if (thumbSrc != NULL) {
		SceInt32 thumbFmt = param->GetThumbnailFormat();
		if (thumbFmt <= 0 || thumbFmt > 2)
			return kErrInvalidArg;
		const char *mime = (thumbFmt == 1) ? "image/jpeg" : "image/png";
		WriteMultipartBinaryPart(totalBytes, scratch, cap, stream, thumbSrc,
					 chunkHint, boundary, mime,
					 "game-data-thumbnail-0", "attachment");
	}

	ret = WriteStreamFormatted(scratch, cap, stream, "--%s--", boundary);
	if (ret < 0) return ret;
	*totalBytes += static_cast<SceSize>(ret);

	ret = WriteStreamFormatted(scratch, cap, stream, "\r\n");
	if (ret < 0) return ret;
	*totalBytes += static_cast<SceSize>(ret);
	return 0;
}

/* --- Push notification event object (0x81031818..0x8103192c) --- */

class GcdPushEventBase {
public:
	virtual ~GcdPushEventBase() {}
	virtual const char *GetFromOnlineId() const = 0;
	virtual SceInt32 GetFromPlatform() const = 0;
	virtual const char *GetToOnlineId() const = 0;
	virtual SceInt32 GetToPlatform() const = 0;
};

struct PushUserInfo {
	char onlineId[20];
	SceInt32 platformType;
};

class GcdPushEvent : public GcdPushEventBase {
public:
	__attribute__((noinline)) GcdPushEvent(const char *service, const PushUserInfo *fromUser,
					       const PushUserInfo *toUser)
		: m_fromPlatform(0), m_toPlatform(0)
	{
		(void)service;
		if (fromUser != NULL) {
			m_fromOnlineId.assign(fromUser->onlineId,
					      sce_paf_strlen(fromUser->onlineId));
			m_fromPlatform = MapPushPlatformType(fromUser->platformType);
		}
		if (toUser != NULL) {
			m_toOnlineId.assign(toUser->onlineId,
					    sce_paf_strlen(toUser->onlineId));
			m_toPlatform = MapPushPlatformType(toUser->platformType);
		}
	}

	virtual ~GcdPushEvent() {}

	virtual const char *GetFromOnlineId() const { return m_fromOnlineId.c_str(); }
	virtual SceInt32 GetFromPlatform() const { return m_fromPlatform; }
	virtual const char *GetToOnlineId() const { return m_toOnlineId.c_str(); }
	virtual SceInt32 GetToPlatform() const { return m_toPlatform; }

	paf::string m_fromOnlineId;
	SceInt32 m_fromPlatform;
	paf::string m_toOnlineId;
	SceInt32 m_toPlatform;
};

/* --- Request hierarchy (0x8103192c..0x81034534) --- */

class SceGcdCoreImpl;

class GcdRequestBase : public RefObj, public GcdIoStream {
public:
	__attribute__((noinline)) GcdRequestBase()
		: m_aborted(false),
		  m_reqId(static_cast<SceInt32>(reinterpret_cast<uintptr_t>(this) & 0x7FFFFFFFu)),
		  m_webReqId(-1),
		  m_core(NULL),
		  m_flags(0),
		  m_sentBytes(0)
	{
		m_sendSizeLock.Create("SceGcdCoreSendSizeLock");
	}

	__attribute__((noinline)) virtual ~GcdRequestBase()
	{
		CloseRequest();
		m_sendSizeLock.Destroy();
	}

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

	virtual SceInt32 Read(void *buf, SceSize size)
	{
		return sceNpWebApiReadData(m_webReqId, buf, size);
	}

	virtual SceInt32 Write(const void *buf, SceSize size);

	__attribute__((noinline)) void CloseRequest()
	{
		if (m_webReqId >= 0) {
			sceNpWebApiDeleteRequest(m_webReqId);
			m_webReqId = -1;
		}
	}

	__attribute__((noinline)) SceInt32 Abort()
	{
		if (GetContentLength() != 0) {
			ScopedLock lock(&m_sendSizeLock);
			if (m_sentBytes + 2 == GetContentLength() || m_sentBytes == GetContentLength())
				return 0;
			m_aborted = true;
			return sceNpWebApiAbortRequest(m_webReqId);
		}
		m_aborted = true;
		return sceNpWebApiAbortRequest(m_webReqId);
	}

	SceInt32 CreateWebRequest(SceInt32 libCtxId, SceGcdCoreImpl *core);

	__attribute__((noinline)) SceInt32 GetHttpStatus(int *outStatus)
	{
		return sceNpWebApiGetHttpStatusCode(m_webReqId, outStatus);
	}

	__attribute__((noinline)) SceInt32 GetContentLengthHeader(SceSize *outLen)
	{
		*outLen = 0;
		SceSize hdrLen = 0;
		SceInt32 ret = sceNpWebApiGetHttpResponseHeaderValueLength(
			m_webReqId, "Content-Length", &hdrLen);
		if (ret >= 0) {
			char *buf = static_cast<char *>(sce_paf_malloc(hdrLen + 1));
			if (buf != NULL) {
				sce_paf_memset(buf, 0, hdrLen + 1);
				ret = sceNpWebApiGetHttpResponseHeaderValue(
					m_webReqId, "Content-Length", buf, hdrLen);
				if (ret >= 0)
					*outLen = static_cast<SceSize>(sce_paf_atoi(buf));
				sce_paf_free(buf);
			}
		}
		return ret;
	}

	__attribute__((noinline)) SceInt32 GetContentTypeHeader(paf::string &outType)
	{
		SceSize hdrLen = 0;
		if (sceNpWebApiGetHttpResponseHeaderValueLength(
			    m_webReqId, "Content-Type", &hdrLen) >= 0) {
			char *buf = static_cast<char *>(sce_paf_malloc(hdrLen + 1));
			if (buf != NULL) {
				sce_paf_memset(buf, 0, hdrLen + 1);
				if (sceNpWebApiGetHttpResponseHeaderValue(
					    m_webReqId, "Content-Type", buf, hdrLen) >= 0) {
					outType.assign(buf, sce_paf_strlen(buf));
				}
				sce_paf_free(buf);
			}
		}
		return 0;
	}

	void InitEvent(GcdCallbackEvent &ev)
	{
		sce_paf_memset(&ev, 0, sizeof(ev));
		ev.kind = GetKind();
		ev.reqId = GetReqId();
	}

	void DispatchEvent(const GcdCallbackEvent &ev);

	void SetPathFmt(const char *fmt, ...)
	{
		va_list ap;
		va_start(ap, fmt);
		int needed = sce_paf_vsnprintf(NULL, 0, fmt, ap);
		va_end(ap);
		if (needed < 0)
			return;
		char *buf = static_cast<char *>(sce_paf_malloc(static_cast<SceSize>(needed) + 1));
		if (buf == NULL)
			return;
		va_start(ap, fmt);
		sce_paf_vsnprintf(buf, static_cast<SceSize>(needed) + 1, fmt, ap);
		va_end(ap);
		m_path.assign(buf, sce_paf_strlen(buf));
		sce_paf_free(buf);
	}

	__attribute__((noinline)) SceInt32 ReceiveToDataSource(const DataSource *dest)
	{
		SceInt32 err = 0;
		SceSize bytesRead = 0;

		if (dest->ptr == NULL) {
			err = kErrInvalidArg;
		} else if (dest->type == DATA_SOURCE_FILE) {
			IoFile file;
			if (file.Open(static_cast<const char *>(dest->ptr), 1) == 0)
				return kErrIoFailed;
			SceUInt8 buf[8192];
			for (;;) {
				SceInt32 n = Read(buf, sizeof(buf));
				if (n == 0)
					break;
				if (n < 0 || file.Write(buf, static_cast<SceSize>(n)) < 0)
					return kErrIoFailed;
			}
		} else if (dest->type == DATA_SOURCE_MEMORY) {
			SceInt32 n = Read(const_cast<void *>(dest->ptr), dest->size);
			if (n >= 0) {
				bytesRead = static_cast<SceSize>(n);
				err = 0;
			} else {
				err = n;
			}
		} else {
			return kErrInvalidArg;
		}

		GcdCallbackEvent ev;
		InitEvent(ev);
		ev.result = err;
		ev.argA = const_cast<DataSource *>(dest);
		ev.argB = reinterpret_cast<void *>(static_cast<uintptr_t>(bytesRead));
		DispatchEvent(ev);
		return err;
	}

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

/* --- GcdWebApiFile (0x81034534..0x81034748, vtable 0x8104F47C) --- */

class GcdWebApiFile : public paf::File {
public:
	__attribute__((noinline)) explicit GcdWebApiFile(GcdRequestBase *req)
		: m_opened(true),
		  m_contentLength(0),
		  m_pos(0),
		  m_req(req)
	{
		if (m_req.Get() != NULL)
			m_req->GetContentLengthHeader(&m_contentLength);
	}

	__attribute__((noinline)) virtual ~GcdWebApiFile()
	{
		m_req.Reset(NULL);
	}

	virtual int32_t GetFileType() const { return 3; }
	virtual int32_t GetCapability() const { return 87; }
	virtual int64_t GetFileSize() const
	{
		if (m_contentLength != 0)
			return static_cast<int64_t>(m_contentLength);
		return static_cast<int64_t>(static_cast<int32_t>(0x80AF5051u));
	}
	virtual int32_t Open(const OpenArg *arg)
	{
		(void)arg;
		m_pos = 0;
		m_opened = true;
		return 0;
	}
	virtual int32_t OpenAsync(const OpenArg *arg) { (void)arg; return (int32_t)0x80AF5004u; }
	virtual int32_t Close()
	{
		if (m_opened && m_req.Get() != NULL)
			m_req->CloseRequest();
		m_opened = false;
		return 0;
	}
	virtual int32_t CloseAsync() { return (int32_t)0x80AF5004u; }
	virtual bool IsOpened() const { return m_opened; }
	virtual bool IsEof() { return m_pos >= m_contentLength; }
	virtual int32_t Abort()
	{
		if (m_req.Get() != NULL && m_req->Abort() != 0)
			return (int32_t)0x80AF5001u;
		return 0;
	}
	virtual int32_t Read(void *buf, size_t nbyte)
	{
		SceInt32 n = m_req->Read(buf, nbyte);
		if (n >= 0)
			m_pos += static_cast<SceSize>(n);
		return n;
	}
	virtual int32_t ReadAsync(void *buf, size_t nbyte) { (void)buf; (void)nbyte; return (int32_t)0x80AF5004u; }
	virtual int32_t Write(const void *buf, size_t nbyte) { (void)buf; (void)nbyte; return (int32_t)0x80AF5004u; }
	virtual int32_t WriteAsync(const void *buf, size_t nbyte) { (void)buf; (void)nbyte; return (int32_t)0x80AF5004u; }
	virtual int64_t Seek(int64_t offset, int32_t whence)
	{
		SceInt32 off = static_cast<SceInt32>(offset);
		if (whence == 0) {
			if (off < 0 || static_cast<SceSize>(off) >= m_contentLength)
				m_pos = 0;
			else
				m_pos = static_cast<SceSize>(off);
		} else if (whence == 1) {
			SceInt32 next = static_cast<SceInt32>(m_pos) + off;
			if (next >= 0 && static_cast<SceSize>(next) < m_contentLength)
				m_pos = static_cast<SceSize>(next);
		} else if (whence == 2) {
			SceInt32 next = static_cast<SceInt32>(m_contentLength) - 1 + off;
			if (next < 0 || static_cast<SceSize>(next) >= m_contentLength)
				m_pos = m_contentLength - 1;
			else
				m_pos = static_cast<SceSize>(next);
		}
		return static_cast<int64_t>(static_cast<int32_t>(m_pos));
	}
	virtual int32_t SeekAsync(int64_t offset, int32_t whence) { (void)offset; (void)whence; return (int32_t)0x80AF5004u; }
	virtual int32_t Flush() { return (int32_t)0x80AF5004u; }
	virtual int32_t FlushAsync() { return (int32_t)0x80AF5004u; }
	virtual int32_t WaitAsync(int64_t *result) { (void)result; return (int32_t)0x80AF5004u; }
	virtual int32_t PollAsync(int64_t *result) { (void)result; return (int32_t)0x80AF5004u; }

private:
	bool m_opened;
	SceSize m_contentLength;
	SceSize m_pos;
	IntrusivePtr<GcdRequestBase> m_req;
};

__attribute__((noinline)) paf::common::SharedPtr<paf::File> GcdRequestBase::CreateStreamFile()
{
	return paf::common::SharedPtr<paf::File>(new GcdWebApiFile(this));
}

/* --- Concrete request subclasses --- */

class DeleteRequest : public GcdRequestBase {
public:
	__attribute__((noinline)) DeleteRequest(const char *onlineId, const char *itemId)
	{
		SetPathFmt("/v1/users/%s/gameCustomData/items/%s", onlineId, itemId);
	}
	virtual ~DeleteRequest() {}
	virtual SceInt32 GetKind() const { return GCD_REQ_DELETE; }
	virtual SceNpWebApiHttpMethod GetMethod() const { return SCE_NP_WEBAPI_HTTP_METHOD_DELETE; }
};

class BinaryDownloadRequest : public GcdRequestBase {
public:
	__attribute__((noinline)) BinaryDownloadRequest(const char *path, SceInt32 kind, const DataSource *dest)
		: m_kind(kind)
	{
		m_dest.type = 0;
		m_dest.ptr = NULL;
		m_dest.size = 0;
		if (dest != NULL)
			m_dest = *dest;
		else
			SetFlags(GetFlags() | 2u);
		SetPathFmt("%s", path);
	}
	virtual ~BinaryDownloadRequest() {}
	virtual SceInt32 GetKind() const { return m_kind; }
	virtual SceInt32 ReceiveBody() { return ReceiveToDataSource(&m_dest); }

private:
	DataSource m_dest;
	SceInt32 m_kind;
};

class DetailRequest : public GcdRequestBase, public StreamingJsonParser {
public:
	__attribute__((noinline)) DetailRequest(const char *onlineId, const char *itemId, SceUInt32 fieldsMask)
		: m_state(0), m_dispatched(false)
	{
		paf::string fields;
		BuildFieldsQuery(kMessageFieldMasks, 6, fieldsMask, fields);
		SetPathFmt(
			"/v1/users/%s/gameCustomData/items/%s/message?fields=%s&npLanguage=%s&psVitaTitleIcon=circled&titleIconSize=s",
			onlineId, itemId, fields.c_str(), GetNpSystemLanguage());
	}

	__attribute__((noinline)) virtual ~DetailRequest() {}
	virtual SceInt32 GetKind() const { return GCD_REQ_DETAIL; }

	virtual SceInt32 ReceiveBody()
	{
		SceInt32 n = 0;
		char buf[8192];
		while (!m_aborted) {
			n = Read(buf, sizeof(buf));
			if (n <= 0)
				break;
			Feed(buf, static_cast<SceSize>(n), NULL);
		}
		if (!m_dispatched) {
			GcdCallbackEvent ev;
			InitEvent(ev);
			if (n >= 0)
				ev.result = m_aborted ? kErrCanceled : kErrAlreadyInit;
			else
				ev.result = n;
			DispatchEvent(ev);
		}
		return (n < 0) ? n : 0;
	}

	virtual void OnJsonToken(const JsonToken *tok, void *ctx)
	{
		(void)ctx;
		if (m_aborted)
			return;

		switch (tok->tokenKind) {
		case JSON_TOK_OBJ_BEGIN:
			switch (m_state) {
			case 1:
				m_item = new GcdItem();
				break;
			case 15:
				m_gameData = new GcdGameDataDetail();
				break;
			case 20:
				m_titleDetail = new GcdNpTitleDetail();
				break;
			case 26:
				m_attachDetail = new GcdAttachmentDetail();
				break;
			default:
				break;
			}
			break;
		case JSON_TOK_OBJ_END:
			switch (m_state) {
			case 1:
				if (m_item.Get() != NULL) {
					GcdCallbackEvent ev;
					InitEvent(ev);
					ev.result = 0;
					ev.argA = m_item.Get();
					DispatchEvent(ev);
					m_item.Reset(NULL);
					m_dispatched = true;
				}
				break;
			case 3:
				m_state = 1;
				break;
			case 15:
				if (m_item.Get() != NULL && m_gameData.Get() != NULL)
					m_item->SetGameDataDetail(m_gameData.Get());
				m_gameData.Reset(NULL);
				m_state = 1;
				break;
			case 20:
				if (m_item.Get() != NULL && m_titleDetail.Get() != NULL)
					m_item->SetNpTitleDetail(m_titleDetail.Get());
				m_titleDetail.Reset(NULL);
				m_state = 1;
				break;
			case 26:
				if (m_item.Get() != NULL && m_attachDetail.Get() != NULL)
					m_item->SetAttachmentDetail(m_attachDetail.Get());
				m_attachDetail.Reset(NULL);
				m_state = 1;
				break;
			default:
				break;
			}
			break;
		case JSON_TOK_ARR_END:
			if (m_state == 19)
				m_state = 15;
			else if (m_state == 13 || m_state == 5)
				m_state = 1;
			break;
		case JSON_TOK_KEY:
			switch (m_state) {
			case 0: {
				static const JsonKeyState kRoot[1] = { { "item", 1 } };
				MatchJsonKey(tok, &m_state, kRoot, 1);
				break;
			}
			case 1:
				MatchJsonKey(tok, &m_state, kMessageItemKeys, 15);
				break;
			case 3: {
				static const JsonKeyState kFrom[1] = { { "onlineId", 4 } };
				MatchJsonKey(tok, &m_state, kFrom, 1);
				break;
			}
			case 15: {
				static const JsonKeyState kGd[4] = {
					{ "dataName",           16 },
					{ "dataDescription",    17 },
					{ "expiredDate",        18 },
					{ "availablePlatforms", 19 }
				};
				MatchJsonKey(tok, &m_state, kGd, 4);
				break;
			}
			case 20: {
				static const JsonKeyState kTd[5] = {
					{ "npTitleId",         21 },
					{ "npTitleIconUrl",    22 },
					{ "npTitleName",       23 },
					{ "npCommunicationId", 24 },
					{ "contentId",         25 }
				};
				MatchJsonKey(tok, &m_state, kTd, 5);
				break;
			}
			case 26: {
				static const JsonKeyState kAd[2] = {
					{ "type",  27 },
					{ "value", 28 }
				};
				MatchJsonKey(tok, &m_state, kAd, 2);
				break;
			}
			default:
				break;
			}
			break;
		case JSON_TOK_VALUE:
			switch (m_state) {
			case 2:
				if (m_item.Get() != NULL)
					m_item->SetItemId(tok->data, tok->length);
				m_state = 1;
				break;
			case 4:
				if (m_item.Get() != NULL)
					m_item->SetFromOnlineId(tok->data, tok->length);
				m_state = 3;
				break;
			case 5:
				if (m_item.Get() != NULL)
					m_item->AddToOnlineId(tok->data, tok->length);
				break;
			case 6:
				if (m_item.Get() != NULL)
					m_item->SetTransferredFromPs3(tok->data, tok->length);
				m_state = 1;
				break;
			case 7:
				if (m_item.Get() != NULL)
					m_item->SetSeenFlag(tok->data, tok->length);
				m_state = 1;
				break;
			case 8:
				if (m_item.Get() != NULL)
					m_item->SetDataUsedFlag(tok->data, tok->length);
				m_state = 1;
				break;
			case 9:
				if (m_item.Get() != NULL)
					m_item->SetMessageSubjectUtf8(tok->data);
				m_state = 1;
				break;
			case 10:
				if (m_item.Get() != NULL)
					m_item->SetReceivedDateIso(tok->data, tok->length);
				m_state = 1;
				break;
			case 11:
				if (m_item.Get() != NULL)
					m_item->SetPostTypeString(tok->data, tok->length);
				m_state = 1;
				break;
			case 12:
				if (m_item.Get() != NULL)
					m_item->SetSentMessageId(tok->data, tok->length);
				m_state = 1;
				break;
			case 13:
				if (m_item.Get() != NULL) {
					if (sce_paf_strncmp(tok->data, "game-data-binary-0", tok->length) == 0)
						m_item->MarkHasGameDataBinary();
					else if (sce_paf_strncmp(tok->data, "game-data-thumbnail-0", tok->length) == 0)
						m_item->MarkHasThumbnail();
					else if (sce_paf_strncmp(tok->data, "index-icon-0", tok->length) == 0)
						m_item->MarkHasIndexIcon();
				}
				break;
			case 14:
				if (m_item.Get() != NULL)
					m_item->SetMessageUtf8(tok->data);
				m_state = 1;
				break;
			case 16:
				if (m_gameData.Get() != NULL)
					m_gameData->SetDataNameUtf8(tok->data);
				m_state = 15;
				break;
			case 17:
				if (m_gameData.Get() != NULL)
					m_gameData->SetDataDescriptionUtf8(tok->data);
				m_state = 15;
				break;
			case 18:
				if (m_gameData.Get() != NULL)
					m_gameData->SetExpiredDateIso(tok->data, tok->length);
				m_state = 15;
				break;
			case 19:
				if (m_gameData.Get() != NULL)
					m_gameData->AddAvailablePlatform(tok->data, tok->length);
				break;
			case 21:
				if (m_titleDetail.Get() != NULL)
					m_titleDetail->SetNpTitleId(tok->data, tok->length);
				m_state = 20;
				break;
			case 22:
				if (m_titleDetail.Get() != NULL)
					m_titleDetail->SetNpTitleIconUrl(tok->data, tok->length);
				m_state = 20;
				break;
			case 23:
				if (m_titleDetail.Get() != NULL)
					m_titleDetail->SetNpTitleName(tok->data, tok->length);
				m_state = 20;
				break;
			case 24:
				if (m_titleDetail.Get() != NULL)
					m_titleDetail->SetNpCommunicationId(tok->data, tok->length);
				m_state = 20;
				break;
			case 25:
				if (m_titleDetail.Get() != NULL)
					m_titleDetail->SetContentId(tok->data, tok->length);
				m_state = 20;
				break;
			case 27:
				if (m_attachDetail.Get() != NULL)
					m_attachDetail->SetTypeString(tok->data, tok->length);
				m_state = 26;
				break;
			case 28:
				if (m_attachDetail.Get() != NULL)
					m_attachDetail->SetUrl(tok->data, tok->length);
				m_state = 26;
				break;
			default:
				break;
			}
			break;
		default:
			break;
		}
	}

private:
	SceInt32 m_state;
	bool m_dispatched;
	IntrusivePtr<GcdItem> m_item;
	IntrusivePtr<GcdGameDataDetail> m_gameData;
	IntrusivePtr<GcdNpTitleDetail> m_titleDetail;
	IntrusivePtr<GcdAttachmentDetail> m_attachDetail;
};

class ListRequest : public GcdRequestBase, public StreamingJsonParser {
public:
	__attribute__((noinline)) ListRequest(const char *onlineId, SceInt32 limit, SceInt32 offset, SceUInt32 fieldsMask)
		: m_state(0)
	{
		static const FieldMaskEntry kListFields[4] = {
			{ 0x002u, "itemId" },
			{ 0x004u, "fromUser" },
			{ 0x010u, "gameDataDetail" },
			{ 0x200u, "postType" }
		};
		paf::string fields;
		BuildFieldsQuery(kListFields, 4, fieldsMask, fields);
		SetPathFmt(
			"/v1/users/%s/gameCustomData/items?fields=%s&limit=%d&offset=%d&npLanguage=%s",
			onlineId, fields.c_str(), limit, offset, GetNpSystemLanguage());
	}

	__attribute__((noinline)) virtual ~ListRequest() {}
	virtual SceInt32 GetKind() const { return GCD_REQ_LIST; }

	virtual SceInt32 ReceiveBody()
	{
		SceInt32 n = 0;
		char buf[8192];
		while (!m_aborted) {
			n = Read(buf, sizeof(buf));
			if (n <= 0)
				break;
			Feed(buf, static_cast<SceSize>(n), NULL);
		}
		GcdCallbackEvent ev;
		InitEvent(ev);
		if (n >= 0)
			ev.result = m_aborted ? kErrCanceled : 0;
		else
			ev.result = n;
		DispatchEvent(ev);
		return (n < 0) ? n : 0;
	}

	virtual void OnJsonToken(const JsonToken *tok, void *ctx)
	{
		(void)ctx;
		if (m_aborted)
			return;

		switch (tok->tokenKind) {
		case JSON_TOK_OBJ_BEGIN:
			switch (m_state) {
			case 1:
				m_item = new GcdItem();
				m_gameData.Reset(NULL);
				m_titleDetail.Reset(NULL);
				m_attachDetail.Reset(NULL);
				break;
			case 11:
				m_gameData = new GcdGameDataDetail();
				break;
			case 14:
				m_titleDetail = new GcdNpTitleDetail();
				break;
			case 18:
				m_attachDetail = new GcdAttachmentDetail();
				break;
			default:
				break;
			}
			break;
		case JSON_TOK_OBJ_END:
			switch (m_state) {
			case 1:
				if (m_item.Get() != NULL) {
					GcdCallbackEvent ev;
					InitEvent(ev);
					ev.result = kErrStreamItem;
					ev.argA = m_item.Get();
					DispatchEvent(ev);
					m_item.Reset(NULL);
				}
				break;
			case 3:
				m_state = 1;
				break;
			case 11:
				if (m_item.Get() != NULL && m_gameData.Get() != NULL)
					m_item->SetGameDataDetail(m_gameData.Get());
				m_gameData.Reset(NULL);
				m_state = 1;
				break;
			case 14:
				if (m_item.Get() != NULL && m_titleDetail.Get() != NULL)
					m_item->SetNpTitleDetail(m_titleDetail.Get());
				m_titleDetail.Reset(NULL);
				m_state = 1;
				break;
			case 18:
				if (m_item.Get() != NULL && m_attachDetail.Get() != NULL)
					m_item->SetAttachmentDetail(m_attachDetail.Get());
				m_attachDetail.Reset(NULL);
				m_state = 1;
				break;
			default:
				break;
			}
			break;
		case JSON_TOK_ARR_END:
			if (m_state == 13)
				m_state = 11;
			else if (m_state == 1)
				m_state = 0;
			break;
		case JSON_TOK_KEY:
			switch (m_state) {
			case 0: {
				static const JsonKeyState kRoot[1] = { { "items", 1 } };
				MatchJsonKey(tok, &m_state, kRoot, 1);
				break;
			}
			case 1:
				MatchJsonKey(tok, &m_state, kListItemKeys, 8);
				break;
			case 3: {
				static const JsonKeyState kFrom[1] = { { "onlineId", 4 } };
				MatchJsonKey(tok, &m_state, kFrom, 1);
				break;
			}
			case 11: {
				static const JsonKeyState kGd[2] = {
					{ "expiredDate",        12 },
					{ "availablePlatforms", 13 }
				};
				MatchJsonKey(tok, &m_state, kGd, 2);
				break;
			}
			case 14: {
				static const JsonKeyState kTd[3] = {
					{ "npTitleId",      15 },
					{ "npTitleIconUrl", 16 },
					{ "npTitleName",    17 }
				};
				MatchJsonKey(tok, &m_state, kTd, 3);
				break;
			}
			case 18: {
				static const JsonKeyState kAd[2] = {
					{ "type",  19 },
					{ "value", 20 }
				};
				MatchJsonKey(tok, &m_state, kAd, 2);
				break;
			}
			default:
				break;
			}
			break;
		case JSON_TOK_VALUE:
			switch (m_state) {
			case 2:
				if (m_item.Get() != NULL)
					m_item->SetItemId(tok->data, tok->length);
				m_state = 1;
				break;
			case 4:
				if (m_item.Get() != NULL)
					m_item->SetFromOnlineId(tok->data, tok->length);
				m_state = 3;
				break;
			case 5:
				if (m_item.Get() != NULL)
					m_item->SetTransferredFromPs3(tok->data, tok->length);
				m_state = 1;
				break;
			case 6:
				if (m_item.Get() != NULL)
					m_item->SetSeenFlag(tok->data, tok->length);
				m_state = 1;
				break;
			case 7:
				if (m_item.Get() != NULL)
					m_item->SetDataUsedFlag(tok->data, tok->length);
				m_state = 1;
				break;
			case 8:
				if (m_item.Get() != NULL)
					m_item->SetListSubjectUtf8(tok->data);
				m_state = 1;
				break;
			case 9:
				if (m_item.Get() != NULL)
					m_item->SetReceivedDateIso(tok->data, tok->length);
				m_state = 1;
				break;
			case 10:
				if (m_item.Get() != NULL)
					m_item->SetPostTypeString(tok->data, tok->length);
				m_state = 1;
				break;
			case 12:
				if (m_gameData.Get() != NULL)
					m_gameData->SetExpiredDateIso(tok->data, tok->length);
				m_state = 11;
				break;
			case 13:
				if (m_gameData.Get() != NULL)
					m_gameData->AddAvailablePlatform(tok->data, tok->length);
				break;
			case 15:
				if (m_titleDetail.Get() != NULL)
					m_titleDetail->SetNpTitleId(tok->data, tok->length);
				m_state = 14;
				break;
			case 16:
				if (m_titleDetail.Get() != NULL)
					m_titleDetail->SetNpTitleIconUrl(tok->data, tok->length);
				m_state = 14;
				break;
			case 17:
				if (m_titleDetail.Get() != NULL)
					m_titleDetail->SetNpTitleName(tok->data, tok->length);
				m_state = 14;
				break;
			case 19:
				if (m_attachDetail.Get() != NULL)
					m_attachDetail->SetTypeString(tok->data, tok->length);
				m_state = 18;
				break;
			case 20:
				if (m_attachDetail.Get() != NULL)
					m_attachDetail->SetUrl(tok->data, tok->length);
				m_state = 18;
				break;
			default:
				break;
			}
			break;
		default:
			break;
		}
	}

private:
	SceInt32 m_state;
	IntrusivePtr<GcdItem> m_item;
	IntrusivePtr<GcdGameDataDetail> m_gameData;
	IntrusivePtr<GcdNpTitleDetail> m_titleDetail;
	IntrusivePtr<GcdAttachmentDetail> m_attachDetail;
};

class SendRequest : public GcdRequestBase {
public:
	__attribute__((noinline)) SendRequest(const paf::string &onlineId, const IGcdSendParam *param, bool forward)
		: m_contentLength(0),
		  m_param(param),
		  m_onlineId(onlineId),
		  m_forward(forward)
	{
		paf::string path("/v1/gameCustomData/items");
		if (m_forward)
			path += "?forward=true";
		SetPathFmt("%s", path.c_str());
		GenerateMultipartBoundary(m_boundary);
		FormatStringV(m_contentType, "multipart/mixed; boundary=\"%s\"", m_boundary.c_str());
	}

	__attribute__((noinline)) virtual ~SendRequest() {}

	virtual SceInt32 Prepare()
	{
		char *scratch = NULL;
		SceSize cap = 0;
		NullIoStream nullStream;
		m_contentLength = 0;
		return EncodeSendMultipart(&m_contentLength, &scratch, &cap, &nullStream,
					   m_boundary.c_str(), m_param, 0,
					   m_onlineId.c_str(), m_forward);
	}

	virtual SceInt32 GetKind() const { return GCD_REQ_SEND; }
	virtual SceNpWebApiHttpMethod GetMethod() const { return SCE_NP_WEBAPI_HTTP_METHOD_POST; }
	virtual SceSize GetContentLength() const { return m_contentLength; }
	virtual const char *GetContentType() const { return m_contentType.c_str(); }

	virtual SceInt32 SendBody()
	{
		SceSize cap = 4096;
		char *buf = static_cast<char *>(sce_paf_malloc(cap));
		if ((GetFlags() & 1u) != 0) {
			GcdCallbackEvent ev;
			InitEvent(ev);
			ev.result = kErrStreamItem;
			ev.argA = reinterpret_cast<void *>(static_cast<uintptr_t>(1));
			DispatchEvent(ev);
		}
		if (buf == NULL)
			return kErrOutOfMemory;

		SceSize totalSent = 0;
		SceInt32 ret = EncodeSendMultipart(&totalSent, &buf, &cap, this,
						   m_boundary.c_str(), m_param,
						   m_contentLength / 100u,
						   m_onlineId.c_str(), m_forward);
		sce_paf_free(buf);

		if (ret == (SceInt32)0x80552909u && totalSent == m_contentLength)
			ret = 0;

		if (ret == 0 && (GetFlags() & 1u) != 0) {
			int status = 0;
			GetHttpStatus(&status);
			if (status == 200 || status == 204) {
				GcdCallbackEvent ev;
				InitEvent(ev);
				ev.result = kErrStreamItem;
				ev.argA = reinterpret_cast<void *>(static_cast<uintptr_t>(100));
				DispatchEvent(ev);
			}
		}
		return ret;
	}

private:
	paf::string m_boundary;
	paf::string m_contentType;
	SceSize m_contentLength;
	const IGcdSendParam *m_param;
	paf::string m_onlineId;
	bool m_forward;
};

class UpdateFlagRequest : public GcdRequestBase {
public:
	__attribute__((noinline)) UpdateFlagRequest(const char *onlineId, const char *itemId, SceInt32 flagKind)
	{
		const char *flagName = (flagKind == 0) ? "seenFlag" : "dataUsedFlag";
		FormatStringV(m_body, "{\"%s\":true}", flagName);
		SetPathFmt("/v1/users/%s/gameCustomData/items/%s", onlineId, itemId);
	}
	virtual ~UpdateFlagRequest() {}
	virtual SceInt32 GetKind() const { return GCD_REQ_UPDATE; }
	virtual SceNpWebApiHttpMethod GetMethod() const { return SCE_NP_WEBAPI_HTTP_METHOD_PUT; }
	virtual SceSize GetContentLength() const { return m_body.size(); }
	virtual const char *GetContentType() const { return "application/json; charset=utf-8"; }
	virtual SceInt32 SendBody() { return Write(m_body.c_str(), m_body.size()); }

private:
	paf::string m_body;
};

/* --- SceGcdCoreImpl (0x81030758..0x81031818, vtable 0x8104F08C) --- */

static void DefaultCoreCallback(const GcdCallbackEvent *ev, void *userData)
{
	(void)ev;
	(void)userData;
}

class SceGcdCoreImpl : public IGcdCore, public paf::thread::Thread {
public:
	__attribute__((noinline)) SceGcdCoreImpl(SceInt32 prio, SceSize stackSize)
		: paf::thread::Thread(prio, stackSize, "SceGcdCoreImpl", NULL),
		  m_libCtxId(0),
		  m_callback(DefaultCoreCallback),
		  m_userData(NULL)
	{
		sce_paf_memset(&m_ops, 0, sizeof(m_ops));
		m_sema.Create("SceGcdCoreImpl", 0, 0x7FFFFFFF);
		m_mutex.Create("SceGcdCoreImpl");
	}

	virtual ~SceGcdCoreImpl() {}

	virtual SceInt32 Initialize(SceInt32 libCtxId, const GcdWebApiOps *ops,
				    GcdCoreCallback cb, void *userData)
	{
		m_libCtxId = libCtxId;
		if (cb != NULL)
			m_callback = cb;
		m_userData = userData;
		if (ops == NULL)
			return kErrInvalidArg;
		m_ops = *ops;

		char onlineIdBuf[328];
		SceInt32 ret = SceNpManager_E45E4003(reinterpret_cast<int *>(onlineIdBuf));
		if (ret < 0)
			return ret;

		m_onlineId.assign(onlineIdBuf, sce_paf_strlen(onlineIdBuf));
		if (m_onlineId.empty())
			return (SceInt32)0x8055050Bu;

		Start();
		return 0;
	}

	virtual SceInt32 Terminate()
	{
		Cancel();
		m_sema.Unlock();
		Join();
		return 0;
	}

	virtual void AbortRequest(SceInt32 reqId)
	{
		ScopedLock lock(&m_mutex);
		for (paf::list<IntrusivePtr<GcdRequestBase> >::iterator it = m_queue.begin();
		     it != m_queue.end(); ++it) {
			if ((*it)->GetReqId() == reqId) {
				(*it)->Abort();
				break;
			}
		}
	}

	virtual SceInt32 RequestList(SceInt32 limit, SceInt32 offset, SceUInt32 fieldsMask)
	{
		IntrusivePtr<GcdRequestBase> req(
			new ListRequest(m_onlineId.c_str(), limit, offset, fieldsMask));
		return EnqueueRequest(req, 0);
	}

	virtual SceInt32 RequestSend(const IGcdSendParam *param, bool forward)
	{
		if (param == NULL ||
		    !IsValidDataSource(param->GetDataSource()) ||
		    !IsValidDataSource(param->GetThumbnailSource())) {
			return kErrInvalidArg;
		}
		if (GetDataSourceSize(param->GetDataSource()) > 0x100000u ||
		    GetDataSourceSize(param->GetThumbnailSource()) > 0x28000u) {
			return kErrTooLarge;
		}
		IntrusivePtr<GcdRequestBase> req(
			new SendRequest(m_onlineId, param, forward));
		return EnqueueRequest(req, 1);
	}

	virtual SceInt32 RequestDetail(const char *itemId, SceUInt32 fieldsMask)
	{
		if (itemId == NULL || sce_paf_strlen(itemId) == 0)
			return kErrInvalidArg;
		IntrusivePtr<GcdRequestBase> req(
			new DetailRequest(m_onlineId.c_str(), itemId, fieldsMask));
		return EnqueueRequest(req, 0);
	}

	virtual SceInt32 RequestGameData(const char *itemId, const DataSource *dest)
	{
		if (itemId == NULL || sce_paf_strlen(itemId) == 0)
			return kErrInvalidArg;
		paf::string path = FormatString(
			"/v1/users/%s/gameCustomData/items/%s/gameData",
			m_onlineId.c_str(), itemId);
		IntrusivePtr<GcdRequestBase> req(
			new BinaryDownloadRequest(path.c_str(), GCD_REQ_GAME_DATA, dest));
		return EnqueueRequest(req, 0);
	}

	virtual SceInt32 RequestThumbnail(const char *itemId, const DataSource *dest)
	{
		if (itemId == NULL || sce_paf_strlen(itemId) == 0)
			return kErrInvalidArg;
		paf::string path = FormatString(
			"/v1/users/%s/gameCustomData/items/%s/thumbnailImage",
			m_onlineId.c_str(), itemId);
		IntrusivePtr<GcdRequestBase> req(
			new BinaryDownloadRequest(path.c_str(), GCD_REQ_THUMBNAIL, dest));
		return EnqueueRequest(req, 0);
	}

	virtual SceInt32 RequestIndexIcon(const char *itemId, const DataSource *dest)
	{
		if (itemId == NULL || sce_paf_strlen(itemId) == 0)
			return kErrInvalidArg;
		paf::string path = FormatString(
			"/v1/users/%s/gameCustomData/items/%s/indexIcon",
			m_onlineId.c_str(), itemId);
		IntrusivePtr<GcdRequestBase> req(
			new BinaryDownloadRequest(path.c_str(), GCD_REQ_INDEX_ICON, dest));
		return EnqueueRequest(req, 0);
	}

	virtual SceInt32 RequestUpdateFlag(const char *itemId, SceInt32 flagKind)
	{
		if (itemId == NULL || sce_paf_strlen(itemId) == 0)
			return kErrInvalidArg;
		IntrusivePtr<GcdRequestBase> req(
			new UpdateFlagRequest(m_onlineId.c_str(), itemId, flagKind));
		return EnqueueRequest(req, 0);
	}

	virtual SceInt32 RequestDelete(const char *itemId)
	{
		if (itemId == NULL || sce_paf_strlen(itemId) == 0)
			return kErrInvalidArg;
		IntrusivePtr<GcdRequestBase> req(
			new DeleteRequest(m_onlineId.c_str(), itemId));
		return EnqueueRequest(req, 0);
	}

	__attribute__((noinline)) SceInt32 CreateRequestViaOps(int libCtxId, const char *apiGroup, const char *path,
				     SceNpWebApiHttpMethod method,
				     const SceNpWebApiContentParameter *content,
				     const void *extraData, SceInt64 *outReqId)
	{
		if (m_ops.createRequest == NULL)
			return kErrInvalidArg;
		return m_ops.createRequest(libCtxId, apiGroup, path, method,
					   content, extraData, outReqId);
	}

	__attribute__((noinline)) void InvokeCallback(const GcdCallbackEvent &ev)
	{
		m_callback(&ev, m_userData);
	}

	virtual void EntryFunction()
	{
		char serviceType[65];
		sce_paf_memset(serviceType, 0, sizeof(serviceType));
		sce_paf_memcpy(serviceType, "np:service:gameCustomData", 26);

		SceInt32 handleId = kErrInvalidArg;
		SceInt32 filterId = kErrInvalidArg;
		SceInt32 cbId = kErrInvalidArg;
		bool pushActive = false;

		if (m_ops.createHandle != NULL) {
			handleId = m_ops.createHandle(m_libCtxId);
			if (handleId >= 0 && m_ops.createPushFilter != NULL) {
				filterId = m_ops.createPushFilter(
					m_libCtxId, handleId, "gameCustomData", 0, serviceType, 1);
				if (filterId >= 0 && m_ops.registerPushCb != NULL) {
					cbId = m_ops.registerPushCb(
						m_libCtxId, filterId,
						reinterpret_cast<void *>(StaticPushCallback), this);
					pushActive = (cbId >= 0);
				}
			}
		}

		for (;;) {
			for (;;) {
				SceUInt32 timeout = 16000;
				SceUInt32 *timeoutPtr = pushActive ? &timeout : NULL;
				if (m_sema.Lock(timeoutPtr) == 0)
					break;
				sceNpWebApiCheckCallback();
			}
			if (IsCanceled())
				break;

			IntrusivePtr<GcdRequestBase> req;
			{
				ScopedLock lock(&m_mutex);
				if (m_queue.size() != 0)
					req = m_queue.front();
			}
			if (req.Get() != NULL) {
				ExecuteRequest(req.Get());
				ScopedLock lock(&m_mutex);
				if (m_queue.size() != 0)
					m_queue.pop_front();
			}
		}

		if (m_ops.unregisterPushCb != NULL && cbId >= 0)
			m_ops.unregisterPushCb(m_libCtxId, cbId);
		if (m_ops.deletePushFilter != NULL && filterId >= 0)
			m_ops.deletePushFilter(m_libCtxId, filterId);
		if (m_ops.deleteHandle != NULL && handleId >= 0)
			m_ops.deleteHandle(m_libCtxId, handleId);
	}

private:
	__attribute__((noinline)) SceInt32 EnqueueRequest(IntrusivePtr<GcdRequestBase> &req, SceUInt32 flagMask)
	{
		if (req.Get() == NULL)
			return kErrOutOfMemory;
		req->SetFlags(req->GetFlags() | flagMask);
		SceInt32 ret = req->Prepare();
		if (ret < 0)
			return ret;
		ret = req->CreateWebRequest(m_libCtxId, this);
		if (ret < 0)
			return ret;
		ScopedLock lock(&m_mutex);
		m_queue.push_back(req);
		m_sema.Unlock();
		return req->GetReqId();
	}

	__attribute__((noinline)) SceInt32 ExecuteRequest(GcdRequestBase *req)
	{
		SceInt32 err = req->SendBody();
		if (err < 0) {
			GcdCallbackEvent ev;
			req->InitEvent(ev);
			ev.result = err;
			InvokeCallback(ev);
			return err;
		}

		int status = 0;
		err = req->GetHttpStatus(&status);
		if (err < 0) {
			GcdCallbackEvent ev;
			req->InitEvent(ev);
			ev.result = err;
			InvokeCallback(ev);
			return err;
		}

		if (status == 204) {
			GcdCallbackEvent ev;
			req->InitEvent(ev);
			InvokeCallback(ev);
			return 0;
		}

		if (status == 200) {
			if ((req->GetFlags() & 2u) != 0) {
				GcdCallbackEvent ev;
				req->InitEvent(ev);
				paf::common::SharedPtr<paf::File> streamFile = req->CreateStreamFile();
				ev.argB = &streamFile;
				ev.argA = NULL;

				paf::string contentType;
				if (req->GetContentTypeHeader(contentType) == 0) {
					if (sce_paf_strcmp(contentType.c_str(), "image/jpeg") == 0)
						ev.argA = reinterpret_cast<void *>(static_cast<uintptr_t>(1));
					else if (sce_paf_strcmp(contentType.c_str(), "image/png") == 0)
						ev.argA = reinterpret_cast<void *>(static_cast<uintptr_t>(2));
					else if (sce_paf_strcmp(contentType.c_str(), "application/json") == 0)
						ev.argA = reinterpret_cast<void *>(static_cast<uintptr_t>(3));
				}
				InvokeCallback(ev);
				return 0;
			}
			err = req->ReceiveBody();
			return (err >= 0) ? 0 : err;
		}

		GcdCallbackEvent ev;
		req->InitEvent(ev);
		char errBody[4096];
		sce_paf_memset(errBody, 0, sizeof(errBody));
		SceInt32 n = req->Read(errBody, sizeof(errBody));
		SceInt32 apiErr = sceNpWebApiGetErrorCode(
			status, errBody, n > 0 ? static_cast<SceSize>(n) : 0);
		ev.result = apiErr;
		InvokeCallback(ev);
		return apiErr;
	}

	static void StaticPushCallback(SceInt32 userCtxId, SceInt32 cbId,
				       const char *service, const PushUserInfo *fromUser,
				       const PushUserInfo *toUser, const char *dataType,
				       const char *data, SceSize dataLen, void *userArg)
	{
		(void)userCtxId;
		(void)cbId;
		(void)service;
		(void)data;
		(void)dataLen;
		SceGcdCoreImpl *self = static_cast<SceGcdCoreImpl *>(userArg);
		if (self == NULL)
			return;
		GcdCallbackEvent ev;
		sce_paf_memset(&ev, 0, sizeof(ev));
		if (sce_paf_strncmp(dataType, "np:service:gameCustomData",
				    sce_paf_strlen("np:service:gameCustomData")) == 0) {
			ev.kind = GCD_REQ_PUSH;
			GcdPushEvent pushEv(dataType, fromUser, toUser);
			ev.argA = &pushEv;
			self->InvokeCallback(ev);
		}
	}

	SceInt32 m_libCtxId;
	GcdCoreCallback m_callback;
	void *m_userData;
	paf::string m_onlineId;
	paf::list<IntrusivePtr<GcdRequestBase> > m_queue;
	Sema m_sema;
	LwMutex m_mutex;
	GcdWebApiOps m_ops;
};

SceInt32 GcdRequestBase::Write(const void *buf, SceSize size)
{
	SceInt32 ret = sceNpWebApiSendRequest(m_webReqId, buf, size);
	if (ret >= 0 && (m_flags & 1u) != 0) {
		ScopedLock lock(&m_sendSizeLock);
		GcdCallbackEvent ev;
		InitEvent(ev);
		m_sentBytes += size;
		ev.result = kErrStreamItem;
		SceSize totalLen = GetContentLength();
		SceUInt32 pct = 2u;
		if (totalLen != 0) {
			float ratio = static_cast<float>(m_sentBytes) / static_cast<float>(totalLen);
			pct = static_cast<SceUInt32>(ratio * 97.0f) + 2u;
		}
		ev.argA = reinterpret_cast<void *>(static_cast<uintptr_t>(pct));
		DispatchEvent(ev);
	}
	return ret;
}

__attribute__((noinline)) SceInt32 GcdRequestBase::CreateWebRequest(SceInt32 libCtxId, SceGcdCoreImpl *core)
{
	m_core = core;
	SceInt64 reqId = 0;
	SceNpWebApiContentParameter contentParam;
	sce_paf_memset(&contentParam, 0, sizeof(contentParam));
	contentParam.contentLength = GetContentLength();
	contentParam.pContentType = GetContentType();

	SceInt32 ret = m_core->CreateRequestViaOps(
		libCtxId, "gameCustomData", GetPath(), GetMethod(),
		&contentParam, NULL, &reqId);
	if (ret >= 0) {
		m_webReqId = reqId;
		return 0;
	}
	return ret;
}

__attribute__((noinline)) void GcdRequestBase::DispatchEvent(const GcdCallbackEvent &ev)
{
	m_core->InvokeCallback(ev);
}

} /* anonymous namespace */

/* --- Public helpers --- */

__attribute__((noinline)) void *CoreAlloc(SceSize size)
{
	return s_coreMalloc(size);
}

__attribute__((noinline)) void CoreFree(void *ptr)
{
	s_coreFree(ptr);
}

paf::string FormatString(const char *fmt, ...)
{
	va_list ap;
	va_start(ap, fmt);
	int needed = sce_paf_vsnprintf(NULL, 0, fmt, ap);
	va_end(ap);
	if (needed < 0)
		return paf::string("");

	char *buf = static_cast<char *>(sce_paf_malloc(static_cast<SceSize>(needed) + 1));
	if (buf == NULL)
		return paf::string("");

	va_start(ap, fmt);
	sce_paf_vsnprintf(buf, static_cast<SceSize>(needed) + 1, fmt, ap);
	va_end(ap);

	paf::string out(buf);
	sce_paf_free(buf);
	return out;
}

SceInt32 FormatStringV(paf::string &out, const char *fmt, ...)
{
	va_list ap;
	va_start(ap, fmt);
	int needed = sce_paf_vsnprintf(NULL, 0, fmt, ap);
	va_end(ap);
	if (needed < 0)
		return needed;

	char *buf = static_cast<char *>(sce_paf_malloc(static_cast<SceSize>(needed) + 1));
	if (buf == NULL)
		return kErrOutOfMemory;

	va_start(ap, fmt);
	sce_paf_vsnprintf(buf, static_cast<SceSize>(needed) + 1, fmt, ap);
	va_end(ap);

	out.assign(buf, sce_paf_strlen(buf));
	sce_paf_free(buf);
	return needed;
}

SceInt32 FormatWStringV(paf::wstring &out, const wchar_t *fmt, ...)
{
	va_list ap;
	va_start(ap, fmt);
	int needed = sce_paf_vswprintf(NULL, 0, fmt, ap);
	va_end(ap);
	if (needed < 0)
		return needed;

	wchar_t *buf = static_cast<wchar_t *>(
		sce_paf_malloc((static_cast<SceSize>(needed) + 1) * sizeof(wchar_t)));
	if (buf == NULL)
		return kErrOutOfMemory;

	va_start(ap, fmt);
	sce_paf_vswprintf(buf, static_cast<SceSize>(needed) + 1, fmt, ap);
	va_end(ap);

	out.assign(buf, sce_paf_wcslen(buf));
	sce_paf_free(buf);
	return needed;
}

__attribute__((noinline)) bool GetFileSizePath(const paf::string &path, SceSize *outSize)
{
	bool ok = true;
	SceIoStat *st = static_cast<SceIoStat *>(CoreAlloc(sizeof(SceIoStat)));
	if (st != NULL) {
		if (sceIoGetstat(path.c_str(), st) != 0) {
			ok = false;
		} else if (outSize != NULL) {
			*outSize = static_cast<SceSize>(st->st_size);
		}
		CoreFree(st);
	}
	return ok;
}

bool CheckMessagesDbCorrupt()
{
	char mountPoint[16];
	sce_paf_memset(mountPoint, 0, sizeof(mountPoint));
	SceInt32 ret = sceAppMgrAppDataMount(102, mountPoint);
	if (ret < 0 && ret != (SceInt32)0x80800003u)
		return false;

	paf::string path(mountPoint);
	path += "/messages.db-corrupt";

	bool exists = true;
	SceIoStat *st = static_cast<SceIoStat *>(CoreAlloc(sizeof(SceIoStat)));
	if (st != NULL) {
		exists = (sceIoGetstat(path.c_str(), st) == 0);
		CoreFree(st);
	}
	return exists;
}

paf::string Utf16ToUtf8(const paf::wstring &src)
{
	paf::string out;
	paf::common::Utf16ToUtf8(src, &out);
	return out;
}

paf::wstring Utf8ToUtf16(const paf::string &src)
{
	paf::wstring out;
	paf::common::Utf8ToUtf16(src, &out, 0);
	return out;
}

__attribute__((noinline)) SceUInt64 GetCurrentTickUs()
{
	SceRtcTick tick;
	if (sceRtcGetCurrentNetworkTick(&tick) == 0)
		return tick.tick;
	if (sceRtcGetCurrentTick(&tick) == 0)
		return tick.tick;
	return 0;
}

const char *GetNpLanguageString(SceInt32 langId)
{
	switch (langId) {
	case 0:  return "ja";
	case 1:  return "en";
	case 2:  return "fr";
	case 3:  return "es";
	case 4:  return "de";
	case 5:  return "it";
	case 6:  return "nl";
	case 7:  return "pt";
	case 8:  return "ru";
	case 9:  return "ko";
	case 10: return "zh-TW";
	case 11: return "zh-CN";
	case 12: return "fi";
	case 13: return "sv";
	case 14: return "da";
	case 15: return "no";
	case 16: return "pl";
	case 17: return "pt-BR";
	case 18: return "en-GB";
	case 19: return "tr";
	default: return "en";
	}
}

__attribute__((noinline)) const char *GetNpSystemLanguage()
{
	SceInt32 lang = 1;
	if (sceRegMgrSystemParamGetInt(226562, &lang) != 0)
		return "en";
	return GetNpLanguageString(lang);
}

__attribute__((noinline)) void GenerateMultipartBoundary(paf::string &outBoundary)
{
	sce_paf_srand(static_cast<unsigned int>(sceKernelGetProcessTimeLow()));
	char buf[32];
	for (int i = 0; i < 31; ++i)
		buf[i] = kBoundaryAlphabet[static_cast<unsigned int>(sce_paf_rand()) % 67u];
	buf[31] = '\0';
	outBoundary.assign(buf, 31);
}

void UnescapeJsonRange(const char *begin, const char *end, paf::string &out)
{
	SceSize allocLen = static_cast<SceSize>(end - begin) + 1;
	char *buf = static_cast<char *>(sce_paf_malloc(allocLen));
	if (buf == NULL)
		return;
	sce_paf_memset(buf, 0, allocLen);

	const char *p = begin;
	char *dst = buf;
	while (p < end) {
		char ch = *p++;
		if (ch == '\\' && p < end) {
			char esc = *p++;
			switch (esc) {
			case '"':  *dst++ = '"'; break;
			case '/':  *dst++ = '/'; break;
			case '\\': *dst++ = '\\'; break;
			case 'b':  *dst++ = '\b'; break;
			case 'f':  *dst++ = '\f'; break;
			case 'n':  *dst++ = '\n'; break;
			case 'r':  *dst++ = '\r'; break;
			case 't':  *dst++ = '\t'; break;
			default:   break;
			}
		} else {
			*dst++ = ch;
		}
	}

	out.assign(buf, sce_paf_strlen(buf));
	sce_paf_free(buf);
}

/* --- Sync primitives (0x810303e2..0x81030738) --- */

LwMutex::LwMutex()
	: m_created(false)
{
}

__attribute__((noinline)) LwMutex::~LwMutex()
{
	if (m_created) {
		m_created = false;
		sceKernelDeleteLwMutex(&m_work);
	}
}

SceInt32 LwMutex::Create(const char *name)
{
	SceInt32 ret = sceKernelCreateLwMutex(&m_work, name, 2u, 0, NULL);
	m_created = (ret == 0);
	return MapKernelSyncError(ret);
}

SceInt32 LwMutex::Destroy()
{
	if (!m_created)
		return 0;
	m_created = false;
	return MapKernelSyncError(sceKernelDeleteLwMutex(&m_work));
}

SceInt32 LwMutex::Lock(SceUInt32 *timeout)
{
	if (!m_created)
		return -3;
	return MapKernelSyncError(sceKernelLockLwMutex(&m_work, 1, timeout));
}

SceInt32 LwMutex::TryLock()
{
	if (!m_created)
		return -3;
	return MapKernelSyncError(sceKernelTryLockLwMutex(&m_work, 1));
}

SceInt32 LwMutex::Unlock()
{
	if (!m_created)
		return -3;
	return MapKernelSyncError(sceKernelUnlockLwMutex(&m_work, 1));
}

Sema::Sema()
	: m_created(false),
	  m_semaId(-1)
{
}

__attribute__((noinline)) Sema::~Sema()
{
	if (m_created) {
		m_created = false;
		sceKernelDeleteSema(m_semaId);
	}
}

SceInt32 Sema::Create(const char *name, SceInt32 initCount, SceInt32 maxCount)
{
	SceUID id = sceKernelCreateSema(name, 0, initCount, maxCount, NULL);
	if (id < 0)
		return MapKernelSyncError(id);
	m_semaId = id;
	m_created = true;
	return 0;
}

void Sema::Destroy()
{
	if (m_created) {
		m_created = false;
		sceKernelDeleteSema(m_semaId);
		m_semaId = -1;
	}
}

SceInt32 Sema::Lock(SceUInt32 *timeout)
{
	if (!m_created)
		return -3;
	return MapKernelSyncError(sceKernelWaitSemaCB(m_semaId, 1, timeout));
}

SceInt32 Sema::TryLock()
{
	if (!m_created)
		return -3;
	return MapKernelSyncError(sceKernelPollSema(m_semaId, 1));
}

SceInt32 Sema::Unlock()
{
	if (!m_created)
		return -3;
	return MapKernelSyncError(sceKernelSignalSema(m_semaId, 1));
}

ScopedLock::ScopedLock(SyncBase *sync)
	: m_sync(sync)
{
	if (m_sync != NULL && m_sync->Lock(NULL) != 0)
		m_sync = NULL;
}

ScopedLock::~ScopedLock()
{
	if (m_sync != NULL)
		m_sync->Unlock();
}

/* --- IoFile (0x81036ab8..0x81036c70) --- */

__attribute__((noinline)) IoFile::IoFile()
	: m_reserved(0),
	  m_fd(-1)
{
}

IoFile::~IoFile()
{
	if (m_fd != -1) {
		sceIoClose(m_fd);
		m_fd = -1;
	}
}

__attribute__((noinline)) SceInt32 IoFile::Open(const char *path, SceInt32 mode)
{
	if (mode == 0)
		m_fd = sceIoOpen(path, 65537, 256);
	else if (mode == 1)
		m_fd = sceIoOpen(path, 67074, 391);
	else if (mode == 2)
		m_fd = sceIoOpen(path, 66050, 391);
	else if (mode == 3)
		m_fd = sceIoOpen(path, 67075, 391);

	if (m_fd >= 0)
		return 1;
	m_fd = -1;
	return 0;
}

SceSSize IoFile::Read(void *buf, SceSize size)
{
	if (m_fd == -1)
		return -3;
	return sceIoRead(m_fd, buf, size);
}

SceSSize IoFile::Write(const void *buf, SceSize size)
{
	if (m_fd == -1)
		return -3;
	return sceIoWrite(m_fd, buf, size);
}

SceOff IoFile::Seek(SceInt32 offset, SceInt32 whence)
{
	if (m_fd == -1)
		return -3;
	if (whence == 0)
		return sceIoLseek(m_fd, offset, SCE_SEEK_SET);
	if (whence == 1)
		return sceIoLseek(m_fd, offset, SCE_SEEK_CUR);
	if (whence == 2)
		return sceIoLseek(m_fd, offset, SCE_SEEK_END);
	return -1;
}

SceOff IoFile::Tell()
{
	if (m_fd == -1)
		return -3;
	return sceIoLseek(m_fd, 0, SCE_SEEK_CUR);
}

/* --- Data models --- */

__attribute__((noinline)) GcdGameDataDetail::GcdGameDataDetail()
	: m_expiredDateTick(0),
	  m_platformMask(0)
{
}

GcdGameDataDetail::~GcdGameDataDetail()
{
}

__attribute__((noinline)) void GcdGameDataDetail::SetDataNameUtf8(const char *str)
{
	paf::string s(str != NULL ? str : "");
	m_dataName = Utf8ToUtf16(s);
}

__attribute__((noinline)) void GcdGameDataDetail::SetDataDescriptionUtf8(const char *str)
{
	paf::string s(str != NULL ? str : "");
	m_dataDescription = Utf8ToUtf16(s);
}

__attribute__((noinline)) void GcdGameDataDetail::SetExpiredDateIso(const char *str, SceSize len)
{
	paf::string iso;
	iso.assign(str, len);
	m_expiredDateTick = ParseIsoDateToTick(iso);
}

__attribute__((noinline)) void GcdGameDataDetail::AddAvailablePlatform(const char *str, SceSize len)
{
	SceInt32 plat = ParsePlatformName(str, len);
	m_availablePlatforms.push_back(plat);
	m_platformMask |= static_cast<SceUInt32>(plat);
}

GcdNpTitleDetail::GcdNpTitleDetail()
{
}

GcdNpTitleDetail::~GcdNpTitleDetail()
{
}

__attribute__((noinline)) void GcdNpTitleDetail::SetNpTitleId(const char *str, SceSize len)
{
	m_npTitleId.assign(str, len);
}

__attribute__((noinline)) void GcdNpTitleDetail::SetNpTitleName(const char *str, SceSize len)
{
	m_npTitleName.assign(str, len);
}

__attribute__((noinline)) void GcdNpTitleDetail::SetNpTitleIconUrl(const char *str, SceSize len)
{
	m_npTitleIconUrl.assign(str, len);
}

__attribute__((noinline)) void GcdNpTitleDetail::SetNpCommunicationId(const char *str, SceSize len)
{
	m_npCommunicationId.assign(str, len);
}

__attribute__((noinline)) void GcdNpTitleDetail::SetContentId(const char *str, SceSize len)
{
	m_contentId.assign(str, len);
}

__attribute__((noinline)) GcdAttachmentDetail::GcdAttachmentDetail()
	: m_type(ATTACH_TYPE_NONE)
{
}

GcdAttachmentDetail::~GcdAttachmentDetail()
{
}

__attribute__((noinline)) void GcdAttachmentDetail::SetTypeString(const char *str, SceSize len)
{
	if (sce_paf_strncmp(str, "gameData", len) == 0)
		m_type = ATTACH_TYPE_GAME_DATA;
	else if (sce_paf_strncmp(str, "url", len) == 0)
		m_type = ATTACH_TYPE_URL;
}

__attribute__((noinline)) void GcdAttachmentDetail::SetUrl(const char *str, SceSize len)
{
	m_url.assign(str, len);
}

GcdItem::GcdItem()
	: m_transferredFromPs3(false),
	  m_seenFlag(false),
	  m_dataUsedFlag(false),
	  m_receivedDateTick(0),
	  m_hasGameDataBinary(false),
	  m_hasThumbnail(false),
	  m_hasIndexIcon(false),
	  m_postType(0)
{
}

GcdItem::~GcdItem()
{
}

__attribute__((noinline)) void GcdItem::SetItemId(const char *str, SceSize len)
{
	m_itemId.assign(str, len);
}

__attribute__((noinline)) void GcdItem::SetFromOnlineId(const char *str, SceSize len)
{
	m_fromOnlineId.assign(str, len);
}

void GcdItem::AddToOnlineId(const char *str, SceSize len)
{
	paf::string s;
	s.assign(str, len);
	m_toOnlineIds.push_back(s);
}

__attribute__((noinline)) void GcdItem::SetTransferredFromPs3(const char *str, SceSize len)
{
	m_transferredFromPs3 = (sce_paf_strncmp(str, "true", len) == 0);
}

__attribute__((noinline)) void GcdItem::SetSeenFlag(const char *str, SceSize len)
{
	m_seenFlag = (sce_paf_strncmp(str, "true", len) == 0);
}

__attribute__((noinline)) void GcdItem::SetDataUsedFlag(const char *str, SceSize len)
{
	m_dataUsedFlag = (sce_paf_strncmp(str, "true", len) == 0);
}

__attribute__((noinline)) void GcdItem::SetListSubjectUtf8(const char *str)
{
	paf::string s(str != NULL ? str : "");
	m_listSubject = Utf8ToUtf16(s);
}

__attribute__((noinline)) void GcdItem::SetMessageSubjectUtf8(const char *str)
{
	paf::string s(str != NULL ? str : "");
	m_messageSubject = Utf8ToUtf16(s);
}

__attribute__((noinline)) void GcdItem::SetReceivedDateIso(const char *str, SceSize len)
{
	paf::string iso;
	iso.assign(str, len);
	m_receivedDateTick = ParseIsoDateToTick(iso);
}

__attribute__((noinline)) void GcdItem::SetSentMessageId(const char *str, SceSize len)
{
	m_sentMessageId.assign(str, len);
}

__attribute__((noinline)) void GcdItem::SetMessageUtf8(const char *str)
{
	paf::string s(str != NULL ? str : "");
	m_message = Utf8ToUtf16(s);
}

__attribute__((noinline)) void GcdItem::SetPostTypeString(const char *str, SceSize len)
{
	(void)len;
	m_postType = sce_paf_atoi(str);
}

void GcdItem::SetGameDataDetail(GcdGameDataDetail *detail)
{
	m_gameDataDetail = detail;
}

void GcdItem::SetNpTitleDetail(GcdNpTitleDetail *detail)
{
	m_npTitleDetail = detail;
}

void GcdItem::SetAttachmentDetail(GcdAttachmentDetail *detail)
{
	m_attachmentDetail = detail;
}

/* --- Core factory / destroy --- */

SceInt32 CreateGcdCore(IGcdCore **outCore, SceInt32 threadPrio, SceSize stackSize)
{
	*outCore = new SceGcdCoreImpl(threadPrio, stackSize);
	return 0;
}

SceInt32 DestroyGcdCore(IGcdCore **core)
{
	if (core != NULL && *core != NULL) {
		delete *core;
		*core = NULL;
	}
	return 0;
}

} /* namespace gcd_core */
