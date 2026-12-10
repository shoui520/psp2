/*
 * SceFriendListDialogPlugin (vs0:sys/external/libcdlg_friendlist.suprx):
 * BlockedDBVisualizer (0x81027e48..0x8102a048).
 */
#include "fl_icon_job.h"

namespace fl_dlg {

namespace {

/* 0x81027e6c */
__attribute__((noinline)) static paf::string BuildBlockedColumns()
{
	paf::string cols("tbl_game_psn_players_online_id");
	cols += ", ";
	cols += "online_id";
	cols += ", ";
	cols += "player_type";
	cols += ", ";
	cols += "avatar_url";
	cols += ", ";
	cols += "color";
	cols += ", ";
	cols += "sce_np_id";
	cols += ", ";
	cols += "panel_url";
	return cols;
}

} /* namespace */

BlockedDBVisualizer::BlockedDBVisualizer(
	paf::ui::Widget *parent, paf::Plugin *plugin,
	paf::intrusive_ptr<filelist::DBRecordAccessor> accessor)
	: filelist::DBVisualizer(parent, plugin,
				 paf::IDParam(paf::s_empty_name, 0x2070DC65u),
				 paf::IDParam(paf::s_empty_name, 0x6095C60Bu),
				 accessor),
	  m_parentWidget(parent),
	  m_panelCacheImage()
{
	sce_paf_memset(m_avatarPath, 0, sizeof(m_avatarPath));
	sce_paf_memset(m_panelPath, 0, sizeof(m_panelPath));

	paf::ui::ListItem *item = GetListItem();
	if (item != NULL) {
		item->SetColor(paf::math::v4(1.0f, 1.0f, 1.0f, 1.0f),
			       NULL, 0x10001, 0, 0.0f, NULL, NULL);
		paf::ui::Button *btn = FindButtonByHash(item, 0x713FDACEu);
		if (btn != NULL) {
			ApplyDefaultButtonHitBox(btn);
			ApplyDefaultDrawObjGrey(btn);
			HideWidgetNow(FindPlaneByHash(btn, 0x3EE8E441u));
			HideWidgetNow(FindPlaneByHash(btn, 0xC8A9FD02u));
			AddChildEventCallback(
				paf::IDParam(paf::s_empty_name, 0x713FDACEu),
				kEvDecide, OnClick, this);
		}
	}

	paf::string cols = BuildBlockedColumns();
	RequestUpdate(cols);
}

BlockedDBVisualizer::~BlockedDBVisualizer() {}

bool BlockedDBVisualizer::IsInherit(const char *type) const
{
	if (type == kVisBlocked)
		return true;
	return filelist::DBVisualizer::IsInherit(type);
}

const char *BlockedDBVisualizer::GetTypeName() const { return kVisBlocked; }

/* 0x81028820 */
void BlockedDBVisualizer::Stop()
{
	CancelJobSlot(m_accessorJobSlots, 1);
	CancelJobSlot(m_accessorJobSlots, 2);
	CancelJobSlot(m_accessorJobSlots, 3);
	CancelJobSlot(m_accessorJobSlots, 4);
	filelist::DBVisualizer::Stop();
}

/* 0x81029380 */
void BlockedDBVisualizer::OnAccessorUpdated()
{
	ApplyRecord();
	filelist::DBVisualizer::OnAccessorUpdated();
}

/* 0x81029390 */
void BlockedDBVisualizer::RequestRefresh()
{
	paf::string cols = BuildBlockedColumns();
	RequestUpdate(cols);
}

/* 0x8102939e */
void BlockedDBVisualizer::OnAccessorJobRemoved(uint32_t slotIndex,
				  paf::common::SharedPtr<paf::job::JobItem> job)
{
	paf::ui::ListItem *item = GetListItem();
	if (item == NULL) {
		filelist::DBVisualizer::OnAccessorJobRemoved(slotIndex, job);
		return;
	}
	paf::ui::Button *btn = FindButtonByHash(item, 0x713FDACEu);
	if (btn == NULL) {
		filelist::DBVisualizer::OnAccessorJobRemoved(slotIndex, job);
		return;
	}

	switch (slotIndex) {
	case 1: {
		paf::intrusive_ptr<paf::graph::Surface> surf;
		if (job) {
			if (job->IsCanceled())
				return;
			surf = static_cast<JobImageLoad *>(job.get())->m_surface;
		}
		if (surf.get() == NULL)
			surf = GetPluginTexture(m_plugin, kTexDefaultAvatar);
		paf::ui::Plane *avatar = FindPlaneByHash(btn, 0x3EE8E441u);
		if (avatar != NULL && surf.get() != NULL) {
			avatar->SetTexture(surf);
			ShowWidgetNow(avatar);
		}
		break;
	}
	case 2: {
		paf::intrusive_ptr<paf::cache::CacheImageInterface> cacheImg;
		if (job) {
			if (job->IsCanceled())
				return;
			cacheImg = static_cast<JobCacheImageLoad *>(job.get())->m_cacheImage;
		}
		paf::ui::Plane *avatar = FindPlaneByHash(btn, 0x3EE8E441u);
		if (avatar != NULL) {
			if (cacheImg.get() != NULL) {
				avatar->SetDrawObjMaskBit(&cacheImg, 0, 0);
				avatar->AddEventCallback(kEvCacheImageReady,
							 OnAvatarReady, NULL);
				avatar->AddEventCallback(kEvCacheImageError,
							 OnAvatarError, m_plugin);
			} else {
				paf::intrusive_ptr<paf::graph::Surface> defTex =
					GetPluginTexture(m_plugin, kTexDefaultAvatar);
				avatar->SetTexture(defTex);
				ShowWidgetNow(avatar);
			}
		}
		break;
	}
	case 3: {
		paf::intrusive_ptr<paf::graph::Surface> surf;
		if (job) {
			if (job->IsCanceled())
				return;
			surf = static_cast<JobImageLoad *>(job.get())->m_surface;
		}
		paf::ui::Plane *panel = FindPlaneByHash(btn, 0xC8A9FD02u);
		ApplyPanelSurfaceWithMask(panel, m_plugin, surf);
		break;
	}
	case 4: {
		if (job) {
			if (job->IsCanceled())
				return;
			m_panelCacheImage =
				static_cast<JobCacheImageLoad *>(job.get())->m_cacheImage;
		}
		paf::ui::Plane *panel = FindPlaneByHash(btn, 0xC8A9FD02u);
		if (panel != NULL && m_panelCacheImage.get() != NULL) {
			panel->SetDrawObjMaskBit(&m_panelCacheImage, 0, 0);
			panel->AddEventCallback(kEvCacheImageReady, OnPanelReady,
						this);
		}
		break;
	}
	default:
		filelist::DBVisualizer::OnAccessorJobRemoved(slotIndex, job);
		break;
	}
}

/* 0x81028a16 */
__attribute__((noinline)) void BlockedDBVisualizer::ApplyRecord()
{
	if (m_recordAccessor.get() == NULL)
		return;
	SceInt64 colorVal = m_recordAccessor->GetInt64("color", 0);
	(void)m_recordAccessor->GetInt64("player_type", 0);
	const char *tblOnlineId =
		m_recordAccessor->GetString("tbl_game_psn_players_online_id", NULL);
	const char *onlineId = m_recordAccessor->GetString("online_id", NULL);
	const char *avatarUrl = m_recordAccessor->GetString("avatar_url", NULL);
	const char *panelUrl = m_recordAccessor->GetString("panel_url", NULL);

	paf::ui::ListItem *item = GetListItem();
	if (item != NULL) {
		paf::ui::Button *btn = FindButtonByHash(item, 0x713FDACEu);
		if (btn != NULL) {
			SceUInt32 rgba = (colorVal != 0)
						 ? static_cast<SceUInt32>(colorVal)
						 : kDefaultPanelColor;
			ApplyDrawObjColorRgba(btn, rgba, 0.8f);

			paf::ui::Text *nameText = FindTextByHash(btn, 0x551EC9A2u);
			if (nameText != NULL) {
				if (tblOnlineId != NULL)
					nameText->SetString(Utf8ToWString(tblOnlineId));
				else if (onlineId != NULL)
					nameText->SetString(Utf8ToWString(onlineId));
			}

			if (avatarUrl != NULL) {
				if (sce_paf_strncmp(avatarUrl, m_avatarPath, 0x7Fu) != 0) {
					EnqueueImageLoadJob(
						m_accessorJobSlots, 1, 2, avatarUrl,
						paf::ui::filelist::Manager::GetJobQueue(
							paf::ui::filelist::Manager::QUEUE_TYPE_NORMAL));
				}
			} else {
				paf::ui::Plane *avatar = FindPlaneByHash(btn, 0x3EE8E441u);
				if (avatar != NULL) {
					paf::intrusive_ptr<paf::graph::Surface> defTex =
						GetPluginTexture(m_plugin,
								 kTexDefaultAvatar);
					avatar->SetTexture(defTex);
					ShowWidgetNow(avatar);
				}
			}

			if (panelUrl != NULL &&
			    sce_paf_strncmp(panelUrl, m_panelPath, 0x80u) != 0) {
				EnqueueImageLoadJob(
					m_accessorJobSlots, 3, 4, panelUrl,
					paf::ui::filelist::Manager::GetJobQueue(
						paf::ui::filelist::Manager::QUEUE_TYPE_NORMAL));
			}
		}
	}

	if (avatarUrl != NULL)
		sce_paf_strncpy(m_avatarPath, avatarUrl, 0x7Fu);
	else
		sce_paf_memset(m_avatarPath, 0, sizeof(m_avatarPath));

	if (panelUrl != NULL)
		sce_paf_strncpy(m_panelPath, panelUrl, 0x80u);
	else
		sce_paf_memset(m_panelPath, 0, sizeof(m_panelPath));
}

/* 0x81029b82 */
void BlockedDBVisualizer::OnAvatarReady(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
			  void *userdata)
{
	(void)type;
	(void)e;
	(void)userdata;
	ShowWidgetNow(static_cast<paf::ui::Widget *>(self));
}

/* 0x81029bc6 */
void BlockedDBVisualizer::OnAvatarError(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
			  void *userdata)
{
	(void)type;
	(void)e;
	paf::ui::Widget *w = static_cast<paf::ui::Widget *>(self);
	paf::Plugin *plugin = static_cast<paf::Plugin *>(userdata);
	if (w == NULL || plugin == NULL)
		return;
	w->DeleteEventCallback(kEvCacheImageError, OnAvatarError, NULL);
	paf::intrusive_ptr<paf::graph::Surface> defTex =
		GetPluginTexture(plugin, kTexDefaultAvatar);
	w->SetTexture(defTex);
	ShowWidgetNow(w);
}

/* 0x81029cc6 */
void BlockedDBVisualizer::OnPanelReady(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
			 void *userdata)
{
	(void)type;
	(void)e;
	paf::ui::Widget *w = static_cast<paf::ui::Widget *>(self);
	BlockedDBVisualizer *vis = static_cast<BlockedDBVisualizer *>(userdata);
	if (w == NULL)
		return;
	ShowWidgetNow(w);
	if (vis != NULL && vis->m_panelCacheImage.get() != NULL) {
		paf::intrusive_ptr<paf::graph::Surface> surf =
			vis->m_panelCacheImage->GetImage();
		if (surf.get() != NULL) {
			w->SetTexture(surf, 0, 0);
			paf::intrusive_ptr<paf::graph::Surface> mask =
				GetPluginTexture(vis->m_plugin, kTexPanelMask);
			w->SetTexture(mask, 0, 1);
		}
	}
}

/* 0x81029e14 */
void BlockedDBVisualizer::OnClick(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userdata)
{
	(void)type;
	(void)e;
	(void)userdata;
	paf::ui::ListItem *item =
		paf::ui::ListItem::GetListItem(static_cast<paf::ui::Widget *>(self));
	if (item == NULL)
		return;
	paf::intrusive_ptr<paf::ui::filelist::Visualizer> vis =
		paf::ui::filelist::GetVisualizer(item);
	if (vis.get() == NULL || !vis->IsInherit(kVisBlocked))
		return;
	BlockedDBVisualizer *bv = static_cast<BlockedDBVisualizer *>(vis.get());
	if (bv->m_recordAccessor.get() == NULL || bv->m_plugin == NULL)
		return;
	const void *npIdBlob = bv->m_recordAccessor->GetBlob("sce_np_id", NULL);
	if (npIdBlob == NULL)
		return;
	SceNpId npId;
	sce_paf_memcpy(&npId, npIdBlob, sizeof(npId));
	ProfilePluginLauncher *launcher = ProfilePluginLauncher::GetInstance();
	if (launcher != NULL) {
		paf::ui::Scene *scene = bv->m_plugin->PageRoot(
			paf::IDParam(paf::s_empty_name, kPageBlocked));
		paf::ui::Widget *box = FindWidgetByHash(scene, kWidgetListBoxMain);
		launcher->ShowWithTransition(2, box, item->GetListView(), NULL, &npId, 4);
	}
}

} /* namespace fl_dlg */
