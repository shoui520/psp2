/*
 * SceNpGameCustomDataDlgImpl (vs0:sys/external/libcdlg_game_custom_data_impl.suprx):
 * the WebAPI requests of the game custom data core and its push event.
 */
#ifndef GCD_IMPL_GCD_REQUEST_H
#define GCD_IMPL_GCD_REQUEST_H

#include "gcd_core_base.h"

namespace gcd_core {

struct PushUserInfo {
	char onlineId[20];
	SceInt32 platformType;
};

class GcdPushEventBase {
public:
	virtual ~GcdPushEventBase() {}
	virtual const char *GetFromOnlineId() const = 0;
	virtual SceInt32 GetFromPlatform() const = 0;
	virtual const char *GetToOnlineId() const = 0;
	virtual SceInt32 GetToPlatform() const = 0;
};

class GcdPushEvent : public GcdPushEventBase {
public:
	GcdPushEvent(const char *service, const PushUserInfo *fromUser, const PushUserInfo *toUser);
	virtual ~GcdPushEvent();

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

/* DELETE /v1/users/%s/gameCustomData/items/%s */
class DeleteRequest : public GcdRequestBase {
public:
	DeleteRequest(const char *onlineId, const char *itemId);
	virtual ~DeleteRequest();
	virtual SceInt32 GetKind() const { return GCD_REQ_DELETE; }
	virtual SceNpWebApiHttpMethod GetMethod() const { return SCE_NP_WEBAPI_HTTP_METHOD_DELETE; }
};

/* GET of an item's data or image */
class BinaryDownloadRequest : public GcdRequestBase {
public:
	BinaryDownloadRequest(const char *path, SceInt32 kind, const DataSource *dest);
	virtual ~BinaryDownloadRequest();
	virtual SceInt32 GetKind() const { return m_kind; }
	virtual SceInt32 ReceiveBody();

private:
	DataSource m_dest;
	SceInt32 m_kind;
};

/* GET /v1/users/%s/gameCustomData/items/%s/message */
class DetailRequest : public GcdRequestBase, public StreamingJsonParser {
public:
	DetailRequest(const char *onlineId, const char *itemId, SceUInt32 fieldsMask);
	virtual ~DetailRequest();
	virtual SceInt32 GetKind() const { return GCD_REQ_DETAIL; }
	virtual SceInt32 ReceiveBody();
	virtual void OnJsonToken(const JsonToken *tok, void *ctx);

private:
	SceInt32 m_state;
	bool m_dispatched;
	IntrusivePtr<GcdItem> m_item;
	IntrusivePtr<GcdGameDataDetail> m_gameData;
	IntrusivePtr<GcdNpTitleDetail> m_titleDetail;
	IntrusivePtr<GcdAttachmentDetail> m_attachDetail;
};

/* GET /v1/users/%s/gameCustomData/items */
class ListRequest : public GcdRequestBase, public StreamingJsonParser {
public:
	ListRequest(const char *onlineId, SceInt32 limit, SceInt32 offset, SceUInt32 fieldsMask);
	virtual ~ListRequest();
	virtual SceInt32 GetKind() const { return GCD_REQ_LIST; }
	virtual SceInt32 ReceiveBody();
	virtual void OnJsonToken(const JsonToken *tok, void *ctx);

private:
	SceInt32 m_state;
	IntrusivePtr<GcdItem> m_item;
	IntrusivePtr<GcdGameDataDetail> m_gameData;
	IntrusivePtr<GcdNpTitleDetail> m_titleDetail;
	IntrusivePtr<GcdAttachmentDetail> m_attachDetail;
};

/* POST /v1/gameCustomData/items */
class SendRequest : public GcdRequestBase {
public:
	SendRequest(const paf::string &onlineId, const IGcdSendParam *param, bool forward);
	virtual ~SendRequest();

	virtual SceInt32 Prepare();
	virtual SceInt32 GetKind() const { return GCD_REQ_SEND; }
	virtual SceNpWebApiHttpMethod GetMethod() const { return SCE_NP_WEBAPI_HTTP_METHOD_POST; }
	virtual SceSize GetContentLength() const;
	virtual const char *GetContentType() const;
	virtual SceInt32 SendBody();

private:
	static SceInt32 EncodeBody(SceSize *totalBytes, char **scratch, SceSize *cap,
				   GcdIoStream *stream, const char *boundary, const IGcdSendParam *param,
				   SceSize chunkHint, const char *onlineId, bool forward);

	paf::string m_boundary;
	paf::string m_contentType;
	SceSize m_contentLength;
	const IGcdSendParam *m_param;
	paf::string m_onlineId;
	bool m_forward;
};

/* PUT /v1/users/%s/gameCustomData/items/%s */
class UpdateFlagRequest : public GcdRequestBase {
public:
	UpdateFlagRequest(const char *onlineId, const char *itemId, SceInt32 flagKind);
	virtual ~UpdateFlagRequest();
	virtual SceInt32 GetKind() const { return GCD_REQ_UPDATE; }
	virtual SceNpWebApiHttpMethod GetMethod() const { return SCE_NP_WEBAPI_HTTP_METHOD_PUT; }
	virtual SceSize GetContentLength() const;
	virtual const char *GetContentType() const;
	virtual SceInt32 SendBody();

private:
	paf::string m_body;
};

} /* namespace gcd_core */

#endif /* GCD_IMPL_GCD_REQUEST_H */
