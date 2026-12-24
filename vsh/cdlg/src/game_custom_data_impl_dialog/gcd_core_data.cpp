/*
 * SceNpGameCustomDataDlgImpl (vs0:sys/external/libcdlg_game_custom_data_impl.suprx):
 * the items and the push event the core reports.
 */
#include <stddef.h>
#include <scetypes.h>
#include <std/stdlib.h>
#include <std/string.h>
#include "gcd_request.h"

namespace gcd_core {

GcdPushEvent::GcdPushEvent(const char *service, const PushUserInfo *fromUser, const PushUserInfo *toUser)
	: m_fromPlatform(PLATFORM_NONE)
	, m_toPlatform(PLATFORM_NONE)
{
	(void)service;
	if (fromUser != NULL) {
		m_fromOnlineId.assign(fromUser->onlineId, sce_paf_strlen(fromUser->onlineId));
		m_fromPlatform = MapPushPlatformType(fromUser->platformType);
	}
	if (toUser != NULL) {
		m_toOnlineId.assign(toUser->onlineId, sce_paf_strlen(toUser->onlineId));
		m_toPlatform = MapPushPlatformType(toUser->platformType);
	}
}

GcdPushEvent::~GcdPushEvent()
{
}

/* --- Data models --- */

GcdGameDataDetail::GcdGameDataDetail()
	: m_expiredDateTick(0),
	  m_platformMask(0)
{
}

GcdGameDataDetail::~GcdGameDataDetail()
{
}

void GcdGameDataDetail::SetDataNameUtf8(const char *str)
{
	m_dataName = msg_api::Utf8ToUtf16(paf::string(str));
}

void GcdGameDataDetail::SetDataDescriptionUtf8(const char *str)
{
	m_dataDescription = msg_api::Utf8ToUtf16(paf::string(str));
}

void GcdGameDataDetail::SetExpiredDateIso(const char *str, SceSize len)
{
	paf::string iso(str, len);
	m_expiredDateTick = ParseIsoDateToTick(iso.c_str());
}

void GcdGameDataDetail::AddAvailablePlatform(const char *str, SceSize len)
{
	PlatformBit plat = ParsePlatformName(str, len);
	m_availablePlatforms.push_back(plat);
	m_platformMask |= plat;
}

GcdAttachmentDetail::GcdAttachmentDetail()
	: m_type(ATTACH_TYPE_NONE)
{
}

GcdAttachmentDetail::~GcdAttachmentDetail()
{
}

void GcdAttachmentDetail::SetTypeString(const char *str, SceSize len)
{
	if (sce_paf_strncmp(str, "gameData", len) == 0)
		m_type = ATTACH_TYPE_GAME_DATA;
	else if (sce_paf_strncmp(str, "url", len) == 0)
		m_type = ATTACH_TYPE_URL;
}

void GcdAttachmentDetail::SetUrl(const char *str, SceSize len)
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

void GcdItem::SetItemId(const char *str, SceSize len)
{
	m_itemId.assign(str, len);
}

void GcdItem::SetFromOnlineId(const char *str, SceSize len)
{
	m_fromOnlineId.assign(str, len);
}

void GcdItem::AddToOnlineId(const char *str, SceSize len)
{
	paf::string s(str, len);
	m_toOnlineIds.push_back(s);
}

void GcdItem::SetTransferredFromPs3(const char *str, SceSize len)
{
	m_transferredFromPs3 = (sce_paf_strncmp(str, "true", len) == 0);
}

void GcdItem::SetSeenFlag(const char *str, SceSize len)
{
	m_seenFlag = (sce_paf_strncmp(str, "true", len) == 0);
}

void GcdItem::SetDataUsedFlag(const char *str, SceSize len)
{
	m_dataUsedFlag = (sce_paf_strncmp(str, "true", len) == 0);
}

void GcdItem::SetListSubjectUtf8(const char *str)
{
	m_listSubject = msg_api::Utf8ToUtf16(paf::string(str));
}

void GcdItem::SetMessageSubjectUtf8(const char *str)
{
	m_messageSubject = msg_api::Utf8ToUtf16(paf::string(str));
}

void GcdItem::SetReceivedDateIso(const char *str, SceSize len)
{
	paf::string iso(str, len);
	m_receivedDateTick = ParseIsoDateToTick(iso.c_str());
}

void GcdItem::SetSentMessageId(const char *str, SceSize len)
{
	m_sentMessageId.assign(str, len);
}

void GcdItem::SetMessageUtf8(const char *str)
{
	m_message = msg_api::Utf8ToUtf16(paf::string(str));
}

void GcdItem::SetPostTypeString(const char *str, SceSize len)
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

} /* namespace gcd_core */
