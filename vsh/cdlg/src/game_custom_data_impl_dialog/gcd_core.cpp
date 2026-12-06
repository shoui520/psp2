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

/* 20 NP languages indexed by system language registry key 226562 */
static const char *const kNpLanguageTable[20] = {
	"ja", "en", "fr", "es", "de", "it", "nl", "pt", "ru", "ko",
	"zh-TW", "zh-CN", "fi", "sv", "da", "no", "pl", "pt-BR", "en-GB", "tr"
};

/* Boundary character set (67 chars matching 0x8104C5EC) */
static const char kBoundaryAlphabet[68] =
	"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz1234567890'+_-.";

/* Message field bitmask table (matching unk_81050D5C) */
struct FieldMaskEntry {
	SceUInt32 mask;
	const char *name;
};

static const FieldMaskEntry kMessageFieldMasks[] = {
	{ 0x040u, "message" },
	{ 0x010u, "gameDataDetail" },
	{ 0x200u, "postType" },
	{ 0x020u, "npTitleDetail" },
	{ 0x080u, "toOnlineIds" },
	{ 0x100u, "attachmentDetail" }
};

/* Message item key state mapping (matching off_81050D8C) */
struct JsonKeyState {
	const char *key;
	SceInt32 state;
};

static const JsonKeyState kMessageItemKeys[] = {
	{ "itemId",            2 },
	{ "fromUser",          3 },
	{ "toOnlineIds",       5 },
	{ "transferredFromPS3", 6 },
	{ "seenFlag",          7 },
	{ "dataUsedFlag",      8 },
	{ "messageSubject",    9 },
	{ "receivedDate",      10 },
	{ "postType",          11 },
	{ "sentMessageId",     12 },
	{ "contentKeys",       13 },
	{ "message",           14 },
	{ "gameDataDetail",    15 },
	{ "npTitleDetail",     20 },
	{ "attachmentDetail",  26 }
};

/* List item key state mapping (matching off_81050E04) */
static const JsonKeyState kListItemKeys[] = {
	{ "itemId",            2 },
	{ "fromUser",          3 },
	{ "transferredFromPS3", 5 },
	{ "seenFlag",          6 },
	{ "dataUsedFlag",      7 },
	{ "receivedDate",      9 },
	{ "postType",          10 },
	{ "gameDataDetail",    11 }
};

/* Parse ISO-8601 date string via sceRtcParseDateTime into UTC tick (microseconds) */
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

static SceInt32 LookupKeyState(const JsonKeyState *table, SceSize count, const char *key)
{
	for (SceSize i = 0; i < count; ++i) {
		if (sce_paf_strcmp(table[i].key, key) == 0)
			return table[i].state;
	}
	return 0;
}

/* Writer interface used by multipart/mixed streaming encoder */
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

static SceInt32 WriteFormatted(char **scratch, SceSize *cap, StreamWriter *writer,
			       const char *fmt, ...)
{
	va_list ap;
	va_start(ap, fmt);
	int needed = sce_paf_vsnprintf(NULL, 0, fmt, ap);
	va_end(ap);
	if (needed <= 0)
		return 0;

	SceSize req = static_cast<SceSize>(needed);
	if (*scratch == NULL || *cap < req + 1) {
		SceSize newCap = req + 1;
		char *grown = static_cast<char *>(sce_paf_realloc(*scratch, newCap));
		if (grown == NULL)
			return kErrOutOfMemory;
		*scratch = grown;
		*cap = newCap;
	}

	va_start(ap, fmt);
	sce_paf_vsnprintf(*scratch, *cap, fmt, ap);
	va_end(ap);

	SceInt32 wr = writer->Write(*scratch, req);
	return (wr == SCE_OK) ? static_cast<SceInt32>(req) : wr;
}

static SceInt32 WriteMultipartBinaryPart(char **scratch, SceSize *cap, StreamWriter *writer,
					 const char *boundary, const char *contentType,
					 const char *description, const char *disposition,
					 const void *data, SceSize dataSize)
{
	SceInt32 ret = WriteFormatted(scratch, cap, writer, "--%s\r\n", boundary);
	if (ret < 0)
		return ret;
	ret = WriteFormatted(scratch, cap, writer, "Content-Type: %s\r\n", contentType);
	if (ret < 0)
		return ret;
	ret = WriteFormatted(scratch, cap, writer, "Content-Description: %s\r\n", description);
	if (ret < 0)
		return ret;
	if (disposition != NULL && disposition[0] != '\0') {
		ret = WriteFormatted(scratch, cap, writer, "Content-Disposition: %s\r\n", disposition);
		if (ret < 0)
			return ret;
	}
	ret = WriteFormatted(scratch, cap, writer, "Content-Length: %u\r\n",
			     static_cast<unsigned int>(dataSize));
	if (ret < 0)
		return ret;
	ret = WriteFormatted(scratch, cap, writer, "\r\n");
	if (ret < 0)
		return ret;
	if (data != NULL && dataSize > 0) {
		ret = writer->Write(data, dataSize);
		if (ret < 0)
			return ret;
	}
	return WriteFormatted(scratch, cap, writer, "\r\n");
}

static bool IsPngImage(const void *data, SceSize size)
{
	if (data == NULL || size < 4)
		return false;
	const SceUInt8 *b = static_cast<const SceUInt8 *>(data);
	return b[0] == 0x89u && b[1] == 'P' && b[2] == 'N' && b[3] == 'G';
}

/* Build full multipart/mixed payload for POST /v1/gameCustomData/items */
static SceInt32 EncodeSendMultipart(const IGcdSendParam *param, const char *boundary,
				    const char *token, StreamWriter *writer)
{
	char *scratch = NULL;
	SceSize cap = 0;
	SceInt32 ret = SCE_OK;

	/* Part 1: JSON metadata */
	ret = WriteFormatted(&scratch, &cap, writer, "--%s\r\n", boundary);
	if (ret >= 0)
		ret = WriteFormatted(&scratch, &cap, writer,
				     "Content-Type: application/json; charset=utf-8\r\n");
	if (ret >= 0)
		ret = WriteFormatted(&scratch, &cap, writer,
				     "Content-Description: message\r\n");
	if (ret >= 0)
		ret = WriteFormatted(&scratch, &cap, writer, "\r\n");
	if (ret >= 0)
		ret = WriteFormatted(&scratch, &cap, writer, "{");

	/* "to":[...] */
	if (ret >= 0) {
		ret = WriteFormatted(&scratch, &cap, writer, "\"to\":[");
		const paf::vector<paf::string> &to = param->GetRecipients();
		for (SceSize i = 0; i < to.size() && ret >= 0; ++i) {
			const char *comma = (i + 1 < to.size()) ? "," : "";
			ret = WriteFormatted(&scratch, &cap, writer, "\"%s\"%s",
					     to[i].c_str(), comma);
		}
		if (ret >= 0)
			ret = WriteFormatted(&scratch, &cap, writer, "],");
	}

	/* "item":{...} */
	if (ret >= 0)
		ret = WriteFormatted(&scratch, &cap, writer, "\"item\":{");

	/* "message":"..." */
	if (ret >= 0) {
		paf::string escMsg;
		EscapeJsonString(param->GetMessage().c_str(), param->GetMessage().size(), escMsg);
		ret = WriteFormatted(&scratch, &cap, writer, "\"message\":\"");
		if (ret >= 0 && !escMsg.empty())
			ret = writer->Write(escMsg.c_str(), escMsg.size());
		if (ret >= 0)
			ret = WriteFormatted(&scratch, &cap, writer, "\"");
	}

	/* ,"gameDataDetail":{...} */
	if (ret >= 0) {
		ret = WriteFormatted(&scratch, &cap, writer, ",\"gameDataDetail\":{");

		paf::string escName;
		EscapeJsonString(param->GetDataName().c_str(), param->GetDataName().size(), escName);
		if (ret >= 0)
			ret = WriteFormatted(&scratch, &cap, writer, "\"dataName\":\"");
		if (ret >= 0 && !escName.empty())
			ret = writer->Write(escName.c_str(), escName.size());
		if (ret >= 0)
			ret = WriteFormatted(&scratch, &cap, writer, "\",");

		const paf::vector<LocalizedString> &locNames = param->GetLocalizedDataNames();
		if (ret >= 0 && !locNames.empty()) {
			ret = WriteFormatted(&scratch, &cap, writer, "\"localizedDataNames\":[");
			for (SceSize i = 0; i < locNames.size() && ret >= 0; ++i) {
				paf::string escVal;
				EscapeJsonString(locNames[i].value.c_str(),
						 locNames[i].value.size(), escVal);
				const char *comma = (i + 1 < locNames.size()) ? "," : "";
				ret = WriteFormatted(&scratch, &cap, writer,
						     "{\"npLanguage\":\"%s\",\"dataName\":\"",
						     locNames[i].language.c_str());
				if (ret >= 0 && !escVal.empty())
					ret = writer->Write(escVal.c_str(), escVal.size());
				if (ret >= 0)
					ret = WriteFormatted(&scratch, &cap, writer, "\"}%s", comma);
			}
			if (ret >= 0)
				ret = WriteFormatted(&scratch, &cap, writer, "],");
		}

		paf::string escDesc;
		EscapeJsonString(param->GetDataDescription().c_str(),
				 param->GetDataDescription().size(), escDesc);
		if (ret >= 0)
			ret = WriteFormatted(&scratch, &cap, writer, "\"dataDescription\":\"");
		if (ret >= 0 && !escDesc.empty())
			ret = writer->Write(escDesc.c_str(), escDesc.size());
		if (ret >= 0)
			ret = WriteFormatted(&scratch, &cap, writer, "\",");

		const paf::vector<LocalizedString> &locDescs = param->GetLocalizedDataDescriptions();
		if (ret >= 0 && !locDescs.empty()) {
			ret = WriteFormatted(&scratch, &cap, writer, "\"localizedDataDescriptions\":[");
			for (SceSize i = 0; i < locDescs.size() && ret >= 0; ++i) {
				paf::string escVal;
				EscapeJsonString(locDescs[i].value.c_str(),
						 locDescs[i].value.size(), escVal);
				const char *comma = (i + 1 < locDescs.size()) ? "," : "";
				ret = WriteFormatted(&scratch, &cap, writer,
						     "{\"npLanguage\":\"%s\",\"dataDescription\":\"",
						     locDescs[i].language.c_str());
				if (ret >= 0 && !escVal.empty())
					ret = writer->Write(escVal.c_str(), escVal.size());
				if (ret >= 0)
					ret = WriteFormatted(&scratch, &cap, writer, "\"}%s", comma);
			}
			if (ret >= 0)
				ret = WriteFormatted(&scratch, &cap, writer, "],");
		}

		if (ret >= 0 && param->GetExpireMinutes() > 0) {
			ret = WriteFormatted(&scratch, &cap, writer, "\"expireMinutes\":\"%d\",",
					     param->GetExpireMinutes());
		}

		const paf::vector<paf::string> &platforms = param->GetAvailablePlatforms();
		if (ret >= 0) {
			ret = WriteFormatted(&scratch, &cap, writer, "\"availablePlatforms\":[");
			if (platforms.empty()) {
				ret = WriteFormatted(&scratch, &cap, writer, "\"%s\"", "PSVITA");
			} else {
				for (SceSize i = 0; i < platforms.size() && ret >= 0; ++i) {
					const char *comma = (i + 1 < platforms.size()) ? "," : "";
					ret = WriteFormatted(&scratch, &cap, writer, "\"%s\"%s",
							     platforms[i].c_str(), comma);
				}
			}
			if (ret >= 0)
				ret = WriteFormatted(&scratch, &cap, writer, "]");
		}

		if (ret >= 0)
			ret = WriteFormatted(&scratch, &cap, writer, "}");
	}

	/* ,"attachmentDetail":{...} for URL mode */
	if (ret >= 0 && param->IsUrlMode()) {
		ret = WriteFormatted(&scratch, &cap, writer, ",\"attachmentDetail\":{");
		if (ret >= 0)
			ret = WriteFormatted(&scratch, &cap, writer, "\"type\":\"url\",");
		if (ret >= 0)
			ret = WriteFormatted(&scratch, &cap, writer, "\"value\":\"%s\"",
					     param->GetDataUrl().c_str());
		if (ret >= 0 && param->GetWithItemId())
			ret = WriteFormatted(&scratch, &cap, writer, ",\"withItemId\":true");
		if (ret >= 0)
			ret = WriteFormatted(&scratch, &cap, writer, "}");
	}

	/* Optional forward token */
	if (ret >= 0 && token != NULL && token[0] != '\0')
		ret = WriteFormatted(&scratch, &cap, writer, ",\"token\":\"%s\"", token);

	/* Close item and root object */
	if (ret >= 0)
		ret = WriteFormatted(&scratch, &cap, writer, "}}\r\n");

	/* Part 2: Optional binary game data */
	if (ret >= 0 && !param->IsUrlMode() &&
	    param->GetData() != NULL && param->GetDataSize() > 0) {
		ret = WriteMultipartBinaryPart(&scratch, &cap, writer, boundary,
					       "application/octet-stream",
					       "game-data-binary-0",
					       "attachment",
					       param->GetData(),
					       param->GetDataSize());
	}

	/* Part 3: Optional thumbnail image (JPEG or PNG) */
	if (ret >= 0 && param->GetThumbnail() != NULL && param->GetThumbnailSize() > 0) {
		const char *mime = IsPngImage(param->GetThumbnail(), param->GetThumbnailSize())
					   ? "image/png"
					   : "image/jpeg";
		ret = WriteMultipartBinaryPart(&scratch, &cap, writer, boundary,
					       mime,
					       "game-data-thumbnail-0",
					       "attachment",
					       param->GetThumbnail(),
					       param->GetThumbnailSize());
	}

	/* Closing boundary */
	if (ret >= 0)
		ret = WriteFormatted(&scratch, &cap, writer, "--%s--", boundary);

	if (scratch != NULL)
		sce_paf_free(scratch);

	return (ret >= 0) ? SCE_OK : ret;
}

/* --- Simple JSON scanner for Sony Game Custom Data responses --- */

class JsonReader {
public:
	JsonReader(const char *src, SceSize len)
		: m_src(src), m_len(len), m_pos(0) {}

	void SkipWs()
	{
		while (m_pos < m_len) {
			char c = m_src[m_pos];
			if (c == ' ' || c == '\t' || c == '\r' || c == '\n')
				++m_pos;
			else
				break;
		}
	}

	bool Consume(char ch)
	{
		SkipWs();
		if (m_pos < m_len && m_src[m_pos] == ch) {
			++m_pos;
			return true;
		}
		return false;
	}

	char Peek()
	{
		SkipWs();
		return (m_pos < m_len) ? m_src[m_pos] : '\0';
	}

	bool ReadString(paf::string &out)
	{
		out.clear();
		if (!Consume('"'))
			return false;
		SceSize start = m_pos;
		while (m_pos < m_len) {
			char c = m_src[m_pos];
			if (c == '\\' && m_pos + 1 < m_len) {
				m_pos += 2;
				continue;
			}
			if (c == '"') {
				UnescapeJsonString(m_src + start, m_pos - start, out);
				++m_pos;
				return true;
			}
			++m_pos;
		}
		return false;
	}

	bool ReadPrimitive(paf::string &out)
	{
		out.clear();
		SkipWs();
		SceSize start = m_pos;
		while (m_pos < m_len) {
			char c = m_src[m_pos];
			if (c == ',' || c == '}' || c == ']' ||
			    c == ' ' || c == '\t' || c == '\r' || c == '\n')
				break;
			++m_pos;
		}
		if (m_pos == start)
			return false;
		out.assign(m_src + start, m_pos - start);
		return true;
	}

	bool ReadBool(bool &out)
	{
		paf::string tok;
		if (!ReadPrimitive(tok))
			return false;
		out = (tok == "true");
		return true;
	}

	void SkipValue()
	{
		char c = Peek();
		if (c == '"') {
			paf::string tmp;
			ReadString(tmp);
		} else if (c == '{') {
			++m_pos;
			while (m_pos < m_len && Peek() != '}') {
				paf::string k;
				if (!ReadString(k))
					break;
				Consume(':');
				SkipValue();
				Consume(',');
			}
			Consume('}');
		} else if (c == '[') {
			++m_pos;
			while (m_pos < m_len && Peek() != ']') {
				SkipValue();
				Consume(',');
			}
			Consume(']');
		} else {
			paf::string tmp;
			ReadPrimitive(tmp);
		}
	}

	bool ReadStringArray(paf::vector<paf::string> &out)
	{
		if (!Consume('['))
			return false;
		while (m_pos < m_len && Peek() != ']') {
			paf::string s;
			if (ReadString(s))
				out.push_back(s);
			else
				SkipValue();
			Consume(',');
		}
		return Consume(']');
	}

private:
	const char *m_src;
	SceSize m_len;
	SceSize m_pos;
};

static void ParseGameDataDetail(JsonReader &jr, GcdGameDataDetail &gd)
{
	if (!jr.Consume('{')) {
		jr.SkipValue();
		return;
	}
	while (jr.Peek() != '\0' && jr.Peek() != '}') {
		paf::string key;
		if (!jr.ReadString(key))
			break;
		jr.Consume(':');

		if (key == "dataName") {
			jr.ReadString(gd.m_dataName);
		} else if (key == "dataDescription") {
			jr.ReadString(gd.m_dataDescription);
		} else if (key == "expiredDate") {
			jr.ReadString(gd.m_expiredDate);
			gd.m_expiredDateTick = ParseIsoDateToTick(gd.m_expiredDate);
		} else if (key == "availablePlatforms") {
			jr.ReadStringArray(gd.m_availablePlatforms);
		} else if (key == "type") {
			paf::string v;
			jr.ReadString(v);
			if (v == "url")
				gd.m_hasData = false;
			else if (v == "gameData")
				gd.m_hasData = true;
		} else if (key == "value") {
			jr.ReadString(gd.m_dataUrl);
		} else {
			jr.SkipValue();
		}
		jr.Consume(',');
	}
	jr.Consume('}');
}

static void ParseNpTitleDetail(JsonReader &jr, GcdNpTitleDetail &td)
{
	if (!jr.Consume('{')) {
		jr.SkipValue();
		return;
	}
	while (jr.Peek() != '\0' && jr.Peek() != '}') {
		paf::string key;
		if (!jr.ReadString(key))
			break;
		jr.Consume(':');

		if (key == "npTitleId")
			jr.ReadString(td.m_npTitleId);
		else if (key == "npTitleName")
			jr.ReadString(td.m_npTitleName);
		else if (key == "npTitleIconUrl")
			jr.ReadString(td.m_npTitleIconUrl);
		else if (key == "npCommunicationId")
			jr.ReadString(td.m_npCommunicationId);
		else if (key == "contentId")
			jr.ReadString(td.m_contentId);
		else
			jr.SkipValue();

		jr.Consume(',');
	}
	jr.Consume('}');
}

static void ParseAttachmentDetail(JsonReader &jr, GcdAttachmentDetail &ad)
{
	if (!jr.Consume('{')) {
		jr.SkipValue();
		return;
	}
	while (jr.Peek() != '\0' && jr.Peek() != '}') {
		paf::string key;
		if (!jr.ReadString(key))
			break;
		jr.Consume(':');

		if (key == "type")
			jr.ReadString(ad.m_type);
		else if (key == "value")
			jr.ReadString(ad.m_url);
		else
			jr.SkipValue();

		jr.Consume(',');
	}
	jr.Consume('}');
}

static void ParseFromUser(JsonReader &jr, paf::string &outOnlineId)
{
	if (!jr.Consume('{')) {
		jr.SkipValue();
		return;
	}
	while (jr.Peek() != '\0' && jr.Peek() != '}') {
		paf::string key;
		if (!jr.ReadString(key))
			break;
		jr.Consume(':');
		if (key == "onlineId")
			jr.ReadString(outOnlineId);
		else
			jr.SkipValue();
		jr.Consume(',');
	}
	jr.Consume('}');
}

static void ParseItemObject(JsonReader &jr, GcdItem &item, bool isMessageDetail)
{
	if (!jr.Consume('{')) {
		jr.SkipValue();
		return;
	}

	const JsonKeyState *table = isMessageDetail ? kMessageItemKeys : kListItemKeys;
	SceSize count = isMessageDetail
				? (sizeof(kMessageItemKeys) / sizeof(kMessageItemKeys[0]))
				: (sizeof(kListItemKeys) / sizeof(kListItemKeys[0]));

	while (jr.Peek() != '\0' && jr.Peek() != '}') {
		paf::string key;
		if (!jr.ReadString(key))
			break;
		jr.Consume(':');

		SceInt32 st = LookupKeyState(table, count, key.c_str());
		if (isMessageDetail) {
			switch (st) {
			case 2: jr.ReadString(item.m_itemId); break;
			case 3: ParseFromUser(jr, item.m_fromOnlineId); break;
			case 5: jr.ReadStringArray(item.m_toOnlineIds); break;
			case 6: jr.ReadBool(item.m_transferredFromPs3); break;
			case 7: jr.ReadBool(item.m_seenFlag); break;
			case 8: jr.ReadBool(item.m_dataUsedFlag); break;
			case 9: jr.ReadString(item.m_messageSubject); break;
			case 10:
				jr.ReadString(item.m_receivedDate);
				item.m_receivedDateTick = ParseIsoDateToTick(item.m_receivedDate);
				break;
			case 11: jr.ReadString(item.m_postType); break;
			case 12: jr.ReadString(item.m_sentMessageId); break;
			case 13:
				jr.ReadStringArray(item.m_contentKeys);
				for (SceSize i = 0; i < item.m_contentKeys.size(); ++i) {
					if (item.m_contentKeys[i] == "game-data-binary-0")
						item.m_gameDataDetail.m_hasData = true;
					else if (item.m_contentKeys[i] == "game-data-thumbnail-0" ||
						 item.m_contentKeys[i] == "index-icon-0")
						item.m_gameDataDetail.m_hasThumbnail = true;
				}
				break;
			case 14: jr.ReadString(item.m_message); break;
			case 15: ParseGameDataDetail(jr, item.m_gameDataDetail); break;
			case 20: ParseNpTitleDetail(jr, item.m_npTitleDetail); break;
			case 26: ParseAttachmentDetail(jr, item.m_attachmentDetail); break;
			default: jr.SkipValue(); break;
			}
		} else {
			switch (st) {
			case 2: jr.ReadString(item.m_itemId); break;
			case 3: ParseFromUser(jr, item.m_fromOnlineId); break;
			case 5: jr.ReadBool(item.m_transferredFromPs3); break;
			case 6: jr.ReadBool(item.m_seenFlag); break;
			case 7: jr.ReadBool(item.m_dataUsedFlag); break;
			case 9:
				jr.ReadString(item.m_receivedDate);
				item.m_receivedDateTick = ParseIsoDateToTick(item.m_receivedDate);
				break;
			case 10: jr.ReadString(item.m_postType); break;
			case 11: ParseGameDataDetail(jr, item.m_gameDataDetail); break;
			default: jr.SkipValue(); break;
			}
		}
		jr.Consume(',');
	}
	jr.Consume('}');
}

/* --- GcdWebApiFile (paf::File streaming wrapper over SceNpWebApi request) --- */

class GcdWebApiFile : public paf::File {
public:
	GcdWebApiFile(SceInt64 reqId, SceOff contentLength)
		: m_reqId(reqId),
		  m_contentLength(contentLength),
		  m_pos(0),
		  m_opened(true),
		  m_aborted(false)
	{
	}

	virtual ~GcdWebApiFile()
	{
		Close();
	}

	virtual int32_t GetFileType() const { return 1; }
	virtual int32_t GetCapability() const { return 1; }
	virtual int64_t GetFileSize() const { return m_contentLength; }
	virtual int32_t Open(const OpenArg *arg) { (void)arg; return SCE_OK; }
	virtual int32_t OpenAsync(const OpenArg *arg) { (void)arg; return (int32_t)0x80AF5001u; }
	virtual int32_t Close()
	{
		if (m_opened) {
			m_opened = false;
			if (m_reqId >= 0) {
				sceNpWebApiDeleteRequest(m_reqId);
				m_reqId = -1;
			}
		}
		return SCE_OK;
	}
	virtual int32_t CloseAsync() { return (int32_t)0x80AF5001u; }
	virtual bool IsOpened() const { return m_opened; }
	virtual bool IsEof() { return m_contentLength > 0 && m_pos >= m_contentLength; }
	virtual int32_t Abort()
	{
		m_aborted = true;
		if (m_reqId >= 0)
			sceNpWebApiAbortRequest(m_reqId);
		return SCE_OK;
	}
	virtual int32_t Read(void *buf, size_t nbyte)
	{
		if (!m_opened || m_reqId < 0)
			return (int32_t)0x80AF5004u;
		if (m_aborted)
			return (int32_t)0x80AF5051u;
		SceInt32 n = sceNpWebApiReadData(m_reqId, buf, nbyte);
		if (n > 0)
			m_pos += n;
		return n;
	}
	virtual int32_t ReadAsync(void *buf, size_t nbyte) { (void)buf; (void)nbyte; return (int32_t)0x80AF5001u; }
	virtual int32_t Write(const void *buf, size_t nbyte) { (void)buf; (void)nbyte; return (int32_t)0x80AF5001u; }
	virtual int32_t WriteAsync(const void *buf, size_t nbyte) { (void)buf; (void)nbyte; return (int32_t)0x80AF5001u; }
	virtual int64_t Seek(int64_t offset, int32_t whence) { (void)offset; (void)whence; return (int64_t)(int32_t)0x80AF5001u; }
	virtual int32_t SeekAsync(int64_t offset, int32_t whence) { (void)offset; (void)whence; return (int32_t)0x80AF5001u; }
	virtual int32_t Flush() { return (int32_t)0x80AF5001u; }
	virtual int32_t FlushAsync() { return (int32_t)0x80AF5001u; }
	virtual int32_t WaitAsync(int64_t *result) { (void)result; return (int32_t)0x80AF5001u; }
	virtual int32_t PollAsync(int64_t *result) { (void)result; return (int32_t)0x80AF5001u; }
	virtual int32_t Getstat(paf::FileStat *stat) { (void)stat; return (int32_t)0x80AF5001u; }
	virtual int32_t SetPriority(int32_t priority) { (void)priority; return (int32_t)0x80AF5001u; }

private:
	SceInt64 m_reqId;
	SceOff m_contentLength;
	SceOff m_pos;
	bool m_opened;
	bool m_aborted;
};

/* --- HTTP Request Base & Concrete Request Jobs --- */

class GcdHttpReq : public RefObj {
public:
	GcdHttpReq(SceInt32 reqId, GcdReqKind kind)
		: m_reqId(reqId),
		  m_kind(kind),
		  m_webReqId(-1),
		  m_aborted(false)
	{
	}
	virtual ~GcdHttpReq() {}

	SceInt32 GetReqId() const { return m_reqId; }
	GcdReqKind GetKind() const { return m_kind; }
	void Abort()
	{
		m_aborted = true;
		if (m_webReqId >= 0)
			sceNpWebApiAbortRequest(m_webReqId);
	}

	virtual void Execute(SceInt32 libCtxId, const GcdWebApiOps &ops,
			     GcdCoreCallback cb, void *userData,
			     LwMutex *sendSizeLock, SceSize *sentBytes, SceSize *totalBytes) = 0;

protected:
	SceInt32 ReadAllResponse(SceInt64 webReqId, paf::string &outBody)
	{
		outBody.clear();
		char buf[1024];
		for (;;) {
			if (m_aborted)
				return kErrRequestBusy;
			SceInt32 n = sceNpWebApiReadData(webReqId, buf, sizeof(buf));
			if (n < 0)
				return n;
			if (n == 0)
				break;
			outBody.append(buf, static_cast<SceSize>(n));
		}
		return SCE_OK;
	}

	SceInt32 CheckHttpStatus(SceInt64 webReqId)
	{
		int statusCode = 0;
		SceInt32 ret = sceNpWebApiGetHttpStatusCode(webReqId, &statusCode);
		if (ret < 0)
			return ret;
		if (statusCode < 200 || statusCode >= 300) {
			SceInt32 webErr = sceNpWebApiGetErrorCode();
			return (webErr < 0) ? webErr : kErrIoFailed;
		}
		return SCE_OK;
	}

	void Notify(GcdCoreCallback cb, void *userData, SceInt32 result,
		    GcdItem *item = NULL, paf::common::SharedPtr<paf::File> *file = NULL)
	{
		if (cb == NULL)
			return;
		GcdCallbackEvent ev;
		ev.reqId = m_reqId;
		ev.kind = static_cast<SceInt32>(m_kind);
		ev.result = result;
		ev.item = item;
		ev.file = file;
		cb(&ev, userData);
	}

	SceInt32 m_reqId;
	GcdReqKind m_kind;
	SceInt64 m_webReqId;
	bool m_aborted;
};

class ListHttpReq : public GcdHttpReq {
public:
	ListHttpReq(SceInt32 reqId, const char *npCommId, SceInt32 offset, SceInt32 limit)
		: GcdHttpReq(reqId, GCD_REQ_LIST),
		  m_npCommId(npCommId != NULL ? npCommId : ""),
		  m_offset(offset),
		  m_limit(limit) {}

	virtual void Execute(SceInt32 libCtxId, const GcdWebApiOps &ops,
			     GcdCoreCallback cb, void *userData,
			     LwMutex *sendSizeLock, SceSize *sentBytes, SceSize *totalBytes)
	{
		(void)sendSizeLock; (void)sentBytes; (void)totalBytes;
		paf::string path;
		FormatStringV(path,
			      "/v1/users/%s/gameCustomData/items?fields=%s&limit=%d&offset=%d&npLanguage=%s",
			      "@default", "itemId,fromUser,gameDataDetail,postType",
			      m_limit, m_offset, GetNpSystemLanguage());

		SceInt64 reqId = -1;
		SceInt32 ret = ops.createRequest(libCtxId, "gameCustomData", path.c_str(),
						 SCE_NP_WEBAPI_HTTP_METHOD_GET, NULL, NULL, &reqId);
		if (ret < 0) {
			Notify(cb, userData, ret);
			return;
		}
		m_webReqId = reqId;
		ret = sceNpWebApiSendRequest(reqId, NULL, 0);
		if (ret >= 0)
			ret = CheckHttpStatus(reqId);

		paf::string body;
		if (ret >= 0)
			ret = ReadAllResponse(reqId, body);

		sceNpWebApiDeleteRequest(reqId);
		m_webReqId = -1;

		if (ret >= 0 && !body.empty()) {
			JsonReader jr(body.c_str(), body.size());
			if (jr.Consume('{')) {
				while (jr.Peek() != '\0' && jr.Peek() != '}') {
					paf::string key;
					if (!jr.ReadString(key))
						break;
					jr.Consume(':');
					if (key == "items" && jr.Consume('[')) {
						while (jr.Peek() != '\0' && jr.Peek() != ']') {
							IntrusivePtr<GcdItem> item(new GcdItem());
							ParseItemObject(jr, *item, false);
							Notify(cb, userData, kErrStreamItem, item.Get());
							jr.Consume(',');
						}
						jr.Consume(']');
					} else {
						jr.SkipValue();
					}
					jr.Consume(',');
				}
			}
		}

		Notify(cb, userData, ret);
	}

private:
	paf::string m_npCommId;
	SceInt32 m_offset;
	SceInt32 m_limit;
};

class DetailHttpReq : public GcdHttpReq {
public:
	DetailHttpReq(SceInt32 reqId, const char *itemId, SceUInt32 fieldsMask)
		: GcdHttpReq(reqId, GCD_REQ_DETAIL),
		  m_itemId(itemId != NULL ? itemId : ""),
		  m_fieldsMask(fieldsMask) {}

	virtual void Execute(SceInt32 libCtxId, const GcdWebApiOps &ops,
			     GcdCoreCallback cb, void *userData,
			     LwMutex *sendSizeLock, SceSize *sentBytes, SceSize *totalBytes)
	{
		(void)sendSizeLock; (void)sentBytes; (void)totalBytes;

		paf::string fields;
		for (SceSize i = 0; i < sizeof(kMessageFieldMasks) / sizeof(kMessageFieldMasks[0]); ++i) {
			if ((m_fieldsMask & kMessageFieldMasks[i].mask) != 0) {
				if (!fields.empty())
					fields.append(",");
				fields.append(kMessageFieldMasks[i].name);
			}
		}
		if (fields.empty())
			fields = "message,gameDataDetail,npTitleDetail,postType,attachmentDetail";

		paf::string path;
		FormatStringV(path,
			      "/v1/users/%s/gameCustomData/items/%s/message?fields=%s&npLanguage=%s&psVitaTitleIcon=circled&titleIconSize=s",
			      "@default", m_itemId.c_str(), fields.c_str(), GetNpSystemLanguage());

		SceInt64 reqId = -1;
		SceInt32 ret = ops.createRequest(libCtxId, "gameCustomData", path.c_str(),
						 SCE_NP_WEBAPI_HTTP_METHOD_GET, NULL, NULL, &reqId);
		if (ret < 0) {
			Notify(cb, userData, ret);
			return;
		}
		m_webReqId = reqId;
		ret = sceNpWebApiSendRequest(reqId, NULL, 0);
		if (ret >= 0)
			ret = CheckHttpStatus(reqId);

		paf::string body;
		if (ret >= 0)
			ret = ReadAllResponse(reqId, body);

		sceNpWebApiDeleteRequest(reqId);
		m_webReqId = -1;

		IntrusivePtr<GcdItem> item;
		if (ret >= 0 && !body.empty()) {
			JsonReader jr(body.c_str(), body.size());
			if (jr.Consume('{')) {
				while (jr.Peek() != '\0' && jr.Peek() != '}') {
					paf::string key;
					if (!jr.ReadString(key))
						break;
					jr.Consume(':');
					if (key == "item") {
						item.Reset(new GcdItem());
						ParseItemObject(jr, *item, true);
					} else {
						jr.SkipValue();
					}
					jr.Consume(',');
				}
			}
		}

		Notify(cb, userData, ret, item.Get());
	}

private:
	paf::string m_itemId;
	SceUInt32 m_fieldsMask;
};

class SendHttpReq : public GcdHttpReq {
public:
	SendHttpReq(SceInt32 reqId, const IGcdSendParam *param, bool withToken)
		: GcdHttpReq(reqId, GCD_REQ_SEND),
		  m_param(param),
		  m_withToken(withToken) {}

	virtual void Execute(SceInt32 libCtxId, const GcdWebApiOps &ops,
			     GcdCoreCallback cb, void *userData,
			     LwMutex *sendSizeLock, SceSize *sentBytes, SceSize *totalBytes)
	{
		if (m_param == NULL) {
			Notify(cb, userData, kErrInvalidArg);
			return;
		}

		paf::string token;
		if (m_withToken || m_param->IsForward()) {
			int tokHandle = -1;
			if (SceNpCommonPs4_639086A3(m_param->GetNpCommunicationId().c_str(), &tokHandle) >= 0 &&
			    tokHandle >= 0) {
				char tokBuf[256];
				sce_paf_memset(tokBuf, 0, sizeof(tokBuf));
				if (SceNpCommonPs4_13798894(tokHandle, tokBuf, sizeof(tokBuf) - 1) >= 0)
					token = tokBuf;
				SceNpCommonPs4_530CAFDA(tokHandle);
			}
		}

		paf::string boundary;
		GenerateMultipartBoundary(boundary);

		SizeCountWriter counter;
		SceInt32 ret = EncodeSendMultipart(m_param, boundary.c_str(),
						   token.empty() ? NULL : token.c_str(), &counter);
		if (ret < 0) {
			Notify(cb, userData, ret);
			return;
		}

		paf::vector<SceUInt8> body;
		body.reserve(counter.GetTotal());
		BufferWriter writer(body);
		ret = EncodeSendMultipart(m_param, boundary.c_str(),
					  token.empty() ? NULL : token.c_str(), &writer);
		if (ret < 0) {
			Notify(cb, userData, ret);
			return;
		}

		{
			ScopedLock lk(sendSizeLock);
			*sentBytes = 0;
			*totalBytes = body.size();
		}

		paf::string path("/v1/gameCustomData/items");
		if (m_param->IsForward())
			path.append("?forward=true");

		paf::string contentType;
		FormatStringV(contentType, "multipart/mixed; boundary=\"%s\"", boundary.c_str());

		SceNpWebApiContentParameter cp;
		sce_paf_memset(&cp, 0, sizeof(cp));
		cp.contentLength = body.size();
		cp.pContentType = contentType.c_str();

		SceInt64 reqId = -1;
		ret = ops.createRequest(libCtxId, "gameCustomData", path.c_str(),
					SCE_NP_WEBAPI_HTTP_METHOD_POST, &cp, NULL, &reqId);
		if (ret < 0) {
			Notify(cb, userData, ret);
			return;
		}
		m_webReqId = reqId;

		ret = sceNpWebApiSendRequest(reqId, body.empty() ? NULL : &body[0], body.size());
		if (ret >= 0) {
			{
				ScopedLock lk(sendSizeLock);
				*sentBytes = body.size();
			}
			ret = CheckHttpStatus(reqId);
		}

		sceNpWebApiDeleteRequest(reqId);
		m_webReqId = -1;
		Notify(cb, userData, ret);
	}

private:
	const IGcdSendParam *m_param;
	bool m_withToken;
};

class UpdateFlagHttpReq : public GcdHttpReq {
public:
	UpdateFlagHttpReq(SceInt32 reqId, const char *itemId, SceUInt32 flagsMask)
		: GcdHttpReq(reqId, GCD_REQ_UPDATE),
		  m_itemId(itemId != NULL ? itemId : ""),
		  m_flagsMask(flagsMask) {}

	virtual void Execute(SceInt32 libCtxId, const GcdWebApiOps &ops,
			     GcdCoreCallback cb, void *userData,
			     LwMutex *sendSizeLock, SceSize *sentBytes, SceSize *totalBytes)
	{
		(void)sendSizeLock; (void)sentBytes; (void)totalBytes;

		const char *flagName = ((m_flagsMask & 2u) != 0) ? "dataUsedFlag" : "seenFlag";
		paf::string body;
		FormatStringV(body, "{\"%s\":true}", flagName);

		paf::string path;
		FormatStringV(path, "/v1/users/%s/gameCustomData/items/%s",
			      "@default", m_itemId.c_str());

		SceNpWebApiContentParameter cp;
		sce_paf_memset(&cp, 0, sizeof(cp));
		cp.contentLength = body.size();
		cp.pContentType = "application/json; charset=utf-8";

		SceInt64 reqId = -1;
		SceInt32 ret = ops.createRequest(libCtxId, "gameCustomData", path.c_str(),
						 SCE_NP_WEBAPI_HTTP_METHOD_PUT, &cp, NULL, &reqId);
		if (ret < 0) {
			Notify(cb, userData, ret);
			return;
		}
		m_webReqId = reqId;
		ret = sceNpWebApiSendRequest(reqId, body.c_str(), body.size());
		if (ret >= 0)
			ret = CheckHttpStatus(reqId);

		sceNpWebApiDeleteRequest(reqId);
		m_webReqId = -1;
		Notify(cb, userData, ret);
	}

private:
	paf::string m_itemId;
	SceUInt32 m_flagsMask;
};

class DeleteHttpReq : public GcdHttpReq {
public:
	DeleteHttpReq(SceInt32 reqId, const char *itemId)
		: GcdHttpReq(reqId, GCD_REQ_DELETE),
		  m_itemId(itemId != NULL ? itemId : "") {}

	virtual void Execute(SceInt32 libCtxId, const GcdWebApiOps &ops,
			     GcdCoreCallback cb, void *userData,
			     LwMutex *sendSizeLock, SceSize *sentBytes, SceSize *totalBytes)
	{
		(void)sendSizeLock; (void)sentBytes; (void)totalBytes;

		paf::string path;
		FormatStringV(path, "/v1/users/%s/gameCustomData/items/%s",
			      "@default", m_itemId.c_str());

		SceInt64 reqId = -1;
		SceInt32 ret = ops.createRequest(libCtxId, "gameCustomData", path.c_str(),
						 SCE_NP_WEBAPI_HTTP_METHOD_DELETE, NULL, NULL, &reqId);
		if (ret < 0) {
			Notify(cb, userData, ret);
			return;
		}
		m_webReqId = reqId;
		ret = sceNpWebApiSendRequest(reqId, NULL, 0);
		if (ret >= 0)
			ret = CheckHttpStatus(reqId);

		sceNpWebApiDeleteRequest(reqId);
		m_webReqId = -1;
		Notify(cb, userData, ret);
	}

private:
	paf::string m_itemId;
};

class BinaryPartHttpReq : public GcdHttpReq {
public:
	BinaryPartHttpReq(SceInt32 reqId, GcdReqKind kind, const char *itemId, const char *pathFmt)
		: GcdHttpReq(reqId, kind),
		  m_itemId(itemId != NULL ? itemId : ""),
		  m_pathFmt(pathFmt) {}

	virtual void Execute(SceInt32 libCtxId, const GcdWebApiOps &ops,
			     GcdCoreCallback cb, void *userData,
			     LwMutex *sendSizeLock, SceSize *sentBytes, SceSize *totalBytes)
	{
		(void)sendSizeLock; (void)sentBytes; (void)totalBytes;

		paf::string path;
		FormatStringV(path, m_pathFmt, "@default", m_itemId.c_str());

		SceInt64 reqId = -1;
		SceInt32 ret = ops.createRequest(libCtxId, "gameCustomData", path.c_str(),
						 SCE_NP_WEBAPI_HTTP_METHOD_GET, NULL, NULL, &reqId);
		if (ret < 0) {
			Notify(cb, userData, ret);
			return;
		}
		m_webReqId = reqId;
		ret = sceNpWebApiSendRequest(reqId, NULL, 0);
		if (ret >= 0)
			ret = CheckHttpStatus(reqId);

		if (ret < 0) {
			sceNpWebApiDeleteRequest(reqId);
			m_webReqId = -1;
			Notify(cb, userData, ret);
			return;
		}

		SceOff contentLen = 0;
		SceSize headerLen = 0;
		if (sceNpWebApiGetHttpResponseHeaderValueLength(reqId, "Content-Length", &headerLen) >= 0 &&
		    headerLen > 0 && headerLen < 32) {
			char lenBuf[32];
			sce_paf_memset(lenBuf, 0, sizeof(lenBuf));
			if (sceNpWebApiGetHttpResponseHeaderValue(reqId, "Content-Length",
								  lenBuf, sizeof(lenBuf) - 1) >= 0) {
				contentLen = sce_paf_atoi(lenBuf);
			}
		}

		char mimeBuf[64];
		sce_paf_memset(mimeBuf, 0, sizeof(mimeBuf));
		SceSize mimeLen = 0;
		if (sceNpWebApiGetHttpResponseHeaderValueLength(reqId, "Content-Type", &mimeLen) >= 0 &&
		    mimeLen > 0 && mimeLen < sizeof(mimeBuf)) {
			sceNpWebApiGetHttpResponseHeaderValue(reqId, "Content-Type",
							      mimeBuf, sizeof(mimeBuf) - 1);
			if (sce_paf_strncmp(mimeBuf, "application/json", 16) == 0) {
				sceNpWebApiDeleteRequest(reqId);
				m_webReqId = -1;
				Notify(cb, userData, kErrIoFailed);
				return;
			}
		}

		paf::common::SharedPtr<paf::File> streamFile(new GcdWebApiFile(reqId, contentLen));
		m_webReqId = -1;
		Notify(cb, userData, SCE_OK, NULL, &streamFile);
	}

private:
	paf::string m_itemId;
	const char *m_pathFmt;
};

/* --- SceGcdCoreImpl (136 bytes) --- */

class SceGcdCoreImpl : public IGcdCore, public paf::thread::Thread {
public:
	SceGcdCoreImpl(SceInt32 prio, SceSize stackSize)
		: paf::thread::Thread(prio, stackSize, "SceGcdCoreImpl", NULL),
		  m_inited(false),
		  m_running(false),
		  m_libCtxId(0),
		  m_cb(NULL),
		  m_userData(NULL),
		  m_nextReqId(1),
		  m_sentBytes(0),
		  m_totalBytes(0)
	{
		sce_paf_memset(&m_ops, 0, sizeof(m_ops));
	}

	virtual ~SceGcdCoreImpl()
	{
		Terminate();
	}

	virtual SceInt32 Initialize(SceInt32 libCtxId, const GcdWebApiOps *ops,
				    GcdCoreCallback cb, void *userData)
	{
		if (m_inited)
			return kErrAlreadyInit;
		if (ops == NULL)
			return kErrInvalidArg;

		m_libCtxId = libCtxId;
		m_ops = *ops;
		m_cb = cb;
		m_userData = userData;

		m_queueLock.Create("SceGcdCoreImpl");
		m_sendSizeLock.Create("SceGcdCoreSendSizeLock");
		m_queueSema.Create("SceGcdCoreImpl", 0, 0x7FFFFFFF);

		m_running = true;
		m_inited = true;

		return paf::thread::Thread::Start();
	}

	virtual SceInt32 Terminate()
	{
		if (!m_inited)
			return kErrNotInit;

		m_running = false;
		AbortAll();
		Cancel();
		m_queueSema.Unlock();
		Join();

		{
			ScopedLock lk(&m_queueLock);
			m_queue.clear();
			m_current.Reset(NULL);
		}

		m_queueSema.Destroy();
		m_sendSizeLock.Destroy();
		m_queueLock.Destroy();
		m_inited = false;
		return SCE_OK;
	}

	virtual SceInt32 AbortAll()
	{
		ScopedLock lk(&m_queueLock);
		for (paf::list<IntrusivePtr<GcdHttpReq> >::iterator it = m_queue.begin();
		     it != m_queue.end(); ++it) {
			if ((*it).Get() != NULL)
				(*it)->Abort();
		}
		if (m_current.Get() != NULL)
			m_current->Abort();
		return SCE_OK;
	}

	SceInt32 EnqueueReq(GcdHttpReq *rawReq)
	{
		if (!m_inited) {
			delete rawReq;
			return kErrNotInit;
		}
		IntrusivePtr<GcdHttpReq> req(rawReq);
		SceInt32 id = req->GetReqId();
		{
			ScopedLock lk(&m_queueLock);
			m_queue.push_back(req);
		}
		m_queueSema.Unlock();
		return id;
	}

	virtual SceInt32 RequestList(const char *npCommId, SceInt32 offset, SceInt32 limit)
	{
		if (!m_inited)
			return kErrNotInit;
		return EnqueueReq(new ListHttpReq(m_nextReqId++, npCommId, offset, limit));
	}

	virtual SceInt32 RequestSend(const IGcdSendParam *param, bool withToken)
	{
		if (!m_inited)
			return kErrNotInit;
		return EnqueueReq(new SendHttpReq(m_nextReqId++, param, withToken));
	}

	virtual SceInt32 RequestDetail(const char *itemId, SceUInt32 fieldsMask)
	{
		if (!m_inited)
			return kErrNotInit;
		return EnqueueReq(new DetailHttpReq(m_nextReqId++, itemId, fieldsMask));
	}

	virtual SceInt32 RequestUpdateFlag(const char *itemId, SceUInt32 flagsMask)
	{
		if (!m_inited)
			return kErrNotInit;
		return EnqueueReq(new UpdateFlagHttpReq(m_nextReqId++, itemId, flagsMask));
	}

	virtual SceInt32 RequestDelete(const char *itemId)
	{
		if (!m_inited)
			return kErrNotInit;
		return EnqueueReq(new DeleteHttpReq(m_nextReqId++, itemId));
	}

	virtual SceInt32 RequestIndexIcon(const char *itemId)
	{
		if (!m_inited)
			return kErrNotInit;
		return EnqueueReq(new BinaryPartHttpReq(
			m_nextReqId++, GCD_REQ_INDEX_ICON, itemId,
			"/v1/users/%s/gameCustomData/items/%s/indexIcon"));
	}

	virtual SceInt32 RequestThumbnail(const char *itemId)
	{
		if (!m_inited)
			return kErrNotInit;
		return EnqueueReq(new BinaryPartHttpReq(
			m_nextReqId++, GCD_REQ_THUMBNAIL, itemId,
			"/v1/users/%s/gameCustomData/items/%s/thumbnailImage"));
	}

	virtual SceInt32 RequestGameData(const char *itemId)
	{
		if (!m_inited)
			return kErrNotInit;
		return EnqueueReq(new BinaryPartHttpReq(
			m_nextReqId++, GCD_REQ_GAME_DATA, itemId,
			"/v1/users/%s/gameCustomData/items/%s/gameData"));
	}

	static void OnPushEventCallback(SceInt32 userCtxId, SceInt32 cbId,
					const char *npServiceName, SceInt32 serviceLabel,
					const void *to, const char *dataType,
					const void *data, SceSize dataLen, void *userArg)
	{
		(void)userCtxId; (void)cbId; (void)npServiceName; (void)serviceLabel;
		(void)to; (void)data; (void)dataLen;
		SceGcdCoreImpl *self = static_cast<SceGcdCoreImpl *>(userArg);
		if (self == NULL || dataType == NULL)
			return;
		static const char kServiceType[] = "np:service:gameCustomData";
		SceSize len = sce_paf_strlen(kServiceType);
		if (sce_paf_strncmp(dataType, kServiceType, len) == 0 && self->m_cb != NULL) {
			GcdCallbackEvent ev;
			sce_paf_memset(&ev, 0, sizeof(ev));
			ev.kind = GCD_REQ_PUSH;
			ev.result = SCE_OK;
			self->m_cb(&ev, self->m_userData);
		}
	}

	virtual SceInt32 GetSendProgress(SceSize *outSent, SceSize *outTotal)
	{
		if (!m_inited)
			return kErrNotInit;
		ScopedLock lk(&m_sendSizeLock);
		if (outSent != NULL)
			*outSent = m_sentBytes;
		if (outTotal != NULL)
			*outTotal = m_totalBytes;
		return SCE_OK;
	}

	virtual void EntryFunction()
	{
		char pushServiceType[65];
		sce_paf_memset(pushServiceType, 0, sizeof(pushServiceType));
		sce_paf_memcpy(pushServiceType, "np:service:gameCustomData", 26);

		SceInt32 handleId = kErrNotInit;
		SceInt32 filterId = kErrNotInit;
		SceInt32 cbId = kErrNotInit;
		bool pushActive = false;

		if (m_ops.createHandle != NULL) {
			handleId = m_ops.createHandle(m_libCtxId);
			if (handleId >= 0 && m_ops.createPushFilter != NULL) {
				filterId = m_ops.createPushFilter(
					m_libCtxId, handleId, "gameCustomData",
					0, pushServiceType, 1);
				if (filterId >= 0 && m_ops.registerPushCb != NULL) {
					cbId = m_ops.registerPushCb(
						m_libCtxId, filterId,
						reinterpret_cast<void *>(&OnPushEventCallback),
						this);
					pushActive = (cbId >= 0);
				}
			}
		}

		while (m_running && !IsCanceled()) {
			SceUInt32 timeoutUs = 16000u;
			if (m_queueSema.Lock(pushActive ? &timeoutUs : NULL) != 0) {
				sceNpWebApiCheckCallback();
				continue;
			}
			sceNpWebApiCheckCallback();

			if (!m_running || IsCanceled())
				break;

			IntrusivePtr<GcdHttpReq> req;
			{
				ScopedLock lk(&m_queueLock);
				if (m_queue.size() > 0) {
					req = m_queue.front();
					m_queue.pop_front();
					m_current = req;
				}
			}

			if (req.Get() != NULL) {
				req->Execute(m_libCtxId, m_ops, m_cb, m_userData,
					     &m_sendSizeLock, &m_sentBytes, &m_totalBytes);
				ScopedLock lk(&m_queueLock);
				m_current.Reset(NULL);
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
	bool m_inited;
	bool m_running;
	SceInt32 m_libCtxId;
	GcdWebApiOps m_ops;
	GcdCoreCallback m_cb;
	void *m_userData;
	LwMutex m_queueLock;
	LwMutex m_sendSizeLock;
	Sema m_queueSema;
	paf::list<IntrusivePtr<GcdHttpReq> > m_queue;
	IntrusivePtr<GcdHttpReq> m_current;
	SceInt32 m_nextReqId;
	SceSize m_sentBytes;
	SceSize m_totalBytes;
};

} /* namespace */

/* --- Public gcd_core implementations --- */

void *CoreAlloc(SceSize size)
{
	return sce_paf_malloc(size);
}

void CoreFree(void *ptr)
{
	sce_paf_free(ptr);
}

bool CheckMessagesDbCorrupt()
{
	char mountPoint[16];
	sce_paf_memset(mountPoint, 0, sizeof(mountPoint));
	if (sceAppMgrAppDataMount(102, mountPoint) < 0)
		return false;

	paf::string corruptPath;
	FormatStringV(corruptPath, "%s%s", mountPoint, "/messages.db-corrupt");

	SceIoStat st;
	sce_paf_memset(&st, 0, sizeof(st));
	return sceIoGetstat(corruptPath.c_str(), &st) >= 0;
}

SceInt32 FormatStringV(paf::string &out, const char *fmt, ...)
{
	out.clear();
	if (fmt == NULL)
		return kErrInvalidArg;

	va_list ap;
	va_start(ap, fmt);
	int len = sce_paf_vsnprintf(NULL, 0, fmt, ap);
	va_end(ap);
	if (len < 0)
		return -1;

	paf::vector<char> buf(static_cast<SceSize>(len) + 1);
	va_start(ap, fmt);
	sce_paf_vsnprintf(&buf[0], buf.size(), fmt, ap);
	va_end(ap);

	out.assign(&buf[0], static_cast<SceSize>(len));
	return len;
}

SceInt32 GetFileSizePath(const char *path, SceOff *outSize)
{
	if (path == NULL || outSize == NULL)
		return kErrInvalidArg;
	SceIoStat st;
	sce_paf_memset(&st, 0, sizeof(st));
	SceInt32 ret = sceIoGetstat(path, &st);
	if (ret >= 0)
		*outSize = st.st_size;
	return ret;
}

SceInt32 ConvertUtf8ToUtf16(const char *src, SceSize srcLen, paf::wstring &out)
{
	out.clear();
	if (src == NULL || srcLen == 0)
		return SCE_OK;
	paf::string tmp(src, srcLen);
	paf::common::Utf8ToUtf16(tmp, &out, 0);
	return SCE_OK;
}

SceInt32 ConvertUtf16ToUtf8(const wchar_t *src, SceSize srcLen, paf::string &out)
{
	out.clear();
	if (src == NULL || srcLen == 0)
		return SCE_OK;
	paf::wstring tmp(src, srcLen);
	paf::common::Utf16ToUtf8(tmp, &out);
	return SCE_OK;
}

SceInt64 GetCurrentTickUs()
{
	SceRtcTick tick;
	tick.tick = 0;
	if (sceRtcGetCurrentNetworkTick(&tick) < 0)
		sceRtcGetCurrentTick(&tick);
	return static_cast<SceInt64>(tick.tick);
}

/* --- LwMutex --- */

LwMutex::LwMutex()
	: m_created(false)
{
	sce_paf_memset(&m_work, 0, sizeof(m_work));
}

LwMutex::~LwMutex()
{
	Destroy();
}

SceInt32 LwMutex::Create(const char *name)
{
	SceInt32 ret = sceKernelCreateLwMutex(&m_work, name, 2u, 0, NULL);
	m_created = (ret == SCE_OK);
	return MapKernelSyncError(ret);
}

void LwMutex::Destroy()
{
	if (m_created) {
		m_created = false;
		sceKernelDeleteLwMutex(&m_work);
	}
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

/* --- Sema --- */

Sema::Sema()
	: m_created(false),
	  m_semaId(-1)
{
}

Sema::~Sema()
{
	Destroy();
}

SceInt32 Sema::Create(const char *name, SceInt32 initCount, SceInt32 maxCount)
{
	SceUID id = sceKernelCreateSema(name, 0, initCount, maxCount, NULL);
	if (id >= 0) {
		m_semaId = id;
		m_created = true;
		return 0;
	}
	return MapKernelSyncError(id);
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

/* --- ScopedLock --- */

ScopedLock::ScopedLock(SyncBase *sync)
	: m_sync(sync)
{
	if (m_sync != NULL)
		m_sync->Lock(NULL);
}

ScopedLock::~ScopedLock()
{
	if (m_sync != NULL)
		m_sync->Unlock();
}

/* --- IoFile --- */

IoFile::IoFile()
	: m_fd(-1)
{
}

IoFile::~IoFile()
{
	Close();
}

SceInt32 IoFile::Open(const char *path, SceInt32 mode)
{
	if (path == NULL)
		return kErrInvalidArg;
	SceInt32 flags = 0x10001;
	SceMode perm = 0x100;
	switch (mode) {
	case 0:
		flags = 0x10001;
		perm = 0x100;
		break;
	case 1:
		flags = 0x10602;
		perm = 0x187;
		break;
	case 2:
		flags = 0x10202;
		perm = 0x187;
		break;
	case 3:
		flags = 0x10603;
		perm = 0x187;
		break;
	default:
		break;
	}
	SceUID fd = sceIoOpen(path, flags, perm);
	if (fd < 0)
		return fd;
	m_fd = fd;
	return SCE_OK;
}

SceInt32 IoFile::Close()
{
	if (m_fd >= 0) {
		SceInt32 ret = sceIoClose(m_fd);
		m_fd = -1;
		return ret;
	}
	return SCE_OK;
}

SceInt32 IoFile::Read(void *buf, SceSize size)
{
	if (m_fd < 0)
		return kErrIoFailed;
	return sceIoRead(m_fd, buf, size);
}

SceInt32 IoFile::Write(const void *buf, SceSize size)
{
	if (m_fd < 0)
		return kErrIoFailed;
	return sceIoWrite(m_fd, buf, size);
}

/* --- Data model constructors/destructors --- */

GcdGameDataDetail::GcdGameDataDetail()
	: m_hasThumbnail(false),
	  m_hasData(false),
	  m_expired(false),
	  m_expiredDateTick(0)
{
}

GcdGameDataDetail::~GcdGameDataDetail()
{
}

GcdNpTitleDetail::GcdNpTitleDetail()
{
}

GcdNpTitleDetail::~GcdNpTitleDetail()
{
}

GcdAttachmentDetail::GcdAttachmentDetail()
{
}

GcdAttachmentDetail::~GcdAttachmentDetail()
{
}

GcdItem::GcdItem()
	: m_transferredFromPs3(false),
	  m_seenFlag(false),
	  m_dataUsedFlag(false),
	  m_receivedDateTick(0)
{
}

GcdItem::~GcdItem()
{
}

/* --- Core factory & helpers --- */

SceInt32 CreateGcdCore(IGcdCore **outCore, SceInt32 threadPrio, SceSize stackSize)
{
	if (outCore == NULL)
		return kErrInvalidArg;
	*outCore = new SceGcdCoreImpl(threadPrio, stackSize);
	return (*outCore != NULL) ? SCE_OK : kErrOutOfMemory;
}

void DestroyGcdCore(IGcdCore **core)
{
	if (core != NULL && *core != NULL) {
		delete *core;
		*core = NULL;
	}
}

const char *GetNpSystemLanguage()
{
	SceInt32 langIdx = 1;
	if (sceRegMgrSystemParamGetInt(226562, &langIdx) >= 0 &&
	    langIdx >= 0 && langIdx < 20) {
		return kNpLanguageTable[langIdx];
	}
	return kNpLanguageTable[1]; /* "en" */
}

void GenerateMultipartBoundary(paf::string &outBoundary)
{
	char buf[49];
	sce_paf_memset(buf, 0, sizeof(buf));
	sce_paf_srand(static_cast<unsigned int>(GetCurrentTickUs()));
	for (SceSize i = 0; i < 48; ++i) {
		unsigned int v = sceKernelGetProcessTimeLow() + static_cast<unsigned int>(sce_paf_rand());
		buf[i] = kBoundaryAlphabet[v % 67u];
	}
	buf[48] = '\0';
	outBoundary.assign(buf, 48);
}

void EscapeJsonString(const char *src, SceSize len, paf::string &out)
{
	out.clear();
	if (src == NULL || len == 0)
		return;

	for (SceSize i = 0; i < len; ++i) {
		unsigned char c = static_cast<unsigned char>(src[i]);
		switch (c) {
		case '"':  out.append("\\\""); break;
		case '/':  out.append("\\/");  break;
		case '\\': out.append("\\\\"); break;
		case '\r': out.append("\\r");  break;
		case '\n': out.append("\\n");  break;
		case '\t': out.append("\\t");  break;
		case '\f': out.append("\\f");  break;
		case '\b': out.append("\\f");  break; /* matches Sony's 0x81034b92 */
		default:
			if (c >= 0x20u)
				out.append(1, static_cast<char>(c));
			break;
		}
	}
}

void UnescapeJsonString(const char *src, SceSize len, paf::string &out)
{
	out.clear();
	if (src == NULL || len == 0)
		return;

	for (SceSize i = 0; i < len; ++i) {
		char c = src[i];
		if (c == '\\' && i + 1 < len) {
			++i;
			char esc = src[i];
			switch (esc) {
			case '"':  out.append(1, '"');  break;
			case '\\': out.append(1, '\\'); break;
			case '/':  out.append(1, '/');  break;
			case 'b':  out.append(1, '\b'); break;
			case 'f':  out.append(1, '\f'); break;
			case 'n':  out.append(1, '\n'); break;
			case 'r':  out.append(1, '\r'); break;
			case 't':  out.append(1, '\t'); break;
			case 'u':
				if (i + 4 < len) {
					unsigned int cp = 0;
					for (int k = 1; k <= 4; ++k) {
						char h = src[i + k];
						cp <<= 4;
						if (h >= '0' && h <= '9')
							cp |= static_cast<unsigned int>(h - '0');
						else if (h >= 'a' && h <= 'f')
							cp |= static_cast<unsigned int>(h - 'a' + 10);
						else if (h >= 'A' && h <= 'F')
							cp |= static_cast<unsigned int>(h - 'A' + 10);
					}
					i += 4;
					if (cp < 0x80u) {
						out.append(1, static_cast<char>(cp));
					} else if (cp < 0x800u) {
						out.append(1, static_cast<char>(0xC0u | (cp >> 6)));
						out.append(1, static_cast<char>(0x80u | (cp & 0x3Fu)));
					} else {
						out.append(1, static_cast<char>(0xE0u | (cp >> 12)));
						out.append(1, static_cast<char>(0x80u | ((cp >> 6) & 0x3Fu)));
						out.append(1, static_cast<char>(0x80u | (cp & 0x3Fu)));
					}
				}
				break;
			default:
				out.append(1, esc);
				break;
			}
		} else {
			out.append(1, c);
		}
	}
}

} /* namespace gcd_core */
