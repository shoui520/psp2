/*
 * SceFriendListDialogPlugin (vs0:sys/external/libcdlg_friendlist.suprx):
 * SubscribedDBVisualizer (0x81021d08..0x81024b04).
 */
#include "fl_icon_job.h"

namespace fl_dlg {

namespace {

/* 0x81021d2c */
__attribute__((noinline)) static paf::string BuildSubscribedColumns()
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
	cols += "friend_req_received_date";
	cols += ", ";
	cols += "panel_url";
	cols += ", ";
	cols += "msg_flg";
	return cols;
}

} /* namespace */

SubscribedDBVisualizer::SubscribedDBVisualizer(
	paf::ui::Widget *parent, paf::Plugin *plugin,
	paf::intrusive_ptr<filelist::DBRecordAccessor> accessor)
	: filelist::DBVisualizer(parent, plugin,
				 paf::IDParam(paf::s_empty_name, 0x3E651FD7u),
				 paf::IDParam(paf::s_empty_name, 0xB5A41800u),
				 accessor),
	  m_parentWidget(parent),
	  m_subPlugin(plugin),
	  m_panelCacheImage()
{
	sce_paf_memset(m_avatarPath, 0, sizeof(m_avatarPath));
	sce_paf_memset(m_panelPath, 0, sizeof(m_panelPath));

	paf::ui::ListItem *item = GetListItem();
	if (item != NULL) {
		item->SetColor(paf::math::v4(1.0f, 1.0f, 1.0f, 1.0f),
			       NULL, 0x10001, 0, 0.0f, NULL, NULL);
		paf::ui::Button *btn = FindButtonByHash(item, 0x7F419E8Au);
		if (btn != NULL) {
			ApplyDefaultButtonHitBox(btn);
			ApplyDefaultDrawObjGrey(btn);
			HideWidgetNow(FindPlaneByHash(btn, 0x4A5C153Eu));
			HideWidgetNow(FindPlaneByHash(btn, 0xD2C775D3u));
			HideWidgetNow(FindPlaneByHash(btn, 0x49F01AD7u));
			HideWidgetNow(FindButtonByHash(btn, 0x849FF3FCu));
			HideWidgetNow(FindWidgetByHash(btn, 0x368ED0CEu));
			AddChildEventCallback(
				paf::IDParam(paf::s_empty_name, 0x7F419E8Au),
				kEvDecide, OnRowClick, this);
		}
	}

	paf::string cols = BuildSubscribedColumns();
	RequestUpdate(cols);
}

SubscribedDBVisualizer::~SubscribedDBVisualizer() {}

bool SubscribedDBVisualizer::IsInherit(const char *type) const
{
	if (type == kVisSubscribed)
		return true;
	return filelist::DBVisualizer::IsInherit(type);
}

const char *SubscribedDBVisualizer::GetTypeName() const { return kVisSubscribed; }

/* 0x81022a54 */
void SubscribedDBVisualizer::Stop()
{
	CancelJobSlot(m_accessorJobSlots, 1);
	CancelJobSlot(m_accessorJobSlots, 2);
	CancelJobSlot(m_accessorJobSlots, 3);
	CancelJobSlot(m_accessorJobSlots, 4);
	filelist::DBVisualizer::Stop();
}

/* 0x81023dee */
void SubscribedDBVisualizer::OnAccessorUpdated()
{
	ApplyRecord();
	filelist::DBVisualizer::OnAccessorUpdated();
}

/* 0x81023dfe */
void SubscribedDBVisualizer::RequestRefresh()
{
	paf::string cols = BuildSubscribedColumns();
	RequestUpdate(cols);
}

/* 0x81023e0c */
void SubscribedDBVisualizer::OnAccessorJobRemoved(uint32_t slotIndex,
				  paf::common::SharedPtr<paf::job::JobItem> job)
{
	paf::ui::ListItem *item = GetListItem();
	if (item == NULL) {
		filelist::DBVisualizer::OnAccessorJobRemoved(slotIndex, job);
		return;
	}
	paf::ui::Button *btn = FindButtonByHash(item, 0x7F419E8Au);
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
			surf = GetPluginTexture(m_subPlugin, kTexDefaultAvatar);
		paf::ui::Plane *avatar = FindPlaneByHash(btn, 0x4A5C153Eu);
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
		paf::ui::Plane *avatar = FindPlaneByHash(btn, 0x4A5C153Eu);
		if (avatar != NULL) {
			if (cacheImg.get() != NULL) {
				avatar->SetDrawObjMaskBit(&cacheImg, 0, 0);
				avatar->AddEventCallback(kEvCacheImageReady,
							 OnAvatarReady, NULL);
				avatar->AddEventCallback(kEvCacheImageError,
							 OnAvatarError, m_subPlugin);
			} else {
				paf::intrusive_ptr<paf::graph::Surface> defTex =
					GetPluginTexture(m_subPlugin, kTexDefaultAvatar);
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
		paf::ui::Plane *panel = FindPlaneByHash(btn, 0xD2C775D3u);
		ApplyPanelSurfaceWithMask(panel, m_subPlugin, surf);
		break;
	}
	case 4: {
		if (job) {
			if (job->IsCanceled())
				return;
			m_panelCacheImage =
				static_cast<JobCacheImageLoad *>(job.get())->m_cacheImage;
		}
		paf::ui::Plane *panel = FindPlaneByHash(btn, 0xD2C775D3u);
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

/* 0x81022c4a */
__attribute__((noinline)) void SubscribedDBVisualizer::ApplyRecord()
{
	if (m_recordAccessor.get() == NULL)
		return;
	SceInt64 colorVal = m_recordAccessor->GetInt64("color", 0);
	(void)m_recordAccessor->GetInt64("player_type", 0);
	const char *tblOnlineId =
		m_recordAccessor->GetString("tbl_game_psn_players_online_id", NULL);
	const char *onlineId = m_recordAccessor->GetString("online_id", NULL);
	const char *avatarUrl = m_recordAccessor->GetString("avatar_url", NULL);
	const char *recvDate =
		m_recordAccessor->GetString("friend_req_received_date", NULL);
	const char *panelUrl = m_recordAccessor->GetString("panel_url", NULL);
	SceInt64 msgFlag = m_recordAccessor->GetInt64("msg_flg", 0);

	paf::ui::ListItem *item = GetListItem();
	if (item != NULL) {
		paf::ui::Button *btn = FindButtonByHash(item, 0x7F419E8Au);
		if (btn != NULL) {
			paf::ui::Button *actionBtn = FindButtonByHash(btn, 0x849FF3FCu);
			paf::ui::Widget *badge = FindWidgetByHash(btn, 0x368ED0CEu);
			if (actionBtn != NULL) {
				if (msgFlag == 2) {
					actionBtn->AddEventCallback(
						kEvDecide, OnOpenMessageClick, NULL);
					actionBtn->SetString(
						GetPluginString(m_subPlugin,
								kStrActionOpenMsg));
					ShowWidgetNow(actionBtn);
					HideWidgetNow(badge);
				} else if (msgFlag == 1) {
					actionBtn->AddEventCallback(
						kEvDecide, OnAcceptClick, NULL);
					actionBtn->SetString(
						GetPluginString(m_subPlugin,
								kStrActionAccept));
					ShowWidgetNow(actionBtn);
					HideWidgetNow(badge);
				} else {
					HideWidgetNow(actionBtn);
					ShowWidgetNow(badge);
				}
			}

			if (panelUrl != NULL &&
			    sce_paf_strncmp(panelUrl, m_panelPath, 0x80u) != 0) {
				EnqueueImageLoadJob(
					m_accessorJobSlots, 3, 4, panelUrl,
					paf::ui::filelist::Manager::GetJobQueue(
						paf::ui::filelist::Manager::QUEUE_TYPE_NORMAL));
			}

			item->SetColor(paf::math::v4(1.0f, 1.0f, 1.0f, 1.0f),
				       NULL, 0x10001, 0, 0.0f, NULL, NULL);
			SceUInt32 rgba = (colorVal != 0)
						 ? static_cast<SceUInt32>(colorVal)
						 : kDefaultPanelColor;
			ApplyDrawObjColorRgba(btn, rgba, 1.0f);

			paf::ui::Plane *newPlane = FindPlaneByHash(btn, 0x49F01AD7u);
			if (newPlane != NULL) {
				bool isNew = false;
				if (recvDate != NULL) {
					paf::rtc::Tick reqTick;
					paf::rtc::Tick lastTick;
					reqTick = 0;
					lastTick = 0;
					if (paf::rtc::ParseRFC3339(&reqTick,
								   recvDate) == 0 &&
					    AppGetLastSubscribedTick(&lastTick) == 0 &&
					    reqTick > lastTick) {
						isNew = true;
					}
				}
				if (isNew) {
					paf::intrusive_ptr<paf::graph::Surface> nTex =
						GetPluginTexture(m_subPlugin,
								 kTexSubscribedNew);
					newPlane->SetTexture(nTex);
					ShowWidgetNow(newPlane);
				} else {
					HideWidgetNow(newPlane);
				}
			}

			paf::ui::Text *nameText = FindTextByHash(btn, 0xC688EB05u);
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
				paf::ui::Plane *avatar = FindPlaneByHash(btn, 0x4A5C153Eu);
				if (avatar != NULL) {
					paf::intrusive_ptr<paf::graph::Surface> defTex =
						GetPluginTexture(m_subPlugin,
								 kTexDefaultAvatar);
					avatar->SetTexture(defTex);
					ShowWidgetNow(avatar);
				}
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

/* 0x8102460c */
void SubscribedDBVisualizer::OnAvatarReady(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
			  void *userdata)
{
	(void)type;
	(void)e;
	(void)userdata;
	ShowWidgetNow(static_cast<paf::ui::Widget *>(self));
}

/* 0x81024650 */
void SubscribedDBVisualizer::OnAvatarError(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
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

/* 0x81024750 */
void SubscribedDBVisualizer::OnPanelReady(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
			 void *userdata)
{
	(void)type;
	(void)e;
	paf::ui::Widget *w = static_cast<paf::ui::Widget *>(self);
	SubscribedDBVisualizer *vis = static_cast<SubscribedDBVisualizer *>(userdata);
	if (w == NULL)
		return;
	ShowWidgetNow(w);
	if (vis != NULL && vis->m_panelCacheImage.get() != NULL) {
		paf::intrusive_ptr<paf::graph::Surface> surf =
			vis->m_panelCacheImage->GetImage();
		if (surf.get() != NULL) {
			w->SetTexture(surf, 0, 0);
			paf::intrusive_ptr<paf::graph::Surface> mask =
				GetPluginTexture(vis->m_subPlugin, kTexPanelMask);
			w->SetTexture(mask, 0, 1);
		}
	}
}

/* 0x8102489e */
void SubscribedDBVisualizer::OnRowClick(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
		       void *userdata)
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
	if (vis.get() == NULL || !vis->IsInherit(kVisSubscribed))
		return;
	SubscribedDBVisualizer *sv = static_cast<SubscribedDBVisualizer *>(vis.get());
	if (sv->m_recordAccessor.get() == NULL)
		return;
	if (sv->m_recordAccessor->GetInt64("msg_flg", 0) == 0)
		return;
	const void *npIdBlob = sv->m_recordAccessor->GetBlob("sce_np_id", NULL);
	if (npIdBlob == NULL)
		return;
	ProfilePluginLauncher *launcher = ProfilePluginLauncher::GetInstance();
	ContactsPageStack *stack = ContactsPageStack::GetInstance();
	if (launcher != NULL && stack != NULL) {
		stack->ShowBusyOverlay();
		if (launcher->ShowLocal(static_cast<const SceNpId *>(npIdBlob)) < 0)
			stack->HideBusyOverlay();
	}
}

/* 0x81024982 */
void SubscribedDBVisualizer::OnAcceptClick(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
			  void *userdata)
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
	if (vis.get() == NULL || !vis->IsInherit(kVisSubscribed))
		return;
	SubscribedDBVisualizer *sv = static_cast<SubscribedDBVisualizer *>(vis.get());
	if (sv->m_recordAccessor.get() == NULL)
		return;
	const void *npIdBlob = sv->m_recordAccessor->GetBlob("sce_np_id", NULL);
	if (npIdBlob != NULL && ProfilePluginLauncher::GetInstance() != NULL)
		ProfilePluginLauncher::GetInstance()->AcceptFriend(
			static_cast<const SceNpId *>(npIdBlob));
}

/* 0x81024a0a */
void SubscribedDBVisualizer::OnOpenMessageClick(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
			       void *userdata)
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
	if (vis.get() == NULL || !vis->IsInherit(kVisSubscribed))
		return;
	SubscribedDBVisualizer *sv = static_cast<SubscribedDBVisualizer *>(vis.get());
	if (sv->m_recordAccessor.get() == NULL)
		return;
	const void *npIdBlob = sv->m_recordAccessor->GetBlob("sce_np_id", NULL);
	if (npIdBlob != NULL && ProfilePluginLauncher::GetInstance() != NULL)
		ProfilePluginLauncher::GetInstance()->OpenMessage(
			static_cast<const SceNpId *>(npIdBlob));
}

} /* namespace fl_dlg */
