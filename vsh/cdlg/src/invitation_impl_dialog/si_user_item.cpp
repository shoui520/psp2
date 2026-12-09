/*
 * SceInvitationDlgImplPlugin (vs0:sys/external/libcdlg_invitation_impl.suprx):
 * UserItem (0x81024dd4..0x810257b2).
 */
#include <stddef.h>
#include <scetypes.h>
#include <std/string.h>
#include <activity_drawobj.h>
#include <graphics/drawobj/draw_obj.h>
#include "si_common.h"

namespace si_dlg {

static paf::math::v4 rgbaToColor(SceUInt32 rgba)
{
	float r = static_cast<float>(rgba & 0xFFu) / 255.0f;
	float g = static_cast<float>((rgba >> 8) & 0xFFu) / 255.0f;
	float b = static_cast<float>((rgba >> 16) & 0xFFu) / 255.0f;
	float a = static_cast<float>((rgba >> 24) & 0xFFu) / 255.0f;
	return paf::math::v4(r, g, b, a);
}

static __attribute__((always_inline)) inline SceUInt32 colorToRgba(const paf::math::v4 &c)
{
	SceUInt32 r = static_cast<SceUInt32>(c.extract_x() * 255.0f) & 0xFFu;
	SceUInt32 g = static_cast<SceUInt32>(c.extract_y() * 255.0f) & 0xFFu;
	SceUInt32 b = static_cast<SceUInt32>(c.extract_z() * 255.0f) & 0xFFu;
	SceUInt32 a = static_cast<SceUInt32>(c.extract_w() * 255.0f) & 0xFFu;
	return r | (g << 8) | (b << 16) | (a << 24);
}

UserItem::UserItem(const char *onlineId, bool isSelf)
	: m_flags(isSelf ? 1u : 0u),
	  m_onlineId(onlineId != NULL ? onlineId : ""),
	  m_panelColor(0),
	  m_plusFlag(0),
	  m_memberRoleFlags(0)
{
	sce_paf_memset(&m_npId, 0, sizeof(m_npId));
}

UserItem::~UserItem()
{
}

paf::wstring UserItem::GetOnlineIdWide() const
{
	return si_core::Utf8ToUtf16(m_onlineId);
}

void UserItem::SetNpId(const SceNpId &npId)
{
	m_npId = npId;
	m_onlineId = m_npId.handle.data;
}

bool UserItem::HasResolvedNpId() const
{
	if (sce_paf_strlen(m_npId.handle.data) == 0 || m_onlineId.empty())
		return false;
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
		if (!m_avatarUrl.empty() && tex) {
			avatarWidget->SetTexture(tex->avatar);
		} else {
			paf::intrusive_ptr<paf::graph::Surface> defAvatar =
				plugin->GetTexture(paf::IDParam(0xAA3E58D1u));
			avatarWidget->SetTexture(defAvatar);
		}
	}

	if (panelWidget != NULL) {
		if (m_panelUrl.empty()) {
			paf::intrusive_ptr<paf::graph::Surface> emptySurf;
			panelWidget->SetTexture(emptySurf, 0, 2);
		} else if (tex && tex->panel.get() != NULL) {
			paf::graph::DrawObj *drawObj = panelWidget->GetDrawObj(0);
			if (drawObj != NULL) {
				static_cast<ActivityDrawObj *>(drawObj)->SetMode(1);
				paf::intrusive_ptr<paf::graph::Surface> maskTex =
					GetApp()->GetPlugin()->GetTexture(
						paf::IDParam(0x62D04031u));
				panelWidget->SetTexture(maskTex, 0, 1);
				panelWidget->SetTexture(tex->panel, 0, 2);
			}
		} else {
			paf::intrusive_ptr<paf::graph::Surface> emptySurf;
			panelWidget->SetTexture(emptySurf, 0, 2);
		}

		paf::graph::DrawObj *drawObj = panelWidget->GetDrawObj(0);
		if (drawObj != NULL) {
			if ((m_flags & 2u) != 0)
				drawObj->m_color = m_panelColor;
			else
				drawObj->m_color = colorToRgba(kDefaultGrayColor);
		}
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
		if ((m_flags & 2u) != 0) {
			colorWidget->SetColor(rgbaToColor(m_panelColor), NULL, 0x10001, 0, 0.0f,
					      NULL, NULL);
		} else {
			colorWidget->SetColor(kDefaultGrayColor, NULL, 0x10001, 0, 0.0f, NULL,
					      NULL);
		}
	}

	if (!tex) {
		IntrusivePtr<RefObj> selfObj(this);
		GetApp()->GetEventMgr().PostSub(EV_NET_FETCH_PROFILE, 0, 0, selfObj);
	}
}

void UserItem::SetTextures(const paf::common::WeakPtr<ProfileTextures> &textures)
{
	m_textures = textures;
}

void UserItem::ApplyPanelColor(paf::ui::Widget *widget, bool brighten)
{
	if (widget == NULL)
		return;
	paf::graph::DrawObj *drawObj = widget->GetDrawObj(0);
	if (drawObj == NULL)
		return;

	paf::math::v4 color = ((m_flags & 2u) != 0) ? rgbaToColor(m_panelColor) : kDefaultGrayColor;
	if (brighten) {
		color.set_x(color.extract_x() + 0.1f);
		color.set_y(color.extract_y() + 0.1f);
		color.set_z(color.extract_z() + 0.1f);
	}
	drawObj->m_color = colorToRgba(color);
}

void UserItem::SetMemberRole(SceUInt32 roleMask)
{
	m_memberRoleFlags |= roleMask;
	if (roleMask == 0)
		m_memberRoleFlags = 0;
}

} /* namespace si_dlg */
