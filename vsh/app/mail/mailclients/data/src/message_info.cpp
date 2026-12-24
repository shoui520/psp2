/*
 * MessageDetail (0x8104A66C..0x8104A7CC) and MessageInfo (0x8104A7CC..0x8104BF08).
 */
#include "data/include/message_info.h"
#include "view/include/widget_util.h"

#include <std/stdio.h>
#include <std/string.h>
#include <common/char_encoding.h>
#include <rtc/rtc.h>
#include <widget/core/handler.h>
#include <widget/core/event.h>

#include "common/include/util.h"
#include "controller/include/mail_plugin.h"
#include "manager/include/account.h"
#include "manager/include/image_surface_pool.h"
#include "manager/include/mail_request_mgr.h"
#include "psn_mail_main/psn_mail_plugin.h"
#include "manager/include/avatar_cache_helper.h"
#include "vsh/cdlg/src/friendlist_dialog/fl_common.h"
#include "vsh/cdlg/src/psn_mail_dialog/src/msg_api/msg_api_types.h"

namespace mail {

MessageDetail::MessageDetail(paf::intrusive_ptr<MessageInfo> msg)
	: paf::common::RefObj()
	, m_objectId(0)
	, m_owner(msg.get())
	, m_state(0)
	, m_bodyText(L"")
	, m_attachmentPath("")
{
}

MessageDetail::~MessageDetail()
{
}

void MessageDetail::Reset()
{
	m_state = 0;
	m_bodyText = L"";
	m_attachmentPath = "";
}

void MessageDetail::SetState(int32_t state)
{
	m_state = state;
}

MessageInfo::MessageInfo()
	: paf::common::RefObj()
	, m_objectId(0)
	, m_key()
	, m_groupId(0)
	, m_messageId()
	, m_recvDate(0)
	, m_sender()
	, m_subject()
	, m_body()
	, m_messageKind(1)
	, m_stateFlags(0)
	, m_flags(0)
	, m_isSending(false)
	, m_isFailed(false)
	, m_isNewlySent(false)
	, m_isDeleted(false)
	, m_extraDataName()
	, m_fakeMessageId()
	, m_titleId()
	, m_npCommId()
	, m_titleNameUtf8()
	, m_contentId()
	, m_expireDate(0)
	, m_isActionable(true)
	, m_voiceDuration(0)
	, m_localIconUrlId(-1)
	, m_systemColor(0)
	, m_thumbnailKey()
	, m_localAttachmentPath()
	, m_attachmentState(0)
{
}

void MessageInfo::SetStateFlags(uint64_t stateFlags)
{
	m_stateFlags = stateFlags;
}

MessageInfo::MessageInfo(paf::intrusive_ptr<GroupInfo> group,
			 const msg_api::MsgApiMessageInfo *record, bool isSending)
	: paf::common::RefObj()
	, m_objectId(0)
	, m_key()
	, m_groupId(record->groupId)
	, m_messageId(record->messageId)
	, m_recvDate(record->recvDate)
	, m_sender()
	, m_subject(record->subject)
	, m_body(record->body)
	, m_messageKind(static_cast<int32_t>(record->messageKind))
	, m_stateFlags(record->states)
	, m_flags(record->flags)
	, m_isSending(isSending)
	, m_isFailed(false)
	, m_isNewlySent(false)
	, m_isDeleted(false)
	, m_extraDataName("")
	, m_fakeMessageId("")
	, m_titleId()
	, m_npCommId()
	, m_titleNameUtf8()
	, m_contentId()
	, m_expireDate(0)
	, m_isActionable(true)
	, m_platformFlags(0)
	, m_voiceDuration(0)
	, m_localIconUrlId(-1)
	, m_systemColor(0)
	, m_thumbnailKey()
	, m_localAttachmentPath()
	, m_attachmentState(0)
{
	char keyBuf[128];
	sce_paf_snprintf(keyBuf, sizeof(keyBuf), "%llu_%s",
			 m_groupId, m_messageId.c_str());
	m_key = keyBuf;

	int32_t groupType = group->m_type;
	if (groupType == GroupInfo::TYPE_SYSTEM) {
		paf::wstring titleW(record->ext.simple.titleName);
		paf::string titleUtf8;
		paf::common::Utf16ToUtf8(titleW, &titleUtf8);
		paf::string senderName(titleUtf8.c_str());
		m_sender = CreateAddressFromString(senderName);
		m_systemColor = (uint32_t)record->ext.simple.bgColor;
		m_titleId = record->ext.simple.titleId;
		m_stateFlags |= 0x600ULL;
	} else if (groupType == GroupInfo::TYPE_LOCAL_SPECIAL) {
		if (sce_paf_wcslen(record->ext.local.displayName) != 0) {
			paf::wstring senderW(record->ext.local.displayName);
			paf::string senderUtf8;
			paf::common::Utf16ToUtf8(senderW, &senderUtf8);
			paf::string senderName(senderUtf8.c_str());
			m_sender = CreateAddressFromString(senderName);
		} else {
			paf::string noName("no name");
			m_sender = CreateAddressFromString(noName);
		}
		m_titleId = record->ext.local.titleId;
		m_npCommId = record->ext.local.npCommId;
		paf::wstring titleW(record->ext.local.titleName);
		paf::string titleUtf8;
		paf::common::Utf16ToUtf8(titleW, &titleUtf8);
		m_titleNameUtf8 = titleUtf8.c_str();
		m_contentId = record->ext.local.contentId;
		m_expireDate = record->ext.local.expiredDate;

		int32_t urlId = -1;
		if (PsnMailPlugin::GetInstance()->GetAccount()->InternAvatarUrl(
			    paf::string(record->ext.local.avatarUrl), &urlId) == 0 &&
		    urlId != -1)
			m_localIconUrlId = urlId;
	} else {
		paf::string senderId(record->fromOnlineId.data);
		m_sender = group->FindMember(senderId);
		if (m_sender.get() == NULL) {
			if (PsnMailPlugin::GetInstance()->GetAccount()->GetSelfAddress()->m_onlineId ==
			    senderId) {
				m_sender = PsnMailPlugin::GetInstance()->GetAccount()->GetSelfAddress();
			} else {
				m_sender = CreateAddressFromString(senderId);
			}
		}

		if (groupType <= GroupInfo::TYPE_GROUP) {
			m_extraDataName = record->ext.offer.dataName;
			m_fakeMessageId = record->ext.offer.offerId;
			if (record->messageKind == 4)
				m_voiceDuration = record->ext.offer.voiceSeconds;
		} else if (groupType == GroupInfo::TYPE_INVITATIONS) {
			m_titleId = record->ext.invite.titleId;
			m_npCommId = record->ext.invite.npCommId;
			paf::wstring titleW(record->ext.invite.titleName);
			paf::string titleUtf8;
			paf::common::Utf16ToUtf8(titleW, &titleUtf8);
			m_titleNameUtf8 = titleUtf8.c_str();
			m_contentId = record->ext.invite.contentId;
			m_expireDate = record->ext.invite.expiredDate;
			m_platformFlags = record->ext.invite.targetPlatformFlags;
		} else if (groupType == GroupInfo::TYPE_GAME_DATA) {
			m_extraDataName = record->ext.smaps.dataName;
			m_titleId = record->ext.smaps.titleId;
			m_npCommId = record->ext.smaps.npCommId;
			paf::wstring titleW(record->ext.smaps.titleName);
			paf::string titleUtf8;
			paf::common::Utf16ToUtf8(titleW, &titleUtf8);
			m_titleNameUtf8 = titleUtf8.c_str();
			m_contentId = record->ext.smaps.contentId;
			m_expireDate = record->ext.smaps.expiredDate;
			m_platformFlags = record->ext.smaps.targetPlatformFlags;
		}
	}

	if (record->messageKind == 2 && (m_stateFlags & 0x20ULL) != 0)
		m_messageKind = 1;
}

MessageInfo::~MessageInfo()
{
}

void MessageInfo::SetGroupId(uint64_t groupId)
{
	m_groupId = groupId;
	char buf[128];
	sce_paf_snprintf(buf, sizeof(buf), "%lld_%s", m_groupId, m_messageId.c_str());
	m_key = buf;
}

void MessageInfo::SetMessageId(const paf::string &messageId)
{
	m_messageId = messageId;
	char buf[128];
	sce_paf_snprintf(buf, sizeof(buf), "%lld_%s", m_groupId, m_messageId.c_str());
	m_key = buf;
}

void MessageInfo::SetRecvDate(const uint64_t &recvDate)
{
	m_recvDate = recvDate;
}

void MessageInfo::SetSender(paf::intrusive_ptr<Address> sender)
{
	m_sender = sender;
}

void MessageInfo::SetBody(const paf::wstring &body)
{
	m_body = body;
}

void MessageInfo::SetMessageKind(int32_t kind)
{
	m_messageKind = kind;
}

void MessageInfo::SetFakeMessageId(const char *fakeId)
{
	m_fakeMessageId = fakeId;
}

void MessageInfo::UpdateFlags(uint64_t setBits, uint64_t maskBits)
{
	m_flags = (m_flags & ~maskBits) | setBits;
}

bool MessageInfo::HasSystemAvatar2() const
{
	paf::intrusive_ptr<GroupInfo> group =
		PsnMailPlugin::GetInstance()->GetAccount()->FindGroup(m_groupId);
	if (group.get() != NULL && group->m_type == GroupInfo::TYPE_SYSTEM &&
	    (m_stateFlags & 0x400ULL) != 0)
		return true;
	return false;
}

bool MessageInfo::HasSystemAvatar1() const
{
	paf::intrusive_ptr<GroupInfo> group =
		PsnMailPlugin::GetInstance()->GetAccount()->FindGroup(m_groupId);
	if (group.get() != NULL && group->m_type == GroupInfo::TYPE_SYSTEM &&
	    (m_stateFlags & 0x200ULL) != 0)
		return true;
	return false;
}

bool MessageInfo::IsSpecialInviteKind() const
{
	return (m_messageKind == 6 || m_messageKind == 7 ||
		m_messageKind == 8 || m_messageKind == 9);
}

bool MessageInfo::IsPartyInvitation() const
{
	paf::string calId("NPXS10001_00");
	return sce_paf_strcmp(m_npCommId.c_str(), calId.c_str()) == 0;
}

void MessageInfo::SetIsSending(bool sending)
{
	m_isSending = sending;
}

void MessageInfo::SetIsFailed(bool failed)
{
	m_isFailed = failed;
}

void MessageInfo::SetIsNewlySent(bool newlySent)
{
	m_isNewlySent = newlySent;
}

void MessageInfo::MergeFlags(paf::intrusive_ptr<MessageInfo> other)
{
	uint64_t newFlags = other->m_flags;
	if ((m_flags & 8ULL) != 0) {
		newFlags |= 8ULL;
		other->m_flags = newFlags;
	}
	m_flags = newFlags;
	m_stateFlags = other->m_stateFlags;
}

uint32_t MessageInfo::GetDisplayColor(bool ignoreOverride) const
{
	if (m_systemColor == 0 && !ignoreOverride)
		return m_sender->m_color;
	return m_systemColor;
}

void MessageInfo::CopyFrom(paf::intrusive_ptr<MessageInfo> other)
{
	m_groupId = other->m_groupId;
	m_messageId = other->m_messageId;
	m_key = other->m_key;
	m_recvDate = other->m_recvDate;
	m_sender = other->GetSender();
	m_subject = other->m_subject;
	m_body = other->m_body;
	m_flags = static_cast<uint32_t>(other->m_flags);
	m_stateFlags = other->m_stateFlags;
	m_isSending = other->m_isSending;
	m_isFailed = other->m_isFailed;
	m_isActionable = other->m_isActionable;
	m_titleId = other->m_titleId;
	m_npCommId = other->m_npCommId;
	m_titleNameUtf8 = other->m_titleNameUtf8;
	m_contentId = other->m_contentId;
	m_expireDate = other->m_expireDate;
	m_systemColor = other->m_systemColor;
	m_thumbnailKey = other->m_thumbnailKey;
	m_extraDataName = other->m_extraDataName;
	m_fakeMessageId = other->m_fakeMessageId;
	m_platformFlags = other->m_platformFlags;
}

void MessageInfo::ApplyAvatarBg(paf::ui::Widget *widget)
{
	if (widget == NULL)
		return;
	paf::intrusive_ptr<GroupInfo> group =
		PsnMailPlugin::GetInstance()->GetAccount()->FindGroup(m_groupId);
	if (group.get() == NULL)
		return;
	SetGroupIconTexture(widget, group);
	if (m_localIconUrlId != -1 || HasSystemAvatar1()) {
		SetAvatarImage(widget, m_localIconUrlId,
				       paf::intrusive_ptr<MessageInfo>(this));
	} else if (m_sender.get() != NULL &&
		   (group->IsNormalOrGroup() || group->IsGameDataGroup() ||
		    group->IsInvitationGroup())) {
		m_sender->SetAvatarWidget(widget, group);
	}
}

void MessageInfo::LoadAvatarTexture(paf::ui::Widget *widget)
{
	if (!HasSystemAvatar2()) {
		if (m_sender.get() != NULL)
			m_sender->LoadAvatarImage(widget);
		return;
	}
	if (!HasSystemAvatar2() || widget == NULL)
		return;

	bool isBalloon = widget->m_name.GetIDHash() == rco::speech_balloon_panel;
	paf::string cacheName;
	paf::cache::CacheBase::OpenFunc openFunc = AvatarCacheHelper::OpenAvatarUrlCallback;
	if (HasSystemAvatar2()) {
		openFunc = AvatarCacheHelper::OpenSystemAvatarPanelCallback;
		cacheName = m_key + "_2";
	}
	if (cacheName.size() == 0)
		return;

	paf::intrusive_ptr<paf::cache::CacheImageInterface> image;
	paf::cache::CacheImage::Option option;
	option.auto_delete = true;
	option.retry = true;
	option.retry_count = 1;
	option.reserved = true;
	option.read_size = 0;
	option.read_offset = 0;
	option.max_size_kb = 0;
	option.open_func = openFunc;
	option.open_userdata = NULL;
	option.sub_rect = paf::image::ImageRect(paf::image::ImagePoint(0, 0),
						paf::image::ImageExtent(0, 0));
	option.scale = paf::image::ImageExtent(0, 0);
	option.resize_type = paf::image::ImageResizeType_NearestNeighbor;
	option.direct_load = false;
	option.image_order = ImageOrder_NONE;
	option.image_order_param = 0;
	option.check_image = NULL;
	option.check_image_userdata = NULL;
	option.surface_flag = false;
	if (fl_dlg::FriendsImageCacheManager::GetInstance()->CreateCache(cacheName, image,
									 &option) != 0)
		return;

	if (isBalloon == true) {
		widget->SetEventCallback(0x00100005, onAvatarLoadedBalloon);
		widget->SetDrawObjMaskBit(&image, 0, 2);
	} else {
		widget->SetEventCallback(0x00100005, onAvatarLoadedNormal);
		widget->SetDrawObjMaskBit(&image, 0, 0);
	}
	widget->SetEventCallback(0x00100006, onAvatarFailed);
}

int32_t MessageInfo::CheckExpiration(uint64_t nowTick) const
{
	if ((m_flags & 8ULL) != 0)
		return MAIL_ERROR_INVALID_FILE;
	if (m_expireDate == 0)
		return MAIL_ERROR_NO_EXPIRE;
	if (nowTick == 0) {
		uint64_t netTick = 0;
		if (paf::rtc::GetCurrentNetworkTick(&netTick) != 0)
			return MAIL_ERROR_NET_DISCONNECTED;
		nowTick = netTick;
	}
	return (m_expireDate >= nowTick) ? 0 : MAIL_ERROR_INVALID_FILE;
}

bool MessageInfo::IsVitaSupported() const
{
	if (m_messageKind == 11 || m_messageKind == 10)
		return (m_platformFlags & 8u) != 0;
	return true;
}

void MessageInfo::UpdateActionable(uint64_t nowTick)
{
	bool actionable = false;
	if (IsVitaSupported() && CheckExpiration(nowTick) != MAIL_ERROR_INVALID_FILE &&
	    (m_flags & 4ULL) == 0 && (m_stateFlags & 4ULL) == 0)
		actionable = true;
	m_isActionable = actionable;
}

bool MessageInfo::IsPs4Supported() const
{
	if (m_messageKind == 11 || m_messageKind == 10)
		return (m_platformFlags & 4u) != 0;
	return m_messageKind != 13;
}

void MessageInfo::SetThumbnailKey(const paf::string &key)
{
	m_thumbnailKey = key;
}

void MessageInfo::SetAttachmentState(int32_t state)
{
	m_attachmentState = state;
}

void MessageInfo::SetLocalAttachmentPath(const paf::string &path)
{
	m_localAttachmentPath = path;
}

paf::common::SharedPtr<paf::File> MessageInfo::OpenThumbnailFile(
	const char *cacheKey, void *userData, int32_t *outErr)
{
	(void)userData;
	paf::common::SharedPtr<paf::File> file;
	paf::string key = PsnMailPlugin::GetInstance()->m_imagePool->ExtractKey(cacheKey);
	paf::intrusive_ptr<MessageInfo> msg =
		PsnMailPlugin::GetInstance()->GetAccount()->FindMessage(key);
	if (msg.get() != NULL) {
		int32_t ret = PsnMailPlugin::GetInstance()->m_mailRequestMgr.OpenThumbnail(msg, &file);
		if (ret != 0)
			*outErr = MAIL_ERROR_GENERIC;
		if (file.get() == NULL)
			*outErr = MAIL_ERROR_GENERIC;
	} else {
		*outErr = MAIL_ERROR_GENERIC;
	}
	return file;
}

void MessageInfo::LoadThumbnail(paf::ui::Widget *widget)
{
	if (widget == NULL)
		return;
	PsnMailPlugin::GetInstance()->m_imagePool->RequestImage(widget, 1, m_key, &MessageInfo::OpenThumbnailFile);
}

} /* namespace mail */
