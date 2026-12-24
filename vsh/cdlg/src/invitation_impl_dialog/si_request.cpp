/*
 * SceInvitationDlgImplPlugin (vs0:sys/external/libcdlg_invitation_impl.suprx):
 * the WebAPI requests of the session invitation core.
 */
#include <stddef.h>
#include <scetypes.h>
#include <std/stdio.h>
#include <std/stdlib.h>
#include <std/string.h>
#include <rtc.h>
#include <np/np_error.h>
#include "si_request.h"

extern "C" {
int SceNpCommonPs4_639086A3(const void *param);
int SceNpCommonPs4_13798894(int handle, const char *onlineId, char *outToken, int flags);
int SceNpCommonPs4_530CAFDA(int handle);
}

/* appends one formatted piece to the body, or leaves the encoder with the error */
#define SI_WRITE(...) \
	do { \
		ret = WriteStreamFormatted(scratch, cap, stream, __VA_ARGS__); \
		if (ret < 0) \
			return ret; \
		*totalBytes += ret; \
	} while (0)

#define SI_WRITE_ESCAPED(str) \
	do { \
		ret = WriteJsonEscaped(*scratch, *cap, stream, str); \
		if (ret < 0) \
			return ret; \
		*totalBytes += ret; \
	} while (0)

namespace si_core {

/* --- CreateSessionRequest --- */

CreateSessionRequest::CreateSessionRequest(const ISiCreateSessionParam *param)
	: m_state(0)
	, m_dispatched(false)
	, m_contentLength(0)
	, m_param(param)
{
	SetPathFmt("/v1/sessions");
	GenerateMultipartBoundary(m_boundary);
	msg_api::AssignFormat(m_contentType, "multipart/mixed; boundary=\"%s\"", m_boundary.c_str());
}

CreateSessionRequest::~CreateSessionRequest()
{
}

SceInt32 CreateSessionRequest::EncodeBody(SceSize *totalBytes, char **scratch, SceSize *cap,
					  SiIoStream *stream, const char *boundary,
					  const ISiCreateSessionParam *param, SceSize chunkHint)
{
	SceInt32 ret;

	if (stream == NULL)
		return kErrOutOfMemory;

	SI_WRITE("--%s\r\n", boundary);
	SI_WRITE("Content-Type: application/json; charset=utf-8\r\n");
	SI_WRITE("Content-Description: session-request\r\n");
	SI_WRITE("\r\n");
	SI_WRITE("{");

	const char *typeName = NULL;
	switch (param->GetSessionType()) {
	case SESSION_TYPE_OWNER_BIND:
		typeName = "owner-bind";
		break;
	case SESSION_TYPE_OWNER_MIGRATION:
		typeName = "owner-migration";
		break;
	default:
		return kErrInvalidArg;
	}
	SI_WRITE("\"sessionType\":\"%s\",", typeName);

	const char *privacyName = NULL;
	switch (param->GetSessionPrivacy()) {
	case SESSION_PRIVACY_PUBLIC:
		privacyName = "public";
		break;
	case SESSION_PRIVACY_PRIVATE:
		privacyName = "private";
		break;
	default:
		break;
	}
	if (privacyName != NULL)
		SI_WRITE("\"sessionPrivacy\":\"%s\",", privacyName);

	SceUInt32 maxUser = param->GetSessionMaxUser();
	if (maxUser == 0)
		return kErrInvalidArg;
	SI_WRITE("\"sessionMaxUser\":%u,", maxUser);

	if (param->GetSessionName() != NULL) {
		const char *name = param->GetSessionName();
		if (CountUtf8Chars(name, name != NULL ? sce_paf_strlen(name) : 0) > 64u)
			return kErrTooLarge;
		SI_WRITE("\"sessionName\":\"");
		SI_WRITE_ESCAPED(name);
		SI_WRITE("\",");
	}

	SceSize nameCount = param->GetLocalizedSessionNameCount();
	if (nameCount != 0) {
		SI_WRITE("\"localizedSessionNames\":[");
		for (SceSize i = 0; i < nameCount; ++i) {
			const char *name = param->GetLocalizedSessionName(i);
			if (CountUtf8Chars(name, name != NULL ? sce_paf_strlen(name) : 0) > 64u)
				return kErrTooLarge;
			SI_WRITE("{\"npLanguage\":\"%s\",\"sessionName\":\"",
				 GetNpLanguageString(param->GetLocalizedSessionNameLang(i)));
			SI_WRITE_ESCAPED(name);
			SI_WRITE("\"}%s", i == nameCount - 1 ? "" : ",");
		}
		SI_WRITE("],");
	}

	if (param->GetSessionStatus() != NULL) {
		const char *status = param->GetSessionStatus();
		if (CountUtf8Chars(status, status != NULL ? sce_paf_strlen(status) : 0) > 128u)
			return kErrTooLarge;
		SI_WRITE("\"sessionStatus\":\"");
		SI_WRITE_ESCAPED(status);
		SI_WRITE("\",");
	}

	SceSize statusCount = param->GetLocalizedSessionStatusCount();
	if (statusCount != 0) {
		SI_WRITE("\"localizedSessionStatus\":[");
		for (SceSize i = 0; i < statusCount; ++i) {
			const char *status = param->GetLocalizedSessionStatus(i);
			if (CountUtf8Chars(status, status != NULL ? sce_paf_strlen(status) : 0) > 128u)
				return kErrTooLarge;
			SI_WRITE("{\"npLanguage\":\"%s\",\"sessionStatus\":\"",
				 GetNpLanguageString(param->GetLocalizedSessionStatusLang(i)));
			SI_WRITE_ESCAPED(status);
			SI_WRITE("\"}%s", i == statusCount - 1 ? "" : ",");
		}
		SI_WRITE("],");
	}

	SceSize platformCount = param->GetAvailablePlatformCount();
	if (platformCount == 0)
		return kErrInvalidArg;
	SI_WRITE("\"availablePlatforms\":[");
	for (SceSize i = 0; i < platformCount; ++i) {
		SI_WRITE("\"%s\"%s", FormatPlatformName(param->GetAvailablePlatform(i)),
			 i == platformCount - 1 ? "" : ",");
	}
	SI_WRITE("]");
	SI_WRITE("}");
	SI_WRITE("\r\n");

	const DataSource *image = param->GetSessionImage();
	if (image != NULL) {
		WriteMultipartBinaryPart(totalBytes, scratch, cap, stream, image, chunkHint, boundary,
					 "image/jpeg", "session-image", "attachment");
	}
	const DataSource *data = param->GetSessionData();
	if (data != NULL) {
		WriteMultipartBinaryPart(totalBytes, scratch, cap, stream, data, chunkHint, boundary,
					 "application/octet-stream", "session-data", "attachment");
	}
	const DataSource *changeable = param->GetChangeableSessionData();
	if (changeable != NULL) {
		WriteMultipartBinaryPart(totalBytes, scratch, cap, stream, changeable, chunkHint,
					 boundary, "application/octet-stream",
					 "changeable-session-data", "attachment");
	}

	SI_WRITE("--%s--\r\n", boundary);
	return 0;
}

SceInt32 CreateSessionRequest::Prepare()
{
	char *scratch = NULL;
	SceSize cap = 0;
	NullIoStream nullStream;
	return EncodeBody(&m_contentLength, &scratch, &cap, &nullStream, m_boundary.c_str(), m_param, 0);
}

SceSize CreateSessionRequest::GetContentLength() const
{
	return m_contentLength;
}

const char *CreateSessionRequest::GetContentType() const
{
	return m_contentType.c_str();
}

SceInt32 CreateSessionRequest::SendBody()
{
	SceSize cap = 0x1000;
	char *scratch = static_cast<char *>(sce_paf_malloc(0x1000));

	if ((GetFlags() & SI_REQ_FLAG_PROGRESS) != 0) {
		SiCallbackEvent ev;
		InitEvent(&ev);
		ev.result = kErrStreamItem;
		ev.progress = 1;
		DispatchEvent(ev);
	}
	if (scratch == NULL)
		return kErrOutOfMemory;

	SceSize sent = 0;
	SceInt32 ret = EncodeBody(&sent, &scratch, &cap, this, m_boundary.c_str(), m_param,
				  m_contentLength / 100);
	sce_paf_free(scratch);
	return ret;
}

SceInt32 CreateSessionRequest::ReceiveBody()
{
	if ((GetFlags() & SI_REQ_FLAG_PROGRESS) != 0) {
		SiCallbackEvent ev;
		InitEvent(&ev);
		ev.result = kErrStreamItem;
		ev.progress = 100;
		DispatchEvent(ev);
	}

	SceInt32 ret = 0;
	char buf[0x4000];
	for (;;) {
		if (m_aborted)
			break;
		ret = Read(buf, sizeof(buf));
		if (ret <= 0)
			break;
		Feed(buf, ret, NULL);
	}

	if (!m_dispatched) {
		SiCallbackEvent ev;
		InitEvent(&ev);
		if (ret >= 0)
			ev.result = m_aborted ? kErrCanceled : kErrAlreadyInit;
		else
			ev.result = ret;
		DispatchEvent(ev);
	}
	return ret < 0 ? ret : 0;
}

void CreateSessionRequest::OnJsonToken(const JsonToken *tok, void *ctx)
{
	(void)ctx;
	if (m_aborted)
		return;

	switch (m_state) {
	case 0:
		if (tok->valueKind == JSON_VAL_STRING && sce_paf_strcmp(tok->data, "sessionId") == 0)
			m_state = 1;
		break;
	case 1:
		if (tok->valueKind == JSON_VAL_STRING) {
			SiCallbackEvent ev;
			InitEvent(&ev);
			ev.text = tok->data;
			ev.textLength = tok->length;
			DispatchEvent(ev);
			m_dispatched = true;
			m_state = 2;
		}
		break;
	default:
		break;
	}
}

/* --- DeleteInvitationRequest --- */

DeleteInvitationRequest::DeleteInvitationRequest(const char *onlineId, const char *invitationId)
{
	SetPathFmt("/v1/users/%s/invitations/%s", onlineId, invitationId);
}

DeleteInvitationRequest::~DeleteInvitationRequest()
{
}

/* --- DeleteSessionRequest --- */

DeleteSessionRequest::DeleteSessionRequest(const char *sessionId)
{
	SetPathFmt("/v1/sessions/%s", sessionId);
}

DeleteSessionRequest::~DeleteSessionRequest()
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
		SiRequestBase::SetFlags(m_flags | SI_REQ_FLAG_STREAM);
	SetPathFmt(path);
}

BinaryDownloadRequest::~BinaryDownloadRequest()
{
}

SceInt32 BinaryDownloadRequest::ReceiveBody()
{
	return SaveBinaryToDest(&m_dest);
}

/* --- InvitationDetailRequest --- */

InvitationDetailRequest::InvitationDetailRequest(const char *onlineId, const char *invitationId,
						 SceUInt32 fieldsMask)
	: m_state(0)
	, m_dispatched(false)
	, m_invitation(new SiInvitation())
{
	m_invitation->SetInvitationId(invitationId, sce_paf_strlen(invitationId));

	paf::string fields;
	FieldMaskEntry entries[] = {
		{ 0x0002, "npTitleDetail" },
		{ 0x0004, "session" },
		{ 0x0008, "members" },
		{ 0x0800, "expiredDate" },
		{ 0x1000, "indexIconFlag" },
		{ 0x2000, "postType" },
		{ 0x4000, "session.sessionLockFlag" },
	};
	BuildFieldsQuery(entries, 7, fieldsMask, fields);
	SetPathFmt("/v1/users/%s/invitations/%s?fields=%s&npLanguage=%s"
		   "&psVitaTitleIcon=circled&titleIconSize=s",
		   onlineId, invitationId, fields.c_str(), GetNpSystemLanguage());
}

InvitationDetailRequest::~InvitationDetailRequest()
{
}

SceInt32 InvitationDetailRequest::ReceiveBody()
{
	SceInt32 ret = 0;
	char buf[0x4000];
	for (;;) {
		if (m_aborted)
			break;
		ret = Read(buf, sizeof(buf));
		if (ret <= 0)
			break;
		Feed(buf, ret, NULL);
	}

	if (!m_dispatched) {
		SiCallbackEvent ev;
		InitEvent(&ev);
		if (ret >= 0)
			ev.result = m_aborted ? kErrCanceled : kErrAlreadyInit;
		else
			ev.result = ret;
		DispatchEvent(ev);
	}
	return ret < 0 ? ret : 0;
}

void InvitationDetailRequest::OnJsonToken(const JsonToken *tok, void *ctx)
{
	(void)ctx;
	if (m_aborted)
		return;

	switch (tok->tokenKind) {
	case JSON_TOK_KEY:
		switch (m_state) {
		case 0: {
			JsonKeyState keys[] = {
				{ "receivedDate", 1 },
				{ "seenFlag", 2 },
				{ "usedFlag", 3 },
				{ "expired", 4 },
				{ "message", 5 },
				{ "availablePlatforms", 6 },
				{ "expiredDate", 7 },
				{ "indexIconFlag", 8 },
				{ "postType", 9 },
				{ "fromUser", 10 },
				{ "session", 12 },
				{ "npTitleDetail", 26 },
			};
			MatchJsonKey(tok, &m_state, keys, 12);
			break;
		}
		case 10: {
			JsonKeyState keys[] = {
				{ "onlineId", 11 },
			};
			MatchJsonKey(tok, &m_state, keys, 1);
			break;
		}
		case 12: {
			JsonKeyState keys[] = {
				{ "sessionId", 13 },
				{ "npTitleType", 14 },
				{ "sessionType", 15 },
				{ "sessionPrivacy", 16 },
				{ "sessionMaxUser", 17 },
				{ "sessionName", 18 },
				{ "sessionStatus", 19 },
				{ "members", 20 },
				{ "sessionCreateTimestamp", 23 },
				{ "sessionCreator", 24 },
				{ "sessionLockFlag", 25 },
			};
			MatchJsonKey(tok, &m_state, keys, 11);
			break;
		}
		case 20: {
			JsonKeyState keys[] = {
				{ "onlineId", 21 },
				{ "platform", 22 },
			};
			MatchJsonKey(tok, &m_state, keys, 2);
			break;
		}
		case 26: {
			JsonKeyState keys[] = {
				{ "npTitleId", 27 },
				{ "npTitleName", 28 },
				{ "npTitleIconUrl", 29 },
				{ "npCommunicationId", 30 },
				{ "contentId", 31 },
			};
			MatchJsonKey(tok, &m_state, keys, 5);
			break;
		}
		default:
			break;
		}
		break;

	case JSON_TOK_VALUE:
		switch (m_state) {
		case 1:
			if (m_invitation.Get() != NULL) {
				m_invitation->SetReceivedDateIso(tok->data, tok->length);
				m_state = 0;
			}
			break;
		case 2:
			if (m_invitation.Get() != NULL) {
				m_invitation->SetSeenFlagString(tok->data, tok->length);
				m_state = 0;
			}
			break;
		case 3:
			if (m_invitation.Get() != NULL) {
				m_invitation->SetUsedFlagString(tok->data, tok->length);
				m_state = 0;
			}
			break;
		case 4:
			if (m_invitation.Get() != NULL) {
				m_invitation->SetInvalidFlagString(tok->data, tok->length);
				m_state = 0;
			}
			break;
		case 5:
			if (m_invitation.Get() != NULL) {
				m_invitation->SetMessageUtf8(tok->data);
				m_state = 0;
			}
			break;
		case 7:
			if (m_invitation.Get() != NULL) {
				m_invitation->SetExpiredDateIso(tok->data, tok->length);
				m_state = 0;
			}
			break;
		case 8:
			if (m_invitation.Get() != NULL) {
				m_invitation->SetHasIndexIconString(tok->data, tok->length);
				m_state = 0;
			}
			break;
		case 9:
			if (m_invitation.Get() != NULL) {
				m_invitation->SetPostTypeString(tok->data, tok->length);
				m_state = 0;
			}
			break;
		case 6:
			if (m_invitation.Get() != NULL)
				m_invitation->AddAvailablePlatform(tok->data, tok->length);
			break;
		case 11:
			if (m_invitation.Get() != NULL) {
				m_invitation->SetFromOnlineId(tok->data, tok->length);
				m_state = 10;
			}
			break;
		case 13:
			if (m_session.Get() != NULL) {
				m_session->SetSessionId(tok->data, tok->length);
				m_state = 12;
			}
			break;
		case 14:
			if (m_session.Get() != NULL) {
				m_session->SetNpTitleType(tok->data, tok->length);
				m_state = 12;
			}
			break;
		case 15:
			if (m_session.Get() != NULL) {
				m_session->SetSessionTypeString(tok->data, tok->length);
				m_state = 12;
			}
			break;
		case 16:
			if (m_session.Get() != NULL) {
				m_session->SetSessionPrivacyString(tok->data, tok->length);
				m_state = 12;
			}
			break;
		case 17:
			if (m_session.Get() != NULL) {
				m_session->SetSessionMaxUserString(tok->data, tok->length);
				m_state = 12;
			}
			break;
		case 18:
			if (m_session.Get() != NULL) {
				m_session->SetSessionNameUtf8(tok->data);
				m_state = 12;
			}
			break;
		case 19:
			if (m_session.Get() != NULL) {
				m_session->SetSessionStatusUtf8(tok->data);
				m_state = 12;
			}
			break;
		case 23:
			if (m_session.Get() != NULL) {
				m_session->SetSessionCreateTimeMs(tok->data, tok->length);
				m_state = 12;
			}
			break;
		case 24:
			if (m_session.Get() != NULL) {
				m_session->SetCreatorOnlineId(tok->data, tok->length);
				m_state = 12;
			}
			break;
		case 25:
			if (m_session.Get() != NULL) {
				m_session->SetSessionLockFlagString(tok->data, tok->length);
				m_state = 12;
			}
			break;
		case 21:
			if (m_member.Get() != NULL) {
				m_member->SetOnlineId(tok->data, tok->length);
				m_state = 20;
			}
			break;
		case 22:
			if (m_member.Get() != NULL) {
				m_member->SetPlatformString(tok->data, tok->length);
				m_state = 20;
			}
			break;
		case 27:
			if (m_titleDetail.Get() != NULL) {
				m_titleDetail->SetNpTitleId(tok->data, tok->length);
				m_state = 26;
			}
			break;
		case 28:
			if (m_titleDetail.Get() != NULL) {
				m_titleDetail->SetNpTitleName(tok->data, tok->length);
				m_state = 26;
			}
			break;
		case 29:
			if (m_titleDetail.Get() != NULL) {
				m_titleDetail->SetNpTitleIconUrl(tok->data, tok->length);
				m_state = 26;
			}
			break;
		case 30:
			if (m_titleDetail.Get() != NULL) {
				m_titleDetail->SetNpCommunicationId(tok->data, tok->length);
				m_state = 26;
			}
			break;
		case 31:
			if (m_titleDetail.Get() != NULL) {
				m_titleDetail->SetContentId(tok->data, tok->length);
				m_state = 26;
			}
			break;
		default:
			break;
		}
		break;

	case JSON_TOK_ARR_END:
		switch (m_state) {
		case 6:
			m_state = 0;
			break;
		case 20:
			m_state = 12;
			break;
		default:
			break;
		}
		break;

	case JSON_TOK_OBJ_BEGIN:
		switch (m_state) {
		case 12:
			m_session = new SiSession();
			break;
		case 20:
			m_member = new SiMember();
			break;
		case 26:
			m_titleDetail = new SiNpTitleDetail();
			break;
		default:
			break;
		}
		break;

	case JSON_TOK_OBJ_END:
		switch (m_state) {
		case 0:
			if (m_invitation.Get() != NULL) {
				if (m_session.Get() != NULL)
					m_session->SetNpTitleDetail(m_titleDetail.Get());
				SiCallbackEvent ev;
				InitEvent(&ev);
				ev.argA = m_invitation.Get();
				DispatchEvent(ev);
				m_dispatched = true;
				m_invitation = NULL;
			}
			break;
		case 10:
			m_state = 0;
			break;
		case 12:
			if (m_invitation.Get() != NULL) {
				m_invitation->SetSession(m_session.Get());
				m_state = 0;
			}
			break;
		case 20:
			if (m_session.Get() != NULL)
				m_session->AddMember(m_member.Get());
			break;
		case 26:
			if (m_invitation.Get() != NULL)
				m_invitation->SetNpTitleDetail(m_titleDetail.Get());
			m_state = 0;
			break;
		default:
			break;
		}
		break;

	default:
		break;
	}
}

/* --- InvitationListRequest --- */

InvitationListRequest::InvitationListRequest(const char *onlineId, SceUInt32 fieldsMask,
					     SceUInt64 sinceUpdateTick, SceInt32 seenFilter)
	: m_state(0)
{
	paf::string fields;
	FieldMaskEntry entries[] = {
		{ 0x0010, "sessionId" },
		{ 0x0020, "receivedDate" },
		{ 0x0040, "expired" },
		{ 0x0080, "updateDate" },
		{ 0x0100, "fromUser" },
		{ 0x0200, "subject" },
		{ 0x0002, "npTitleDetail" },
		{ 0x0400, "availablePlatforms" },
		{ 0x2000, "postType" },
	};
	BuildFieldsQuery(entries, 9, fieldsMask, fields);

	paf::string filter;
	if (sinceUpdateTick != 0) {
		SceRtcTick utc;
		char date[128];
		utc.tick = sinceUpdateTick;
		sceRtcFormatRFC3339(date, &utc, 0);
		filter.append(msg_api::FormatString("&sinceUpdateDate=%s", date));
	}
	switch (seenFilter) {
	case 1:
		filter += "&seenFlag=true";
		break;
	case 2:
		filter += "&seenFlag=false";
		break;
	default:
		break;
	}
	SetPathFmt("/v1/users/%s/invitations?fields=%s&npLanguage=%s%s", onlineId, fields.c_str(),
		   GetNpSystemLanguage(), filter.c_str());
}

InvitationListRequest::~InvitationListRequest()
{
}

SceInt32 InvitationListRequest::ReceiveBody()
{
	SceInt32 ret = 0;
	char buf[0x4000];
	for (;;) {
		if (m_aborted)
			break;
		ret = Read(buf, sizeof(buf));
		if (ret <= 0)
			break;
		Feed(buf, ret, NULL);
	}

	SiCallbackEvent ev;
	InitEvent(&ev);
	if (ret >= 0)
		ev.result = m_aborted ? kErrCanceled : 0;
	else
		ev.result = ret;
	DispatchEvent(ev);
	return ret;
}

void InvitationListRequest::OnJsonToken(const JsonToken *tok, void *ctx)
{
	(void)ctx;
	if (m_aborted)
		return;

	switch (tok->tokenKind) {
	case JSON_TOK_KEY:
		switch (m_state) {
		case 0: {
			JsonKeyState keys[] = {
				{ "invitations", 1 },
			};
			MatchJsonKey(tok, &m_state, keys, 1);
			break;
		}
		case 14: {
			JsonKeyState keys[] = {
				{ "npTitleId", 15 },
				{ "npTitleName", 16 },
				{ "npTitleIconUrl", 17 },
				{ "npCommunicationId", 18 },
				{ "contentId", 19 },
			};
			MatchJsonKey(tok, &m_state, keys, 5);
			break;
		}
		case 12: {
			JsonKeyState keys[] = {
				{ "onlineId", 13 },
			};
			MatchJsonKey(tok, &m_state, keys, 1);
			break;
		}
		case 1: {
			JsonKeyState keys[] = {
				{ "invitationId", 2 },
				{ "seenFlag", 3 },
				{ "usedFlag", 4 },
				{ "sessionId", 5 },
				{ "subject", 6 },
				{ "receivedDate", 7 },
				{ "updateDate", 8 },
				{ "expired", 9 },
				{ "expiredDate", 10 },
				{ "postType", 11 },
				{ "fromUser", 12 },
				{ "npTitleDetail", 14 },
				{ "availablePlatforms", 20 },
			};
			MatchJsonKey(tok, &m_state, keys, 13);
			break;
		}
		default:
			break;
		}
		break;

	case JSON_TOK_VALUE:
		switch (m_state) {
		case 2:
			if (m_invitation.Get() != NULL) {
				m_invitation->SetInvitationId(tok->data, tok->length);
				m_state = 1;
			}
			break;
		case 3:
			if (m_invitation.Get() != NULL) {
				m_invitation->SetSeenFlagString(tok->data, tok->length);
				m_state = 1;
			}
			break;
		case 4:
			if (m_invitation.Get() != NULL) {
				m_invitation->SetUsedFlagString(tok->data, tok->length);
				m_state = 1;
			}
			break;
		case 5:
			if (m_invitation.Get() != NULL) {
				m_invitation->SetSessionId(tok->data, tok->length);
				m_state = 1;
			}
			break;
		case 6:
			if (m_invitation.Get() != NULL) {
				m_invitation->SetSubjectUtf8(tok->data);
				m_state = 1;
			}
			break;
		case 7:
			if (m_invitation.Get() != NULL) {
				m_invitation->SetReceivedDateIso(tok->data, tok->length);
				m_state = 1;
			}
			break;
		case 8:
			if (m_invitation.Get() != NULL) {
				m_invitation->SetUpdateDateIso(tok->data, tok->length);
				m_state = 1;
			}
			break;
		case 9:
			if (m_invitation.Get() != NULL) {
				m_invitation->SetInvalidFlagString(tok->data, tok->length);
				m_state = 1;
			}
			break;
		case 10:
			if (m_invitation.Get() != NULL) {
				m_invitation->SetExpiredDateIso(tok->data, tok->length);
				m_state = 1;
			}
			break;
		case 11:
			if (m_invitation.Get() != NULL) {
				m_invitation->SetPostTypeString(tok->data, tok->length);
				m_state = 1;
			}
			break;
		case 20:
			if (m_invitation.Get() != NULL)
				m_invitation->AddAvailablePlatform(tok->data, tok->length);
			break;
		case 13:
			if (m_invitation.Get() != NULL) {
				m_invitation->SetFromOnlineId(tok->data, tok->length);
				m_state = 12;
			}
			break;
		case 15:
			if (m_titleDetail.Get() != NULL) {
				m_titleDetail->SetNpTitleId(tok->data, tok->length);
				m_state = 14;
			}
			break;
		case 16:
			if (m_titleDetail.Get() != NULL) {
				m_titleDetail->SetNpTitleName(tok->data, tok->length);
				m_state = 14;
			}
			break;
		case 17:
			if (m_titleDetail.Get() != NULL) {
				m_titleDetail->SetNpTitleIconUrl(tok->data, tok->length);
				m_state = 14;
			}
			break;
		case 18:
			if (m_titleDetail.Get() != NULL) {
				m_titleDetail->SetNpCommunicationId(tok->data, tok->length);
				m_state = 14;
			}
			break;
		case 19:
			if (m_titleDetail.Get() != NULL) {
				m_titleDetail->SetContentId(tok->data, tok->length);
				m_state = 14;
			}
			break;
		default:
			break;
		}
		break;

	case JSON_TOK_ARR_END:
		switch (m_state) {
		case 1:
			m_state = 0;
			break;
		case 20:
			m_state = 1;
			break;
		default:
			break;
		}
		break;

	case JSON_TOK_OBJ_BEGIN:
		switch (m_state) {
		case 1:
			m_invitation = new SiInvitation();
			break;
		case 14:
			m_titleDetail = new SiNpTitleDetail();
			break;
		default:
			break;
		}
		break;

	case JSON_TOK_OBJ_END:
		switch (m_state) {
		case 1:
			if (m_invitation.Get() != NULL) {
				SiCallbackEvent ev;
				InitEvent(&ev);
				ev.result = kErrStreamItem;
				ev.argA = m_invitation.Get();
				DispatchEvent(ev);
				m_invitation = NULL;
			}
			break;
		case 12:
			m_state = 1;
			break;
		case 14:
			if (m_invitation.Get() != NULL)
				m_invitation->SetNpTitleDetail(m_titleDetail.Get());
			m_titleDetail = NULL;
			m_state = 1;
			break;
		default:
			break;
		}
		break;

	default:
		break;
	}
}

/* --- SessionListRequest --- */

SessionListRequest::SessionListRequest(const char *onlineId, SceUInt32 fieldsMask)
	: m_state(0)
{
	paf::string fields;
	FieldMaskEntry entries[] = {
		{ 0x0002, "npTitleDetail" },
	};
	BuildFieldsQuery(entries, 1, fieldsMask, fields);
	SetPathFmt("/v1/users/%s/sessions?fields=%s&npLanguage=%s", onlineId, fields.c_str(),
		   GetNpSystemLanguage());
}

SessionListRequest::~SessionListRequest()
{
}

SceInt32 SessionListRequest::ReceiveBody()
{
	SceInt32 ret = 0;
	char buf[0x4000];
	for (;;) {
		if (m_aborted)
			break;
		ret = Read(buf, sizeof(buf));
		if (ret <= 0)
			break;
		Feed(buf, ret, NULL);
	}

	SiCallbackEvent ev;
	InitEvent(&ev);
	if (ret >= 0)
		ev.result = m_aborted ? kErrCanceled : 0;
	else
		ev.result = ret;
	DispatchEvent(ev);
	return ret < 0 ? ret : 0;
}

void SessionListRequest::OnJsonToken(const JsonToken *tok, void *ctx)
{
	(void)ctx;
	if (m_aborted)
		return;

	switch (tok->tokenKind) {
	case JSON_TOK_KEY:
		if (tok->valueKind == JSON_VAL_STRING) {
			switch (m_state) {
			case 0: {
				JsonKeyState keys[] = {
					{ "sessions", 1 },
				};
				MatchJsonKey(tok, &m_state, keys, 1);
				break;
			}
			case 1: {
				JsonKeyState keys[] = {
					{ "npTitleType", 2 },
					{ "platform", 3 },
					{ "sessionId", 4 },
					{ "npTitleDetail", 5 },
				};
				MatchJsonKey(tok, &m_state, keys, 4);
				break;
			}
			case 5: {
				JsonKeyState keys[] = {
					{ "npTitleId", 6 },
					{ "npTitleName", 7 },
					{ "npTitleIconUrl", 8 },
					{ "npCommunicationId", 9 },
					{ "contentId", 10 },
				};
				MatchJsonKey(tok, &m_state, keys, 5);
				break;
			}
			default:
				break;
			}
		}
		break;

	case JSON_TOK_VALUE:
		switch (m_state) {
		case 2:
			if (m_session.Get() != NULL) {
				m_session->SetNpTitleType(tok->data, tok->length);
				m_state = 1;
			}
			break;
		case 3:
			if (m_session.Get() != NULL) {
				m_session->SetPlatformString(tok->data, tok->length);
				m_state = 1;
			}
			break;
		case 4:
			if (m_session.Get() != NULL) {
				m_session->SetSessionId(tok->data, tok->length);
				m_state = 1;
			}
			break;
		case 6:
			if (m_titleDetail.Get() != NULL) {
				m_titleDetail->SetNpTitleId(tok->data, tok->length);
				m_state = 5;
			}
			break;
		case 7:
			if (m_titleDetail.Get() != NULL) {
				m_titleDetail->SetNpTitleName(tok->data, tok->length);
				m_state = 5;
			}
			break;
		case 8:
			if (m_titleDetail.Get() != NULL) {
				m_titleDetail->SetNpTitleIconUrl(tok->data, tok->length);
				m_state = 5;
			}
			break;
		case 9:
			if (m_titleDetail.Get() != NULL) {
				m_titleDetail->SetNpCommunicationId(tok->data, tok->length);
				m_state = 5;
			}
			break;
		case 10:
			if (m_titleDetail.Get() != NULL) {
				m_titleDetail->SetContentId(tok->data, tok->length);
				m_state = 5;
			}
			break;
		default:
			break;
		}
		break;

	case JSON_TOK_ARR_END:
		if (m_state == 1)
			m_state = 0;
		break;

	case JSON_TOK_OBJ_BEGIN:
		switch (m_state) {
		case 1:
			m_session = new SiSessionSummary();
			break;
		case 5:
			m_titleDetail = new SiNpTitleDetail();
			break;
		default:
			break;
		}
		break;

	case JSON_TOK_OBJ_END:
		switch (m_state) {
		case 1:
		case 2:
		case 3:
		case 4:
			if (m_session.Get() != NULL) {
				SiCallbackEvent ev;
				InitEvent(&ev);
				ev.result = kErrStreamItem;
				ev.argA = m_session.Get();
				DispatchEvent(ev);
				m_session = NULL;
			}
			break;
		case 5:
			if (m_session.Get() != NULL)
				m_session->SetNpTitleDetail(m_titleDetail.Get());
			m_titleDetail = NULL;
			m_state = 1;
			break;
		default:
			break;
		}
		break;

	default:
		break;
	}
}

/* --- LastInvitationIdRequest --- */

LastInvitationIdRequest::LastInvitationIdRequest(const char *onlineId)
	: m_state(0)
	, m_dispatched(false)
{
	SetPathFmt("/v1/users/%s/invitations/lastReceivedInvitationId", onlineId);
}

LastInvitationIdRequest::~LastInvitationIdRequest()
{
}

SceInt32 LastInvitationIdRequest::ReceiveBody()
{
	SceInt32 ret = 0;
	char buf[0x4000];
	for (;;) {
		if (m_aborted)
			break;
		ret = Read(buf, sizeof(buf));
		if (ret <= 0)
			break;
		Feed(buf, ret, NULL);
	}

	SiCallbackEvent ev;
	InitEvent(&ev);
	if (m_invitationId.size() != 0) {
		ev.text = m_invitationId.c_str();
		ev.textLength = m_invitationId.size();
	} else {
		ev.result = kErrAlreadyInit;
	}
	DispatchEvent(ev);
	return ret < 0 ? ret : 0;
}

void LastInvitationIdRequest::OnJsonToken(const JsonToken *tok, void *ctx)
{
	(void)ctx;
	if (m_aborted)
		return;

	switch (tok->tokenKind) {
	case JSON_TOK_KEY:
		if (m_state == 0) {
			JsonKeyState keys[] = {
				{ "lastReceivedInvitationId", 1 },
			};
			MatchJsonKey(tok, &m_state, keys, 1);
		}
		break;
	case JSON_TOK_VALUE:
		if (m_state == 1) {
			m_invitationId.assign(tok->data, tok->length);
			m_state = 2;
		}
		break;
	default:
		break;
	}
}

/* --- SessionInfoRequest --- */

SessionInfoRequest::SessionInfoRequest(const char *sessionId, SceUInt32 fieldsMask)
	: m_state(0)
	, m_dispatched(false)
	, m_session(new SiSession())
{
	m_session->SetSessionId(sessionId, sce_paf_strlen(sessionId));

	paf::string fields;
	FieldMaskEntry entries[] = {
		{ 0x0008, "members" },
		{ 0x0002, "npTitleDetail" },
		{ 0x4000, "sessionLockFlag" },
	};
	BuildFieldsQuery(entries, 3, fieldsMask, fields);
	SetPathFmt("/v1/sessions/%s?fields=%s&npLanguage=%s"
		   "&psVitaTitleIcon=circled&titleIconSize=s",
		   sessionId, fields.c_str(), GetNpSystemLanguage());
}

SessionInfoRequest::~SessionInfoRequest()
{
}

SceInt32 SessionInfoRequest::ReceiveBody()
{
	SceInt32 ret = 0;
	char buf[0x4000];
	for (;;) {
		if (m_aborted)
			break;
		ret = Read(buf, sizeof(buf));
		if (ret <= 0)
			break;
		Feed(buf, ret, NULL);
	}

	if (!m_dispatched) {
		SiCallbackEvent ev;
		InitEvent(&ev);
		if (ret >= 0)
			ret = m_aborted ? kErrCanceled : kErrAlreadyInit;
		return ret;
	}
	return 0;
}

void SessionInfoRequest::OnJsonToken(const JsonToken *tok, void *ctx)
{
	(void)ctx;
	if (m_aborted)
		return;

	switch (tok->tokenKind) {
	case JSON_TOK_KEY:
		if (tok->valueKind == JSON_VAL_STRING) {
			switch (m_state) {
			case 10: {
				JsonKeyState keys[] = {
					{ "npTitleId", 11 },
					{ "npTitleName", 12 },
					{ "npTitleIconUrl", 13 },
					{ "npCommunicationId", 14 },
					{ "contentId", 15 },
				};
				MatchJsonKey(tok, &m_state, keys, 5);
				break;
			}
			case 16: {
				JsonKeyState keys[] = {
					{ "onlineId", 17 },
					{ "platform", 18 },
				};
				MatchJsonKey(tok, &m_state, keys, 2);
				break;
			}
			case 0: {
				JsonKeyState keys[] = {
					{ "npTitleType", 1 },
					{ "sessionType", 2 },
					{ "sessionPrivacy", 3 },
					{ "sessionMaxUser", 4 },
					{ "sessionName", 5 },
					{ "sessionStatus", 6 },
					{ "sessionCreateTimestamp", 7 },
					{ "sessionCreator", 8 },
					{ "availablePlatforms", 9 },
					{ "npTitleDetail", 10 },
					{ "members", 16 },
					{ "sessionLockFlag", 19 },
				};
				MatchJsonKey(tok, &m_state, keys, 12);
				break;
			}
			default:
				break;
			}
		}
		break;

	case JSON_TOK_VALUE:
		switch (m_state) {
		case 1:
			if (m_session.Get() != NULL) {
				m_session->SetNpTitleType(tok->data, tok->length);
				m_state = 0;
			}
			break;
		case 2:
			if (m_session.Get() != NULL) {
				m_session->SetSessionTypeString(tok->data, tok->length);
				m_state = 0;
			}
			break;
		case 3:
			if (m_session.Get() != NULL) {
				m_session->SetSessionPrivacyString(tok->data, tok->length);
				m_state = 0;
			}
			break;
		case 4:
			if (m_session.Get() != NULL) {
				m_session->SetSessionMaxUserString(tok->data, tok->length);
				m_state = 0;
			}
			break;
		case 5:
			if (m_session.Get() != NULL) {
				m_session->SetSessionNameUtf8(tok->data);
				m_state = 0;
			}
			break;
		case 6:
			if (m_session.Get() != NULL) {
				m_session->SetSessionStatusUtf8(tok->data);
				m_state = 0;
			}
			break;
		case 7:
			if (m_session.Get() != NULL) {
				m_session->SetSessionCreateTimeMs(tok->data, tok->length);
				m_state = 0;
			}
			break;
		case 8:
			if (m_session.Get() != NULL) {
				m_session->SetCreatorOnlineId(tok->data, tok->length);
				m_state = 0;
			}
			break;
		case 9:
			if (m_session.Get() != NULL)
				m_session->AddAvailablePlatform(tok->data, tok->length);
			break;
		case 19:
			if (m_session.Get() != NULL) {
				m_session->SetSessionLockFlagString(tok->data, tok->length);
				m_state = 0;
			}
			break;
		case 11:
			if (m_titleDetail.Get() != NULL) {
				m_titleDetail->SetNpTitleId(tok->data, tok->length);
				m_state = 10;
			}
			break;
		case 12:
			if (m_titleDetail.Get() != NULL) {
				m_titleDetail->SetNpTitleName(tok->data, tok->length);
				m_state = 10;
			}
			break;
		case 13:
			if (m_titleDetail.Get() != NULL) {
				m_titleDetail->SetNpTitleIconUrl(tok->data, tok->length);
				m_state = 10;
			}
			break;
		case 14:
			if (m_titleDetail.Get() != NULL) {
				m_titleDetail->SetNpCommunicationId(tok->data, tok->length);
				m_state = 10;
			}
			break;
		case 15:
			if (m_titleDetail.Get() != NULL) {
				m_titleDetail->SetContentId(tok->data, tok->length);
				m_state = 10;
			}
			break;
		case 17:
			if (m_member.Get() != NULL) {
				m_member->SetOnlineId(tok->data, tok->length);
				m_state = 16;
			}
			break;
		case 18:
			if (m_member.Get() != NULL) {
				m_member->SetPlatformString(tok->data, tok->length);
				m_state = 16;
			}
			break;
		default:
			break;
		}
		break;

	case JSON_TOK_ARR_END:
		switch (m_state) {
		case 9:
			m_state = 0;
			break;
		case 16:
			m_state = 0;
			break;
		default:
			break;
		}
		break;

	case JSON_TOK_OBJ_BEGIN:
		switch (m_state) {
		case 10:
			m_titleDetail = new SiNpTitleDetail();
			break;
		case 16:
			m_member = new SiMember();
			break;
		default:
			break;
		}
		break;

	case JSON_TOK_OBJ_END:
		switch (m_state) {
		case 0: {
			SiCallbackEvent ev;
			InitEvent(&ev);
			ev.argA = m_session.Get();
			DispatchEvent(ev);
			m_dispatched = true;
			m_session = NULL;
			break;
		}
		case 16:
			if (m_session.Get() != NULL)
				m_session->AddMember(m_member.Get());
			m_member = NULL;
			break;
		case 10:
			if (m_session.Get() != NULL)
				m_session->SetNpTitleDetail(m_titleDetail.Get());
			m_titleDetail = NULL;
			m_state = 0;
			break;
		default:
			break;
		}
		break;

	default:
		break;
	}
}

/* --- JoinSessionRequest --- */

JoinSessionRequest::JoinSessionRequest(const char *sessionId)
{
	SetPathFmt("/v1/sessions/%s/members", sessionId);
}

JoinSessionRequest::~JoinSessionRequest()
{
}

/* --- LeaveSessionRequest --- */

LeaveSessionRequest::LeaveSessionRequest(const char *sessionId, const char *onlineId)
{
	SetPathFmt("/v1/sessions/%s/members/%s", sessionId, onlineId);
}

LeaveSessionRequest::~LeaveSessionRequest()
{
}

/* --- SendInvitationRequest --- */

SendInvitationRequest::SendInvitationRequest(const paf::string &onlineId, const char *sessionId,
					     const ISiSendInvitationParam *param, bool forward)
	: m_contentLength(0)
	, m_param(param)
	, m_onlineId(onlineId)
	, m_forward(forward)
{
	paf::string path;
	msg_api::AssignFormat(path, "/v1/sessions/%s/invitations", sessionId);
	if (m_forward == true)
		path += "?forward=true";
	SetPathFmt("%s", path.c_str());
	GenerateMultipartBoundary(m_boundary);
	msg_api::AssignFormat(m_contentType, "multipart/mixed; boundary=\"%s\"", m_boundary.c_str());
}

SendInvitationRequest::~SendInvitationRequest()
{
}

SceInt32 SendInvitationRequest::EncodeBody(SceSize *totalBytes, char **scratch, SceSize *cap,
					   SiIoStream *stream, const char *boundary,
					   const ISiSendInvitationParam *param, SceSize chunkHint,
					   const char *onlineId, bool forward)
{
	SceInt32 ret;

	if (stream == NULL)
		return kErrOutOfMemory;

	SI_WRITE("--%s\r\n", boundary);
	SI_WRITE("Content-Type: application/json; charset=utf-8\r\n");
	SI_WRITE("Content-Description: invitation-request\r\n");
	SI_WRITE("\r\n");
	SI_WRITE("{");

	SceSize recipientCount = param->GetRecipientCount();
	if (recipientCount == 0)
		return kErrInvalidArg;
	SI_WRITE("\"to\":[");
	for (SceSize i = 0; i < recipientCount; ++i) {
		const char *recipient = param->GetRecipient(i);
		if (recipient == NULL || sce_paf_strlen(recipient) > SCE_NP_ONLINEID_MAX_LENGTH)
			return kErrInvalidArg;
		SI_WRITE("\"%s\"%s", recipient, i == recipientCount - 1 ? "" : ",");
	}
	SI_WRITE("]");

	const char *message = param->GetMessage();
	if (message != NULL) {
		if (CountUtf8Chars(message, sce_paf_strlen(message)) > 512u)
			return kErrTooLarge;
		SI_WRITE(",\"message\":\"");
		SI_WRITE_ESCAPED(message);
		SI_WRITE("\"");
	}

	if (forward == true) {
		SceInt32 authParam[2];
		SceNpOnlineId self;
		char token[0x410];
		sce_paf_memset(authParam, 0, sizeof(authParam));
		sce_paf_memset(&self, 0, sizeof(self));
		sce_paf_strncpy(self.data, onlineId, SCE_NP_ONLINEID_MAX_LENGTH);
		sce_paf_memset(token, 0, sizeof(token));
		SceInt32 handle = SceNpCommonPs4_639086A3(authParam);
		if (handle < 0)
			return handle;
		ret = SceNpCommonPs4_13798894(handle, self.data, token, 0);
		if (ret < 0) {
			SceNpCommonPs4_530CAFDA(handle);
			return ret;
		}
		SceNpCommonPs4_530CAFDA(handle);
		if (sce_paf_strlen(token) != 0)
			SI_WRITE(",\"token\":\"%s\"", token);
	}
	SI_WRITE("}");
	SI_WRITE("\r\n");

	const DataSource *data = param->GetInvitationData();
	if (data != NULL) {
		WriteMultipartBinaryPart(totalBytes, scratch, cap, stream, data, chunkHint, boundary,
					 "application/octet-stream", "invitation-data", NULL);
	}

	SI_WRITE("--%s--", boundary);
	SI_WRITE("\r\n", boundary);
	return 0;
}

SceInt32 SendInvitationRequest::Prepare()
{
	char *scratch = NULL;
	SceSize cap = 0;
	NullIoStream nullStream;
	return EncodeBody(&m_contentLength, &scratch, &cap, &nullStream, m_boundary.c_str(), m_param, 0,
			  m_onlineId.c_str(), m_forward);
}

SceSize SendInvitationRequest::GetContentLength() const
{
	return m_contentLength;
}

const char *SendInvitationRequest::GetContentType() const
{
	return m_contentType.c_str();
}

SceInt32 SendInvitationRequest::SendBody()
{
	SceSize cap = 0x1000;
	char *scratch = static_cast<char *>(sce_paf_malloc(0x1000));

	if ((GetFlags() & SI_REQ_FLAG_PROGRESS) != 0) {
		SiCallbackEvent ev;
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
	if (ret == 0 && (GetFlags() & SI_REQ_FLAG_PROGRESS) != 0) {
		int status = 0;
		GetHttpStatus(&status);
		if (status == 200 || status == 204) {
			SiCallbackEvent ev;
			InitEvent(&ev);
			ev.result = kErrStreamItem;
			ev.progress = 100;
			DispatchEvent(ev);
		}
	}
	return ret;
}

/* --- BinaryUploadRequest --- */

BinaryUploadRequest::BinaryUploadRequest(const char *path, SceInt32 kind, const DataSource *src,
					 const char *contentType)
	: m_src(*src)
	, m_contentType(contentType)
{
	(void)kind;		/* Sony's constructor leaves m_kind unset */
	switch (m_src.type) {
	case DATA_SOURCE_MEMORY:
		m_contentLength = m_src.size;
		break;
	case DATA_SOURCE_FILE:
		msg_api::FileExists(paf::string(static_cast<const char *>(m_src.ptr)), &m_contentLength);
		break;
	default:
		break;
	}
	SetPathFmt(path);
}

BinaryUploadRequest::~BinaryUploadRequest()
{
}

SceInt32 BinaryUploadRequest::SendBody()
{
	switch (m_src.type) {
	case DATA_SOURCE_MEMORY:
		return Write(m_src.ptr, m_src.size);
	case DATA_SOURCE_FILE: {
		msg_api::FileStream file;
		char buf[0x1000];
		if (!file.Open(static_cast<const char *>(m_src.ptr), msg_api::FileStream::OPEN_READ))
			return kErrIoFailed;
		for (;;) {
			SceInt32 size = file.Read(buf, sizeof(buf));
			if (size == 0)
				break;
			if (size < 0)
				return kErrIoFailed;
			SceInt32 ret = Write(buf, size);
			if (ret < 0)
				return ret;
		}
		return 0;
	}
	default:
		return kErrInvalidArg;
	}
}

/* --- UpdateInvitationFlagRequest --- */

UpdateInvitationFlagRequest::UpdateInvitationFlagRequest(const char *onlineId,
							 const char *invitationId,
							 SceUInt32 flagMask)
{
	SetPathFmt("/v1/users/%s/invitations/%s", onlineId, invitationId);
	if ((flagMask & 1) != 0)
		m_body.append(msg_api::FormatString("{\"seenFlag\":true"));
	if ((flagMask & 2) != 0)
		m_body.append(msg_api::FormatString("%c\"usedFlag\":true",
						  m_body.size() == 0 ? '{' : ','));
	m_body.append(1, '}');
}

UpdateInvitationFlagRequest::~UpdateInvitationFlagRequest()
{
}

SceSize UpdateInvitationFlagRequest::GetContentLength() const
{
	return m_body.size();
}

const char *UpdateInvitationFlagRequest::GetContentType() const
{
	return "application/json; charset=utf-8";
}

SceInt32 UpdateInvitationFlagRequest::SendBody()
{
	return Write(m_body.c_str(), m_body.size());
}

/* --- UpdateSessionRequest --- */

UpdateSessionRequest::UpdateSessionRequest(const char *sessionId, const ISiUpdateSessionParam *param)
	: m_contentLength(0)
	, m_param(param)
{
	SetPathFmt("/v1/sessions/%s", sessionId);
}

UpdateSessionRequest::~UpdateSessionRequest()
{
}

SceInt32 UpdateSessionRequest::EncodeBody(SceSize *totalBytes, char **scratch, SceSize *cap,
					  SiIoStream *stream, const ISiUpdateSessionParam *param)
{
	SceInt32 ret;
	bool needComma = false;

	if (stream == NULL)
		return kErrOutOfMemory;

	SI_WRITE("{");

	if (param->GetSessionName() != NULL) {
		const char *name = param->GetSessionName();
		if (CountUtf8Chars(name, name != NULL ? sce_paf_strlen(name) : 0) > 64u)
			return kErrTooLarge;
		SI_WRITE("\"sessionName\":\"");
		SI_WRITE_ESCAPED(name);
		SI_WRITE("\"");
		needComma = true;
	}

	SceSize nameCount = param->GetLocalizedSessionNameCount();
	if (nameCount != 0) {
		if (needComma)
			SI_WRITE(",");
		SI_WRITE("\"localizedSessionNames\":[");
		for (SceSize i = 0; i < nameCount; ++i) {
			const char *name = param->GetLocalizedSessionName(i);
			if (CountUtf8Chars(name, name != NULL ? sce_paf_strlen(name) : 0) > 64u)
				return kErrTooLarge;
			SI_WRITE("{\"npLanguage\":\"%s\",\"sessionName\":\"",
				 GetNpLanguageString(param->GetLocalizedSessionNameLang(i)));
			SI_WRITE_ESCAPED(name);
			SI_WRITE("\"}%s", i == nameCount - 1 ? "" : ",");
		}
		SI_WRITE("]");
		needComma = true;
	}

	if (param->GetSessionStatus() != NULL) {
		if (needComma)
			SI_WRITE(",");
		const char *status = param->GetSessionStatus();
		if (CountUtf8Chars(status, status != NULL ? sce_paf_strlen(status) : 0) > 128u)
			return kErrTooLarge;
		SI_WRITE("\"sessionStatus\":\"");
		SI_WRITE_ESCAPED(status);
		SI_WRITE("\"");
		needComma = true;
	}

	SceSize statusCount = param->GetLocalizedSessionStatusCount();
	if (statusCount != 0) {
		if (needComma)
			SI_WRITE(",");
		SI_WRITE("\"localizedSessionStatus\":[");
		for (SceSize i = 0; i < statusCount; ++i) {
			const char *status = param->GetLocalizedSessionStatus(i);
			if (CountUtf8Chars(status, status != NULL ? sce_paf_strlen(status) : 0) > 128u)
				return kErrTooLarge;
			SI_WRITE("{\"npLanguage\":\"%s\",\"sessionStatus\":\"",
				 GetNpLanguageString(param->GetLocalizedSessionStatusLang(i)));
			SI_WRITE_ESCAPED(status);
			SI_WRITE("\"}%s", i == statusCount - 1 ? "" : ",");
		}
		SI_WRITE("]");
	}

	if (param->GetSessionLockFlag() != 0) {
		if (needComma)
			SI_WRITE(",");
		SI_WRITE("\"sessionStatus\":\"%d\"", param->GetSessionLockFlag());
	}
	SI_WRITE("}");
	return 0;
}

SceInt32 UpdateSessionRequest::Prepare()
{
	char *scratch = NULL;
	SceSize cap = 0;
	NullIoStream nullStream;
	return EncodeBody(&m_contentLength, &scratch, &cap, &nullStream, m_param);
}

SceSize UpdateSessionRequest::GetContentLength() const
{
	return m_contentLength;
}

const char *UpdateSessionRequest::GetContentType() const
{
	return "application/json";
}

SceInt32 UpdateSessionRequest::SendBody()
{
	SceSize cap = 0x1000;
	char *scratch = static_cast<char *>(sce_paf_malloc(0x1000));
	if (scratch == NULL)
		return kErrOutOfMemory;
	SceInt32 ret = EncodeBody(&m_contentLength, &scratch, &cap, this, m_param);
	sce_paf_free(scratch);
	return ret;
}

} /* namespace si_core */
