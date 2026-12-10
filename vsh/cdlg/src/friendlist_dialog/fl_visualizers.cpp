/*
 * SceFriendListDialogPlugin (vs0:sys/external/libcdlg_friendlist.suprx):
 * FolderDBCellSource, JobGetMeInfo, MeVisualizer, SubscribedFolderVisualizer,
 * FriendDBVisualizer, DBCountIterator/Factory, and their VisualizerFactories
 * (0x810101a8..0x81018f50, 0x81042410..0x810429a4).
 */
#include "fl_icon_job.h"

namespace fl_dlg {

namespace {

/* Shared factory cell sizes matching Sony's 3 static v4 initializers in 0x81010a64 */
static const paf::math::v4 kFriendRowSize(960.0f, 80.0f, 0.0f, 0.0f);
static const paf::math::v4 kMeRowSize(960.0f, 80.0f, 0.0f, 0.0f);
static const paf::math::v4 kSubscribedFolderRowSize(960.0f, 80.0f, 0.0f, 0.0f);

/* Subscribed folder initial auto-open state (0x81069140 / 0x810691b8) */
static bool s_folderStateChecked = false;
static bool s_folderAutoOpenDone = false;

/* 328B NP profile payload returned by SceNpManager_E45E4003 */
struct MeProfilePayload {
	SceNpId npId;         /* +0x00 (36B) */
	char onlineId[20];    /* +0x24 (20B) */
	char avatarUrl[128];  /* +0x38 (128B) */
	SceUInt32 color;      /* +0xB8 (4B) */
	SceInt32 panelType;   /* +0xBC (4B) */
	SceInt32 reserved;    /* +0xC0 (4B) */
	char panelUrl[128];   /* +0xC4 (128B) */
	SceUInt32 tail;       /* +0x144 (4B) */
};
typedef char MeProfilePayloadSize[sizeof(MeProfilePayload) == 328 ? 1 : -1];

/* 360B JobGetMeInfo (vtable 0x81066e2c) */
class JobGetMeInfo : public paf::common::SlotJobItem {
public:
	JobGetMeInfo()
		: paf::common::SlotJobItem("JobGetMeInfo", NULL)
	{
		sce_paf_memset(&m_profile, 0, sizeof(m_profile));
	}

	virtual ~JobGetMeInfo() {}

	/* 0x810498b0 */
	virtual int32_t Run()
	{
		return SceNpManager_E45E4003(
			reinterpret_cast<NpManagerAccountInfo *>(&m_profile));
	}

	MeProfilePayload m_profile;
};
typedef char JobGetMeInfoSize[sizeof(JobGetMeInfo) == 360 ? 1 : -1];

/* --- 1. MeVisualizer (380B, 0x81010b08..0x8101422e, vtable 0x81066d2c) --- */
class MeVisualizer : public filelist::BasicVisualizer {
public:
	static const char *TypeName() { return kVisMe; }

	/* 0x81010ebc */
	MeVisualizer(paf::ui::Widget *parent, paf::Plugin *plugin)
		: filelist::BasicVisualizer(parent, plugin,
					    paf::IDParam(paf::s_empty_name, 0x33A6BC5Eu),
					    paf::IDParam(paf::s_empty_name, 0x95B0D92Au)),
		  m_parentWidget(parent),
		  m_userdata(NULL),
		  m_presenceHandle(-1),
		  m_activityHandle(-1),
		  m_jobSlots(),
		  m_panelCacheImage()
	{
		sce_paf_memset(&m_npId, 0, sizeof(m_npId));
		sce_paf_memset(m_avatarPath, 0, sizeof(m_avatarPath));
		sce_paf_memset(m_panelPath, 0, sizeof(m_panelPath));
		m_jobSlots.SetRemovedFunction(OnJobRemovedBridge, this);

		paf::ui::ListItem *item = GetListItem();
		if (item == NULL)
			return;
		paf::ui::Button *btn = FindButtonByHash(item, 0xAA9450B3u);
		if (btn == NULL)
			return;

		paf::wstring displayName;
		SceInt32 initialStatus = 0;
		MeActivityInfo initialActivity;
		sce_paf_memset(&initialActivity, 0, sizeof(initialActivity));

		ApplyDefaultButtonHitBox(btn);

		if (IsAccountSignedIn()) {
			paf::common::SharedPtr<paf::job::JobItem> job(new JobGetMeInfo());
			m_jobSlots.Enqueue(
				0,
				paf::ui::filelist::Manager::GetJobQueue(
					paf::ui::filelist::Manager::QUEUE_TYPE_FAST),
				job);
			m_presenceHandle = RegisterMePresenceObserver(&initialStatus,
								      OnPresenceChanged, this);
			m_activityHandle = RegisterMeActivityObserver(&initialActivity,
								      OnActivityChanged, this);
			RegisterClockJumpCallback(OnClockJump, this);
			ApplyDefaultDrawObjGrey(btn);
		} else {
			paf::string regName;
			if (GetRegMgrKeyString(kRegSystemCategory, kRegUsernameKey, regName) == SCE_OK)
				displayName = Utf8ToWString(regName.c_str());
			paf::intrusive_ptr<paf::graph::Surface> bgTex =
				GetPluginTexture(m_plugin, kTexMeOfflineBg);
			btn->SetTexture(bgTex);
			btn->SetColor(paf::math::v4(1.0f, 1.0f, 1.0f, 1.0f),
				      NULL, 0x10001, 0, 0.0f, NULL, NULL);
		}

		paf::ui::Plane *panelPlane = FindPlaneByHash(btn, 0x2E42D1B8u);
		HideWidgetNow(panelPlane);

		item->SetColor(paf::math::v4(1.0f, 1.0f, 1.0f, 1.0f),
			       NULL, 0x10001, 0, 0.0f, NULL, NULL);

		int isPlus = 0;
		if (SceNpManager_BF8921C8(&isPlus) < 0)
			isPlus = 0;

		paf::ui::Plane *badgePlane = FindPlaneByHash(btn, 0x6F214EA1u);
		if (badgePlane != NULL) {
			paf::intrusive_ptr<paf::graph::Surface> badgeTex =
				GetPluginTexture(m_plugin, kTexMeBadge);
			badgePlane->SetTexture(badgeTex);
			badgePlane->SetPos(paf::math::v4(isPlus != 0 ? -396.0f : -360.0f,
							 0.0f, 0.0f, 0.0f),
					   NULL, 0x10000, 0, 0.0f, NULL, NULL);
		}

		paf::ui::Plane *plusPlane = FindPlaneByHash(btn, 0xF7F5FD94u);
		if (plusPlane != NULL) {
			if (isPlus != 0) {
				paf::intrusive_ptr<paf::graph::Surface> plusTex =
					GetPluginTexture(m_plugin, kTexPsPlus);
				plusPlane->SetTexture(plusTex);
			} else {
				HideWidgetNow(plusPlane);
			}
		}

		paf::ui::Plane *statusPlane = FindPlaneByHash(btn, 0x8B3F74B0u);
		if (statusPlane != NULL) {
			UpdateOnlineStatus(initialStatus);
			if (!IsAccountSignedIn())
				HideWidgetNow(statusPlane);
		}

		paf::ui::Plane *avatarPlane = FindPlaneByHash(btn, 0x78B66D95u);
		if (avatarPlane != NULL) {
			if (IsAccountSignedIn()) {
				HideWidgetNow(avatarPlane);
			} else {
				paf::intrusive_ptr<paf::graph::Surface> defTex =
					GetPluginTexture(m_plugin, kTexDefaultAvatar);
				if (defTex.get() != NULL) {
					avatarPlane->SetTexture(defTex);
					ShowWidgetNow(avatarPlane);
				}
			}
		}

		paf::ui::Text *nameText = FindTextByHash(btn, 0xEBA56501u);
		if (nameText != NULL) {
			nameText->SetString(displayName);
			if (!IsAccountSignedIn()) {
				nameText->SetPos(paf::math::v4(-210.0f, 0.0f, 0.0f, 0.0f),
						 NULL, 0x10000, 0, 0.0f, NULL, NULL);
				nameText->SetAlign(nameText->m_align_x, 0, nameText->m_align_z,
						   NULL);
			}
		}

		paf::ui::Text *activityText = FindTextByHash(btn, 0x4297D0F3u);
		paf::ui::Plane *gameIconPlane = FindPlaneByHash(btn, 0x356A8063u);
		paf::wstring actWide = Utf8ToWString(initialActivity.title);
		ReplaceNewlinesWithSpaces(actWide);
		if (activityText != NULL) {
			activityText->SetString(actWide);
			activityText->SetLayoutAttribute(
				static_cast<paf::graph::TextLayoutAttribute>(15), true);
			activityText->SetAdjust(activityText->m_adjust_x, 2,
						activityText->m_adjust_z);
			ShowWidgetNow(activityText);
			if (gameIconPlane != NULL) {
				paf::intrusive_ptr<paf::graph::Surface> gameTex =
					GetPluginTexture(m_plugin, kTexGameIcon);
				gameIconPlane->SetTexture(gameTex);
				if (!actWide.empty())
					ShowWidgetNow(gameIconPlane);
				else
					HideWidgetNow(gameIconPlane);
			}
		}

		HideWidgetNow(FindPlaneByHash(btn, 0xE91B8390u));
		HideWidgetNow(FindTextByHash(btn, 0x8EAE6A23u));

		AddChildEventCallback(paf::IDParam(paf::s_empty_name, 0xAA9450B3u),
				      kEvDecide, OnClick, this);
	}

	virtual ~MeVisualizer() {}

	virtual bool IsInherit(const char *type) const
	{
		if (type == kVisMe)
			return true;
		return filelist::BasicVisualizer::IsInherit(type);
	}

	virtual const char *GetTypeName() const { return kVisMe; }

	/* 0x81011f9a */
	virtual void Stop()
	{
		paf::ui::ListItem *item = GetListItem();
		if (item != NULL) {
			paf::ui::Widget *btn = FindWidgetByHash(item, 0xAA9450B3u);
			if (btn != NULL)
				UnregisterMeTrophyWidgetObserver(btn);
		}
		CancelJobSlot(m_jobSlots, 1);
		CancelJobSlot(m_jobSlots, 2);
		CancelJobSlot(m_jobSlots, 3);
		CancelJobSlot(m_jobSlots, 4);
		if (m_presenceHandle != -1)
			UnregisterMePresenceObserver(m_presenceHandle);
		if (m_activityHandle != -1)
			UnregisterMeActivityObserver(m_activityHandle);
		UnregisterClockJumpCallback(OnClockJump, this);
		m_jobSlots.CancelAll();
		filelist::BasicVisualizer::Stop();
	}

	/* 0x81012fa6 (virtual slot 14) */
	virtual void OnJobRemoved(uint32_t slotIndex,
				  paf::common::SharedPtr<paf::job::JobItem> job)
	{
		paf::ui::ListItem *item = GetListItem();
		if (item == NULL)
			return;
		paf::ui::Button *btn = FindButtonByHash(item, 0xAA9450B3u);
		if (btn == NULL)
			return;

		switch (slotIndex) {
		case 0: {
			JobGetMeInfo *meJob = static_cast<JobGetMeInfo *>(job.get());
			if (meJob == NULL)
				return;
			sce_paf_memcpy(&m_npId, &meJob->m_profile.npId, sizeof(m_npId));

			SceUInt32 color = kDefaultPanelColor;
			if (meJob->m_profile.panelType == 1) {
				color = meJob->m_profile.color;
			} else if (meJob->m_profile.panelType == 2) {
				color = meJob->m_profile.color;
				if (sce_paf_strncmp(meJob->m_profile.panelUrl, m_panelPath, 0x7Fu) != 0) {
					EnqueueImageLoadJob(
						m_jobSlots, 3, 4, meJob->m_profile.panelUrl,
						paf::ui::filelist::Manager::GetJobQueue(
							paf::ui::filelist::Manager::QUEUE_TYPE_NORMAL));
				}
			}

			item->SetColor(paf::math::v4(1.0f, 1.0f, 1.0f, 1.0f),
				       NULL, 0x10001, 0, 0.0f, NULL, NULL);
			ApplyDrawObjColorRgba(btn, color, 1.0f);

			paf::ui::Plane *trophyPlane = FindPlaneByHash(btn, 0xE91B8390u);
			if (trophyPlane != NULL) {
				paf::intrusive_ptr<paf::graph::Surface> tTex =
					GetPluginTexture(m_plugin, kTexTrophyIcon);
				trophyPlane->SetTexture(tTex);
				ShowWidgetNow(trophyPlane);
			}

			if (IsTrophyObserverEnabled() != 0) {
				MeTrophySummary summary;
				paf::rtc::Tick tick;
				GetMeTrophySummary(&summary, &tick);
				RegisterMeTrophyWidgetObserver(btn, &m_npId, &tick,
							       OnTrophyUpdated, this);
				paf::ui::Text *lvlText = FindTextByHash(btn, 0x8EAE6A23u);
				if (lvlText != NULL) {
					SceInt32 lvl = (summary.level > 999) ? 999 : summary.level;
					wchar_t buf[4];
					sce_paf_memset(buf, 0, sizeof(buf));
					sce_paf_swprintf(buf, 4, L"%d", lvl);
					lvlText->SetString(paf::wstring(buf));
					ShowWidgetNow(lvlText);
				}
			} else {
				paf::ui::Text *lvlText = FindTextByHash(btn, 0x8EAE6A23u);
				if (lvlText != NULL) {
					wchar_t buf[4];
					sce_paf_memset(buf, 0, sizeof(buf));
					sce_paf_swprintf(buf, 4, L"%d", 1);
					lvlText->SetString(paf::wstring(buf));
					ShowWidgetNow(lvlText);
				}
			}

			paf::ui::Plane *avatarPlane = FindPlaneByHash(btn, 0x78B66D95u);
			if (avatarPlane != NULL) {
				if (meJob->m_profile.avatarUrl[0] != '\0') {
					if (sce_paf_strncmp(meJob->m_profile.avatarUrl,
							    m_avatarPath, 0x7Fu) != 0) {
						EnqueueImageLoadJob(
							m_jobSlots, 1, 2,
							meJob->m_profile.avatarUrl,
							paf::ui::filelist::Manager::GetJobQueue(
								paf::ui::filelist::Manager::QUEUE_TYPE_NORMAL));
					}
				} else {
					paf::intrusive_ptr<paf::graph::Surface> defTex =
						GetPluginTexture(m_plugin, kTexDefaultAvatar);
					if (defTex.get() != NULL) {
						avatarPlane->SetTexture(defTex);
						ShowWidgetNow(avatarPlane);
					}
				}
			}

			paf::ui::Text *nameText = FindTextByHash(btn, 0xEBA56501u);
			if (nameText != NULL)
				nameText->SetString(Utf8ToWString(meJob->m_profile.onlineId));

			sce_paf_strncpy(m_avatarPath, meJob->m_profile.avatarUrl, 0x7Fu);
			sce_paf_strncpy(m_panelPath, meJob->m_profile.panelUrl, 0x80u);
			break;
		}
		case 1: {
			paf::intrusive_ptr<paf::graph::Surface> surf;
			if (job) {
				JobImageLoad *imgJob = static_cast<JobImageLoad *>(job.get());
				surf = imgJob->m_surface;
			}
			if (surf.get() == NULL)
				surf = GetPluginTexture(m_plugin, kTexDefaultAvatar);
			paf::ui::Plane *avatarPlane = FindPlaneByHash(btn, 0x78B66D95u);
			if (avatarPlane != NULL && surf.get() != NULL) {
				avatarPlane->SetTexture(surf);
				ShowWidgetNow(avatarPlane);
			}
			break;
		}
		case 2: {
			paf::intrusive_ptr<paf::cache::CacheImageInterface> cacheImg;
			if (job) {
				if (job->IsCanceled())
					return;
				JobCacheImageLoad *cJob =
					static_cast<JobCacheImageLoad *>(job.get());
				cacheImg = cJob->m_cacheImage;
			}
			paf::ui::Plane *avatarPlane = FindPlaneByHash(btn, 0x78B66D95u);
			if (avatarPlane != NULL) {
				if (cacheImg.get() != NULL) {
					avatarPlane->SetDrawObjMaskBit(&cacheImg, 0, 0);
					avatarPlane->AddEventCallback(kEvCacheImageReady,
								      OnAvatarReady, NULL);
					avatarPlane->AddEventCallback(kEvCacheImageError,
								      OnAvatarError, m_plugin);
				} else {
					paf::intrusive_ptr<paf::graph::Surface> defTex =
						GetPluginTexture(m_plugin, kTexDefaultAvatar);
					avatarPlane->SetTexture(defTex);
					ShowWidgetNow(avatarPlane);
				}
			}
			break;
		}
		case 3: {
			paf::intrusive_ptr<paf::graph::Surface> surf;
			if (job) {
				if (job->IsCanceled())
					return;
				JobImageLoad *imgJob = static_cast<JobImageLoad *>(job.get());
				surf = imgJob->m_surface;
			}
			paf::ui::Plane *panelPlane = FindPlaneByHash(btn, 0x2E42D1B8u);
			ApplyPanelSurfaceWithMask(panelPlane, m_plugin, surf);
			break;
		}
		case 4: {
			if (job) {
				if (job->IsCanceled())
					return;
				JobCacheImageLoad *cJob =
					static_cast<JobCacheImageLoad *>(job.get());
				m_panelCacheImage = cJob->m_cacheImage;
			}
			paf::ui::Plane *panelPlane = FindPlaneByHash(btn, 0x2E42D1B8u);
			if (panelPlane != NULL && m_panelCacheImage.get() != NULL) {
				panelPlane->SetDrawObjMaskBit(&m_panelCacheImage, 0, 0);
				panelPlane->AddEventCallback(kEvCacheImageReady, OnPanelReady,
							     this);
			}
			break;
		}
		default:
			break;
		}
	}

	/* 0x81010b34 */
	void UpdateOnlineStatus(SceInt32 status)
	{
		paf::ui::ListItem *item = GetListItem();
		if (item == NULL)
			return;
		paf::ui::Button *btn = FindButtonByHash(item, 0xAA9450B3u);
		if (btn == NULL)
			return;
		paf::ui::Plane *plane = FindPlaneByHash(btn, 0x8B3F74B0u);
		if (plane == NULL)
			return;

		paf::intrusive_ptr<paf::graph::Surface> tex;
		if (status == 1)
			tex = GetPluginTexture(m_plugin, kTexOfflineGrey);
		else if (status == 2)
			tex = GetPluginTexture(m_plugin, kTexOnlineAway);
		else if (status == 3)
			tex = GetPluginTexture(m_plugin, kTexOnlineGreen);

		if (tex.get() != NULL) {
			plane->SetTexture(tex);
			ShowWidgetNow(plane);
		} else {
			HideWidgetNow(plane);
		}
	}

	/* 0x8101223c */
	void RefreshUsername()
	{
		if (IsAccountSignedIn())
			return;
		paf::ui::ListItem *item = GetListItem();
		if (item == NULL)
			return;
		paf::ui::Button *btn = FindButtonByHash(item, 0xAA9450B3u);
		if (btn == NULL)
			return;
		paf::wstring wideName;
		paf::string utf8Name;
		if (GetRegMgrKeyString(kRegSystemCategory, kRegUsernameKey, utf8Name) == SCE_OK)
			wideName = Utf8ToWString(utf8Name.c_str());
		paf::ui::Text *text = FindTextByHash(btn, 0xEBA56501u);
		if (text != NULL) {
			text->SetString(wideName);
			text->SetPos(paf::math::v4(-210.0f, 0.0f, 0.0f, 0.0f),
				     NULL, 0x10000, 0, 0.0f, NULL, NULL);
			text->SetAlign(text->m_align_x, 0, text->m_align_z, NULL);
		}
	}

	/* 0x810128b6 */
	__attribute__((noinline)) void UpdateActivity(const MeActivityInfo *activity)
	{
		paf::ui::ListItem *item = GetListItem();
		if (item == NULL)
			return;
		paf::ui::Button *btn = FindButtonByHash(item, 0xAA9450B3u);
		if (btn == NULL)
			return;
		paf::ui::Text *actText = FindTextByHash(btn, 0x4297D0F3u);
		paf::ui::Plane *gameIcon = FindPlaneByHash(btn, 0x356A8063u);

		if (activity != NULL) {
			paf::wstring wide = Utf8ToWString(activity->title);
			ReplaceNewlinesWithSpaces(wide);
			if (actText != NULL) {
				actText->SetString(wide);
				actText->SetLayoutAttribute(
					static_cast<paf::graph::TextLayoutAttribute>(15), true);
				actText->SetAdjust(actText->m_adjust_x, 2, actText->m_adjust_z);
				ShowWidgetNow(actText);
				if (gameIcon != NULL) {
					paf::intrusive_ptr<paf::graph::Surface> tex =
						GetPluginTexture(m_plugin, kTexGameIcon);
					gameIcon->SetTexture(tex);
					if (!wide.empty())
						ShowWidgetNow(gameIcon);
					else
						HideWidgetNow(gameIcon);
				}
			}
		} else {
			HideWidgetNow(actText);
			HideWidgetNow(gameIcon);
		}
	}

	/* 0x81012d10 */
	__attribute__((noinline)) void UpdateTrophyLevel(const MeTrophySummary *summary)
	{
		if (summary == NULL)
			return;
		paf::ui::ListItem *item = GetListItem();
		if (item == NULL)
			return;
		paf::ui::Button *btn = FindButtonByHash(item, 0xAA9450B3u);
		if (btn == NULL)
			return;
		paf::ui::Text *lvlText = FindTextByHash(btn, 0x8EAE6A23u);
		if (lvlText == NULL)
			return;
		SceInt32 lvl = (summary->level > 999) ? 999 : summary->level;
		wchar_t buf[4];
		sce_paf_memset(buf, 0, sizeof(buf));
		sce_paf_swprintf(buf, 4, L"%d", lvl);
		lvlText->SetString(paf::wstring(buf));
		ShowWidgetNow(lvlText);
	}

	/* 0x81012464 */
	static void OnClockJump(SceInt32 event, void *userdata)
	{
		(void)event;
		MeVisualizer *self = static_cast<MeVisualizer *>(userdata);
		if (self == NULL)
			return;
		paf::common::SharedPtr<paf::job::JobItem> job(new JobGetMeInfo());
		self->m_jobSlots.Enqueue(
			0,
			paf::ui::filelist::Manager::GetJobQueue(
				paf::ui::filelist::Manager::QUEUE_TYPE_FAST),
			job);
	}

	/* 0x8101256e */
	static void OnAvatarReady(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				  void *userdata)
	{
		(void)type;
		(void)e;
		(void)userdata;
		ShowWidgetNow(static_cast<paf::ui::Widget *>(self));
	}

	/* 0x810125b2 */
	static void OnAvatarError(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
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

	/* 0x810126b2 */
	static void OnPanelReady(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				 void *userdata)
	{
		(void)type;
		(void)e;
		paf::ui::Widget *w = static_cast<paf::ui::Widget *>(self);
		MeVisualizer *vis = static_cast<MeVisualizer *>(userdata);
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

	/* 0x810127e0 */
	static void OnClick(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userdata)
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
		if (vis.get() == NULL || !vis->IsInherit(kVisMe))
			return;
		MeVisualizer *me = static_cast<MeVisualizer *>(vis.get());
		if (IsAccountSignedIn() && sce_paf_strlen(me->m_npId.handle.data) == 0)
			return;
		ProfilePluginLauncher *launcher = ProfilePluginLauncher::GetInstance();
		ContactsPageStack *stack = ContactsPageStack::GetInstance();
		if (launcher != NULL && stack != NULL) {
			stack->ShowBusyOverlay();
			if (launcher->ShowMe(&me->m_npId) < 0)
				stack->HideBusyOverlay();
		}
	}

	/* 0x810128a6 */
	static void OnPresenceChanged(SceInt32 status, void *userdata)
	{
		MeVisualizer *self = static_cast<MeVisualizer *>(userdata);
		if (self != NULL)
			self->UpdateOnlineStatus(status);
	}

	/* 0x81012d00 */
	static void OnActivityChanged(const MeActivityInfo *activity, void *userdata)
	{
		MeVisualizer *self = static_cast<MeVisualizer *>(userdata);
		if (self != NULL)
			self->UpdateActivity(activity);
	}

	/* 0x81012ef0 */
	static void OnTrophyUpdated(const MeTrophySummary *summary, const paf::rtc::Tick *tick,
				    void *userdata)
	{
		(void)tick;
		MeVisualizer *self = static_cast<MeVisualizer *>(userdata);
		if (self != NULL)
			self->UpdateTrophyLevel(summary);
	}

	/* 0x81012f02 */
	static void OnJobRemovedBridge(uint32_t slotIndex,
				       paf::common::SharedPtr<paf::job::JobItem> job,
				       void *userdata)
	{
		MeVisualizer *self = static_cast<MeVisualizer *>(userdata);
		if (self != NULL)
			self->OnJobRemoved(slotIndex, job);
	}

	paf::ui::Widget *m_parentWidget;
	SceNpId m_npId;
	void *m_userdata;
	SceInt32 m_presenceHandle;
	SceInt32 m_activityHandle;
	paf::common::JobSlots m_jobSlots;
	paf::intrusive_ptr<paf::cache::CacheImageInterface> m_panelCacheImage;
	char m_avatarPath[127];
	char m_panelPath[128];
};
typedef char MeVisualizerSize[sizeof(MeVisualizer) == 380 ? 1 : -1];

/* --- 2. SubscribedFolderVisualizer (88B, 0x8101422e..0x81014a82, vtable 0x81066d70) --- */
class SubscribedFolderVisualizer : public filelist::DBVisualizer {
public:
	static const char *TypeName() { return kVisSubscribedFolder; }

	/* 0x81014252 */
	SubscribedFolderVisualizer(paf::ui::Widget *parent, paf::Plugin *plugin,
				   paf::intrusive_ptr<filelist::DBRecordAccessor> accessor);

	virtual ~SubscribedFolderVisualizer() {}

	virtual bool IsInherit(const char *type) const
	{
		if (type == kVisSubscribedFolder)
			return true;
		return filelist::DBVisualizer::IsInherit(type);
	}

	virtual const char *GetTypeName() const { return kVisSubscribedFolder; }

	/* 0x81014786 */
	virtual void OnAccessorUpdated()
	{
		paf::ui::ListItem *item = GetListItem();
		if (item != NULL) {
			SceInt64 cnt = (m_recordAccessor.get() != NULL)
					       ? m_recordAccessor->GetInt64("count", 0)
					       : 0;
			paf::ui::Button *btn = FindButtonByHash(item, 0x8A32EB06u);
			if (btn != NULL) {
				paf::ui::Text *cntText = FindTextByHash(btn, 0xDE61DBCAu);
				if (cntText != NULL) {
					char buf[8];
					sce_paf_snprintf(buf, 5, "%lld",
							 static_cast<long long>(cnt));
					paf::common::String cs(buf);
					cntText->SetString(cs.GetWString());
				}
			}
			SceInt32 state = 0;
			if (ContactsListController::GetInstance() != NULL)
				ContactsListController::GetInstance()->GetState(&state, NULL, NULL);
			ProfilePluginLauncher *launcher = ProfilePluginLauncher::GetInstance();
			if ((launcher == NULL || !launcher->m_launched) &&
			    item->GetListView() != NULL &&
			    item->GetListView()->IsInherit(paf::ui::FileList::TypeName())) {
				ShowWidgetNow(item->GetListView());
			}
		}
		filelist::DBVisualizer::OnAccessorUpdated();
	}

	/* 0x810149cc */
	static void OnClick(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userdata)
	{
		(void)type;
		(void)self;
		(void)e;
		(void)userdata;
		ContactsPageManager *pageMgr = ContactsPageManager::GetInstance();
		if (pageMgr != NULL) {
			paf::Plugin::PageOpenParam openParam;
			openParam.option = 0x91;
			pageMgr->OpenPage(paf::IDParam(paf::s_empty_name, kPageSubscribed),
					  openParam);
		}
	}

	paf::ui::Widget *m_parentWidget;
};
typedef char SubscribedFolderVisualizerSize[sizeof(SubscribedFolderVisualizer) == 88 ? 1 : -1];

SubscribedFolderVisualizer::SubscribedFolderVisualizer(
	paf::ui::Widget *parent, paf::Plugin *plugin,
	paf::intrusive_ptr<filelist::DBRecordAccessor> accessor)
	: filelist::DBVisualizer(parent, plugin,
				 paf::IDParam(paf::s_empty_name, 0x66B0E37Au),
				 paf::IDParam(paf::s_empty_name, 0xFE840A84u),
				 accessor),
	  m_parentWidget(parent)
{
	paf::ui::ListItem *item = GetListItem();
	if (item != NULL) {
		item->SetColor(paf::math::v4(1.0f, 1.0f, 1.0f, 1.0f),
			       NULL, 0x10001, 0, 0.0f, NULL, NULL);
		paf::ui::Button *btn = FindButtonByHash(item, 0x8A32EB06u);
		if (btn != NULL) {
			ApplyDefaultButtonHitBox(btn);
			paf::ui::Plane *iconPlane = FindPlaneByHash(btn, 0x916BB68Bu);
			if (iconPlane != NULL) {
				paf::intrusive_ptr<paf::graph::Surface> tex =
					GetPluginTexture(plugin, kTexSubscribedFolder);
				iconPlane->SetTexture(tex);
			}
			paf::ui::Text *titleText = FindTextByHash(btn, 0x310157C0u);
			if (titleText != NULL)
				titleText->SetString(
					GetPluginString(plugin, kStrSubscribedTitle));
			AddChildEventCallback(
				paf::IDParam(paf::s_empty_name, 0x8A32EB06u),
				kEvDecide, OnClick, this);
		}
	}
	paf::string cols("count");
	RequestUpdate(cols);
}

/* 0x8101077c */
static void OnSubscribedNoticeDialogClosed(int dialogId, int result, void *userdata)
{
	(void)userdata;
	SceCommonGuiDialog_BC311DC0(dialogId);
	if (result == 2 && ContactsPageManager::GetInstance() != NULL) {
		paf::Plugin::PageOpenParam openParam;
		openParam.option = 0x91;
		ContactsPageManager::GetInstance()->OpenPage(
			paf::IDParam(paf::s_empty_name, kPageSubscribed), openParam);
	}
}

/* --- 3 & 4. FriendDBVisualizer & FriendSelectDBVisualizer (408B, 0x81014a82..0x81019968) --- */

/* 0x81014aae */
__attribute__((noinline)) static paf::string BuildFriendColumns()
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
	cols += "online_status";
	cols += ", ";
	cols += "current_game_title";
	cols += ", ";
	cols += "current_game_title_id";
	cols += ", ";
	cols += "level";
	cols += ", ";
	cols += "updatetime";
	cols += ", ";
	cols += "plus";
	cols += ", ";
	cols += "panel_url";
	cols += ", ";
	cols += "platform_type";
	cols += ", ";
	cols += "game_presence_status";
	cols += ", ";
	cols += "system_party_room_type";
	return cols;
}

/* 0x81010a36 */
static void OnFriendVisualizerUpdated(filelist::DBVisualizer *visualizer, void *userdata)
{
	if (userdata == NULL || visualizer == NULL)
		return;
	if (!visualizer->IsInherit(FriendDBVisualizer::TypeName()))
		return;
	FriendDBVisualizerFactory *factory = static_cast<FriendDBVisualizerFactory *>(userdata);
	typedef void (*FriendUpdateFn)(filelist::DBVisualizer *, void *);
	FriendUpdateFn cb = reinterpret_cast<FriendUpdateFn>(factory->GetCallback());
	if (cb != NULL)
		cb(visualizer, factory->GetCallbackUserdata());
}

} /* namespace */

/* 0x81014aa4 */
__attribute__((noinline)) const char *FriendDBVisualizer::TypeName() { return kVisFriend; }

/* 0x8101569a */
__attribute__((noinline)) void FriendDBVisualizer::InitVisualizer()
{
	sce_paf_memset(&m_npId, 0, sizeof(m_npId));
	sce_paf_memset(m_avatarPath, 0, sizeof(m_avatarPath));
	sce_paf_memset(m_panelPath, 0, sizeof(m_panelPath));
	InitCommonWidgets(true);
	paf::string cols = BuildFriendColumns();
	RequestUpdate(cols);
}

/* 0x81015f30 */
__attribute__((noinline)) FriendDBVisualizer::FriendDBVisualizer(
	paf::ui::Widget *parent, paf::Plugin *plugin,
	const paf::IDParam &templateId,
	paf::intrusive_ptr<filelist::DBRecordAccessor> accessor,
	SceInt32 listKind)
	: filelist::DBVisualizer(parent, plugin, templateId,
				 paf::IDParam(paf::s_empty_name, 0x219BD06Au),
				 accessor),
	  m_parentWidget(parent),
	  m_clickCb(NULL),
	  m_clickUd(NULL),
	  m_listKind(listKind),
	  m_panelCacheImage(),
	  m_prevPlayerType(-2)
{
	InitVisualizer();
}

FriendDBVisualizer::~FriendDBVisualizer() {}

bool FriendDBVisualizer::IsInherit(const char *type) const
{
	if (type == TypeName())
		return true;
	return filelist::DBVisualizer::IsInherit(type);
}

const char *FriendDBVisualizer::GetTypeName() const { return TypeName(); }

/* 0x81016016 */
void FriendDBVisualizer::Stop()
{
	paf::ui::ListItem *item = GetListItem();
	if (item != NULL) {
		paf::ui::Widget *btn = FindWidgetByHash(item, 0x65BC308Du);
		if (btn != NULL)
			UnregisterFriendTrophyWidgetObserver(btn);
	}
	CancelJobSlot(m_accessorJobSlots, 1);
	CancelJobSlot(m_accessorJobSlots, 2);
	CancelJobSlot(m_accessorJobSlots, 3);
	CancelJobSlot(m_accessorJobSlots, 4);
	filelist::DBVisualizer::Stop();
}

/* 0x8101796a */
void FriendDBVisualizer::OnAccessorUpdated()
{
	ApplyRecord();
	filelist::DBVisualizer::OnAccessorUpdated();
}

/* 0x81017c24 */
void FriendDBVisualizer::RequestRefresh()
{
	paf::string cols = BuildFriendColumns();
	RequestUpdate(cols);
}

/* 0x81017988 */
void FriendDBVisualizer::OnAccessorJobRemoved(uint32_t slotIndex,
				  paf::common::SharedPtr<paf::job::JobItem> job)
{
	paf::ui::ListItem *item = GetListItem();
	if (item == NULL) {
		filelist::DBVisualizer::OnAccessorJobRemoved(slotIndex, job);
		return;
	}
	paf::ui::Button *btn = FindButtonByHash(item, 0x65BC308Du);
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
		paf::ui::Plane *avatar = FindPlaneByHash(btn, 0xDC401A27u);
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
		paf::ui::Plane *avatar = FindPlaneByHash(btn, 0xDC401A27u);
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
		paf::ui::Plane *panel = FindPlaneByHash(btn, 0x48EA3550u);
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
		paf::ui::Plane *panel = FindPlaneByHash(btn, 0x48EA3550u);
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

/* 0x810156b4 */
inline void FriendDBVisualizer::InitCommonWidgets(bool registerDecide)
{
	paf::ui::ListItem *item = GetListItem();
	if (item == NULL)
		return;
	item->SetColor(paf::math::v4(1.0f, 1.0f, 1.0f, 1.0f),
		       NULL, 0x10001, 0, 0.0f, NULL, NULL);
	paf::ui::Button *btn = FindButtonByHash(item, 0x65BC308Du);
	if (btn == NULL)
		return;
	ApplyDefaultButtonHitBox(btn);
	ApplyDefaultDrawObjGrey(btn);
	if (registerDecide) {
		AddChildEventCallback(paf::IDParam(paf::s_empty_name, 0x65BC308Du),
				      kEvDecide, OnClick, this);
	}
	HideWidgetNow(FindPlaneByHash(btn, 0xDC401A27u));
	HideWidgetNow(FindPlaneByHash(btn, 0x48EA3550u));
	HideWidgetNow(FindPlaneByHash(btn, 0xF24F76E1u));
	HideWidgetNow(FindPlaneByHash(btn, 0x6CD7B01Du));
	HideWidgetNow(FindPlaneByHash(btn, 0x6253EEAEu));
	HideWidgetNow(FindPlaneByHash(btn, 0x0320F59Fu));
	HideWidgetNow(FindTextByHash(btn, 0x963A6467u));
	HideWidgetNow(FindPlaneByHash(btn, 0xB7EE5233u));
	HideWidgetNow(FindTextByHash(btn, 0x15182698u));
}

/* 0x8101628c */
__attribute__((noinline)) void FriendDBVisualizer::ApplyRecord()
{
	if (m_recordAccessor.get() == NULL)
		return;
	SceInt64 colorVal = m_recordAccessor->GetInt64("color", 0);
	SceInt64 playerType = m_recordAccessor->GetInt64("player_type", 0);
	SceInt64 onlineStatus = m_recordAccessor->GetInt64("online_status", -1);
	SceInt64 level = m_recordAccessor->GetInt64("level", 0);
	SceInt64 plusFlag = m_recordAccessor->GetInt64("plus", 0);
	SceInt64 platformType = m_recordAccessor->GetInt64("platform_type", 0);
	SceInt64 gamePresStatus = m_recordAccessor->GetInt64("game_presence_status", 0);
	SceInt64 partyRoomType = m_recordAccessor->GetInt64("system_party_room_type", 0);

	const char *tblOnlineId =
		m_recordAccessor->GetString("tbl_game_psn_players_online_id", NULL);
	const char *onlineId = m_recordAccessor->GetString("online_id", NULL);
	const char *avatarUrl = m_recordAccessor->GetString("avatar_url", NULL);
	const char *panelUrl = m_recordAccessor->GetString("panel_url", NULL);
	const char *gameTitle = m_recordAccessor->GetString("current_game_title", NULL);
	const char *updateTime = m_recordAccessor->GetString("updatetime", NULL);
	const void *npIdBlob = m_recordAccessor->GetBlob("sce_np_id", NULL);
	if (npIdBlob != NULL)
		sce_paf_memcpy(&m_npId, npIdBlob, sizeof(m_npId));

	paf::ui::ListItem *item = GetListItem();
	if (item != NULL) {
		paf::ui::Button *btn = FindButtonByHash(item, 0x65BC308Du);
		if (btn != NULL) {
			if (playerType == 4 &&
			    (gamePresStatus == 1 || partyRoomType == 2)) {
				btn->SetGlowAnim(7, true);
			} else {
				btn->SetGlowAnim(0, true);
			}

			item->SetColor(paf::math::v4(1.0f, 1.0f, 1.0f, 1.0f),
				       NULL, 0x10001, 0, 0.0f, NULL, NULL);

			SceUInt32 rgba = (colorVal != 0)
						 ? static_cast<SceUInt32>(colorVal)
						 : kDefaultPanelColor;
			ApplyDrawObjColorRgba(btn, rgba, 1.0f);

			paf::ui::Text *onlineIdText = FindTextByHash(btn, 0xE5AD32EFu);
			if (onlineIdText != NULL) {
				if (tblOnlineId != NULL)
					onlineIdText->SetString(Utf8ToWString(tblOnlineId));
				else if (onlineId != NULL)
					onlineIdText->SetString(Utf8ToWString(onlineId));
			}

			paf::ui::Plane *statusPlane = FindPlaneByHash(btn, 0xF24F76E1u);
			if (statusPlane != NULL) {
				if (playerType == 4) {
					SceUInt32 stHash = kTexOnlineUnknown;
					if (onlineStatus == 2)
						stHash = kTexOnlineGreen;
					else if (onlineStatus == 1)
						stHash = kTexOnlineAway;
					else if (onlineStatus == 0)
						stHash = kTexOfflineGrey;
					paf::intrusive_ptr<paf::graph::Surface> stTex =
						GetPluginTexture(m_plugin, stHash);
					statusPlane->SetTexture(stTex);
					ShowWidgetNow(statusPlane);
				} else {
					HideWidgetNow(statusPlane);
				}
			}

			paf::ui::Plane *plusPlane = FindPlaneByHash(btn, 0x6CD7B01Du);
			if (plusPlane != NULL) {
				if (plusFlag != 0) {
					paf::intrusive_ptr<paf::graph::Surface> pTex =
						GetPluginTexture(m_plugin, kTexPsPlus);
					plusPlane->SetTexture(pTex);
					ShowWidgetNow(plusPlane);
				} else {
					HideWidgetNow(plusPlane);
				}
			}

			paf::ui::Text *gameText = FindTextByHash(btn, 0xB244DF22u);
			paf::ui::Plane *gameIcon = FindPlaneByHash(btn, 0x6253EEAEu);
			paf::ui::Plane *platPlane = FindPlaneByHash(btn, 0x0320F59Fu);
			paf::ui::Text *reqText = FindTextByHash(btn, 0x963A6467u);

			if (playerType == 2) {
				HideWidgetNow(gameText);
				HideWidgetNow(gameIcon);
				HideWidgetNow(platPlane);
				if (reqText != NULL) {
					reqText->SetString(
						GetPluginString(m_plugin, kStrPendingRequest));
					ShowWidgetNow(reqText);
				}
			} else {
				HideWidgetNow(reqText);
				paf::wstring gameWide = Utf8ToWString(gameTitle);
				ReplaceNewlinesWithSpaces(gameWide);
				if (gameText != NULL) {
					gameText->SetString(gameWide);
					gameText->SetLayoutAttribute(
						static_cast<paf::graph::TextLayoutAttribute>(15),
						true);
					gameText->SetAdjust(gameText->m_adjust_x, 2,
							    gameText->m_adjust_z);
					gameText->AddEventCallback(
						kEvLayoutUpdated,
						(platformType != 0) ? OnGameTitleLayoutWithPlat
								    : OnGameTitleLayoutNoPlat,
						btn);
					ShowWidgetNow(gameText);
				}
				if (gameIcon != NULL) {
					if (!gameWide.empty() && onlineStatus > 0) {
						paf::intrusive_ptr<paf::graph::Surface> gTex =
							GetPluginTexture(m_plugin,
									 kTexGameIcon);
						gameIcon->SetTexture(gTex);
						ShowWidgetNow(gameIcon);
					} else {
						HideWidgetNow(gameIcon);
					}
				}
				if (platPlane != NULL) {
					if (platformType == 1) {
						paf::intrusive_ptr<paf::graph::Surface> pTex =
							GetPluginTexture(m_plugin,
									 kTexPlatformVita);
						platPlane->SetTexture(pTex);
						platPlane->SetSize(
							paf::math::v4(82.0f, 22.0f, 0.0f, 0.0f),
							NULL, 0x10004, 0, 0.0f, NULL, NULL);
						ShowWidgetNow(platPlane);
					} else if (platformType == 2) {
						paf::intrusive_ptr<paf::graph::Surface> pTex =
							GetPluginTexture(m_plugin,
									 kTexPlatformPs3);
						platPlane->SetTexture(pTex);
						platPlane->SetSize(
							paf::math::v4(58.0f, 22.0f, 0.0f, 0.0f),
							NULL, 0x10004, 0, 0.0f, NULL, NULL);
						ShowWidgetNow(platPlane);
					} else {
						HideWidgetNow(platPlane);
					}
				}
			}

			paf::ui::Plane *trophyIcon = FindPlaneByHash(btn, 0xB7EE5233u);
			paf::ui::Text *trophyLvl = FindTextByHash(btn, 0x15182698u);
			if (playerType == 4) {
				if (trophyIcon != NULL) {
					paf::intrusive_ptr<paf::graph::Surface> tTex =
						GetPluginTexture(m_plugin, kTexTrophyIcon);
					trophyIcon->SetTexture(tTex);
					ShowWidgetNow(trophyIcon);
				}
				if (trophyLvl != NULL) {
					if (level <= 0) {
						trophyLvl->SetString(
							GetPluginString(m_plugin,
									kStrDashFallback));
					} else {
						SceInt64 clamped = (level > 999) ? 999 : level;
						trophyLvl->SetString(
							FormatSignedCount(clamped));
					}
					ShowWidgetNow(trophyLvl);
				}
				if (IsTrophyObserverEnabled() != 0 && updateTime != NULL) {
					paf::rtc::Tick tick;
					tick = 0;
					paf::rtc::ParseRFC3339(&tick, updateTime);
					RegisterFriendTrophyWidgetObserver(
						btn, &tick, OnTrophyNeedUpdate, this);
				}
			} else {
				HideWidgetNow(trophyIcon);
				HideWidgetNow(trophyLvl);
				UnregisterFriendTrophyWidgetObserver(btn);
			}

			if (avatarUrl != NULL) {
				if (sce_paf_strncmp(avatarUrl, m_avatarPath, 0x7Fu) != 0) {
					EnqueueImageLoadJob(
						m_accessorJobSlots, 1, 2, avatarUrl,
						paf::ui::filelist::Manager::GetJobQueue(
							paf::ui::filelist::Manager::QUEUE_TYPE_NORMAL));
				}
			} else {
				paf::ui::Plane *avatar = FindPlaneByHash(btn, 0xDC401A27u);
				if (avatar != NULL) {
					paf::intrusive_ptr<paf::graph::Surface> defTex =
						GetPluginTexture(m_plugin, kTexDefaultAvatar);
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

			m_prevPlayerType = playerType;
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

/* 0x8101844c */
void FriendDBVisualizer::OnGameTitleLayoutWithPlat(int32_t type, paf::ui::Handler *self,
				      paf::ui::Event *e, void *userdata)
{
	(void)type;
	(void)e;
	paf::ui::Widget *text = static_cast<paf::ui::Widget *>(self);
	paf::ui::Widget *btn = static_cast<paf::ui::Widget *>(userdata);
	if (text == NULL)
		return;
	text->DeleteEventCallback(kEvLayoutUpdated, OnGameTitleLayoutWithPlat, btn);
	float width = text->m_size.extract_x();
	if (width > 440.0f) {
		text->SetSize(paf::math::v4(440.0f, text->m_size.extract_y(), 0.0f, 0.0f),
			      NULL, 0x10004, 0, 0.0f, NULL, NULL);
		width = 440.0f;
	}
	if (btn != NULL) {
		paf::ui::Plane *plat = FindPlaneByHash(btn, 0x0320F59Fu);
		if (plat != NULL) {
			plat->SetPos(paf::math::v4(text->m_pos.extract_x() + width + 8.0f,
						   plat->m_pos.extract_y(), 0.0f, 0.0f),
				     NULL, 0x10000, 0, 0.0f, NULL, NULL);
		}
	}
}

/* 0x810187de */
void FriendDBVisualizer::OnGameTitleLayoutNoPlat(int32_t type, paf::ui::Handler *self,
				    paf::ui::Event *e, void *userdata)
{
	(void)type;
	(void)e;
	paf::ui::Widget *text = static_cast<paf::ui::Widget *>(self);
	text->DeleteEventCallback(kEvLayoutUpdated, OnGameTitleLayoutNoPlat, userdata);
	if (text != NULL && text->m_size.extract_x() > 440.0f) {
		text->SetSize(paf::math::v4(440.0f, text->m_size.extract_y(), 0.0f, 0.0f),
			      NULL, 0x10004, 0, 0.0f, NULL, NULL);
	}
}

/* 0x8101889c */
void FriendDBVisualizer::OnAvatarReady(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
			  void *userdata)
{
	(void)type;
	(void)e;
	(void)userdata;
	ShowWidgetNow(static_cast<paf::ui::Widget *>(self));
}

/* 0x810188e0 */
void FriendDBVisualizer::OnAvatarError(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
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

/* 0x810189e0 */
void FriendDBVisualizer::OnPanelReady(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
			 void *userdata)
{
	(void)type;
	(void)e;
	paf::ui::Widget *w = static_cast<paf::ui::Widget *>(self);
	FriendDBVisualizer *vis = static_cast<FriendDBVisualizer *>(userdata);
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

/* 0x81018b14 */
void FriendDBVisualizer::OnClick(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userdata)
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
	if (vis.get() == NULL || !vis->IsInherit(kVisFriend))
		return;
	FriendDBVisualizer *fv = static_cast<FriendDBVisualizer *>(vis.get());
	ProfilePluginLauncher *launcher = ProfilePluginLauncher::GetInstance();
	if (launcher == NULL || fv->m_plugin == NULL)
		return;

	if (fv->m_listKind == 5) {
		paf::ui::Scene *scene = fv->m_plugin->PageRoot(
			paf::IDParam(paf::s_empty_name, kPageHistorySelect));
		paf::ui::Widget *host = FindWidgetByHash(scene, kWidgetHistSelectHost);
		if (host != NULL)
			launcher->ScheduleSelectTimer(host, 0, &fv->m_npId, 0.2f);
	} else {
		paf::ui::Scene *scene = fv->m_plugin->PageRoot(
			paf::IDParam(paf::s_empty_name, kPageFriendList));
		paf::ui::Widget *box = FindWidgetByHash(scene, kWidgetListBoxMain);
		launcher->ShowWithTransition(2, box, item->GetListView(), NULL,
					     &fv->m_npId, fv->m_listKind);
	}
}

/* 0x81018f36 */
void FriendDBVisualizer::OnTrophyNeedUpdate(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
			       void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	FriendDBVisualizer *fv = static_cast<FriendDBVisualizer *>(userdata);
	if (fv != NULL) {
		const SceNpId *npId = static_cast<const SceNpId *>(
			fv->m_recordAccessor->GetBlob("sce_np_id", NULL));
		RequestFriendTrophyByNpId(npId);
	}
}


/* --- FolderDBCellSource (84B, 0x810101a8..0x81010358, vtable 0x81066c60) --- */

/* 0x810101ca */
__attribute__((noinline)) const char *FolderDBCellSource::TypeName()
{
	return kVisFolderCellSource;
}

/* 0x810101d4 */
FolderDBCellSource::FolderDBCellSource(
	paf::ui::FileList *fileList,
	paf::common::SharedPtr<filelist::DBVisualizerFactory> factory,
	paf::intrusive_ptr<filelist::DBIteratorFactory> iteratorFactory)
	: filelist::DBCellSource(factory, iteratorFactory),
	  m_fileList(fileList)
{
}

FolderDBCellSource::~FolderDBCellSource() {}

bool FolderDBCellSource::IsInherit(const char *type) const
{
	if (type == TypeName())
		return true;
	return filelist::DBCellSource::IsInherit(type);
}

const char *FolderDBCellSource::GetTypeName() const { return TypeName(); }

/* 0x81010298 */
void FolderDBCellSource::OnCountChanged()
{
	if (m_iterator.get() == NULL || m_iterator->GetCount() == 0) {
		if (ContactsListController::GetInstance() != NULL) {
			SceInt32 state = 0;
			ContactsListController::GetInstance()->GetState(&state, NULL, NULL);
			if (m_fileList != NULL)
				ShowWidgetNow(m_fileList);
		}
		if (m_visualizerFactory.get() != NULL) {
			s_folderAutoOpenDone = true;
			if (ContactsListController::GetInstance() != NULL)
				s_folderStateChecked = true;
		}
	}
}

/* --- DBCountIterator & DBCountIteratorFactory (0x81042410..0x810429a4) --- */

namespace {

/* 104B (0x68): DBListControlIterator + cached row count at +0x64 (vtable 0x810677e4) */
class DBCountRowidResult : public filelist::DBListControlIterator {
public:
	explicit DBCountRowidResult(const RowidAllocator &alloc)
		: filelist::DBListControlIterator(alloc)
	{
	}

	SceInt32 m_count;
};
typedef char DBCountRowidResultSize[sizeof(DBCountRowidResult) == 104 ? 1 : -1];

struct DBCountDisposeArg {
	DBCountRowidResult *result;
};

/* 0x8104d9d8 */
static void DBCountDisposerTaskFunc(void *arg)
{
	DBCountDisposeArg *disp = static_cast<DBCountDisposeArg *>(arg);
	if (disp->result != NULL)
		delete disp->result;
	delete disp;
}

struct DBCountSyncContext {
	filelist::DBSyncController *controller;
	DBCountRowidResult *result;
	SceInt32 newCount;
};

/* 0x8104d9f4 */
static void ApplyCountDiffCallback(paf::ui::filelist::CellListAccessor &accessor, void *userdata)
{
	DBCountSyncContext *ctx = static_cast<DBCountSyncContext *>(userdata);
	SceUInt32 want = (ctx->newCount != 0) ? 1u : 0u;
	if (want != accessor.GetNum() || ctx->newCount != ctx->result->m_count) {
		accessor.Delete(0, accessor.GetNum());
		accessor.Insert(0, want);
		ctx->result->m_count = ctx->newCount;
	}
}

/* 16B: single-row count iterator (0x81042410..0x81042870, vtable 0x81067780) */
class DBCountIterator : public filelist::DBResultIterator {
public:
	static const char *TypeName() { return "db_basic_result_iterator"; }

	/* 0x81042434 */
	__attribute__((noinline)) DBCountIterator(
		paf::intrusive_ptr<filelist::DBConnectionHolder> connHolder,
		const paf::string &sql,
		const filelist::OwnedValueList *bindValues,
		void *heap)
		: m_connHolder(connHolder),
		  m_result(NULL)
	{
		dbutil::RowidResult::RowidAllocator alloc(heap);
		m_result = new DBCountRowidResult(alloc);

		paf::vector<dbutil::Value> values;
		const dbutil::Value *valPtr = NULL;
		SceUInt32 valCount = 0;
		if (bindValues != NULL && !bindValues->empty()) {
			dbutil::Value zeroVal;
			sce_paf_memset(&zeroVal, 0, sizeof(zeroVal));
			values.resize(bindValues->size(), zeroVal);
			for (size_t i = 0; i < values.size(); ++i)
				values[i] = (*bindValues)[i];
			valPtr = &values[0];
			valCount = static_cast<SceUInt32>(values.size());
		}

		m_connHolder->GetConnection()->Execute(sql, static_cast<int>(valCount),
						       valPtr, m_result, NULL, NULL);
		m_result->m_count = static_cast<SceInt32>(m_result->m_rowids.size());
		dbutil::RowidResult::RowidList empty(m_result->m_rowids.alloc);
		m_result->m_rowids.swap(empty);
		m_result->m_changed = false;
	}

	/* 0x8104259e / 0x810425f4 */
	virtual ~DBCountIterator()
	{
		if (m_result != NULL) {
			DBCountDisposeArg *arg = new DBCountDisposeArg();
			if (arg != NULL)
				arg->result = m_result;
			paf::ui::filelist::Manager::PostTask(
				paf::ui::filelist::Manager::QUEUE_TYPE_FAST,
				"DBCountDisposer", DBCountDisposerTaskFunc, arg);
		}
	}

	/* 0x81042410 */
	virtual bool IsInherit(const char *type) const
	{
		if (type == TypeName())
			return true;
		return filelist::DBResultIterator::IsInherit(type);
	}

	/* 0x81042428 */
	virtual const char *GetTypeName() const { return TypeName(); }

	/* 0x81042650 */
	virtual paf::intrusive_ptr<filelist::DBConnectionHolder> GetConnectionHolder()
	{
		return m_connHolder;
	}

	/* 0x8104267c */
	virtual SceInt32 GetCount()
	{
		return (m_result->m_count != 0) ? 1 : 0;
	}

	/* 0x81042688 */
	virtual SceInt64 GetID(SceInt32 index)
	{
		return static_cast<SceInt64>(index);
	}

	/* 0x8104d4d4 */
	virtual SceInt32 FindIndex(SceInt64 id)
	{
		(void)id;
		return -1;
	}

	/* 0x81042692 */
	virtual paf::common::SharedPtr<dbutil::ColumnValueList> OpenRecordById(
		SceInt64 id, const paf::string &columns, void *heap)
	{
		(void)id;
		(void)columns;
		dbutil::Value val;
		val.type = SQLITE_INTEGER;
		val.name = "count";
		val.size = 8;
		val.data.integer = static_cast<SceInt64>(m_result->m_count);

		paf::common::SharedStringSet names;
		dbutil::ColumnValueList::ValueAllocator alloc(heap);
		paf::common::SharedPtr<dbutil::ColumnValueList> list(
			new dbutil::ColumnValueList(alloc));
		dbutil::RefPtr<dbutil::ColumnValue> cv(
			new dbutil::ColumnValue(val, heap, &names, NULL, NULL));
		list->push_back(cv);
		return list;
	}

	/* 0x8104d4dc */
	virtual paf::common::SharedPtr<dbutil::ColumnValueList> OpenRecordByIndex(
		SceInt32 index, const paf::string &columns, void *heap)
	{
		(void)index;
		(void)columns;
		(void)heap;
		return paf::common::SharedPtr<dbutil::ColumnValueList>();
	}

	/* 0x81042660 */
	virtual bool IsChanged()
	{
		m_result->m_lock.Lock();
		bool changed = m_result->m_changed;
		m_result->m_lock.Unlock();
		return changed;
	}

	/* 0x810427ea */
	virtual void Refresh(filelist::DBSyncController *controller)
	{
		DBCountSyncContext ctx;
		ctx.controller = controller;
		ctx.result = m_result;
		ctx.newCount = 0;

		m_result->ClearChanged();
		dbutil::RowidResult::RowidList rows(m_result->GetRowids()->alloc);
		if (m_result->ReloadRows(rows) >= 0) {
			ctx.newCount = static_cast<SceInt32>(rows.size());
			dbutil::RowidResult::RowidList empty(rows.alloc);
			rows.swap(empty);
			ctx.controller->WaitForApply(ApplyCountDiffCallback, &ctx);
		}
	}

	paf::intrusive_ptr<filelist::DBConnectionHolder> m_connHolder;
	DBCountRowidResult *m_result;
};
typedef char DBCountIteratorSize[sizeof(DBCountIterator) == 16 ? 1 : -1];

} /* anonymous namespace */

/* 0x81042870..0x810429a4, D1=0x8104d840, D0=0x8104d908 */
DBCountIteratorFactory::~DBCountIteratorFactory() {}

bool DBCountIteratorFactory::IsInherit(const char *type) const
{
	if (type == TypeName())
		return true;
	return filelist::DBIteratorFactory::IsInherit(type);
}

const char *DBCountIteratorFactory::GetTypeName() const { return TypeName(); }

/* 0x81042894 */
paf::intrusive_ptr<filelist::DBResultIterator> DBCountIteratorFactory::CreateIterator()
{
	if (m_connHolder.get() != NULL) {
		return paf::intrusive_ptr<filelist::DBResultIterator>(
			new DBCountIterator(m_connHolder, m_sql, m_bindValues.get(), m_heap));
	}
	paf::intrusive_ptr<filelist::DBConnectionHolder> holder(
		new filelist::DBConnectionHolder());
	if (holder.get() != NULL &&
	    holder->GetConnection()->Open(m_dbPath, m_openFlags) == 0) {
		return paf::intrusive_ptr<filelist::DBResultIterator>(
			new DBCountIterator(holder, m_sql, m_bindValues.get(), m_heap));
	}
	return paf::intrusive_ptr<filelist::DBResultIterator>();
}

/* --- 7 Sony Visualizer Factory Implementations --- */

/* 0x81010358 */
MeVisualizerFactory::MeVisualizerFactory(paf::Plugin *plugin)
	: m_plugin(plugin)
{
}

MeVisualizerFactory::~MeVisualizerFactory() {}

const char *MeVisualizerFactory::MeVisualizerTypeName()
{
	return MeVisualizer::TypeName();
}

void MeVisualizerFactory::RefreshMeVisualizer(paf::ui::filelist::Visualizer *visualizer)
{
	if (visualizer != NULL && visualizer->IsInherit(MeVisualizer::TypeName()))
		static_cast<MeVisualizer *>(visualizer)->RefreshUsername();
}

/* 0x8101036c */
paf::intrusive_ptr<paf::ui::filelist::Visualizer> MeVisualizerFactory::CreateVisualizer(
	paf::ui::Widget *parent, SceInt32 index)
{
	(void)index;
	return paf::intrusive_ptr<paf::ui::filelist::Visualizer>(
		new MeVisualizer(parent, m_plugin));
}

/* 0x810103b8 */
paf::math::v4 MeVisualizerFactory::GetCellSize(void)
{
	return kMeRowSize;
}

/* 0x810103ca */
SubscribedFolderVisualizerFactory::SubscribedFolderVisualizerFactory(paf::Plugin *plugin)
	: m_plugin(plugin)
{
}

SubscribedFolderVisualizerFactory::~SubscribedFolderVisualizerFactory() {}

/* 0x810103de */
paf::intrusive_ptr<paf::ui::filelist::Visualizer> SubscribedFolderVisualizerFactory::CreateVisualizer(
	paf::ui::Widget *parent, paf::intrusive_ptr<filelist::DBRecordAccessor> accessor)
{
	paf::intrusive_ptr<SubscribedFolderVisualizer> vis(
		new SubscribedFolderVisualizer(parent, m_plugin, accessor));
	SceInt32 state = 0;
	ContactsListController *ctrl = ContactsListController::GetInstance();
	if (ctrl != NULL) {
		ctrl->GetState(&state, NULL, NULL);
		if (!s_folderStateChecked) {
			if (state == 1 || state == 3)
				s_folderAutoOpenDone = true;
			else if (state == 2)
				s_folderAutoOpenDone = false;
			s_folderStateChecked = true;
		}
		ContactsListParam param;
		ctrl->GetCurrentParam(&param);
		if (param.listType == 1 || param.listType == 2)
			s_folderAutoOpenDone = true;
	}

	if (s_folderAutoOpenDone) {
		if (vis.get() != NULL) {
			paf::ui::ListItem *item = vis->GetListItem();
			if (item != NULL) {
				(void)item->GetSegmentIndex();
				if (item->GetListView() != NULL &&
				    item->GetListView()->IsInherit(paf::ui::FileList::TypeName())) {
					ShowWidgetNow(item->GetListView());
				}
			}
		}
	} else {
		if (state == 2) {
			if (ContactsPageManager::GetInstance() != NULL) {
				paf::Plugin::PageOpenParam openParam;
				openParam.option = 0x91;
				ContactsPageManager::GetInstance()->OpenPage(
					paf::IDParam(paf::s_empty_name, kPageSubscribed),
					openParam);
			}
		} else if (ctrl != NULL && ctrl->HasNewSubscribed()) {
			paf::wstring emptyTitle;
			paf::wstring body = GetPluginString(m_plugin, kStrSubscribedNotice);
			SceCommonGuiDialog_6CE14F66(m_plugin, emptyTitle, body,
				&SceCommonGuiDialog_AF75CA6D,
						    OnSubscribedNoticeDialogClosed, NULL);
		}
		s_folderAutoOpenDone = true;
	}
	return paf::intrusive_ptr<paf::ui::filelist::Visualizer>(vis.get());
}

/* 0x8101076a */
paf::math::v4 SubscribedFolderVisualizerFactory::GetVisualSize()
{
	return kSubscribedFolderRowSize;
}

/* 0x8101083c */
FriendDBVisualizerFactory::FriendDBVisualizerFactory(paf::Plugin *plugin)
	: m_plugin(plugin), m_callback(NULL), m_userdata(NULL), m_listKind(0)
{
}

FriendDBVisualizerFactory::~FriendDBVisualizerFactory() {}

/* 0x81010a5e */
void FriendDBVisualizerFactory::SetCallback(void *callback, void *userdata)
{
	m_callback = callback;
	m_userdata = userdata;
}

/* 0x81010858 */
paf::intrusive_ptr<paf::ui::filelist::Visualizer> FriendDBVisualizerFactory::CreateVisualizer(
	paf::ui::Widget *parent, paf::intrusive_ptr<filelist::DBRecordAccessor> accessor)
{
	SceInt32 mode = 0;
	SceFriendListData *listData = SceFriendListData::GetInstance();
	if (listData != NULL && listData->GetMode(&mode) == 0 && mode == 2) {
		paf::intrusive_ptr<FriendSelectDBVisualizer> vis(
			new FriendSelectDBVisualizer(parent, m_plugin,
						     paf::IDParam(paf::s_empty_name, 0xA4C4C6D6u),
						     accessor, m_listKind));
		vis->SetUpdatedCallback(OnFriendVisualizerUpdated, this);
		return paf::intrusive_ptr<paf::ui::filelist::Visualizer>(vis.get());
	}
	paf::intrusive_ptr<FriendDBVisualizer> vis(
		new FriendDBVisualizer(parent, m_plugin,
				       paf::IDParam(paf::s_empty_name, 0x098AF1C2u),
				       accessor, m_listKind));
	vis->SetUpdatedCallback(OnFriendVisualizerUpdated, this);
	return paf::intrusive_ptr<paf::ui::filelist::Visualizer>(vis.get());
}

/* 0x81010a24 */
paf::math::v4 FriendDBVisualizerFactory::GetVisualSize()
{
	return kFriendRowSize;
}

} /* namespace fl_dlg */

/* Explicit template instantiations kept out-of-line in Sony's binary */
template paf::intrusive_ptr<paf::graph::Surface> &
paf::intrusive_ptr<paf::graph::Surface>::operator=(
	const paf::intrusive_ptr<paf::graph::Surface> &);
template paf::intrusive_ptr<paf::graph::Surface>::~intrusive_ptr();
