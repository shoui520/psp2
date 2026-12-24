/*
 * SceInvitationDlgImplPlugin (vs0:sys/external/libcdlg_invitation_impl.suprx):
 * the response as a file, the JSON reader, the body writer and small data models.
 */
#include <stddef.h>
#include <stdarg.h>
#include <scetypes.h>
#include <std/stdio.h>
#include <std/stdlib.h>
#include <std/string.h>
#include <kernel/processmgr.h>
#include <rtc.h>
#include "si_core_base.h"

extern "C" {
int sceRegMgrSystemParamGetInt(SceInt32 id, SceInt32 *outVal);
}

#define SI_MAX(a, b)	((a) >= (b) ? (a) : (b))

namespace si_core {

/* results of paf::File's operations */
static const int32_t kFileErrInternal     = static_cast<int32_t>(0x80AF5001u);
static const int32_t kFileErrNotSupported = static_cast<int32_t>(0x80AF5004u);
static const int32_t kFileErrNoSize       = static_cast<int32_t>(0x80AF5051u);

/* --- SiWebApiFile --- */

SiWebApiFile::SiWebApiFile(SiRequestBase *req)
	: m_opened(false)
	, m_totalSize(0)
	, m_pos(0)
	, m_req(req)
{
	if (m_req.Get() != NULL) {
		SceSize length = 0;
		if (m_req->GetContentLengthHeader(&length) >= 0)
			m_totalSize = length;
	}
}

SiWebApiFile::~SiWebApiFile()
{
}

int32_t SiWebApiFile::GetCapability() const
{
	return 87;
}

int64_t SiWebApiFile::GetFileSize() const
{
	if (m_totalSize != 0)
		return m_totalSize;
	return kFileErrNoSize;
}

int32_t SiWebApiFile::Open(const OpenArg *)
{
	m_pos = 0;
	m_opened = true;
	return 0;
}

int32_t SiWebApiFile::OpenAsync(const OpenArg *)
{
	return kFileErrNotSupported;
}

int32_t SiWebApiFile::Close()
{
	if (m_opened)
		m_req->CloseRequest();
	m_opened = false;
	return 0;
}

int32_t SiWebApiFile::CloseAsync()
{
	return kFileErrNotSupported;
}

bool SiWebApiFile::IsOpened() const
{
	return m_opened;
}

bool SiWebApiFile::IsEof()
{
	return m_pos >= m_totalSize;
}

int32_t SiWebApiFile::Abort()
{
	if (m_req->Abort() != 0)
		return kFileErrInternal;
	return 0;
}

int32_t SiWebApiFile::Read(void *buf, size_t nbyte)
{
	SceInt32 ret = m_req->Read(buf, nbyte);
	if (ret >= 0)
		m_pos += ret;
	return ret;
}

int32_t SiWebApiFile::ReadAsync(void *, size_t)
{
	return kFileErrNotSupported;
}

int32_t SiWebApiFile::Write(const void *, size_t)
{
	return kFileErrNotSupported;
}

int32_t SiWebApiFile::WriteAsync(const void *, size_t)
{
	return kFileErrNotSupported;
}

int64_t SiWebApiFile::Seek(int64_t offset, int32_t whence)
{
	SceInt32 pos;

	switch (whence) {
	case 0:
		pos = offset;
		if (pos < 0 || pos >= m_totalSize)
			m_pos = 0;
		else
			m_pos = pos;
		break;
	case 1:
		pos = m_pos + static_cast<SceInt32>(offset);
		if (pos >= 0 && pos < m_totalSize)
			m_pos = pos;
		break;
	case 2:
		pos = (m_totalSize - 1) + static_cast<SceInt32>(offset);
		if (pos < 0 || pos >= m_totalSize)
			m_pos = m_totalSize - 1;
		else
			m_pos = pos;
		break;
	default:
		break;
	}
	return m_pos;
}

int32_t SiWebApiFile::SeekAsync(int64_t, int32_t)
{
	return kFileErrNotSupported;
}

int32_t SiWebApiFile::Flush()
{
	return kFileErrNotSupported;
}

int32_t SiWebApiFile::FlushAsync()
{
	return kFileErrNotSupported;
}

int32_t SiWebApiFile::WaitAsync(int64_t *)
{
	return kFileErrNotSupported;
}

int32_t SiWebApiFile::PollAsync(int64_t *)
{
	return kFileErrNotSupported;
}

/* --- helpers --- */

void MatchJsonKey(const JsonToken *tok, SceInt32 *outState, const JsonKeyState *keys, SceSize count)
{
	for (SceSize i = 0; i < count; ++i) {
		if (sce_paf_strncmp(tok->data, keys[i].key,
				    SI_MAX(sce_paf_strlen(keys[i].key), tok->length)) == 0) {
			*outState = keys[i].state;
			return;
		}
	}
}

SceUInt64 ParseIsoDateToTick(const paf::string &iso)
{
	SceRtcTick utc;
	sceRtcParseDateTime(&utc, iso.c_str());
	return utc.tick;
}

const char *GetNpLanguageString(SceInt32 langId)
{
	switch (langId) {
	case 0: return "ja";
	case 1: return "en";
	case 2: return "fr";
	case 3: return "es";
	case 4: return "de";
	case 5: return "it";
	case 6: return "nl";
	case 7: return "pt";
	case 8: return "ru";
	case 9: return "ko";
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

const char *GetNpSystemLanguage()
{
	SceInt32 langId = 1;
	if (sceRegMgrSystemParamGetInt(0x00037502, &langId) != 0)
		return "en";
	return GetNpLanguageString(langId);
}

void GenerateMultipartBoundary(paf::string &outBoundary)
{
	char boundary[49];
	sce_paf_memset(boundary, 0, sizeof(boundary));
	char alphabet[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz1234567890'+_-.";

	sce_paf_srand(msg_api::GetCurrentTick());
	for (SceInt32 i = 0; i < 48; ++i) {
		SceUInt32 now = sceKernelGetProcessTimeLow();
		boundary[i] = alphabet[(sce_paf_rand() + now) % (sizeof(alphabet) - 1)];
	}
	boundary[48] = '\0';
	outBoundary = boundary;
}

SceInt32 WriteStreamFormatted(char **scratch, SceSize *cap, SiIoStream *stream, const char *fmt, ...)
{
	va_list ap;
	va_start(ap, fmt);
	SceSize length = sce_paf_vsnprintf(NULL, 0, fmt, ap);
	char *buf = *scratch;
	if (buf == NULL)
		return length;
	if (*cap < length) {
		*cap = length + 1;
		buf = static_cast<char *>(sce_paf_realloc(buf, *cap));
		*scratch = buf;
	}
	sce_paf_vsnprintf(buf, *cap, fmt, ap);
	va_end(ap);

	SceInt32 ret = stream->Write(buf, length);
	if (ret == 0)
		ret = length;
	return ret;
}

/* the bytes of the UTF-8 character that starts with ch; 0 for one inside a character */
static inline SceUInt32 GetUtf8CharLength(char ch)
{
	return static_cast<SceUInt8>(__builtin_clz(~(ch << 24)));
}

SceInt32 WriteJsonEscaped(char *scratch, SceSize cap, SiIoStream *stream, const char *str)
{
	if (scratch != NULL) {
		SceSize i = 0;
		SceInt32 total = 0;
		SceSize pos = 0;
		SceSize length = str != NULL ? sce_paf_strlen(str) : 0;
		for (; i < length; ++i) {
			SceInt32 ch = *str;
			SceUInt32 bytes = 1;
			if (ch >= 0x80)
				bytes = GetUtf8CharLength(ch);
			switch (bytes) {
			case 1:
				switch (ch) {
				case '"':
				case '/':
				case '\\':
					scratch[pos++] = '\\';
					scratch[pos++] = *str;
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
					scratch[pos++] = '\\';
					scratch[pos++] = 'f';
					break;
				case '\b':
					scratch[pos++] = '\\';
					scratch[pos++] = 'f';
					break;
				default:
					scratch[pos++] = ch;
					break;
				}
				break;
			case 2:
				scratch[pos++] = str[0];
				scratch[pos++] = str[1];
				str += 1;
				i += 1;
				break;
			case 3:
				scratch[pos++] = str[0];
				scratch[pos++] = str[1];
				scratch[pos++] = str[2];
				str += 2;
				i += 2;
				break;
			default:
				break;
			}
			if (pos >= cap - 3) {
				SceInt32 ret = stream->Write(scratch, pos);
				if (ret < 0)
					return ret;
				total += pos;
				pos = 0;
			}
			++str;
		}
		if (pos != 0) {
			SceInt32 ret = stream->Write(scratch, pos);
			if (ret < 0)
				return ret;
			total += pos;
		}
		return total;
	}

	SceInt32 total = 0;
	SceSize i = 0;
	SceSize length = str != NULL ? sce_paf_strlen(str) : 0;
	while (i < length) {
		SceInt32 ch = str[i];
		SceUInt32 bytes = 1;
		if (ch >= 0x80)
			bytes = GetUtf8CharLength(ch);
		if (bytes == 1) {
			++i;
			switch (ch) {
			case '"':
			case '/':
			case '\\':
			case '\b':
			case '\f':
			case '\n':
			case '\r':
			case '\t':
				total += 2;
				break;
			default:
				total += 1;
				break;
			}
		} else {
			total += bytes;
			i += bytes;
		}
	}
	return total;
}

SceInt32 WriteDataSourcePayload(char **scratch, SceSize *cap, SiIoStream *stream,
				const DataSource *src, SceSize chunkHint, SceSize totalSize)
{
	SceInt32 chunkSize = (chunkHint + 127) & ~127;
	if (chunkSize < 1024)
		chunkSize = 1024;

	switch (src->type) {
	case DATA_SOURCE_MEMORY: {
		SceSize rest = totalSize;
		while (rest != 0) {
			SceSize size = rest > static_cast<SceSize>(chunkSize) ? chunkSize : rest;
			SceInt32 ret = stream->Write(static_cast<const char *>(src->ptr) + src->size - rest,
						     size);
			if (ret < 0)
				return ret;
			rest -= size;
		}
		break;
	}
	case DATA_SOURCE_FILE:
		if (*scratch != NULL) {
			msg_api::FileStream file;
			if (!file.Open(static_cast<const char *>(src->ptr),
				       msg_api::FileStream::OPEN_READ))
				return kErrIoFailed;
			SceSize total = 0;
			for (;;) {
				SceInt32 size = file.Read(*scratch, *cap);
				if (size == 0)
					break;
				if (size < 0)
					return kErrIoFailed;
				SceInt32 ret = stream->Write(*scratch, size);
				if (ret < 0)
					return ret;
				total += size;
			}
			if (total != totalSize)
				return kErrIoFailed;
		}
		break;
	default:
		break;
	}
	return totalSize;
}

SceInt32 WriteMultipartBinaryPart(SceSize *totalBytes, char **scratch, SceSize *cap,
				  SiIoStream *stream, const DataSource *src, SceSize chunkHint,
				  const char *boundary, const char *contentType,
				  const char *description, const char *disposition)
{
	SceSize size = 0;
	switch (src->type) {
	case DATA_SOURCE_MEMORY:
		size = src->size;
		break;
	case DATA_SOURCE_FILE:
		if (!msg_api::FileExists(paf::string(static_cast<const char *>(src->ptr)), &size) ||
		    size == 0)
			return kErrIoFailed;
		break;
	default:
		return kErrInvalidArg;
	}
	if (size == 0)
		return 0;

	SceInt32 ret = WriteStreamFormatted(scratch, cap, stream, "--%s\r\n", boundary);
	if (ret < 0)
		return ret;
	*totalBytes += ret;
	if (contentType != NULL) {
		ret = WriteStreamFormatted(scratch, cap, stream, "Content-Type: %s\r\n", contentType);
		if (ret < 0)
			return ret;
		*totalBytes += ret;
	}
	if (description != NULL) {
		ret = WriteStreamFormatted(scratch, cap, stream, "Content-Description: %s\r\n",
					   description);
		if (ret < 0)
			return ret;
		*totalBytes += ret;
	}
	if (disposition != NULL) {
		ret = WriteStreamFormatted(scratch, cap, stream, "Content-Disposition: %s\r\n",
					   disposition);
		if (ret < 0)
			return ret;
		*totalBytes += ret;
	}
	ret = WriteStreamFormatted(scratch, cap, stream, "Content-Length: %u\r\n", size);
	if (ret < 0)
		return ret;
	*totalBytes += ret;
	ret = WriteStreamFormatted(scratch, cap, stream, "\r\n");
	if (ret < 0)
		return ret;
	*totalBytes += ret;
	ret = WriteDataSourcePayload(scratch, cap, stream, src, chunkHint, size);
	if (ret < 0)
		return ret;
	*totalBytes += size;
	ret = WriteStreamFormatted(scratch, cap, stream, "\r\n");
	if (ret < 0)
		return ret;
	*totalBytes += ret;
	return ret;
}

void BuildFieldsQuery(const FieldMaskEntry *entries, SceSize count, SceUInt32 fieldsMask,
		      paf::string &out)
{
	if ((fieldsMask & 1) == 0)
		out = "@default";
	for (SceSize i = 0; i < count; ++i) {
		if ((fieldsMask & entries[i].mask) == entries[i].mask)
			out.append(msg_api::FormatString("%s%s", out.size() == 0 ? "" : ",",
							 entries[i].name));
	}
}

PlatformBit ParsePlatformName(const char *str, SceSize len)
{
	if (sce_paf_strncmp(str, "PSVITA", len) == 0)
		return PLATFORM_PSVITA;
	if (sce_paf_strncmp(str, "PS4", len) == 0)
		return PLATFORM_PS4;
	return PLATFORM_NONE;
}

const char *FormatPlatformName(SceInt32 platform)
{
	switch (platform) {
	case PLATFORM_PSVITA:
		return "PSVITA";
	case PLATFORM_PS4:
		return "PS4";
	default:
		return "";
	}
}

SceUInt32 CountUtf8Chars(const char *str, SceSize byteLen)
{
	const char *end = str + byteLen;
	SceUInt32 count = 0;
	while (str < end) {
		SceUInt32 bytes = GetUtf8CharLength(*str);
		if (bytes == 0)
			bytes = 1;
		str += bytes;
		++count;
	}
	return count;
}

/* the platform number of a push event to PlatformBit */
SceInt32 MapPushPlatformType(SceInt32 type)
{
	switch (type) {
	case 1:
		return PLATFORM_PS3;
	case 2:
		return PLATFORM_PSVITA;
	case 3:
		return PLATFORM_PS4;
	default:
		return PLATFORM_NONE;
	}
}

/* --- StreamingJsonParser --- */

StreamingJsonParser::~StreamingJsonParser()
{
}

void UnescapeJsonRange(const char *begin, const char *end, paf::string &out)
{
	SceSize size = end - begin + 1;
	char *buf = static_cast<char *>(sce_paf_malloc(size));
	if (buf == NULL)
		return;
	sce_paf_memset(buf, 0, size);

	const char *src = begin;
	char *dst = buf;
	while (src < end) {
		SceInt32 ch = *src++;
		if (ch == '\\') {
			switch (*src++) {
			case '"':
				*dst++ = '"';
				break;
			case '\\':
				*dst++ = '\\';
				break;
			case '/':
				*dst++ = '/';
				break;
			case 'b':
				*dst++ = '\b';
				break;
			case 'f':
				*dst++ = '\f';
				break;
			case 'n':
				*dst++ = '\n';
				break;
			case 'r':
				*dst++ = '\r';
				break;
			case 't':
				*dst++ = '\t';
				break;
			default:
				break;
			}
		} else {
			*dst++ = ch;
		}
	}
	out = buf;
	sce_paf_free(buf);
}

void StreamingJsonParser::Feed(const char *buf, SceSize len, void *ctx)
{
	const char *cur = buf;
	const char *end = buf + len;
	const char *start = buf;

	while (cur != end && cur != NULL) {
		switch (*cur) {
		case ' ':
		case '\t':
		case '\n':
		case '\r':
			if (!m_inString) {
				if (cur - start > 0)
					m_accum.append(start, cur - start);
				start = cur + 1;
			}
			break;
		case ':':
			if (!m_inString) {
				JsonToken tok;
				tok.tokenKind = JSON_TOK_KEY;
				tok.valueKind = JSON_VAL_STRING;
				tok.data = m_accum.c_str();
				tok.length = m_accum.size();
				OnJsonToken(&tok, ctx);
				m_accum.clear();
				m_valKind = JSON_VAL_NUMBER;
				start = cur + 1;
			}
			break;
		case '"':
			if (m_prevChar == '\\')
				break;
			if (!m_inString) {
				m_valKind = JSON_VAL_STRING;
				m_accum.clear();
				m_inString = true;
				const char *text = ++cur;
				while (cur != end && cur != NULL) {
					if (*cur == '"' && m_prevChar != '\\') {
						m_accum.append(text, cur - text);
						m_inString = false;
						start = cur + 1;
						break;
					}
					m_prevChar = *cur++;
				}
				if (m_inString) {
					m_accum.append(text, cur - text);
					m_prevChar = *(end - 1);
					return;
				}
			} else {
				m_accum.append(start, cur - start);
				m_inString = false;
				start = cur + 1;
			}
			break;
		case 't':
		case 'f':
			if (!m_inString && m_valKind == JSON_VAL_NONE) {
				m_valKind = JSON_VAL_BOOL;
				start = cur;
			}
			break;
		case 'n':
			if (!m_inString && m_valKind == JSON_VAL_NONE) {
				m_valKind = JSON_VAL_NULL;
				start = cur;
			}
			break;
		case '0':
		case '1':
		case '2':
		case '3':
		case '4':
		case '5':
		case '6':
		case '7':
		case '8':
		case '9':
			if (!m_inString && m_valKind == JSON_VAL_NONE) {
				m_valKind = JSON_VAL_NUMBER;
				start = cur;
			}
			break;
		case ',':
		case ']':
		case '}':
			if (!m_inString) {
				if (cur - start > 0)
					m_accum.append(start, cur - start);
				JsonToken tok;
				if (m_valKind != JSON_VAL_NONE) {
					sce_paf_memset(&tok, 0, sizeof(tok));
					tok.tokenKind = JSON_TOK_VALUE;
					tok.valueKind = m_valKind;
					if (m_valKind == JSON_VAL_STRING)
						UnescapeJsonRange(m_accum.c_str(),
								  m_accum.c_str() + m_accum.size(),
								  m_accum);
					tok.data = m_accum.c_str();
					tok.length = m_accum.size();
					OnJsonToken(&tok, ctx);
				}
				m_accum.clear();
				m_valKind = JSON_VAL_NONE;
				switch (*cur) {
				case ']':
					sce_paf_memset(&tok, 0, sizeof(tok));
					tok.tokenKind = JSON_TOK_ARR_END;
					OnJsonToken(&tok, ctx);
					break;
				case '}':
					sce_paf_memset(&tok, 0, sizeof(tok));
					tok.tokenKind = JSON_TOK_OBJ_END;
					OnJsonToken(&tok, ctx);
					break;
				default:
					break;
				}
				start = cur + 1;
			}
			break;
		case '[':
			if (!m_inString) {
				JsonToken tok;
				sce_paf_memset(&tok, 0, sizeof(tok));
				tok.tokenKind = JSON_TOK_ARR_BEGIN;
				OnJsonToken(&tok, ctx);
				start = cur + 1;
			}
			break;
		case '{':
			if (!m_inString) {
				JsonToken tok;
				sce_paf_memset(&tok, 0, sizeof(tok));
				tok.tokenKind = JSON_TOK_OBJ_BEGIN;
				OnJsonToken(&tok, ctx);
				start = cur + 1;
			}
			break;
		default:
			break;
		}
		m_prevChar = *cur++;
	}
	if (cur - start > 0)
		m_accum.append(start, cur - start);
}

StreamingJsonParser::StreamingJsonParser()
	: m_inString(false)
	, m_valKind(JSON_VAL_NONE)
	, m_prevChar('\0')
{
}

/* --- SiMember --- */

SiMember::SiMember()
	: m_platform(PLATFORM_NONE)
{
}

SiMember::~SiMember()
{
}

void SiMember::SetOnlineId(const char *str, SceSize len)
{
	m_onlineId.assign(str, len);
}

const char *SiMember::GetOnlineId() const
{
	return m_onlineId.c_str();
}

void SiMember::SetPlatformString(const char *str, SceSize len)
{
	m_platform = ParsePlatformName(str, len);
}

SceInt32 SiMember::GetPlatform() const
{
	return m_platform;
}

/* --- SiNpTitleDetail --- */

SiNpTitleDetail::SiNpTitleDetail()
{
}

SiNpTitleDetail::~SiNpTitleDetail()
{
}

void SiNpTitleDetail::SetNpTitleId(const char *str, SceSize len)
{
	m_npTitleId.assign(str, len);
}

void SiNpTitleDetail::SetNpTitleName(const char *str, SceSize len)
{
	m_npTitleName.assign(str, len);
}

void SiNpTitleDetail::SetNpTitleIconUrl(const char *str, SceSize len)
{
	m_npTitleIconUrl.assign(str, len);
}

void SiNpTitleDetail::SetNpCommunicationId(const char *str, SceSize len)
{
	m_npCommunicationId.assign(str, len);
}

void SiNpTitleDetail::SetContentId(const char *str, SceSize len)
{
	m_contentId.assign(str, len);
}

} /* namespace si_core */
