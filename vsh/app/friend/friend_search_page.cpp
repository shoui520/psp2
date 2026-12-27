/*
 * SceFriend (vs0:app/NPXS10006/eboot.bin): online ID search page
 * (page_search, 0x7C4AA5F0, 0x810035c0..0x8100511c) and player search
 * WebApi job (0x8100b112..0x8100b57c).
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
#include <timer/timer.h>
#include <widget/core/event.h>
#include <widget/core/widget.h>
#include <widget/w_busyindicator.h>
#include <widget/w_list_item.h>
#include <widget/w_list_view.h>
#include <widget/w_text.h>
#include "friend_internal.h"
#include "npp2_common.h"

using namespace paf;

namespace {

enum {
	kRcoPageSearch          = 0x7C4AA5F0u,
	kRcoClearButton         = 0x367AF89Bu,
	kRcoNumHits             = 0x252C9464u,
	kRcoList                = 0x38B62BE4u,
	kRcoMsg                 = 0x19F34EE1u,
	kRcoBusy                = 0xE18A89F9u,
	kRcoInputBox            = 0xF35F3357u,
	kRcoTplSearchItem       = 0x5BECFE15u,
	kRcoListItem            = 0x63678FEEu,
	kRcoListAvatar          = 0xEF8E97ACu,
	kRcoListOnlineId        = 0x0C2FED06u,
	kRcoListPanel           = 0x7061C2A1u,
	kRcoListMe              = 0x86BBD400u,
	kRcoListPlus            = 0xDFC31E9Cu,
	kRcoListTrophyIcon      = 0x421D32D1u,
	kRcoListTrophyText      = 0xD1FEA5F5u,
	kRcoTexDefaultAvatar    = 0xAA3E58D1u,
	kRcoStrTrophyDash       = 0xAF471967u,
	kRcoStrSearchPrompt     = 0x16B2AB72u,
	kRcoStrNoPlayersFound   = 0xD7876881u,
	kRcoStrOnlineId         = 0x40010FBFu,
	kErrOnlineIdNotFound    = (int32_t)0x8220200C
};

static void BindSearchItem(ui::Widget *item, const FriendSearchResultEntry &entry,
			   const FriendUserProfile &profile)
{
	graph::DrawObj *bgObj = item->GetDrawObj(0);
	if (bgObj != NULL) {
		uint32_t bgColor = profile.m_panelBgColor;
		if (bgObj->m_color != bgColor && bgColor != FRIEND_SELECT_DEFAULT_PANEL_COLOR) {
			item->SetMetaAlpha(0.0f, NULL, 0x10003, 0, 0.0f, NULL, NULL);
			item->SetMetaAlpha(1.0f, new Timer(200.0f, 0, 0, -1, NULL),
					   0x10003, 0, 0.0f, NULL, NULL);
		}
		bgObj->m_color = bgColor;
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
		common::Utf8ToUtf16(entry.m_npId.handle.data, &wideId);
		onlineId->SetString(wstring(wideId.c_str()));
		math::v4 dimColor(1.0f, 1.0f, 1.0f, 0.5f);
		static_cast<ui::Text *>(onlineId)->SetStyleAttribute(
			static_cast<graph::TextStyleAttribute>(2), 0, 0, dimColor);
		int32_t matchLen = entry.m_matchToIndex - entry.m_matchFromIndex;
		if (matchLen > 0) {
			math::v4 hiColor(1.0f, 1.0f, 1.0f, 1.0f);
			static_cast<ui::Text *>(onlineId)->SetStyleAttribute(
				static_cast<graph::TextStyleAttribute>(2),
				static_cast<uint32_t>(entry.m_matchFromIndex),
				static_cast<uint32_t>(matchLen), hiColor);
		}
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

	int32_t relation = profile.m_relation;
	ui::Widget *selfBadge = item->FindChild(IDParam("", kRcoListMe), 0);
	ui::Widget *plusIcon = item->FindChild(IDParam("", kRcoListPlus), 0);
	if (selfBadge != NULL && plusIcon != NULL) {
		if (relation == FRIEND_RELATION_SELF) {
			math::v4 pos = profile.m_isPlus ? math::v4(-288.0f, -17.0f, 0.0f, 0.0f)
							: math::v4(-288.0f, 0.0f, 0.0f, 0.0f);
			selfBadge->SetPos(pos, NULL, 0x10000, 0, 0.0f, NULL, NULL);
			selfBadge->Show(common::transition::Type_Reset, NULL, NULL, 0.0f);
		} else {
			selfBadge->Hide(common::transition::Type_Reset, NULL, NULL, 0.0f);
		}
		if (profile.m_isPlus) {
			math::v4 pos = (relation == FRIEND_RELATION_SELF)
				? math::v4(-288.0f, 17.0f, 0.0f, 0.0f)
				: math::v4(-288.0f, 0.0f, 0.0f, 0.0f);
			plusIcon->SetPos(pos, NULL, 0x10000, 0, 0.0f, NULL, NULL);
			plusIcon->Show(common::transition::Type_Reset, NULL, NULL, 0.0f);
		} else {
			plusIcon->Hide(common::transition::Type_Reset, NULL, NULL, 0.0f);
		}
	}

	int32_t trophyLevel = profile.m_trophyLevel;
	ui::Widget *trophyIcon = item->FindChild(IDParam("", kRcoListTrophyIcon), 0);
	ui::Widget *trophyText = item->FindChild(IDParam("", kRcoListTrophyText), 0);
	if (trophyIcon != NULL && trophyText != NULL) {
		if ((relation == FRIEND_RELATION_SELF || relation == FRIEND_RELATION_FRIEND) &&
		    trophyLevel >= 0) {
			trophyIcon->Show(common::transition::Type_Reset, NULL, NULL, 0.0f);
			if (trophyLevel != 0) {
				FriendLibSetNumberText(trophyText, trophyLevel, 3);
			} else {
				const wchar_t *dash = FriendGetString(IDParam("", kRcoStrTrophyDash));
				wstring w;
				if (dash != NULL)
					w.assign(dash);
				trophyText->SetString(w);
			}
			trophyText->Show(common::transition::Type_Reset, NULL, NULL, 0.0f);
		} else {
			trophyIcon->Hide(common::transition::Type_Reset, NULL, NULL, 0.0f);
			wstring empty;
			trophyText->SetString(empty);
			trophyText->Hide(common::transition::Type_Reset, NULL, NULL, 0.0f);
		}
	}
}

static void UnbindSearchItem(ui::Widget *item, const FriendSearchResultEntry &entry,
			     const FriendUserProfile &profile)
{
	(void)entry;
	if (!profile.m_avatarUrl.empty()) {
		ui::Widget *avatar = item->FindChild(IDParam("", kRcoListAvatar), 0);
		if (avatar != NULL) {
			FriendLibCancelWidgetImage(profile.m_avatarUrl.c_str(), avatar);
			intrusive_ptr<graph::Surface> empty;
			avatar->SetTexture(empty, 0, 0);
		}
	}
	if (!profile.m_panelUrl.empty()) {
		ui::Widget *panel = item->FindChild(IDParam("", kRcoListPanel), 0);
		if (panel != NULL) {
			FriendLibCancelWidgetImage(profile.m_panelUrl.c_str(), panel);
			intrusive_ptr<graph::Surface> empty;
			panel->SetTexture(empty, 0, 0);
		}
	}
	ui::Widget *onlineId = item->FindChild(IDParam("", kRcoListOnlineId), 0);
	if (onlineId != NULL) {
		wstring empty;
		onlineId->SetString(empty);
	}
	ui::Widget *trophyText = item->FindChild(IDParam("", kRcoListTrophyText), 0);
	if (trophyText != NULL) {
		wstring empty;
		trophyText->SetString(empty);
	}
}

class SearchBatchProfileHandler : public FriendWebApiResponseHandler {
public:
	explicit SearchBatchProfileHandler(FriendSearchProfileList *profiles)
		: m_profiles(profiles) {}
	virtual ~SearchBatchProfileHandler() {}

	virtual int32_t InitParser(void *parserCtx)
	{
		return m_profiles->m_activePage->InitJsonParser(parserCtx);
	}

	FriendSearchProfileList *m_profiles;
};

class FriendSearchProfileBatchJob : public FriendWebApiJob {
public:
	FriendSearchProfileBatchJob(FriendSearchResultList *results,
				    FriendSearchProfileList *profiles,
				    int32_t index,
				    Callback1<int32_t> *callback)
		: FriendWebApiJob(callback),
		  m_results(results),
		  m_profiles(profiles),
		  m_offset(20 * (index / 20))
	{
		if (m_profiles == NULL || m_profiles->BeginFetch() < 0)
			m_profiles = NULL;
	}
	virtual ~FriendSearchProfileBatchJob() {}

	virtual int32_t Run()
	{
		return RunRequest();
	}

	int32_t RunRequest()
	{
		int32_t end = m_results->m_total;
		if (m_offset + 20 < end)
			end = m_offset + 20;
		if (end <= m_offset || m_profiles == NULL || m_profiles->m_activePage == NULL)
			return 0;
		FriendSearchProfilePage *page = m_profiles->m_activePage;
		page->Init(m_results, m_offset, end - m_offset);
		string path = "/v1/profiles?fields=npId,avatarUrl,panelBgc,panelUrl,plus,trophySummary,relation&avatarSize=n&usageType=1&onlineId=";
		int32_t count = 0;
		for (int32_t i = m_offset; i < end; ++i) {
			FriendUserProfile *prof = page->GetAt(i);
			if (prof != NULL && prof->m_npId.handle.data[0] != '\0' &&
			    prof->m_npId.handle.data[0] != ' ') {
				char buf[18];
				if (count == 0)
					sce_paf_snprintf(buf, sizeof(buf), "%s", prof->m_npId.handle.data);
				else
					sce_paf_snprintf(buf, sizeof(buf), ",%s", prof->m_npId.handle.data);
				path += buf;
				++count;
			}
		}
		if (count == 0)
			return 0;
		return ExecuteRequest("userProfile", path.c_str(),
				      new SearchBatchProfileHandler(m_profiles), NULL);
	}

	virtual void NotifyCallback(int32_t result)
	{
		if (m_profiles != NULL)
			m_profiles->EndFetch(result);
		FriendLibAsyncTask::NotifyCallback(result);
	}

	FriendSearchResultList *m_results;
	FriendSearchProfileList *m_profiles;
	int32_t m_offset;
};

static bool s_friendFinderUnavailable = false;

class SearchResultJsonHandler : public FriendWebApiResponseHandler {
public:
	explicit SearchResultJsonHandler(FriendSearchResultList *results)
		: m_results(results) {}
	virtual ~SearchResultJsonHandler() {}

	virtual int32_t InitParser(void *parserCtx)
	{
		return m_results->m_activePage->InitJsonParser(parserCtx, 20);
	}

	FriendSearchResultList *m_results;
};

class SearchExactProfileHandler : public FriendWebApiResponseHandler {
public:
	explicit SearchExactProfileHandler(FriendUserProfile *profile)
		: m_profile(profile) {}
	virtual ~SearchExactProfileHandler() {}

	virtual int32_t InitParser(void *parserCtx)
	{
		return FriendInitUserProfileParser(m_profile, parserCtx);
	}

	FriendUserProfile *m_profile;
};

class SearchExactUserProfile : public FriendUserProfile {
public:
	SearchExactUserProfile() : FriendUserProfile() {}
	virtual ~SearchExactUserProfile() {}
};

class FriendSearchJob : public job::JobItem {
public:
	FriendSearchJob(const string &query, FriendSearchResultList *results,
			int32_t offset, Callback1<int32_t> *callback)
		: job::JobItem("SceFriendSearch", NULL),
		  m_requestId(-1),
		  m_query(),
		  m_results(results),
		  m_offset(20 * (offset / 20)),
		  m_callback(callback),
		  m_exactProfile()
	{
		m_query.assign(query);
		if (m_results->BeginFetch() < 0)
			m_results = NULL;
	}

	virtual ~FriendSearchJob()
	{
		if (m_callback != NULL) {
			delete m_callback;
			m_callback = NULL;
		}
	}

	virtual void Cancel()
	{
		job::JobItem::Cancel();
		if (m_requestId >= 0)
			sceNpWebApiAbortRequest(m_requestId);
	}

	int32_t ExecuteRequest(const char *apiGroup, const char *path,
			       FriendWebApiResponseHandler *handler)
	{
		int32_t ret = 0;
		if (handler != NULL) {
			ret = SceNpWebApi_0D910413(
				FriendWebApiGetContext(), apiGroup, path, 0, 0, 0, &m_requestId);
			if (ret >= 0) {
				if (IsCanceled()) {
					ret = -1;
				} else {
					ret = sceNpWebApiSendRequest(m_requestId, NULL, 0);
					if (ret < 0) {
						if ((ret == static_cast<int32_t>(0x82200400u) ||
						     ret == static_cast<int32_t>(0x82200401u)) &&
						    !s_friendFinderUnavailable) {
							s_friendFinderUnavailable = true;
							ret = -4;
						}
					} else if (IsCanceled()) {
						ret = -1;
					} else {
						int status = 0;
						ret = sceNpWebApiGetHttpStatusCode(m_requestId, &status);
						if (ret >= 0) {
							void *readBuf = FriendWebApiGetReadBuffer();
							if (status == 200) {
								void *parser = ::operator new(0x740);
								if (parser == NULL) {
									ret = kFriendErrOutOfMemory;
								} else {
									ret = handler->InitParser(parser);
									while (ret >= 0) {
										if (IsCanceled()) {
											ret = -1;
											break;
										}
										ret = sceNpWebApiReadData(
											m_requestId, readBuf, 0x4000);
										if (ret <= 0)
											break;
										ret = SceNpCommonPs4_F5EE219F(
											parser, readBuf,
											static_cast<SceSize>(ret));
									}
									::operator delete(parser);
								}
							} else {
								ret = sceNpWebApiReadData(
									m_requestId, readBuf, 0x4000);
								if (ret >= 0) {
									if (ret == 0)
										ret = kFriendErrNoBody;
									else
										ret = sceNpWebApiGetErrorCode(
											status, readBuf,
											static_cast<SceSize>(ret));
								}
							}
						}
					}
				}
			}
		}

		if (m_requestId >= 0) {
			sceNpWebApiDeleteRequest(m_requestId);
			m_requestId = -1;
		}
		if (handler != NULL)
			delete handler;
		return ret;
	}

	int32_t RunExactLookup()
	{
		if (m_results == NULL)
			return kFriendErrNotFound;
		char path[256];
		sce_paf_snprintf(
			path, sizeof(path),
			"/v1/users/%s/profile?fields=npId&usageType=1",
			m_query.c_str());
		int32_t res = ExecuteRequest(
			"userProfile", path, new SearchExactProfileHandler(&m_exactProfile));
		if (res == kErrOnlineIdNotFound) {
			m_results->m_activePage->AddExactResult(NULL);
			return 0;
		}
		if (res >= 0)
			m_results->m_activePage->AddExactResult(&m_exactProfile);
		return res;
	}

	virtual int Run()
	{
		return RunRequest();
	}

	int RunRequest()
	{
		if (s_friendFinderUnavailable)
			return RunExactLookup();
		if (m_results == NULL)
			return kFriendErrNotFound;
		string escaped;
		npp2::FriendLibUriEscape(escaped, m_query.c_str());
		char path[256];
		sce_paf_snprintf(
			path, sizeof(path),
			"/v1/users/me/search?query=%s&searchFields=onlineId&fields=onlineId&offset=%d&limit=%d",
			escaped.c_str(), m_offset, 20);
		int32_t res = ExecuteRequest(
			"friendFinder", path, new SearchResultJsonHandler(m_results));
		if (res == -4)
			return RunExactLookup();
		if (res >= 0)
			m_results->m_activePage->PadResults(20);
		return res;
	}

	virtual void Finish(int result)
	{
		if (IsCanceled())
			result = -1;
		FriendSearchClearActiveJob();
		OnFinish(result);
	}

	virtual void OnFinish(int result)
	{
		if (m_results != NULL)
			m_results->FinishFetch(result);
		if (m_callback != NULL) {
			Callback1<int32_t> *cb = m_callback;
			m_callback = NULL;
			cb->Invoke(result);
			delete cb;
		}
	}

	SceInt64 m_requestId;
	string m_query;
	FriendSearchResultList *m_results;
	int32_t m_offset;
	Callback1<int32_t> *m_callback;
	SearchExactUserProfile m_exactProfile;
};

class SearchListItemFactory : public ui::listview::ItemFactory {
public:
	SearchListItemFactory(Callback2<ui::Widget *, int32_t> *bindCb,
			      Callback2<ui::Widget *, int32_t> *unbindCb,
			      Callback1<int32_t> *decideCb)
		: m_bindCb(bindCb),
		  m_unbindCb(unbindCb),
		  m_decideCb(decideCb),
		  m_freeList(),
		  m_disposed(false) {}
	virtual ~SearchListItemFactory();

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

SearchListItemFactory::~SearchListItemFactory()
{
	if (m_bindCb != NULL)
		delete m_bindCb;
	if (m_unbindCb != NULL)
		delete m_unbindCb;
	if (m_decideCb != NULL)
		delete m_decideCb;
}

bool SearchListItemFactory::Stop()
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

ui::ListItem *SearchListItemFactory::Create(CreateParam &param)
{
	if (m_disposed)
		return NULL;
	ui::ListItem *item = NULL;
	if (m_freeList.size() == 0) {
		Plugin::TemplateOpenParam tplParam;
		if (FriendTemplateOpen(param.m_parent, IDParam("", kRcoTplSearchItem), tplParam) < 0)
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
	cell->AddEventListener(0x10000008, new MemberEventListener<SearchListItemFactory>(
		this, &SearchListItemFactory::OnItemDecide, reinterpret_cast<void *>(param.m_cell)), false);
	if (m_bindCb != NULL)
		m_bindCb->Invoke(cell, param.m_cell);
	item->SetMetaAlpha(0.0f, NULL, 0x10003, 0, 0.0f, NULL, NULL);
	item->SetMetaAlpha(1.0f, new Timer(200.0f, 0, 0, -1, NULL), 0x10003, 0, 0.0f, NULL, NULL);
	return item;
}

void SearchListItemFactory::OnItemDecide(int32_t, ui::Handler *, ui::Event *, void *userdata)
{
	if (m_decideCb != NULL)
		m_decideCb->Invoke(reinterpret_cast<intptr_t>(userdata));
}

void SearchListItemFactory::Dispose(DisposeParam &param)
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

FriendSearchPage::FriendSearchPage()
	: FriendPageBase(IDParam("", kRcoPageSearch)),
	  m_menuListener(),
	  m_imeBox(),
	  m_itemFactory(NULL),
	  m_clearButton(NULL),
	  m_numHits(NULL),
	  m_listView(NULL),
	  m_msg(NULL),
	  m_busy(NULL),
	  m_searchPending(false),
	  m_debounceActive(false),
	  m_selectedIndex(-1)
{
}

void FriendSearchPage::SetBusy(bool busy)
{
	if (busy) {
		m_busy->Show(common::transition::Type_Reset, NULL, NULL, 0.0f);
		m_busy->Start();
	} else {
		m_busy->Stop();
		m_busy->Hide(common::transition::Type_Reset, NULL, NULL, 0.0f);
	}
}

void FriendSearchPage::UpdateEmptyMessage(const IDParam &id)
{
	if (id.m_idhash != 0) {
		m_msg->Show(common::transition::Type_Reset, new Timer(200.0f, 0, 0, -1, NULL), NULL, 0.0f);
		const wchar_t *text = FriendGetString(id);
		wstring w;
		if (text != NULL)
			w.assign(text);
		m_msg->SetString(w);
	} else {
		wstring empty;
		m_msg->SetString(empty);
		m_msg->Hide(common::transition::Type_Reset, NULL, NULL, 0.0f);
	}
}

void FriendSearchPage::UpdateNumHits(int32_t count)
{
	if (count >= 0) {
		m_numHits->Show(common::transition::Type_Reset, new Timer(200.0f, 0, 0, -1, NULL), NULL, 0.0f);
		FriendLibSetNumberText(m_numHits, count, 31);
	} else {
		wstring empty;
		m_numHits->SetString(empty);
		m_numHits->Hide(common::transition::Type_Reset, NULL, NULL, 0.0f);
	}
}

void FriendSearchPage::UpdateClearButton()
{
	if (FriendHasFrontTouch() || !FriendIsImeActive()) {
		if (g_searchData->m_input.m_len != 0)
			m_clearButton->Show(common::transition::Type_Reset, new Timer(200.0f, 0, 0, -1, NULL), NULL, 0.0f);
		else
			m_clearButton->Hide(common::transition::Type_Reset, NULL, NULL, 0.0f);
	}
}

void FriendSearchPage::PopulateCell(ui::Widget *cell, int32_t index, void *)
{
	if (g_searchData == NULL)
		return;
	FriendSearchResultList *results = &g_searchData->m_results;
	FriendSearchProfileList *profiles = &g_searchData->m_profiles;
	const FriendSearchResultEntry &entry = results->GetAt(index);
	FriendUserProfile *profile = &profiles->GetAt(index);
	if (profile->m_npId.handle.data[0] != '\0' &&
	    (entry.m_npId.handle.data[0] == '\0' || !profile->MatchesNpId(entry.m_npId))) {
		profiles->InvalidateAt(index);
		profile = &profiles->GetAt(index);
	}
	BindSearchItem(cell, entry, *profile);
	if (entry.m_npId.handle.data[0] != '\0') {
		if (profile->m_npId.handle.data[0] == '\0' && !FriendLibIsTaskRunning()) {
			FriendLibStartTask(new FriendSearchProfileBatchJob(
				results, profiles, index,
				new FriendTaskCallback1<FriendSearchPage, int32_t>(
					this, &FriendSearchPage::OnProfileBatchDone)));
		}
	} else if (!FriendSearchHasActiveJob()) {
		string query;
		g_searchData->m_input.GetUtf8(query);
		FriendSearchStartJob(new FriendSearchJob(
			query, results, index,
			new MemberCallback1<FriendSearchPage, int32_t>(
				this, &FriendSearchPage::OnSearchDone)));
	}
}

void FriendSearchPage::ClearCell(ui::Widget *cell, int32_t index, void *)
{
	if (g_searchData == NULL)
		return;
	const FriendSearchResultEntry &entry = g_searchData->m_results.GetAt(index);
	const FriendUserProfile &profile = g_searchData->m_profiles.GetAt(index);
	UnbindSearchItem(cell, entry, profile);
}

void FriendSearchPage::OnProfileBatchDone(int32_t result, void *)
{
	if (result < -1)
		return;
	m_listView->BlockSync();
	int32_t total = g_searchData->m_results.m_total;
	int32_t cur = static_cast<int32_t>(m_listView->GetCellNum(0));
	if (total < 0)
		total = 0;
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

void FriendSearchPage::OnSearchDone(int32_t result, void *)
{
	if (m_result != 0x7FFFFFFF) {
		if (!m_active)
			Cancel();
		return;
	}
	if (result == -1) {
		if (g_searchData->m_input.m_len >= 3 && !m_debounceActive) {
			m_searchPending = true;
			string query;
			g_searchData->m_input.GetUtf8(query);
			FriendSearchStartJob(new FriendSearchJob(
				query, &g_searchData->m_results, 0,
				new MemberCallback1<FriendSearchPage, int32_t>(
					this, &FriendSearchPage::OnSearchDone)));
		}
		return;
	}
	SetBusy(false);
	if (result >= 0) {
		int32_t total = g_searchData->m_results.m_firstTotal;
		UpdateNumHits(total);
		if (total == 0)
			UpdateEmptyMessage(IDParam("", kRcoStrNoPlayersFound));
		OnProfileBatchDone(0, NULL);
		if (m_selectedIndex >= 0) {
			m_listView->SetFocus(0, m_selectedIndex, static_cast<ui::ListView::FocusAlignType>(0), NULL);
			m_selectedIndex = -1;
		}
	} else {
		m_listView->DeleteCell(0, 0, m_listView->GetCellNum(0));
		g_searchData->Clear();
		if (FriendLibIsTaskRunning())
			FriendLibCancelActiveTask();
		UpdateEmptyMessage(IDParam("", kRcoStrSearchPrompt));
		UpdateNumHits(-1);
		FriendShowErrorDialog(result, NULL);
	}
}

void FriendSearchPage::OnQueryChanged(int32_t eventId, ui::Handler *handler,
				      ui::Event *event, void *userdata)
{
	(void)eventId;
	(void)event;
	(void)userdata;
	wstring text;
	static_cast<ui::Widget *>(handler)->GetString(text, 0);
	if (g_searchData->m_input.EqualsWide(text))
		return;
	g_searchData->m_input.SetWide(text.c_str());
	UpdateClearButton();
	UpdateNumHits(-1);
	m_listView->DeleteCell(0, 0, m_listView->GetCellNum(0));
	g_searchData->Reset();
	if (FriendSearchHasActiveJob())
		FriendSearchCancelActiveJob();
	if (FriendLibIsTaskRunning())
		FriendLibCancelActiveTask();
	m_scene->KillTimer(0x1000000);
	m_debounceActive = false;
	if (g_searchData->m_input.m_len < 3) {
		SetBusy(false);
		UpdateEmptyMessage(IDParam("", kRcoStrSearchPrompt));
	} else {
		UpdateEmptyMessage(IDParam("", 0));
		SetBusy(true);
		m_debounceActive = true;
		m_scene->SetTimerListener(
			0x1000000, 700.0f,
			new MemberEventListener<FriendSearchPage>(this, &FriendSearchPage::OnDebounceTimer, NULL));
	}
}

void FriendSearchPage::OnDebounceTimer(int32_t eventId, ui::Handler *handler,
				       ui::Event *event, void *userdata)
{
	(void)eventId;
	(void)handler;
	(void)event;
	(void)userdata;
	m_debounceActive = false;
	if (!FriendSearchHasActiveJob()) {
		m_searchPending = true;
		string query;
		g_searchData->m_input.GetUtf8(query);
		FriendSearchStartJob(new FriendSearchJob(
			query, &g_searchData->m_results, 0,
			new MemberCallback1<FriendSearchPage, int32_t>(
				this, &FriendSearchPage::OnSearchDone)));
	}
}

void FriendSearchPage::OnEditBegin(int32_t eventId, ui::Handler *handler,
				   ui::Event *event, void *userdata)
{
	(void)eventId;
	(void)handler;
	(void)event;
	(void)userdata;
	math::v4 size(800.0f, 137.0f, 0.0f, 0.0f);
	m_listView->SetSize(size, new Timer(200.0f, 0, 0, -1, NULL), 0x10004, 0, 0.0f, NULL, NULL);
	if (!FriendHasFrontTouch())
		m_clearButton->Hide(common::transition::Type_Reset, NULL, NULL, 0.0f);
	m_searchPending = false;
}

void FriendSearchPage::OnEditEnd(int32_t eventId, ui::Handler *handler,
				 ui::Event *event, void *userdata)
{
	(void)eventId;
	(void)handler;
	(void)event;
	(void)userdata;
	if (!FriendHasFrontTouch())
		UpdateClearButton();
	math::v4 size(800.0f, 384.0f, 0.0f, 0.0f);
	m_listView->SetSize(size, new Timer(200.0f, 0, 0, -1, NULL), 0x10004, 0, 0.0f, NULL, NULL);
	m_imeBox.RestoreFocus();
	bool wasDebounce = m_debounceActive;
	m_scene->KillTimer(0x1000000);
	m_debounceActive = false;
	if (!FriendSearchHasActiveJob()) {
		if (m_searchPending) {
			if (wasDebounce) {
				m_searchPending = true;
				string query;
				g_searchData->m_input.GetUtf8(query);
				FriendSearchStartJob(new FriendSearchJob(
					query, &g_searchData->m_results, 0,
					new MemberCallback1<FriendSearchPage, int32_t>(
						this, &FriendSearchPage::OnSearchDone)));
			}
		} else if (g_searchData->m_input.m_len >= 3 && g_searchData->m_results.m_total < 0) {
			UpdateEmptyMessage(IDParam("", 0));
			SetBusy(true);
			m_searchPending = true;
			string query;
			g_searchData->m_input.GetUtf8(query);
			FriendSearchStartJob(new FriendSearchJob(
				query, &g_searchData->m_results, 0,
				new MemberCallback1<FriendSearchPage, int32_t>(
					this, &FriendSearchPage::OnSearchDone)));
		}
	}
}

void FriendSearchPage::OnCellDecide(int32_t index, void *)
{
	if (g_searchData != NULL && FriendSearchListDataSelect(index) >= 0)
		ClosePage(kFriendEventNone);
}

void FriendSearchPage::OnClearDecide(int32_t eventId, ui::Handler *handler,
				     ui::Event *event, void *userdata)
{
	(void)eventId;
	(void)handler;
	(void)event;
	(void)userdata;
	g_searchData->m_input.SetWide(NULL);
	m_imeBox.SyncFromField();
	UpdateClearButton();
	UpdateNumHits(-1);
	m_listView->DeleteCell(0, 0, m_listView->GetCellNum(0));
	g_searchData->Reset();
	if (FriendSearchHasActiveJob())
		FriendSearchCancelActiveJob();
	if (FriendLibIsTaskRunning())
		FriendLibCancelActiveTask();
	m_scene->KillTimer(0x1000000);
	m_debounceActive = false;
	SetBusy(false);
	UpdateEmptyMessage(IDParam("", kRcoStrSearchPrompt));
}

void FriendSearchPage::Cancel()
{
	if (FriendSearchHasActiveJob())
		FriendSearchCancelActiveJob();
	else
		FriendPageBase::Cancel();
}

void FriendSearchPage::OnCancelDone()
{
	FriendCloseImeIfActive();
	FriendTaskBase::OnCancelDone();
}

void FriendSearchPage::OnMenuPressed(int32_t item)
{
	if (m_result == 0x7FFFFFFF && item != kFriendMenuSearch)
		FriendPageBase::OnMenuPressed(item);
}

void FriendSearchPage::ClosePageImmediate()
{
	if (m_itemFactory != NULL) {
		static_cast<SearchListItemFactory *>(m_itemFactory)->Stop();
		m_itemFactory = NULL;
	}
	FriendPageBase::ClosePageImmediate();
}

void FriendSearchPage::ClosePage(int32_t result)
{
	ui::Widget *inputBox = m_scene->FindChild(IDParam("", kRcoInputBox), 0);
	inputBox->DeleteEventListener(0x10000007, NULL);
	inputBox->DeleteEventListener(0x10000008, NULL);
	inputBox->DeleteEventListener(0x1000000C, NULL);
	m_imeBox.Term();
	m_scene->KillTimer(0x1000000);
	FriendPageBase::ClosePage(result);
}

void FriendSearchPage::OnSetup()
{
	m_selectedIndex = g_searchData->m_selectedIndex;
	g_searchData->Reset();

	FriendMenuState state;
	state.showMenu = true;
	state.showOption = false;
	state.callback = new FriendSelectHeaderCallback<FriendSearchPage>(
		this, reinterpret_cast<void (FriendSearchPage::*)(int32_t, void *)>(&FriendPageBase::OnMenuPressed));
	FriendMenuApplyState(&m_menuListener, &state);

	m_clearButton = m_scene->FindChild(IDParam("", kRcoClearButton), 0);
	m_numHits = m_scene->FindChild(IDParam("", kRcoNumHits), 0);
	m_listView = static_cast<ui::ListView *>(m_scene->FindChild(IDParam("", kRcoList), 0));
	m_msg = m_scene->FindChild(IDParam("", kRcoMsg), 0);
	m_busy = static_cast<ui::BusyIndicator *>(m_scene->FindChild(IDParam("", kRcoBusy), 0));

	ui::Widget *inputBox = m_scene->FindChild(IDParam("", kRcoInputBox), 0);
	OnlineIdInputField *input = FriendSearchListDataGetInput();
	m_imeBox.Init(inputBox, input, NULL, 0);
	const wchar_t *onlineIdHint = FriendGetString(IDParam("", kRcoStrOnlineId));
	wstring hintWide;
	if (onlineIdHint != NULL)
		hintWide.assign(onlineIdHint);
	ScePafWidget_3CA096AE(static_cast<ui::Text *>(inputBox), hintWide);
	inputBox->AddEventListener(
		0x10000007,
		new MemberEventListener<FriendSearchPage>(this, &FriendSearchPage::OnEditBegin, NULL),
		false);
	inputBox->AddEventListener(
		0x10000008,
		new MemberEventListener<FriendSearchPage>(this, &FriendSearchPage::OnEditEnd, NULL),
		false);
	inputBox->AddEventListener(
		0x1000000C,
		new MemberEventListener<FriendSearchPage>(this, &FriendSearchPage::OnQueryChanged, NULL),
		false);

	m_clearButton->AddEventListener(
		0x10000008,
		new MemberEventListener<FriendSearchPage>(this, &FriendSearchPage::OnClearDecide, NULL),
		false);
	UpdateClearButton();
	UpdateNumHits(-1);

	m_itemFactory = new SearchListItemFactory(
		new MemberCallback2<FriendSearchPage, ui::Widget *, int32_t>(this, &FriendSearchPage::PopulateCell),
		new FriendSelectItemUnbindCallback<FriendSearchPage>(this, &FriendSearchPage::ClearCell),
		new FriendSelectItemSelectCallback<FriendSearchPage>(this, &FriendSearchPage::OnCellDecide));
	m_listView->SetItemFactory(m_itemFactory);
	m_listView->InsertSegment(0, 1);
	m_listView->EnableAnchor(true);
	if (input->m_len < 3) {
		UpdateEmptyMessage(IDParam("", kRcoStrSearchPrompt));
		SetBusy(false);
	} else {
		UpdateEmptyMessage(IDParam("", 0));
		SetBusy(true);
		m_searchPending = true;
		int32_t offset = (m_selectedIndex >= 0) ? m_selectedIndex : 0;
		string query;
		input->GetUtf8(query);
		FriendSearchStartJob(new FriendSearchJob(
			query, &g_searchData->m_results, offset,
			new MemberCallback1<FriendSearchPage, int32_t>(
				this, &FriendSearchPage::OnSearchDone)));
	}
}

} // namespace
