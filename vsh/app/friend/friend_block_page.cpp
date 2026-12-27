/*
 * SceFriend (vs0:app/NPXS10006/eboot.bin): blocked players page
 * (page_block, 0xBA1DB53C, 0x8100511c..0x810059c8) and block list fetch
 * WebApi job (0x8100b7d4..0x8100b90d).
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
#include <graphics/surface/surface.h>
#include <timer/timer.h>
#include <widget/core/event.h>
#include <widget/core/widget.h>
#include <widget/w_list_item.h>
#include <widget/w_list_view.h>
#include "friend_internal.h"

using namespace paf;

namespace {

enum {
	kRcoPageBlock       = 0xBA1DB53Cu,
	kRcoList            = 0x38B62BE4u,
	kRcoUpdateButton    = 0x9621BB66u,
	kRcoMsg             = 0x19F34EE1u,
	kRcoTplBlockItem    = 0x5BECFE15u,
	kRcoListItem        = 0x63678FEEu,
	kRcoListPanel       = 0x7061C2A1u,
	kRcoListAvatar      = 0xEF8E97ACu,
	kRcoListPlus        = 0xDFC31E9Cu,
	kRcoListOnlineId    = 0x0C2FED06u
};

template <typename T>
class BlockMethodCallback : public Callback1<int32_t> {
public:
	BlockMethodCallback(T *obj, void (T::*fn)(int32_t), void *userdata = NULL)
		: m_obj(obj), m_fn(fn), m_userdata(userdata) {}
	virtual ~BlockMethodCallback() {}
	virtual void Invoke(int32_t arg) { (m_obj->*m_fn)(arg); }

	T *m_obj;
	void (T::*m_fn)(int32_t);
	void *m_userdata;
};

class BlockListJsonHandler : public FriendWebApiResponseHandler {
public:
	explicit BlockListJsonHandler(FriendListCache *cache) : m_cache(cache) {}
	virtual ~BlockListJsonHandler() {}

	virtual int32_t InitParser(void *parserCtx)
	{
		if (m_cache == NULL || m_cache->m_fetchingPage == NULL)
			return kFriendErrNotFound;
		return m_cache->m_fetchingPage->InitJsonParser(parserCtx, 20);
	}

	FriendListCache *m_cache;
};

class FriendBlockListFetchJob : public FriendWebApiJob {
public:
	FriendBlockListFetchJob(FriendListCache *cache, int32_t index,
				Callback1<int32_t> *callback)
		: FriendWebApiJob(callback),
		  m_cache(cache),
		  m_offset(20 * (index / 20))
	{
		if (m_cache == NULL || m_cache->BeginFetch() < 0)
			m_cache = NULL;
	}
	virtual ~FriendBlockListFetchJob() {}

	virtual int32_t Run()
	{
		if (m_cache == NULL)
			return kFriendErrNotFound;
		char path[256];
		sce_paf_snprintf(
			path, sizeof(path),
			"/v1/users/%s/blockList?fields=npId,avatarUrls,panelBgc,panelUrl,plus&offset=%d&limit=%d&sort=onlineId&avatarSizes=n",
			g_pendingOnlineId, m_offset, 20);
		return ExecuteRequest("userProfile", path, new BlockListJsonHandler(m_cache), NULL);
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

static void BindBlockListCell(ui::Widget *item, const FriendUserProfile &profile)
{
	ui::Widget *panel = item->FindChild(IDParam("", kRcoListPanel), 0);
	if (panel != NULL) {
		intrusive_ptr<graph::Surface> surf;
		panel->GetTexture(surf, 0, 0);
		if (surf.get() == NULL)
			panel->Show(common::transition::Type_Reset, NULL, NULL, 0.0f);
		if (!profile.m_panelUrl.empty())
			FriendLibRequestWidgetImage(profile.m_panelUrl.c_str(), panel);
	}
	ui::Widget *avatar = item->FindChild(IDParam("", kRcoListAvatar), 0);
	if (avatar != NULL && !profile.m_avatarUrl.empty())
		FriendLibRequestWidgetImage(profile.m_avatarUrl.c_str(), avatar);
	ui::Widget *plusIcon = item->FindChild(IDParam("", kRcoListPlus), 0);
	if (plusIcon != NULL) {
		if (profile.m_isPlus)
			plusIcon->Show(common::transition::Type_Reset, NULL, NULL, 0.0f);
		else
			plusIcon->Hide(common::transition::Type_Reset, NULL, NULL, 0.0f);
	}
	ui::Widget *onlineId = item->FindChild(IDParam("", kRcoListOnlineId), 0);
	if (onlineId != NULL) {
		wstring wideId;
		if (profile.m_npId.handle.data[0] != '\0')
			common::Utf8ToUtf16(profile.m_npId.handle.data, &wideId);
		onlineId->SetString(wideId);
	}
}

static void UnbindBlockListCell(ui::Widget *item, const FriendUserProfile &profile)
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

class BlockListItemFactory : public ui::listview::ItemFactory {
public:
	BlockListItemFactory(Callback2<ui::Widget *, int32_t> *bindCb,
			     Callback2<ui::Widget *, int32_t> *unbindCb,
			     Callback1<int32_t> *decideCb)
		: m_bindCb(bindCb),
		  m_unbindCb(unbindCb),
		  m_decideCb(decideCb),
		  m_freeList(),
		  m_disposed(false) {}
	virtual ~BlockListItemFactory();

	virtual ui::ListItem *Create(CreateParam &param);
	virtual void Dispose(DisposeParam &param);

	void OnItemDecide(int32_t type, ui::Handler *handler, ui::Event *event, void *userdata);
	bool Stop();

	Callback2<ui::Widget *, int32_t> *m_bindCb;
	Callback2<ui::Widget *, int32_t> *m_unbindCb;
	Callback1<int32_t> *m_decideCb;
	list<ui::ListItem *> m_freeList;
	bool m_disposed;
};

BlockListItemFactory::~BlockListItemFactory()
{
	if (m_bindCb != NULL)
		delete m_bindCb;
	if (m_unbindCb != NULL)
		delete m_unbindCb;
	if (m_decideCb != NULL)
		delete m_decideCb;
}

bool BlockListItemFactory::Stop()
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

ui::ListItem *BlockListItemFactory::Create(CreateParam &param)
{
	if (m_disposed)
		return NULL;
	ui::ListItem *item = NULL;
	if (m_freeList.size() == 0) {
		Plugin::TemplateOpenParam tplParam;
		if (FriendTemplateOpen(param.m_parent, IDParam("", kRcoTplBlockItem), tplParam) < 0)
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
	cell->AddEventListener(0x10000008, new MemberEventListener<BlockListItemFactory>(
		this, &BlockListItemFactory::OnItemDecide, reinterpret_cast<void *>(param.m_cell)), false);
	if (m_bindCb != NULL)
		m_bindCb->Invoke(cell, param.m_cell);
	item->SetMetaAlpha(0.0f, NULL, 0x10003, 0, 0.0f, NULL, NULL);
	item->SetMetaAlpha(1.0f, new Timer(200.0f, 0, 0, -1, NULL), 0x10003, 0, 0.0f, NULL, NULL);
	return item;
}

void BlockListItemFactory::OnItemDecide(int32_t, ui::Handler *, ui::Event *, void *userdata)
{
	if (m_decideCb != NULL)
		m_decideCb->Invoke(reinterpret_cast<intptr_t>(userdata));
}

void BlockListItemFactory::Dispose(DisposeParam &param)
{
	if (m_disposed)
		return;
	ui::ListItem *item = param.m_item;
	ui::Widget *cell = item->GetChild(0);
	if (m_unbindCb != NULL)
		m_unbindCb->Invoke(cell, param.m_cell);
	cell->DeleteEventListener(0x10000008, NULL);
	math::v4 zero(0.0f, 0.0f, 0.0f, 0.0f);
	item->SetPos(zero, NULL, 0x10000, 0, 0.0f, NULL, NULL);
	item->Hide(common::transition::Type_Reset, NULL, NULL, 0.0f);
	item->SetParent(item->m_parent, NULL, 0);
	m_freeList.push_back(item);
}

FriendBlockPage::FriendBlockPage()
	: FriendPageBase(IDParam("", kRcoPageBlock)),
	  m_menuListener(),
	  m_listView(NULL),
	  m_updateButton(NULL),
	  m_emptyMsg(NULL),
	  m_restoreIndex(-1),
	  m_itemFactory(NULL)
{
}

void FriendBlockPage::PopulateCell(ui::Widget *cell, int32_t index, void *)
{
	FriendListCache *cache = FriendBlockListDataGetCache();
	if (cache == NULL)
		return;
	const FriendUserProfile &profile = cache->GetProfileAt(index);
	BindBlockListCell(cell, profile);
	if (profile.m_relation == FRIEND_RELATION_NONE && !FriendLibIsTaskRunning()) {
		FriendLibStartTask(new FriendBlockListFetchJob(
			cache, index,
			new FriendTaskCallback1<FriendBlockPage, int32_t>(this, &FriendBlockPage::OnListFetched)));
	}
}

void FriendBlockPage::ClearCell(ui::Widget *cell, int32_t index, void *)
{
	FriendListCache *cache = FriendBlockListDataGetCache();
	if (cache == NULL)
		return;
	UnbindBlockListCell(cell, cache->GetProfileAt(index));
}

void FriendBlockPage::UpdateListView()
{
	FriendListCache *cache = FriendBlockListDataGetCache();
	m_listView->BlockSync();
	int32_t total = cache->m_totalResults;
	int32_t cur = static_cast<int32_t>(m_listView->GetCellNum(0));
	if (total > 0) {
		m_emptyMsg->Hide(common::transition::Type_Reset, NULL, NULL, 0.0f);
	} else {
		m_emptyMsg->Show(common::transition::Type_Reset, NULL, NULL, 0.0f);
		total = 0;
	}
	if (cur < total)
		m_listView->InsertCell(0, cur, static_cast<uint32_t>(total - cur));
	else if (cur > total)
		m_listView->DeleteCell(0, total, static_cast<uint32_t>(cur - total));

	int32_t genNum = static_cast<int32_t>(m_listView->GetGeneratedNum());
	for (int32_t i = 0; i < genNum; ++i) {
		ui::listview::ListPos pos = m_listView->GetGeneratedPos(i);
		ui::ListItem *item = m_listView->GetListItem(pos.m_segment, pos.m_cell);
		if (item != NULL)
			PopulateCell(item->GetChild(0), item->GetCellIndex(), NULL);
	}
	m_listView->UnblockSync();
}

void FriendBlockPage::OnRefreshDecide(int32_t eventId, ui::Handler *handler,
				      ui::Event *event, void *userdata)
{
	(void)eventId;
	(void)handler;
	(void)event;
	(void)userdata;
	FriendListCache *cache = FriendBlockListDataGetCache();
	static_cast<UpdateButtonWidget *>(m_updateButton)->StartSpin();
	ui::ListItem *first = m_listView->ScePafWidget_E744731A(0);
	m_restoreIndex = (first != NULL) ? first->GetCellIndex() : 0;
	m_listView->DeleteCell(0, 0, m_listView->GetCellNum(0));
	cache->ClearAll();
	if (FriendLibIsTaskRunning()) {
		FriendLibCancelActiveTask();
		return;
	}
	FriendLibStartTask(new FriendBlockListFetchJob(
		cache, m_restoreIndex,
		new FriendTaskCallback1<FriendBlockPage, int32_t>(this, &FriendBlockPage::OnListFetched)));
}

void FriendBlockPage::OnListFetched(int32_t result, void *)
{
	FriendListCache *cache = FriendBlockListDataGetCache();
	if (result == -1) {
		int32_t idx = m_restoreIndex;
		if (idx < 0) {
			ui::listview::ListPos pos = m_listView->GetGeneratedPos(0);
			ui::ListItem *item = m_listView->GetListItem(pos.m_segment, pos.m_cell);
			idx = (item != NULL) ? item->GetCellIndex() : 0;
		}
		FriendLibStartTask(new FriendBlockListFetchJob(
			cache, idx,
			new FriendTaskCallback1<FriendBlockPage, int32_t>(this, &FriendBlockPage::OnListFetched)));
		return;
	}
	static_cast<UpdateButtonWidget *>(m_updateButton)->StopSpin();
	if (result >= 0) {
		UpdateListView();
		if (m_restoreIndex >= 0) {
			m_listView->SetFocus(0, m_restoreIndex, static_cast<ui::ListView::FocusAlignType>(0), NULL);
			m_restoreIndex = -1;
		}
	} else {
		m_listView->DeleteCell(0, 0, m_listView->GetCellNum(0));
		cache->ClearAll();
		FriendShowErrorDialog(result, NULL);
	}
}

void FriendBlockPage::OnCellDecide(int32_t index, void *)
{
	if (FriendBlockListDataGetCache() != NULL && FriendBlockListDataSelect(index) >= 0)
		ClosePage(kFriendEventNone);
}

void FriendBlockPage::OnOpenDone()
{
	if (static_cast<UpdateButtonWidget *>(m_updateButton)->m_spinning)
		FriendLibCancelActiveTask();
	else
		OnRefreshDecide(0, NULL, NULL, NULL);
}

void FriendBlockPage::OnCancelDone()
{
	FriendTaskBase::OnCancelDone();
	if (!FriendHasActiveNetCheck())
		OnOpenDone();
}

void FriendBlockPage::OnMenuPressed(int32_t item)
{
	if (m_result == 0x7FFFFFFF && item != kFriendMenuBlock)
		FriendPageBase::OnMenuPressed(item);
}

void FriendBlockPage::ClosePageImmediate()
{
	if (m_itemFactory != NULL) {
		static_cast<BlockListItemFactory *>(m_itemFactory)->Stop();
		m_itemFactory = NULL;
	}
	FriendPageBase::ClosePageImmediate();
}

void FriendBlockPage::OnSetup()
{
	FriendListCache *cache = FriendBlockListDataGetCache();
	cache->m_totalResults = -1;

	FriendMenuState state;
	state.showMenu = true;
	state.showOption = false;
	state.callback = new FriendSelectHeaderCallback<FriendBlockPage>(
		this, reinterpret_cast<void (FriendBlockPage::*)(int32_t, void *)>(&FriendBlockPage::OnMenuPressed));
	FriendMenuApplyState(&m_menuListener, &state);

	m_listView = static_cast<ui::ListView *>(m_scene->FindChild(IDParam("", kRcoList), 0));
	m_updateButton = m_scene->FindChild(IDParam("", kRcoUpdateButton), 0);
	m_emptyMsg = m_scene->FindChild(IDParam("", kRcoMsg), 0);

	m_itemFactory = new BlockListItemFactory(
		new MemberCallback2<FriendBlockPage, ui::Widget *, int32_t>(this, &FriendBlockPage::PopulateCell),
		new FriendSelectItemUnbindCallback<FriendBlockPage>(this, &FriendBlockPage::ClearCell),
		new FriendSelectItemSelectCallback<FriendBlockPage>(this, &FriendBlockPage::OnCellDecide));
	m_listView->SetItemFactory(m_itemFactory);
	m_listView->InsertSegment(0, 1);
	m_emptyMsg->Hide(common::transition::Type_Reset, NULL, NULL, 0.0f);
	m_updateButton->AddEventListener(
		0x10000008,
		new MemberEventListener<FriendBlockPage>(this, &FriendBlockPage::OnRefreshDecide, NULL),
		false);
	static_cast<UpdateButtonWidget *>(m_updateButton)->StartSpin();
	FriendLibStartTask(new FriendBlockListFetchJob(
		cache, 0,
		new FriendTaskCallback1<FriendBlockPage, int32_t>(this, &FriendBlockPage::OnListFetched)));
}

} // namespace
