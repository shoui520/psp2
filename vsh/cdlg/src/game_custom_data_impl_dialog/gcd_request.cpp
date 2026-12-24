/*
 * SceNpGameCustomDataDlgImpl (vs0:sys/external/libcdlg_game_custom_data_impl.suprx):
 * the WebAPI requests of the game custom data core.
 */
#include <stddef.h>
#include <scetypes.h>
#include <std/stdio.h>
#include <std/stdlib.h>
#include <std/string.h>
#include <np/np_error.h>
#include "gcd_request.h"

extern "C" {
int SceNpCommonPs4_639086A3(const void *param);
int SceNpCommonPs4_13798894(int handle, const char *onlineId, char *outToken, int flags);
int SceNpCommonPs4_530CAFDA(int handle);
}

/* appends one formatted piece to the body, or leaves the encoder with the error */
#define GCD_WRITE(...) \
	do { \
		ret = WriteStreamFormatted(scratch, cap, stream, __VA_ARGS__); \
		if (ret < 0) \
			return ret; \
		*totalBytes += ret; \
	} while (0)

#define GCD_WRITE_ESCAPED(str) \
	do { \
		ret = WriteJsonEscaped(*scratch, *cap, stream, str); \
		if (ret < 0) \
			return ret; \
		*totalBytes += ret; \
	} while (0)

namespace gcd_core {

/* --- DeleteRequest --- */

DeleteRequest::DeleteRequest(const char *onlineId, const char *itemId)
{
	SetPathFmt("/v1/users/%s/gameCustomData/items/%s", onlineId, itemId);
}

DeleteRequest::~DeleteRequest()
{
}

/* --- BinaryDownloadRequest --- */

BinaryDownloadRequest::BinaryDownloadRequest(const char *path, SceInt32 kind, const DataSource *dest)
	: m_kind(kind)
{
	m_dest.type = DATA_SOURCE_MEMORY;
	m_dest.ptr = NULL;
	m_dest.size = 0;
	if (dest != NULL)
		m_dest = *dest;
	else
		GcdRequestBase::SetFlags(m_flags | GCD_REQ_FLAG_STREAM);
	SetPathFmt(path);
}

BinaryDownloadRequest::~BinaryDownloadRequest()
{
}

SceInt32 BinaryDownloadRequest::ReceiveBody()
{
	return ReceiveToDataSource(&m_dest);
}

/* --- DetailRequest --- */

DetailRequest::DetailRequest(const char *onlineId, const char *itemId, SceUInt32 fieldsMask)
	: m_state(0)
	, m_dispatched(false)
{
	paf::string fields;
	FieldMaskEntry entries[] = {
		{ 0x0040, "message" },
		{ 0x0010, "gameDataDetail" },
		{ 0x0200, "postType" },
		{ 0x0020, "npTitleDetail" },
		{ 0x0080, "toOnlineIds" },
		{ 0x0100, "attachmentDetail" },
	};
	BuildFieldsQuery(entries, 6, fieldsMask, fields);
	SetPathFmt("/v1/users/%s/gameCustomData/items/%s/message?fields=%s&npLanguage=%s"
		   "&psVitaTitleIcon=circled&titleIconSize=s",
		   onlineId, itemId, fields.c_str(), GetNpSystemLanguage());
}

DetailRequest::~DetailRequest()
{
}

SceInt32 DetailRequest::ReceiveBody()
{
	SceInt32 ret = 0;
	char buf[0x2000];
	for (;;) {
		if (m_aborted)
			break;
		ret = Read(buf, sizeof(buf));
		if (ret <= 0)
			break;
		Feed(buf, ret, NULL);
	}

	if (!m_dispatched) {
		GcdCallbackEvent ev;
		InitEvent(&ev);
		if (ret >= 0)
			ev.result = m_aborted ? kErrCanceled : kErrAlreadyInit;
		else
			ev.result = ret;
		DispatchEvent(ev);
	}
	return ret < 0 ? ret : 0;
}

void DetailRequest::OnJsonToken(const JsonToken *tok, void *ctx)
{
	(void)ctx;
	if (m_aborted)
		return;

	switch (tok->tokenKind) {
	case JSON_TOK_KEY:
		switch (m_state) {
		case 0: {
			JsonKeyState keys[] = { { "item", 1 } };
			MatchJsonKey(tok, &m_state, keys, 1);
			break;
		}
		case 1: {
			JsonKeyState keys[] = {
				{ "itemId", 2 },
				{ "fromUser", 3 },
				{ "toOnlineIds", 5 },
				{ "transferredFromPS3", 6 },
				{ "seenFlag", 7 },
				{ "dataUsedFlag", 8 },
				{ "messageSubject", 9 },
				{ "receivedDate", 10 },
				{ "postType", 11 },
				{ "sentMessageId", 12 },
				{ "contentKeys", 13 },
				{ "message", 14 },
				{ "gameDataDetail", 15 },
				{ "npTitleDetail", 20 },
				{ "attachmentDetail", 26 },
			};
			MatchJsonKey(tok, &m_state, keys, 15);
			break;
		}
		case 3: {
			JsonKeyState keys[] = { { "onlineId", 4 } };
			MatchJsonKey(tok, &m_state, keys, 1);
			break;
		}
		case 15: {
			JsonKeyState keys[] = {
				{ "dataName",           16 },
				{ "dataDescription",    17 },
				{ "expiredDate",        18 },
				{ "availablePlatforms", 19 }
			};
			MatchJsonKey(tok, &m_state, keys, 4);
			break;
		}
		case 20: {
			JsonKeyState keys[] = {
				{ "npTitleId",         21 },
				{ "npTitleIconUrl",    22 },
				{ "npTitleName",       23 },
				{ "npCommunicationId", 24 },
				{ "contentId",         25 }
			};
			MatchJsonKey(tok, &m_state, keys, 5);
			break;
		}
		case 26: {
			JsonKeyState keys[] = {
				{ "type",  27 },
				{ "value", 28 }
			};
			MatchJsonKey(tok, &m_state, keys, 2);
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
		case 4:
			if (m_item.Get() != NULL)
				m_item->SetFromOnlineId(tok->data, tok->length);
			m_state = 3;
			break;
		case 5:
			if (m_item.Get() != NULL)
				m_item->AddToOnlineId(tok->data, tok->length);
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
		case 1:
			if (m_item.Get() != NULL) {
				GcdCallbackEvent ev;
				InitEvent(&ev);
				ev.result = 0;
				ev.argA = m_item.Get();
				DispatchEvent(ev);
				m_item.Reset(NULL);
				m_dispatched = true;
			}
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

	default:
		break;
	}
}

/* --- ListRequest --- */

ListRequest::ListRequest(const char *onlineId, SceInt32 limit, SceInt32 offset, SceUInt32 fieldsMask)
	: m_state(0)
{
	paf::string fields;
	FieldMaskEntry entries[] = {
		{ 0x0002, "itemId" },
		{ 0x0004, "fromUser" },
		{ 0x0010, "gameDataDetail" },
		{ 0x0200, "postType" },
	};
	BuildFieldsQuery(entries, 4, fieldsMask, fields);
	SetPathFmt("/v1/users/%s/gameCustomData/items?fields=%s&limit=%d&offset=%d&npLanguage=%s", onlineId,
		   fields.c_str(), limit, offset, GetNpSystemLanguage());
}

ListRequest::~ListRequest()
{
}

SceInt32 ListRequest::ReceiveBody()
{
	SceInt32 ret = 0;
	char buf[0x2000];
	for (;;) {
		if (m_aborted)
			break;
		ret = Read(buf, sizeof(buf));
		if (ret <= 0)
			break;
		Feed(buf, ret, NULL);
	}

	GcdCallbackEvent ev;
	InitEvent(&ev);
	if (ret >= 0)
		ev.result = m_aborted ? kErrCanceled : 0;
	else
		ev.result = ret;
	DispatchEvent(ev);
	return ret < 0 ? ret : 0;
}

void ListRequest::OnJsonToken(const JsonToken *tok, void *ctx)
{
	(void)ctx;
	if (m_aborted)
		return;

	switch (tok->tokenKind) {
	case JSON_TOK_KEY:
		switch (m_state) {
		case 0: {
			JsonKeyState keys[] = { { "items", 1 } };
			MatchJsonKey(tok, &m_state, keys, 1);
			break;
		}
		case 1: {
			JsonKeyState keys[] = {
				{ "itemId", 2 },
				{ "fromUser", 3 },
				{ "transferredFromPS3", 5 },
				{ "seenFlag", 6 },
				{ "postType", 10 },
				{ "dataUsedFlag", 7 },
				{ "receivedDate", 9 },
				{ "gameDataDetail", 11 },
			};
			MatchJsonKey(tok, &m_state, keys, 8);
			break;
		}
		case 3: {
			JsonKeyState keys[] = { { "onlineId", 4 } };
			MatchJsonKey(tok, &m_state, keys, 1);
			break;
		}
		case 11: {
			JsonKeyState keys[] = {
				{ "expiredDate",        12 },
				{ "availablePlatforms", 13 }
			};
			MatchJsonKey(tok, &m_state, keys, 2);
			break;
		}
		case 14: {
			JsonKeyState keys[] = {
				{ "npTitleId",      15 },
				{ "npTitleIconUrl", 16 },
				{ "npTitleName",    17 }
			};
			MatchJsonKey(tok, &m_state, keys, 3);
			break;
		}
		case 18: {
			JsonKeyState keys[] = {
				{ "type",  19 },
				{ "value", 20 }
			};
			MatchJsonKey(tok, &m_state, keys, 2);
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
		case 4:
			if (m_item.Get() != NULL)
				m_item->SetFromOnlineId(tok->data, tok->length);
			m_state = 3;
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
		case 1:
			if (m_item.Get() != NULL) {
				GcdCallbackEvent ev;
				InitEvent(&ev);
				ev.result = kErrStreamItem;
				ev.argA = m_item.Get();
				DispatchEvent(ev);
				m_item.Reset(NULL);
			}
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

	default:
		break;
	}
}

/* --- SendRequest --- */

SendRequest::SendRequest(const paf::string &onlineId, const IGcdSendParam *param, bool forward)
	: m_contentLength(0)
	, m_param(param)
	, m_onlineId(onlineId)
	, m_forward(forward)
{
	paf::string path;
	path = "/v1/gameCustomData/items";
	if (m_forward == true)
		path += "?forward=true";
	SetPathFmt("%s", path.c_str());
	GenerateMultipartBoundary(m_boundary);
	msg_api::AssignFormat(m_contentType, "multipart/mixed; boundary=\"%s\"", m_boundary.c_str());
}

SendRequest::~SendRequest()
{
}

SceInt32 SendRequest::EncodeBody(SceSize *totalBytes, char **scratch, SceSize *cap, GcdIoStream *stream,
				 const char *boundary, const IGcdSendParam *param, SceSize chunkHint,
				 const char *onlineId, bool forward)
{
	SceInt32 ret;

	if (stream == NULL)
		return kErrOutOfMemory;

	GCD_WRITE("--%s\r\n", boundary);

	GCD_WRITE("Content-Type: application/json; charset=utf-8\r\n");

	GCD_WRITE("Content-Description: message\r\n");

	GCD_WRITE("\r\n");

	GCD_WRITE("{");

	SceSize recCount = param->GetRecipientCount();
	if (recCount == 0)
		return kErrInvalidArg;

	GCD_WRITE("\"to\":[");

	for (SceSize i = 0; i < recCount; ++i) {
		const char *rec = param->GetRecipient(i);
		if (rec == NULL || sce_paf_strlen(rec) > 16u)
			return kErrInvalidArg;
		const char *comma = (i + 1 < recCount) ? "," : "";
		GCD_WRITE("\"%s\"%s", rec, comma);
	}

	GCD_WRITE("],");

	GCD_WRITE("\"item\":{");

	const char *msg = param->GetMessage();
	if (msg != NULL) {
		if (CountUtf8Chars(msg, sce_paf_strlen(msg)) > 512)
			return kErrTooLarge;
		GCD_WRITE("\"message\":\"");

		GCD_WRITE_ESCAPED(msg);

		GCD_WRITE("\"");
	}

	GCD_WRITE(",\"gameDataDetail\":{");

	const char *dataName = param->GetDataName();
	if (dataName != NULL) {
		if (CountUtf8Chars(dataName, sce_paf_strlen(dataName)) > 64)
			return kErrTooLarge;
		GCD_WRITE("\"dataName\":\"");

		GCD_WRITE_ESCAPED(dataName);

		GCD_WRITE("\",");
	}

	SceSize locNameCount = param->GetLocalizedDataNameCount();
	if (locNameCount != 0) {
		GCD_WRITE("\"localizedDataNames\":[");

		for (SceSize i = 0; i < locNameCount; ++i) {
			const char *val = param->GetLocalizedDataName(i);
			SceSize valLen = (val != NULL) ? sce_paf_strlen(val) : 0;
			if (CountUtf8Chars(val, valLen) > 64)
				return kErrTooLarge;
			const char *langStr = GetNpLanguageString(param->GetLocalizedDataNameLang(i));
			GCD_WRITE("{\"npLanguage\":\"%s\",\"dataName\":\"", langStr);

			GCD_WRITE_ESCAPED(val);

			const char *comma = (i + 1 < locNameCount) ? "," : "";
			GCD_WRITE("\"}%s", comma);
		}
		GCD_WRITE("],");
	}

	const char *dataDesc = param->GetDataDescription();
	if (dataDesc != NULL) {
		if (CountUtf8Chars(dataDesc, sce_paf_strlen(dataDesc)) > 512)
			return kErrTooLarge;
		GCD_WRITE("\"dataDescription\":\"");

		GCD_WRITE_ESCAPED(dataDesc);

		GCD_WRITE("\",");
	}

	SceSize locDescCount = param->GetLocalizedDataDescCount();
	if (locDescCount != 0) {
		GCD_WRITE("\"localizedDataDescriptions\":[");

		for (SceSize i = 0; i < locDescCount; ++i) {
			const char *val = param->GetLocalizedDataDesc(i);
			SceSize valLen = (val != NULL) ? sce_paf_strlen(val) : 0;
			if (CountUtf8Chars(val, valLen) > 512)
				return kErrTooLarge;
			const char *langStr = GetNpLanguageString(param->GetLocalizedDataDescLang(i));
			GCD_WRITE("{\"npLanguage\":\"%s\",\"dataDescription\":\"",
						   langStr);

			GCD_WRITE_ESCAPED(val);

			const char *comma = (i + 1 < locDescCount) ? "," : "";
			GCD_WRITE("\"}%s", comma);
		}
		GCD_WRITE("],");
	}

	GCD_WRITE("\"expireMinutes\":\"%d\",",
				   param->GetExpireMinutes());

	SceSize platCount = param->GetAvailablePlatformCount();
	if (platCount == 0)
		return kErrInvalidArg;

	GCD_WRITE("\"availablePlatforms\":[");

	for (SceSize i = 0; i < platCount; ++i) {
		const char *platStr = FormatPlatformName(param->GetAvailablePlatform(i));
		const char *comma = (i + 1 < platCount) ? "," : "";
		GCD_WRITE("\"%s\"%s", platStr, comma);
	}

	GCD_WRITE("]");

	GCD_WRITE("}");

	if (param->GetAttachmentType() == ATTACH_TYPE_URL) {
		const DataSource *urlSrc = param->GetDataSource();
		GCD_WRITE(",\"attachmentDetail\":{");

		GCD_WRITE("\"type\":\"url\",");

		const char *urlStr = (urlSrc != NULL) ? static_cast<const char *>(urlSrc->ptr) : NULL;
		if (urlStr == NULL || sce_paf_strlen(urlStr) > 1128u)
			return kErrInvalidArg;

		GCD_WRITE("\"value\":\"%s\"", urlStr);

		if (param->GetWithItemId()) {
			GCD_WRITE(",\"withItemId\":true");
		}

		GCD_WRITE("}");
	}

	GCD_WRITE("}");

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
			GCD_WRITE(",\"token\":\"%s\"", tokenBuf);
		}
	}

	GCD_WRITE("}");

	GCD_WRITE("\r\n");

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

	GCD_WRITE("--%s--", boundary);

	GCD_WRITE("\r\n");
	return 0;
}

SceInt32 SendRequest::Prepare()
{
	char *scratch = NULL;
	SceSize cap = 0;
	NullIoStream nullStream;
	return EncodeBody(&m_contentLength, &scratch, &cap, &nullStream, m_boundary.c_str(), m_param, 0,
			  m_onlineId.c_str(), m_forward);
}

SceSize SendRequest::GetContentLength() const
{
	return m_contentLength;
}

const char *SendRequest::GetContentType() const
{
	return m_contentType.c_str();
}

SceInt32 SendRequest::SendBody()
{
	SceSize cap = 0x1000;
	char *scratch = static_cast<char *>(sce_paf_malloc(0x1000));

	if ((GetFlags() & GCD_REQ_FLAG_PROGRESS) != 0) {
		GcdCallbackEvent ev;
		InitEvent(&ev);
		ev.result = kErrStreamItem;
		ev.progress = 1;
		DispatchEvent(ev);
	}
	if (scratch == NULL)
		return kErrOutOfMemory;

	SceSize sent = 0;
	SceInt32 ret = EncodeBody(&sent, &scratch, &cap, this, m_boundary.c_str(), m_param,
				  m_contentLength / 100, m_onlineId.c_str(), m_forward);
	sce_paf_free(scratch);

	if (ret == SCE_NP_WEBAPI_ERROR_ABORTED && m_contentLength == sent)
		ret = 0;
	if (ret == 0 && (GetFlags() & GCD_REQ_FLAG_PROGRESS) != 0) {
		int status = 0;
		GetHttpStatus(&status);
		if (status == 200 || status == 204) {
			GcdCallbackEvent ev;
			InitEvent(&ev);
			ev.result = kErrStreamItem;
			ev.progress = 100;
			DispatchEvent(ev);
		}
	}
	return ret;
}

/* --- UpdateFlagRequest --- */

UpdateFlagRequest::UpdateFlagRequest(const char *onlineId, const char *itemId, SceInt32 flagKind)
{
	msg_api::AssignFormat(m_body, "{\"%s\":true}", flagKind == 0 ? "seenFlag" : "dataUsedFlag");
	SetPathFmt("/v1/users/%s/gameCustomData/items/%s", onlineId, itemId);
}

UpdateFlagRequest::~UpdateFlagRequest()
{
}

SceSize UpdateFlagRequest::GetContentLength() const
{
	return m_body.size();
}

const char *UpdateFlagRequest::GetContentType() const
{
	return "application/json; charset=utf-8";
}

SceInt32 UpdateFlagRequest::SendBody()
{
	return Write(m_body.c_str(), m_body.size());
}

} /* namespace gcd_core */
