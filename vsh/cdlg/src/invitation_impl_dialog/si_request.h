/*
 * SceInvitationDlgImplPlugin (vs0:sys/external/libcdlg_invitation_impl.suprx):
 * the WebAPI requests of the session invitation core and its push events.
 */
#ifndef INVITATION_IMPL_SI_REQUEST_H
#define INVITATION_IMPL_SI_REQUEST_H

#include "si_core_base.h"

namespace si_core {

struct PushUserInfo {
	char onlineId[20];
	SceInt32 platformType;
};

class ISiInvitationPushEvent {
public:
	virtual ~ISiInvitationPushEvent() {}
	virtual const char *GetFromOnlineId() const = 0;
	virtual SceInt32 GetFromPlatform() const = 0;
	virtual const char *GetToOnlineId() const = 0;
	virtual SceInt32 GetToPlatform() const = 0;
};

class SiInvitationPushEvent : public ISiInvitationPushEvent {
public:
	SiInvitationPushEvent(const PushUserInfo *fromUser, const PushUserInfo *toUser);
	virtual ~SiInvitationPushEvent();

	virtual const char *GetFromOnlineId() const { return m_fromOnlineId.c_str(); }
	virtual SceInt32 GetFromPlatform() const { return m_fromPlatform; }
	virtual const char *GetToOnlineId() const { return m_toOnlineId.c_str(); }
	virtual SceInt32 GetToPlatform() const { return m_toPlatform; }

private:
	paf::string m_fromOnlineId;
	SceInt32 m_fromPlatform;
	paf::string m_toOnlineId;
	SceInt32 m_toPlatform;
};

class SiPushEventBase {
public:
	virtual ~SiPushEventBase() {}
	virtual SceInt32 GetServiceType() const = 0;
	virtual const char *GetSessionId() const = 0;
	virtual SceUInt64 GetDate() const = 0;
	virtual const char *GetFromOnlineId() const = 0;
	virtual SceInt32 GetFromPlatform() const = 0;
	virtual const char *GetToOnlineId() const = 0;
	virtual SceInt32 GetToPlatform() const = 0;
};

class SiPushEvent : public SiPushEventBase, public StreamingJsonParser {
public:
	SiPushEvent(const char *service, const PushUserInfo *fromUser, const PushUserInfo *toUser,
		    const char *jsonBody, SceSize jsonLen);
	virtual ~SiPushEvent();

	virtual SceInt32 GetServiceType() const { return m_serviceType; }
	virtual const char *GetSessionId() const { return m_sessionId.c_str(); }
	virtual SceUInt64 GetDate() const { return m_date; }
	virtual const char *GetFromOnlineId() const { return m_fromOnlineId.c_str(); }
	virtual SceInt32 GetFromPlatform() const { return m_fromPlatform; }
	virtual const char *GetToOnlineId() const { return m_toOnlineId.c_str(); }
	virtual SceInt32 GetToPlatform() const { return m_toPlatform; }

	virtual void OnJsonToken(const JsonToken *tok, void *ctx);

private:
	SceInt32 m_state;
	SceInt32 m_serviceType;
	paf::string m_sessionId;
	SceUInt64 m_date;
	paf::string m_fromOnlineId;
	SceInt32 m_fromPlatform;
	paf::string m_toOnlineId;
	SceInt32 m_toPlatform;
};

/* POST /v1/sessions */
class CreateSessionRequest : public SiRequestBase, public StreamingJsonParser {
public:
	explicit CreateSessionRequest(const ISiCreateSessionParam *param);
	virtual ~CreateSessionRequest();

	virtual SceInt32 Prepare();
	virtual SceInt32 GetKind() const { return SI_REQ_CREATE_SESSION; }
	virtual SceNpWebApiHttpMethod GetMethod() const { return SCE_NP_WEBAPI_HTTP_METHOD_POST; }
	virtual SceSize GetContentLength() const;
	virtual const char *GetContentType() const;
	virtual SceInt32 SendBody();
	virtual SceInt32 ReceiveBody();
	virtual void OnJsonToken(const JsonToken *tok, void *ctx);

private:
	static SceInt32 EncodeBody(SceSize *totalBytes, char **scratch, SceSize *cap,
				   SiIoStream *stream, const char *boundary,
				   const ISiCreateSessionParam *param, SceSize chunkHint);

	SceInt32 m_state;
	bool m_dispatched;
	paf::string m_boundary;
	paf::string m_contentType;
	SceSize m_contentLength;
	const ISiCreateSessionParam *m_param;
};

/* DELETE /v1/users/%s/invitations/%s */
class DeleteInvitationRequest : public SiRequestBase {
public:
	DeleteInvitationRequest(const char *onlineId, const char *invitationId);
	virtual ~DeleteInvitationRequest();
	virtual SceInt32 GetKind() const { return SI_REQ_DELETE_INVITATION; }
	virtual SceNpWebApiHttpMethod GetMethod() const { return SCE_NP_WEBAPI_HTTP_METHOD_DELETE; }
};

/* DELETE /v1/sessions/%s */
class DeleteSessionRequest : public SiRequestBase {
public:
	explicit DeleteSessionRequest(const char *sessionId);
	virtual ~DeleteSessionRequest();
	virtual SceInt32 GetKind() const { return SI_REQ_DELETE_SESSION; }
	virtual SceNpWebApiHttpMethod GetMethod() const { return SCE_NP_WEBAPI_HTTP_METHOD_DELETE; }
};

/* GET of a session or invitation attachment */
class BinaryDownloadRequest : public SiRequestBase {
public:
	BinaryDownloadRequest(const char *path, SceInt32 kind, const DataSource *dest);
	virtual ~BinaryDownloadRequest();
	virtual SceInt32 GetKind() const { return m_kind; }
	virtual SceInt32 ReceiveBody();

private:
	DataSource m_dest;
	SceInt32 m_kind;
};

/* GET /v1/users/%s/invitations/%s */
class InvitationDetailRequest : public SiRequestBase, public StreamingJsonParser {
public:
	InvitationDetailRequest(const char *onlineId, const char *invitationId, SceUInt32 fieldsMask);
	virtual ~InvitationDetailRequest();
	virtual SceInt32 GetKind() const { return SI_REQ_INVITATION_DETAIL; }
	virtual SceInt32 ReceiveBody();
	virtual void OnJsonToken(const JsonToken *tok, void *ctx);

private:
	SceInt32 m_state;
	bool m_dispatched;
	IntrusivePtr<SiInvitation> m_invitation;
	IntrusivePtr<SiNpTitleDetail> m_titleDetail;
	IntrusivePtr<SiSession> m_session;
	IntrusivePtr<SiMember> m_member;
};

/* GET /v1/users/%s/invitations */
class InvitationListRequest : public SiRequestBase, public StreamingJsonParser {
public:
	InvitationListRequest(const char *onlineId, SceUInt32 fieldsMask, SceUInt64 sinceUpdateTick,
			      SceInt32 seenFilter);
	virtual ~InvitationListRequest();
	virtual SceInt32 GetKind() const { return SI_REQ_INVITATION_LIST; }
	virtual SceInt32 ReceiveBody();
	virtual void OnJsonToken(const JsonToken *tok, void *ctx);

private:
	SceInt32 m_state;
	IntrusivePtr<SiInvitation> m_invitation;
	IntrusivePtr<SiNpTitleDetail> m_titleDetail;
};

/* GET /v1/users/%s/sessions */
class SessionListRequest : public SiRequestBase, public StreamingJsonParser {
public:
	SessionListRequest(const char *onlineId, SceUInt32 fieldsMask);
	virtual ~SessionListRequest();
	virtual SceInt32 GetKind() const { return SI_REQ_SESSION_LIST; }
	virtual SceInt32 ReceiveBody();
	virtual void OnJsonToken(const JsonToken *tok, void *ctx);

private:
	SceInt32 m_state;
	IntrusivePtr<SiSessionSummary> m_session;
	IntrusivePtr<SiNpTitleDetail> m_titleDetail;
};

/* GET /v1/users/%s/invitations/lastReceivedInvitationId */
class LastInvitationIdRequest : public SiRequestBase, public StreamingJsonParser {
public:
	explicit LastInvitationIdRequest(const char *onlineId);
	virtual ~LastInvitationIdRequest();
	virtual SceInt32 GetKind() const { return SI_REQ_LAST_INVITATION_ID; }
	virtual SceInt32 ReceiveBody();
	virtual void OnJsonToken(const JsonToken *tok, void *ctx);

private:
	SceInt32 m_state;
	bool m_dispatched;
	paf::string m_invitationId;
};

/* GET /v1/sessions/%s */
class SessionInfoRequest : public SiRequestBase, public StreamingJsonParser {
public:
	SessionInfoRequest(const char *sessionId, SceUInt32 fieldsMask);
	virtual ~SessionInfoRequest();
	virtual SceInt32 GetKind() const { return SI_REQ_SESSION_INFO; }
	virtual SceInt32 ReceiveBody();
	virtual void OnJsonToken(const JsonToken *tok, void *ctx);

private:
	SceInt32 m_state;
	bool m_dispatched;
	IntrusivePtr<SiSession> m_session;
	IntrusivePtr<SiNpTitleDetail> m_titleDetail;
	IntrusivePtr<SiMember> m_member;
};

/* POST /v1/sessions/%s/members */
class JoinSessionRequest : public SiRequestBase {
public:
	explicit JoinSessionRequest(const char *sessionId);
	virtual ~JoinSessionRequest();
	virtual SceInt32 GetKind() const { return SI_REQ_JOIN_SESSION; }
	virtual SceNpWebApiHttpMethod GetMethod() const { return SCE_NP_WEBAPI_HTTP_METHOD_POST; }
};

/* DELETE /v1/sessions/%s/members/%s */
class LeaveSessionRequest : public SiRequestBase {
public:
	LeaveSessionRequest(const char *sessionId, const char *onlineId);
	virtual ~LeaveSessionRequest();
	virtual SceInt32 GetKind() const { return SI_REQ_LEAVE_SESSION; }
	virtual SceNpWebApiHttpMethod GetMethod() const { return SCE_NP_WEBAPI_HTTP_METHOD_DELETE; }
};

/* POST /v1/sessions/%s/invitations */
class SendInvitationRequest : public SiRequestBase {
public:
	SendInvitationRequest(const paf::string &onlineId, const char *sessionId,
			      const ISiSendInvitationParam *param, bool forward);
	virtual ~SendInvitationRequest();

	virtual SceInt32 Prepare();
	virtual SceInt32 GetKind() const { return SI_REQ_SEND_INVITATION; }
	virtual SceNpWebApiHttpMethod GetMethod() const { return SCE_NP_WEBAPI_HTTP_METHOD_POST; }
	virtual SceSize GetContentLength() const;
	virtual const char *GetContentType() const;
	virtual SceInt32 SendBody();

private:
	static SceInt32 EncodeBody(SceSize *totalBytes, char **scratch, SceSize *cap,
				   SiIoStream *stream, const char *boundary,
				   const ISiSendInvitationParam *param, SceSize chunkHint,
				   const char *onlineId, bool forward);

	paf::string m_boundary;
	paf::string m_contentType;
	SceSize m_contentLength;
	const ISiSendInvitationParam *m_param;
	paf::string m_onlineId;
	bool m_forward;
};

/* PUT of a session attachment */
class BinaryUploadRequest : public SiRequestBase {
public:
	BinaryUploadRequest(const char *path, SceInt32 kind, const DataSource *src,
			    const char *contentType);
	virtual ~BinaryUploadRequest();
	virtual SceInt32 GetKind() const { return m_kind; }
	virtual SceNpWebApiHttpMethod GetMethod() const { return SCE_NP_WEBAPI_HTTP_METHOD_PUT; }
	virtual SceSize GetContentLength() const { return m_contentLength; }
	virtual const char *GetContentType() const { return m_contentType; }
	virtual SceInt32 SendBody();

private:
	DataSource m_src;
	const char *m_contentType;
	SceSize m_contentLength;
	SceInt32 m_kind;
};

/* PUT /v1/users/%s/invitations/%s */
class UpdateInvitationFlagRequest : public SiRequestBase {
public:
	UpdateInvitationFlagRequest(const char *onlineId, const char *invitationId, SceUInt32 flagMask);
	virtual ~UpdateInvitationFlagRequest();
	virtual SceInt32 GetKind() const { return SI_REQ_UPDATE_INVITATION; }
	virtual SceNpWebApiHttpMethod GetMethod() const { return SCE_NP_WEBAPI_HTTP_METHOD_PUT; }
	virtual SceSize GetContentLength() const;
	virtual const char *GetContentType() const;
	virtual SceInt32 SendBody();

private:
	paf::string m_body;
};

/* PUT /v1/sessions/%s */
class UpdateSessionRequest : public SiRequestBase {
public:
	UpdateSessionRequest(const char *sessionId, const ISiUpdateSessionParam *param);
	virtual ~UpdateSessionRequest();

	virtual SceInt32 Prepare();
	virtual SceInt32 GetKind() const { return SI_REQ_UPDATE_SESSION; }
	virtual SceNpWebApiHttpMethod GetMethod() const { return SCE_NP_WEBAPI_HTTP_METHOD_PUT; }
	virtual SceSize GetContentLength() const;
	virtual const char *GetContentType() const;
	virtual SceInt32 SendBody();

private:
	static SceInt32 EncodeBody(SceSize *totalBytes, char **scratch, SceSize *cap,
				   SiIoStream *stream, const ISiUpdateSessionParam *param);

	SceSize m_contentLength;
	const ISiUpdateSessionParam *m_param;
};

} /* namespace si_core */

#endif /* INVITATION_IMPL_SI_REQUEST_H */
