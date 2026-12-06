/*
 * SceFriendListDialogPlugin (vs0:sys/external/libcdlg_friendlist.suprx):
 * Real Sony FileList DB iterators, cell sources, 8 visualizers, and 7 factories:
 *   - FolderDBCellSource ("folder_db_cellsource")
 *   - DBCountIterator ("DBCountDisposer") & DBRowCacheIterator ("DBRCDisposer")
 *   - MeVisualizer ("me_visualizer") + MeVisualizerFactory
 *   - SubscribedFolderVisualizer ("subscribed_folder_visualizer") + Factory
 *   - FriendDBVisualizer ("friend_db_visualizer") & FoFFriendDBVisualizer + Factory
 *   - HistoryMeDBVisualizer ("history_me_db_visualizer") + Factory
 *   - HistoryFriendDBVisualizer ("history_friend_db_visualizer") + Factory
 *   - SubscribedDBVisualizer ("subscribed_db_visualizer") + Factory
 *   - BlockedDBVisualizer ("blocked_db_visualizer") + Factory
 * (0x810101a8..0x81024b04, 0x81027d9c..0x8102a048, 0x8104259e..0x8104353e).
 */
#include <stddef.h>
#include <scetypes.h>
#include <std/stdio.h>
#include <std/string.h>
#include <job/job.h>
#include <common/string_util.h>
#include <widget/w_text.h>
#include <widget/w_plane.h>
#include <widget/w_list_item.h>
#include <widget/w_file_list.h>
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

static const char *const kBlockedColumns[] = {
	"tbl_game_psn_players_online_id",
	"online_id",
	"player_type",
	"avatar_url",
	"color",
	"sce_np_id",
	"panel_url"
};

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

static inline void CancelJobSlotsRange(paf::common::JobSlots &slots, SceUInt32 firstSlot,
				       SceUInt32 lastSlot)
{
	for (SceUInt32 s = firstSlot; s <= lastSlot; ++s) {
		if (slots.Contains(s)) {
			paf::common::SharedPtr<paf::job::JobItem> job = slots.Get(s);
			if (job)
				job->Cancel();
		}
	}
}

static inline void SetChildTextByHash(paf::ui::Widget *root, SceUInt32 hash, const char *utf8)
{
	if (root == NULL || utf8 == NULL)
		return;
	paf::IDParam id(hash);
	paf::ui::Widget *child = root->FindChild(id, 0);
	if (child == NULL)
		return;
	paf::common::String str(utf8);
	paf::wstring wide = str.GetWString();
	static_cast<paf::ui::Text *>(child)->SetString(wide);
}

static inline void SetChildTextByString(paf::ui::Widget *root, SceUInt32 hash,
					const paf::string &utf8)
{
	if (root == NULL)
		return;
	paf::IDParam id(hash);
	paf::ui::Widget *child = root->FindChild(id, 0);
	if (child == NULL)
		return;
	paf::common::String str(utf8);
	paf::wstring wide = str.GetWString();
	static_cast<paf::ui::Text *>(child)->SetString(wide);
}

static inline void SetChildUtf8Text(paf::ui::Widget *parent, const char *childName,
				    const char *utf8)
{
	if (parent == NULL || childName == NULL || utf8 == NULL)
		return;
	paf::IDParam id(childName);
	paf::ui::Widget *child = parent->FindChild(id, 0);
	if (child == NULL)
		return;
	paf::string src(utf8);
	paf::common::String cs(src);
	paf::wstring wide = cs.GetWString();
	static_cast<paf::ui::Text *>(child)->SetString(wide);
}

/* Async disposer matching Sony's DBRCDisposer (0x81042b64 / 0x8104fd80) */
struct RowCacheDisposeArg {
	dbutil::RowCache *cache;
};

static void DisposeResultRowCache(void *userdata)
{
	RowCacheDisposeArg *arg = static_cast<RowCacheDisposeArg *>(userdata);
	if (arg != NULL) {
		if (arg->cache != NULL)
			delete arg->cache;
		delete arg;
	}
}

class JobGetMeInfo : public paf::common::SlotJobItem {
public:
	explicit JobGetMeInfo(FriendRecord *outMe)
		: paf::common::SlotJobItem("JobGetMeInfo", NULL),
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

private:
	FriendRecord *m_outMe;
};

/* --- 1. MeVisualizer (0x81010b08..0x8101422e, vtable 0x81066d24) --- */
class MeVisualizer : public filelist::BasicVisualizer {
public:
	static const char *TypeName() { return kVisMe; }

	MeVisualizer(paf::ui::Widget *parent, paf::Plugin *plugin)
		: filelist::BasicVisualizer(parent, plugin,
					    paf::IDParam(0x09BB4CF0u),
					    paf::IDParam(0x29B91F26u)),
		  m_jobSlots()
	{
		paf::ui::Widget *w = GetListItem();
		if (w != NULL) {
			SetChildTextByHash(w, 0x2E42D1B8u, "");
			SetChildTextByHash(w, 0x33A6BC5Eu, "");
			SetChildTextByHash(w, 0x356A8063u, "");
			SetChildTextByHash(w, 0x4297D0F3u, "");
			SetChildTextByHash(w, 0x6F214EA1u, "");
			SetChildTextByHash(w, 0x78B66D95u, "");
			SetChildTextByHash(w, 0x8B3F74B0u, "");
			SetChildTextByHash(w, 0x8EAE6A23u, "");
			SetChildTextByHash(w, 0x94A74EDFu, "");
		}
		paf::common::SharedPtr<paf::job::JobItem> job(new JobGetMeInfo(&m_meRecord));
		m_jobSlots.Enqueue(1, paf::ui::filelist::Manager::GetJobQueue(
					      paf::ui::filelist::Manager::QUEUE_TYPE_NORMAL),
				   job);
	}

	virtual ~MeVisualizer() {}

	virtual bool IsInherit(const char *type) const
	{
		if (type == kVisMe)
			return true;
		return filelist::BasicVisualizer::IsInherit(type);
	}

	virtual const char *GetTypeName() const { return kVisMe; }

	virtual void Stop()
	{
		CancelJobSlotsRange(m_jobSlots, 1, 5);
		paf::ui::Widget *w = GetListItem();
		if (w != NULL) {
			paf::IDParam stopId(0xAA9450B3u);
			(void)w->FindChild(stopId, 0);
		}
		filelist::BasicVisualizer::Stop();
	}

private:
	paf::common::JobSlots m_jobSlots;
	FriendRecord m_meRecord;
};

/* --- 2. SubscribedFolderVisualizer (0x8101422e..0x81014a82, vtable 0x81066d68) --- */
class SubscribedFolderVisualizer : public filelist::DBVisualizer {
public:
	static const char *TypeName() { return kVisSubscribedFolder; }

	SubscribedFolderVisualizer(paf::ui::Widget *parent, paf::Plugin *plugin,
				   paf::intrusive_ptr<filelist::DBRecordAccessor> accessor)
		: filelist::DBVisualizer(parent, plugin,
					 paf::IDParam(0x07FEE46Au),
					 paf::IDParam(0x310157C0u),
					 accessor)
	{
		paf::ui::Widget *w = GetListItem();
		if (w != NULL) {
			(void)w->FindChild(paf::IDParam(0x66B0E37Au), 0);
			(void)w->FindChild(paf::IDParam(0x70D869B7u), 0);
			(void)w->FindChild(paf::IDParam(0x8A32EB06u), 0);
			(void)w->FindChild(paf::IDParam(0x916BB68Bu), 0);
			(void)w->FindChild(paf::IDParam(0xFE840A84u), 0);
		}
		paf::string cols("count");
		RequestUpdate(cols);
	}

	virtual ~SubscribedFolderVisualizer() {}

	virtual bool IsInherit(const char *type) const
	{
		if (type == kVisSubscribedFolder)
			return true;
		return filelist::DBVisualizer::IsInherit(type);
	}

	virtual const char *GetTypeName() const { return kVisSubscribedFolder; }

	virtual void OnAccessorUpdated()
	{
		if (m_recordAccessor.get() != NULL) {
			SceInt64 cnt = m_recordAccessor->GetInt64("count", 0);
			char buf[32];
			sce_paf_snprintf(buf, sizeof(buf), "%lld", static_cast<long long>(cnt));
			paf::ui::Widget *w = GetListItem();
			if (w != NULL) {
				SetChildTextByHash(w, 0x8A32EB06u, buf);
				SetChildTextByHash(w, 0xDE61DBCAu, buf);
			}
		}
		filelist::DBVisualizer::OnAccessorUpdated();
	}
};

static void OnFolderNoticeDialogClosed(int dialogId, int result, void *userdata)
{
	(void)result;
	(void)userdata;
	SceCommonGuiDialog_BC311DC0(dialogId);
}

/* --- 3 & 4. FriendDBVisualizer & FoFFriendDBVisualizer (0x81014a82..0x81019980) --- */
class FriendDBVisualizer : public filelist::DBVisualizer {
public:
	static const char *TypeName() { return kVisFriend; }

	FriendDBVisualizer(paf::ui::Widget *parent, paf::Plugin *plugin,
			   const paf::IDParam &templateId,
			   paf::intrusive_ptr<filelist::DBRecordAccessor> accessor)
		: filelist::DBVisualizer(parent, plugin, templateId,
					 paf::IDParam(0x219BD06Au), accessor),
		  m_jobSlots()
	{
		paf::string cols = JoinColumnList(
			kFriendColumns, sizeof(kFriendColumns) / sizeof(kFriendColumns[0]));
		RequestUpdate(cols);
	}

	virtual ~FriendDBVisualizer() {}

	virtual bool IsInherit(const char *type) const
	{
		if (type == kVisFriend)
			return true;
		return filelist::DBVisualizer::IsInherit(type);
	}

	virtual const char *GetTypeName() const { return kVisFriend; }

	virtual void Stop()
	{
		CancelJobSlotsRange(m_jobSlots, 1, 5);
		paf::ui::Widget *w = GetListItem();
		if (w != NULL)
			(void)w->FindChild(paf::IDParam(0x65BC308Du), 0);
		filelist::DBVisualizer::Stop();
	}

	virtual void OnAccessorUpdated()
	{
		UpdateFriendRowView();
		filelist::DBVisualizer::OnAccessorUpdated();
	}

protected:
	void UpdateFriendRowView()
	{
		if (m_recordAccessor.get() == NULL)
			return;
		paf::ui::Widget *w = GetListItem();
		if (w == NULL)
			return;
		const char *onlineId = m_recordAccessor->GetString("online_id", "");
		const char *gameTitle = m_recordAccessor->GetString("current_game_title", "");
		const char *presence = m_recordAccessor->GetString("game_presence_status", "");
		const char *avatarUrl = m_recordAccessor->GetString("avatar_url", "");
		SceInt64 level = m_recordAccessor->GetInt64("level", 0);

		paf::string onlineStr(onlineId);
		SetChildTextByString(w, 0x0320F59Fu, onlineStr);
		SetChildTextByHash(w, 0x03E4E78Du, gameTitle);
		SetChildTextByHash(w, 0x12133A03u, presence);
		char levelBuf[32];
		sce_paf_snprintf(levelBuf, sizeof(levelBuf), "%ld", static_cast<long>(level));
		SetChildTextByHash(w, 0x15182698u, levelBuf);
		SetChildTextByHash(w, 0x15532446u, "");

		if (FriendsImageCacheManager::GetInstance() != NULL &&
		    avatarUrl != NULL && avatarUrl[0] != '\0') {
			paf::intrusive_ptr<paf::cache::CacheImageInterface> img;
			paf::cache::CacheImage::Option opt;
			paf::string urlStr(avatarUrl);
			FriendsImageCacheManager::GetInstance()->CreateCache(
				urlStr, img, &opt);
		}
	}

	paf::common::JobSlots m_jobSlots;
};

class FoFFriendDBVisualizer : public FriendDBVisualizer {
public:
	FoFFriendDBVisualizer(paf::ui::Widget *parent, paf::Plugin *plugin,
			      const paf::IDParam &templateId,
			      paf::intrusive_ptr<filelist::DBRecordAccessor> accessor)
		: FriendDBVisualizer(parent, plugin, templateId, accessor)
	{
	}

	virtual ~FoFFriendDBVisualizer() {}

	virtual void OnAccessorUpdated()
	{
		if (m_recordAccessor.get() != NULL) {
			const void *npIdBlob = m_recordAccessor->GetBlob("sce_np_id", NULL);
			paf::ui::Widget *w = GetListItem();
			if (w != NULL && npIdBlob != NULL)
				(void)w->FindChild(paf::IDParam(0x2EC71343u), 0);
		}
		FriendDBVisualizer::OnAccessorUpdated();
	}
};

/* --- 5. HistoryMeDBVisualizer (0x81019980..0x8101d2f0, vtable 0x81066ebc) --- */
class HistoryMeDBVisualizer : public filelist::DBVisualizer {
public:
	static const char *TypeName() { return kVisHistoryMe; }

	HistoryMeDBVisualizer(paf::ui::Widget *parent, paf::Plugin *plugin,
			      paf::intrusive_ptr<filelist::DBRecordAccessor> accessor)
		: filelist::DBVisualizer(parent, plugin,
					 paf::IDParam(0x059EF33Fu),
					 paf::IDParam(0x5652308Eu),
					 accessor),
		  m_jobSlots()
	{
		paf::ui::Widget *w = GetListItem();
		if (w != NULL) {
			(void)w->FindChild(paf::IDParam(0x6CD7B01Du), 0);
			(void)w->FindChild(paf::IDParam(0xA81D3312u), 0);
			(void)w->FindChild(paf::IDParam(0xC13F0EC9u), 0);
			(void)w->FindChild(paf::IDParam(0xF6D9DF06u), 0);
		}
		paf::string cols = JoinColumnList(
			kHistoryColumns, sizeof(kHistoryColumns) / sizeof(kHistoryColumns[0]));
		RequestUpdate(cols);
	}

	virtual ~HistoryMeDBVisualizer() {}

	virtual bool IsInherit(const char *type) const
	{
		if (type == kVisHistoryMe)
			return true;
		return filelist::DBVisualizer::IsInherit(type);
	}

	virtual const char *GetTypeName() const { return kVisHistoryMe; }

	virtual void Stop()
	{
		CancelJobSlotsRange(m_jobSlots, 1, 5);
		filelist::DBVisualizer::Stop();
	}

	virtual void OnAccessorUpdated()
	{
		if (m_recordAccessor.get() != NULL) {
			paf::ui::Widget *w = GetListItem();
			if (w != NULL) {
				SetChildTextByHash(w, 0x6CD7B01Du,
						   m_recordAccessor->GetString("short_title_name", ""));
				SetChildTextByHash(w, 0xA81D3312u,
						   m_recordAccessor->GetString("date", ""));
			}
		}
		filelist::DBVisualizer::OnAccessorUpdated();
	}

private:
	paf::common::JobSlots m_jobSlots;
};

/* --- 6. HistoryFriendDBVisualizer (0x8101d2f0..0x81021bec, vtable 0x81066f48) --- */
class HistoryFriendDBVisualizer : public filelist::DBVisualizer {
public:
	static const char *TypeName() { return kVisHistoryFriend; }

	HistoryFriendDBVisualizer(paf::ui::Widget *parent, paf::Plugin *plugin,
				  paf::intrusive_ptr<filelist::DBRecordAccessor> accessor)
		: filelist::DBVisualizer(parent, plugin,
					 paf::IDParam(0x0EF591F2u),
					 paf::IDParam(0x54FDE143u),
					 accessor),
		  m_jobSlots()
	{
		paf::ui::Widget *w = GetListItem();
		if (w != NULL) {
			(void)w->FindChild(paf::IDParam(0x6663E8F8u), 0);
			(void)w->FindChild(paf::IDParam(0xF9D1C12Fu), 0);
		}
		paf::string cols = JoinColumnList(
			kHistoryColumns, sizeof(kHistoryColumns) / sizeof(kHistoryColumns[0]));
		RequestUpdate(cols);
	}

	virtual ~HistoryFriendDBVisualizer() {}

	virtual bool IsInherit(const char *type) const
	{
		if (type == kVisHistoryFriend)
			return true;
		return filelist::DBVisualizer::IsInherit(type);
	}

	virtual const char *GetTypeName() const { return kVisHistoryFriend; }

	virtual void Stop()
	{
		CancelJobSlotsRange(m_jobSlots, 1, 3);
		filelist::DBVisualizer::Stop();
	}

	virtual void OnAccessorUpdated()
	{
		if (m_recordAccessor.get() != NULL) {
			paf::ui::Widget *w = GetListItem();
			if (w != NULL) {
				SetChildTextByHash(w, 0x6663E8F8u,
						   m_recordAccessor->GetString("long_title_name", ""));
				SetChildTextByHash(w, 0xF9D1C12Fu,
						   m_recordAccessor->GetString("description", ""));
			}
		}
		filelist::DBVisualizer::OnAccessorUpdated();
	}

private:
	paf::common::JobSlots m_jobSlots;
};

/* --- 7. SubscribedDBVisualizer (0x81021bec..0x81024b04, vtable 0x81066fb4) --- */
class SubscribedDBVisualizer : public filelist::DBVisualizer {
public:
	static const char *TypeName() { return kVisSubscribed; }

	SubscribedDBVisualizer(paf::ui::Widget *parent, paf::Plugin *plugin,
			       paf::intrusive_ptr<filelist::DBRecordAccessor> accessor)
		: filelist::DBVisualizer(parent, plugin,
					 paf::IDParam(0x113068C8u),
					 paf::IDParam(0x09BB4CF0u),
					 accessor),
		  m_jobSlots()
	{
		paf::string cols = JoinColumnList(
			kSubscribedColumns,
			sizeof(kSubscribedColumns) / sizeof(kSubscribedColumns[0]));
		RequestUpdate(cols);
	}

	virtual ~SubscribedDBVisualizer() {}

	virtual bool IsInherit(const char *type) const
	{
		if (type == kVisSubscribed)
			return true;
		return filelist::DBVisualizer::IsInherit(type);
	}

	virtual const char *GetTypeName() const { return kVisSubscribed; }

	virtual void Stop()
	{
		CancelJobSlotsRange(m_jobSlots, 1, 4);
		filelist::DBVisualizer::Stop();
	}

	virtual void OnAccessorUpdated()
	{
		if (m_recordAccessor.get() != NULL) {
			paf::ui::Widget *w = GetListItem();
			if (w != NULL) {
				SetChildUtf8Text(w, "online_id",
						 m_recordAccessor->GetString("online_id", ""));
				SetChildUtf8Text(w, "msg_flg",
						 m_recordAccessor->GetString("msg_flg", "0"));
			}
		}
		filelist::DBVisualizer::OnAccessorUpdated();
	}

private:
	paf::common::JobSlots m_jobSlots;
};

/* --- 8. BlockedDBVisualizer (0x81027d9c..0x8102a048, vtable 0x810670dc) --- */
class BlockedDBVisualizer : public filelist::DBVisualizer {
public:
	static const char *TypeName() { return kVisBlocked; }

	BlockedDBVisualizer(paf::ui::Widget *parent, paf::Plugin *plugin,
			    paf::intrusive_ptr<filelist::DBRecordAccessor> accessor)
		: filelist::DBVisualizer(parent, plugin,
					 paf::IDParam(0x098AF1C2u),
					 paf::IDParam(0x09BB4CF0u),
					 accessor),
		  m_jobSlots()
	{
		paf::string cols = JoinColumnList(
			kBlockedColumns, sizeof(kBlockedColumns) / sizeof(kBlockedColumns[0]));
		RequestUpdate(cols);
	}

	virtual ~BlockedDBVisualizer() {}

	virtual bool IsInherit(const char *type) const
	{
		if (type == kVisBlocked)
			return true;
		return filelist::DBVisualizer::IsInherit(type);
	}

	virtual const char *GetTypeName() const { return kVisBlocked; }

	virtual void Stop()
	{
		CancelJobSlotsRange(m_jobSlots, 1, 4);
		filelist::DBVisualizer::Stop();
	}

	virtual void OnAccessorUpdated()
	{
		if (m_recordAccessor.get() != NULL) {
			paf::ui::Widget *w = GetListItem();
			if (w != NULL) {
				SetChildUtf8Text(w, "online_id",
						 m_recordAccessor->GetString("online_id", ""));
			}
		}
		filelist::DBVisualizer::OnAccessorUpdated();
	}

private:
	paf::common::JobSlots m_jobSlots;
};

} /* namespace */

/* --- FolderDBCellSource (0x810101a8..0x810101ca, vtable 0x81066c58) --- */

const char *FolderDBCellSource::TypeName() { return kVisFolderCellSource; }

FolderDBCellSource::FolderDBCellSource(
	paf::common::SharedPtr<filelist::DBVisualizerFactory> factory,
	const paf::string &sql, const paf::string &dbPath, SceInt32 openFlags)
	: filelist::DBCellSource(factory, sql, dbPath, openFlags)
{
}

FolderDBCellSource::~FolderDBCellSource() {}

bool FolderDBCellSource::IsInherit(const char *type) const
{
	if (type == kVisFolderCellSource)
		return true;
	return filelist::DBCellSource::IsInherit(type);
}

const char *FolderDBCellSource::GetTypeName() const { return kVisFolderCellSource; }

/* --- DBRowCacheIterator (0x81042b64: "DBRCDisposer", "SceDBDCNDelegator32Mutex") --- */

paf::thread::RMutex DBRowCacheIterator::s_dcnMutex("SceDBDCNDelegator32Mutex", 0);

const char *DBRowCacheIterator::TypeName() { return "db_rc_result_iterator"; }

DBRowCacheIterator::DBRowCacheIterator(paf::intrusive_ptr<filelist::DBConnectionHolder> connHolder,
				       const paf::string &sql, const paf::string &countSql,
				       SceInt32 pageSize)
	: m_connHolder(connHolder),
	  m_rowCache(NULL),
	  m_lock("ScePafFileListDBRCResultIterator", 0),
	  m_sql(sql)
{
	if (m_connHolder.get() != NULL && m_connHolder->GetConnection() != NULL) {
		dbutil::RowCacheParam param;
		param.sql = m_sql;
		param.countSql = countSql;
		param.pageSize = pageSize;
		m_rowCache = new dbutil::RowCache(m_connHolder->GetConnection(), param);
	}
}

DBRowCacheIterator::~DBRowCacheIterator()
{
	if (m_rowCache != NULL) {
		RowCacheDisposeArg *arg = new RowCacheDisposeArg();
		if (arg != NULL) {
			arg->cache = m_rowCache;
			paf::ui::filelist::Manager::PostTask(
				paf::ui::filelist::Manager::QUEUE_TYPE_FAST,
				"DBRCDisposer", DisposeResultRowCache, arg);
		} else {
			delete m_rowCache;
		}
		m_rowCache = NULL;
	}
}

bool DBRowCacheIterator::IsInherit(const char *type) const
{
	if (type == TypeName())
		return true;
	return filelist::DBResultIterator::IsInherit(type);
}

const char *DBRowCacheIterator::GetTypeName() const { return TypeName(); }

paf::intrusive_ptr<filelist::DBConnectionHolder> DBRowCacheIterator::GetConnectionHolder()
{
	return m_connHolder;
}

SceInt32 DBRowCacheIterator::GetCount()
{
	return (m_rowCache != NULL) ? m_rowCache->GetRowCount() : 0;
}

SceInt64 DBRowCacheIterator::GetID(SceInt32 index) { return static_cast<SceInt64>(index); }

SceInt32 DBRowCacheIterator::FindIndex(SceInt64 id)
{
	if (m_rowCache != NULL && id >= 0 && id < m_rowCache->GetRowCount())
		return static_cast<SceInt32>(id);
	return -1;
}

paf::common::SharedPtr<dbutil::ColumnValueList> DBRowCacheIterator::OpenRecordById(
	SceInt64 id, const paf::string &columns, void *heap)
{
	(void)columns;
	(void)heap;
	if (m_rowCache != NULL) {
		paf::common::SharedPtr<dbutil::CachedRow> row =
			m_rowCache->GetRow(static_cast<int>(id));
		if (row)
			return row->values;
	}
	return paf::common::SharedPtr<dbutil::ColumnValueList>();
}

paf::common::SharedPtr<dbutil::ColumnValueList> DBRowCacheIterator::OpenRecordByIndex(
	SceInt32 index, const paf::string &columns, void *heap)
{
	return OpenRecordById(index, columns, heap);
}

bool DBRowCacheIterator::IsChanged()
{
	s_dcnMutex.Lock();
	bool changed = (m_rowCache != NULL) ? m_rowCache->IsChanged() : false;
	s_dcnMutex.Unlock();
	return changed;
}

bool DBRowCacheIterator::IsDraggable() { return false; }

void DBRowCacheIterator::MoveItem(SceInt32 from, SceInt32 to) { (void)from; (void)to; }

void DBRowCacheIterator::Refresh(filelist::DBSyncController *controller)
{
	(void)controller;
	m_lock.Lock();
	if (m_rowCache != NULL) {
		m_rowCache->ClearChanged();
		m_rowCache->Reset();
		(void)m_rowCache->GetRowCount();
	}
	m_lock.Unlock();
}

/* --- DBRowCacheIteratorFactory (vtable 0x81067898) --- */

const char *DBRowCacheIteratorFactory::TypeName() { return "db_rc_iterator_factory"; }

DBRowCacheIteratorFactory::DBRowCacheIteratorFactory(
	paf::intrusive_ptr<filelist::DBConnectionHolder> connHolder,
	const paf::string &sql, const paf::string &countSql, SceInt32 pageSize)
	: m_connHolder(connHolder),
	  m_sql(sql),
	  m_countSql(countSql),
	  m_pageSize(pageSize)
{
}

DBRowCacheIteratorFactory::~DBRowCacheIteratorFactory() {}

bool DBRowCacheIteratorFactory::IsInherit(const char *type) const
{
	if (type == TypeName())
		return true;
	return filelist::DBIteratorFactory::IsInherit(type);
}

const char *DBRowCacheIteratorFactory::GetTypeName() const { return TypeName(); }

paf::intrusive_ptr<filelist::DBResultIterator> DBRowCacheIteratorFactory::CreateIterator()
{
	return paf::intrusive_ptr<filelist::DBResultIterator>(
		new DBRowCacheIterator(m_connHolder, m_sql, m_countSql, m_pageSize));
}

/* --- 7 Sony Visualizer Factory Implementations --- */

MeVisualizerFactory::~MeVisualizerFactory() {}

paf::intrusive_ptr<paf::ui::filelist::Visualizer> MeVisualizerFactory::CreateVisualizer(
	paf::ui::Widget *parent, SceInt32 index)
{
	(void)index;
	return paf::intrusive_ptr<paf::ui::filelist::Visualizer>(
		new MeVisualizer(parent, m_plugin));
}

paf::math::v4 MeVisualizerFactory::GetCellSize(void)
{
	return paf::math::v4(960.0f, 112.0f, 0.0f, 0.0f);
}

SubscribedFolderVisualizerFactory::~SubscribedFolderVisualizerFactory() {}

paf::intrusive_ptr<paf::ui::filelist::Visualizer> SubscribedFolderVisualizerFactory::CreateVisualizer(
	paf::ui::Widget *parent, paf::intrusive_ptr<filelist::DBRecordAccessor> accessor)
{
	paf::intrusive_ptr<paf::ui::filelist::Visualizer> vis(
		new SubscribedFolderVisualizer(parent, m_plugin, accessor));
	if (!m_notified && m_plugin != NULL) {
		m_notified = true;
		const wchar_t *msg = m_plugin->GetString(paf::IDParam(0x185AD731u));
		if (msg != NULL && msg[0] != L'\0') {
			paf::wstring heading;
			paf::wstring body(msg);
			SceCommonGuiDialog_6CE14F66(m_plugin, heading, body,
						    NULL, OnFolderNoticeDialogClosed, NULL);
		}
		paf::Plugin::PageOpenParam pop;
		pop.overwrite_draw_priority = 145;
		m_plugin->PageOpen(paf::IDParam(0xE8EBFCDAu), pop);
	}
	return vis;
}

paf::math::v4 SubscribedFolderVisualizerFactory::GetVisualSize()
{
	return paf::math::v4(960.0f, 80.0f, 0.0f, 0.0f);
}

FriendDBVisualizerFactory::~FriendDBVisualizerFactory() {}

paf::intrusive_ptr<paf::ui::filelist::Visualizer> FriendDBVisualizerFactory::CreateVisualizer(
	paf::ui::Widget *parent, paf::intrusive_ptr<filelist::DBRecordAccessor> accessor)
{
	if (m_mode == 2) {
		return paf::intrusive_ptr<paf::ui::filelist::Visualizer>(
			new FoFFriendDBVisualizer(parent, m_plugin,
						  paf::IDParam(0xA4C4C6D6u), accessor));
	}
	return paf::intrusive_ptr<paf::ui::filelist::Visualizer>(
		new FriendDBVisualizer(parent, m_plugin,
				       paf::IDParam(0x098AF1C2u), accessor));
}

paf::math::v4 FriendDBVisualizerFactory::GetVisualSize()
{
	return paf::math::v4(960.0f, 112.0f, 0.0f, 0.0f);
}

HistoryMeDBVisualizerFactory::~HistoryMeDBVisualizerFactory() {}

paf::intrusive_ptr<paf::ui::filelist::Visualizer> HistoryMeDBVisualizerFactory::CreateVisualizer(
	paf::ui::Widget *parent, paf::intrusive_ptr<filelist::DBRecordAccessor> accessor)
{
	return paf::intrusive_ptr<paf::ui::filelist::Visualizer>(
		new HistoryMeDBVisualizer(parent, m_plugin, accessor));
}

paf::math::v4 HistoryMeDBVisualizerFactory::GetVisualSize()
{
	return paf::math::v4(960.0f, 112.0f, 0.0f, 0.0f);
}

HistoryFriendDBVisualizerFactory::~HistoryFriendDBVisualizerFactory() {}

paf::intrusive_ptr<paf::ui::filelist::Visualizer> HistoryFriendDBVisualizerFactory::CreateVisualizer(
	paf::ui::Widget *parent, paf::intrusive_ptr<filelist::DBRecordAccessor> accessor)
{
	return paf::intrusive_ptr<paf::ui::filelist::Visualizer>(
		new HistoryFriendDBVisualizer(parent, m_plugin, accessor));
}

paf::math::v4 HistoryFriendDBVisualizerFactory::GetVisualSize()
{
	return paf::math::v4(960.0f, 112.0f, 0.0f, 0.0f);
}

SubscribedDBVisualizerFactory::~SubscribedDBVisualizerFactory() {}

paf::intrusive_ptr<paf::ui::filelist::Visualizer> SubscribedDBVisualizerFactory::CreateVisualizer(
	paf::ui::Widget *parent, paf::intrusive_ptr<filelist::DBRecordAccessor> accessor)
{
	return paf::intrusive_ptr<paf::ui::filelist::Visualizer>(
		new SubscribedDBVisualizer(parent, m_plugin, accessor));
}

paf::math::v4 SubscribedDBVisualizerFactory::GetVisualSize()
{
	return paf::math::v4(960.0f, 112.0f, 0.0f, 0.0f);
}

BlockedDBVisualizerFactory::~BlockedDBVisualizerFactory() {}

paf::intrusive_ptr<paf::ui::filelist::Visualizer> BlockedDBVisualizerFactory::CreateVisualizer(
	paf::ui::Widget *parent, paf::intrusive_ptr<filelist::DBRecordAccessor> accessor)
{
	return paf::intrusive_ptr<paf::ui::filelist::Visualizer>(
		new BlockedDBVisualizer(parent, m_plugin, accessor));
}

paf::math::v4 BlockedDBVisualizerFactory::GetVisualSize()
{
	return paf::math::v4(960.0f, 112.0f, 0.0f, 0.0f);
}

} /* namespace fl_dlg */
