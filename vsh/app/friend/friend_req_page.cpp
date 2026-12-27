/*
 * SceFriend (vs0:app/NPXS10006/eboot.bin): friend requests page
 * (0xB11880AA, 0x81006dc0..0x810086ae) and received/sent request list
 * fetch jobs (0x8100b97e..0x8100bb9f).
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
#include <math/math.h>
#include <timer/timer.h>
#include <widget/core/event.h>
#include <widget/core/widget.h>
#include <widget/w_list_item.h>
#include <widget/w_list_view.h>
#include <widget/w_progress_bar.h>
#include "friend_internal.h"
#include "npp2_common.h"

using namespace paf;

namespace {

class FriendReqDeleteProgressCallback : public MemberCallback1<FriendReqPage, int32_t> {
public:
	explicit FriendReqDeleteProgressCallback(FriendReqPage *page)
		: MemberCallback1<FriendReqPage, int32_t>(page, &FriendReqPage::OnDeleteProgress) {}

	virtual ~FriendReqDeleteProgressCallback() {}
};

enum {
	kRcoPageFriendReq   = 0xB11880AAu,
	kRcoList            = 0x38B62BE4u,
	kRcoUpdateButton    = 0x9621BB66u,
	kRcoTplReqItem      = 0x83373696u,
	kRcoTplReqHeader    = 0xB0EA3698u,
	kRcoTplReqTitle     = 0xEFFF8B0Au,
	kRcoListItem        = 0x63678FEEu,
	kRcoListPanel       = 0x7061C2A1u,
	kRcoListAvatar      = 0xEF8E97ACu,
	kRcoListPlus        = 0xDFC31E9Cu,
	kRcoListOnlineId    = 0x0C2FED06u,
	kRcoListStatus      = 0x0ABD0555u,
	kRcoListMsgButton   = 0x6B6D2E18u,
	kRcoTexDefaultAvatar = 0xAA3E58D1u,
	kRcoStrReceived     = 0x3504056Fu,
	kRcoStrSent         = 0x1C52B0F2u,
	kRcoStrWait         = 0x632B6733u,
	kRcoStrAccept       = 0x3C990E33u,
	kRcoStrOpen         = 0x113068C8u,
	kRcoStrDeleteAll    = 0x72C78A9Eu,
	kRcoStrDeleteAllAsk = 0xB1EA63C2u
};

class ReqListJsonHandler : public FriendWebApiResponseHandler {
public:
	explicit ReqListJsonHandler(FriendListCache *cache) : m_cache(cache) {}
	virtual ~ReqListJsonHandler() {}

	virtual int32_t InitParser(void *parserCtx)
	{
		if (m_cache == NULL || m_cache->m_fetchingPage == NULL)
			return kFriendErrNotFound;
		return m_cache->m_fetchingPage->InitJsonParser(parserCtx, 20);
	}

	FriendListCache *m_cache;
};

class FriendReqFetchJob;

class ReqCountJsonHandler : public FriendWebApiResponseHandler {
public:
	explicit ReqCountJsonHandler(FriendReqFetchJob *job) : m_job(job) {}
	virtual ~ReqCountJsonHandler() {}
	virtual int32_t InitParser(void *parserCtx);

	FriendReqFetchJob *m_job;
};

class ReqMismatchListJsonHandler : public FriendWebApiResponseHandler {
public:
	explicit ReqMismatchListJsonHandler(FriendListCache *cache) : m_cache(cache) {}
	virtual ~ReqMismatchListJsonHandler() {}

	virtual int32_t InitParser(void *parserCtx)
	{
		return m_cache->m_fetchingPage->InitJsonParser(parserCtx, 20);
	}

	FriendListCache *m_cache;
};

class ReqMismatchCountJsonHandler : public FriendWebApiResponseHandler {
public:
	explicit ReqMismatchCountJsonHandler(FriendReqFetchJob *job) : m_job(job) {}
	virtual ~ReqMismatchCountJsonHandler() {}
	virtual int32_t InitParser(void *parserCtx);

	FriendReqFetchJob *m_job;
};

class FriendReqFetchJob : public FriendWebApiJob {
public:
	FriendReqFetchJob(int32_t tab, FriendListCache *recvCache,
			  FriendListCache *sentCache, int32_t index,
			  Callback1<int32_t> *callback)
		: FriendWebApiJob(callback),
		  m_tab(tab),
		  m_primaryCache(NULL),
		  m_otherCache(NULL),
		  m_offset(20 * (index / 20)),
		  m_otherTotal(-1)
	{
		if (m_tab != 0) {
			m_primaryCache = sentCache;
			m_otherCache = recvCache;
		} else {
			m_primaryCache = recvCache;
			m_otherCache = sentCache;
		}
		if (m_primaryCache->BeginFetch() < 0)
			m_primaryCache = NULL;
	}
	virtual ~FriendReqFetchJob() {}

	int32_t HandleCountJsonEvent(int eventType, int tokenKind, int depth,
				     uint32_t keyIndex, int arrayIndex,
				     const JsonTokenValue *val)
	{
		(void)eventType;
		(void)arrayIndex;
		if (tokenKind == 6 && val != NULL && depth == 1 && keyIndex == 0u)
			ParseJsonInt(val, &m_otherTotal);
		return 0;
	}

	static int CountJsonCallbackThunk(int eventType, int tokenKind, int depth,
					  uint32_t keyIndex, int arrayIndex,
					  void *val, int reserved, void *userData)
	{
		(void)reserved;
		return static_cast<FriendReqFetchJob *>(userData)->HandleCountJsonEvent(
			eventType, tokenKind, depth, keyIndex, arrayIndex,
			static_cast<const JsonTokenValue *>(val));
	}

	int32_t FetchPrimaryTab()
	{
		if (m_primaryCache == NULL)
			return kFriendErrNotFound;
		const char *fmt = (m_tab != 0)
			? "/v1/users/me/friendList/sentRequests?requestType=friend,oneStepCloseFriend&fields=npId,avatarUrls,panelBgc,panelUrl,plus&offset=%d&limit=%d&sort=onlineId&avatarSizes=n"
			: "/v1/users/me/friendList/receivedRequests?requestType=friend,oneStepCloseFriend&fields=npId,avatarUrls,panelBgc,panelUrl,plus,requestMessageFlag&offset=%d&limit=%d&sort=onlineId&avatarSizes=n";
		char path[256];
		sce_paf_snprintf(path, sizeof(path), fmt, m_offset, 20);
		return ExecuteRequest("userProfile", path, new ReqListJsonHandler(m_primaryCache), NULL);
	}

	int32_t FetchOtherTabCount()
	{
		const char *tabName = (m_tab != 0) ? "receivedRequests" : "sentRequests";
		char path[256];
		sce_paf_snprintf(
			path, sizeof(path),
			"/v1/users/me/friendList/%s?requestType=friend,oneStepCloseFriend&limit=0",
			tabName);
		return ExecuteRequest("userProfile", path, new ReqCountJsonHandler(this), NULL);
	}

	int32_t FetchTabList(const char *friendStatus)
	{
		if (m_primaryCache == NULL)
			return kFriendErrNotFound;
		char path[256];
		sce_paf_snprintf(
			path, sizeof(path),
			"/v1/users/%s/friendList?friendStatus=%s&fields=npId,avatarUrls,panelBgc,panelUrl,plus&offset=%d&limit=%d&sort=onlineId&avatarSizes=n",
			g_pendingOnlineId, friendStatus, m_offset, 20);
		return ExecuteRequest("userProfile", path,
				      new ReqMismatchListJsonHandler(m_primaryCache), NULL);
	}

	int32_t FetchCountsOnMismatch()
	{
		const char *primaryStatus = (m_tab != 0) ? "requesting" : "requested";
		const char *otherStatus = (m_tab != 0) ? "requested" : "requesting";
		int32_t ret = FetchTabList(primaryStatus);
		if (ret < 0)
			return ret;
		char path[256];
		sce_paf_snprintf(
			path, sizeof(path),
			"/v1/users/%s/friendList?friendStatus=%s&limit=0",
			g_pendingOnlineId, otherStatus);
		return ExecuteRequest("userProfile", path,
				      new ReqMismatchCountJsonHandler(this), NULL);
	}

	virtual int32_t Run()
	{
		int32_t ret = FetchPrimaryTab();
		if (ret >= 0)
			ret = FetchOtherTabCount();
		if (ret == (int32_t)0x82202001)
			return FetchCountsOnMismatch();
		return ret;
	}

	virtual void NotifyCallback(int32_t result)
	{
		if (m_primaryCache != NULL) {
			m_primaryCache->EndFetch(result);
			if (result >= 0)
				m_otherCache->m_totalResults = m_otherTotal;
		}
		FriendLibAsyncTask::NotifyCallback(result);
	}

	int32_t m_tab;
	FriendListCache *m_primaryCache;
	FriendListCache *m_otherCache;
	int32_t m_offset;
	int32_t m_otherTotal;
};

struct DeleteAllJsonSchemaEntry {
	int32_t nodeType;
	const char *keyName;
	int32_t hasChildren;
};

struct DeleteAllJsonSchemaRoot {
	const DeleteAllJsonSchemaEntry *const *levels;
	uint32_t levelCount;
};

static const DeleteAllJsonSchemaEntry s_reqCountLevel0[] = {
	{ 1, NULL, 0 },
	{ 0, NULL, 0 }
};

static const DeleteAllJsonSchemaEntry s_reqCountLevel1[] = {
	{ 1, "totalResults", 0 },
	{ 0, NULL, 0 }
};

static const DeleteAllJsonSchemaEntry *const s_reqCountLevels[2] = {
	s_reqCountLevel0,
	s_reqCountLevel1
};

static const DeleteAllJsonSchemaRoot s_reqCountSchema = { s_reqCountLevels, 2U };

int32_t ReqCountJsonHandler::InitParser(void *parserCtx)
{
	return SceNpCommonPs4_EB1B7375(parserCtx, &s_reqCountSchema,
				       FriendReqFetchJob::CountJsonCallbackThunk, m_job);
}

int32_t ReqMismatchCountJsonHandler::InitParser(void *parserCtx)
{
	return SceNpCommonPs4_EB1B7375(parserCtx, &s_reqCountSchema,
				       FriendReqFetchJob::CountJsonCallbackThunk, m_job);
}

static const DeleteAllJsonSchemaEntry s_delAllLevel0[] = {
	{ 1, NULL, 0 },
	{ 0, NULL, 0 }
};

static const DeleteAllJsonSchemaEntry s_delAllLevel1[] = {
	{ 1, "friendList", 1 },
	{ 1, "totalResults", 0 },
	{ 0, NULL, 0 }
};

static const DeleteAllJsonSchemaEntry s_delAllLevel2[] = {
	{ 2, NULL, 0 },
	{ 0, NULL, 0 }
};

static const DeleteAllJsonSchemaEntry s_delAllLevel3[] = {
	{ 1, "npId", 0 },
	{ 0, NULL, 0 }
};

static const DeleteAllJsonSchemaEntry *const s_delAllLevels[4] = {
	s_delAllLevel0,
	s_delAllLevel1,
	s_delAllLevel2,
	s_delAllLevel3
};

static const DeleteAllJsonSchemaRoot s_delAllSchema = { s_delAllLevels, 4U };

static const DeleteAllJsonSchemaEntry s_reqMsgLevel0[] = {
	{ 1, NULL, 0 },
	{ 0, NULL, 0 }
};

static const DeleteAllJsonSchemaEntry s_reqMsgLevel1[] = {
	{ 1, "requestMessage", 0 },
	{ 0, NULL, 0 }
};

static const DeleteAllJsonSchemaEntry *const s_reqMsgLevels[2] = {
	s_reqMsgLevel0,
	s_reqMsgLevel1
};

static const DeleteAllJsonSchemaRoot s_reqMsgSchema = { s_reqMsgLevels, 2U };

class FriendReqMessageJob;

class ReqMessageJsonHandler : public FriendWebApiResponseHandler {
public:
	explicit ReqMessageJsonHandler(FriendReqMessageJob *job) : m_job(job) {}
	virtual ~ReqMessageJsonHandler() {}
	virtual int32_t InitParser(void *parserCtx);

	FriendReqMessageJob *m_job;
};

class FriendReqMessageJob : public FriendWebApiJob {
public:
	FriendReqMessageJob(const SceNpId *npId, string *outMsg, Callback1<int32_t> *callback)
		: FriendWebApiJob(callback),
		  m_npId(npId),
		  m_outMsg(outMsg)
	{}
	virtual ~FriendReqMessageJob() {}

	int32_t HandleJsonEvent(int eventType, int tokenKind, int depth,
				uint32_t keyIndex, int arrayIndex,
				const JsonTokenValue *val)
	{
		(void)eventType;
		(void)arrayIndex;
		if (tokenKind == 6 && val != NULL && depth == 1 && keyIndex == 0u)
			ParseJsonString(val, m_outMsg);
		return 0;
	}

	static int JsonCallbackThunk(int eventType, int tokenKind, int depth,
				     uint32_t keyIndex, int arrayIndex,
				     void *val, int reserved, void *userData)
	{
		(void)reserved;
		return static_cast<FriendReqMessageJob *>(userData)->HandleJsonEvent(
			eventType, tokenKind, depth, keyIndex, arrayIndex,
			static_cast<const JsonTokenValue *>(val));
	}

	virtual int32_t Run()
	{
		char path[256];
		sce_paf_snprintf(
			path, sizeof(path),
			"/v1/users/%s/friendList/%s/requestMessage",
			g_pendingOnlineId, m_npId->handle.data);
		return ExecuteRequest("userProfile", path,
				      new ReqMessageJsonHandler(this), NULL);
	}

	const SceNpId *m_npId;
	string *m_outMsg;
};

int32_t ReqMessageJsonHandler::InitParser(void *parserCtx)
{
	return SceNpCommonPs4_EB1B7375(parserCtx, &s_reqMsgSchema,
				       FriendReqMessageJob::JsonCallbackThunk, m_job);
}

class FriendReqAcceptJob : public FriendLibQueuedTask {
public:
	FriendReqAcceptJob(const SceNpId *npId, Callback1<int32_t> *callback)
		: FriendLibQueuedTask(0, callback, "SceFriendUserProfile"),
		  m_npId(npId),
		  m_flblHandle(-1)
	{}
	virtual ~FriendReqAcceptJob() {}

	virtual int32_t Run()
	{
		int32_t ret = npp2::FlblCreateHandle(FriendWebApiGetContext(), &m_flblHandle);
		if (ret >= 0) {
			if (IsCanceled())
				ret = -1;
			else
				ret = npp2::FlblAcceptFriendRequest(m_flblHandle, m_npId);
		}
		if (m_flblHandle >= 0) {
			npp2::FlblDestroyHandle(m_flblHandle);
			m_flblHandle = -1;
		}
		return ret;
	}

	virtual void Cancel()
	{
		FriendLibQueuedTask::Cancel();
		if (m_flblHandle >= 0)
			npp2::FlblAbortHandle(m_flblHandle);
	}

	const SceNpId *m_npId;
	int32_t m_flblHandle;
};

class FriendReqDeclineJob : public FriendLibQueuedTask {
public:
	FriendReqDeclineJob(const SceNpId *npId, Callback1<int32_t> *callback)
		: FriendLibQueuedTask(0, callback, "SceFriendUserProfile"),
		  m_npId(npId),
		  m_flblHandle(-1)
	{}
	virtual ~FriendReqDeclineJob() {}

	virtual int32_t Run()
	{
		int32_t ret = npp2::FlblCreateHandle(FriendWebApiGetContext(), &m_flblHandle);
		if (ret >= 0) {
			if (IsCanceled()) {
				ret = -1;
			} else {
				ret = npp2::FlblDeleteFriend(m_flblHandle, m_npId);
				if (ret == static_cast<int32_t>(0x82202900u))
					ret = 0;
			}
		}
		if (m_flblHandle >= 0) {
			npp2::FlblDestroyHandle(m_flblHandle);
			m_flblHandle = -1;
		}
		return ret;
	}

	virtual void Cancel()
	{
		FriendLibQueuedTask::Cancel();
		if (m_flblHandle >= 0)
			npp2::FlblAbortHandle(m_flblHandle);
	}

	const SceNpId *m_npId;
	int32_t m_flblHandle;
};

class FriendReqDeleteAllJob;

class DeleteAllJsonHandler : public FriendWebApiResponseHandler {
public:
	explicit DeleteAllJsonHandler(FriendReqDeleteAllJob *job) : m_job(job) {}
	virtual ~DeleteAllJsonHandler() {}
	virtual int32_t InitParser(void *parserCtx);

	FriendReqDeleteAllJob *m_job;
};

class FriendReqDeleteAllJob : public FriendWebApiJob {
public:
	FriendReqDeleteAllJob(Callback1<int32_t> *onDone, Callback1<int32_t> *onProgress)
		: FriendWebApiJob(onDone),
		  m_onProgress(onProgress),
		  m_flblHandle(-1),
		  m_remaining(0),
		  m_npIds(),
		  m_failedCount(0)
	{}

	virtual ~FriendReqDeleteAllJob()
	{
		if (m_onProgress != NULL)
			delete m_onProgress;
	}

	virtual void Cancel()
	{
		FriendWebApiJob::Cancel();
		if (m_flblHandle >= 0)
			npp2::FlblAbortHandle(m_flblHandle);
	}

	int32_t HandleJsonEvent(int eventType, int tokenKind, int depth,
				uint32_t keyIndex, int arrayIndex,
				const JsonTokenValue *val);

	static int JsonCallbackThunk(int eventType, int tokenKind, int depth,
				     uint32_t keyIndex, int arrayIndex,
				     void *val, int reserved, void *userData)
	{
		(void)reserved;
		return static_cast<FriendReqDeleteAllJob *>(userData)->HandleJsonEvent(
			eventType, tokenKind, depth, keyIndex, arrayIndex,
			static_cast<const JsonTokenValue *>(val));
	}

	virtual int32_t Run()
	{
		int32_t done = 0;
		if (m_npIds.capacity() < 20u)
			m_npIds.reserve(20u);
		int32_t ret = 0;
		do {
			char path[256];
			sce_paf_snprintf(
				path, sizeof(path),
				"/v1/users/%s/friendList?friendStatus=requested&fields=npId&offset=%d&limit=%d",
				g_selfNpId.handle.data, m_failedCount, 20);
			ret = ExecuteRequest("userProfile", path,
					     new DeleteAllJsonHandler(this), NULL);
			if (ret < 0 || m_npIds.size() == 0)
				break;
			if (IsCanceled()) {
				ret = -1;
				break;
			}
			for (size_t i = 0; i < m_npIds.size(); ++i) {
				ret = npp2::FlblCreateHandle(FriendWebApiGetContext(), &m_flblHandle);
				if (ret >= 0) {
					if (IsCanceled()) {
						ret = -1;
					} else {
						ret = npp2::FlblDeleteFriend(m_flblHandle, &m_npIds[i]);
						if (ret == static_cast<int32_t>(0x82202900u))
							ret = 0;
					}
				}
				if (m_flblHandle >= 0) {
					npp2::FlblDestroyHandle(m_flblHandle);
					m_flblHandle = -1;
				}
				if (ret == -1)
					break;
				if (ret >= 0) {
					--m_remaining;
				} else {
					++m_failedCount;
					if (ret == static_cast<int32_t>(0x8220220Bu))
						break;
				}
				++done;
				if (m_onProgress != NULL)
					m_onProgress->Invoke(done);
			}
			m_npIds.clear();
		} while (m_remaining > m_failedCount);
		if (m_failedCount > 0 && done > 0 && ret != -1)
			ret = static_cast<int32_t>(0x81000003u);
		return ret;
	}

	Callback1<int32_t> *m_onProgress;
	int32_t m_flblHandle;
	int32_t m_remaining;
	vector<SceNpId> m_npIds;
	int32_t m_failedCount;
};

int32_t DeleteAllJsonHandler::InitParser(void *parserCtx)
{
	return SceNpCommonPs4_EB1B7375(parserCtx, &s_delAllSchema,
				       FriendReqDeleteAllJob::JsonCallbackThunk, m_job);
}

int32_t FriendReqDeleteAllJob::HandleJsonEvent(int eventType, int tokenKind, int depth,
					       uint32_t keyIndex, int arrayIndex,
					       const JsonTokenValue *val)
{
	(void)eventType;
	(void)arrayIndex;
	if (tokenKind != 6 || val == NULL)
		return 0;
	if (depth == 1) {
		if (keyIndex == 1u)
			ParseJsonInt(val, &m_remaining);
	} else if (depth == 3 && keyIndex == 0u) {
		SceNpId id;
		ParseJsonNpId(val, &id);
		m_npIds.push_back(id);
	}
	return 0;
}

static void BindReqCell(ui::Widget *item, const FriendUserProfile &profile)
{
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
	ui::Widget *plusIcon = item->FindChild(IDParam("", kRcoListPlus), 0);
	if (plusIcon != NULL) {
		if (profile.m_isPlus)
			plusIcon->Show(common::transition::Type_Reset, NULL, NULL, 0.0f);
		else
			plusIcon->Hide(common::transition::Type_Reset, NULL, NULL, 0.0f);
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
	ui::Widget *statusIcon = item->FindChild(IDParam("", kRcoListStatus), 0);
	if (statusIcon != NULL) {
		if (profile.m_hasRequestMessage)
			statusIcon->Show(common::transition::Type_Reset, NULL, NULL, 0.0f);
		else
			statusIcon->Hide(common::transition::Type_Reset, NULL, NULL, 0.0f);
	}
	ui::Widget *msgBtn = item->FindChild(IDParam("", kRcoListMsgButton), 0);
	if (msgBtn != NULL) {
		if (profile.m_relation != FRIEND_RELATION_NONE) {
			uint32_t strId = profile.m_hasRequestMessage ? kRcoStrOpen : kRcoStrAccept;
			const wchar_t *label = FriendGetString(IDParam("", strId));
			wstring wideLabel;
			if (label != NULL)
				wideLabel.assign(label);
			msgBtn->SetString(wideLabel);
			msgBtn->Show(common::transition::Type_Reset, NULL, NULL, 0.0f);
			item->SetFocusDirectionWidget(3, msgBtn);
			ui::Widget *updateBtn = item->m_parent->FindChild(IDParam("", kRcoUpdateButton), 0);
			msgBtn->SetFocusDirectionWidget(3, updateBtn);
		} else {
			wstring empty;
			msgBtn->SetString(empty);
			msgBtn->Hide(common::transition::Type_Reset, NULL, NULL, 0.0f);
		}
	}
}

static void BindSentReqCell(ui::Widget *item, const FriendUserProfile &profile)
{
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
	ui::Widget *plusIcon = item->FindChild(IDParam("", kRcoListPlus), 0);
	if (plusIcon != NULL) {
		if (profile.m_isPlus)
			plusIcon->Show(common::transition::Type_Reset, NULL, NULL, 0.0f);
		else
			plusIcon->Hide(common::transition::Type_Reset, NULL, NULL, 0.0f);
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
	ui::Widget *statusIcon = item->FindChild(IDParam("", kRcoListStatus), 0);
	if (statusIcon != NULL) {
		if (profile.m_relation != FRIEND_RELATION_NONE)
			statusIcon->Show(common::transition::Type_Reset, NULL, NULL, 0.0f);
		else
			statusIcon->Hide(common::transition::Type_Reset, NULL, NULL, 0.0f);
	}
}

static void UnbindSentReqCell(ui::Widget *item, const FriendUserProfile &profile)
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

static void UnbindReqCell(ui::Widget *item, const FriendUserProfile &profile)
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

class ReqListItemFactory : public ui::listview::ItemFactory {
public:
	ReqListItemFactory(npp2::Callback3<ui::Widget *, int32_t, int32_t> *bindCb,
			   npp2::Callback3<ui::Widget *, int32_t, int32_t> *unbindCb,
			   Callback2<int32_t, int32_t> *decideCb)
		: m_bindCb(bindCb),
		  m_unbindCb(unbindCb),
		  m_decideCb(decideCb),
		  m_freeListRecv(),
		  m_freeListSent(),
		  m_disposed(false) {}
	virtual ~ReqListItemFactory();

	virtual ui::ListItem *Create(CreateParam &param);
	virtual void Dispose(DisposeParam &param);

	bool Stop();
	ui::ListItem *CreateTitle(CreateParam &param);
	ui::ListItem *CreateEmptyHeader(CreateParam &param);
	ui::ListItem *CreateRecvItem(CreateParam &param);
	ui::ListItem *CreateSentItem(CreateParam &param);
	void DisposeRecvItem(DisposeParam &param);
	void DisposeSentItem(DisposeParam &param);
	void OnRecvCellDecide(int32_t eventId, ui::Handler *handler,
			      ui::Event *event, void *userdata);
	void OnSentCellDecide(int32_t eventId, ui::Handler *handler,
			      ui::Event *event, void *userdata);
	void OnRecvMsgDecide(int32_t eventId, ui::Handler *handler,
			     ui::Event *event, void *userdata);

	npp2::Callback3<ui::Widget *, int32_t, int32_t> *m_bindCb;
	npp2::Callback3<ui::Widget *, int32_t, int32_t> *m_unbindCb;
	Callback2<int32_t, int32_t> *m_decideCb;
	list<ui::ListItem *> m_freeListRecv;
	list<ui::ListItem *> m_freeListSent;
	bool m_disposed;
};

ReqListItemFactory::~ReqListItemFactory()
{
	if (m_bindCb != NULL)
		delete m_bindCb;
	if (m_unbindCb != NULL)
		delete m_unbindCb;
	if (m_decideCb != NULL)
		delete m_decideCb;
}

bool ReqListItemFactory::Stop()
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

void ReqListItemFactory::OnRecvCellDecide(int32_t eventId, ui::Handler *handler,
					  ui::Event *event, void *userdata)
{
	(void)eventId;
	(void)handler;
	(void)event;
	if (m_decideCb != NULL)
		m_decideCb->Invoke(0, reinterpret_cast<int32_t>(userdata));
}

void ReqListItemFactory::OnSentCellDecide(int32_t eventId, ui::Handler *handler,
					  ui::Event *event, void *userdata)
{
	(void)eventId;
	(void)handler;
	(void)event;
	if (m_decideCb != NULL)
		m_decideCb->Invoke(1, reinterpret_cast<int32_t>(userdata));
}

void ReqListItemFactory::OnRecvMsgDecide(int32_t eventId, ui::Handler *handler,
					 ui::Event *event, void *userdata)
{
	(void)eventId;
	(void)handler;
	(void)event;
	if (m_decideCb != NULL)
		m_decideCb->Invoke(2, reinterpret_cast<int32_t>(userdata));
}

ui::ListItem *ReqListItemFactory::CreateTitle(CreateParam &param)
{
	Plugin::TemplateOpenParam tplParam;
	if (FriendTemplateOpen(param.m_parent, IDParam("", kRcoTplReqTitle), tplParam) < 0)
		return NULL;
	ui::ListItem *item = static_cast<ui::ListItem *>(
		param.m_parent->FindChild(IDParam("", kRcoListItem), 0));
	item->SetMetaAlpha(0.0f, NULL, 0x10003, 0, 0.0f, NULL, NULL);
	item->SetMetaAlpha(1.0f, new Timer(200.0f, 0, 0, -1, NULL), 0x10003, 0, 0.0f, NULL, NULL);
	return item;
}

ui::ListItem *ReqListItemFactory::CreateEmptyHeader(CreateParam &param)
{
	Plugin::TemplateOpenParam tplParam;
	if (FriendTemplateOpen(param.m_parent, IDParam("", kRcoTplReqHeader), tplParam) < 0)
		return NULL;
	ui::ListItem *item = static_cast<ui::ListItem *>(
		param.m_parent->FindChild(IDParam("", kRcoListItem), 0));
	item->SetMetaAlpha(0.0f, NULL, 0x10003, 0, 0.0f, NULL, NULL);
	item->SetMetaAlpha(1.0f, new Timer(200.0f, 0, 0, -1, NULL), 0x10003, 0, 0.0f, NULL, NULL);
	return item;
}

ui::ListItem *ReqListItemFactory::CreateRecvItem(CreateParam &param)
{
	ui::ListItem *item = NULL;
	if (m_freeListRecv.size() == 0) {
		Plugin::TemplateOpenParam tplParam;
		if (FriendTemplateOpen(param.m_parent, IDParam("", kRcoTplReqItem), tplParam) < 0)
			return NULL;
		item = static_cast<ui::ListItem *>(
			param.m_parent->FindChild(IDParam("", kRcoListItem), 0));
	} else {
		item = m_freeListRecv.front();
		m_freeListRecv.pop_front();
		item->SetParent(param.m_parent, NULL, 0);
		item->Show(common::transition::Type_Reset, NULL, NULL, 0.0f);
	}
	ui::Widget *cell = item->GetChild(0);
	math::v4 size(800.0f, 80.0f, 0.0f, 0.0f);
	cell->SetSize(size, NULL, 0x10004, 0, 0.0f, NULL, NULL);
	cell->AddEventListener(
		0x10000008,
		new MemberEventListener<ReqListItemFactory>(
			this, &ReqListItemFactory::OnRecvCellDecide,
			reinterpret_cast<void *>(param.m_cell)),
		false);
	ui::Widget *msgBtn = cell->FindChild(IDParam("", kRcoListMsgButton), 0);
	if (msgBtn != NULL) {
		msgBtn->AddEventListener(
			0x10000008,
			new MemberEventListener<ReqListItemFactory>(
				this, &ReqListItemFactory::OnRecvMsgDecide,
				reinterpret_cast<void *>(param.m_cell)),
			false);
	}
	item->SetMetaAlpha(0.0f, NULL, 0x10003, 0, 0.0f, NULL, NULL);
	item->SetMetaAlpha(1.0f, new Timer(200.0f, 0, 0, -1, NULL), 0x10003, 0, 0.0f, NULL, NULL);
	return item;
}

ui::ListItem *ReqListItemFactory::CreateSentItem(CreateParam &param)
{
	ui::ListItem *item = NULL;
	if (m_freeListSent.size() == 0) {
		Plugin::TemplateOpenParam tplParam;
		if (FriendTemplateOpen(param.m_parent, IDParam("", kRcoTplReqItem), tplParam) < 0)
			return NULL;
		item = static_cast<ui::ListItem *>(
			param.m_parent->FindChild(IDParam("", kRcoListItem), 0));
	} else {
		item = m_freeListSent.front();
		m_freeListSent.pop_front();
		item->SetParent(param.m_parent, NULL, 0);
		item->Show(common::transition::Type_Reset, NULL, NULL, 0.0f);
	}
	ui::Widget *cell = item->GetChild(0);
	math::v4 size(800.0f, 80.0f, 0.0f, 0.0f);
	cell->SetSize(size, NULL, 0x10004, 0, 0.0f, NULL, NULL);
	cell->AddEventListener(
		0x10000008,
		new MemberEventListener<ReqListItemFactory>(
			this, &ReqListItemFactory::OnSentCellDecide,
			reinterpret_cast<void *>(param.m_cell)),
		false);
	item->SetMetaAlpha(0.0f, NULL, 0x10003, 0, 0.0f, NULL, NULL);
	item->SetMetaAlpha(1.0f, new Timer(200.0f, 0, 0, -1, NULL), 0x10003, 0, 0.0f, NULL, NULL);
	return item;
}

ui::ListItem *ReqListItemFactory::Create(CreateParam &param)
{
	if (m_disposed)
		return NULL;
	ui::ListItem *item = NULL;
	switch (param.m_segment) {
	case 0:
	case 3:
		item = CreateTitle(param);
		break;
	case 1:
		item = CreateRecvItem(param);
		break;
	case 2:
	case 5:
		item = CreateEmptyHeader(param);
		break;
	case 4:
		item = CreateSentItem(param);
		break;
	default:
		return NULL;
	}
	if (item == NULL)
		return NULL;
	if (m_bindCb != NULL)
		m_bindCb->Invoke(item->GetChild(0), param.m_segment, param.m_cell);
	return item;
}

void ReqListItemFactory::DisposeRecvItem(DisposeParam &param)
{
	ui::ListItem *item = param.m_item;
	ui::Widget *cell = item->GetChild(0);
	ui::Widget *msgBtn = cell->FindChild(IDParam("", kRcoListMsgButton), 0);
	if (m_unbindCb != NULL)
		m_unbindCb->Invoke(cell, param.m_segment, param.m_cell);
	cell->DeleteEventListener(0x10000008, NULL);
	msgBtn->DeleteEventListener(0x10000008, NULL);
	math::v4 zero(0.0f, 0.0f, 0.0f, 0.0f);
	item->SetPos(zero, NULL, 0x10000, 0, 0.0f, NULL, NULL);
	item->Hide(common::transition::Type_Reset, NULL, NULL, 0.0f);
	item->SetParent(item->m_parent, NULL, 0);
	m_freeListRecv.push_back(item);
}

void ReqListItemFactory::DisposeSentItem(DisposeParam &param)
{
	ui::ListItem *item = param.m_item;
	ui::Widget *cell = item->GetChild(0);
	if (m_unbindCb != NULL)
		m_unbindCb->Invoke(cell, param.m_segment, param.m_cell);
	cell->DeleteEventListener(0x10000008, NULL);
	math::v4 zero(0.0f, 0.0f, 0.0f, 0.0f);
	item->SetPos(zero, NULL, 0x10000, 0, 0.0f, NULL, NULL);
	item->Hide(common::transition::Type_Reset, NULL, NULL, 0.0f);
	item->SetParent(item->m_parent, NULL, 0);
	m_freeListSent.push_back(item);
}

void ReqListItemFactory::Dispose(DisposeParam &param)
{
	if (m_disposed)
		return;
	if (param.m_segment == 1)
		DisposeRecvItem(param);
	else if (param.m_segment == 4)
		DisposeSentItem(param);
	else
		ui::listview::ItemFactory::Dispose(param);
}

FriendReqPage::FriendReqPage()
	: FriendPageBase(IDParam("", kRcoPageFriendReq)),
	  m_menuListener(),
	  m_listView(NULL),
	  m_updateButton(NULL),
	  m_restoreSeg(-1),
	  m_restoreIndex(-1),
	  m_itemFactory(NULL),
	  m_pendingAction(0),
	  m_pendingIndex(-1),
	  m_reqMessage()
{
}

void FriendReqPage::PopulateCell(ui::Widget *cell, int32_t segment, int32_t index, void *)
{
	if (g_reqData == NULL)
		return;
	switch (segment) {
	case 0: {
		ui::Widget *title = cell->GetChild(0);
		const wchar_t *text = FriendGetString(IDParam("", kRcoStrReceived));
		wstring w;
		if (text != NULL)
			w.assign(text);
		title->SetString(w);
		break;
	}
	case 2:
		if (g_reqData->m_caches[0].m_totalResults > 0)
			cell->Hide(common::transition::Type_Reset, NULL, NULL, 0.0f);
		else
			cell->Show(common::transition::Type_Reset, NULL, NULL, 0.0f);
		break;
	case 3: {
		ui::Widget *title = cell->GetChild(0);
		const wchar_t *text = FriendGetString(IDParam("", kRcoStrSent));
		wstring w;
		if (text != NULL)
			w.assign(text);
		title->SetString(w);
		break;
	}
	case 5:
		if (g_reqData->m_caches[1].m_totalResults > 0)
			cell->Hide(common::transition::Type_Reset, NULL, NULL, 0.0f);
		else
			cell->Show(common::transition::Type_Reset, NULL, NULL, 0.0f);
		break;
	default: {
		int32_t tab = (segment == 1) ? 0 : 1;
		FriendListCache *cache = &g_reqData->m_caches[tab];
		const FriendUserProfile &profile = cache->GetProfileAt(index);
		if (segment == 1)
			BindReqCell(cell, profile);
		else
			BindSentReqCell(cell, profile);
		if (profile.m_relation == FRIEND_RELATION_NONE && !FriendLibIsTaskRunning()) {
			FriendLibStartTask(new FriendReqFetchJob(
				tab, &g_reqData->m_caches[0], &g_reqData->m_caches[1], index,
				new FriendTaskCallback1<FriendReqPage, int32_t>(
					this, &FriendReqPage::OnListFetched)));
		}
		break;
	}
	}
}

void FriendReqPage::ClearCell(ui::Widget *cell, int32_t segment, int32_t index, void *)
{
	if (g_reqData == NULL)
		return;
	if (segment == 1)
		UnbindReqCell(cell, g_reqData->m_caches[0].GetProfileAt(index));
	else if (segment == 4)
		UnbindSentReqCell(cell, g_reqData->m_caches[1].GetProfileAt(index));
}

void FriendReqPage::SyncSegment(FriendListCache *cache, int32_t itemSeg, int32_t emptySeg)
{
	int32_t total = cache->m_totalResults;
	int32_t cur = static_cast<int32_t>(m_listView->GetCellNum(itemSeg));
	if (itemSeg == 1) {
		if (m_listView->GetCellNum(emptySeg) == 0)
			m_listView->InsertCell(emptySeg, 0, 1);
		bool hasItems = (total > 0);
		m_menuListener.SetOptionVisible(hasItems);
	} else if (total > 0) {
		uint32_t n = m_listView->GetCellNum(emptySeg);
		if (n != 0)
			m_listView->DeleteCell(emptySeg, 0, n);
	} else {
		if (m_listView->GetCellNum(emptySeg) == 0)
			m_listView->InsertCell(emptySeg, 0, 1);
	}
	if (total < 0)
		total = 0;
	if (cur < total)
		m_listView->InsertCell(itemSeg, cur, static_cast<uint32_t>(total - cur));
	else if (cur > total)
		m_listView->DeleteCell(itemSeg, total, static_cast<uint32_t>(cur - total));
}

void FriendReqPage::UpdateListView()
{
	m_listView->BlockSync();
	if (m_listView->GetCellNum(0) == 0)
		m_listView->InsertCell(0, 0, 1);
	if (m_listView->GetCellNum(3) == 0)
		m_listView->InsertCell(3, 0, 1);
	SyncSegment(&g_reqData->m_caches[0], 1, 2);
	SyncSegment(&g_reqData->m_caches[1], 4, 5);
	int32_t genNum = static_cast<int32_t>(m_listView->GetGeneratedNum());
	for (int32_t i = 0; i < genNum; ++i) {
		ui::listview::ListPos pos = m_listView->GetGeneratedPos(i);
		ui::ListItem *item = m_listView->GetListItem(pos.m_segment, pos.m_cell);
		if (item != NULL)
			PopulateCell(item->GetChild(0), item->GetSegmentIndex(), item->GetCellIndex(), NULL);
	}
	m_listView->UnblockSync();
}

void FriendReqPage::OnRefreshDecide(int32_t eventId, ui::Handler *handler,
				    ui::Event *event, void *userdata)
{
	(void)eventId;
	(void)handler;
	(void)event;
	(void)userdata;
	FriendListCache *recvCache = &g_reqData->m_caches[0];
	FriendListCache *sentCache = &g_reqData->m_caches[1];
	static_cast<UpdateButtonWidget *>(m_updateButton)->StartSpin();
	m_menuListener.SetOptionVisible(false);
	ui::ListItem *first = m_listView->ScePafWidget_E744731A(0);
	if (first != NULL) {
		m_restoreSeg = first->GetSegmentIndex();
		m_restoreIndex = first->GetCellIndex();
	} else {
		m_restoreSeg = -1;
		m_restoreIndex = 0;
	}
	for (int32_t seg = 0; seg < 6; ++seg)
		m_listView->DeleteCell(seg, 0, m_listView->GetCellNum(seg));
	recvCache->ClearAll();
	sentCache->ClearAll();
	if (FriendLibIsTaskRunning()) {
		FriendLibCancelActiveTask();
		return;
	}
	int32_t tab = (m_restoreSeg >= 4) ? 1 : 0;
	FriendLibStartTask(new FriendReqFetchJob(
		tab, &g_reqData->m_caches[0], &g_reqData->m_caches[1], m_restoreIndex,
		new FriendTaskCallback1<FriendReqPage, int32_t>(
			this, &FriendReqPage::OnListFetched)));
}

void FriendReqPage::OnListFetched(int32_t result, void *)
{
	if (result == -1) {
		if (m_pendingAction != 0) {
			if (m_pendingAction == 5) {
				FriendLibStartTask(new FriendReqDeleteAllJob(
					new MemberCallback1<FriendReqPage, int32_t>(
						this, &FriendReqPage::OnDeleteAllDone),
					new FriendReqDeleteProgressCallback(this)));
			} else {
				const FriendUserProfile &prof = g_reqData->m_caches[0].GetProfileAt(m_pendingIndex);
				if (m_pendingAction == 1) {
					FriendLibStartTask(new FriendReqMessageJob(
						&prof.m_npId, &m_reqMessage,
						new MemberCallback1<FriendReqPage, int32_t>(
							this, &FriendReqPage::OnReqMsgFetched)));
				} else if (m_pendingAction == 3) {
					FriendLibStartTask(new FriendReqAcceptJob(
						&prof.m_npId,
						new MemberCallback1<FriendReqPage, int32_t>(
							this, &FriendReqPage::OnAcceptDone)));
				} else if (m_pendingAction == 4) {
					FriendLibStartTask(new FriendReqDeclineJob(
						&prof.m_npId,
						new MemberCallback1<FriendReqPage, int32_t>(
							this, &FriendReqPage::OnDeclineDone)));
				}
			}
			return;
		}
		int32_t seg = m_restoreSeg;
		int32_t idx = m_restoreIndex;
		if (seg < 0) {
			ui::listview::ListPos pos = m_listView->GetGeneratedPos(0);
			ui::ListItem *item = m_listView->GetListItem(pos.m_segment, pos.m_cell);
			if (item != NULL) {
				seg = item->GetSegmentIndex();
				idx = item->GetCellIndex();
			} else {
				seg = 0;
				idx = 0;
			}
		}
		int32_t tab = (seg >= 4) ? 1 : 0;
		FriendLibStartTask(new FriendReqFetchJob(
			tab, &g_reqData->m_caches[0], &g_reqData->m_caches[1], idx,
			new FriendTaskCallback1<FriendReqPage, int32_t>(
				this, &FriendReqPage::OnListFetched)));
		return;
	}
	static_cast<UpdateButtonWidget *>(m_updateButton)->StopSpin();
	if (result >= 0) {
		UpdateListView();
		if (m_restoreSeg >= 0) {
			m_listView->SetFocus(m_restoreSeg, m_restoreIndex, static_cast<ui::ListView::FocusAlignType>(0), NULL);
			m_restoreSeg = -1;
			m_restoreIndex = -1;
		}
	} else {
		for (int32_t seg = 0; seg < 6; ++seg)
			m_listView->DeleteCell(seg, 0, m_listView->GetCellNum(seg));
		g_reqData->m_caches[0].ClearAll();
		g_reqData->m_caches[1].ClearAll();
		FriendShowErrorDialog(result, NULL);
	}
}

void FriendReqPage::OnCellDecide(int32_t kind, int32_t index, void *)
{
	if (g_reqData == NULL)
		return;
	if (kind == 2) {
		m_pendingIndex = index;
		const FriendUserProfile &profile = g_reqData->m_caches[0].GetProfileAt(index);
		const wchar_t *waitMsg = FriendGetString(IDParam("", kRcoStrWait));
		FriendConfirmParam param;
		if (waitMsg != NULL)
			param.text.assign(waitMsg);
		param.showCancelBtn = 0;
		FriendOpenConfirmDialog(0u, param, NULL);
		if (profile.m_hasRequestMessage) {
			m_pendingAction = 1;
			if (FriendLibIsTaskRunning()) {
				FriendLibCancelActiveTask();
			} else {
				FriendLibStartTask(new FriendReqMessageJob(
					&profile.m_npId, &m_reqMessage,
					new MemberCallback1<FriendReqPage, int32_t>(
						this, &FriendReqPage::OnReqMsgFetched)));
			}
		} else {
			m_pendingAction = 3;
			if (FriendLibIsTaskRunning()) {
				FriendLibCancelActiveTask();
			} else {
				FriendLibStartTask(new FriendReqAcceptJob(
					&profile.m_npId,
					new MemberCallback1<FriendReqPage, int32_t>(
						this, &FriendReqPage::OnAcceptDone)));
			}
		}
		return;
	}
	if (FriendReqListDataSelect(kind != 0 ? 1 : 0, index) >= 0)
		ClosePage(kFriendEventNone);
}

void FriendReqPage::OnReqMsgFetched(int32_t result, void *)
{
	FriendDialogCloseConfirm();
	if (result >= 0) {
		m_pendingAction = 2;
		FriendConfirmParam param;
		common::Utf8ToUtf16(m_reqMessage.c_str(), &param.text);
		param.showCancelBtn = 0;
		FriendOpenConfirmDialog(
			5u, param,
			new MemberCallback1<FriendReqPage, int32_t>(
				this, &FriendReqPage::OnReqMsgAction));
	} else {
		m_pendingAction = 0;
		m_pendingIndex = -1;
		FriendShowErrorDialog(
			result,
			new MemberCallback0<FriendReqPage>(
				this, &FriendReqPage::OnErrorDialogClosed));
	}
}

void FriendReqPage::OnReqMsgAction(int32_t action, void *)
{
	const FriendUserProfile &profile = g_reqData->m_caches[0].GetProfileAt(m_pendingIndex);
	if (action == 0) {
		const wchar_t *waitMsg = FriendGetString(IDParam("", kRcoStrWait));
		FriendConfirmParam param;
		if (waitMsg != NULL)
			param.text.assign(waitMsg);
		param.showCancelBtn = 0;
		FriendOpenConfirmDialog(0u, param, NULL);
		m_pendingAction = 3;
		FriendLibStartTask(new FriendReqAcceptJob(
			&profile.m_npId,
			new MemberCallback1<FriendReqPage, int32_t>(
				this, &FriendReqPage::OnAcceptDone)));
	} else if (action == -1) {
		const wchar_t *waitMsg = FriendGetString(IDParam("", kRcoStrWait));
		FriendConfirmParam param;
		if (waitMsg != NULL)
			param.text.assign(waitMsg);
		param.showCancelBtn = 0;
		FriendOpenConfirmDialog(0u, param, NULL);
		m_pendingAction = 4;
		FriendLibStartTask(new FriendReqDeclineJob(
			&profile.m_npId,
			new MemberCallback1<FriendReqPage, int32_t>(
				this, &FriendReqPage::OnDeclineDone)));
	} else if (action == -3) {
		m_pendingAction = 0;
		m_pendingIndex = -1;
		if (m_restoreSeg >= 0)
			OnListFetched(-1, NULL);
		else
			UpdateListView();
	}
}

void FriendReqPage::OnAcceptDone(int32_t result, void *)
{
	FriendDialogCloseConfirm();
	m_pendingAction = 0;
	m_pendingIndex = -1;
	if (result >= 0) {
		if (m_restoreSeg >= 0)
			OnListFetched(-1, NULL);
		else
			OnRefreshDecide(0, NULL, NULL, NULL);
	} else {
		FriendShowErrorDialog(
			result,
			new MemberCallback0<FriendReqPage>(
				this, &FriendReqPage::OnErrorDialogClosed));
	}
}

void FriendReqPage::OnDeclineDone(int32_t result, void *)
{
	FriendDialogCloseConfirm();
	m_pendingAction = 0;
	m_pendingIndex = -1;
	if (result >= 0) {
		if (m_restoreSeg >= 0)
			OnListFetched(-1, NULL);
		else
			OnRefreshDecide(0, NULL, NULL, NULL);
	} else {
		FriendShowErrorDialog(
			result,
			new MemberCallback0<FriendReqPage>(
				this, &FriendReqPage::OnErrorDialogClosed));
	}
}

void FriendReqPage::OnOpenDone()
{
	if (m_pendingAction != 0)
		return;
	if (static_cast<UpdateButtonWidget *>(m_updateButton)->m_spinning)
		FriendLibCancelActiveTask();
	else
		OnRefreshDecide(0, NULL, NULL, NULL);
}

void FriendReqPage::OnCancelDone()
{
	FriendTaskBase::OnCancelDone();
	if (!FriendHasActiveNetCheck())
		OnOpenDone();
}

void FriendReqPage::OnErrorDialogClosed(void *)
{
	if (m_restoreSeg >= 0)
		OnListFetched(-1, NULL);
	else
		UpdateListView();
}

void FriendReqPage::OnDeleteCancel(int32_t result, void *)
{
	if (result == -1)
		FriendLibCancelActiveTask();
}

void FriendReqPage::OnPopupSelect(int32_t index, void *)
{
	if (index < 0)
		return;
	const wchar_t *msg = FriendGetString(IDParam("", kRcoStrDeleteAllAsk));
	FriendConfirmParam param;
	if (msg != NULL)
		param.text.assign(msg);
	param.showCancelBtn = 0;
	FriendOpenConfirmDialog(
		3u, param,
		new MemberCallback1<FriendReqPage, int32_t>(
			this, &FriendReqPage::OnConfirmDeleteAll));
}

void FriendReqPage::OnDeleteAllDone(int32_t result, void *)
{
	FriendDialogCloseConfirm();
	m_pendingAction = 0;
	m_pendingIndex = -1;
	if (result >= -1) {
		if (m_restoreSeg >= 0)
			OnListFetched(-1, NULL);
		else
			OnRefreshDecide(0, NULL, NULL, NULL);
	} else {
		FriendShowErrorDialog(
			result,
			new MemberCallback0<FriendReqPage>(
				this, &FriendReqPage::OnErrorDialogClosed));
	}
}

void FriendReqPage::OnDeleteProgress(int32_t count, void *)
{
	ui::ProgressBar *bar = static_cast<ui::ProgressBar *>(FriendConfirmDialogGetProgressBar());
	if (bar != NULL)
		bar->SetValueAsync(count, true, ui::ProgressBar::BAR_FORE);
}

void FriendReqPage::OnConfirmDeleteAll(int32_t result, void *)
{
	if (result != 0)
		return;
	const wchar_t *waitMsg = FriendGetString(IDParam("", kRcoStrWait));
	FriendConfirmParam param;
	if (waitMsg != NULL)
		param.text.assign(waitMsg);
	param.showCancelBtn = 0;
	FriendOpenConfirmDialog(
		4u, param,
		new MemberCallback1<FriendReqPage, int32_t>(
			this, &FriendReqPage::OnDeleteCancel));
	ui::ProgressBar *bar = static_cast<ui::ProgressBar *>(FriendConfirmDialogGetProgressBar());
	if (bar != NULL) {
		bar->SetLabelMode(ui::ProgressBar::LABEL_MODE_PAGE);
		bar->SetMaxValue(g_reqData->m_caches[0].m_totalResults);
		bar->SetValue(0, false, ui::ProgressBar::BAR_FORE);
	}
	m_pendingAction = 5;
	if (FriendLibIsTaskRunning()) {
		FriendLibCancelActiveTask();
	} else {
		FriendLibStartTask(new FriendReqDeleteAllJob(
			new MemberCallback1<FriendReqPage, int32_t>(
				this, &FriendReqPage::OnDeleteAllDone),
			new FriendReqDeleteProgressCallback(this)));
	}
}

void FriendReqPage::OnMenuPressed(int32_t item)
{
	if (m_result != 0x7FFFFFFF)
		return;
	if (item == kFriendMenuOption) {
		PopupListOpenArg arg;
		arg.plugin = FriendGetPlugin();
		arg.anchorWidget = FriendMenuGetButton(kFriendMenuOption);
		arg.items.resize(1);
		arg.items[0].text = FriendGetString(IDParam("", kRcoStrDeleteAll));
		arg.callback = new PopupMemberCallback1<FriendReqPage, int32_t>(
			this, &FriendReqPage::OnPopupSelect);
		FriendLibPopupOpen(arg);
	} else if (item != kFriendMenuFriendReq) {
		FriendPageBase::OnMenuPressed(item);
	}
}

void FriendReqPage::ClosePageImmediate()
{
	if (m_itemFactory != NULL) {
		static_cast<ReqListItemFactory *>(m_itemFactory)->Stop();
		m_itemFactory = NULL;
	}
	FriendPageBase::ClosePageImmediate();
}

void FriendReqPage::OnSetup()
{
	g_reqData->Clear();

	FriendMenuState state;
	state.showMenu = true;
	state.showOption = false;
	state.callback = new FriendSelectHeaderCallback<FriendReqPage>(
		this, reinterpret_cast<void (FriendReqPage::*)(int32_t, void *)>(&FriendPageBase::OnMenuPressed));
	FriendMenuApplyState(&m_menuListener, &state);

	m_listView = static_cast<ui::ListView *>(m_scene->FindChild(IDParam("", kRcoList), 0));
	m_updateButton = m_scene->FindChild(IDParam("", kRcoUpdateButton), 0);

	m_itemFactory = new ReqListItemFactory(
		new npp2::MemberCallback3<FriendReqPage, ui::Widget *, int32_t, int32_t>(
			this, &FriendReqPage::PopulateCell),
		new npp2::ListRowMemberCallback3<FriendReqPage, ui::Widget *, int32_t, int32_t>(
			this, &FriendReqPage::ClearCell),
		new MemberCallback2<FriendReqPage, int32_t, int32_t>(
			this, &FriendReqPage::OnCellDecide));
	m_listView->SetItemFactory(m_itemFactory);
	m_listView->InsertSegment(0, 6);
	math::v4 headerSize(800.0f, 60.0f, 0.0f, 0.0f);
	m_listView->SetCellSizeDefault(0, headerSize);
	m_listView->SetCellSizeDefault(3, headerSize);
	m_updateButton->AddEventListener(
		0x10000008,
		new MemberEventListener<FriendReqPage>(this, &FriendReqPage::OnRefreshDecide, NULL),
		false);
	static_cast<UpdateButtonWidget *>(m_updateButton)->StartSpin();
	FriendLibStartTask(new FriendReqFetchJob(
		0, &g_reqData->m_caches[0], &g_reqData->m_caches[1], 0,
		new FriendTaskCallback1<FriendReqPage, int32_t>(
			this, &FriendReqPage::OnListFetched)));
}

} // namespace
