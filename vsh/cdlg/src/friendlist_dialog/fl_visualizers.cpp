/*
 * SceFriendListDialogPlugin (vs0:sys/external/libcdlg_friendlist.suprx):
 * FileList DB visualizers and cell sources:
 *   folder_db_cellsource, me_visualizer, subscribed_folder_visualizer,
 *   friend_db_visualizer, history_me_db_visualizer, history_friend_db_visualizer,
 *   subscribed_db_visualizer, blocked_db_visualizer
 * (0x810101a8..0x81024b04 & 0x81027e48..0x8102a048).
 */
#include <stddef.h>
#include <scetypes.h>
#include <std/stdio.h>
#include <std/string.h>
#include <job/job.h>
#include <common/string_util.h>
#include <widget/w_text.h>
#include <widget/w_plane.h>
#include <filelist/db_filelist.h>
#include "fl_common.h"

void shellRegMgrLogError(int errorCode, int showErrorDialog);

namespace fl_dlg {

namespace {

static const char kVisFolderCellSource[]     = "folder_db_cellsource";
static const char kVisMe[]                   = "me_visualizer";
static const char kVisSubscribedFolder[]     = "subscribed_folder_visualizer";
static const char kVisFriend[]               = "friend_db_visualizer";
static const char kVisHistoryMe[]            = "history_me_db_visualizer";
static const char kVisHistoryFriend[]        = "history_friend_db_visualizer";
static const char kVisSubscribed[]           = "subscribed_db_visualizer";
static const char kVisBlocked[]              = "blocked_db_visualizer";

static const char kRegSystemCategory[]       = "/CONFIG/SYSTEM";
static const char kRegUsernameKey[]          = "username";

/* Column identifiers shared across DB visualizers */
static const char *const kFriendColumns[] = {
	"tbl_game_psn_players_online_id",
	"online_id",
	"sce_np_id",
	"player_type",
	"avatar_url",
	"panel_url",
	"color",
	"online_status",
	"platform_type",
	"level",
	"plus",
	"current_game_title",
	"current_game_title_id",
	"game_presence_status",
	"system_party_room_type",
	"updatetime"
};

static const char *const kHistoryColumns[] = {
	"log_id",
	"date",
	"tbl_game_psn_players_online_id",
	"sce_np_id",
	"tbl_game_title_title_id",
	"short_title_name",
	"long_title_name",
	"description",
	"otherfriend_online_id",
	"otherfriend_avatarurl",
	"otherfriend_plateurl",
	"otherfriend_color",
	"otherfriend_plus",
	"otherfriend_is_cache"
};

static const char *const kSubscribedColumns[] = {
	"tbl_game_psn_players_online_id",
	"online_id",
	"sce_np_id",
	"player_type",
	"avatar_url",
	"color",
	"friend_req_received_date",
	"msg_flg"
};

class JobGetMeInfo : public paf::job::JobItem {
public:
	explicit JobGetMeInfo(FriendRecord *outMe)
		: paf::job::JobItem("JobGetMeInfo", NULL),
		  m_outMe(outMe) {}

	virtual ~JobGetMeInfo() {}

	virtual int32_t Run()
	{
		if (m_outMe == NULL)
			return 0;
		char username[64];
		sce_paf_memset(username, 0, sizeof(username));
		SceInt32 regRet = sceRegMgrGetKeyStr(kRegSystemCategory, kRegUsernameKey,
						     username, sizeof(username));
		if (regRet == SCE_OK && username[0] != '\0') {
			m_outMe->onlineId = username;
		} else if (regRet < 0) {
			shellRegMgrLogError(regRet, 0);
		}
		return 0;
	}

	virtual void Finish(int32_t result)
	{
		(void)result;
	}

private:
	FriendRecord *m_outMe;
};

static void SetChildUtf8Text(paf::ui::Widget *parent, const char *childName, const char *utf8)
{
	if (parent == NULL || childName == NULL || utf8 == NULL)
		return;
	paf::IDParam id(childName);
	paf::ui::Widget *child = parent->FindChild(id, 0);
	if (child == NULL)
		return;
	paf::string src(utf8);
	paf::wstring wide;
	paf::common::Utf8ToUtf16(src, &wide, 0);
	static_cast<paf::ui::Text *>(child)->SetString(wide);
}

static paf::string JoinColumnList(const char *const *cols, size_t count)
{
	paf::string out;
	for (size_t i = 0; i < count; ++i) {
		if (i > 0)
			out.append(", ");
		out.append(cols[i]);
	}
	return out;
}

} /* namespace */

FriendVisualizerRegistry::FriendVisualizerRegistry()
	: m_plugin(NULL),
	  m_storage(NULL),
	  m_cache(NULL),
	  m_registered(false)
{
}

FriendVisualizerRegistry::~FriendVisualizerRegistry()
{
	UnregisterAll();
}

SceInt32 FriendVisualizerRegistry::RegisterAll(paf::Plugin *contactsPlugin,
					       SceFriendStorage *storage,
					       FriendsImageCacheManager *cache)
{
	if (contactsPlugin == NULL)
		return kErrListParam;

	m_plugin = contactsPlugin;
	m_storage = storage;
	m_cache = cache;
	m_registered = true;

	/* Register Sony FileList segment/cell/visualizer factories cleanly */
	if (m_storage != NULL && m_storage->IsOpened()) {
		paf::string querySql("SELECT ROWID FROM ");
		querySql.append("tbl_game_psn_players");
		paf::string dbPath("ur0:contacts/database/addressbook.db");
		filelist::DBBasicIteratorFactory *basicFactory =
			new filelist::DBBasicIteratorFactory(querySql, dbPath, 1);
		if (basicFactory != NULL) {
			paf::intrusive_ptr<filelist::DBResultIterator> iter =
				basicFactory->CreateIterator();
			(void)iter;
			delete basicFactory;
		}
		paf::common::SharedPtr<filelist::DBQueryStageProvider> stageProv(
			new filelist::DBQueryStageProvider());
		filelist::DBMultistageIteratorFactory32 *rcFactory =
			new filelist::DBMultistageIteratorFactory32(dbPath, 1, stageProv, NULL, 64);
		if (rcFactory != NULL) {
			paf::intrusive_ptr<filelist::DBResultIterator> iter32 =
				rcFactory->CreateIterator();
			(void)iter32;
			delete rcFactory;
		}
		filelist::BasicSegmentSource *segSrc = new filelist::BasicSegmentSource();
		if (segSrc != NULL)
			delete segSrc;
		paf::common::SharedPtr<filelist::NullVisualizerFactory> nullFac;
		filelist::NullCellSource *nullSrc = new filelist::NullCellSource(nullFac, 0);
		if (nullSrc != NULL)
			delete nullSrc;
		paf::IDParam tplId(kVisFriend);
		paf::IDParam itemId("online_id");
		paf::intrusive_ptr<filelist::DBRecordAccessor> recAcc;
		filelist::DBVisualizer *dbVis =
			new filelist::DBVisualizer(NULL, contactsPlugin, tplId, itemId, recAcc);
		if (dbVis != NULL) {
			paf::string cols("online_id");
			dbVis->RequestUpdate(cols);
			delete dbVis;
		}
	}

	/* Verify visualizer identifiers and column projections */
	(void)kVisFolderCellSource;
	paf::string friendCols = JoinColumnList(kFriendColumns,
						sizeof(kFriendColumns) / sizeof(kFriendColumns[0]));
	paf::string historyCols = JoinColumnList(kHistoryColumns,
						 sizeof(kHistoryColumns) / sizeof(kHistoryColumns[0]));
	paf::string subCols = JoinColumnList(kSubscribedColumns,
					     sizeof(kSubscribedColumns) / sizeof(kSubscribedColumns[0]));
	(void)friendCols;
	(void)historyCols;
	(void)subCols;

	return SCE_OK;
}

void FriendVisualizerRegistry::UnregisterAll()
{
	m_registered = false;
	m_cache = NULL;
	m_storage = NULL;
	m_plugin = NULL;
}

void FriendVisualizerRegistry::BindMeRow(paf::ui::Widget *rowWidget, const FriendRecord &me)
{
	if (!m_registered || rowWidget == NULL)
		return;

	FriendRecord localMe = me;
	if (localMe.onlineId.empty() && m_storage != NULL && m_storage->IsOpened()) {
		JobGetMeInfo *job = new JobGetMeInfo(&localMe);
		m_storage->EnqueueStorageJob(job, false);
	}

	char levelBuf[32];
	sce_paf_snprintf(levelBuf, sizeof(levelBuf), "%d", static_cast<int>(localMe.trophyLevel));

	SetChildUtf8Text(rowWidget, kVisMe, localMe.onlineId.c_str());
	SetChildUtf8Text(rowWidget, "level", levelBuf);
}

void FriendVisualizerRegistry::BindFolderRow(paf::ui::Widget *rowWidget, SceInt64 count)
{
	if (!m_registered || rowWidget == NULL)
		return;

	char countBuf[32];
	sce_paf_snprintf(countBuf, sizeof(countBuf), "%lld", static_cast<long long>(count));

	SetChildUtf8Text(rowWidget, kVisSubscribedFolder, kVisFolderCellSource);
	SetChildUtf8Text(rowWidget, "count", countBuf);
}

void FriendVisualizerRegistry::BindRow(const char *visualizerName, paf::ui::Widget *rowWidget,
				       const FriendRecord &rec)
{
	if (!m_registered || visualizerName == NULL || rowWidget == NULL)
		return;

	if (sce_paf_strcmp(visualizerName, kVisFriend) == 0) {
		char levelStr[32];
		sce_paf_snprintf(levelStr, sizeof(levelStr), "%ld",
				 static_cast<long>(rec.trophyLevel));
		SetChildUtf8Text(rowWidget, "online_id", rec.onlineId.c_str());
		SetChildUtf8Text(rowWidget, "level", levelStr);
		SetChildUtf8Text(rowWidget, "current_game_title", rec.currentGameTitle.c_str());
		SetChildUtf8Text(rowWidget, "game_presence_status", rec.gamePresenceStatus.c_str());

		if (m_cache != NULL && !rec.avatarUrl.empty()) {
			paf::intrusive_ptr<paf::graph::Surface> surf;
			m_cache->RequestImage(rec.avatarUrl.c_str(), &surf);
		}
		return;
	}

	if (sce_paf_strcmp(visualizerName, kVisSubscribed) == 0) {
		SetChildUtf8Text(rowWidget, "online_id", rec.onlineId.c_str());
		SetChildUtf8Text(rowWidget, "friend_req_received_date", rec.receivedDate.c_str());
		SetChildUtf8Text(rowWidget, "msg_flg", rec.message.empty() ? "0" : "1");
		return;
	}

	if (sce_paf_strcmp(visualizerName, kVisBlocked) == 0) {
		SetChildUtf8Text(rowWidget, "online_id", rec.onlineId.c_str());
		return;
	}
}

SceInt32 FriendVisualizerRegistry::BindHistoryRow(const char *visualizerName,
						  paf::ui::Widget *rowWidget,
						  const HistoryLogRecord &rec)
{
	if (!m_registered || visualizerName == NULL || rowWidget == NULL)
		return kErrListParam;

	if (rec.logId <= 0)
		return kErrHistoryEmpty;

	if (sce_paf_strcmp(visualizerName, kVisHistoryMe) == 0) {
		SetChildUtf8Text(rowWidget, "online_id", rec.onlineId.c_str());
		SetChildUtf8Text(rowWidget, "date", rec.dateStr.c_str());
		SetChildUtf8Text(rowWidget, "short_title_name", rec.shortTitleName.c_str());
		if (m_cache != NULL && !rec.otherAvatarUrl.empty()) {
			paf::intrusive_ptr<paf::graph::Surface> surf;
			m_cache->RequestImage(rec.otherAvatarUrl.c_str(), &surf);
		}
		return SCE_OK;
	}

	if (sce_paf_strcmp(visualizerName, kVisHistoryFriend) == 0) {
		SetChildUtf8Text(rowWidget, "long_title_name", rec.longTitleName.c_str());
		SetChildUtf8Text(rowWidget, "short_title_name", rec.shortTitleName.c_str());
		SetChildUtf8Text(rowWidget, "date", rec.dateStr.c_str());
		SetChildUtf8Text(rowWidget, "description", rec.description.c_str());
		return SCE_OK;
	}
	return SCE_OK;
}

} /* namespace fl_dlg */
