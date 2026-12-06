/*
 * SceInvitationDlgImplPlugin (vs0:sys/external/libcdlg_invitation_impl.suprx):
 * Session Invitation WebAPI core client (SceSiCoreImpl):
 *   - Sync primitives (LwMutex, Sema, ScopedLock) + CheckMessagesDbCorrupt
 *   - NP language table, boundary generator, JSON parser/escaper
 *   - Multipart/mixed builders (session-request, invitation-request)
 *   - SiWebApiFile streaming paf::File adapter (0x80af5001/5004/5005/5051)
 *   - SceSiCoreImpl worker thread & all Session Invitation WebAPI v1 endpoints
 *   - Push event filters (np:service:invitation, np:service:session[:game|:join|:remove])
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
#include "si_common.h"

namespace si_core {

namespace {

static const SceInt32 kErrSyncTimeout = static_cast<SceInt32>(0x80010074u);
static const SceInt32 kErrIoNotFound  = static_cast<SceInt32>(0x80800003u);

/* 20 NP languages indexed by system language registry key 0x00037502 (226562) */
static const char *const kNpLanguageTable[20] = {
	"ja", "en", "fr", "es", "de", "it", "nl", "pt", "ru", "ko",
	"zh-TW", "zh-CN", "fi", "sv", "da", "no", "pl", "pt-BR", "en-GB", "tr"
};

static const char kBoundaryAlphabet[68] =
	"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz1234567890'+_-.";

static const char *const kPushServiceTypes[5] = {
	"np:service:invitation",
	"np:service:session",
	"np:service:session:game",
	"np:service:session:join",
	"np:service:session:remove"
};

struct FieldMaskEntry {
	SceUInt32 mask;
	const char *name;
};

static const FieldMaskEntry kInvitationFieldMasks[] = {
	{ 0x0001u, "fromUser" },
	{ 0x0002u, "receivedDate" },
	{ 0x0004u, "seenFlag" },
	{ 0x0008u, "usedFlag" },
	{ 0x0010u, "expired" },
	{ 0x0020u, "expiredDate" },
	{ 0x0040u, "postType" },
	{ 0x0080u, "message" },
	{ 0x0100u, "indexIconFlag" },
	{ 0x0200u, "npTitleDetail" },
	{ 0x0400u, "session" },
	{ 0x0800u, "session.sessionLockFlag" }
};

static const FieldMaskEntry kSessionFieldMasks[] = {
	{ 0x0001u, "sessionType" },
	{ 0x0002u, "sessionPrivacy" },
	{ 0x0004u, "sessionMaxUser" },
	{ 0x0008u, "sessionName" },
	{ 0x0010u, "sessionStatus" },
	{ 0x0020u, "sessionCreateTimestamp" },
	{ 0x0040u, "sessionCreator" },
	{ 0x0080u, "sessionLockFlag" },
	{ 0x0100u, "availablePlatforms" },
	{ 0x0200u, "members" },
	{ 0x0400u, "npTitleDetail" }
};

static SceInt32 MapKernelSyncError(SceInt32 err)
{
	if (err == SCE_OK)
		return SCE_OK;
	if (err == kErrSyncTimeout)
		return -4;
	return -7;
}

static const char *GetCurrentNpLanguage()
{
	int langIdx = 1;
	if (sceRegMgrSystemParamGetInt(226562, &langIdx) < 0)
		langIdx = 1;
	if (langIdx < 0 || langIdx >= 20)
		return "en";
	return kNpLanguageTable[langIdx];
}

static const char *GetSessionTypeString(const paf::string &val)
{
	if (val == "owner-bind")
		return "owner-bind";
	return "owner-migration";
}

static const char *GetSessionPrivacyString(const paf::string &val)
{
	if (val == "private")
		return "private";
	return "public";
}

static const char *NormalizePlatformString(const paf::string &val)
{
	if (val == "PS4")
		return "PS4";
	return "PSVITA";
}

static paf::string BuildFieldsCsv(const FieldMaskEntry *table, SceSize count, SceUInt32 mask)
{
	paf::string out;
	if (mask == 0)
		mask = 0xFFFFu;
	for (SceSize i = 0; i < count; ++i) {
		if ((mask & table[i].mask) != 0) {
			if (!out.empty())
				out += ",";
			out += table[i].name;
		}
	}
	return out;
}

static void GenerateBoundary(char *out, SceSize len)
{
	unsigned int seed = sceKernelGetProcessTimeLow() ^ 0xF4898D60u;
	sce_paf_srand(seed);
	for (SceSize i = 0; i + 1 < len; ++i) {
		unsigned int r = static_cast<unsigned int>(sce_paf_rand());
		out[i] = kBoundaryAlphabet[r % 67u];
	}
	if (len > 0)
		out[len - 1] = '\0';
}

static SceInt64 ParseIsoDateToTick(const paf::string &iso)
{
	if (iso.empty())
		return 0;
	SceRtcTick tick;
	tick.tick = 0;
	if (sceRtcParseDateTime(&tick, iso.c_str()) >= 0)
		return static_cast<SceInt64>(tick.tick);
	return 0;
}

static SceUInt64 ParseTimestampMsToTick(const paf::string &s)
{
	if (s.empty())
		return 0;
	SceUInt64 ms = 0;
	for (SceSize i = 0; i < s.size(); ++i) {
		char c = s[i];
		if (c < '0' || c > '9')
			break;
		ms = ms * 10ULL + static_cast<SceUInt64>(c - '0');
	}
	if (ms == 0)
		return static_cast<SceUInt64>(ParseIsoDateToTick(s));
	/* Convert Unix epoch ms to SCE RTC microsecond tick (epoch offset 62135596800s) */
	return (ms + 62135596800000ULL) * 1000ULL;
}

static bool IsPngHeader(const void *data, SceSize size)
{
	if (data == NULL || size < 4)
		return false;
	const SceUInt8 *b = static_cast<const SceUInt8 *>(data);
	return b[0] == 0x89u && b[1] == 'P' && b[2] == 'N' && b[3] == 'G';
}

static SceUInt32 ParseDecimalU32(const char *s)
{
	if (s == NULL)
		return 0;
	SceUInt32 v = 0;
	while (*s >= '0' && *s <= '9') {
		v = v * 10u + static_cast<SceUInt32>(*s - '0');
		++s;
	}
	return v;
}

static bool HasSubstr(const char *hay, const char *needle)
{
	if (hay == NULL || needle == NULL)
		return false;
	SceSize nlen = sce_paf_strlen(needle);
	if (nlen == 0)
		return true;
	for (const char *p = hay; *p != '\0'; ++p) {
		if (sce_paf_strncmp(p, needle, nlen) == 0)
			return true;
	}
	return false;
}

static const char *DetectContentType(const char *hdrVal)
{
	if (hdrVal == NULL)
		return "application/octet-stream";
	if (HasSubstr(hdrVal, "image/jpeg"))
		return "image/jpeg";
	if (HasSubstr(hdrVal, "image/png"))
		return "image/png";
	if (HasSubstr(hdrVal, "application/json"))
		return "application/json";
	return "application/octet-stream";
}

/* --- Multipart / JSON stream writer --- */

class StreamWriter {
public:
	virtual ~StreamWriter() {}
	virtual SceInt32 Write(const void *data, SceSize size) = 0;
};

class SizeCountWriter : public StreamWriter {
public:
	SizeCountWriter() : m_total(0) {}
	virtual SceInt32 Write(const void *data, SceSize size)
	{
		(void)data;
		m_total += size;
		return SCE_OK;
	}
	SceSize GetTotal() const { return m_total; }
private:
	SceSize m_total;
};

class BufferWriter : public StreamWriter {
public:
	explicit BufferWriter(paf::vector<SceUInt8> &buf) : m_buf(buf) {}
	virtual SceInt32 Write(const void *data, SceSize size)
	{
		const SceUInt8 *p = static_cast<const SceUInt8 *>(data);
		for (SceSize i = 0; i < size; ++i)
			m_buf.push_back(p[i]);
		return SCE_OK;
	}
private:
	paf::vector<SceUInt8> &m_buf;
};

static SceInt32 WriteFmt(StreamWriter *writer, const char *fmt, ...)
{
	char stackBuf[512];
	va_list ap;
	va_start(ap, fmt);
	int n = sce_paf_vsnprintf(stackBuf, sizeof(stackBuf), fmt, ap);
	va_end(ap);
	if (n <= 0)
		return SCE_OK;
	if (static_cast<SceSize>(n) < sizeof(stackBuf))
		return writer->Write(stackBuf, static_cast<SceSize>(n));

	char *heapBuf = static_cast<char *>(sce_paf_malloc(static_cast<SceSize>(n) + 1));
	if (heapBuf == NULL)
		return kErrCoreIo;
	va_start(ap, fmt);
	sce_paf_vsnprintf(heapBuf, static_cast<SceSize>(n) + 1, fmt, ap);
	va_end(ap);
	SceInt32 ret = writer->Write(heapBuf, static_cast<SceSize>(n));
	sce_paf_free(heapBuf);
	return ret;
}

static SceInt32 WriteBinaryPart(StreamWriter *writer, const char *boundary,
				const char *contentType, const char *description,
				const char *disposition, const void *data, SceSize size)
{
	SceInt32 ret = WriteFmt(writer, "--%s\r\n", boundary);
	if (ret < 0)
		return ret;
	ret = WriteFmt(writer, "Content-Type: %s\r\n", contentType);
	if (ret < 0)
		return ret;
	ret = WriteFmt(writer, "Content-Description: %s\r\n", description);
	if (ret < 0)
		return ret;
	if (disposition != NULL && disposition[0] != '\0') {
		ret = WriteFmt(writer, "Content-Disposition: %s\r\n", disposition);
		if (ret < 0)
			return ret;
	}
	ret = WriteFmt(writer, "Content-Length: %u\r\n", static_cast<unsigned int>(size));
	if (ret < 0)
		return ret;
	ret = WriteFmt(writer, "\r\n");
	if (ret < 0)
		return ret;
	if (data != NULL && size > 0) {
		ret = writer->Write(data, size);
		if (ret < 0)
			return ret;
	}
	return WriteFmt(writer, "\r\n");
}

static SceInt32 EncodeCreateSessionMultipart(const SiCreateSessionParam *param,
					     const char *boundary, StreamWriter *writer)
{
	if (param == NULL || writer == NULL)
		return kErrCoreInvalidArg;

	SceInt32 ret = WriteFmt(writer, "--%s\r\n", boundary);
	if (ret >= 0)
		ret = WriteFmt(writer, "Content-Type: application/json; charset=utf-8\r\n");
	if (ret >= 0)
		ret = WriteFmt(writer, "Content-Description: session-request\r\n");
	if (ret >= 0)
		ret = WriteFmt(writer, "\r\n");
	if (ret >= 0)
		ret = WriteFmt(writer, "{");

	if (ret >= 0)
		ret = WriteFmt(writer, "\"sessionType\":\"%s\",",
			       GetSessionTypeString(param->sessionType));
	if (ret >= 0)
		ret = WriteFmt(writer, "\"sessionPrivacy\":\"%s\",",
			       GetSessionPrivacyString(param->sessionPrivacy));
	if (ret >= 0)
		ret = WriteFmt(writer, "\"sessionMaxUser\":%u,",
			       static_cast<unsigned int>(param->sessionMaxUser));

	if (ret >= 0 && !param->sessionName.empty()) {
		paf::string esc;
		EscapeJsonString(param->sessionName.c_str(), param->sessionName.size(), esc);
		ret = WriteFmt(writer, "\"sessionName\":\"");
		if (ret >= 0)
			ret = writer->Write(esc.c_str(), esc.size());
		if (ret >= 0)
			ret = WriteFmt(writer, "\",");
	}

	if (ret >= 0 && !param->sessionStatus.empty()) {
		paf::string esc;
		EscapeJsonString(param->sessionStatus.c_str(), param->sessionStatus.size(), esc);
		ret = WriteFmt(writer, "\"sessionStatus\":\"");
		if (ret >= 0)
			ret = writer->Write(esc.c_str(), esc.size());
		if (ret >= 0)
			ret = WriteFmt(writer, "\",");
	}

	if (ret >= 0 && !param->localizedNames.empty()) {
		ret = WriteFmt(writer, "\"localizedSessionNames\":[");
		for (SceSize i = 0; i < param->localizedNames.size() && ret >= 0; ++i) {
			paf::string esc;
			EscapeJsonString(param->localizedNames[i].value.c_str(),
					 param->localizedNames[i].value.size(), esc);
			const char *sep = (i + 1 < param->localizedNames.size()) ? "," : "";
			ret = WriteFmt(writer, "{\"npLanguage\":\"%s\",\"sessionName\":\"",
				       param->localizedNames[i].npLanguage.c_str());
			if (ret >= 0)
				ret = writer->Write(esc.c_str(), esc.size());
			if (ret >= 0)
				ret = WriteFmt(writer, "\"}%s", sep);
		}
		if (ret >= 0)
			ret = WriteFmt(writer, "],");
	}

	if (ret >= 0 && !param->localizedStatuses.empty()) {
		ret = WriteFmt(writer, "\"localizedSessionStatus\":[");
		for (SceSize i = 0; i < param->localizedStatuses.size() && ret >= 0; ++i) {
			paf::string esc;
			EscapeJsonString(param->localizedStatuses[i].value.c_str(),
					 param->localizedStatuses[i].value.size(), esc);
			const char *sep = (i + 1 < param->localizedStatuses.size()) ? "," : "";
			ret = WriteFmt(writer, "{\"npLanguage\":\"%s\",\"sessionStatus\":\"",
				       param->localizedStatuses[i].npLanguage.c_str());
			if (ret >= 0)
				ret = writer->Write(esc.c_str(), esc.size());
			if (ret >= 0)
				ret = WriteFmt(writer, "\"}%s", sep);
		}
		if (ret >= 0)
			ret = WriteFmt(writer, "],");
	}

	if (ret >= 0) {
		ret = WriteFmt(writer, "\"availablePlatforms\":[");
		if (param->availablePlatforms.empty()) {
			if (ret >= 0)
				ret = WriteFmt(writer, "\"%s\"%s", "PSVITA", "");
		} else {
			for (SceSize i = 0; i < param->availablePlatforms.size() && ret >= 0; ++i) {
				const char *sep = (i + 1 < param->availablePlatforms.size()) ? "," : "";
				ret = WriteFmt(writer, "\"%s\"%s",
					       NormalizePlatformString(
						       param->availablePlatforms[i]),
					       sep);
			}
		}
		if (ret >= 0)
			ret = WriteFmt(writer, "]");
	}

	if (ret >= 0)
		ret = WriteFmt(writer, "}\r\n");

	if (ret >= 0 && param->sessionData != NULL && param->sessionDataSize > 0) {
		ret = WriteBinaryPart(writer, boundary, "application/octet-stream",
				      "session-data", "attachment",
				      param->sessionData, param->sessionDataSize);
	}
	if (ret >= 0 && param->changeableData != NULL && param->changeableDataSize > 0) {
		ret = WriteBinaryPart(writer, boundary, "application/octet-stream",
				      "changeable-session-data", "attachment",
				      param->changeableData, param->changeableDataSize);
	}
	if (ret >= 0 && param->sessionImage != NULL && param->sessionImageSize > 0) {
		const char *mime = IsPngHeader(param->sessionImage, param->sessionImageSize)
					   ? "image/png"
					   : "image/jpeg";
		ret = WriteBinaryPart(writer, boundary, mime,
				      "session-image", "attachment",
				      param->sessionImage, param->sessionImageSize);
	}

	if (ret >= 0)
		ret = WriteFmt(writer, "--%s--\r\n", boundary);
	return ret;
}

static SceInt32 EncodeSendInvitationMultipart(const SiSendInvitationParam *param,
					      const char *boundary, const char *token,
					      StreamWriter *writer)
{
	if (param == NULL || writer == NULL)
		return kErrCoreInvalidArg;

	SceInt32 ret = WriteFmt(writer, "--%s\r\n", boundary);
	if (ret >= 0)
		ret = WriteFmt(writer, "Content-Type: application/json; charset=utf-8\r\n");
	if (ret >= 0)
		ret = WriteFmt(writer, "Content-Description: invitation-request\r\n");
	if (ret >= 0)
		ret = WriteFmt(writer, "\r\n");
	if (ret >= 0)
		ret = WriteFmt(writer, "{");

	if (ret >= 0) {
		ret = WriteFmt(writer, "\"to\":[");
		for (SceSize i = 0; i < param->recipients.size() && ret >= 0; ++i) {
			paf::string esc;
			EscapeJsonString(param->recipients[i].c_str(),
					 param->recipients[i].size(), esc);
			const char *sep = (i + 1 < param->recipients.size()) ? "," : "";
			ret = WriteFmt(writer, "\"%s\"%s", esc.c_str(), sep);
		}
		if (ret >= 0)
			ret = WriteFmt(writer, "]");
	}

	if (ret >= 0 && !param->message.empty()) {
		paf::string esc;
		EscapeJsonString(param->message.c_str(), param->message.size(), esc);
		ret = WriteFmt(writer, ",\"message\":\"");
		if (ret >= 0)
			ret = writer->Write(esc.c_str(), esc.size());
		if (ret >= 0)
			ret = WriteFmt(writer, "\"");
	}

	if (ret >= 0 && token != NULL && token[0] != '\0')
		ret = WriteFmt(writer, ",\"token\":\"%s\"", token);

	if (ret >= 0)
		ret = WriteFmt(writer, "}\r\n");

	if (ret >= 0 && param->invitationData != NULL && param->invitationDataSize > 0) {
		ret = WriteBinaryPart(writer, boundary, "application/octet-stream",
				      "invitation-data", "attachment",
				      param->invitationData, param->invitationDataSize);
	}

	if (ret >= 0)
		ret = WriteFmt(writer, "--%s--", boundary);
	if (ret >= 0)
		ret = WriteFmt(writer, "\r\n");
	return ret;
}

static paf::string EncodeUpdateSessionJson(const SiUpdateSessionParam *param)
{
	paf::string json("{");
	bool first = true;
	if (param->updateName) {
		paf::string esc;
		EscapeJsonString(param->sessionName.c_str(), param->sessionName.size(), esc);
		json.append("\"sessionName\":\"");
		json.append(esc);
		json.append("\"");
		first = false;
	}
	if (param->updateStatus) {
		if (!first)
			json.append(",");
		paf::string esc;
		EscapeJsonString(param->sessionStatus.c_str(), param->sessionStatus.size(), esc);
		json.append("\"sessionStatus\":\"");
		json.append(esc);
		json.append("\"");
		first = false;
	}
	if (param->updateMaxUser) {
		char buf[48];
		sce_paf_snprintf(buf, sizeof(buf), "%s\"sessionMaxUser\":%u",
				 first ? "" : ",",
				 static_cast<unsigned int>(param->sessionMaxUser));
		json.append(buf);
		first = false;
	}
	if (param->updateLockFlag) {
		char buf[48];
		sce_paf_snprintf(buf, sizeof(buf), "%s\"sessionLockFlag\":%s",
				 first ? "" : ",",
				 param->sessionLockFlag ? "true" : "false");
		json.append(buf);
	}
	json.append("}");
	return json;
}

/* --- Lightweight JSON scanner matching Sony's Session Invitation JSON schemas --- */

class JsonCursor {
public:
	JsonCursor(const char *data, SceSize size)
		: m_data(data), m_size(size), m_pos(0) {}

	void SkipWs()
	{
		while (m_pos < m_size) {
			char c = m_data[m_pos];
			if (c == ' ' || c == '\t' || c == '\r' || c == '\n')
				++m_pos;
			else
				break;
		}
	}

	bool Eof() const { return m_pos >= m_size; }
	char Peek() const { return (m_pos < m_size) ? m_data[m_pos] : '\0'; }

	bool Consume(char ch)
	{
		SkipWs();
		if (m_pos < m_size && m_data[m_pos] == ch) {
			++m_pos;
			return true;
		}
		return false;
	}

	bool ReadString(paf::string &out)
	{
		SkipWs();
		if (m_pos >= m_size || m_data[m_pos] != '"')
			return false;
		++m_pos;
		SceSize start = m_pos;
		while (m_pos < m_size) {
			char c = m_data[m_pos];
			if (c == '\\' && m_pos + 1 < m_size) {
				m_pos += 2;
				continue;
			}
			if (c == '"') {
				UnescapeJsonString(m_data + start, m_pos - start, out);
				++m_pos;
				return true;
			}
			++m_pos;
		}
		return false;
	}

	bool ReadPrimitive(paf::string &out)
	{
		SkipWs();
		SceSize start = m_pos;
		while (m_pos < m_size) {
			char c = m_data[m_pos];
			if (c == ',' || c == '}' || c == ']' ||
			    c == ' ' || c == '\t' || c == '\r' || c == '\n')
				break;
			++m_pos;
		}
		out.assign(m_data + start, m_pos - start);
		return m_pos > start;
	}

	bool ReadBool(bool &out)
	{
		paf::string tok;
		if (Peek() == '"') {
			if (!ReadString(tok))
				return false;
		} else if (!ReadPrimitive(tok)) {
			return false;
		}
		out = (tok == "true");
		return true;
	}

	bool ReadUInt32(SceUInt32 &out)
	{
		paf::string tok;
		if (Peek() == '"') {
			if (!ReadString(tok))
				return false;
		} else if (!ReadPrimitive(tok)) {
			return false;
		}
		out = ParseDecimalU32(tok.c_str());
		return true;
	}

	bool SkipValue()
	{
		SkipWs();
		if (Eof())
			return false;
		char c = Peek();
		if (c == '"') {
			paf::string tmp;
			return ReadString(tmp);
		}
		if (c == '{') {
			++m_pos;
			if (Consume('}'))
				return true;
			while (!Eof()) {
				paf::string k;
				if (!ReadString(k) || !Consume(':') || !SkipValue())
					return false;
				if (Consume('}'))
					return true;
				if (!Consume(','))
					return false;
			}
			return false;
		}
		if (c == '[') {
			++m_pos;
			if (Consume(']'))
				return true;
			while (!Eof()) {
				if (!SkipValue())
					return false;
				if (Consume(']'))
					return true;
				if (!Consume(','))
					return false;
			}
			return false;
		}
		paf::string prim;
		return ReadPrimitive(prim);
	}

private:
	const char *m_data;
	SceSize m_size;
	SceSize m_pos;
};

static bool ParseNpTitleDetail(JsonCursor &cur, SiNpTitleDetail &out)
{
	if (!cur.Consume('{'))
		return false;
	if (cur.Consume('}'))
		return true;
	while (!cur.Eof()) {
		paf::string key;
		if (!cur.ReadString(key) || !cur.Consume(':'))
			return false;
		if (key == "npTitleId")
			cur.ReadString(out.m_npTitleId);
		else if (key == "npTitleName")
			cur.ReadString(out.m_npTitleName);
		else if (key == "npTitleIconUrl")
			cur.ReadString(out.m_npTitleIconUrl);
		else if (key == "npCommunicationId")
			cur.ReadString(out.m_npCommunicationId);
		else if (key == "contentId")
			cur.ReadString(out.m_contentId);
		else if (key == "npTitleType")
			cur.ReadString(out.m_npTitleType);
		else
			cur.SkipValue();

		if (cur.Consume('}'))
			return true;
		if (!cur.Consume(','))
			return false;
	}
	return false;
}

static bool ParseMemberObject(JsonCursor &cur, SiMemberInfo &out)
{
	if (!cur.Consume('{'))
		return false;
	if (cur.Consume('}'))
		return true;
	while (!cur.Eof()) {
		paf::string key;
		if (!cur.ReadString(key) || !cur.Consume(':'))
			return false;
		if (key == "onlineId")
			cur.ReadString(out.onlineId);
		else if (key == "platform")
			cur.ReadString(out.platform);
		else if (key == "date")
			cur.ReadString(out.joinTimestamp);
		else
			cur.SkipValue();

		if (cur.Consume('}'))
			return true;
		if (!cur.Consume(','))
			return false;
	}
	return false;
}

static bool ParseSessionObject(JsonCursor &cur, SiSession &out)
{
	if (!cur.Consume('{'))
		return false;
	if (cur.Consume('}'))
		return true;
	while (!cur.Eof()) {
		paf::string key;
		if (!cur.ReadString(key) || !cur.Consume(':'))
			return false;
		if (key == "sessionId") {
			cur.ReadString(out.m_sessionId);
		} else if (key == "sessionType") {
			cur.ReadString(out.m_sessionType);
		} else if (key == "sessionPrivacy") {
			cur.ReadString(out.m_sessionPrivacy);
		} else if (key == "sessionName") {
			cur.ReadString(out.m_sessionName);
		} else if (key == "sessionStatus") {
			cur.ReadString(out.m_sessionStatus);
		} else if (key == "sessionMaxUser") {
			cur.ReadUInt32(out.m_sessionMaxUser);
		} else if (key == "sessionLockFlag") {
			cur.ReadBool(out.m_sessionLockFlag);
		} else if (key == "sessionCreateTimestamp") {
			paf::string ts;
			if (cur.Peek() == '"')
				cur.ReadString(ts);
			else
				cur.ReadPrimitive(ts);
			out.m_createTimestampTick = ParseTimestampMsToTick(ts);
		} else if (key == "sessionCreator") {
			SiMemberInfo creator;
			if (cur.Peek() == '{') {
				ParseMemberObject(cur, creator);
				out.m_sessionCreator = creator.onlineId;
			} else {
				cur.ReadString(out.m_sessionCreator);
			}
		} else if (key == "availablePlatforms") {
			if (cur.Consume('[')) {
				if (!cur.Consume(']')) {
					while (!cur.Eof()) {
						paf::string p;
						if (cur.ReadString(p))
							out.m_availablePlatforms.push_back(p);
						else
							cur.SkipValue();
						if (cur.Consume(']'))
							break;
						if (!cur.Consume(','))
							break;
					}
				}
			} else {
				cur.SkipValue();
			}
		} else if (key == "members") {
			if (cur.Consume('[')) {
				if (!cur.Consume(']')) {
					while (!cur.Eof()) {
						SiMemberInfo mem;
						if (ParseMemberObject(cur, mem))
							out.m_members.push_back(mem);
						else
							cur.SkipValue();
						if (cur.Consume(']'))
							break;
						if (!cur.Consume(','))
							break;
					}
				}
			} else {
				cur.SkipValue();
			}
		} else if (key == "npTitleDetail") {
			ParseNpTitleDetail(cur, out.m_npTitleDetail);
		} else {
			cur.SkipValue();
		}

		if (cur.Consume('}'))
			return true;
		if (!cur.Consume(','))
			return false;
	}
	return false;
}

static bool ParseInvitationObject(JsonCursor &cur, SiInvitation &out)
{
	if (!cur.Consume('{'))
		return false;
	if (cur.Consume('}'))
		return true;
	while (!cur.Eof()) {
		paf::string key;
		if (!cur.ReadString(key) || !cur.Consume(':'))
			return false;
		if (key == "invitationId") {
			cur.ReadString(out.m_invitationId);
		} else if (key == "sessionId") {
			cur.ReadString(out.m_sessionId);
		} else if (key == "fromUser") {
			SiMemberInfo from;
			if (cur.Peek() == '{') {
				ParseMemberObject(cur, from);
				out.m_fromOnlineId = from.onlineId;
				out.m_fromPlatform = from.platform;
			} else {
				cur.ReadString(out.m_fromOnlineId);
			}
		} else if (key == "receivedDate") {
			cur.ReadString(out.m_receivedDate);
			out.m_receivedDateTick = ParseIsoDateToTick(out.m_receivedDate);
		} else if (key == "updateDate") {
			cur.ReadString(out.m_updateDate);
		} else if (key == "subject") {
			cur.ReadString(out.m_subject);
		} else if (key == "message") {
			cur.ReadString(out.m_message);
		} else if (key == "postType") {
			cur.ReadString(out.m_postType);
		} else if (key == "seenFlag") {
			cur.ReadBool(out.m_seenFlag);
		} else if (key == "usedFlag") {
			cur.ReadBool(out.m_usedFlag);
		} else if (key == "expired") {
			cur.ReadBool(out.m_expiredFlag);
		} else if (key == "sessionLockFlag") {
			cur.ReadBool(out.m_sessionLockFlag);
		} else if (key == "npTitleDetail") {
			ParseNpTitleDetail(cur, out.m_npTitleDetail);
		} else if (key == "session") {
			IntrusivePtr<SiSession> sess(new SiSession());
			if (ParseSessionObject(cur, *sess.Get())) {
				out.m_session = sess;
				if (out.m_sessionId.empty())
					out.m_sessionId = sess->GetSessionId();
				if (sess->IsLocked())
					out.m_sessionLockFlag = true;
			}
		} else {
			cur.SkipValue();
		}

		if (cur.Consume('}'))
			return true;
		if (!cur.Consume(','))
			return false;
	}
	return false;
}

static bool ExtractTopLevelStringField(const paf::string &body, const char *fieldName,
				       paf::string &out)
{
	JsonCursor cur(body.c_str(), body.size());
	if (!cur.Consume('{'))
		return false;
	if (cur.Consume('}'))
		return false;
	while (!cur.Eof()) {
		paf::string key;
		if (!cur.ReadString(key) || !cur.Consume(':'))
			return false;
		if (key == fieldName)
			return cur.ReadString(out);
		cur.SkipValue();
		if (cur.Consume('}'))
			return false;
		if (!cur.Consume(','))
			return false;
	}
	return false;
}

/* --- SiWebApiFile: streaming paf::File wrapper over a WebAPI response --- */

class SiWebApiFile : public paf::File {
public:
	SiWebApiFile(SceInt64 webApiReqId, SceInt64 contentLen)
		: m_reqId(webApiReqId),
		  m_contentLen(contentLen),
		  m_opened(webApiReqId >= 0) {}

	virtual ~SiWebApiFile()
	{
		Close();
	}

	virtual SceInt32 GetFileType() const { return 1; }
	virtual SceInt32 GetCapability() const { return 1; }
	virtual SceInt64 GetFileSize() const
	{
		if (!m_opened)
			return kErrFileClosed;
		if (m_contentLen < 0)
			return kErrFileNoSize;
		return m_contentLen;
	}

	virtual SceInt32 Open(const paf::File::OpenArg *arg)
	{
		(void)arg;
		return kErrFileUnsupported;
	}

	virtual SceInt32 Close()
	{
		if (m_opened && m_reqId >= 0) {
			sceNpWebApiDeleteRequest(m_reqId);
			m_reqId = -1;
			m_opened = false;
		}
		return SCE_OK;
	}

	virtual bool IsOpened() const { return m_opened; }
	virtual bool IsEof() { return !m_opened; }
	virtual SceInt32 Abort()
	{
		if (m_opened && m_reqId >= 0)
			sceNpWebApiAbortRequest(m_reqId);
		return SCE_OK;
	}

	virtual SceInt32 Read(void *buf, SceSize nbyte)
	{
		if (!m_opened)
			return kErrFileClosed;
		if (buf == NULL)
			return kErrFileInvalidArg;
		return sceNpWebApiReadData(m_reqId, buf, nbyte);
	}

	virtual SceInt32 Write(const void *buf, SceSize nbyte)
	{
		(void)buf;
		(void)nbyte;
		return kErrFileUnsupported;
	}

	virtual SceInt64 Seek(SceOff offset, SceInt32 whence)
	{
		(void)offset;
		(void)whence;
		return kErrFileUnsupported;
	}

	virtual SceInt32 Flush() { return kErrFileUnsupported; }
	virtual SceInt32 OpenAsync(const paf::File::OpenArg *arg)
	{
		(void)arg;
		return kErrFileUnsupported;
	}
	virtual SceInt32 CloseAsync() { return kErrFileUnsupported; }
	virtual SceInt32 ReadAsync(void *buf, SceSize nbyte)
	{
		(void)buf;
		(void)nbyte;
		return kErrFileUnsupported;
	}
	virtual SceInt32 WriteAsync(const void *buf, SceSize nbyte)
	{
		(void)buf;
		(void)nbyte;
		return kErrFileUnsupported;
	}
	virtual SceInt32 SeekAsync(SceOff offset, SceInt32 whence)
	{
		(void)offset;
		(void)whence;
		return kErrFileUnsupported;
	}
	virtual SceInt32 FlushAsync() { return kErrFileUnsupported; }
	virtual SceInt32 WaitAsync(SceInt64 *result)
	{
		(void)result;
		return kErrFileUnsupported;
	}
	virtual SceInt32 PollAsync(SceInt64 *result)
	{
		(void)result;
		return kErrFileUnsupported;
	}
	virtual bool IsAsync() const { return false; }

private:
	SceInt64 m_reqId;
	SceInt64 m_contentLen;
	bool m_opened;
};

/* --- Queued core request item --- */

struct CoreReqItem {
	SceInt32 reqId;
	SiReqKind kind;
	paf::string idA;
	paf::string idB;
	SceUInt32 fieldsMask;
	SceInt32 seenFilter;
	bool boolFlag;
	SiSendInvitationParam sendParam;
	SiCreateSessionParam createParam;
	SiUpdateSessionParam updateParam;
	paf::vector<SceUInt8> rawPayload;
};

/* --- Concrete SceSiCoreImpl worker --- */

class SceSiCoreImpl : public ISiCore, public paf::thread::Thread {
public:
	SceSiCoreImpl(SceInt32 priority, SceSize stackSize)
		: paf::thread::Thread(priority, stackSize, "SceSiCoreImpl", NULL),
		  m_libCtxId(-1),
		  m_handleId(-1),
		  m_pushFilterId(-1),
		  m_pushCbId(-1),
		  m_activeWebApiReqId(-1),
		  m_nextReqId(1),
		  m_cb(NULL),
		  m_userData(NULL),
		  m_sentBytes(0),
		  m_totalBytes(0),
		  m_inited(false),
		  m_running(false),
		  m_abortRequested(false)
	{
		sce_paf_memset(&m_ops, 0, sizeof(m_ops));
	}

	virtual ~SceSiCoreImpl()
	{
		Terminate();
	}

	virtual void EntryFunction()
	{
		RunWorker();
	}

	virtual SceInt32 Initialize(SceInt32 libCtxId, const SiWebApiOps *ops,
				    SiCoreCallback cb, void *userData)
	{
		if (m_inited)
			return SCE_OK;
		if (ops == NULL || ops->createRequest == NULL ||
		    ops->createHandle == NULL || ops->deleteHandle == NULL)
			return kErrCoreInvalidArg;

		int signedIn = 0;
		if (SceNpManager_E45E4003(&signedIn) < 0 || signedIn == 0)
			return static_cast<SceInt32>(0x8055050Bu);

		m_libCtxId = libCtxId;
		m_ops = *ops;
		m_cb = cb;
		m_userData = userData;

		SceInt32 ret = m_queueLock.Create("SceSiCoreImplQueue");
		if (ret < 0)
			return ret;
		ret = m_sendSizeLock.Create("SceSessionInvitationCoreSendSizeLock");
		if (ret < 0)
			return ret;
		ret = m_queueSema.Create("SceSiCoreImplSema", 0, 256);
		if (ret < 0)
			return ret;

		m_handleId = m_ops.createHandle(m_libCtxId);
		if (m_handleId < 0)
			return m_handleId;

		if (m_ops.createPushFilter != NULL && m_ops.registerPushCb != NULL) {
			m_pushFilterId = m_ops.createPushFilter(
				m_libCtxId, m_handleId, "sessionInvitation", 0,
				kPushServiceTypes, 5);
			if (m_pushFilterId >= 0) {
				m_pushCbId = m_ops.registerPushCb(
					m_libCtxId, m_pushFilterId,
					reinterpret_cast<void *>(&SceSiCoreImpl::StaticPushCallback),
					this);
			}
		}

		m_running = true;
		m_abortRequested = false;
		ret = paf::thread::Thread::Start();
		if (ret < 0) {
			m_running = false;
			return ret;
		}

		m_inited = true;
		return SCE_OK;
	}

	virtual SceInt32 Terminate()
	{
		if (!m_inited)
			return SCE_OK;

		m_running = false;
		AbortAll();
		m_queueSema.Unlock();
		paf::thread::Thread::Join();

		if (m_pushCbId >= 0 && m_ops.unregisterPushCb != NULL) {
			m_ops.unregisterPushCb(m_libCtxId, m_pushCbId);
			m_pushCbId = -1;
		}
		if (m_pushFilterId >= 0 && m_ops.deletePushFilter != NULL) {
			m_ops.deletePushFilter(m_libCtxId, m_pushFilterId);
			m_pushFilterId = -1;
		}
		if (m_handleId >= 0 && m_ops.deleteHandle != NULL) {
			m_ops.deleteHandle(m_libCtxId, m_handleId);
			m_handleId = -1;
		}

		{
			ScopedLock guard(&m_queueLock);
			m_queue.clear();
		}
		m_queueSema.Destroy();
		m_sendSizeLock.Destroy();
		m_queueLock.Destroy();
		m_inited = false;
		return SCE_OK;
	}

	virtual void AbortAll()
	{
		m_abortRequested = true;
		if (m_activeWebApiReqId >= 0)
			sceNpWebApiAbortRequest(m_activeWebApiReqId);
	}

	virtual SceInt32 RequestInvitationList(const char *sinceDate, SceInt32 seenFilter)
	{
		if (!m_inited)
			return kErrCoreNotInit;
		CoreReqItem item;
		item.kind = SI_REQ_LIST;
		if (sinceDate != NULL)
			item.idA = sinceDate;
		item.seenFilter = seenFilter;
		item.fieldsMask = 0xFFFFu;
		item.boolFlag = false;
		return Enqueue(item);
	}

	virtual SceInt32 RequestInvitationDetail(const char *invitationId, SceUInt32 fieldsMask)
	{
		if (!m_inited)
			return kErrCoreNotInit;
		if (invitationId == NULL || invitationId[0] == '\0')
			return kErrCoreInvalidArg;
		CoreReqItem item;
		item.kind = SI_REQ_DETAIL;
		item.idA = invitationId;
		item.fieldsMask = fieldsMask;
		item.seenFilter = -1;
		item.boolFlag = false;
		return Enqueue(item);
	}

	virtual SceInt32 RequestSessionInfo(const char *sessionId, SceUInt32 fieldsMask)
	{
		if (!m_inited)
			return kErrCoreNotInit;
		if (sessionId == NULL || sessionId[0] == '\0')
			return kErrCoreInvalidArg;
		CoreReqItem item;
		item.kind = SI_REQ_SESSION_INFO;
		item.idA = sessionId;
		item.fieldsMask = fieldsMask;
		item.seenFilter = -1;
		item.boolFlag = false;
		return Enqueue(item);
	}

	virtual SceInt32 RequestUserSessions()
	{
		if (!m_inited)
			return kErrCoreNotInit;
		CoreReqItem item;
		item.kind = SI_REQ_USER_SESSIONS;
		item.fieldsMask = 0xFFFFu;
		item.seenFilter = -1;
		item.boolFlag = false;
		return Enqueue(item);
	}

	virtual SceInt32 RequestLastReceivedId()
	{
		if (!m_inited)
			return kErrCoreNotInit;
		CoreReqItem item;
		item.kind = SI_REQ_LAST_RECEIVED_ID;
		item.fieldsMask = 0;
		item.seenFilter = -1;
		item.boolFlag = false;
		return Enqueue(item);
	}

	virtual SceInt32 RequestSendInvitation(const SiSendInvitationParam *param, bool withToken)
	{
		if (!m_inited)
			return kErrCoreNotInit;
		if (param == NULL || param->sessionId.empty() || param->recipients.empty())
			return kErrCoreInvalidArg;
		CoreReqItem item;
		item.kind = SI_REQ_SEND_INVITATION;
		item.sendParam = *param;
		item.boolFlag = withToken;
		item.fieldsMask = 0;
		item.seenFilter = -1;
		return Enqueue(item);
	}

	virtual SceInt32 RequestUpdateInvitationFlag(const char *invitationId, SceUInt32 flagsMask)
	{
		if (!m_inited)
			return kErrCoreNotInit;
		if (invitationId == NULL || invitationId[0] == '\0')
			return kErrCoreInvalidArg;
		CoreReqItem item;
		item.kind = SI_REQ_UPDATE_INV_FLAG;
		item.idA = invitationId;
		item.fieldsMask = flagsMask;
		item.seenFilter = -1;
		item.boolFlag = false;
		return Enqueue(item);
	}

	virtual SceInt32 RequestDeleteInvitation(const char *invitationId)
	{
		if (!m_inited)
			return kErrCoreNotInit;
		if (invitationId == NULL || invitationId[0] == '\0')
			return kErrCoreInvalidArg;
		CoreReqItem item;
		item.kind = SI_REQ_DELETE_INVITATION;
		item.idA = invitationId;
		item.fieldsMask = 0;
		item.seenFilter = -1;
		item.boolFlag = false;
		return Enqueue(item);
	}

	virtual SceInt32 RequestIndexIcon(const char *invitationId)
	{
		if (!m_inited)
			return kErrCoreNotInit;
		if (invitationId == NULL || invitationId[0] == '\0')
			return kErrCoreInvalidArg;
		CoreReqItem item;
		item.kind = SI_REQ_INDEX_ICON;
		item.idA = invitationId;
		item.fieldsMask = 0;
		item.seenFilter = -1;
		item.boolFlag = false;
		return Enqueue(item);
	}

	virtual SceInt32 RequestInvitationData(const char *invitationId)
	{
		if (!m_inited)
			return kErrCoreNotInit;
		if (invitationId == NULL || invitationId[0] == '\0')
			return kErrCoreInvalidArg;
		CoreReqItem item;
		item.kind = SI_REQ_INVITATION_DATA;
		item.idA = invitationId;
		item.fieldsMask = 0;
		item.seenFilter = -1;
		item.boolFlag = false;
		return Enqueue(item);
	}

	virtual SceInt32 RequestSessionImage(const char *sessionId)
	{
		if (!m_inited)
			return kErrCoreNotInit;
		if (sessionId == NULL || sessionId[0] == '\0')
			return kErrCoreInvalidArg;
		CoreReqItem item;
		item.kind = SI_REQ_SESSION_IMAGE;
		item.idA = sessionId;
		item.fieldsMask = 0;
		item.seenFilter = -1;
		item.boolFlag = false;
		return Enqueue(item);
	}

	virtual SceInt32 RequestSessionData(const char *sessionId)
	{
		if (!m_inited)
			return kErrCoreNotInit;
		if (sessionId == NULL || sessionId[0] == '\0')
			return kErrCoreInvalidArg;
		CoreReqItem item;
		item.kind = SI_REQ_SESSION_DATA;
		item.idA = sessionId;
		item.fieldsMask = 0;
		item.seenFilter = -1;
		item.boolFlag = false;
		return Enqueue(item);
	}

	virtual SceInt32 RequestChangeableData(const char *sessionId)
	{
		if (!m_inited)
			return kErrCoreNotInit;
		if (sessionId == NULL || sessionId[0] == '\0')
			return kErrCoreInvalidArg;
		CoreReqItem item;
		item.kind = SI_REQ_CHANGEABLE_DATA;
		item.idA = sessionId;
		item.fieldsMask = 0;
		item.seenFilter = -1;
		item.boolFlag = false;
		return Enqueue(item);
	}

	virtual SceInt32 RequestCreateSession(const SiCreateSessionParam *param)
	{
		if (!m_inited)
			return kErrCoreNotInit;
		if (param == NULL)
			return kErrCoreInvalidArg;
		CoreReqItem item;
		item.kind = SI_REQ_CREATE_SESSION;
		item.createParam = *param;
		item.fieldsMask = 0;
		item.seenFilter = -1;
		item.boolFlag = false;
		return Enqueue(item);
	}

	virtual SceInt32 RequestDeleteSession(const char *sessionId)
	{
		if (!m_inited)
			return kErrCoreNotInit;
		if (sessionId == NULL || sessionId[0] == '\0')
			return kErrCoreInvalidArg;
		CoreReqItem item;
		item.kind = SI_REQ_DELETE_SESSION;
		item.idA = sessionId;
		item.fieldsMask = 0;
		item.seenFilter = -1;
		item.boolFlag = false;
		return Enqueue(item);
	}

	virtual SceInt32 RequestUpdateSession(const SiUpdateSessionParam *param)
	{
		if (!m_inited)
			return kErrCoreNotInit;
		if (param == NULL || param->sessionId.empty())
			return kErrCoreInvalidArg;
		CoreReqItem item;
		item.kind = SI_REQ_UPDATE_SESSION;
		item.updateParam = *param;
		item.fieldsMask = 0;
		item.seenFilter = -1;
		item.boolFlag = false;
		return Enqueue(item);
	}

	virtual SceInt32 RequestJoinSession(const char *sessionId)
	{
		if (!m_inited)
			return kErrCoreNotInit;
		if (sessionId == NULL || sessionId[0] == '\0')
			return kErrCoreInvalidArg;
		CoreReqItem item;
		item.kind = SI_REQ_JOIN_SESSION;
		item.idA = sessionId;
		item.fieldsMask = 0;
		item.seenFilter = -1;
		item.boolFlag = false;
		return Enqueue(item);
	}

	virtual SceInt32 RequestLeaveSession(const char *sessionId, const char *onlineId)
	{
		if (!m_inited)
			return kErrCoreNotInit;
		if (sessionId == NULL || sessionId[0] == '\0')
			return kErrCoreInvalidArg;
		CoreReqItem item;
		item.kind = SI_REQ_LEAVE_SESSION;
		item.idA = sessionId;
		item.idB = (onlineId != NULL && onlineId[0] != '\0') ? onlineId : "me";
		item.fieldsMask = 0;
		item.seenFilter = -1;
		item.boolFlag = false;
		return Enqueue(item);
	}

	virtual SceInt32 RequestPutSessionImage(const char *sessionId, const void *data, SceSize size)
	{
		if (!m_inited)
			return kErrCoreNotInit;
		if (sessionId == NULL || data == NULL || size == 0)
			return kErrCoreInvalidArg;
		CoreReqItem item;
		item.kind = SI_REQ_PUT_SESSION_IMAGE;
		item.idA = sessionId;
		const SceUInt8 *b = static_cast<const SceUInt8 *>(data);
		item.rawPayload.reserve(size);
		for (SceSize i = 0; i < size; ++i)
			item.rawPayload.push_back(b[i]);
		item.fieldsMask = 0;
		item.seenFilter = -1;
		item.boolFlag = false;
		return Enqueue(item);
	}

	virtual SceInt32 RequestPutChangeableData(const char *sessionId, const void *data, SceSize size)
	{
		if (!m_inited)
			return kErrCoreNotInit;
		if (sessionId == NULL || data == NULL || size == 0)
			return kErrCoreInvalidArg;
		CoreReqItem item;
		item.kind = SI_REQ_PUT_CHANGEABLE_DATA;
		item.idA = sessionId;
		const SceUInt8 *b = static_cast<const SceUInt8 *>(data);
		item.rawPayload.reserve(size);
		for (SceSize i = 0; i < size; ++i)
			item.rawPayload.push_back(b[i]);
		item.fieldsMask = 0;
		item.seenFilter = -1;
		item.boolFlag = false;
		return Enqueue(item);
	}

	virtual SceInt32 GetSendProgress(SceSize *outSent, SceSize *outTotal)
	{
		ScopedLock guard(&m_sendSizeLock);
		if (outSent != NULL)
			*outSent = m_sentBytes;
		if (outTotal != NULL)
			*outTotal = m_totalBytes;
		return SCE_OK;
	}

private:
	SceInt32 Enqueue(CoreReqItem &item)
	{
		ScopedLock guard(&m_queueLock);
		item.reqId = m_nextReqId++;
		m_queue.push_back(item);
		m_queueSema.Unlock();
		return item.reqId;
	}

	void SetSendProgress(SceSize sent, SceSize total)
	{
		ScopedLock guard(&m_sendSizeLock);
		m_sentBytes = sent;
		m_totalBytes = total;
	}

	void EmitCallback(const SiCallbackEvent &ev)
	{
		if (m_cb != NULL)
			m_cb(&ev, m_userData);
	}

	SceInt32 SendHttpRequest(const char *path, SceNpWebApiHttpMethod method,
				 const char *contentType, const void *body, SceSize bodySize,
				 SceInt64 *outReqId, SceInt32 *outHttpStatus,
				 paf::string *outContentType, SceInt64 *outContentLen)
	{
		if (outReqId != NULL)
			*outReqId = -1;
		if (outHttpStatus != NULL)
			*outHttpStatus = 0;
		if (outContentLen != NULL)
			*outContentLen = -1;

		SceNpWebApiContentParameter cp;
		sce_paf_memset(&cp, 0, sizeof(cp));
		cp.contentLength = bodySize;
		cp.pContentType = contentType;

		SceInt64 reqId = -1;
		SceInt32 ret = m_ops.createRequest(
			m_libCtxId, "sessionInvitation", path, method,
			(contentType != NULL || bodySize > 0) ? &cp : NULL,
			NULL, &reqId);
		if (ret < 0)
			return ret;

		m_activeWebApiReqId = reqId;
		SetSendProgress(0, bodySize);

		ret = sceNpWebApiSendRequest(reqId, body, bodySize);
		SetSendProgress(bodySize, bodySize);
		m_activeWebApiReqId = -1;

		if (ret < 0) {
			sceNpWebApiDeleteRequest(reqId);
			return m_abortRequested ? kErrCoreAborted : ret;
		}

		int httpStatus = 0;
		ret = sceNpWebApiGetHttpStatusCode(reqId, &httpStatus);
		if (ret < 0) {
			SceInt32 webErr = sceNpWebApiGetErrorCode();
			sceNpWebApiDeleteRequest(reqId);
			return (webErr < 0) ? webErr : ret;
		}
		if (outHttpStatus != NULL)
			*outHttpStatus = httpStatus;

		char hdrBuf[128];
		SceSize hdrLen = 0;
		if (outContentLen != NULL) {
			sce_paf_memset(hdrBuf, 0, sizeof(hdrBuf));
			if (sceNpWebApiGetHttpResponseHeaderValueLength(
				    reqId, "Content-Length", &hdrLen) >= 0 &&
			    hdrLen < sizeof(hdrBuf) &&
			    sceNpWebApiGetHttpResponseHeaderValue(
				    reqId, "Content-Length", hdrBuf, sizeof(hdrBuf) - 1) >= 0) {
				*outContentLen = static_cast<SceInt64>(ParseDecimalU32(hdrBuf));
			}
		}
		if (outContentType != NULL) {
			sce_paf_memset(hdrBuf, 0, sizeof(hdrBuf));
			if (sceNpWebApiGetHttpResponseHeaderValueLength(
				    reqId, "Content-Type", &hdrLen) >= 0 &&
			    hdrLen < sizeof(hdrBuf) &&
			    sceNpWebApiGetHttpResponseHeaderValue(
				    reqId, "Content-Type", hdrBuf, sizeof(hdrBuf) - 1) >= 0) {
				*outContentType = hdrBuf;
			}
		}

		if (httpStatus < 200 || httpStatus >= 300) {
			sceNpWebApiDeleteRequest(reqId);
			return kErrCoreHttpStatus;
		}

		if (outReqId != NULL)
			*outReqId = reqId;
		else
			sceNpWebApiDeleteRequest(reqId);
		return SCE_OK;
	}

	SceInt32 ReadAllResponse(SceInt64 reqId, paf::string &outBody)
	{
		outBody.clear();
		char chunk[1024];
		for (;;) {
			if (m_abortRequested)
				return kErrCoreAborted;
			SceInt32 n = sceNpWebApiReadData(reqId, chunk, sizeof(chunk));
			if (n < 0)
				return n;
			if (n == 0)
				break;
			outBody.append(chunk, static_cast<SceSize>(n));
		}
		return SCE_OK;
	}

	void ProcessItem(const CoreReqItem &item)
	{
		m_abortRequested = false;
		const char *lang = GetCurrentNpLanguage();
		paf::string path;
		SiCallbackEvent ev;
		ev.reqId = item.reqId;
		ev.kind = item.kind;
		ev.result = SCE_OK;
		ev.invitation = NULL;
		ev.session = NULL;
		ev.mimeType = NULL;

		switch (item.kind) {
		case SI_REQ_LIST: {
			paf::string fields = BuildFieldsCsv(
				kInvitationFieldMasks,
				sizeof(kInvitationFieldMasks) / sizeof(kInvitationFieldMasks[0]),
				item.fieldsMask);
			paf::string extra;
			if (!item.idA.empty()) {
				paf::string part;
				FormatStringV(part, "&sinceUpdateDate=%s", item.idA.c_str());
				extra.append(part);
			}
			if (item.seenFilter == 1)
				extra.append("&seenFlag=true");
			else if (item.seenFilter == 0)
				extra.append("&seenFlag=false");

			FormatStringV(path,
				      "/v1/users/%s/invitations?fields=%s&npLanguage=%s%s",
				      "me", fields.c_str(), lang, extra.c_str());

			SceInt64 reqId = -1;
			SceInt32 ret = SendHttpRequest(path.c_str(), SCE_NP_WEBAPI_HTTP_METHOD_GET,
						       NULL, NULL, 0, &reqId, NULL, NULL, NULL);
			if (ret == SCE_OK) {
				paf::string body;
				ret = ReadAllResponse(reqId, body);
				sceNpWebApiDeleteRequest(reqId);
				if (ret == SCE_OK) {
					JsonCursor cur(body.c_str(), body.size());
					if (cur.Consume('{')) {
						while (!cur.Eof() && !cur.Consume('}')) {
							paf::string k;
							if (!cur.ReadString(k) || !cur.Consume(':'))
								break;
							if (k == "invitations" && cur.Consume('[')) {
								while (!cur.Eof() && !cur.Consume(']')) {
									SiInvitation *inv = new SiInvitation();
									if (ParseInvitationObject(cur, *inv)) {
										SiCallbackEvent itemEv = ev;
										itemEv.invitation = inv;
										EmitCallback(itemEv);
									} else {
										delete inv;
										cur.SkipValue();
									}
									cur.Consume(',');
								}
							} else {
								cur.SkipValue();
							}
							cur.Consume(',');
						}
					} else {
						ret = kErrCoreParse;
					}
				}
			}
			ev.result = ret;
			ev.invitation = NULL;
			EmitCallback(ev);
			break;
		}

		case SI_REQ_DETAIL: {
			paf::string fields = BuildFieldsCsv(
				kInvitationFieldMasks,
				sizeof(kInvitationFieldMasks) / sizeof(kInvitationFieldMasks[0]),
				item.fieldsMask);
			FormatStringV(path,
				      "/v1/users/%s/invitations/%s?fields=%s&npLanguage=%s"
				      "&psVitaTitleIcon=circled&titleIconSize=s",
				      "me", item.idA.c_str(), fields.c_str(), lang);

			SceInt64 reqId = -1;
			SceInt32 ret = SendHttpRequest(path.c_str(), SCE_NP_WEBAPI_HTTP_METHOD_GET,
						       NULL, NULL, 0, &reqId, NULL, NULL, NULL);
			if (ret == SCE_OK) {
				paf::string body;
				ret = ReadAllResponse(reqId, body);
				sceNpWebApiDeleteRequest(reqId);
				if (ret == SCE_OK) {
					SiInvitation *inv = new SiInvitation();
					JsonCursor cur(body.c_str(), body.size());
					if (ParseInvitationObject(cur, *inv)) {
						ev.invitation = inv;
					} else {
						delete inv;
						ret = kErrCoreParse;
					}
				}
			}
			ev.result = ret;
			EmitCallback(ev);
			break;
		}

		case SI_REQ_SESSION_INFO: {
			paf::string fields = BuildFieldsCsv(
				kSessionFieldMasks,
				sizeof(kSessionFieldMasks) / sizeof(kSessionFieldMasks[0]),
				item.fieldsMask);
			FormatStringV(path,
				      "/v1/sessions/%s?fields=%s&npLanguage=%s"
				      "&psVitaTitleIcon=circled&titleIconSize=s",
				      item.idA.c_str(), fields.c_str(), lang);

			SceInt64 reqId = -1;
			SceInt32 ret = SendHttpRequest(path.c_str(), SCE_NP_WEBAPI_HTTP_METHOD_GET,
						       NULL, NULL, 0, &reqId, NULL, NULL, NULL);
			if (ret == SCE_OK) {
				paf::string body;
				ret = ReadAllResponse(reqId, body);
				sceNpWebApiDeleteRequest(reqId);
				if (ret == SCE_OK) {
					SiSession *sess = new SiSession();
					JsonCursor cur(body.c_str(), body.size());
					if (ParseSessionObject(cur, *sess)) {
						ev.session = sess;
					} else {
						delete sess;
						ret = kErrCoreParse;
					}
				}
			}
			ev.result = ret;
			EmitCallback(ev);
			break;
		}

		case SI_REQ_USER_SESSIONS: {
			paf::string fields = BuildFieldsCsv(
				kSessionFieldMasks,
				sizeof(kSessionFieldMasks) / sizeof(kSessionFieldMasks[0]),
				item.fieldsMask);
			FormatStringV(path,
				      "/v1/users/%s/sessions?fields=%s&npLanguage=%s",
				      "me", fields.c_str(), lang);

			SceInt64 reqId = -1;
			SceInt32 ret = SendHttpRequest(path.c_str(), SCE_NP_WEBAPI_HTTP_METHOD_GET,
						       NULL, NULL, 0, &reqId, NULL, NULL, NULL);
			if (ret == SCE_OK) {
				paf::string body;
				ret = ReadAllResponse(reqId, body);
				sceNpWebApiDeleteRequest(reqId);
				if (ret == SCE_OK) {
					JsonCursor cur(body.c_str(), body.size());
					if (cur.Consume('{')) {
						while (!cur.Eof() && !cur.Consume('}')) {
							paf::string k;
							if (!cur.ReadString(k) || !cur.Consume(':'))
								break;
							if (k == "sessions" && cur.Consume('[')) {
								while (!cur.Eof() && !cur.Consume(']')) {
									SiSession *sess = new SiSession();
									if (ParseSessionObject(cur, *sess)) {
										SiCallbackEvent itemEv = ev;
										itemEv.session = sess;
										EmitCallback(itemEv);
									} else {
										delete sess;
										cur.SkipValue();
									}
									cur.Consume(',');
								}
							} else {
								cur.SkipValue();
							}
							cur.Consume(',');
						}
					} else {
						ret = kErrCoreParse;
					}
				}
			}
			ev.result = ret;
			ev.session = NULL;
			EmitCallback(ev);
			break;
		}

		case SI_REQ_LAST_RECEIVED_ID: {
			FormatStringV(path,
				      "/v1/users/%s/invitations/lastReceivedInvitationId",
				      "me");
			SceInt64 reqId = -1;
			SceInt32 ret = SendHttpRequest(path.c_str(), SCE_NP_WEBAPI_HTTP_METHOD_GET,
						       NULL, NULL, 0, &reqId, NULL, NULL, NULL);
			if (ret == SCE_OK) {
				paf::string body;
				ret = ReadAllResponse(reqId, body);
				sceNpWebApiDeleteRequest(reqId);
				if (ret == SCE_OK)
					ExtractTopLevelStringField(body, "lastReceivedInvitationId",
								   ev.textResult);
			}
			ev.result = ret;
			EmitCallback(ev);
			break;
		}

		case SI_REQ_SEND_INVITATION: {
			char boundary[32];
			GenerateBoundary(boundary, sizeof(boundary));

			paf::string token;
			if (item.boolFlag) {
				if (CheckMessagesDbCorrupt() < 0) {
					ev.result = kErrCoreInvalidState;
					EmitCallback(ev);
					break;
				}
				int tokHandle = -1;
				const char *commStr = item.sendParam.npCommunicationId.empty()
							      ? "@default"
							      : item.sendParam.npCommunicationId.c_str();
				if (SceNpCommonPs4_639086A3(commStr, &tokHandle) >= 0 &&
				    tokHandle >= 0) {
					char tokBuf[256];
					sce_paf_memset(tokBuf, 0, sizeof(tokBuf));
					if (SceNpCommonPs4_13798894(tokHandle, tokBuf,
								    sizeof(tokBuf) - 1) >= 0)
						token = tokBuf;
					SceNpCommonPs4_530CAFDA(tokHandle);
				}
			}

			SizeCountWriter sizer;
			SceInt32 ret = EncodeSendInvitationMultipart(
				&item.sendParam, boundary,
				token.empty() ? NULL : token.c_str(), &sizer);
			if (ret >= 0) {
				paf::vector<SceUInt8> payload;
				payload.reserve(sizer.GetTotal());
				BufferWriter bw(payload);
				ret = EncodeSendInvitationMultipart(
					&item.sendParam, boundary,
					token.empty() ? NULL : token.c_str(), &bw);
				if (ret >= 0) {
					FormatStringV(path, "/v1/sessions/%s/invitations",
						      item.sendParam.sessionId.c_str());
					if (item.sendParam.isForward)
						path.append("?forward=true");
					char ct[96];
					sce_paf_snprintf(ct, sizeof(ct),
							 "multipart/mixed; boundary=\"%s\"",
							 boundary);
					ret = SendHttpRequest(
						path.c_str(), SCE_NP_WEBAPI_HTTP_METHOD_POST,
						ct,
						payload.empty() ? NULL : &payload[0],
						payload.size(),
						NULL, NULL, NULL, NULL);
				}
			}
			ev.result = ret;
			EmitCallback(ev);
			break;
		}

		case SI_REQ_UPDATE_INV_FLAG: {
			FormatStringV(path, "/v1/users/%s/invitations/%s",
				      "me", item.idA.c_str());
			paf::string body;
			if ((item.fieldsMask & 0x1u) != 0)
				body = "{\"seenFlag\":true";
			if ((item.fieldsMask & 0x2u) != 0) {
				char part[32];
				sce_paf_snprintf(part, sizeof(part), "%c\"usedFlag\":true",
						 body.empty() ? '{' : ',');
				body += part;
			}
			if (body.empty())
				body = "{\"seenFlag\":true";
			body += "}";

			ev.result = SendHttpRequest(
				path.c_str(), SCE_NP_WEBAPI_HTTP_METHOD_PUT,
				"application/json; charset=utf-8",
				body.c_str(), body.size(),
				NULL, NULL, NULL, NULL);
			EmitCallback(ev);
			break;
		}

		case SI_REQ_DELETE_INVITATION: {
			FormatStringV(path, "/v1/users/%s/invitations/%s",
				      "me", item.idA.c_str());
			ev.result = SendHttpRequest(
				path.c_str(), SCE_NP_WEBAPI_HTTP_METHOD_DELETE,
				NULL, NULL, 0, NULL, NULL, NULL, NULL);
			EmitCallback(ev);
			break;
		}

		case SI_REQ_INDEX_ICON:
		case SI_REQ_INVITATION_DATA:
		case SI_REQ_SESSION_IMAGE:
		case SI_REQ_SESSION_DATA:
		case SI_REQ_CHANGEABLE_DATA: {
			if (item.kind == SI_REQ_INDEX_ICON)
				FormatStringV(path, "/v1/users/%s/invitations/%s/indexIcon",
					      "me", item.idA.c_str());
			else if (item.kind == SI_REQ_INVITATION_DATA)
				FormatStringV(path, "/v1/users/%s/invitations/%s/invitationData",
					      "me", item.idA.c_str());
			else if (item.kind == SI_REQ_SESSION_IMAGE)
				FormatStringV(path, "/v1/sessions/%s/sessionImage",
					      item.idA.c_str());
			else if (item.kind == SI_REQ_SESSION_DATA)
				FormatStringV(path, "/v1/sessions/%s/sessionData",
					      item.idA.c_str());
			else
				FormatStringV(path, "/v1/sessions/%s/changeableSessionData",
					      item.idA.c_str());

			SceInt64 reqId = -1;
			SceInt64 contentLen = -1;
			paf::string ctStr;
			SceInt32 ret = SendHttpRequest(
				path.c_str(), SCE_NP_WEBAPI_HTTP_METHOD_GET,
				NULL, NULL, 0, &reqId, NULL, &ctStr, &contentLen);
			if (ret == SCE_OK && reqId >= 0) {
				ev.mimeType = DetectContentType(ctStr.c_str());
				ev.streamFile = paf::common::SharedPtr<paf::File>(
					new SiWebApiFile(reqId, contentLen));
			}
			ev.result = ret;
			EmitCallback(ev);
			break;
		}

		case SI_REQ_CREATE_SESSION: {
			char boundary[32];
			GenerateBoundary(boundary, sizeof(boundary));
			SizeCountWriter sizer;
			SceInt32 ret = EncodeCreateSessionMultipart(
				&item.createParam, boundary, &sizer);
			if (ret >= 0) {
				paf::vector<SceUInt8> payload;
				payload.reserve(sizer.GetTotal());
				BufferWriter bw(payload);
				ret = EncodeCreateSessionMultipart(
					&item.createParam, boundary, &bw);
				if (ret >= 0) {
					char ct[96];
					sce_paf_snprintf(ct, sizeof(ct),
							 "multipart/mixed; boundary=\"%s\"",
							 boundary);
					SceInt64 reqId = -1;
					ret = SendHttpRequest(
						"/v1/sessions", SCE_NP_WEBAPI_HTTP_METHOD_POST,
						ct,
						payload.empty() ? NULL : &payload[0],
						payload.size(),
						&reqId, NULL, NULL, NULL);
					if (ret == SCE_OK) {
						paf::string body;
						ret = ReadAllResponse(reqId, body);
						sceNpWebApiDeleteRequest(reqId);
						if (ret == SCE_OK)
							ExtractTopLevelStringField(
								body, "sessionId", ev.textResult);
					}
				}
			}
			ev.result = ret;
			EmitCallback(ev);
			break;
		}

		case SI_REQ_DELETE_SESSION: {
			FormatStringV(path, "/v1/sessions/%s", item.idA.c_str());
			ev.result = SendHttpRequest(
				path.c_str(), SCE_NP_WEBAPI_HTTP_METHOD_DELETE,
				NULL, NULL, 0, NULL, NULL, NULL, NULL);
			EmitCallback(ev);
			break;
		}

		case SI_REQ_UPDATE_SESSION: {
			FormatStringV(path, "/v1/sessions/%s", item.updateParam.sessionId.c_str());
			paf::string body = EncodeUpdateSessionJson(&item.updateParam);
			ev.result = SendHttpRequest(
				path.c_str(), SCE_NP_WEBAPI_HTTP_METHOD_PUT,
				"application/json",
				body.c_str(), body.size(),
				NULL, NULL, NULL, NULL);
			EmitCallback(ev);
			break;
		}

		case SI_REQ_JOIN_SESSION: {
			FormatStringV(path, "/v1/sessions/%s/members", item.idA.c_str());
			ev.result = SendHttpRequest(
				path.c_str(), SCE_NP_WEBAPI_HTTP_METHOD_POST,
				NULL, NULL, 0, NULL, NULL, NULL, NULL);
			EmitCallback(ev);
			break;
		}

		case SI_REQ_LEAVE_SESSION: {
			FormatStringV(path, "/v1/sessions/%s/members/%s",
				      item.idA.c_str(), item.idB.c_str());
			ev.result = SendHttpRequest(
				path.c_str(), SCE_NP_WEBAPI_HTTP_METHOD_DELETE,
				NULL, NULL, 0, NULL, NULL, NULL, NULL);
			EmitCallback(ev);
			break;
		}

		case SI_REQ_PUT_SESSION_IMAGE: {
			FormatStringV(path, "/v1/sessions/%s/sessionImage", item.idA.c_str());
			const void *ptr = item.rawPayload.empty() ? NULL : &item.rawPayload[0];
			const char *mime = IsPngHeader(ptr, item.rawPayload.size())
						   ? "image/png"
						   : "image/jpeg";
			ev.result = SendHttpRequest(
				path.c_str(), SCE_NP_WEBAPI_HTTP_METHOD_PUT,
				mime, ptr, item.rawPayload.size(),
				NULL, NULL, NULL, NULL);
			EmitCallback(ev);
			break;
		}

		case SI_REQ_PUT_CHANGEABLE_DATA: {
			FormatStringV(path, "/v1/sessions/%s/changeableSessionData",
				      item.idA.c_str());
			const void *ptr = item.rawPayload.empty() ? NULL : &item.rawPayload[0];
			ev.result = SendHttpRequest(
				path.c_str(), SCE_NP_WEBAPI_HTTP_METHOD_PUT,
				"application/octet-stream", ptr, item.rawPayload.size(),
				NULL, NULL, NULL, NULL);
			EmitCallback(ev);
			break;
		}

		default:
			break;
		}
	}

	void RunWorker()
	{
		while (m_running) {
			SceUInt32 waitUs = 100000u;
			m_queueSema.Lock(&waitUs);
			sceNpWebApiCheckCallback();
			if (!m_running)
				break;

			CoreReqItem item;
			bool hasItem = false;
			{
				ScopedLock guard(&m_queueLock);
				if (!m_queue.empty()) {
					item = m_queue[0];
					m_queue.erase(m_queue.begin());
					hasItem = true;
				}
			}
			if (hasItem)
				ProcessItem(item);
		}
	}

	static void StaticPushCallback(SceInt32 userCtxId, SceInt32 cbId,
				       const char *serviceName, const char *dataType,
				       const SceNpPeerAddress *to,
				       const SceNpPeerAddress *from,
				       const char *data, SceSize dataLen, void *userArg)
	{
		(void)userCtxId;
		(void)cbId;
		(void)to;
		(void)from;
		SceSiCoreImpl *self = static_cast<SceSiCoreImpl *>(userArg);
		if (self == NULL || dataType == NULL)
			return;
		(void)serviceName;

		SiCallbackEvent ev;
		ev.reqId = 0;
		ev.kind = SI_REQ_PUSH;
		ev.result = SCE_OK;
		ev.invitation = NULL;
		ev.session = NULL;
		ev.mimeType = dataType;

		if (data != NULL && dataLen > 0) {
			paf::string body(data, dataLen);
			if (sce_paf_strcmp(dataType, "np:service:session:join") == 0 ||
			    sce_paf_strcmp(dataType, "np:service:session:remove") == 0) {
				ExtractTopLevelStringField(body, "sessionId", ev.textResult);
			} else {
				ExtractTopLevelStringField(body, "date", ev.textResult);
			}
		}
		self->EmitCallback(ev);
	}

	SceInt32 m_libCtxId;
	SceInt32 m_handleId;
	SceInt32 m_pushFilterId;
	SceInt32 m_pushCbId;
	SceInt64 m_activeWebApiReqId;
	SceInt32 m_nextReqId;
	SiWebApiOps m_ops;
	SiCoreCallback m_cb;
	void *m_userData;
	LwMutex m_queueLock;
	LwMutex m_sendSizeLock;
	Sema m_queueSema;
	paf::vector<CoreReqItem> m_queue;
	SceSize m_sentBytes;
	SceSize m_totalBytes;
	bool m_inited;
	bool m_running;
	bool m_abortRequested;
};

} /* namespace */

/* --- LwMutex / Sema / ScopedLock --- */

LwMutex::LwMutex() : m_created(false)
{
	sce_paf_memset(&m_work, 0, sizeof(m_work));
}

LwMutex::~LwMutex()
{
	Destroy();
}

SceInt32 LwMutex::Create(const char *name)
{
	if (m_created)
		return SCE_OK;
	SceInt32 ret = sceKernelCreateLwMutex(&m_work, name, 2, 0, NULL);
	if (ret == SCE_OK)
		m_created = true;
	return MapKernelSyncError(ret);
}

SceInt32 LwMutex::Destroy()
{
	if (!m_created)
		return SCE_OK;
	SceInt32 ret = sceKernelDeleteLwMutex(&m_work);
	m_created = false;
	return MapKernelSyncError(ret);
}

SceInt32 LwMutex::Lock(SceUInt32 *timeoutUs)
{
	if (!m_created)
		return -7;
	return MapKernelSyncError(sceKernelLockLwMutex(&m_work, 1, timeoutUs));
}

SceInt32 LwMutex::Unlock()
{
	if (!m_created)
		return -7;
	return MapKernelSyncError(sceKernelUnlockLwMutex(&m_work, 1));
}

SceInt32 LwMutex::TryLock()
{
	if (!m_created)
		return -7;
	return MapKernelSyncError(sceKernelTryLockLwMutex(&m_work, 1));
}

Sema::Sema() : m_semaId(-1) {}

Sema::~Sema()
{
	Destroy();
}

SceInt32 Sema::Create(const char *name, SceInt32 initCount, SceInt32 maxCount)
{
	if (m_semaId >= 0)
		return SCE_OK;
	SceUID id = sceKernelCreateSema(name, 0, initCount, maxCount, NULL);
	if (id < 0)
		return MapKernelSyncError(id);
	m_semaId = id;
	return SCE_OK;
}

SceInt32 Sema::Destroy()
{
	if (m_semaId < 0)
		return SCE_OK;
	SceInt32 ret = sceKernelDeleteSema(m_semaId);
	m_semaId = -1;
	return MapKernelSyncError(ret);
}

SceInt32 Sema::Lock(SceUInt32 *timeoutUs)
{
	if (m_semaId < 0)
		return -7;
	return MapKernelSyncError(sceKernelWaitSemaCB(m_semaId, 1, timeoutUs));
}

SceInt32 Sema::Unlock()
{
	if (m_semaId < 0)
		return -7;
	return MapKernelSyncError(sceKernelSignalSema(m_semaId, 1));
}

SceInt32 Sema::TryLock()
{
	if (m_semaId < 0)
		return -7;
	return MapKernelSyncError(sceKernelPollSema(m_semaId, 1));
}

ScopedLock::ScopedLock(SyncBase *sync) : m_sync(sync)
{
	if (m_sync != NULL)
		m_sync->Lock(NULL);
}

ScopedLock::~ScopedLock()
{
	if (m_sync != NULL)
		m_sync->Unlock();
}

/* --- Shared core utility helpers --- */

SceInt32 FormatStringV(paf::string &out, const char *fmt, ...)
{
	char stackBuf[256];
	va_list ap;
	va_start(ap, fmt);
	int n = sce_paf_vsnprintf(stackBuf, sizeof(stackBuf), fmt, ap);
	va_end(ap);
	if (n < 0)
		return kErrCoreInvalidArg;
	if (static_cast<SceSize>(n) < sizeof(stackBuf)) {
		out.assign(stackBuf, static_cast<SceSize>(n));
		return SCE_OK;
	}
	char *heapBuf = static_cast<char *>(sce_paf_malloc(static_cast<SceSize>(n) + 1));
	if (heapBuf == NULL)
		return kErrCoreIo;
	va_start(ap, fmt);
	sce_paf_vsnprintf(heapBuf, static_cast<SceSize>(n) + 1, fmt, ap);
	va_end(ap);
	out.assign(heapBuf, static_cast<SceSize>(n));
	sce_paf_free(heapBuf);
	return SCE_OK;
}

SceInt32 ConvertUtf16ToUtf8(const wchar_t *src, SceSize srcLen, paf::string &out)
{
	if (src == NULL)
		return kErrCoreInvalidArg;
	paf::wstring ws(src, srcLen);
	paf::common::Utf16ToUtf8(ws, &out);
	return SCE_OK;
}

SceInt32 ConvertUtf8ToUtf16(const char *src, SceSize srcLen, paf::wstring &out)
{
	if (src == NULL)
		return kErrCoreInvalidArg;
	paf::string s(src, srcLen);
	paf::common::Utf8ToUtf16(s, &out, 0);
	return SCE_OK;
}

SceInt64 GetCurrentTickUs()
{
	SceRtcTick tick;
	tick.tick = 0;
	sceRtcGetCurrentTick(&tick);
	return static_cast<SceInt64>(tick.tick);
}

SceInt32 CheckMessagesDbCorrupt()
{
	char mountPoint[32];
	sce_paf_memset(mountPoint, 0, sizeof(mountPoint));
	if (sceAppMgrAppDataMount(102, mountPoint) < 0)
		return SCE_OK;

	paf::string corruptPath;
	FormatStringV(corruptPath, "%s%s", mountPoint, "/messages.db-corrupt");

	SceIoStat st;
	sce_paf_memset(&st, 0, sizeof(st));
	SceInt32 ret = sceIoGetstat(corruptPath.c_str(), &st);
	if (ret == SCE_OK)
		return kErrIoNotFound;
	return SCE_OK;
}

SceInt32 EscapeJsonString(const char *src, SceSize len, paf::string &out)
{
	out.clear();
	if (src == NULL)
		return SCE_OK;
	for (SceSize i = 0; i < len; ++i) {
		unsigned char c = static_cast<unsigned char>(src[i]);
		switch (c) {
		case '"':  out += "\\\""; break;
		case '\\': out += "\\\\"; break;
		case '\b': out += "\\b"; break;
		case '\f': out += "\\f"; break;
		case '\n': out += "\\n"; break;
		case '\r': out += "\\r"; break;
		case '\t': out += "\\t"; break;
		default:
			if (c < 0x20u) {
				char hex[8];
				sce_paf_snprintf(hex, sizeof(hex), "\\u%04x",
						 static_cast<unsigned int>(c));
				out.append(hex);
			} else {
				char ch = static_cast<char>(c);
				out.append(&ch, 1);
			}
			break;
		}
	}
	return SCE_OK;
}

SceInt32 UnescapeJsonString(const char *src, SceSize len, paf::string &out)
{
	out.clear();
	if (src == NULL)
		return SCE_OK;
	for (SceSize i = 0; i < len; ++i) {
		if (src[i] == '\\' && i + 1 < len) {
			++i;
			char ch = src[i];
			switch (ch) {
			case '"':  ch = '"'; break;
			case '\\': ch = '\\'; break;
			case '/':  ch = '/'; break;
			case 'b':  ch = '\b'; break;
			case 'f':  ch = '\f'; break;
			case 'n':  ch = '\n'; break;
			case 'r':  ch = '\r'; break;
			case 't':  ch = '\t'; break;
			default:   break;
			}
			out.append(&ch, 1);
		} else {
			out.append(&src[i], 1);
		}
	}
	return SCE_OK;
}

/* --- Data model dtors/ctors --- */

SiNpTitleDetail::~SiNpTitleDetail() {}

SiSession::SiSession()
	: m_sessionMaxUser(0),
	  m_createTimestampTick(0),
	  m_sessionLockFlag(false) {}

SiSession::~SiSession() {}

SiInvitation::SiInvitation()
	: m_receivedDateTick(0),
	  m_seenFlag(false),
	  m_usedFlag(false),
	  m_expiredFlag(false),
	  m_sessionLockFlag(false) {}

SiInvitation::~SiInvitation() {}

/* --- Factory --- */

SceInt32 CreateSiCore(ISiCore **outCore, SceInt32 priority, SceSize stackSize)
{
	if (outCore == NULL)
		return kErrCoreInvalidArg;
	*outCore = new SceSiCoreImpl(priority, stackSize);
	return (*outCore != NULL) ? SCE_OK : kErrCoreIo;
}

SceInt32 DestroySiCore(ISiCore **core)
{
	if (core == NULL || *core == NULL)
		return SCE_OK;
	(*core)->Terminate();
	delete *core;
	*core = NULL;
	return SCE_OK;
}

} /* namespace si_core */
