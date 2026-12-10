/*
 * SceFriendListDialogPlugin (vs0:sys/external/libcdlg_friendlist.suprx):
 * ContactsListPageBase & async image/icon load jobs (0x81024b04..0x81027d88).
 */
#include <common/transition.h>
#include "fl_icon_job.h"

namespace fl_dlg {

namespace {

static const SceUInt32 kWidgetEmptyTemplate  = 0x5437D393u;
static const SceUInt32 kWidgetEmptyText      = 0xE14084F3u;
static const SceUInt32 kWidgetBackBtn        = 0x552BB58Au;
static const SceInt32  kTimerTransitionDone  = 0x01000001;
static const SceUInt32 kInputLockAll         = 127u;

static inline __attribute__((always_inline)) void SetWidgetText(
	paf::ui::Widget *widget, const paf::wstring &text)
{
	if (widget != NULL)
		static_cast<paf::ui::Text *>(widget)->SetString(text);
}

static paf::string FormatInt64Decimal(SceInt64 value)
{
	char buf[64];
	sce_paf_snprintf(buf, sizeof(buf), "%lld", static_cast<long long>(value));
	return paf::string(buf);
}

static inline paf::ui::Widget *FindChildByHash(paf::ui::Widget *root, SceUInt32 hash)
{
	if (root == NULL)
		return NULL;
	paf::IDParam id(paf::s_empty_name, hash);
	return root->FindChild(id, 0);
}

} /* namespace */

/* --- ContactsListPageBase (0x81024b04..0x81026acc, vtable 0x81067018) --- */

/* 0x81024b04 */
ContactsListPageBase::ContactsListPageBase(paf::Plugin *plugin, paf::ui::Widget *parent,
					   SceInt32 listKind)
	: m_plugin(plugin),
	  m_parentWidget(parent),
	  m_fileList(NULL),
	  m_emptyText(),
	  m_listKind(listKind)
{
	sce_paf_memset(&m_npId, 0, sizeof(m_npId));
}

/* 0x81049d48 / 0x81049d78 */
ContactsListPageBase::~ContactsListPageBase()
{
}

/* 0x81024b3c */
void ContactsListPageBase::BuildSqlQuery(SceInt32 listKind, SceInt32 selectMode,
					 paf::string *outSql, const char *extraWhere)
{
	if (outSql == NULL)
		return;

	if (selectMode == 0)
		*outSql = "SELECT * FROM ";
	else if (selectMode == 1)
		*outSql = "SELECT ROWID FROM ";
	else if (selectMode == 2)
		*outSql = "SELECT count(*) FROM ";

	switch (listKind) {
	case 2:
		*outSql += "( SELECT * FROM ";
		*outSql += "tbl_game_psn_players";
		*outSql += " LEFT OUTER JOIN ";
		*outSql += "tbl_temp_psn_presence";
		*outSql += " ON ";
		*outSql += "tbl_game_psn_players";
		*outSql += ".";
		*outSql += "online_id";
		*outSql += " == ";
		*outSql += "tbl_temp_psn_presence";
		*outSql += ".";
		*outSql += "online_id";
		*outSql += " LEFT OUTER JOIN ";
		*outSql += "tbl_temp_psn_trophy_data";
		*outSql += " ON ";
		*outSql += "tbl_game_psn_players";
		*outSql += ".";
		*outSql += "online_id";
		*outSql += " == ";
		*outSql += "tbl_temp_psn_trophy_data";
		*outSql += ".";
		*outSql += "online_id";
		*outSql += " LEFT OUTER JOIN ";
		*outSql += "tbl_temp_psn_presence_detail";
		*outSql += " ON ";
		*outSql += "tbl_game_psn_players";
		*outSql += ".";
		*outSql += "online_id";
		*outSql += " == ";
		*outSql += "tbl_temp_psn_presence_detail";
		*outSql += ".";
		*outSql += "online_id";
		*outSql += " )";
		*outSql += " WHERE ";
		*outSql += "player_type";
		*outSql += " == ";
		outSql->append(FormatInt64Decimal(2));
		*outSql += " OR ";
		*outSql += "player_type";
		*outSql += " == ";
		outSql->append(FormatInt64Decimal(4));
		*outSql += " AND ";
		*outSql += "online_status";
		*outSql += " <> ";
		outSql->append(FormatInt64Decimal(-2));
		*outSql += " ORDER BY ";
		*outSql += "player_type";
		*outSql += " DESC, ";
		*outSql += "online_status";
		*outSql += " DESC, ";
		*outSql += "lower(";
		*outSql += "online_id";
		*outSql += ")";
		break;
	case 3:
		*outSql += "tbl_game_psn_players";
		*outSql += " WHERE ";
		*outSql += "player_type";
		*outSql += " == ";
		outSql->append(FormatInt64Decimal(3));
		*outSql += " ORDER BY (";
		*outSql += "friend_req_received_date";
		*outSql += " ) DESC";
		break;
	case 4:
		*outSql += "tbl_game_psn_players";
		*outSql += " WHERE ";
		*outSql += "player_type";
		*outSql += " == ";
		outSql->append(FormatInt64Decimal(5));
		*outSql += " ORDER BY lower(";
		*outSql += "online_id";
		*outSql += ")";
		break;
	case 5:
		*outSql += "( SELECT * FROM ";
		*outSql += "tbl_game_psn_players";
		*outSql += " LEFT OUTER JOIN ";
		*outSql += "tbl_temp_psn_presence";
		*outSql += " ON ";
		*outSql += "tbl_game_psn_players";
		*outSql += ".";
		*outSql += "online_id";
		*outSql += " == ";
		*outSql += "tbl_temp_psn_presence";
		*outSql += ".";
		*outSql += "online_id";
		*outSql += " LEFT OUTER JOIN ";
		*outSql += "tbl_temp_psn_trophy_data";
		*outSql += " ON ";
		*outSql += "tbl_game_psn_players";
		*outSql += ".";
		*outSql += "online_id";
		*outSql += " == ";
		*outSql += "tbl_temp_psn_trophy_data";
		*outSql += ".";
		*outSql += "online_id";
		*outSql += " LEFT OUTER JOIN ";
		*outSql += "tbl_temp_psn_presence_detail";
		*outSql += " ON ";
		*outSql += "tbl_game_psn_players";
		*outSql += ".";
		*outSql += "online_id";
		*outSql += " == ";
		*outSql += "tbl_temp_psn_presence_detail";
		*outSql += ".";
		*outSql += "online_id";
		*outSql += " )";
		*outSql += " WHERE ";
		*outSql += "player_type";
		*outSql += " == ";
		outSql->append(FormatInt64Decimal(4));
		*outSql += " AND ";
		*outSql += "online_status";
		*outSql += " <> ";
		outSql->append(FormatInt64Decimal(-2));
		if (extraWhere != NULL)
			*outSql += extraWhere;
		*outSql += " ORDER BY ";
		*outSql += "sort_index";
		*outSql += " DESC, ";
		*outSql += "lower(";
		*outSql += "online_id";
		*outSql += ")";
		break;
	case 6:
	case 7:
		*outSql += "tbl_game_online_play_session_log";
		*outSql += " LEFT OUTER JOIN ";
		*outSql += "tbl_game_psn_players";
		*outSql += " ON ";
		*outSql += "tbl_game_psn_players";
		*outSql += ".";
		*outSql += "online_id";
		*outSql += " == ";
		*outSql += "tbl_game_online_play_session_log";
		*outSql += ".";
		*outSql += "tbl_game_psn_players_online_id";
		*outSql += " LEFT OUTER JOIN ";
		*outSql += "tbl_temp_psn_other_friends_data";
		*outSql += " ON ";
		*outSql += "tbl_temp_psn_other_friends_data";
		*outSql += ".";
		*outSql += "otherfriend_online_id";
		*outSql += " == ";
		*outSql += "tbl_game_online_play_session_log";
		*outSql += ".";
		*outSql += "tbl_game_psn_players_online_id";
		*outSql += " ORDER BY (";
		*outSql += "date";
		*outSql += " ) DESC";
		break;
	case 8:
		*outSql += "tbl_game_online_play_session_log";
		*outSql += " WHERE ";
		*outSql += "tbl_game_online_play_session_log";
		*outSql += ".";
		*outSql += "tbl_game_psn_players_online_id";
		*outSql += " == \"";
		*outSql += m_npId.handle.data;
		*outSql += "\"";
		*outSql += " ORDER BY (";
		*outSql += "date";
		*outSql += " ) DESC";
		break;
	case 9:
		*outSql += "( SELECT * FROM ";
		*outSql += "tbl_game_psn_players";
		*outSql += " LEFT OUTER JOIN ";
		*outSql += "tbl_temp_psn_presence";
		*outSql += " ON ";
		*outSql += "tbl_game_psn_players";
		*outSql += ".";
		*outSql += "online_id";
		*outSql += " == ";
		*outSql += "tbl_temp_psn_presence";
		*outSql += ".";
		*outSql += "online_id";
		*outSql += " LEFT OUTER JOIN ";
		*outSql += "tbl_temp_psn_trophy_data";
		*outSql += " ON ";
		*outSql += "tbl_game_psn_players";
		*outSql += ".";
		*outSql += "online_id";
		*outSql += " == ";
		*outSql += "tbl_temp_psn_trophy_data";
		*outSql += ".";
		*outSql += "online_id";
		*outSql += " LEFT OUTER JOIN ";
		*outSql += "tbl_temp_psn_presence_detail";
		*outSql += " ON ";
		*outSql += "tbl_game_psn_players";
		*outSql += ".";
		*outSql += "online_id";
		*outSql += " == ";
		*outSql += "tbl_temp_psn_presence_detail";
		*outSql += ".";
		*outSql += "online_id";
		*outSql += " )";
		*outSql += " WHERE ";
		*outSql += "player_type";
		*outSql += " == ";
		outSql->append(FormatInt64Decimal(4));
		*outSql += " ORDER BY lower(";
		*outSql += "online_id";
		*outSql += ")";
		break;
	default:
		break;
	}
}

/* 0x8102637c */
void ContactsListPageBase::SetNpId(const SceNpId *npId)
{
	if (npId != NULL)
		sce_paf_memcpy(&m_npId, npId, sizeof(m_npId));
}

/* 0x8102638a */
void ContactsListPageBase::Show()
{
	if (m_fileList != NULL)
		m_fileList->Show(0xff, NULL, NULL, 0.0f);
}

/* 0x810263ce */
void ContactsListPageBase::Hide()
{
	if (m_fileList != NULL)
		m_fileList->Hide(0xff, NULL, NULL, 0.0f);
}

/* 0x81026416 */
void ContactsListPageBase::PlayTransitionAnim(SceInt32 transitionType,
					      paf::ui::Widget *prevWidget,
					      paf::ui::Widget *nextWidget,
					      paf::ui::Widget *extraWidget,
					      paf::ui::HandlerCB cb, void *userdata)
{
	float duration = 0.0f;
	switch (transitionType) {
	case 0:
		if (prevWidget != NULL) {
			duration = ScePafCommon_6CF3A3C8(
				0.0f, prevWidget,
				static_cast<paf::common::transition::Type>(6), true, false);
		}
		if (nextWidget != NULL) {
			duration = ScePafCommon_6CF3A3C8(
				0.0f, nextWidget,
				static_cast<paf::common::transition::Type>(22), true, false);
		}
		break;
	case 1:
		if (prevWidget != NULL) {
			duration = ScePafCommon_6CF3A3C8(
				0.0f, prevWidget,
				static_cast<paf::common::transition::Type>(6), true, false);
		}
		if (nextWidget != NULL) {
			duration = ScePafCommon_B48C9BDC(
				0.0f, nextWidget,
				static_cast<paf::common::transition::Type>(25), false, false);
		}
		break;
	case 2:
		if (prevWidget != NULL) {
			duration = ScePafCommon_B48C9BDC(
				0.0f, prevWidget,
				static_cast<paf::common::transition::Type>(6), true, false);
		}
		if (nextWidget != NULL) {
			duration = ScePafCommon_6CF3A3C8(
				0.0f, nextWidget,
				static_cast<paf::common::transition::Type>(25), true, false);
		}
		AppNotifyTransitionSound(kEvDecide, 0, 0);
		break;
	case 3:
		if (prevWidget != NULL) {
			duration = ScePafCommon_B48C9BDC(
				0.0f, prevWidget,
				static_cast<paf::common::transition::Type>(6), true, false);
		}
		if (nextWidget != NULL) {
			duration = ScePafCommon_B48C9BDC(
				0.0f, nextWidget,
				static_cast<paf::common::transition::Type>(22), false, false);
		}
		AppNotifyTransitionSound(kEvDecide, 0, 0);
		break;
	case 4:
		if (extraWidget != NULL) {
			duration = ScePafCommon_B48C9BDC(
				0.0f, extraWidget,
				static_cast<paf::common::transition::Type>(15), false, false);
		}
		if (prevWidget != NULL) {
			duration = ScePafCommon_B48C9BDC(
				0.0f, prevWidget,
				static_cast<paf::common::transition::Type>(15), false, false);
		}
		if (nextWidget != NULL) {
			duration = ScePafCommon_B48C9BDC(
				0.0f, nextWidget,
				static_cast<paf::common::transition::Type>(15), false, false);
		}
		AppNotifyTransitionSound(kEvDecide, 0, 0);
		break;
	default:
		break;
	}

	if (nextWidget != NULL && cb != NULL)
		nextWidget->SetTimeoutEvent(kTimerTransitionDone, duration, cb, userdata);

	ScePafMisc_CAABF0B0(kInputLockAll, duration);
}

/* 0x810265a8 */
void ContactsListPageBase::ShowEmptyNotice(bool hasItems)
{
	if (m_plugin == NULL || m_fileList == NULL)
		return;
	paf::ui::Widget *emptyText = FindChildByHash(m_fileList, kWidgetEmptyText);
	if (hasItems) {
		if (emptyText != NULL)
			emptyText->Hide(0xff, NULL, NULL, 0.0f);
		return;
	}
	if (emptyText == NULL) {
		paf::Plugin::TemplateOpenParam top;
		m_plugin->TemplateOpen(
			m_fileList,
			paf::IDParam(paf::s_empty_name, kWidgetEmptyTemplate), top);
		emptyText = FindChildByHash(m_fileList, kWidgetEmptyText);
	}
	if (emptyText != NULL) {
		SetWidgetText(emptyText, m_emptyText);
		emptyText->Show(0xff, NULL, NULL, 0.0f);
	}
}

/* 0x810267b2 */
void ContactsListPageBase::UpdateEmptyState(SceInt32 segment)
{
	if (m_plugin == NULL || m_fileList == NULL)
		return;
	bool hasItems = (m_fileList->GetCellNum(segment) != 0);
	if (!hasItems && m_parentWidget != NULL && m_parentWidget->m_parent != NULL) {
		paf::ui::Widget *backBtn =
			FindChildByHash(m_parentWidget->m_parent, kWidgetBackBtn);
		if (backBtn != NULL) {
			backBtn->SetFocus(static_cast<paf::ui::Widget::SetFocusInfo *>(NULL));
			backBtn->SetFocusDirectionWidget(2, backBtn);
			backBtn->SetFocusDirectionWidget(3, backBtn);
			backBtn->SetFocusDirectionWidget(0, backBtn);
			backBtn->SetFocusDirectionWidget(1, backBtn);
		}
	}
	ShowEmptyNotice(hasItems);
	paf::ui::Widget *emptyText = FindChildByHash(m_fileList, kWidgetEmptyText);
	if (emptyText != NULL) {
		emptyText->SetSize(paf::math::v4(700.0f, 32.0f, 0.0f, 0.0f),
				   NULL, 0x10004, 0, 0.0f, NULL, NULL);
		emptyText->SetPos(paf::math::v4(0.0f, 55.0f, 0.0f, 0.0f),
				  NULL, 0x10000, 0, 0.0f, NULL, NULL);
	}
}

/* 0x810269a0 (uncovered EXIDX gap!) */
void ContactsListPageBase::UpdateEmptyStateRange(SceInt32 seg1, SceInt32 seg2)
{
	if (m_plugin == NULL || m_fileList == NULL)
		return;
	SceInt32 seg1Count = m_fileList->GetCellNum(seg1);
	SceInt32 seg2Count = m_fileList->GetCellNum(seg2);
	ShowEmptyNotice(seg1Count != 0 || seg2Count != 0);
	paf::ui::Widget *emptyText = FindChildByHash(m_fileList, kWidgetEmptyText);
	if (emptyText != NULL) {
		emptyText->SetSize(paf::math::v4(660.0f, 280.0f, 0.0f, 0.0f),
				   NULL, 0x10004, 0, 0.0f, NULL, NULL);
		emptyText->SetPos(paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f),
				  NULL, 0x10000, 0, 0.0f, NULL, NULL);
	}
}

/* --- Async image & icon load jobs (0x81027440..0x81027d16) --- */

/* 0x81027440 */
__attribute__((noinline)) JobImageLoad::JobImageLoad(const char *url)
	: paf::common::SlotJobItem("JobImageLoad", NULL),
	  m_url(),
	  m_surface(),
	  m_file(),
	  m_hasResize(false),
	  m_resizeW(0),
	  m_resizeH(0)
{
	if (url != NULL)
		m_url = url;
}

/* 0x810274dc / 0x81027546 */
JobImageLoad::~JobImageLoad() {}

/* 0x81027536 */
void JobImageLoad::Cancel()
{
	if (m_file)
		m_file->Abort();
	paf::job::JobItem::Cancel();
}

/* 0x810278cc */
bool JobImageLoad::CancelCheckCallback(void *userdata)
{
	JobImageLoad *job = static_cast<JobImageLoad *>(userdata);
	return (job != NULL) ? job->IsCanceled() : false;
}

/* 0x81027556 */
__attribute__((noinline)) paf::intrusive_ptr<paf::graph::Surface> JobImageLoad::LoadSurface(
	const char *url, paf::graph::SurfacePool *pool)
{
	if (IsCanceled())
		return paf::intrusive_ptr<paf::graph::Surface>();

	paf::string path(url != NULL ? url : "");
	SceInt32 openErr = 0;
	paf::common::SharedPtr<paf::File> fp = OpenCachedHttpFile(path.c_str(), &openErr);
	if (!fp)
		return paf::intrusive_ptr<paf::graph::Surface>();

	m_file = fp;
	paf::graph::Surface::LoadOption opt;
	if (m_hasResize) {
		opt.resize_type = paf::image::ImageResizeType_NearestNeighbor;
		opt.scale.w = m_resizeW;
		opt.scale.h = m_resizeH;
	}
	opt.cancel = CancelCheckCallback;
	opt.cancel_userdata = this;

	paf::graph::SurfacePool *targetPool =
		(pool != NULL) ? pool : paf::gutil::GetDefaultSurfacePool();
	paf::intrusive_ptr<paf::graph::Surface> surf =
		paf::graph::Surface::Load(targetPool, fp, &opt);

	if (m_file) {
		m_file->Close();
		m_file.reset();
	}
	return surf;
}

/* 0x8102785e */
__attribute__((noinline)) int32_t JobImageLoad::Run()
{
	if (!m_url.empty()) {
		paf::Plugin *plugin = paf::Plugin::Find(kContactsListPluginName);
		if (plugin != NULL) {
			m_surface = LoadSurface(m_url.c_str(), plugin->m_surface_pool);
		}
	}
	return 0;
}


/* 0x810278de */
__attribute__((noinline)) JobCacheImageLoad::JobCacheImageLoad(const char *url)
	: paf::common::SlotJobItem("JobCacheImageLoad", NULL),
	  m_url(),
	  m_cacheImage(),
	  m_hasResize(false),
	  m_resizeW(0),
	  m_resizeH(0)
{
	if (url != NULL)
		m_url = url;
}

/* 0x81027996 / 0x810279f6 */
JobCacheImageLoad::~JobCacheImageLoad() {}

/* 0x81027a06 */
void JobCacheImageLoad::Cancel()
{
	FriendsImageCacheManager *mgr = FriendsImageCacheManager::GetInstance();
	if (mgr != NULL && !m_url.empty())
		mgr->CancelCache(m_url);
	paf::job::JobItem::Cancel();
}

/* 0x81027a5a */
int32_t JobCacheImageLoad::Run()
{
	if (!m_url.empty() && !IsCanceled()) {
		FriendsImageCacheManager *mgr = FriendsImageCacheManager::GetInstance();
		if (mgr != NULL) {
			paf::cache::CacheImage::Option opt;
			if (m_hasResize) {
				opt.resize_type =
					paf::image::ImageResizeType_NearestNeighbor;
				opt.scale.w = m_resizeW;
				opt.scale.h = m_resizeH;
			}
			mgr->CreateCache(m_url, m_cacheImage, &opt);
		}
	}
	return 0;
}


/* 0x81027b48 */
__attribute__((noinline)) JobGetIconInfo::JobGetIconInfo(const char *titleId)
	: paf::common::SlotJobItem("JobGetIconInfo", NULL),
	  m_titleId(),
	  m_iconInfo()
{
	if (titleId != NULL)
		m_titleId = titleId;
	LsdbIcon *rawIcon = new LsdbIcon();
	m_iconInfo.reset(rawIcon);
	if (rawIcon != NULL)
		sce_paf_memset(rawIcon, 0, sizeof(LsdbIcon));
}

/* 0x81027c26 / 0x81027cb6 */
JobGetIconInfo::~JobGetIconInfo() {}

/* 0x81027cc6 */
void JobGetIconInfo::Cancel()
{
	paf::job::JobItem::Cancel();
}

/* 0x81027cce */
int32_t JobGetIconInfo::Run()
{
	SceInt32 ret = 0;
	if (!m_titleId.empty()) {
		AppInfoSClientG *client = new AppInfoSClientG();
		if (client != NULL) {
			ret = client->Initialize();
			if (ret >= 0)
				ret = client->FindTitleIcon(&m_titleId, &m_iconInfo, false);
			delete client;
		}
	}
	return ret;
}

} /* namespace fl_dlg */
