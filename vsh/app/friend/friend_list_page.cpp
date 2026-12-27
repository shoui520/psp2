/*
 * SceFriend (vs0:app/NPXS10006/eboot.bin): friends list page
 * (page_friend, 0x64BC869F, 0x810059c8..0x81006a36), friend list fetch job
 * (0x8100b618..0x8100b721), and self profile fetch job (0x8100b722..0x8100b7d3).
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <std/list>
#include <std/new>
#include <std/stdio.h>
#include <std/string>
#include <common/char_encoding.h>
#include <common/transition.h>
#include <graphics/drawobj/draw_obj.h>
#include <graphics/surface/surface.h>
#include <graphics/text/text_layout.h>
#include <timer/timer.h>
#include <widget/core/event.h>
#include <widget/core/widget.h>
#include <widget/w_list_item.h>
#include <widget/w_list_view.h>
#include <widget/w_text.h>
#include "friend_internal.h"
#include "npp2_common.h"

using namespace paf;

namespace {

enum {
	kRcoPageFriend       = 0x64BC869Fu,
	kRcoList             = 0x38B62BE4u,
	kRcoUpdateButton     = 0x9621BB66u,
	kRcoSortButton       = 0x3BFB25C8u,
	kRcoMsg              = 0x19F34EE1u,
	kRcoStrOnlineStatus  = 0x113FD435u,
	kRcoStrOnlineId      = 0x40010FBFu,
	kRcoTplFriendItem    = 0x854FB610u,
	kRcoListItem         = 0x63678FEEu,
	kRcoListPanel        = 0x7061C2A1u,
	kRcoListMe           = 0x86BBD400u,
	kRcoListAvatar       = 0xEF8E97ACu,
	kRcoListPlus         = 0xDFC31E9Cu,
	kRcoListOnlineId     = 0x0C2FED06u,
	kRcoListStatusIcon   = 0xB01C9CF6u,
	kRcoListPresGroup    = 0x1C7FA71Du,
	kRcoListPresText     = 0x52DA255Eu,
	kRcoListPlatIcon     = 0xA80C310Cu,
	kRcoListTrophyIcon   = 0x421D32D1u,
	kRcoListTrophyText   = 0xD1FEA5F5u,
	kRcoTexDefaultAvatar = 0xAA3E58D1u,
	kRcoTexStatusUnknown = 0x5192B4C9u,
	kRcoTexStatusOffline = 0xE9C9F599u,
	kRcoTexStatusStandby = 0xE0BAFF88u,
	kRcoTexStatusOnline  = 0x03E4E78Du,
	kRcoTexPlatVita      = 0x8EECD0B0u,
	kRcoTexPlatPs4       = 0xEA391626u,
	kRcoTexPlatPs3       = 0x6EEEA1DCu,
	kRcoStrTrophyDash    = 0xAF471967u
};

class FriendListJsonHandler : public FriendWebApiResponseHandler {
public:
	explicit FriendListJsonHandler(FriendListCache *cache) : m_cache(cache) {}
	virtual ~FriendListJsonHandler() {}

	virtual int32_t InitParser(void *parserCtx)
	{
		if (m_cache == NULL || m_cache->m_fetchingPage == NULL)
			return kFriendErrNotFound;
		return m_cache->m_fetchingPage->InitJsonParser(parserCtx, 20);
	}

	FriendListCache *m_cache;
};

class SelfProfileJsonHandler : public FriendWebApiResponseHandler {
public:
	explicit SelfProfileJsonHandler(FriendUserProfile *profile) : m_profile(profile) {}
	virtual ~SelfProfileJsonHandler() {}

	virtual int32_t InitParser(void *parserCtx)
	{
		return FriendInitUserProfileParser(m_profile, parserCtx);
	}

	FriendUserProfile *m_profile;
};

class FriendSelfProfileFetchJob : public FriendWebApiJob {
public:
	FriendSelfProfileFetchJob(FriendUserProfile *profile, Callback1<int32_t> *callback)
		: FriendWebApiJob(callback),
		  m_profile(profile) {}
	virtual ~FriendSelfProfileFetchJob() {}

	virtual int32_t Run()
	{
		char path[256];
		sce_paf_snprintf(
			path, sizeof(path),
			"/v1/users/%s/profile?fields=npId,avatarUrl,panelBgc,panelUrl,plus,trophySummary,requestMessageFlag,presence&avatarSize=n",
			g_pendingOnlineId);
		return ExecuteRequest("userProfile", path,
				      new SelfProfileJsonHandler(m_profile), NULL);
	}

	virtual void NotifyCallback(int32_t result)
	{
		if (result < 0 && m_profile != NULL)
			m_profile->Reset();
		FriendLibAsyncTask::NotifyCallback(result);
	}

	FriendUserProfile *m_profile;
};

class FriendListFetchJob : public FriendWebApiJob {
public:
	FriendListFetchJob(FriendListCache *cache, int32_t index,
			   Callback1<int32_t> *callback)
		: FriendWebApiJob(callback),
		  m_cache(cache),
		  m_offset(20 * (index / 20))
	{
		if (m_cache == NULL || m_cache->BeginFetch() < 0)
			m_cache = NULL;
	}
	virtual ~FriendListFetchJob() {}

	virtual int32_t Run()
	{
		return RunRequest();
	}

	int32_t RunRequest()
	{
		if (m_cache == NULL)
			return kFriendErrNotFound;
		const char *sort = (m_cache->m_sortMode == 0) ? "onlineId" : "onlineStatus%2BonlineId";
		char path[256];
		sce_paf_snprintf(
			path, sizeof(path),
			"/v1/users/%s/friendList?friendStatus=friend&fields=npId,avatarUrls,panelBgc,panelUrl,plus,trophySummary&offset=%d&limit=%d&sort=%s&avatarSizes=n&presenceType=primary",
			g_pendingOnlineId, m_offset, 20, sort);
		return ExecuteRequest("userProfile", path, new FriendListJsonHandler(m_cache), NULL);
	}

	virtual void NotifyCallback(int32_t result)
	{
		if (m_cache != NULL)
			m_cache->EndFetch(result);
		FriendLibAsyncTask::NotifyCallback(result);
	}

	FriendListCache *m_cache;
	int32_t m_offset;
};

static void OnTextLineAdjust(int32_t type, ui::Handler *self, ui::Event *e, void *userData)
{
	(void)type;
	(void)e;
	(void)userData;
	ui::Text *textWidget = static_cast<ui::Text *>(self);
	graph::TextLayoutLineInfo lineInfo;
	if (textWidget->GetLineInfo(0, lineInfo) >= 0) {
		ui::Widget *platIcon = textWidget->GetChild(0);
		if (platIcon != NULL) {
			platIcon->SetPos(math::v4(lineInfo.frame.extract_z() + 8.0f, 0.0f, 0.0f, 0.0f),
					 NULL, 0x10000, 0, 0.0f, NULL, NULL);
			platIcon->Show(common::transition::Type_Reset, NULL, NULL, 0.0f);
			textWidget->DeleteEventCallback(ui::Handler::CB_STATE_READY,
							OnTextLineAdjust, NULL);
		}
	}
}

static void BindFriendCell(ui::Widget *item, const FriendUserProfile &profile)
{
	int32_t relation = profile.m_relation;
	graph::DrawObj *bgObj = item->GetDrawObj(0);
	if (bgObj != NULL) {
		uint32_t bgColor = profile.m_panelBgColor;
		if (bgObj->m_color != bgColor && bgColor != FRIEND_SELECT_DEFAULT_PANEL_COLOR) {
			item->SetMetaAlpha(0.5f, NULL, 0x10003, 0, 0.0f, NULL, NULL);
			item->SetMetaAlpha(1.0f, new Timer(200.0f, 0, 0, -1, NULL),
					   0x10003, 0, 0.0f, NULL, NULL);
		}
		bgObj->m_color = bgColor;
	}

	ui::Widget *panel = item->FindChild(IDParam("", kRcoListPanel), 0);
	if (panel != NULL) {
		intrusive_ptr<graph::Surface> surf;
		panel->GetTexture(surf, 0, 0);
		if (surf.get() == NULL)
			panel->Hide(common::transition::Type_Reset, NULL, NULL, 0.0f);
		if (!profile.m_panelUrl.empty())
			FriendLibRequestWidgetImage(profile.m_panelUrl.c_str(), panel);
	}

	ui::Widget *selfBadge = item->FindChild(IDParam("", kRcoListMe), 0);
	ui::Widget *plusIcon = item->FindChild(IDParam("", kRcoListPlus), 0);
	if (selfBadge != NULL && plusIcon != NULL) {
		if (relation == FRIEND_RELATION_SELF) {
			math::v4 pos = profile.m_isPlus ? math::v4(-288.0f, -19.0f, 0.0f, 0.0f)
							: math::v4(-288.0f, 0.0f, 0.0f, 0.0f);
			selfBadge->SetPos(pos, NULL, 0x10000, 0, 0.0f, NULL, NULL);
			selfBadge->Show(common::transition::Type_Reset, NULL, NULL, 0.0f);
		} else {
			selfBadge->Hide(common::transition::Type_Reset, NULL, NULL, 0.0f);
		}
		if (profile.m_isPlus) {
			math::v4 pos = (relation == FRIEND_RELATION_SELF)
				? math::v4(-288.0f, 15.0f, 0.0f, 0.0f)
				: math::v4(-288.0f, 0.0f, 0.0f, 0.0f);
			plusIcon->SetPos(pos, NULL, 0x10000, 0, 0.0f, NULL, NULL);
			plusIcon->Show(common::transition::Type_Reset, NULL, NULL, 0.0f);
		} else {
			plusIcon->Hide(common::transition::Type_Reset, NULL, NULL, 0.0f);
		}
	}

	ui::Widget *avatar = item->FindChild(IDParam("", kRcoListAvatar), 0);
	if (avatar != NULL) {
		intrusive_ptr<graph::Surface> surf;
		avatar->GetTexture(surf, 0, 0);
		if (surf.get() == NULL)
			avatar->SetTexture(FriendGetTexture(IDParam("", kRcoTexDefaultAvatar)));
		if (!profile.m_avatarUrl.empty())
			FriendLibRequestWidgetImage(profile.m_avatarUrl.c_str(), avatar);
	}

	ui::Widget *onlineId = item->FindChild(IDParam("", kRcoListOnlineId), 0);
	if (onlineId != NULL) {
		wstring wideId;
		common::Utf8ToUtf16(profile.m_npId.handle.data, &wideId);
		onlineId->SetString(wstring(wideId.c_str()));
	}

	ui::Widget *statusIcon = item->FindChild(IDParam("", kRcoListStatusIcon), 0);
	if (statusIcon != NULL) {
		uint32_t statusTexHash = 0;
		bool showStatus = false;
		if (relation >= FRIEND_RELATION_SELF && relation <= FRIEND_RELATION_FRIEND) {
			if (profile.m_onlineStatus == FRIEND_STATUS_UNKNOWN) {
				statusTexHash = kRcoTexStatusUnknown;
				showStatus = true;
			} else if (profile.m_onlineStatus == FRIEND_STATUS_OFFLINE) {
				statusTexHash = kRcoTexStatusOffline;
				showStatus = true;
			} else if (profile.m_onlineStatus == FRIEND_STATUS_STANDBY) {
				statusTexHash = kRcoTexStatusStandby;
				showStatus = true;
			} else if (profile.m_onlineStatus == FRIEND_STATUS_ONLINE) {
				statusTexHash = kRcoTexStatusOnline;
				showStatus = true;
			}
		}
		if (showStatus) {
			statusIcon->SetTexture(FriendGetTexture(IDParam("", statusTexHash)));
			statusIcon->Show(common::transition::Type_Reset, NULL, NULL, 0.0f);
		} else {
			statusIcon->Hide(common::transition::Type_Reset, NULL, NULL, 0.0f);
		}
	}

	ui::Widget *presGroup = item->FindChild(IDParam("", kRcoListPresGroup), 0);
	ui::Widget *presText = item->FindChild(IDParam("", kRcoListPresText), 0);
	ui::Widget *platIcon = item->FindChild(IDParam("", kRcoListPlatIcon), 0);
	if (presGroup != NULL && presText != NULL && platIcon != NULL) {
		if (!profile.m_gameTitleName.empty()) {
			presGroup->Show(common::transition::Type_Reset, NULL, NULL, 0.0f);
			uint32_t platTexHash = kRcoTexPlatVita;
			if (profile.m_platform == FRIEND_PLATFORM_PS4)
				platTexHash = kRcoTexPlatPs4;
			else if (profile.m_platform == FRIEND_PLATFORM_PS3)
				platTexHash = kRcoTexPlatPs3;
			platIcon->SetTexture(FriendGetTexture(IDParam("", platTexHash)));
			platIcon->Show(common::transition::Type_Reset, NULL, NULL, 0.0f);
			wstring titleW;
			common::Utf8ToUtf16(profile.m_gameTitleName, &titleW);
			presText->SetString(wstring(titleW.c_str()));
			presText->Show(common::transition::Type_Reset, NULL, NULL, 0.0f);
			if (presText->m_state != 0) {
				platIcon->Hide(common::transition::Type_Reset, NULL, NULL, 0.0f);
				presText->AddEventListener(
					ui::Handler::CB_STATE_READY,
					new ui::EventCBListener(OnTextLineAdjust, NULL), false);
			}
		} else {
			presGroup->Hide(common::transition::Type_Reset, NULL, NULL, 0.0f);
			platIcon->Hide(common::transition::Type_Reset, NULL, NULL, 0.0f);
			presText->SetString(wstring());
			presText->Hide(common::transition::Type_Reset, NULL, NULL, 0.0f);
		}
	}

	int32_t trophyLevel = profile.m_trophyLevel;
	ui::Widget *trophyIcon = item->FindChild(IDParam("", kRcoListTrophyIcon), 0);
	ui::Widget *trophyText = item->FindChild(IDParam("", kRcoListTrophyText), 0);
	if (trophyIcon != NULL) {
		if (trophyLevel >= 0)
			trophyIcon->Show(common::transition::Type_Reset, NULL, NULL, 0.0f);
		else
			trophyIcon->Hide(common::transition::Type_Reset, NULL, NULL, 0.0f);
	}
	if (trophyText != NULL) {
		if (trophyLevel >= 0) {
			if (trophyLevel != 0) {
				FriendLibSetNumberText(trophyText, trophyLevel, 3);
			} else {
				const wchar_t *dash = FriendGetString(IDParam("", kRcoStrTrophyDash));
				trophyText->SetString(wstring(dash));
			}
			trophyText->Show(common::transition::Type_Reset, NULL, NULL, 0.0f);
		} else {
			trophyText->SetString(wstring());
			trophyText->Hide(common::transition::Type_Reset, NULL, NULL, 0.0f);
		}
	}
}

static void UnbindFriendCell(ui::Widget *item, const FriendUserProfile &profile)
{
	if (!profile.m_panelUrl.empty()) {
		ui::Widget *panel = item->FindChild(IDParam("", kRcoListPanel), 0);
		if (panel != NULL) {
			FriendLibCancelWidgetImage(profile.m_panelUrl.c_str(), panel);
			intrusive_ptr<graph::Surface> empty;
			panel->SetTexture(empty, 0, 0);
		}
	}
	if (!profile.m_avatarUrl.empty()) {
		ui::Widget *avatar = item->FindChild(IDParam("", kRcoListAvatar), 0);
		if (avatar != NULL) {
			FriendLibCancelWidgetImage(profile.m_avatarUrl.c_str(), avatar);
			intrusive_ptr<graph::Surface> empty;
			avatar->SetTexture(empty, 0, 0);
		}
	}
	ui::Widget *onlineId = item->FindChild(IDParam("", kRcoListOnlineId), 0);
	if (onlineId != NULL) {
		wstring empty;
		onlineId->SetString(empty);
	}
}

class FriendListItemFactory : public ui::listview::ItemFactory {
public:
	FriendListItemFactory(npp2::Callback3<ui::Widget *, int32_t, int32_t> *bindCb,
			      npp2::Callback3<ui::Widget *, int32_t, int32_t> *unbindCb,
			      Callback2<int32_t, int32_t> *decideCb)
		: m_bindCb(bindCb),
		  m_unbindCb(unbindCb),
		  m_decideCb(decideCb),
		  m_freeList(),
		  m_disposed(false) {}
	virtual ~FriendListItemFactory();

	virtual ui::ListItem *Create(CreateParam &param);
	virtual void Dispose(DisposeParam &param);

	bool Stop();
	void OnSelfCellDecide(int32_t eventId, ui::Handler *handler,
			      ui::Event *event, void *userdata);
	void OnFriendCellDecide(int32_t eventId, ui::Handler *handler,
				ui::Event *event, void *userdata);

	npp2::Callback3<ui::Widget *, int32_t, int32_t> *m_bindCb;
	npp2::Callback3<ui::Widget *, int32_t, int32_t> *m_unbindCb;
	Callback2<int32_t, int32_t> *m_decideCb;
	list<ui::ListItem *> m_freeList;
	bool m_disposed;
};

FriendListItemFactory::~FriendListItemFactory()
{
	if (m_bindCb != NULL)
		delete m_bindCb;
	if (m_unbindCb != NULL)
		delete m_unbindCb;
	if (m_decideCb != NULL)
		delete m_decideCb;
}

bool FriendListItemFactory::Stop()
{
	if (m_bindCb != NULL) {
		delete m_bindCb;
		m_bindCb = NULL;
	}
	if (m_unbindCb != NULL) {
		delete m_unbindCb;
		m_unbindCb = NULL;
	}
	if (m_decideCb != NULL) {
		delete m_decideCb;
		m_decideCb = NULL;
	}
	m_disposed = true;
	return true;
}

void FriendListItemFactory::OnSelfCellDecide(int32_t eventId, ui::Handler *handler,
					     ui::Event *event, void *userdata)
{
	(void)eventId;
	(void)handler;
	(void)event;
	if (m_decideCb != NULL)
		m_decideCb->Invoke(0, reinterpret_cast<int32_t>(userdata));
}

void FriendListItemFactory::OnFriendCellDecide(int32_t eventId, ui::Handler *handler,
					       ui::Event *event, void *userdata)
{
	(void)eventId;
	(void)handler;
	(void)event;
	if (m_decideCb != NULL)
		m_decideCb->Invoke(1, reinterpret_cast<int32_t>(userdata));
}

ui::ListItem *FriendListItemFactory::Create(CreateParam &param)
{
	if (m_disposed)
		return NULL;
	ui::ListItem *item = NULL;
	if (m_freeList.size() == 0) {
		Plugin::TemplateOpenParam tplParam;
		if (FriendTemplateOpen(param.m_parent, IDParam("", kRcoTplFriendItem), tplParam) < 0)
			return NULL;
		item = static_cast<ui::ListItem *>(
			param.m_parent->FindChild(IDParam("", kRcoListItem), 0));
	} else {
		item = m_freeList.front();
		m_freeList.pop_front();
		item->SetParent(param.m_parent, NULL, 0);
		item->Show(common::transition::Type_Reset, NULL, NULL, 0.0f);
	}
	ui::Widget *cell = item->GetChild(0);
	math::v4 size(800.0f, 80.0f, 0.0f, 0.0f);
	cell->SetSize(size, NULL, 0x10004, 0, 0.0f, NULL, NULL);
	if (param.m_segment == 0) {
		cell->AddEventListener(
			0x10000008,
			new MemberEventListener<FriendListItemFactory>(
				this, &FriendListItemFactory::OnSelfCellDecide,
				reinterpret_cast<void *>(param.m_cell)),
			false);
	} else {
		cell->AddEventListener(
			0x10000008,
			new MemberEventListener<FriendListItemFactory>(
				this, &FriendListItemFactory::OnFriendCellDecide,
				reinterpret_cast<void *>(param.m_cell)),
			false);
	}
	if (m_bindCb != NULL)
		m_bindCb->Invoke(cell, param.m_segment, param.m_cell);
	item->SetMetaAlpha(0.0f, NULL, 0x10003, 0, 0.0f, NULL, NULL);
	item->SetMetaAlpha(1.0f, new Timer(200.0f, 0, 0, -1, NULL), 0x10003, 0, 0.0f, NULL, NULL);
	return item;
}

void FriendListItemFactory::Dispose(DisposeParam &param)
{
	if (m_disposed)
		return;
	ui::ListItem *item = param.m_item;
	ui::Widget *cell = item->GetChild(0);
	if (m_unbindCb != NULL)
		m_unbindCb->Invoke(cell, param.m_segment, param.m_cell);
	cell->DeleteEventListener(0x10000008, NULL);
	math::v4 zero(0.0f, 0.0f, 0.0f, 0.0f);
	item->SetPos(zero, NULL, 0x10000, 0, 0.0f, NULL, NULL);
	item->Hide(common::transition::Type_Reset, NULL, NULL, 0.0f);
	item->SetParent(item->m_parent, NULL, 0);
	m_freeList.push_back(item);
}

FriendListPage::FriendListPage()
	: FriendPageBase(IDParam("", kRcoPageFriend)),
	  m_menuListener(),
	  m_listView(NULL),
	  m_sortLabel(NULL),
	  m_updateButton(NULL),
	  m_emptyMsg(NULL),
	  m_restoreIndex(-1),
	  m_itemFactory(NULL)
{
}

void FriendListPage::UpdateSortLabel()
{
	uint32_t strId = (g_listData->m_cache.m_sortMode == 0) ? kRcoStrOnlineId : kRcoStrOnlineStatus;
	const wchar_t *text = FriendGetString(IDParam("", strId));
	wstring w;
	if (text != NULL)
		w.assign(text);
	m_sortLabel->SetString(w);
}

void FriendListPage::PopulateCell(ui::Widget *cell, int32_t segment, int32_t index, void *)
{
	if (g_listData == NULL)
		return;
	FriendUserProfile *selfProf = &g_listData->m_self;
	const FriendUserProfile &profile = (segment == 0) ? *selfProf : g_listData->m_cache.GetProfileAt(index);
	BindFriendCell(cell, profile);
	if (profile.m_relation == FRIEND_RELATION_NONE && !FriendLibIsTaskRunning()) {
		if (segment == 0) {
			FriendLibStartTask(new FriendSelfProfileFetchJob(
				selfProf,
				new FriendTaskCallback1<FriendListPage, int32_t>(
					this, &FriendListPage::OnSelfProfileFetched)));
		} else {
			FriendLibStartTask(new FriendListFetchJob(
				&g_listData->m_cache, index,
				new FriendTaskCallback1<FriendListPage, int32_t>(
					this, &FriendListPage::OnListFetched)));
		}
	}
}

void FriendListPage::ClearCell(ui::Widget *cell, int32_t segment, int32_t index, void *)
{
	if (g_listData == NULL)
		return;
	const FriendUserProfile &profile = (segment == 0) ? g_listData->m_self : g_listData->m_cache.GetProfileAt(index);
	UnbindFriendCell(cell, profile);
}

void FriendListPage::UpdateListView()
{
	m_listView->BlockSync();
	if (m_listView->GetCellNum(0) == 0)
		m_listView->InsertCell(0, 0, 1);

	int32_t total = g_listData->m_cache.m_totalResults;
	int32_t cur = static_cast<int32_t>(m_listView->GetCellNum(1));
	if (total > 0) {
		m_emptyMsg->Hide(common::transition::Type_Reset, NULL, NULL, 0.0f);
		FriendMenuSetGlow(&m_menuListener, kFriendMenuFriends, false);
	} else {
		m_emptyMsg->Show(common::transition::Type_Reset, NULL, NULL, 0.0f);
		FriendMenuSetGlow(&m_menuListener, kFriendMenuFriends, true);
		total = 0;
	}
	if (cur < total)
		m_listView->InsertCell(1, cur, static_cast<uint32_t>(total - cur));
	else if (cur > total)
		m_listView->DeleteCell(1, total, static_cast<uint32_t>(cur - total));

	int32_t genNum = static_cast<int32_t>(m_listView->GetGeneratedNum());
	for (int32_t i = 0; i < genNum; ++i) {
		ui::listview::ListPos pos = m_listView->GetGeneratedPos(i);
		ui::ListItem *item = m_listView->GetListItem(pos.m_segment, pos.m_cell);
		if (item != NULL)
			PopulateCell(item->GetChild(0), item->GetSegmentIndex(), item->GetCellIndex(), NULL);
	}
	m_listView->UnblockSync();
}

void FriendListPage::OnSelfProfileFetched(int32_t result, void *)
{
	FriendUserProfile *selfProf = &g_listData->m_self;
	if (result == -1) {
		FriendLibStartTask(new FriendSelfProfileFetchJob(
			selfProf,
			new FriendTaskCallback1<FriendListPage, int32_t>(
				this, &FriendListPage::OnSelfProfileFetched)));
	} else if (result >= 0) {
		int32_t idx = m_restoreIndex;
		if (idx < 0) {
			ui::listview::ListPos pos = m_listView->GetGeneratedPos(0);
			ui::ListItem *item = m_listView->GetListItem(pos.m_segment, pos.m_cell);
			idx = (item != NULL) ? item->GetCellIndex() : 0;
		}
		FriendLibStartTask(new FriendListFetchJob(
			&g_listData->m_cache, idx,
			new FriendTaskCallback1<FriendListPage, int32_t>(
				this, &FriendListPage::OnListFetched)));
	} else {
		static_cast<UpdateButtonWidget *>(m_updateButton)->StopSpin();
		FriendShowErrorDialog(result, NULL);
	}
}

void FriendListPage::OnListFetched(int32_t result, void *)
{
	FriendUserProfile *selfProf = &g_listData->m_self;
	FriendListCache *cache = &g_listData->m_cache;
	if (result == -1) {
		FriendLibStartTask(new FriendSelfProfileFetchJob(
			selfProf,
			new FriendTaskCallback1<FriendListPage, int32_t>(
				this, &FriendListPage::OnSelfProfileFetched)));
		return;
	}
	static_cast<UpdateButtonWidget *>(m_updateButton)->StopSpin();
	if (result >= 0) {
		UpdateListView();
		if (m_restoreIndex >= 0) {
			m_listView->SetFocus(1, m_restoreIndex, static_cast<ui::ListView::FocusAlignType>(0), NULL);
			m_restoreIndex = -1;
		}
	} else {
		for (int32_t seg = 0; seg < 2; ++seg)
			m_listView->DeleteCell(seg, 0, m_listView->GetCellNum(seg));
		selfProf->Reset();
		cache->ClearAll();
		FriendShowErrorDialog(result, NULL);
	}
}

void FriendListPage::OnSortSelected(int32_t index, void *)
{
	if (index < 0)
		return;
	FriendUserProfile *selfProf = &g_listData->m_self;
	FriendListCache *cache = &g_listData->m_cache;
	static_cast<UpdateButtonWidget *>(m_updateButton)->StartSpin();
	for (int32_t seg = 0; seg < 2; ++seg)
		m_listView->DeleteCell(seg, 0, m_listView->GetCellNum(seg));
	m_emptyMsg->Hide(common::transition::Type_Reset, NULL, NULL, 0.0f);
	FriendMenuSetGlow(&m_menuListener, kFriendMenuFriends, false);
	cache->SetSortMode(index != 0 ? 1 : 0);
	selfProf->Reset();
	m_restoreIndex = -1;
	UpdateSortLabel();
	if (FriendLibIsTaskRunning()) {
		FriendLibCancelActiveTask();
	} else {
		FriendLibStartTask(new FriendSelfProfileFetchJob(
			selfProf,
			new FriendTaskCallback1<FriendListPage, int32_t>(
				this, &FriendListPage::OnSelfProfileFetched)));
	}
}

void FriendListPage::OnSortDecide(int32_t eventId, ui::Handler *handler,
				  ui::Event *event, void *userdata)
{
	(void)eventId;
	(void)handler;
	(void)event;
	(void)userdata;
	PopupListOpenArg arg;
	arg.plugin = FriendGetPlugin();
	arg.anchorWidget = m_sortLabel;
	arg.items.resize(2);
	arg.items[0].text = FriendGetString(IDParam("", kRcoStrOnlineId));
	arg.items[1].text = FriendGetString(IDParam("", kRcoStrOnlineStatus));
	arg.selectedIndex = (g_listData->m_cache.m_sortMode != 0) ? 1 : 0;
	arg.callback = new PopupMemberCallback1<FriendListPage, int32_t>(
		this, &FriendListPage::OnSortSelected);
	FriendLibPopupOpen(arg);
}

void FriendListPage::OnCellDecide(int32_t segment, int32_t index, void *)
{
	if (g_listData != NULL && FriendListDataSelect(segment == 0 ? -1 : index) >= 0)
		ClosePage(kFriendEventNone);
}

void FriendListPage::OnRefreshDecide(int32_t eventId, ui::Handler *handler,
				     ui::Event *event, void *userdata)
{
	(void)eventId;
	(void)handler;
	(void)event;
	(void)userdata;
	FriendUserProfile *selfProf = &g_listData->m_self;
	FriendListCache *cache = &g_listData->m_cache;
	static_cast<UpdateButtonWidget *>(m_updateButton)->StartSpin();
	ui::ListItem *first = m_listView->ScePafWidget_E744731A(0);
	if (first != NULL && first->GetSegmentIndex() == 1)
		m_restoreIndex = first->GetCellIndex();
	else
		m_restoreIndex = -1;
	for (int32_t seg = 0; seg < 2; ++seg)
		m_listView->DeleteCell(seg, 0, m_listView->GetCellNum(seg));
	m_emptyMsg->Hide(common::transition::Type_Reset, NULL, NULL, 0.0f);
	FriendMenuSetGlow(&m_menuListener, kFriendMenuFriends, false);
	selfProf->Reset();
	cache->ClearAll();
	if (FriendLibIsTaskRunning()) {
		FriendLibCancelActiveTask();
	} else {
		FriendLibStartTask(new FriendSelfProfileFetchJob(
			selfProf,
			new FriendTaskCallback1<FriendListPage, int32_t>(
				this, &FriendListPage::OnSelfProfileFetched)));
	}
}

void FriendListPage::OnOpenDone()
{
	if (static_cast<UpdateButtonWidget *>(m_updateButton)->m_spinning)
		FriendLibCancelActiveTask();
	else
		OnRefreshDecide(0, NULL, NULL, NULL);
}

void FriendListPage::OnCancelDone()
{
	FriendTaskBase::OnCancelDone();
	if (!FriendHasActiveNetCheck())
		OnOpenDone();
}

void FriendListPage::OnMenuPressed(int32_t item)
{
	if (m_result == 0x7FFFFFFF && item != kFriendMenuFriends)
		FriendPageBase::OnMenuPressed(item);
}

void FriendListPage::ClosePageImmediate()
{
	if (m_itemFactory != NULL) {
		static_cast<FriendListItemFactory *>(m_itemFactory)->Stop();
		m_itemFactory = NULL;
	}
	FriendMenuSetGlow(&m_menuListener, kFriendMenuFriends, false);
	FriendPageBase::ClosePageImmediate();
}

void FriendListPage::OnSetup()
{
	FriendUserProfile *selfProf = &g_listData->m_self;
	FriendListCache *cache = &g_listData->m_cache;
	cache->m_totalResults = -1;

	FriendMenuState state;
	state.showMenu = true;
	state.showOption = false;
	state.callback = new FriendSelectHeaderCallback<FriendListPage>(
		this, reinterpret_cast<void (FriendListPage::*)(int32_t, void *)>(&FriendPageBase::OnMenuPressed));
	FriendMenuApplyState(&m_menuListener, &state);

	m_listView = static_cast<ui::ListView *>(m_scene->FindChild(IDParam("", kRcoList), 0));
	m_sortLabel = m_scene->FindChild(IDParam("", kRcoSortButton), 0);
	m_updateButton = m_scene->FindChild(IDParam("", kRcoUpdateButton), 0);
	m_emptyMsg = m_scene->FindChild(IDParam("", kRcoMsg), 0);

	m_itemFactory = new FriendListItemFactory(
		new npp2::MemberCallback3<FriendListPage, ui::Widget *, int32_t, int32_t>(
			this, &FriendListPage::PopulateCell),
		new npp2::ListRowMemberCallback3<FriendListPage, ui::Widget *, int32_t, int32_t>(
			this, &FriendListPage::ClearCell),
		new MemberCallback2<FriendListPage, int32_t, int32_t>(
			this, &FriendListPage::OnCellDecide));
	m_listView->SetItemFactory(m_itemFactory);
	m_listView->InsertSegment(0, 2);
	m_emptyMsg->Hide(common::transition::Type_Reset, NULL, NULL, 0.0f);
	UpdateSortLabel();
	m_sortLabel->AddEventListener(
		0x10000008,
		new MemberEventListener<FriendListPage>(this, &FriendListPage::OnSortDecide, NULL),
		false);
	m_updateButton->AddEventListener(
		0x10000008,
		new MemberEventListener<FriendListPage>(this, &FriendListPage::OnRefreshDecide, NULL),
		false);
	static_cast<UpdateButtonWidget *>(m_updateButton)->StartSpin();
	FriendLibStartTask(new FriendSelfProfileFetchJob(
		selfProf,
		new FriendTaskCallback1<FriendListPage, int32_t>(
			this, &FriendListPage::OnSelfProfileFetched)));
}

} // namespace
