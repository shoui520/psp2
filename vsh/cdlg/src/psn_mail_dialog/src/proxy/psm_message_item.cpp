/*
 * MessageItem data model for SceNpMessageDlgImplPlugin.
 */
#include <stddef.h>
#include <scetypes.h>
#include "psm_proxy_common.h"

namespace psm_proxy {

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

	paf::common::SharedPtr<ImagePayload> cached(m_image);
	if (cached && cached->m_surface.get() != NULL) {
		iconWidget->SetTexture(cached->m_surface);
		return;
	}

	SceUInt32 defaultTexId = (m_dialogType == SCE_NP_MESSAGE_DIALOG_TYPE_STORE_LINK_ATTACHMENT)
		? 0xFD11F0BFu : 0x00852E0Fu;
	paf::intrusive_ptr<paf::graph::Surface> defTex =
		plugin->GetTexture(paf::IDParam(defaultTexId));
	iconWidget->SetTexture(defTex);
}

void MessageItem::SetImageCache(const paf::common::WeakPtr<ImagePayload> &cache)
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
