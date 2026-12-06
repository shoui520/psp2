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

class JobSetFriendPresence : public paf::job::JobItem {
public:
	JobSetFriendPresence(const SceNpId &npId, SceInt32 status)
		: paf::job::JobItem("JobSetFriendPresence", NULL),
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
					       " ORDER BY (friend_req_received_date ) DESC",
					       rows) == SCE_OK) {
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
		if (FriendsImageCacheManager::GetInstance() == NULL || m_url.empty())
			return 0;
		paf::intrusive_ptr<paf::cache::CacheImageInterface> img;
		paf::cache::CacheImage::Option opt;
		FriendsImageCacheManager::GetInstance()->CreateCache(
			m_url, img, &opt);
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
		if (FriendsImageCacheManager::GetInstance() == NULL || m_url.empty())
			return 0;
		paf::intrusive_ptr<paf::cache::CacheImageInterface> img;
		paf::cache::CacheImage::Option opt;
		FriendsImageCacheManager::GetInstance()->CreateCache(
			m_url, img, &opt);
		return 0;
	}

	virtual void Cancel()
	{
		paf::job::JobItem::Cancel();
		if (FriendsImageCacheManager::GetInstance() != NULL && !m_url.empty())
			FriendsImageCacheManager::GetInstance()->CancelCache(m_url);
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

void FriendListViewController::Terminate()
{
	if (!m_inited)
		return;

	for (SceInt32 i = 0; i < 5; ++i) {
		if (m_pages[i] != NULL) {
			m_pages[i]->OnClose();
			delete m_pages[i];
			m_pages[i] = NULL;
		}
	}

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
		paf::wstring ts = FormatFriendTimestamp(0, 0, 0, 0);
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
		PopupListViewConfig popupCfg;
		popupCfg.plugin = m_plugin;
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

} /* namespace fl_dlg */
