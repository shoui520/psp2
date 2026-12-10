/*
 * SceFriendListDialogPlugin (vs0:sys/external/libcdlg_friendlist.suprx):
 * HistoryMeDBVisualizer (0x81019aa0..0x8101d2dc).
 */
#include "fl_icon_job.h"

namespace fl_dlg {

namespace {

/* 0x81019ac4 */
__attribute__((noinline)) static paf::string BuildHistoryMeColumns()
{
	paf::string cols("date");
	cols += ", ";
	cols += "log_id";
	cols += ", ";
	cols += "tbl_game_psn_players_online_id";
	cols += ", ";
	cols += "sce_np_id";
	cols += ", ";
	cols += "tbl_game_title_title_id";
	cols += ", ";
	cols += "short_title_name";
	cols += ", ";
	cols += "long_title_name";
	cols += ", ";
	cols += "description";
	cols += ", ";
	cols += "player_type";
	cols += ", ";
	cols += "avatar_url";
	cols += ", ";
	cols += "color";
	cols += ", ";
	cols += "panel_url";
	cols += ", ";
	cols += "plus";
	return cols;
}

} /* namespace */

HistoryMeDBVisualizer::HistoryMeDBVisualizer(
	paf::ui::Widget *parent, paf::Plugin *plugin,
	paf::intrusive_ptr<filelist::DBRecordAccessor> accessor,
	SceInt32 listKind)
	: filelist::DBVisualizer(parent, plugin,
				 paf::IDParam(paf::s_empty_name, 0xC13F0EC9u),
				 paf::IDParam(paf::s_empty_name, 0x5652308Eu),
				 accessor),
	  m_parentWidget(parent),
	  m_listKind(listKind),
	  m_prevColor(0),
	  m_prevPlus(2),
	  m_panelCacheImage(),
	  m_fofEnqueued(false),
	  m_otherfriendCache(0)
{
	sce_paf_memset(m_avatarPath, 0, sizeof(m_avatarPath));
	sce_paf_memset(m_panelPath, 0, sizeof(m_panelPath));

	paf::ui::ListItem *item = GetListItem();
	if (item != NULL) {
		item->SetColor(paf::math::v4(1.0f, 1.0f, 1.0f, 1.0f),
			       NULL, 0x10001, 0, 0.0f, NULL, NULL);
		paf::ui::Button *btn = FindButtonByHash(item, 0x80A718CCu);
		if (btn != NULL) {
			ApplyDefaultButtonHitBox(btn);
			ApplyDefaultDrawObjGrey(btn);
			HideWidgetNow(FindPlaneByHash(btn, 0x059EF33Fu));
			HideWidgetNow(FindPlaneByHash(btn, 0xF6D9DF06u));
			HideWidgetNow(FindPlaneByHash(btn, 0xA81D3312u));
			HideWidgetNow(FindPlaneByHash(btn, 0x6CD7B01Du));
			AddChildEventCallback(
				paf::IDParam(paf::s_empty_name, 0x80A718CCu),
				kEvDecide, OnClick, this);
		}
	}

	paf::string cols = BuildHistoryMeColumns();
	RequestUpdate(cols);
}

HistoryMeDBVisualizer::~HistoryMeDBVisualizer() {}

bool HistoryMeDBVisualizer::IsInherit(const char *type) const
{
	if (type == kVisHistoryMe)
		return true;
	return filelist::DBVisualizer::IsInherit(type);
}

const char *HistoryMeDBVisualizer::GetTypeName() const { return kVisHistoryMe; }

/* 0x8101ac24 */
void HistoryMeDBVisualizer::Stop()
{
	CancelJobSlot(m_accessorJobSlots, 1);
	CancelJobSlot(m_accessorJobSlots, 2);
	CancelJobSlot(m_accessorJobSlots, 3);
	CancelJobSlot(m_accessorJobSlots, 4);
	CancelJobSlot(m_accessorJobSlots, 5);
	filelist::DBVisualizer::Stop();
}

/* 0x8101c102 */
void HistoryMeDBVisualizer::OnAccessorUpdated()
{
	ApplyRecord();
	filelist::DBVisualizer::OnAccessorUpdated();
}

/* 0x8101bc64 */
void HistoryMeDBVisualizer::RequestRefresh()
{
	paf::string cols = BuildHistoryMeColumns();
	RequestUpdate(cols);
}

/* 0x8101c120 */
void HistoryMeDBVisualizer::OnAccessorJobRemoved(uint32_t slotIndex,
				  paf::common::SharedPtr<paf::job::JobItem> job)
{
	paf::ui::ListItem *item = GetListItem();
	if (item == NULL) {
		filelist::DBVisualizer::OnAccessorJobRemoved(slotIndex, job);
		return;
	}
	paf::ui::Button *btn = FindButtonByHash(item, 0x80A718CCu);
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
		paf::ui::Plane *avatar = FindPlaneByHash(btn, 0xF6D9DF06u);
		if (avatar != NULL && surf.get() != NULL) {
			avatar->SetTexture(surf);
			ShowWidgetNow(avatar);
		}
		break;
	}
	case 3: {
		paf::intrusive_ptr<paf::cache::CacheImageInterface> cacheImg;
		if (job) {
			if (job->IsCanceled())
				return;
			cacheImg = static_cast<JobCacheImageLoad *>(job.get())->m_cacheImage;
		}
		paf::ui::Plane *avatar = FindPlaneByHash(btn, 0xF6D9DF06u);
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
	case 4: {
		paf::intrusive_ptr<paf::graph::Surface> surf;
		if (job) {
			if (job->IsCanceled())
				return;
			surf = static_cast<JobImageLoad *>(job.get())->m_surface;
		}
		paf::ui::Plane *panel = FindPlaneByHash(btn, 0x059EF33Fu);
		ApplyPanelSurfaceWithMask(panel, m_plugin, surf);
		break;
	}
	case 5: {
		if (job) {
			if (job->IsCanceled())
				return;
			m_panelCacheImage =
				static_cast<JobCacheImageLoad *>(job.get())->m_cacheImage;
		}
		paf::ui::Plane *panel = FindPlaneByHash(btn, 0x059EF33Fu);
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

/* 0x8101ae78 */
__attribute__((noinline)) void HistoryMeDBVisualizer::ApplyRecord()
{
	if (m_recordAccessor.get() == NULL)
		return;
	SceInt64 playerType = m_recordAccessor->GetInt64("player_type", 0);
	const char *onlineId =
		m_recordAccessor->GetString("tbl_game_psn_players_online_id", NULL);
	const char *dateStr = m_recordAccessor->GetString("date", NULL);
	const char *shortTitle = m_recordAccessor->GetString("short_title_name", NULL);
	const char *longTitle = m_recordAccessor->GetString("long_title_name", NULL);
	const void *npIdBlob = m_recordAccessor->GetBlob("sce_np_id", NULL);

	const char *avatarUrl = NULL;
	const char *panelUrl = NULL;
	SceUInt32 color = kDefaultPanelColor;
	SceInt32 plusFlag = 0;

	bool isKnownRelation =
		(playerType == 2 || playerType == 3 || playerType == 4 || playerType == 5);
	if (isKnownRelation) {
		SceInt64 colVal = m_recordAccessor->GetInt64("color", 0);
		color = (colVal != 0) ? static_cast<SceUInt32>(colVal) : kDefaultPanelColor;
		plusFlag = static_cast<SceInt32>(m_recordAccessor->GetInt64("plus", 0));
		avatarUrl = m_recordAccessor->GetString("avatar_url", NULL);
		panelUrl = m_recordAccessor->GetString("panel_url", NULL);
	} else {
		m_otherfriendCache = static_cast<SceInt32>(
			m_recordAccessor->GetInt64("otherfriend_is_cache", 0));
		if (m_otherfriendCache != 0) {
			SceInt64 colVal = m_recordAccessor->GetInt64("otherfriend_color", 0);
			color = (colVal != 0) ? static_cast<SceUInt32>(colVal)
					      : kDefaultPanelColor;
			plusFlag = static_cast<SceInt32>(
				m_recordAccessor->GetInt64("otherfriend_plus", 0));
			avatarUrl = m_recordAccessor->GetString("otherfriend_avatarurl",
								NULL);
			panelUrl = m_recordAccessor->GetString("otherfriend_plateurl",
							       NULL);
		} else if (!m_fofEnqueued && npIdBlob != NULL &&
			   SceFriendFoFProfileManager::GetInstance() != NULL) {
			SceFriendFoFProfileManager::GetInstance()->EnqueueNpId(
				static_cast<const SceNpId *>(npIdBlob));
			m_fofEnqueued = true;
		}
	}

	paf::ui::ListItem *item = GetListItem();
	if (item != NULL) {
		paf::ui::Button *btn = FindButtonByHash(item, 0x80A718CCu);
		if (btn != NULL) {
			if (color != m_prevColor) {
				ApplyDrawObjColorRgba(btn, color, 1.0f);
				m_prevColor = color;
			}
			if (plusFlag != m_prevPlus) {
				paf::ui::Plane *plusPlane = FindPlaneByHash(btn, 0x6CD7B01Du);
				if (plusPlane != NULL) {
					if (plusFlag != 0) {
						paf::intrusive_ptr<paf::graph::Surface> pTex =
							GetPluginTexture(m_plugin,
									 kTexPsPlus);
						plusPlane->SetTexture(pTex);
						ShowWidgetNow(plusPlane);
					} else {
						HideWidgetNow(plusPlane);
					}
				}
				m_prevPlus = plusFlag;
			}

			paf::ui::Plane *blockedPlane = FindPlaneByHash(btn, 0xA81D3312u);
			paf::ui::Text *nameText = FindTextByHash(btn, 0x6EADF519u);
			if (playerType == 5) {
				ShowWidgetNow(blockedPlane);
				if (nameText != NULL) {
					nameText->SetPos(
						paf::math::v4(-210.0f,
							      nameText->m_pos.extract_y(),
							      0.0f, 0.0f),
						NULL, 0x10000, 0, 0.0f, NULL, NULL);
				}
			} else {
				HideWidgetNow(blockedPlane);
			}

			if (nameText != NULL && onlineId != NULL)
				nameText->SetString(Utf8ToWString(onlineId));

			paf::ui::Text *dateText = FindTextByHash(btn, 0xB2D95A40u);
			if (dateText != NULL && dateStr != NULL) {
				dateText->SetString(
					FormatRfc3339LocalTime(m_plugin, dateStr));
			}

			paf::ui::Text *titleText = FindTextByHash(btn, 0xC0CB5D1Fu);
			if (titleText != NULL) {
				const char *srcTitle =
					(longTitle != NULL && longTitle[0] != '\0')
						? longTitle
						: shortTitle;
				paf::wstring titleWide = Utf8ToWString(srcTitle);
				ReplaceNewlinesWithSpaces(titleWide);
				titleText->SetString(titleWide);
				titleText->SetLayoutAttribute(
					static_cast<paf::graph::TextLayoutAttribute>(15),
					true);
				titleText->SetAdjust(titleText->m_adjust_x, 2,
						     titleText->m_adjust_z);
			}

			if (avatarUrl != NULL && avatarUrl[0] != '\0') {
				if (sce_paf_strncmp(avatarUrl, m_avatarPath, 0x7Fu) != 0) {
					EnqueueImageLoadJob(
						m_accessorJobSlots, 1, 3, avatarUrl,
						paf::ui::filelist::Manager::GetJobQueue(
							paf::ui::filelist::Manager::QUEUE_TYPE_NORMAL));
				}
			} else {
				paf::ui::Plane *avatar = FindPlaneByHash(btn, 0xF6D9DF06u);
				if (avatar != NULL) {
					paf::intrusive_ptr<paf::graph::Surface> defTex =
						GetPluginTexture(m_plugin,
								 kTexDefaultAvatar);
					avatar->SetTexture(defTex);
					ShowWidgetNow(avatar);
				}
			}

			if (panelUrl != NULL && panelUrl[0] != '\0' &&
			    sce_paf_strncmp(panelUrl, m_panelPath, 0x80u) != 0) {
				EnqueueImageLoadJob(
					m_accessorJobSlots, 4, 5, panelUrl,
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

/* 0x8101cb64 */
void HistoryMeDBVisualizer::OnAvatarReady(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
			  void *userdata)
{
	(void)type;
	(void)e;
	(void)userdata;
	ShowWidgetNow(static_cast<paf::ui::Widget *>(self));
}

/* 0x8101cba8 */
void HistoryMeDBVisualizer::OnAvatarError(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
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

/* 0x8101cca8 */
void HistoryMeDBVisualizer::OnPanelReady(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
			 void *userdata)
{
	(void)type;
	(void)e;
	paf::ui::Widget *w = static_cast<paf::ui::Widget *>(self);
	HistoryMeDBVisualizer *vis = static_cast<HistoryMeDBVisualizer *>(userdata);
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

/* 0x8101ce58 */
void HistoryMeDBVisualizer::OnClick(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userdata)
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
	if (vis.get() == NULL || !vis->IsInherit(kVisHistoryMe))
		return;
	HistoryMeDBVisualizer *hm = static_cast<HistoryMeDBVisualizer *>(vis.get());
	if (hm->m_recordAccessor.get() == NULL || hm->m_plugin == NULL)
		return;
	const void *npIdBlob = hm->m_recordAccessor->GetBlob("sce_np_id", NULL);
	if (npIdBlob == NULL)
		return;
	SceNpId npId;
	sce_paf_memcpy(&npId, npIdBlob, sizeof(npId));

	ProfilePluginLauncher *launcher = ProfilePluginLauncher::GetInstance();
	if (launcher == NULL)
		return;
	if (hm->m_listKind == 7) {
		paf::ui::Scene *scene = hm->m_plugin->PageRoot(
			paf::IDParam(paf::s_empty_name, kPageHistoryMe));
		paf::ui::Widget *box = FindWidgetByHash(scene, kWidgetListBoxHistory);
		launcher->ShowWithTransition(2, box, item->GetListView(), NULL, &npId, 7);
	} else if (hm->m_listKind == 6) {
		paf::ui::Scene *scene = hm->m_plugin->PageRoot(
			paf::IDParam(paf::s_empty_name, kPageHistorySelect));
		paf::ui::Widget *host = FindWidgetByHash(scene, kWidgetHistSelectHost);
		if (host != NULL)
			launcher->ScheduleSelectTimer(host, 0, &npId, 0.2f);
	}
}

} /* namespace fl_dlg */
