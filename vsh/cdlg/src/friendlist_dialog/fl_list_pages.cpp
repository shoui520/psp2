/*
 * SceFriendListDialogPlugin (vs0:sys/external/libcdlg_friendlist.suprx):
 * Real Sony ContactsListPageBase + 5 concrete list page controllers
 * (FriendListPage, HistoryMeListPage, HistoryPlayerListPage, SubscribedListPage, BlockedListPage),
 * SQL query builder (0x81024b3c), tab filters, sorting, and async UI jobs
 * (0x810045ea..0x810101a8 & 0x81024b04..0x81027d9c).
 */
#include <stddef.h>
#include <scetypes.h>
#include <std/string.h>
#include <job/job.h>
#include <widget/w_list_view.h>
#include <widget/w_file_list.h>
#include <widget/w_button.h>
#include <widget/w_text.h>
#include <popup_list_view.h>
#include <furl_stack.h>
#include <appinfo_sclient_g.h>
#include "fl_common.h"

PAF_VECTOR_INLINE_DTOR(fl_dlg::HistoryLogRecord)

extern "C" int sceAppMgrLaunchAppByName(SceUInt32 flags, const char *name, const char *param);

namespace fl_dlg {

namespace {

static const char kFriendListPageName[]        = "friendlist_name";
static const char kHistoryMeListPageName[]     = "historylist_me_name";
static const char kHistoryPlayerListPageName[] = "historylist_player_name";
static const char kSubscribedListPageName[]    = "subscribedlist_name";
static const char kBlockedListPageName[]       = "blockedlist_name";
static const char kFileListWidgetName[]        = "file_list";
static const char kContactsTitleId[]           = "NPXS10018";

class JobSetFriendPresence : public paf::common::SlotJobItem {
public:
	JobSetFriendPresence(const SceNpId &npId, SceInt32 status)
		: paf::common::SlotJobItem("JobSetFriendPresence", NULL),
		  m_npId(npId),
		  m_status(status) {}

	virtual ~JobSetFriendPresence() {}

	virtual int32_t Run()
	{
		if (GetPresenceMgr() != NULL) {
			GetPresenceMgr()->EnqueueOnlineStatus(m_npId, m_status);
			GetPresenceMgr()->EnqueueGamePresenceDetail(m_npId, "", kContactsTitleId, "");
		}
		return 0;
	}

private:
	SceNpId m_npId;
	SceInt32 m_status;
};

class JobGetFriendPrivacyLevel : public paf::common::SlotJobItem {
public:
	explicit JobGetFriendPrivacyLevel(const SceNpId &npId)
		: paf::common::SlotJobItem("JobGetFriendPrivacyLevel", NULL),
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

	SceInt32 GetLevel() const { return m_privacyLevel; }

private:
	SceNpId m_npId;
	int m_ctxId;
	SceInt32 m_privacyLevel;
	paf::thread::Mutex m_privacyLock;
};

class JobClearHistory : public paf::common::SlotJobItem {
public:
	JobClearHistory()
		: paf::common::SlotJobItem("JobClearHistory", NULL) {}

	virtual ~JobClearHistory() {}

	virtual int32_t Run()
	{
		if (GetStorage() != NULL && GetStorage()->IsOpened())
			GetStorage()->ClearHistory();
		return 0;
	}
};

class JobCheckNewSubscribed : public paf::common::SlotJobItem {
public:
	JobCheckNewSubscribed()
		: paf::common::SlotJobItem("JobCheckNewSubscribed", NULL),
		  m_newCount(0) {}

	virtual ~JobCheckNewSubscribed() {}

	virtual int32_t Run()
	{
		if (GetStorage() == NULL || !GetStorage()->IsOpened())
			return 0;
		paf::vector<FriendRecord> rows;
		if (GetStorage()->QueryPlayers("tbl_game_psn_players", "player_type = 2",
					       " ORDER BY (friend_req_received_date ) DESC",
					       rows) == SCE_OK) {
			m_newCount = static_cast<SceInt32>(rows.size());
		}
		return 0;
	}

private:
	SceInt32 m_newCount;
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

/* --- 5 Concrete Sony list page controllers (vtables 0x81066b50..0x81067040) --- */

class FriendListPage : public ContactsListPageBase {
public:
	FriendListPage(paf::Plugin *plugin, paf::Plugin *contactsPlugin, SceInt32 mode)
		: ContactsListPageBase(plugin, contactsPlugin, kFriendListPageName),
		  m_mode(mode),
		  m_jobSlots() {}

	virtual ~FriendListPage()
	{
		OnClose();
	}

	virtual SceInt32 SetupList()
	{
		paf::Plugin *resPlugin = (m_contactsPlugin != NULL) ? m_contactsPlugin : m_plugin;
		paf::string dbPath = (GetStorage() != NULL && GetStorage()->IsOpened())
			? GetStorage()->GetDbPath()
			: SceFriendStorage::GetDefaultFriendsDbPath();

		m_segmentSource = paf::intrusive_ptr<filelist::BasicSegmentSource>(
			new filelist::BasicSegmentSource());

		paf::common::SharedPtr<filelist::NullVisualizerFactory> meFac(
			new MeVisualizerFactory(resPlugin));
		m_meCellSource = paf::intrusive_ptr<filelist::NullCellSource>(
			new filelist::NullCellSource(meFac, 1));

		paf::common::SharedPtr<filelist::DBVisualizerFactory> folderFac(
			new SubscribedFolderVisualizerFactory(resPlugin));
		paf::string folderSql("SELECT count(*) FROM tbl_game_psn_players");
		m_folderCellSource = paf::intrusive_ptr<FolderDBCellSource>(
			new FolderDBCellSource(folderFac, folderSql, dbPath, 1));

		paf::common::SharedPtr<filelist::DBVisualizerFactory> friendFac(
			new FriendDBVisualizerFactory(resPlugin, m_mode));
		paf::string friendSql = (g_viewCtrl != NULL)
			? g_viewCtrl->BuildContactsListQuery(0, false, paf::string())
			: paf::string("SELECT ROWID FROM tbl_game_psn_players");
		paf::string countSql = (g_viewCtrl != NULL)
			? g_viewCtrl->BuildContactsListQuery(0, true, paf::string())
			: paf::string("SELECT count(*) FROM tbl_game_psn_players");
		m_cellSource = paf::intrusive_ptr<filelist::DBCellSource>(
			new filelist::DBCellSource(friendFac, friendSql, dbPath, 1));
		if (m_cellSource.get() != NULL) {
			paf::intrusive_ptr<filelist::DBConnectionHolder> holder(
				new filelist::DBConnectionHolder());
			paf::intrusive_ptr<filelist::DBIteratorFactory> rcFac(
				new DBRowCacheIteratorFactory(holder, friendSql, countSql, 64));
			m_cellSource->SetIteratorFactory(rcFac);
		}

		if (m_segmentSource.get() != NULL) {
			paf::ui::filelist::SegmentListAccessor::OptionParam segOpt;
			sce_paf_memset(&segOpt, 0, sizeof(segOpt));
			SceInt32 segIdx = 0;
			if (m_meCellSource.get() != NULL) {
				paf::intrusive_ptr<paf::ui::filelist::CellSource> cs(m_meCellSource.get());
				m_segmentSource->InsertSegment(segIdx++, cs, segOpt);
			}
			if (m_folderCellSource.get() != NULL) {
				paf::intrusive_ptr<paf::ui::filelist::CellSource> cs(m_folderCellSource.get());
				m_segmentSource->InsertSegment(segIdx++, cs, segOpt);
			}
			if (m_cellSource.get() != NULL) {
				paf::intrusive_ptr<paf::ui::filelist::CellSource> cs(m_cellSource.get());
				m_segmentSource->InsertSegment(segIdx++, cs, segOpt);
			}
		}
		return SCE_OK;
	}

	virtual void OnClose()
	{
		if (m_jobSlots.Contains(1)) {
			paf::common::SharedPtr<paf::job::JobItem> job = m_jobSlots.Get(1);
			if (job)
				job->Cancel();
		}
		m_meCellSource = paf::intrusive_ptr<filelist::NullCellSource>();
		m_folderCellSource = paf::intrusive_ptr<FolderDBCellSource>();
		ContactsListPageBase::OnClose();
	}

private:
	SceInt32 m_mode;
	paf::common::JobSlots m_jobSlots;
	paf::intrusive_ptr<filelist::NullCellSource> m_meCellSource;
	paf::intrusive_ptr<FolderDBCellSource> m_folderCellSource;
};

class HistoryMeListPage : public ContactsListPageBase {
public:
	HistoryMeListPage(paf::Plugin *plugin, paf::Plugin *contactsPlugin)
		: ContactsListPageBase(plugin, contactsPlugin, kHistoryMeListPageName) {}

	virtual ~HistoryMeListPage() {}

	virtual SceInt32 SetupList()
	{
		paf::Plugin *resPlugin = (m_contactsPlugin != NULL) ? m_contactsPlugin : m_plugin;
		paf::string dbPath = (GetStorage() != NULL && GetStorage()->IsOpened())
			? GetStorage()->GetDbPath()
			: SceFriendStorage::GetDefaultFriendsDbPath();

		m_segmentSource = paf::intrusive_ptr<filelist::BasicSegmentSource>(
			new filelist::BasicSegmentSource());
		paf::common::SharedPtr<filelist::DBVisualizerFactory> fac(
			new HistoryMeDBVisualizerFactory(resPlugin));
		paf::string sql = (g_viewCtrl != NULL)
			? g_viewCtrl->BuildContactsListQuery(3, false, paf::string())
			: paf::string("SELECT ROWID FROM tbl_game_online_play_session_log");
		m_cellSource = paf::intrusive_ptr<filelist::DBCellSource>(
			new filelist::DBCellSource(fac, sql, dbPath, 1));
		if (m_segmentSource.get() != NULL && m_cellSource.get() != NULL) {
			paf::ui::filelist::SegmentListAccessor::OptionParam segOpt;
			sce_paf_memset(&segOpt, 0, sizeof(segOpt));
			paf::intrusive_ptr<paf::ui::filelist::CellSource> cs(m_cellSource.get());
			m_segmentSource->InsertSegment(0, cs, segOpt);
		}
		return SCE_OK;
	}
};

class HistoryPlayerListPage : public ContactsListPageBase {
public:
	HistoryPlayerListPage(paf::Plugin *plugin, paf::Plugin *contactsPlugin)
		: ContactsListPageBase(plugin, contactsPlugin, kHistoryPlayerListPageName) {}

	virtual ~HistoryPlayerListPage() {}

	virtual SceInt32 SetupList()
	{
		paf::Plugin *resPlugin = (m_contactsPlugin != NULL) ? m_contactsPlugin : m_plugin;
		paf::string dbPath = (GetStorage() != NULL && GetStorage()->IsOpened())
			? GetStorage()->GetDbPath()
			: SceFriendStorage::GetDefaultFriendsDbPath();

		m_segmentSource = paf::intrusive_ptr<filelist::BasicSegmentSource>(
			new filelist::BasicSegmentSource());
		paf::common::SharedPtr<filelist::DBVisualizerFactory> fac(
			new HistoryFriendDBVisualizerFactory(resPlugin));
		paf::string sql = (g_viewCtrl != NULL)
			? g_viewCtrl->BuildContactsListQuery(4, false, paf::string())
			: paf::string("SELECT ROWID FROM tbl_game_online_play_session_log");
		m_cellSource = paf::intrusive_ptr<filelist::DBCellSource>(
			new filelist::DBCellSource(fac, sql, dbPath, 1));
		if (m_segmentSource.get() != NULL && m_cellSource.get() != NULL) {
			paf::ui::filelist::SegmentListAccessor::OptionParam segOpt;
			sce_paf_memset(&segOpt, 0, sizeof(segOpt));
			paf::intrusive_ptr<paf::ui::filelist::CellSource> cs(m_cellSource.get());
			m_segmentSource->InsertSegment(0, cs, segOpt);
		}
		return SCE_OK;
	}
};

class SubscribedListPage : public ContactsListPageBase {
public:
	SubscribedListPage(paf::Plugin *plugin, paf::Plugin *contactsPlugin)
		: ContactsListPageBase(plugin, contactsPlugin, kSubscribedListPageName),
		  m_jobSlots() {}

	virtual ~SubscribedListPage()
	{
		OnClose();
	}

	virtual SceInt32 SetupList()
	{
		paf::Plugin *resPlugin = (m_contactsPlugin != NULL) ? m_contactsPlugin : m_plugin;
		paf::string dbPath = (GetStorage() != NULL && GetStorage()->IsOpened())
			? GetStorage()->GetDbPath()
			: SceFriendStorage::GetDefaultFriendsDbPath();

		m_segmentSource = paf::intrusive_ptr<filelist::BasicSegmentSource>(
			new filelist::BasicSegmentSource());
		paf::common::SharedPtr<filelist::DBVisualizerFactory> fac(
			new SubscribedDBVisualizerFactory(resPlugin));
		paf::string sql = (g_viewCtrl != NULL)
			? g_viewCtrl->BuildContactsListQuery(1, false, paf::string())
			: paf::string("SELECT ROWID FROM tbl_game_psn_players");
		m_cellSource = paf::intrusive_ptr<filelist::DBCellSource>(
			new filelist::DBCellSource(fac, sql, dbPath, 1));
		if (m_segmentSource.get() != NULL && m_cellSource.get() != NULL) {
			paf::ui::filelist::SegmentListAccessor::OptionParam segOpt;
			sce_paf_memset(&segOpt, 0, sizeof(segOpt));
			paf::intrusive_ptr<paf::ui::filelist::CellSource> cs(m_cellSource.get());
			m_segmentSource->InsertSegment(0, cs, segOpt);
		}
		return SCE_OK;
	}

	virtual void OnClose()
	{
		if (m_jobSlots.Contains(1)) {
			paf::common::SharedPtr<paf::job::JobItem> job = m_jobSlots.Get(1);
			if (job)
				job->Cancel();
		}
		ContactsListPageBase::OnClose();
	}

private:
	paf::common::JobSlots m_jobSlots;
};

class BlockedListPage : public ContactsListPageBase {
public:
	BlockedListPage(paf::Plugin *plugin, paf::Plugin *contactsPlugin)
		: ContactsListPageBase(plugin, contactsPlugin, kBlockedListPageName) {}

	virtual ~BlockedListPage() {}

	virtual SceInt32 SetupList()
	{
		paf::Plugin *resPlugin = (m_contactsPlugin != NULL) ? m_contactsPlugin : m_plugin;
		paf::string dbPath = (GetStorage() != NULL && GetStorage()->IsOpened())
			? GetStorage()->GetDbPath()
			: SceFriendStorage::GetDefaultFriendsDbPath();

		m_segmentSource = paf::intrusive_ptr<filelist::BasicSegmentSource>(
			new filelist::BasicSegmentSource());
		paf::common::SharedPtr<filelist::DBVisualizerFactory> fac(
			new BlockedDBVisualizerFactory(resPlugin));
		paf::string sql = (g_viewCtrl != NULL)
			? g_viewCtrl->BuildContactsListQuery(2, false, paf::string())
			: paf::string("SELECT ROWID FROM tbl_game_psn_players");
		m_cellSource = paf::intrusive_ptr<filelist::DBCellSource>(
			new filelist::DBCellSource(fac, sql, dbPath, 1));
		if (m_segmentSource.get() != NULL && m_cellSource.get() != NULL) {
			paf::ui::filelist::SegmentListAccessor::OptionParam segOpt;
			sce_paf_memset(&segOpt, 0, sizeof(segOpt));
			paf::intrusive_ptr<paf::ui::filelist::CellSource> cs(m_cellSource.get());
			m_segmentSource->InsertSegment(0, cs, segOpt);
		}
		return SCE_OK;
	}
};

} /* namespace */

/* --- ContactsListPageBase (vtable 0x81067010) --- */

ContactsListPageBase::ContactsListPageBase(paf::Plugin *plugin, paf::Plugin *contactsPlugin,
					   const char *pageName)
	: m_plugin(plugin),
	  m_contactsPlugin(contactsPlugin),
	  m_pageName(pageName != NULL ? pageName : ""),
	  m_segmentSource(),
	  m_cellSource(),
	  m_visible(false)
{
}

ContactsListPageBase::~ContactsListPageBase()
{
	OnClose();
}

void ContactsListPageBase::OnClose()
{
	m_cellSource = paf::intrusive_ptr<filelist::DBCellSource>();
	m_segmentSource = paf::intrusive_ptr<filelist::BasicSegmentSource>();
}

void ContactsListPageBase::SetVisible(bool visible)
{
	m_visible = visible;
}

void ContactsListPageBase::Refresh()
{
	if (m_cellSource.get() != NULL)
		m_cellSource->RequestRefresh(0);
}

void ContactsListPageBase::OnActivated()
{
	SetVisible(true);
	Refresh();
}

void ContactsListPageBase::OnDeactivated()
{
	SetVisible(false);
}

paf::ui::Widget *ContactsListPageBase::FindFileListWidget()
{
	if (m_contactsPlugin != NULL) {
		paf::ui::Scene *scene = m_contactsPlugin->PageRoot(paf::IDParam(m_pageName.c_str()));
		if (scene != NULL) {
			paf::ui::Widget *w = scene->FindChild(paf::IDParam(kFileListWidgetName), 0);
			if (w != NULL)
				return w;
		}
	}
	if (m_plugin != NULL) {
		paf::ui::Scene *scene = m_plugin->PageRoot(paf::IDParam(m_pageName.c_str()));
		if (scene != NULL)
			return scene->FindChild(paf::IDParam(kFileListWidgetName), 0);
	}
	return NULL;
}

/* --- FriendListViewController --- */

FriendListViewController::FriendListViewController()
	: m_plugin(NULL),
	  m_contactsPlugin(NULL),
	  m_activeTab(0),
	  m_inited(false)
{
	sce_paf_memset(&m_param, 0, sizeof(m_param));
	for (SceInt32 i = 0; i < 5; ++i)
		m_pages[i] = NULL;
}

FriendListViewController::~FriendListViewController()
{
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

	m_pages[0] = new FriendListPage(m_plugin, m_contactsPlugin,
					static_cast<SceInt32>(m_param.mode));
	m_pages[1] = new SubscribedListPage(m_plugin, m_contactsPlugin);
	m_pages[2] = new BlockedListPage(m_plugin, m_contactsPlugin);
	m_pages[3] = new HistoryMeListPage(m_plugin, m_contactsPlugin);
	m_pages[4] = new HistoryPlayerListPage(m_plugin, m_contactsPlugin);

	for (SceInt32 i = 0; i < 5; ++i) {
		if (m_pages[i] != NULL)
			m_pages[i]->SetupList();
	}
	return SCE_OK;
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

paf::string FriendListViewController::BuildContactsListQuery(
	SceInt32 tabIndex, bool countOnly, const paf::string &exclusionClause) const
{
	paf::string sql;
	if (countOnly) {
		sql.append("SELECT count(*) FROM ");
		sql.append("( SELECT * FROM ");
	} else {
		sql.append("SELECT ROWID FROM ");
	}

	if (tabIndex == 3 || tabIndex == 4) {
		sql.append("tbl_game_online_play_session_log");
		if (!exclusionClause.empty()) {
			sql.append(" WHERE ");
			sql.append("online_id != ''");
			sql.append(exclusionClause.c_str());
		}
	} else {
		sql.append("tbl_game_psn_players");
		sql.append(" LEFT OUTER JOIN ");
		sql.append("tbl_temp_psn_presence");
		sql.append(" ON ");
		sql.append("tbl_game_psn_players.online_id = tbl_temp_psn_presence.online_id");
		sql.append(" WHERE ");
		if (tabIndex == 0) {
			sql.append("player_type == 1");
		} else if (tabIndex == 1) {
			sql.append("player_type == 2");
			sql.append(" OR ");
			sql.append("player_type == 4");
		} else {
			sql.append("player_type == 3");
		}
		if (!exclusionClause.empty())
			sql.append(exclusionClause.c_str());
	}

	if (countOnly)
		sql.append(" )");
	else
		sql.append(BuildSortOrderClause(tabIndex).c_str());
	return sql;
}

void FriendListViewController::RefreshActiveTab(SceInt32 tabIndex)
{
	if (!m_inited)
		return;

	if (m_activeTab >= 0 && m_activeTab < 5 && m_pages[m_activeTab] != NULL)
		m_pages[m_activeTab]->OnDeactivated();

	m_activeTab = tabIndex;
	if (tabIndex >= 0 && tabIndex < 5 && m_pages[tabIndex] != NULL)
		m_pages[tabIndex]->OnActivated();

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
	paf::string countQuery = BuildContactsListQuery(tabIndex, true, filter);
	paf::string orderClause = BuildSortOrderClause(tabIndex);
	(void)countQuery;

	if (tabIndex == 3 || tabIndex == 4) {
		paf::vector<HistoryLogRecord> history;
		if (storage->QueryHistory(filter.c_str(), history) == SCE_OK &&
		    history.empty() && listWidget != NULL) {
			(void)kErrHistoryEmpty;
		}
		return;
	}

	paf::vector<FriendRecord> players;
	paf::string where;
	if (tabIndex == 0)
		where.append("player_type == 1");
	else if (tabIndex == 1)
		where.append("player_type == 2");
	else
		where.append("player_type == 3");
	where.append(filter.c_str());

	if (storage->QueryPlayers("tbl_game_psn_players", where.c_str(),
				  orderClause.c_str(), players) == SCE_OK) {
		paf::rtc::Tick zeroTick = 0;
		paf::wstring ts = FormatFriendTimestamp(m_plugin, &zeroTick, &zeroTick);
		paf::wstring cnt = FormatSignedCount(static_cast<SceInt64>(players.size()));
		(void)ts;
		(void)cnt;

		for (size_t i = 0; i < players.size(); ++i) {
			if (tabIndex == 0 && i == 0) {
				JobSetFriendPresence *presJob =
					new JobSetFriendPresence(players[i].npId,
								 players[i].onlineStatus);
				storage->EnqueueStorageJob(presJob, false);

				JobGetFriendPrivacyLevel *privJob =
					new JobGetFriendPrivacyLevel(players[i].npId);
				storage->EnqueueStorageJob(privJob, true);

				if (!players[i].avatarUrl.empty() &&
				    FriendsImageCacheManager::GetInstance() != NULL) {
					paf::intrusive_ptr<paf::cache::CacheImageInterface> img;
					paf::cache::CacheImage::Option opt;
					FriendsImageCacheManager::GetInstance()->CreateCache(
						players[i].avatarUrl, img, &opt);
					FriendsImageCacheManager::GetInstance()->CancelCache(
						players[i].avatarUrl);
				}

				{
					paf::string titleId(
						players[i].currentGameTitleId.empty()
						? kContactsTitleId
						: players[i].currentGameTitleId.c_str());
					AppInfoSClientImplG appClient;
					if (appClient.Open() == SCE_OK) {
						LsdbIconPtr icon;
						appClient.FindTitleIcon(&titleId, &icon, false);
						appClient.Close();
					}
				}
			}
		}
	}
}

static void OnPopupListItemSelect(int32_t index, const PopupListItemData *item, void *userdata)
{
	(void)index;
	(void)item;
	(void)userdata;
}

SceInt32 FriendListViewController::OnItemSelected(const SceNpId &npId)
{
	if (!m_inited)
		return kErrListParam;

	for (size_t i = 0; i < m_selectedIds.size(); ++i) {
		if (sceNpCmpNpId(&m_selectedIds[i], &npId) == 0)
			return SCE_OK;
	}

	if (m_selectedIds.size() >= 1) {
		FurlStack stack(NULL);
		(void)stack;
		PopupListViewConfig popupCfg;
		popupCfg.plugin = m_plugin;
		PopupListViewSetSelectCallback(&popupCfg, OnPopupListItemSelect, NULL);
		(void)PopupListViewOpen(popupCfg, 0, 0);
		PopupListViewPopTo(0);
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

/* --- ContactsListController & ContactsPageStack (Sony addresses 0x81004766..0x8100baca) --- */

ContactsListController *ContactsListController::s_instance = NULL;
ContactsPageStack *ContactsPageStack::s_instance = NULL;

/* 0x81004766 */
void ContactsListController::Create(paf::Plugin *plugin)
{
	if (s_instance == NULL) {
		ContactsListController *inst = new ContactsListController();
		if (inst != NULL) {
			sce_paf_memset(inst, 0, sizeof(ContactsListController));
			inst->m_plugin = plugin;
			inst->m_infoDialogId = -1;
		}
		s_instance = inst;
	}
	ContactsPageManager::Create(plugin);
	if (g_storage == NULL)
		g_storage = new SceFriendStorage();
	if (g_presenceMgr == NULL)
		g_presenceMgr = new SceFriendPresenceMgr();
	if (g_trophyMgr == NULL) {
		g_trophyMgr = new SceFriendTrophyManager();
		if (g_trophyMgr != NULL)
			g_trophyMgr->Initialize();
	}
	if (g_viewCtrl == NULL)
		g_viewCtrl = new FriendListViewController();
}

/* 0x8100479e */
void ContactsListController::Destroy()
{
	if (g_viewCtrl != NULL) {
		g_viewCtrl->Terminate();
		delete g_viewCtrl;
		g_viewCtrl = NULL;
	}
	if (g_trophyMgr != NULL) {
		g_trophyMgr->Terminate();
		delete g_trophyMgr;
		g_trophyMgr = NULL;
	}
	if (g_presenceMgr != NULL) {
		g_presenceMgr->Terminate();
		delete g_presenceMgr;
		g_presenceMgr = NULL;
	}
	if (g_storage != NULL) {
		g_storage->Close();
		delete g_storage;
		g_storage = NULL;
	}
	ContactsPageManager::Destroy();
	if (s_instance != NULL) {
		delete s_instance;
		s_instance = NULL;
	}
}

/* 0x81008128 */
void ContactsListController::OnResumeEvent()
{
	if (GetTrophyMgr() != NULL)
		GetTrophyMgr()->RequestMeTrophyInfo();
}

/* 0x8100534c */
SceInt32 ContactsListController::Open(ContactsListParam *param)
{
	if (param == NULL)
		return kErrListParam;
	if (SceFriendListData::GetInstance() != NULL && param->selectionResult != NULL)
		SceFriendListData::GetInstance()->SetParam(param);
	if (g_viewCtrl != NULL) {
		paf::Plugin *selfPlugin = paf::Plugin::Find("friendlist_dialog_plugin");
		SceNpFriendListDialogParam dlgParam;
		sce_paf_memset(&dlgParam, 0, sizeof(dlgParam));
		dlgParam.mode = (param->listType == 4)
			? SCE_NP_FRIENDLIST_DIALOG_MODE_PLAYERHISTORY
			: 1;
		g_viewCtrl->Initialize(selfPlugin, m_plugin, &dlgParam);
		g_viewCtrl->RefreshActiveTab(param->listType == 4 ? 3 : 0);
		g_viewCtrl->RequestCheckNewSubscribed();
	}
	if (GetTrophyMgr() != NULL)
		GetTrophyMgr()->RequestMeTrophyInfo();
	if (ContactsPageManager::GetInstance() != NULL) {
		paf::IDParam id(0x1698F452u);
		paf::Plugin::PageOpenParam openParam;
		ContactsPageManager::GetInstance()->OpenPage(id, openParam);
		ContactsPageManager::GetInstance()->OpenPage(id);
	}
	return SCE_OK;
}

/* 0x81005cc2 */
SceInt32 ContactsListController::Close(SceInt32 reason)
{
	(void)reason;
	ContactsPageManager::CloseAllPages();
	if (SceFriendFoFProfileManager::GetInstance() != NULL)
		SceFriendFoFProfileManager::GetInstance()->StopTimer();
	return SCE_OK;
}

/* 0x810060ba */
SceInt32 ContactsListController::NotifyAction(const char *action)
{
	(void)action;
	return SCE_OK;
}

/* 0x810061bc */
void ContactsListController::GetCurrentParam(ContactsListParam *outParam)
{
	if (outParam != NULL) {
		outParam->type = 0;
		outParam->listType = 0;
	}
}

/* 0x81006230 */
void ContactsListController::UpdateState(SceInt32 state, void *data)
{
	(void)state;
	(void)data;
}

/* 0x8100627a */
void ContactsListController::OnItemTimerSelect(SceInt32 listIndex, SceInt32 flags,
					       const SceNpId *npId)
{
	(void)listIndex;
	(void)flags;
	if (SceFriendListData::GetInstance() != NULL && npId != NULL) {
		if (SceFriendListData::GetInstance()->GetEntryStatus(npId) == 1)
			SceFriendListData::GetInstance()->DeselectEntry(npId);
		else
			SceFriendListData::GetInstance()->SelectEntry(npId);
	}
}

/* 0x81006516 */
void ContactsListController::OnTransitionCleanup(void *arg)
{
	(void)arg;
}

/* 0x8100b51a */
void ContactsPageStack::SetDirtyFlag(SceInt32 flag)
{
	(void)flag;
}

/* 0x8100b9ae */
const char *ContactsPageStack::GetTopPageName()
{
	return kFriendListPageName;
}

/* 0x8100baca */
paf::ui::Widget *ContactsPageStack::GetTopPageWidget()
{
	return NULL;
}

/* 0x8100ba70 */
paf::ui::Widget *ContactsPageStack::GetSubPageContainer(SceInt32 index)
{
	(void)index;
	return NULL;
}

/* 0x8100ba80 */
void ContactsPageStack::RunTransition(SceInt32 targetWidget, SceInt32 animType, SceInt32 animDir,
				      SceInt32 animFlags, paf::ui::HandlerCB cb, void *userdata)
{
	(void)targetWidget;
	(void)animType;
	(void)animDir;
	(void)animFlags;
	if (cb != NULL)
		cb(0, NULL, NULL, userdata);
}

/* Init event handlers registered on contacts_list_plugin (0x81006570..0x8100aaba) */

/* 0x81006570 */
void OnInitPage_1698F452(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userdata)
{
	(void)type;
	(void)e;
	(void)userdata;
	if (SceFriendFoFProfileManager::GetInstance() != NULL) {
		SceFriendFoFProfileManager::GetInstance()->StartTimer(self);
		SceNpId npId;
		sce_paf_memset(&npId, 0, sizeof(npId));
		SceFriendFoFProfileManager::GetInstance()->EnqueueNpId(&npId);
	}
}

/* 0x810066d4 */
void OnInitPage_2A5D2E66(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	(void)userdata;
	if (ProfilePluginLauncher::GetInstance() != NULL) {
		if (ProfilePluginLauncher::GetInstance()->CheckCanLaunchOrShowError() == SCE_OK) {
			SceNpId npId;
			sce_paf_memset(&npId, 0, sizeof(npId));
			ProfilePluginLauncher::GetInstance()->ShowLocal(&npId);
			if (g_viewCtrl != NULL)
				g_viewCtrl->OnItemSelected(npId);
		}
	}
}

/* 0x810071aa */
void OnInitPage_E8EBFCDA(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	(void)userdata;
	if (ProfilePluginLauncher::GetInstance() != NULL) {
		ProfilePluginLauncher::GetInstance()->RequestFriend();
		ProfilePluginLauncher::GetInstance()->RemoveFriend();
	}
}

/* 0x81007a8e */
void OnInitPage_6F340A98(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	(void)userdata;
	if (ProfilePluginLauncher::GetInstance() != NULL) {
		SceNpId npId;
		sce_paf_memset(&npId, 0, sizeof(npId));
		ProfilePluginLauncher::GetInstance()->AcceptFriend(&npId);
		ProfilePluginLauncher::GetInstance()->OpenMessage(&npId);
	}
}

/* 0x8100822a */
void OnInitPage_44A409E5(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	(void)userdata;
	if (ProfilePluginLauncher::GetInstance() != NULL) {
		SceNpId npId;
		sce_paf_memset(&npId, 0, sizeof(npId));
		ProfilePluginLauncher::GetInstance()->ShowMe(&npId);
		ProfilePluginLauncher::GetInstance()->ShowWithTransition(0, 0, 0, 0, &npId, 7);
	}
}

/* 0x81008c82 */
void OnInitPage_5EA7AF6C(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userdata)
{
	(void)type;
	(void)e;
	(void)userdata;
	if (ProfilePluginLauncher::GetInstance() != NULL) {
		SceNpId npId;
		sce_paf_memset(&npId, 0, sizeof(npId));
		ProfilePluginLauncher::GetInstance()->ScheduleSelectTimer(self, 1, &npId, 0.0f);
	}
}

/* 0x81009344 */
void OnInitPage_1C6A89C2(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	(void)userdata;
	if (SceFriendListData::GetInstance() != NULL) {
		SceInt32 listType = 0;
		SceInt32 mode = 0;
		SceFriendListData::GetInstance()->GetListType(&listType);
		SceFriendListData::GetInstance()->GetMode(&mode);
		(void)SceFriendListData::GetInstance()->GetSelectedCount();
		(void)SceFriendListData::GetInstance()->GetDeltaSelectedCount();
		(void)SceFriendListData::GetInstance()->GetMaxSelection();
	}
}

/* 0x81009aca */
void OnInitPage_0BCF3740(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	(void)userdata;
	if (SceFriendListData::GetInstance() != NULL)
		SceFriendListData::GetInstance()->InvokeCallback(0);
}

/* 0x8100a058 */
void OnInitPage_0A77C9CB(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	(void)userdata;
}

/* 0x8100a558 */
void OnInitPage_7DE3984D(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	(void)userdata;
}

/* 0x8100aaba */
void OnInitPage_911642AE(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	(void)userdata;
}

} /* namespace fl_dlg */
