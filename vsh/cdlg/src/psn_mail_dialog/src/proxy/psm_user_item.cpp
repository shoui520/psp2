/*
 * UserItem data model for SceNpMessageDlgImplPlugin.
 */
#include <stddef.h>
#include <scetypes.h>
#include <std/string.h>
#include <activity_panel.h>
#include "psm_proxy_common.h"

namespace psm_proxy {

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

} /* namespace psm_proxy */
