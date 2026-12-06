/*
 * SceFriendListDialogPlugin (vs0:sys/external/libcdlg_friendlist.suprx):
 * List page controllers, tab filters, sorting, and async UI jobs
 * (0x81004620..0x810101a0 & 0x81024b04..0x81027e40).
 */
#include <stddef.h>
#include <scetypes.h>
#include <std/string.h>
#include <job/job.h>
#include <widget/w_list_view.h>
#include <widget/w_button.h>
#include <widget/w_text.h>
#include <popup_list.h>
#include <furl_stack.h>
#include <appinfo_sclient_g.h>
#include "fl_common.h"

extern "C" int sceAppMgrLaunchAppByName(SceUInt32 flags, const char *name, const char *param);

namespace paf {
template <>
__attribute__((noinline))
int vector<ui::FocusShape, allocator<ui::FocusShape> >::push_back(const ui::FocusShape &val)
{
	int result;

	if (count + 1 <= limit || (result = reserve(limit + 10)) != 0) {
		PAF_PLACEMENT_NEW_COPY(&ptr[count], ui::FocusShape, val);
		result = ++count;
	}
	return result;
}
} /* namespace paf */

namespace fl_dlg {

namespace {

static const char kFriendListPageName[]        = "friendlist_name";
static const char kHistoryMeListPageName[]     = "historylist_me_name";
static const char kHistoryPlayerListPageName[] = "historylist_player_name";
static const char kSubscribedListPageName[]    = "subscribedlist_name";
static const char kBlockedListPageName[]       = "blockedlist_name";
static const char kFileListWidgetName[]        = "file_list";
static const char kContactsTitleId[]           = "NPXS10018";

class JobSetFriendPresence : public paf::job::JobItem {
public:
	JobSetFriendPresence(const SceNpId &npId, SceInt32 status)
		: paf::job::JobItem("JobSetFriendPresence", NULL),
		  m_npId(npId),
		  m_status(status) {}

	virtual ~JobSetFriendPresence() {}

	virtual int32_t Run()
	{
		if (GetPresenceMgr() != NULL)
			GetPresenceMgr()->EnqueueOnlineStatus(m_npId, m_status);
		return 0;
	}

	virtual void Finish(int32_t result)
	{
		(void)result;
	}

private:
	SceNpId m_npId;
	SceInt32 m_status;
};

class JobGetFriendPrivacyLevel : public paf::job::JobItem {
public:
	explicit JobGetFriendPrivacyLevel(const SceNpId &npId)
		: paf::job::JobItem("JobGetFriendPrivacyLevel", NULL),
		  m_npId(npId),
		  m_ctxId(-1),
		  m_privacyLevel(0),
		  m_privacyLock("SceFriendGetActivityPrivacyLevelMutex", 0) {}

	virtual ~JobGetFriendPrivacyLevel() {}

	virtual int32_t Run()
	{
		m_privacyLock.Lock();
		SceNpFriendPrivacyLevel_9AB5E611(NULL);
		int ctxId = -1;
		int level = 0;
		if (SceNpFriendPrivacyLevel_553802EA(&ctxId) == SCE_OK && ctxId >= 0) {
			m_ctxId = ctxId;
			if (SceNpFriendPrivacyLevel_0FCF5624(ctxId, &level) == SCE_OK)
				m_privacyLevel = level;
			SceNpFriendPrivacyLevel_0DBE63D7(ctxId);
			m_ctxId = -1;
		}
		SceNpFriendPrivacyLevel_4FCC8C4F();
		m_privacyLock.Unlock();
		return 0;
	}

	virtual void Cancel()
	{
		if (m_ctxId >= 0)
			SceNpFriendPrivacyLevel_75AD3F62(m_ctxId);
		paf::job::JobItem::Cancel();
	}

	virtual void Finish(int32_t result)
	{
		(void)result;
	}

	SceInt32 GetLevel() const { return m_privacyLevel; }

private:
	SceNpId m_npId;
	int m_ctxId;
	SceInt32 m_privacyLevel;
	paf::thread::Mutex m_privacyLock;
};

class JobClearHistory : public paf::job::JobItem {
public:
	JobClearHistory()
		: paf::job::JobItem("JobClearHistory", NULL) {}

	virtual ~JobClearHistory() {}

	virtual int32_t Run()
	{
		if (GetStorage() != NULL && GetStorage()->IsOpened())
			GetStorage()->ClearHistory();
		return 0;
	}

	virtual void Finish(int32_t result)
	{
		(void)result;
	}
};

class JobCheckNewSubscribed : public paf::job::JobItem {
public:
	JobCheckNewSubscribed()
		: paf::job::JobItem("JobCheckNewSubscribed", NULL),
		  m_newCount(0) {}

	virtual ~JobCheckNewSubscribed() {}

	virtual int32_t Run()
	{
		if (GetStorage() == NULL || !GetStorage()->IsOpened())
			return 0;
		paf::vector<FriendRecord> rows;
		if (GetStorage()->QueryPlayers("tbl_game_psn_players", "player_type = 2",
					       "friend_req_received_date DESC", rows) == SCE_OK) {
			m_newCount = static_cast<SceInt32>(rows.size());
		}
		return 0;
	}

	virtual void Finish(int32_t result)
	{
		(void)result;
	}

private:
	SceInt32 m_newCount;
};

class JobImageLoad : public paf::job::JobItem {
public:
	explicit JobImageLoad(const char *url)
		: paf::job::JobItem("JobImageLoad", NULL),
		  m_url(url != NULL ? url : "") {}

	virtual ~JobImageLoad() {}

	virtual int32_t Run()
	{
		if (GetImageCache() == NULL || m_url.empty())
			return 0;
		paf::intrusive_ptr<paf::graph::Surface> surf;
		GetImageCache()->RequestImage(m_url.c_str(), &surf);
		return 0;
	}

	virtual void Finish(int32_t result)
	{
		(void)result;
	}

private:
	paf::string m_url;
};

class JobCacheImageLoad : public paf::job::JobItem {
public:
	explicit JobCacheImageLoad(const char *url)
		: paf::job::JobItem("JobCacheImageLoad", NULL),
		  m_url(url != NULL ? url : "") {}

	virtual ~JobCacheImageLoad() {}

	virtual int32_t Run()
	{
		if (GetImageCache() == NULL || m_url.empty())
			return 0;
		paf::string path;
		if (GetImageCache()->BuildCacheFilePath(m_url.c_str(), path) == SCE_OK) {
			paf::intrusive_ptr<paf::graph::Surface> surf;
			GetImageCache()->RequestImage(m_url.c_str(), &surf);
		}
		return 0;
	}

	virtual void Finish(int32_t result)
	{
		(void)result;
	}

private:
	paf::string m_url;
};

class JobGetIconInfo : public paf::job::JobItem {
public:
	explicit JobGetIconInfo(const char *titleId)
		: paf::job::JobItem("JobGetIconInfo", NULL),
		  m_titleId(titleId != NULL ? titleId : kContactsTitleId) {}

	virtual ~JobGetIconInfo() {}

	virtual int32_t Run()
	{
		if (m_titleId.empty())
			m_titleId = kContactsTitleId;

		AppInfoSClientImplG appClient;
		if (appClient.Open() == SCE_OK) {
			LsdbAppInfoPtr appInfo;
			appClient.GetAppInfo(&m_titleId, &appInfo);
			LsdbIconPtr icon;
			appClient.FindTitleIcon(&m_titleId, &icon, false);
			appClient.Close();
		}
		return 0;
	}

	virtual void Finish(int32_t result)
	{
		(void)result;
	}

private:
	paf::string m_titleId;
};

static const char *PageNameForTab(SceInt32 tabIndex)
{
	switch (tabIndex) {
	case 0:
		return kFriendListPageName;
	case 1:
		return kSubscribedListPageName;
	case 2:
		return kBlockedListPageName;
	case 3:
		return kHistoryMeListPageName;
	case 4:
		return kHistoryPlayerListPageName;
	default:
		return kFriendListPageName;
	}
}

} /* namespace */

FriendListViewController::FriendListViewController()
	: m_plugin(NULL),
	  m_contactsPlugin(NULL),
	  m_activeTab(0),
	  m_inited(false)
{
	sce_paf_memset(&m_param, 0, sizeof(m_param));
}

FriendListViewController::~FriendListViewController()
{
	Terminate();
}

SceInt32 FriendListViewController::Initialize(paf::Plugin *plugin, paf::Plugin *contactsPlugin,
					      const SceNpFriendListDialogParam *param)
{
	if (plugin == NULL || param == NULL)
		return kErrListParam;

	m_plugin = plugin;
	m_contactsPlugin = contactsPlugin;
	m_param = *param;
	m_selectedIds.clear();
	m_activeTab = 0;
	m_inited = true;

	if (m_contactsPlugin != NULL && GetVisualizerRegistry() != NULL) {
		GetVisualizerRegistry()->RegisterAll(m_contactsPlugin, GetStorage(),
						     GetImageCache());
	}
	return SCE_OK;
}

void FriendListViewController::Terminate()
{
	if (!m_inited)
		return;

	if (GetVisualizerRegistry() != NULL)
		GetVisualizerRegistry()->UnregisterAll();

	m_selectedIds.clear();
	m_contactsPlugin = NULL;
	m_plugin = NULL;
	m_inited = false;
}

paf::string FriendListViewController::BuildExclusionFilter(
	const paf::vector<paf::string> &excludedIds) const
{
	paf::string clause;
	if (excludedIds.empty())
		return clause;

	clause.append(" AND ");
	clause.append("online_id");
	clause.append(" NOT IN(");
	for (size_t i = 0; i < excludedIds.size(); ++i) {
		if (i > 0)
			clause.append(", ");
		clause.append("'");
		clause.append(excludedIds[i].c_str());
		clause.append("'");
	}
	clause.append(") ");
	return clause;
}

paf::string FriendListViewController::BuildSortOrderClause(SceInt32 tabIndex) const
{
	paf::string order;
	switch (tabIndex) {
	case 0:
		order.append(" ORDER BY ");
		order.append("sort_index");
		order.append(" DESC, ");
		order.append("lower(");
		order.append("online_id");
		order.append(")");
		break;
	case 1:
		order.append(" ORDER BY (");
		order.append("friend_req_received_date");
		order.append(" ) DESC");
		break;
	case 2:
		order.append(" ORDER BY lower(");
		order.append("online_id");
		order.append(")");
		break;
	case 3:
	case 4:
	default:
		order.append(" ORDER BY ");
		order.append("date");
		order.append(" DESC, ");
		order.append("lower(");
		order.append("otherfriend_online_id");
		order.append(")");
		break;
	}
	return order;
}

void FriendListViewController::RefreshActiveTab(SceInt32 tabIndex)
{
	if (!m_inited)
		return;

	m_activeTab = tabIndex;
	const char *pageName = PageNameForTab(tabIndex);
	paf::ui::Widget *listWidget = NULL;

	if (m_contactsPlugin != NULL) {
		paf::IDParam pageId(pageName);
		paf::ui::Scene *scene = m_contactsPlugin->PageRoot(pageId);
		if (scene != NULL) {
			paf::IDParam listId(kFileListWidgetName);
			listWidget = scene->FindChild(listId, 0);
		}
	}

	if (listWidget == NULL && m_plugin != NULL) {
		paf::IDParam pageId(pageName);
		paf::ui::Scene *scene = m_plugin->PageRoot(pageId);
		if (scene != NULL) {
			paf::IDParam listId(kFileListWidgetName);
			listWidget = scene->FindChild(listId, 0);
		}
	}

	SceFriendStorage *storage = GetStorage();
	if (storage == NULL || !storage->IsOpened())
		return;

	paf::vector<paf::string> excluded;
	paf::string filter = BuildExclusionFilter(excluded);
	paf::string orderClause = BuildSortOrderClause(tabIndex);

	if (tabIndex == 3 || tabIndex == 4) {
		paf::vector<HistoryLogRecord> history;
		if (storage->QueryHistory(filter.c_str(), history) == SCE_OK &&
		    listWidget != NULL && GetVisualizerRegistry() != NULL) {
			const char *visName = (tabIndex == 3)
				? "history_me_db_visualizer"
				: "history_friend_db_visualizer";
			for (size_t i = 0; i < history.size(); ++i) {
				GetVisualizerRegistry()->BindHistoryRow(visName, listWidget,
									history[i]);
			}
		}
		return;
	}

	paf::vector<FriendRecord> players;
	paf::string where;
	if (tabIndex == 0)
		where.append("player_type = 1");
	else if (tabIndex == 1)
		where.append("player_type = 2");
	else
		where.append("player_type = 3");
	where.append(filter.c_str());

	if (storage->QueryPlayers("tbl_game_psn_players", where.c_str(),
				  orderClause.c_str(), players) == SCE_OK) {
		if (listWidget != NULL && GetVisualizerRegistry() != NULL) {
			if (tabIndex == 0 && !players.empty())
				GetVisualizerRegistry()->BindMeRow(listWidget, players[0]);
			else if (tabIndex == 1)
				GetVisualizerRegistry()->BindFolderRow(
					listWidget, static_cast<SceInt64>(players.size()));
		}
		paf::wstring ts = FormatFriendTimestamp(0, 0, 0, 0);
		paf::wstring cnt = FormatSignedCount(static_cast<SceInt64>(players.size()));
		(void)ts;
		(void)cnt;

		const char *visName = "friend_db_visualizer";
		if (tabIndex == 1)
			visName = "subscribed_db_visualizer";
		else if (tabIndex == 2)
			visName = "blocked_db_visualizer";

		for (size_t i = 0; i < players.size(); ++i) {
			if (listWidget != NULL && GetVisualizerRegistry() != NULL)
				GetVisualizerRegistry()->BindRow(visName, listWidget, players[i]);

			if (tabIndex == 0 && i == 0) {
				JobSetFriendPresence *presJob =
					new JobSetFriendPresence(players[i].npId,
								 players[i].onlineStatus);
				storage->EnqueueStorageJob(presJob, false);

				JobGetFriendPrivacyLevel *privJob =
					new JobGetFriendPrivacyLevel(players[i].npId);
				storage->EnqueueStorageJob(privJob, true);

				if (!players[i].avatarUrl.empty()) {
					JobImageLoad *imgJob =
						new JobImageLoad(players[i].avatarUrl.c_str());
					storage->EnqueueStorageJob(imgJob, true);

					JobCacheImageLoad *cacheJob =
						new JobCacheImageLoad(players[i].avatarUrl.c_str());
					storage->EnqueueStorageJob(cacheJob, true);
				}

				JobGetIconInfo *iconJob =
					new JobGetIconInfo(players[i].currentGameTitleId.empty()
							   ? kContactsTitleId
							   : players[i].currentGameTitleId.c_str());
				storage->EnqueueStorageJob(iconJob, true);
			}
		}
	}
}

SceInt32 FriendListViewController::OnItemSelected(const SceNpId &npId)
{
	if (!m_inited)
		return kErrListParam;

	for (size_t i = 0; i < m_selectedIds.size(); ++i) {
		if (sceNpCmpNpId(&m_selectedIds[i], &npId) == 0) {
			m_selectedIds.erase(m_selectedIds.begin() + i);
			return SCE_OK;
		}
	}

	if (m_selectedIds.size() >= 1) {
		FurlStack stack(NULL);
		(void)stack;
		ShellPopupListParam popupParam(0, m_plugin);
		(void)shellPopupListOpen(&popupParam, 0, 0);
		(void)shellPopupListClose(0);
		if (m_param.mode == SCE_NP_FRIENDLIST_DIALOG_MODE_INVALID)
			sceAppMgrLaunchAppByName(0, kContactsTitleId, NULL);
		return kErrListOverlay;
	}
	m_selectedIds.push_back(npId);
	return SCE_OK;
}

void FriendListViewController::RequestClearHistory()
{
	if (GetStorage() == NULL || !GetStorage()->IsOpened())
		return;
	JobClearHistory *job = new JobClearHistory();
	GetStorage()->EnqueueStorageJob(job, false);
}

void FriendListViewController::RequestCheckNewSubscribed()
{
	if (GetStorage() == NULL || !GetStorage()->IsOpened())
		return;
	JobCheckNewSubscribed *job = new JobCheckNewSubscribed();
	GetStorage()->EnqueueStorageJob(job, true);
}

} /* namespace fl_dlg */
