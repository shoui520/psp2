/*
 * Data models (DialogEvent, UserItem, MessageItem) and ConflictGuard
 * for SceNpMessageDlgImplPlugin.
 */
#include <stddef.h>
#include <scetypes.h>
#include <kernel/threadmgr.h>
#include <kernel/processmgr.h>
#include <libkernel/libkernel.h>
#include <std/stdio.h>
#include <std/string.h>
#include <wchar.h>
#include <activity_panel.h>
#include "psm_proxy_common.h"

namespace psm_proxy {

/* --- DialogEvent --- */

DialogEvent::DialogEvent(SceInt32 id, SceInt64 valueA, SceInt64 valueB,
			 const msg_api::IntrusivePtr<msg_api::RefObj> &obj)
	: m_id(id),
	  m_pad(0),
	  m_valueA(valueA),
	  m_valueB(valueB),
	  m_obj(obj),
	  m_flags(0)
{
}

DialogEvent::~DialogEvent()
{
}

void DialogEvent::Cancel()
{
	m_flags |= 1u;
}

/* --- ConflictGuard --- */

ConflictGuard::ConflictGuard()
	: m_semaId(-1),
	  m_created(false),
	  m_sdkNewEnough(static_cast<SceUInt32>(SceLibKernel_9F793F84()) >= 0x01800000u)
{
}

ConflictGuard::~ConflictGuard()
{
	if (m_semaId <= 0 || sceAppMgrIsDevelopmentMode() == 0)
		return;

	if (m_sdkNewEnough)
		sceKernelSignalSema(m_semaId, 1);
	if (m_created)
		sceKernelDeleteSema(m_semaId);
	else
		sceKernelCloseSema(m_semaId);
	m_semaId = -1;
}

void ConflictGuard::Acquire()
{
	if (sceAppMgrIsDevelopmentMode() == 0)
		return;

	char semaName[32];
	for (;;) {
		sce_paf_memset(semaName, 0, sizeof(semaName));
		sce_paf_snprintf(semaName, sizeof(semaName), "%s_%08x",
				 "SceNpMessageConflict", sceKernelGetProcessId());
		SceUID id = sceKernelCreateSema(semaName, 0x80u, m_sdkNewEnough ? 0 : 1, 1, NULL);
		if (id >= 0) {
			m_semaId = id;
			m_created = true;
			return;
		}

		sceClibPrintf("\n");
		sceClibPrintf("********************************************************************************\n");
		sceClibPrintf("[SceNpMessage] <<<<< WARNING >>>>> Conflict with NpMessageDialog.\n");
		sceClibPrintf("********************************************************************************\n");
		sceClibPrintf("Limitations\n");
		sceClibPrintf("NP message library and NP Message Dialog library cannot be used simultaneously.\n");
		sceClibPrintf("Make sure that one of the libraries is in the terminated state before using the other.\n");
		sceClibPrintf("********************************************************************************\n");
		sceClibPrintf("\n");

		char comp[32];
		sce_paf_memset(comp, 0, sizeof(comp));
		sce_paf_strncpy(comp, "NpMessageLib", sizeof(comp) - 1);
		SceNpManager_9554802B("NpMessageLib", "Conflict with NpMessageDialog.", comp);

		SceUID opened = sceKernelOpenSema(semaName);
		if (opened >= 0) {
			m_semaId = opened;
			if (m_sdkNewEnough)
				sceKernelWaitSema(opened, 1, NULL);
			return;
		}
	}
}

/* --- UserItem --- */

static paf::math::v4 rgbaToColor(SceUInt32 rgba)
{
	float r = static_cast<float>(rgba & 0xFFu) / 255.0f;
	float g = static_cast<float>((rgba >> 8) & 0xFFu) / 255.0f;
	float b = static_cast<float>((rgba >> 16) & 0xFFu) / 255.0f;
	float a = static_cast<float>((rgba >> 24) & 0xFFu) / 255.0f;
	return paf::math::v4(r, g, b, a);
}

UserItem::UserItem(const char *onlineId, bool isSelf)
	: m_flags(isSelf ? 1u : 0u),
	  m_onlineId(onlineId != NULL ? onlineId : ""),
	  m_panelColor(0),
	  m_plusFlag(0)
{
	sce_paf_memset(&m_npId, 0, sizeof(m_npId));
}

UserItem::~UserItem()
{
}

paf::wstring UserItem::GetOnlineIdWide() const
{
	return msg_api::Utf8ToUtf16(m_onlineId);
}

void UserItem::SetNpId(const SceNpId &npId)
{
	m_npId = npId;
	m_onlineId = m_npId.handle.data;
}

bool UserItem::HasResolvedNpId() const
{
	return sce_paf_strncmp(m_npId.handle.data, m_onlineId.c_str(), 16) == 0;
}

bool UserItem::UpdateProfile(const char *avatarUrl, const char *panelUrl,
			     const SceUInt32 *panelColor, const SceUInt8 *plusFlag)
{
	bool changed = false;

	if (avatarUrl != NULL && sce_paf_strcmp(m_avatarUrl.c_str(), avatarUrl) != 0) {
		m_avatarUrl = avatarUrl;
		changed = true;
	}
	if (panelUrl != NULL && sce_paf_strcmp(m_panelUrl.c_str(), panelUrl) != 0) {
		m_panelUrl = panelUrl;
		changed = true;
	}
	if (panelColor != NULL && *panelColor != m_panelColor) {
		m_panelColor = *panelColor;
		m_flags |= 2u;
	}
	if (plusFlag != NULL && *plusFlag != m_plusFlag)
		m_plusFlag = *plusFlag;

	paf::common::SharedPtr<ProfileTextures> tex(m_textures);
	if (!tex)
		changed = true;

	return changed;
}

void UserItem::ApplyToWidgets(paf::Plugin *plugin, paf::ui::Widget *avatarWidget,
			      paf::ui::Widget *panelWidget, paf::ui::Widget *bannerWidget,
			      paf::ui::Widget *colorWidget)
{
	paf::common::SharedPtr<ProfileTextures> tex(m_textures);

	if (avatarWidget != NULL) {
		paf::intrusive_ptr<paf::graph::Surface> defAvatar =
			plugin->GetTexture(paf::IDParam(0xAA3E58D1u));
		avatarWidget->SetTexture(defAvatar);
		if (!m_avatarUrl.empty() && tex && tex->avatar.get() != NULL)
			avatarWidget->SetTexture(tex->avatar);
	}

	if (panelWidget != NULL) {
		paf::intrusive_ptr<paf::graph::Surface> emptySurf;
		if (m_panelUrl.empty()) {
			panelWidget->SetTexture(emptySurf, 0, 2);
		} else if (tex && tex->panel.get() != NULL) {
			paf::intrusive_ptr<paf::graph::Surface> maskTex =
				plugin->GetTexture(paf::IDParam(0x62D04031u));
			panelWidget->SetTexture(maskTex, 0, 1);
			panelWidget->SetTexture(tex->panel, 0, 2);
		} else {
			panelWidget->SetTexture(emptySurf, 0, 2);
		}

		paf::graph::DrawObj *drawObj = panelWidget->GetDrawObj(0);
		if (drawObj != NULL)
			ActivityPanelApplyUserPanel(static_cast<paf::graph::PlaneObj *>(drawObj));

		if ((m_flags & 2u) != 0)
			panelWidget->SetColor(rgbaToColor(m_panelColor));
		else
			panelWidget->SetColor(kDefaultGrayColor);
	}

	if (bannerWidget != NULL) {
		if (tex && tex->panel.get() != NULL) {
			bannerWidget->SetTexture(tex->panel, 0, 0);
			paf::intrusive_ptr<paf::graph::Surface> bannerMask =
				plugin->GetTexture(paf::IDParam(0xA48A22AAu));
			bannerWidget->SetTexture(bannerMask, 0, 1);
			bannerWidget->Show(0xff, NULL, NULL, 0.0f);
		} else {
			bannerWidget->Hide(0xff, NULL, NULL, 0.0f);
		}
	}

	if (colorWidget != NULL) {
		if ((m_flags & 2u) != 0)
			colorWidget->SetColor(rgbaToColor(m_panelColor));
		else
			colorWidget->SetColor(kDefaultGrayColor);
	}

	if (!tex) {
		msg_api::IntrusivePtr<msg_api::RefObj> selfObj(this);
		GetApp()->GetEventBus().PostSub(EV_NET_FETCH_PROFILE, 0, 0, selfObj);
	}
}

void UserItem::SetTextures(const paf::common::WeakPtr<ProfileTextures> &textures)
{
	m_textures = textures;
}

/* --- MessageItem --- */

MessageItem::MessageItem(const msg_api::MsgApiMessageInfo &info, bool fullBody)
	: m_messageId(info.messageId),
	  m_recvDate(info.recvDate),
	  m_body(info.body),
	  m_flags(static_cast<SceUInt32>(info.flags)),
	  m_dialogType(SCE_NP_MESSAGE_DIALOG_TYPE_INVALID),
	  m_states(info.states),
	  m_messageKind(info.messageKind),
	  m_expireDate(0),
	  m_dataSize(0),
	  m_hasDetail(false)
{
	if (!fullBody && m_body.size() > 256)
		m_body = m_body.substr(0, 256);

	m_sender = GetApp()->GetTaskMgr()->GetOrCreateUser(info.fromOnlineId.data);

	switch (info.messageKind) {
	case 3:
		m_dialogType = SCE_NP_MESSAGE_DIALOG_TYPE_STORE_LINK_ATTACHMENT;
		m_titleName = info.ext.offer.titleName;
		m_titleId = info.ext.offer.titleId;
		m_npCommId = info.ext.offer.npCommId;
		break;
	case 10:
		m_dialogType = SCE_NP_MESSAGE_DIALOG_TYPE_APP_DATA_ATTACHMENT;
		m_expireDate = info.ext.smaps.expiredDate;
		m_titleName = info.ext.smaps.titleName;
		m_titleId = info.ext.smaps.titleId;
		m_npCommId = info.ext.smaps.npCommId;
		break;
	case 11:
		m_dialogType = SCE_NP_MESSAGE_DIALOG_TYPE_INVITATION_ATTACHMENT;
		m_expireDate = info.ext.invite.expiredDate;
		m_titleName = info.ext.invite.titleName;
		m_titleId = info.ext.invite.titleId;
		m_npCommId = info.ext.invite.npCommId;
		break;
	default:
		m_dialogType = SCE_NP_MESSAGE_DIALOG_TYPE_INVALID;
		break;
	}
}

MessageItem::~MessageItem()
{
}

void MessageItem::ApplyIndexIcon(paf::Plugin *plugin, paf::ui::Widget *iconWidget)
{
	if (iconWidget == NULL)
		return;

	paf::common::SharedPtr<MessageImageCacheEntry> cached(m_image);
	if (cached && cached->surface.get() != NULL) {
		iconWidget->SetTexture(cached->surface);
		return;
	}

	SceUInt32 defaultTexId = (m_dialogType == SCE_NP_MESSAGE_DIALOG_TYPE_STORE_LINK_ATTACHMENT)
		? 0xFD11F0BFu : 0x00852E0Fu;
	paf::intrusive_ptr<paf::graph::Surface> defTex =
		plugin->GetTexture(paf::IDParam(defaultTexId));
	iconWidget->SetTexture(defTex);
}

void MessageItem::SetImageCache(const paf::common::WeakPtr<MessageImageCacheEntry> &cache)
{
	m_image = cache;
}

void MessageItem::SetDataSize(SceUInt32 dataSize)
{
	m_dataSize = dataSize;
}

void MessageItem::MarkUsedFlag()
{
	m_flags |= 4u;
}

} /* namespace psm_proxy */
