/*
 * SceFriendListDialogPlugin (vs0:sys/external/libcdlg_friendlist.suprx):
 * Real Sony ContactsListController (0x81004620..0x81006570),
 * 11 contacts_list_plugin page initializers & UI callbacks (0x81006570..0x8100b3f0),
 * ContactsPageStack (0x8100b436..0x8100bcec),
 * ContactsListPageBase & SQL builder (0x81024b04..0x81026acc),
 * 5 concrete list page controllers (FriendListPage, HistoryMeListPage,
 * HistoryPlayerListPage, SubscribedListPage, BlockedListPage),
 * and 4 async SlotJobItem subclasses (0x8100bcec..0x810101a8, 0x81026acc..0x81027440).
 */
#include <stddef.h>
#include <scetypes.h>
#include <std/stdio.h>
#include <std/string.h>
#include <job/job.h>
#include <common/transition.h>
#include <widget/w_list_view.h>
#include <widget/w_file_list.h>
#include <widget/w_button.h>
#include <widget/w_corner_button.h>
#include <widget/w_text.h>
#include <widget/w_plane.h>
#include <popup_list_view.h>
#include "../companion_dialog/src/furl_stack.h"
#include <appinfo_sclient_g.h>
#include <np/impsutility/np_imps_utility.h>
#include "fl_common.h"

extern "C" int sceAppMgrLaunchAppByName(SceUInt32 flags, const char *name, const char *param);

namespace fl_dlg {

ContactsListController *ContactsListController::s_instance = NULL;
bool ContactsListController::s_listActive = false;
ContactsPageStack *ContactsPageStack::s_instance = NULL;

namespace {

static const char kFriendListPageName[]        = "friendlist_name";
static const char kHistoryMeListPageName[]     = "historylist_me_name";
static const char kHistoryPlayerListPageName[] = "historylist_player_name";
static const char kSubscribedListPageName[]    = "subscribedlist_name";
static const char kBlockedListPageName[]       = "blockedlist_name";
static const char kFileListWidgetName[]        = "file_list";

/* Page resource hashes */
static const SceUInt32 kPageSignIn           = 0x1698F452u;
static const SceUInt32 kPageFriendList       = 0x2A5D2E66u;
static const SceUInt32 kPageSubscribed       = 0xE8EBFCDAu;
static const SceUInt32 kPageBlocked          = 0x6F340A98u;
static const SceUInt32 kPageHistoryMe        = 0x44A409E5u;
static const SceUInt32 kPageHistoryPlayer    = 0x5EA7AF6Cu;
static const SceUInt32 kPageHistoryPlayerSub = 0x1C6A89C2u;
static const SceUInt32 kPageSelectSingle     = 0x0BCF3740u;
static const SceUInt32 kPageSelectMulti      = 0x0A77C9CBu;
static const SceUInt32 kPageFoFMe            = 0x7DE3984Du;
static const SceUInt32 kPagePrivacy          = 0x911642AEu;

/* Widget / template / string resource hashes */
static const SceUInt32 kWidgetBusyTemplate   = 0xC621E2FBu;
static const SceUInt32 kWidgetBusyRoot       = 0xA1DB1877u;
static const SceUInt32 kWidgetEmptyTemplate  = 0x5437D393u;
static const SceUInt32 kWidgetEmptyText      = 0xE14084F3u;
static const SceUInt32 kWidgetListArea       = 0x354B4A2Eu;
static const SceUInt32 kWidgetBackBtn        = 0x552BB58Au;
static const SceUInt32 kWidgetOptionBtn      = 0x2F5F530Au;
static const SceUInt32 kWidgetHeaderTitle    = 0x19A6B080u;
static const SceUInt32 kWidgetGlowBtn        = 0x6262CE94u;
static const SceUInt32 kWidgetPrivacyLabel   = 0x26CA33EBu;
static const SceUInt32 kWidgetPrivacyValue   = 0x0A85D53Bu;
static const SceUInt32 kWidgetCancelFocus    = 0x1734486Cu;
static const SceUInt32 kWidgetHistoryOptBtn  = 0x88642D8Fu;
static const SceUInt32 kWidgetHistoryBack    = 0xC0F518CBu;
static const SceUInt32 kWidgetPlayerListBox  = 0x1DCB5CB5u;
static const SceUInt32 kWidgetPlayerBack     = 0xA2DE7385u;
static const SceUInt32 kWidgetSubBanner      = 0xB8A940A6u;
static const SceUInt32 kWidgetSignInBtn      = 0x9A8908A2u;
static const SceUInt32 kWidgetCloseBtn       = 0x22EE5ADFu;
static const SceUInt32 kWidgetSelectCancel   = 0x76CF4F6Au;
static const SceUInt32 kWidgetSelectOk       = 0x55754A8Au;
static const SceUInt32 kWidgetSelectCount    = 0xF87E043Eu;

static const SceUInt32 kStrPrivacyTitle      = 0xEA8CF14Cu;
static const SceUInt32 kStrPrivacyHeading    = 0x10B08B96u;
static const SceUInt32 kStrPrivacyAll        = 0xF040449Eu;
static const SceUInt32 kStrPrivacyFoF        = 0x48E362B4u;
static const SceUInt32 kStrPrivacyFriends    = 0x73F2AF03u;
static const SceUInt32 kStrPrivacyNone       = 0xAEE0B551u;
static const SceUInt32 kStrPrivacyUnknown    = 0xAF471967u;
static const SceUInt32 kStrEmptyFriends      = 0xB43A8290u;
static const SceUInt32 kStrEmptySelect       = 0x3BDAB4D6u;
static const SceUInt32 kStrEmptyHistory      = 0x3D12ADF2u;
static const SceUInt32 kStrEmptyHistoryAll   = 0x75F6D671u;
static const SceUInt32 kStrEmptyBlocked      = 0x53269E99u;
static const SceUInt32 kStrClearHistoryAsk   = 0x136B241Du;
static const SceUInt32 kStrClearHistoryWait  = 0x632B6733u;

static const SceUInt32 kEvDecide             = 0x10000008u;
static const SceInt32  kTimerTransitionDone  = 0x01000001;
static const SceUInt32 kInputLockAll         = 127u;

static const SceInt32 kCommonGuiDialogConfirm = 2;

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

static inline paf::wstring GetPluginWString(paf::Plugin *plugin, SceUInt32 hash)
{
	paf::IDParam id(paf::s_empty_name, hash);
	const wchar_t *str = plugin->GetString(id);
	return paf::wstring(str != NULL ? str : L"");
}

static inline __attribute__((always_inline)) void ConfigureStandardPopup(
	PopupListViewConfig &cfg, paf::Plugin *plugin, paf::ui::Widget *anchor)
{
	cfg.style = 3;
	cfg.plugin = plugin;
	cfg.position = paf::math::v4(-90.0f, 90.0f, 0.0f, 0.0f);
	cfg.minSize = paf::math::v4(200.0f, 60.0f, 0.0f, 0.0f);
	cfg.maxSize = paf::math::v4(680.0f, 500.0f, 0.0f, 0.0f);
	cfg.leftPad = 20.0f;
	cfg.rightPad = 20.0f;
	cfg.anchorWidget = anchor;
	cfg.anchorRadius = 60.0f;
	cfg.topLimit = 240.0f;
	cfg.bottomLimit = -240.0f;
	cfg.leftLimit = -480.0f;
	cfg.rightLimit = 480.0f;
}

static inline __attribute__((always_inline)) void SetWidgetText(
	paf::ui::Widget *widget, const paf::wstring &text)
{
	if (widget != NULL)
		static_cast<paf::ui::Text *>(widget)->SetString(text);
}

/* --- SlotJobItem 1: JobCheckNewSubscribed (0x8100f5f4..0x8100f6cc, vtable 0x81066c14) --- */
class JobCheckNewSubscribed : public paf::common::SlotJobItem {
public:
	__attribute__((noinline)) explicit JobCheckNewSubscribed(bool *outHasNew)
		: paf::common::SlotJobItem("JobCheckNewSubscribed", NULL),
		  m_outHasNew(outHasNew)
	{
	}

	virtual ~JobCheckNewSubscribed() {}

	/* 0x8100f658 */
	virtual void Cancel()
	{
		paf::job::JobItem::Cancel();
	}

	/* 0x8100f660 */
	virtual int32_t Run()
	{
		paf::rtc::Tick lastTick = 0;
		paf::rtc::Tick latestTick = 0;
		AppGetLastSubscribedTick(&lastTick);
		if (m_outHasNew != NULL)
			*m_outHasNew = false;

		if (GetStorage() != NULL &&
		    GetStorage()->GetLatestFriendReqDate(&latestTick) >= 0 &&
		    latestTick != 0 && latestTick > lastTick) {
			if (m_outHasNew != NULL)
				*m_outHasNew = true;
		}
		return 0;
	}

private:
	bool *m_outHasNew;
};

/* --- SlotJobItem 2: JobSetFriendPresence (0x81048bc4, vtable 0x81066b20) --- */
class JobSetFriendPresence : public paf::common::SlotJobItem {
public:
	JobSetFriendPresence()
		: paf::common::SlotJobItem("JobSetFriendPresence", NULL),
		  m_friendCount(0)
	{
	}

	virtual ~JobSetFriendPresence() {}

	/* 0x81048e58 */
	virtual int32_t Run()
	{
		paf::vector<FriendPresenceEntry> entries;
		SceInt32 ret = GetStorage()->GetFriendPresenceList(&entries);
		if (ret < 0)
			return ret;
		m_friendCount = entries.size();
		if (m_friendCount == 0)
			return 0;
		for (SceUInt32 i = 0; i < entries.size(); ++i) {
			int presence = 0;
			sceNpImpsUtilityGetFriendPrivacyLevel(&entries[i].npId, &presence);
			entries[i].presence = presence;
		}
		return GetStorage()->UpdateFriendPresenceList(entries);
	}

private:
	SceUInt32 m_friendCount;
};

/* --- SlotJobItem 3: JobGetFriendPrivacyLevel (0x81048d04, vtable 0x81066b40) --- */
class JobGetFriendPrivacyLevel : public paf::common::SlotJobItem {
public:
	JobGetFriendPrivacyLevel()
		: paf::common::SlotJobItem("JobGetFriendPrivacyLevel", NULL),
		  m_ctxId(-1),
		  m_privacyLevel(-1),
		  m_privacyLock("SceFriendGetActivityPrivacyLevelMutex", 0)
	{
	}

	virtual ~JobGetFriendPrivacyLevel() {}

	virtual void Cancel()
	{
		m_privacyLock.Lock();
		if (m_ctxId >= 0)
			SceNpFriendPrivacyLevel_75AD3F62(m_ctxId);
		m_privacyLock.Unlock();
		paf::job::JobItem::Cancel();
	}

	virtual int32_t Run()
	{
		m_privacyLock.Lock();
		SceInt32 ret = SceNpFriendPrivacyLevel_9AB5E611(NULL);
		if (ret >= 0) {
			int ctxId = -1;
			ret = SceNpFriendPrivacyLevel_553802EA(&ctxId);
			if (ret >= 0) {
				m_ctxId = ctxId;
				int level = 0;
				ret = SceNpFriendPrivacyLevel_0FCF5624(ctxId, &level);
				if (ret >= 0)
					m_privacyLevel = level;
				SceNpFriendPrivacyLevel_0DBE63D7(ctxId);
				m_ctxId = -1;
			}
			SceNpFriendPrivacyLevel_4FCC8C4F();
		}
		m_privacyLock.Unlock();
		return ret;
	}

	SceInt32 GetPrivacyLevel() const { return m_privacyLevel; }

private:
	int m_ctxId;
	SceInt32 m_privacyLevel;
	paf::thread::Mutex m_privacyLock;
};

/* --- SlotJobItem 4: JobClearHistory (0x810492d0..0x81049318, vtable 0x81066b88) --- */
class JobClearHistory : public paf::common::SlotJobItem {
public:
	JobClearHistory()
		: paf::common::SlotJobItem("JobClearHistory", NULL)
	{
	}

	virtual ~JobClearHistory() {}

	virtual int32_t Run()
	{
		return sceNpImpsUtilityClearOnlinePlayHistory();
	}
};

/* --- Concrete List Page 1: FriendListPage (96B, 0x8100bcec..0x8100d972) --- */
class FriendListPage : public ContactsListPageBase {
public:
	/* 0x8100bcec */
	__attribute__((noinline)) FriendListPage(paf::Plugin *plugin, paf::ui::Widget *parent,
						 SceInt32 listKind)
		: ContactsListPageBase(plugin, parent, listKind),
		  m_jobSlots(),
		  m_listUpdated(false)
	{
	}

	/* 0x8100bd0c / 0x8100bd50 */
	virtual ~FriendListPage()
	{
	}

	/* 0x8100bd98 */
	__attribute__((noinline)) SceInt32 BuildExclusionClause(const ContactsListParam *param,
								paf::string &outClause)
	{
		SceFriendListData *data = SceFriendListData::GetInstance();
		const char *csv = (data != NULL) ? data->m_exclusionCsv.c_str() : NULL;
		if (param != NULL && csv != NULL && sce_paf_strlen(csv) != 0 &&
		    param->mode == 2) {
			outClause += " AND ";
			outClause += "online_id";
			outClause += " NOT IN(";
			outClause += csv;
			outClause += ") ";
		}
		return 0;
	}

	/* 0x8100bfae */
	virtual void Create(const ContactsListParam *param)
	{
		if (m_plugin == NULL)
			return;

		paf::IDParam widgetId(kFriendListPageName);
		paf::IDParam styleId(paf::s_empty_name, 0u);
		m_fileList = static_cast<paf::ui::FileList *>(
			m_plugin->CreateWidget(m_parentWidget, kFileListWidgetName,
					       widgetId, styleId));
		if (m_fileList == NULL)
			return;

		if (m_listKind == 2)
			m_fileList->Hide(0xff, NULL, NULL, 0.0f);

		paf::math::v4 listSize;
		if (m_listKind == 2) {
			listSize = paf::math::v4(960.0f, 448.0f, 0.0f, 0.0f);
			m_fileList->SetVerticalBarMargin(
				paf::math::v4(6.0f, 84.0f, 12.0f, 0.0f));
		} else if (m_listKind == 5 || m_listKind == 9) {
			listSize = paf::math::v4(960.0f, 448.0f, 0.0f, 0.0f);
		} else {
			listSize = paf::math::v4(960.0f, 80.0f, 0.0f, 0.0f);
		}
		if (param != NULL && param->listType == 9) {
			listSize = paf::math::v4(960.0f, 389.0f, 0.0f, 0.0f);
			m_fileList->m_clip_mode = 1;
		}

		m_fileList->SetAlign(m_fileList->m_align_x, 2, m_fileList->m_align_z, NULL);
		m_fileList->SetSize(listSize, NULL, 0x10004, 0, 0.0f, NULL, NULL);
		m_fileList->SetPos(paf::math::v4(0.0f, 176.0f, 0.0f, 0.0f),
				   NULL, 0x10000, 0, 0.0f, NULL, NULL);
		m_fileList->SetColor(paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f),
				     NULL, 0x10001, 0, 0.0f, NULL, NULL);

		m_jobSlots.SetRemovedFunction(OnJobRemoved, this);

		ContactsPageStack *stack = ContactsPageStack::GetInstance();
		if (m_listKind == 5 && stack != NULL && !stack->m_presenceJobStarted) {
			FriendListJobQueue *jq = FriendListJobQueue::GetInstance();
			if (jq != NULL && jq->m_queue != NULL) {
				paf::common::SharedPtr<paf::job::JobItem> job(
					static_cast<paf::job::JobItem *>(new JobSetFriendPresence()));
				m_jobSlots.Enqueue(1, jq->m_queue, job);
			}
		}

		paf::intrusive_ptr<filelist::BasicSegmentSource> segSrc(
			new filelist::BasicSegmentSource());
		paf::intrusive_ptr<filelist::DBConnectionHolder> connHolder;
		if (stack != NULL)
			stack->GetConnectionHolder(connHolder);

		SceInt32 segIndex = 0;

		if (m_listKind == 1 || m_listKind == 2) {
			paf::common::SharedPtr<filelist::NullVisualizerFactory> meFactory(
				new MeVisualizerFactory(m_plugin));
			paf::intrusive_ptr<paf::ui::filelist::CellSource> meSource(
				new filelist::NullCellSource(meFactory, 1));
			paf::ui::filelist::SegmentListAccessor::OptionParam opt;
			segSrc->InsertSegment(segIndex++, meSource, opt);
		}

		if (m_listKind == 2) {
			paf::common::SharedPtr<filelist::DBVisualizerFactory> subFactory(
				new SubscribedFolderVisualizerFactory(m_plugin));
			paf::string subSql;
			BuildSqlQuery(3, 1, &subSql, NULL);
			paf::common::SharedPtr<filelist::OwnedValueList> emptyBinds;
			paf::intrusive_ptr<filelist::DBIteratorFactory> countFactory(
				new DBCountIteratorFactory(connHolder, subSql, emptyBinds));
			paf::intrusive_ptr<FolderDBCellSource> folderSource(
				new FolderDBCellSource(m_fileList, subFactory, countFactory));
			folderSource->SetRefreshMode(2);
			folderSource->SetCountCallback(OnCountChanged, this);
			paf::ui::filelist::SegmentListAccessor::OptionParam opt;
			paf::intrusive_ptr<paf::ui::filelist::CellSource> cellBase(folderSource.get());
			segSrc->InsertSegment(segIndex++, cellBase, opt);
		}

		if (m_listKind == 2 || m_listKind == 5 || m_listKind == 9) {
			FriendDBVisualizerFactory *rawFactory =
				new FriendDBVisualizerFactory(m_plugin);
			paf::common::SharedPtr<filelist::DBVisualizerFactory> friendFactory(
				rawFactory);
			if (rawFactory != NULL) {
				if (param != NULL)
					rawFactory->SetCallback(param->itemCallback,
								param->userdata);
				rawFactory->SetListKind(m_listKind);
			}

			paf::string exclClause;
			BuildExclusionClause(param, exclClause);
			const char *extraWhere = exclClause.empty() ? NULL : exclClause.c_str();

			paf::string querySql;
			paf::string countSql;
			BuildSqlQuery(m_listKind, 0, &querySql, extraWhere);
			BuildSqlQuery(m_listKind, 2, &countSql, extraWhere);

			dbutil::RowCacheParam rcParam;
			rcParam.sql = querySql;
			rcParam.offset = 0;
			rcParam.pageSize = 10;
			rcParam.countSql = countSql;
			rcParam.heap = m_plugin->m_private_heap;

			paf::string keyCol("online_id");
			paf::intrusive_ptr<filelist::DBIteratorFactory> iterFactory(
				new DBRowCacheIteratorFactory(connHolder, rcParam, keyCol));
			paf::intrusive_ptr<filelist::DBCellSource> cellSource(
				new filelist::DBCellSource(friendFactory, iterFactory));
			cellSource->SetRefreshMode(2);
			cellSource->SetCountCallback(OnCountChanged, this);
			paf::ui::filelist::SegmentListAccessor::OptionParam opt;
			paf::intrusive_ptr<paf::ui::filelist::CellSource> cellBase(cellSource.get());
			segSrc->InsertSegment(segIndex++, cellBase, opt);

			if (m_listKind == 9) {
				FriendListJobQueue *jq = FriendListJobQueue::GetInstance();
				if (jq != NULL && jq->m_queue != NULL) {
					paf::common::SharedPtr<paf::job::JobItem> job(
						new JobGetFriendPrivacyLevel());
					m_jobSlots.Enqueue(0, jq->m_queue, job);
				}
			}
		}

		m_fileList->SetSegmentSource(
			paf::intrusive_ptr<paf::ui::filelist::SegmentSource>(segSrc.get()));
		m_fileList->SetFocusDirectionWidget(1, NULL);
		m_fileList->SetFocusDirectionWidget(3, NULL);
		paf::ui::Widget *backBtn = FindChildByHash(m_parentWidget, kWidgetBackBtn);
		if (backBtn != NULL)
			m_fileList->SetFocusDirectionWidget(0, backBtn);

		if (IsTrophyObserverEnabled() != 0)
			AppPresenceAttach();
	}

	/* 0x8100cffc */
	virtual void Destroy()
	{
		if (m_jobSlots.Contains(0)) {
			paf::common::SharedPtr<paf::job::JobItem> item = m_jobSlots.Get(0);
			if (item.get() != NULL)
				item->Cancel();
		}
		if (IsTrophyObserverEnabled() != 0)
			AppPresenceDetach();
	}

	/* 0x8100d0a0 */
	void UpdateGlowAnim()
	{
		if (m_fileList == NULL)
			return;
		paf::ui::Widget *glow = FindChildByHash(m_parentWidget, kWidgetGlowBtn);
		if (glow == NULL)
			return;
		SceInt32 seg1Count = m_fileList->GetCellNum(1);
		SceInt32 seg2Count = m_fileList->GetCellNum(2);
		static_cast<paf::ui::ButtonBase *>(glow)->SetGlowAnim(
			(seg1Count != 0 || seg2Count != 0) ? 0 : 7, false);
	}

	/* 0x8100d166 */
	__attribute__((noinline)) void RefreshMeCell()
	{
		if (m_fileList == NULL)
			return;
		paf::ui::ListItem *item = m_fileList->GetListItem(0, 0);
		if (item == NULL)
			return;
		paf::intrusive_ptr<paf::ui::filelist::Visualizer> vis =
			paf::ui::filelist::GetVisualizer(item);
		if (vis.get() != NULL && vis->IsInherit(MeVisualizerFactory::MeVisualizerTypeName()))
			MeVisualizerFactory::RefreshMeVisualizer(vis.get());
	}

	/* 0x8100d1c8 */
	static void OnJobRemoved(uint32_t slotIndex,
				 paf::common::SharedPtr<paf::job::JobItem> job,
				 void *userdata)
	{
		FriendListPage *self = static_cast<FriendListPage *>(userdata);
		if (self == NULL || job.get() == NULL)
			return;

		if (slotIndex == 0) {
			if (self->m_plugin == NULL)
				return;
			JobGetFriendPrivacyLevel *privJob =
				static_cast<JobGetFriendPrivacyLevel *>(job.get());
			paf::ui::Widget *label =
				FindChildByHash(self->m_parentWidget, kWidgetPrivacyLabel);
			if (label != NULL) {
				SetWidgetText(label,
					      GetPluginWString(self->m_plugin, kStrPrivacyHeading));
			}
			SceUInt32 valHash = kStrPrivacyUnknown;
			switch (privJob->GetPrivacyLevel()) {
			case 99:
				valHash = kStrPrivacyAll;
				break;
			case 20:
				valHash = kStrPrivacyFoF;
				break;
			case 10:
				valHash = kStrPrivacyFriends;
				break;
			case 1:
				valHash = kStrPrivacyNone;
				break;
			default:
				valHash = kStrPrivacyUnknown;
				break;
			}
			paf::ui::Widget *valWidget =
				FindChildByHash(self->m_parentWidget, kWidgetPrivacyValue);
			if (valWidget != NULL) {
				SetWidgetText(valWidget,
					      GetPluginWString(self->m_plugin, valHash));
			}
		} else if (slotIndex == 1) {
			ContactsPageStack *stack = ContactsPageStack::GetInstance();
			if (stack != NULL) {
				stack->m_presenceJobStarted = true;
				stack->m_presenceJobDone = true;
			}
			RegisterImpsPresenceObserver();
			if (self->m_listUpdated && job->m_result == 0)
				self->UpdateEmptyState(0);
		}
	}

	/* 0x8100d686 */
	static void OnCountChanged(filelist::DBCellSource *source, SceInt32 count, void *userdata)
	{
		(void)source;
		(void)count;
		FriendListPage *self = static_cast<FriendListPage *>(userdata);
		if (ContactsPageStack::GetInstance() == NULL || self == NULL)
			return;
		self->m_listUpdated = true;
		if (self->m_listKind == 2)
			self->UpdateEmptyStateRange(1, 2);
		else if (self->m_listKind == 5 || self->m_listKind == 9)
			self->UpdateEmptyState(0);
	}

	/* 0x8100d6e6 */
	virtual void UpdateEmptyState(SceInt32 segment)
	{
		if (m_plugin == NULL)
			return;
		if (m_listKind == 5 || m_listKind == 9) {
			SetEmptyText(GetPluginWString(m_plugin, kStrEmptySelect));
			ContactsListPageBase::UpdateEmptyState(segment);
			if (m_fileList != NULL && m_fileList->GetCellNum(segment) == 0) {
				paf::ui::Widget *focusBtn =
					FindChildByHash(m_parentWidget, kWidgetCancelFocus);
				if (focusBtn != NULL)
					focusBtn->SetFocus(static_cast<paf::ui::Widget::SetFocusInfo *>(NULL));
			}
		}
	}

	/* 0x8100d874 */
	virtual void UpdateEmptyStateRange(SceInt32 seg1, SceInt32 seg2)
	{
		if (m_plugin == NULL)
			return;
		if (m_listKind == 2) {
			UpdateGlowAnim();
			SetEmptyText(GetPluginWString(m_plugin, kStrEmptyFriends));
			ContactsListPageBase::UpdateEmptyStateRange(seg1, seg2);
		}
	}

private:
	paf::common::JobSlots m_jobSlots;
	bool m_listUpdated;
};
typedef char FriendListPageSize[sizeof(FriendListPage) == 96 ? 1 : -1];

/* --- Concrete List Page 2: HistoryMeListPage (100B, 0x8100d9e4..0x8100e8c0) --- */
class HistoryMeListPage : public ContactsListPageBase {
public:
	/* 0x8100d9e4 */
	__attribute__((noinline)) HistoryMeListPage(paf::Plugin *plugin, paf::ui::Widget *parent,
						    SceInt32 listKind)
		: ContactsListPageBase(plugin, parent, listKind),
		  m_jobSlots(),
		  m_progressDialogId(-1),
		  m_prevCellCount(-1)
	{
	}

	/* 0x8100da10 / 0x8100da62 */
	virtual ~HistoryMeListPage()
	{
		SceFriendFoFProfileManager::GetInstance()->StopTimer();
	}

	/* 0x8100daba */
	virtual void Create(const ContactsListParam *param)
	{
		(void)param;
		if (m_plugin == NULL)
			return;

		paf::intrusive_ptr<filelist::BasicSegmentSource> segSrc(
			new filelist::BasicSegmentSource());
		HistoryMeDBVisualizerFactory *rawFactory =
			new HistoryMeDBVisualizerFactory(m_plugin);
		paf::common::SharedPtr<filelist::DBVisualizerFactory> factory(rawFactory);
		if (rawFactory != NULL)
			rawFactory->SetListKind(m_listKind);

		paf::string querySql;
		paf::string countSql;
		BuildSqlQuery(m_listKind, 0, &querySql, NULL);
		BuildSqlQuery(m_listKind, 2, &countSql, NULL);

		paf::intrusive_ptr<filelist::DBConnectionHolder> connHolder;
		if (ContactsPageStack::GetInstance() != NULL)
			ContactsPageStack::GetInstance()->GetConnectionHolder(connHolder);

		dbutil::RowCacheParam rcParam;
		rcParam.sql = querySql;
		rcParam.offset = 0;
		rcParam.pageSize = 10;
		rcParam.countSql = countSql;
		rcParam.heap = m_plugin->m_private_heap;

		paf::string keyCol("online_id");
		paf::intrusive_ptr<filelist::DBIteratorFactory> iterFactory(
			new DBRowCacheIteratorFactory(connHolder, rcParam, keyCol));
		paf::intrusive_ptr<filelist::DBCellSource> cellSource(
			new filelist::DBCellSource(factory, iterFactory));
		cellSource->SetRefreshMode(2);
		cellSource->SetCountCallback(OnCountChanged, this);

		paf::ui::filelist::SegmentListAccessor::OptionParam opt;
		paf::intrusive_ptr<paf::ui::filelist::CellSource> cellBase(cellSource.get());
		segSrc->InsertSegment(0, cellBase, opt);

		paf::IDParam widgetId(kHistoryMeListPageName);
		paf::IDParam styleId(paf::s_empty_name, 0u);
		m_fileList = static_cast<paf::ui::FileList *>(
			m_plugin->CreateWidget(m_parentWidget, kFileListWidgetName,
					       widgetId, styleId));
		if (m_fileList != NULL) {
			m_fileList->SetAlign(m_fileList->m_align_x, 2,
					     m_fileList->m_align_z, NULL);
			m_fileList->SetSize(paf::math::v4(960.0f, 448.0f, 0.0f, 0.0f),
					    NULL, 0x10004, 0, 0.0f, NULL, NULL);
			m_fileList->SetPos(paf::math::v4(0.0f, 176.0f, 0.0f, 0.0f),
					   NULL, 0x10000, 0, 0.0f, NULL, NULL);
			m_fileList->SetColor(paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f),
					     NULL, 0x10001, 0, 0.0f, NULL, NULL);
			m_fileList->SetSegmentSource(
				paf::intrusive_ptr<paf::ui::filelist::SegmentSource>(segSrc.get()));
			SceFriendFoFProfileManager::GetInstance()->StartTimer(m_fileList);
		}
	}

	/* 0x8100e232 */
	__attribute__((noinline)) void OpenClearConfirmDialog()
	{
		if (m_plugin == NULL)
			return;
		paf::wstring title;
		paf::wstring body = GetPluginWString(m_plugin, kStrClearHistoryAsk);
		SceInt32 dlgId = SceCommonGuiDialog_6CE14F66(
			m_plugin, title, body, &SceCommonGuiDialog_AF75CA6D,
			OnClearDialogClosed, this);
		if (ContactsListController::GetInstance() != NULL)
			ContactsListController::GetInstance()->SetInfoDialogId(dlgId);
	}

	/* 0x8100e352 */
	static void OnCountChanged(filelist::DBCellSource *source, SceInt32 count, void *userdata)
	{
		(void)source;
		(void)count;
		HistoryMeListPage *self = static_cast<HistoryMeListPage *>(userdata);
		if (ContactsPageStack::GetInstance() != NULL && self != NULL)
			self->UpdateEmptyState(0);
	}

	/* 0x8100e36e */
	virtual void UpdateEmptyState(SceInt32 segment)
	{
		if (m_plugin == NULL)
			return;
		paf::ui::Widget *optBtn =
			FindChildByHash(m_parentWidget, kWidgetHistoryOptBtn);
		if (optBtn != NULL) {
			SceInt32 cellNum = m_fileList->GetCellNum(segment);
			if (cellNum != 0) {
				if (m_prevCellCount == 0) {
					ScePafWidget_44B22ACA(
						optBtn,
						static_cast<paf::common::transition::Type>(13),
						0.0f, NULL, NULL);
				}
			} else if (m_prevCellCount <= 0) {
				optBtn->Hide(0xff, NULL, NULL, 0.0f);
			} else {
				ScePafWidget_F1176ACC(
					optBtn,
					static_cast<paf::common::transition::Type>(13),
					0.0f, NULL, NULL);
			}
			m_prevCellCount = cellNum;
		}

		if (m_listKind == 7) {
			SetEmptyText(GetPluginWString(m_plugin, kStrEmptyHistory));
			if (m_fileList == NULL || m_parentWidget == NULL)
				return;
			if (m_fileList->GetCellNum(segment) == 0) {
				paf::ui::Widget *backBtn =
					FindChildByHash(m_parentWidget, kWidgetHistoryBack);
				if (backBtn != NULL) {
					backBtn->SetFocusDirectionWidget(3, backBtn);
					backBtn->SetFocus(
						static_cast<paf::ui::Widget::SetFocusInfo *>(NULL));
				}
			}
			ContactsListPageBase::UpdateEmptyState(segment);
		} else {
			if (m_listKind == 6)
				SetEmptyText(GetPluginWString(m_plugin, kStrEmptyHistoryAll));
			ContactsListPageBase::UpdateEmptyState(segment);
		}
	}

	/* 0x8100e6a2 */
	static void OnClearDialogClosed(SceInt32 value, SceInt32 button, void *userdata)
	{
		HistoryMeListPage *self = static_cast<HistoryMeListPage *>(userdata);
		if (self == NULL)
			return;
		SceCommonGuiDialog_BC311DC0(value);
		if (button != kCommonGuiDialogConfirm)
			return;

		self->m_jobSlots.SetRemovedFunction(OnClearJobRemoved, self);
		FriendListJobQueue *jq = FriendListJobQueue::GetInstance();
		paf::common::SharedPtr<paf::job::JobItem> job(
			static_cast<paf::job::JobItem *>(new JobClearHistory()));
		self->m_jobSlots.Enqueue(0, jq->m_queue, job);
		paf::wstring body = GetPluginWString(self->m_plugin, kStrClearHistoryWait);
		paf::wstring title;
		self->m_progressDialogId = SceCommonGuiDialog_6CE14F66(
			self->m_plugin, title, body, &SceCommonGuiDialog_AF75CA6D, NULL, NULL);
		if (ContactsListController::GetInstance() != NULL)
			ContactsListController::GetInstance()->SetInfoDialogId(
				self->m_progressDialogId);
	}

	/* 0x8100e8b2 */
	static void OnClearJobRemoved(uint32_t slotIndex,
				      paf::common::SharedPtr<paf::job::JobItem> job,
				      void *userdata)
	{
		(void)slotIndex;
		(void)job;
		HistoryMeListPage *self = static_cast<HistoryMeListPage *>(userdata);
		if (self != NULL)
			SceCommonGuiDialog_BC311DC0(self->m_progressDialogId);
	}

private:
	paf::common::JobSlots m_jobSlots;
	SceInt32 m_progressDialogId;
	SceInt32 m_prevCellCount;
};
typedef char HistoryMeListPageSize[sizeof(HistoryMeListPage) == 100 ? 1 : -1];

/* --- Concrete List Page 3: HistoryPlayerListPage (128B, 0x8100e8c0..0x8100f5f4) --- */

} /* namespace */

/* 0x8100e8c0 */
HistoryPlayerListPage::HistoryPlayerListPage(paf::Plugin *plugin, paf::ui::Widget *parent,
					     SceInt32 listKind)
	: ContactsListPageBase(plugin, parent, listKind),
	  m_iconPath(),
	  m_longTitle(),
	  m_shortTitle(),
	  m_dateStr(),
	  m_description()
{
}

/* 0x8100e900 / 0x8100e9bc */
HistoryPlayerListPage::~HistoryPlayerListPage()
{
}

/* 0x8100e9cc */
void HistoryPlayerListPage::Create(const ContactsListParam *param)
{
	if (m_plugin == NULL)
		return;

	paf::intrusive_ptr<filelist::BasicSegmentSource> segSrc(
		new filelist::BasicSegmentSource());
	paf::common::SharedPtr<filelist::DBVisualizerFactory> factory(
		new HistoryFriendDBVisualizerFactory(m_plugin));

	if (param != NULL)
		SetNpId(&param->npId);

	paf::string querySql;
	paf::string countSql;
	BuildSqlQuery(m_listKind, 0, &querySql, NULL);
	BuildSqlQuery(m_listKind, 2, &countSql, NULL);

	paf::intrusive_ptr<filelist::DBConnectionHolder> connHolder;
	if (ContactsPageStack::GetInstance() != NULL)
		ContactsPageStack::GetInstance()->GetConnectionHolder(connHolder);

	dbutil::RowCacheParam rcParam;
	rcParam.sql = querySql;
	rcParam.offset = 0;
	rcParam.pageSize = 10;
	rcParam.countSql = countSql;
	rcParam.heap = m_plugin->m_private_heap;

	paf::string keyCol("online_id");
	paf::intrusive_ptr<filelist::DBIteratorFactory> iterFactory(
		new DBRowCacheIteratorFactory(connHolder, rcParam, keyCol));
	paf::intrusive_ptr<filelist::DBCellSource> cellSource(
		new filelist::DBCellSource(factory, iterFactory));
	cellSource->SetRefreshMode(2);
	cellSource->SetCountCallback(OnCountChanged, this);

	paf::ui::filelist::SegmentListAccessor::OptionParam opt;
	paf::intrusive_ptr<paf::ui::filelist::CellSource> cellBase(cellSource.get());
	segSrc->InsertSegment(0, cellBase, opt);

	paf::IDParam widgetId(kHistoryPlayerListPageName);
	paf::IDParam styleId(paf::s_empty_name, 0u);
	m_fileList = static_cast<paf::ui::FileList *>(
		m_plugin->CreateWidget(m_parentWidget, kFileListWidgetName,
				       widgetId, styleId));
	if (m_fileList != NULL) {
		m_fileList->SetAlign(m_fileList->m_align_x, 2,
				     m_fileList->m_align_z, NULL);
		m_fileList->SetSize(paf::math::v4(960.0f, 448.0f, 0.0f, 0.0f),
				    NULL, 0x10004, 0, 0.0f, NULL, NULL);
		m_fileList->SetPos(paf::math::v4(0.0f, 176.0f, 0.0f, 0.0f),
				   NULL, 0x10000, 0, 0.0f, NULL, NULL);
		m_fileList->SetColor(paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f),
				     NULL, 0x10001, 0, 0.0f, NULL, NULL);
		m_fileList->SetSegmentSource(
			paf::intrusive_ptr<paf::ui::filelist::SegmentSource>(segSrc.get()));
	}
}

/* 0x8100f0ee */
void HistoryPlayerListPage::SetupSubPageListView()
{
	if (m_plugin == NULL)
		return;
	paf::IDParam pageId(paf::s_empty_name, kPageHistoryPlayerSub);
	paf::ui::Scene *scene = m_plugin->PageRoot(pageId);
	if (scene == NULL)
		return;
	paf::ui::Widget *box = FindChildByHash(scene, kWidgetPlayerListBox);
	if (box == NULL || !box->IsInherit(paf::ui::ListView::TypeName()))
		return;

	paf::ui::ListView *listView = static_cast<paf::ui::ListView *>(box);
	listView->Clear();
	paf::math::v2 margin(9600.0f, 9600.0f);
	listView->SetGenerateMargin(margin);
	HistoryPlayerListItemFactory *itemFactory = new HistoryPlayerListItemFactory();
	listView->SetItemFactory(itemFactory);
	listView->SetAlign(listView->m_align_x, 2, listView->m_align_z, NULL);
	listView->SetSize(paf::math::v4(960.0f, 448.0f, 0.0f, 0.0f),
			  NULL, 0x10004, 0, 0.0f, NULL, NULL);
	listView->SetPos(paf::math::v4(0.0f, 176.0f, 0.0f, 0.0f),
			 NULL, 0x10000, 0, 0.0f, NULL, NULL);
	listView->SetColor(paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f),
			   NULL, 0x10001, 0, 0.0f, NULL, NULL);
	listView->Hide(0xff, NULL, NULL, 0.0f);
	listView->InsertSegment(0, 1);
	listView->SetSegmentLayoutType(0, paf::ui::ListView::LAYOUT_TYPE_LIST);
	listView->EnableOverScroll(true);
	paf::math::v4 cellSize(20.0f, 20.0f, 20.0f, 20.0f);
	listView->SetCellSizeDefault(0, cellSize);
	listView->InsertCell(0, 0, 6);
	if (ContactsPageStack::GetInstance() != NULL) {
		ContactsPageStack::GetInstance()->RunTransition(
			0, NULL, listView, NULL, NULL, NULL);
	}
}

/* 0x8100f452 */
void HistoryPlayerListPage::OnCountChanged(filelist::DBCellSource *source, SceInt32 count,
					   void *userdata)
{
	(void)source;
	(void)count;
	HistoryPlayerListPage *self = static_cast<HistoryPlayerListPage *>(userdata);
	if (ContactsPageStack::GetInstance() != NULL && self != NULL)
		self->UpdateEmptyState(0);
}

/* 0x8100f46e */
void HistoryPlayerListPage::UpdateEmptyState(SceInt32 segment)
{
	if (m_plugin == NULL)
		return;
	SetEmptyText(GetPluginWString(m_plugin, kStrEmptyHistory));
	if (m_fileList == NULL || m_parentWidget == NULL)
		return;
	if (m_fileList->GetCellNum(segment) == 0) {
		paf::ui::Widget *backBtn =
			FindChildByHash(m_parentWidget, kWidgetPlayerBack);
		if (backBtn != NULL) {
			backBtn->SetFocusDirectionWidget(3, backBtn);
			backBtn->SetFocus(
				static_cast<paf::ui::Widget::SetFocusInfo *>(NULL));
		}
	}
	ContactsListPageBase::UpdateEmptyState(segment);
}

namespace {

/* --- Concrete List Page 4: SubscribedListPage (72B, 0x8100f6cc..0x810101a8) --- */
class SubscribedListPage : public ContactsListPageBase {
public:
	/* 0x8100f6cc */
	__attribute__((noinline)) SubscribedListPage(paf::Plugin *plugin, paf::ui::Widget *parent,
						     SceInt32 listKind)
		: ContactsListPageBase(plugin, parent, listKind),
		  m_prevCount(0)
	{
		if (ContactsListController::GetInstance() != NULL)
			ContactsListController::GetInstance()->SetSubscribedCount(-1);
	}

	/* 0x8100f6f8 / 0x8100f726 */
	virtual ~SubscribedListPage()
	{
	}

	/* 0x8100f75a */
	virtual void Create(const ContactsListParam *param)
	{
		(void)param;
		if (m_plugin == NULL)
			return;

		paf::intrusive_ptr<filelist::BasicSegmentSource> segSrc(
			new filelist::BasicSegmentSource());
		paf::intrusive_ptr<filelist::DBConnectionHolder> connHolder;
		if (ContactsPageStack::GetInstance() != NULL)
			ContactsPageStack::GetInstance()->GetConnectionHolder(connHolder);

		paf::common::SharedPtr<filelist::DBVisualizerFactory> factory(
			new SubscribedDBVisualizerFactory(m_plugin));

		paf::string querySql;
		paf::string countSql;
		BuildSqlQuery(m_listKind, 0, &querySql, NULL);
		BuildSqlQuery(m_listKind, 2, &countSql, NULL);

		dbutil::RowCacheParam rcParam;
		rcParam.sql = querySql;
		rcParam.offset = 0;
		rcParam.pageSize = 10;
		rcParam.countSql = countSql;
		rcParam.heap = m_plugin->m_private_heap;

		paf::string keyCol("online_id");
		paf::intrusive_ptr<filelist::DBIteratorFactory> iterFactory(
			new DBRowCacheIteratorFactory(connHolder, rcParam, keyCol));
		paf::intrusive_ptr<filelist::DBCellSource> cellSource(
			new filelist::DBCellSource(factory, iterFactory));
		cellSource->SetRefreshMode(2);
		cellSource->SetCountCallback(OnCountChanged, this);

		paf::ui::filelist::SegmentListAccessor::OptionParam opt;
		paf::intrusive_ptr<paf::ui::filelist::CellSource> cellBase(cellSource.get());
		segSrc->InsertSegment(0, cellBase, opt);

		paf::IDParam widgetId(kSubscribedListPageName);
		paf::IDParam styleId(paf::s_empty_name, 0u);
		m_fileList = static_cast<paf::ui::FileList *>(
			m_plugin->CreateWidget(m_parentWidget, kFileListWidgetName,
					       widgetId, styleId));
		if (m_fileList != NULL) {
			m_fileList->SetAlign(m_fileList->m_align_x, 2,
					     m_fileList->m_align_z, NULL);
			m_fileList->SetSize(paf::math::v4(960.0f, 448.0f, 0.0f, 0.0f),
					    NULL, 0x10004, 0, 0.0f, NULL, NULL);
			m_fileList->SetPos(paf::math::v4(0.0f, 176.0f, 0.0f, 0.0f),
					   NULL, 0x10000, 0, 0.0f, NULL, NULL);
			m_fileList->SetColor(paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f),
					     NULL, 0x10001, 0, 0.0f, NULL, NULL);
			m_fileList->SetSegmentSource(
				paf::intrusive_ptr<paf::ui::filelist::SegmentSource>(segSrc.get()));
			m_fileList->SetFocusDirectionWidget(1, NULL);
			m_fileList->SetFocusDirectionWidget(3, NULL);
			paf::ui::Widget *backBtn = FindChildByHash(m_parentWidget, kWidgetBackBtn);
			if (backBtn != NULL)
				m_fileList->SetFocusDirectionWidget(0, backBtn);
		}
	}

	/* 0x8100fed4 */
	virtual void Destroy()
	{
	}

	/* 0x8100fed6 */
	static void OnCountChanged(filelist::DBCellSource *source, SceInt32 count, void *userdata)
	{
		(void)source;
		SubscribedListPage *self = static_cast<SubscribedListPage *>(userdata);
		if (ContactsPageStack::GetInstance() == NULL || self == NULL)
			return;

		paf::ui::Widget *optBtn = NULL;
		paf::ui::Widget *found =
			FindChildByHash(self->m_parentWidget, kWidgetSubBanner);
		if (found != NULL && found->IsInherit(paf::ui::CornerButton::TypeName()))
			optBtn = found;

		if (optBtn != NULL) {
			if (count <= 0) {
				if (self->m_prevCount != count) {
					ScePafWidget_F1176ACC(
						optBtn,
						static_cast<paf::common::transition::Type>(13),
						0.0f, NULL, NULL);
					PopupListViewPopTo(0);
				}
			} else if (self->m_prevCount == 0) {
				ScePafWidget_44B22ACA(
					optBtn,
					static_cast<paf::common::transition::Type>(13),
					0.0f, NULL, NULL);
			}
			self->m_prevCount = count;
			if (ContactsListController::GetInstance() != NULL)
				ContactsListController::GetInstance()->SetSubscribedCount(count);
			self->UpdateEmptyState(0);
		}
	}

	/* 0x810100c0 */
	virtual void UpdateEmptyState(SceInt32 segment)
	{
		if (m_plugin == NULL)
			return;
		SetEmptyText(GetPluginWString(m_plugin, kStrEmptyBlocked));
		ContactsListPageBase::UpdateEmptyState(segment);
	}

private:
	SceInt32 m_prevCount;
};
typedef char SubscribedListPageSize[sizeof(SubscribedListPage) == 72 ? 1 : -1];

/* --- Concrete List Page 5: BlockedListPage (68B, 0x81026acc..0x81027440) --- */
class BlockedListPage : public ContactsListPageBase {
public:
	/* 0x81026acc */
	__attribute__((noinline)) BlockedListPage(paf::Plugin *plugin, paf::ui::Widget *parent,
						  SceInt32 listKind)
		: ContactsListPageBase(plugin, parent, listKind)
	{
	}

	/* 0x81026ae4 / 0x81026b12 */
	virtual ~BlockedListPage()
	{
	}

	/* 0x81026b46 */
	virtual void Create(const ContactsListParam *param)
	{
		(void)param;
		if (m_plugin == NULL)
			return;

		paf::intrusive_ptr<filelist::BasicSegmentSource> segSrc(
			new filelist::BasicSegmentSource());
		paf::intrusive_ptr<filelist::DBConnectionHolder> connHolder;
		if (ContactsPageStack::GetInstance() != NULL)
			ContactsPageStack::GetInstance()->GetConnectionHolder(connHolder);

		paf::common::SharedPtr<filelist::DBVisualizerFactory> factory(
			new BlockedDBVisualizerFactory(m_plugin));

		paf::string querySql;
		paf::string countSql;
		BuildSqlQuery(m_listKind, 0, &querySql, NULL);
		BuildSqlQuery(m_listKind, 2, &countSql, NULL);

		dbutil::RowCacheParam rcParam;
		rcParam.sql = querySql;
		rcParam.offset = 0;
		rcParam.pageSize = 10;
		rcParam.countSql = countSql;
		rcParam.heap = m_plugin->m_private_heap;

		paf::string keyCol("online_id");
		paf::intrusive_ptr<filelist::DBIteratorFactory> iterFactory(
			new DBRowCacheIteratorFactory(connHolder, rcParam, keyCol));
		paf::intrusive_ptr<filelist::DBCellSource> cellSource(
			new filelist::DBCellSource(factory, iterFactory));
		cellSource->SetRefreshMode(2);
		cellSource->SetCountCallback(OnCountChanged, this);

		paf::ui::filelist::SegmentListAccessor::OptionParam opt;
		paf::intrusive_ptr<paf::ui::filelist::CellSource> cellBase(cellSource.get());
		segSrc->InsertSegment(0, cellBase, opt);

		paf::IDParam widgetId(kBlockedListPageName);
		paf::IDParam styleId(paf::s_empty_name, 0u);
		m_fileList = static_cast<paf::ui::FileList *>(
			m_plugin->CreateWidget(m_parentWidget, kFileListWidgetName,
					       widgetId, styleId));
		if (m_fileList != NULL) {
			m_fileList->SetAlign(m_fileList->m_align_x, 2,
					     m_fileList->m_align_z, NULL);
			m_fileList->SetSize(paf::math::v4(960.0f, 448.0f, 0.0f, 0.0f),
					    NULL, 0x10004, 0, 0.0f, NULL, NULL);
			m_fileList->SetPos(paf::math::v4(0.0f, 176.0f, 0.0f, 0.0f),
					   NULL, 0x10000, 0, 0.0f, NULL, NULL);
			m_fileList->SetColor(paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f),
					     NULL, 0x10001, 0, 0.0f, NULL, NULL);
			m_fileList->SetSegmentSource(
				paf::intrusive_ptr<paf::ui::filelist::SegmentSource>(segSrc.get()));
			m_fileList->SetFocusDirectionWidget(1, NULL);
			m_fileList->SetFocusDirectionWidget(3, NULL);
			paf::ui::Widget *backBtn = FindChildByHash(m_parentWidget, kWidgetBackBtn);
			if (backBtn != NULL)
				m_fileList->SetFocusDirectionWidget(0, backBtn);
		}
	}

	/* 0x8102733a */
	static void OnCountChanged(filelist::DBCellSource *source, SceInt32 count, void *userdata)
	{
		(void)source;
		(void)count;
		BlockedListPage *self = static_cast<BlockedListPage *>(userdata);
		if (ContactsPageStack::GetInstance() != NULL && self != NULL)
			self->UpdateEmptyState(0);
	}

	/* 0x81027356 */
	virtual void UpdateEmptyState(SceInt32 segment)
	{
		if (m_plugin == NULL)
			return;
		SetEmptyText(GetPluginWString(m_plugin, kStrEmptyBlocked));
		ContactsListPageBase::UpdateEmptyState(segment);
	}
};
typedef char BlockedListPageSize[sizeof(BlockedListPage) == 68 ? 1 : -1];

/* Page UI Event & Transition Callbacks (0x810066be..0x8100b396) */

/* 0x810066be */
static void OnSignInLaunchFriends(int32_t type, paf::ui::Handler *self,
				  paf::ui::Event *e, void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	(void)userdata;
	sceAppMgrLaunchAppByName(0x60000u, "NPXS10018", NULL);
}

/* 0x81006c98 */
static void OnFriendListOptionSelected(int32_t index, const PopupListItemData *item,
				       void *userdata)
{
	(void)item;
	(void)userdata;
	if (index == 0) {
		if (ProfilePluginLauncher::GetInstance() != NULL &&
		    ProfilePluginLauncher::GetInstance()->CheckCanLaunchOrShowError() == SCE_OK) {
			ProfilePluginLauncher::GetInstance()->RequestFriend();
		}
	} else if (index == 1) {
		ContactsPageManager *mgr = ContactsPageManager::GetInstance();
		if (mgr != NULL) {
			paf::Plugin::PageOpenParam pop;
			pop.overwrite_draw_priority = 145;
			paf::ui::Scene *scene =
				mgr->OpenPage(paf::IDParam(paf::s_empty_name, kPageBlocked), pop);
			if (scene != NULL) {
				paf::ui::Widget *panel = FindChildByHash(scene, 0x4DB58F9Du);
				if (panel != NULL) {
					ScePafCommon_6CF3A3C8(
						0.0f, panel,
						static_cast<paf::common::transition::Type>(15),
						true, false);
				}
			}
		}
	}
	if (ContactsPageStack::GetInstance() != NULL) {
		ContactsListPageBase *page = ContactsPageStack::GetInstance()->GetPageAt(0);
		if (page != NULL && page->m_listKind == 2)
			static_cast<FriendListPage *>(page)->UpdateGlowAnim();
	}
}

/* 0x810068f2 */
static void OnFriendListOptionClicked(int32_t type, paf::ui::Handler *self,
				      paf::ui::Event *e, void *userdata)
{
	(void)type;
	(void)e;
	(void)userdata;
	ContactsListController *ctrl = ContactsListController::GetInstance();
	paf::Plugin *plugin = (ctrl != NULL) ? ctrl->m_plugin : NULL;
	if (plugin == NULL || self == NULL)
		return;
	static paf::IDParam s_friendOptionIds[2] = {
		paf::IDParam(paf::s_empty_name, 0xDD3F9504u),
		paf::IDParam(paf::s_empty_name, 0xC00ED735u)
	};
	PopupListViewConfig cfg;
	ConfigureStandardPopup(cfg, plugin, static_cast<paf::ui::Widget *>(self));
	cfg.maxSize = paf::math::v4(760.0f, 500.0f, 0.0f, 0.0f);
	for (SceInt32 i = 0; i < 2; ++i) {
		const wchar_t *str = plugin->GetString(s_friendOptionIds[i]);
		cfg.legacyLabels.push_back(paf::wstring(str != NULL ? str : L""));
	}
	cfg.itemCount = 2;
	PopupListViewSetSelectCallback(&cfg, OnFriendListOptionSelected, NULL);
	PopupListViewOpen(cfg, 0, -1);
}

/* 0x81007184 */
static void OnSubscribedOptionSelected(int32_t index, const PopupListItemData *item,
				       void *userdata)
{
	(void)item;
	(void)userdata;
	if (index == 0) {
		if (ProfilePluginLauncher::GetInstance() != NULL &&
		    ProfilePluginLauncher::GetInstance()->CheckCanLaunchOrShowError() == SCE_OK) {
			ProfilePluginLauncher::GetInstance()->RemoveFriend();
		}
	}
}

/* 0x81006e18 */
static void OnSubscribedOptionClicked(int32_t type, paf::ui::Handler *self,
				      paf::ui::Event *e, void *userdata)
{
	(void)type;
	(void)e;
	(void)userdata;
	ContactsListController *ctrl = ContactsListController::GetInstance();
	paf::Plugin *plugin = (ctrl != NULL) ? ctrl->m_plugin : NULL;
	if (plugin == NULL || self == NULL)
		return;
	static paf::IDParam s_subscribedOptionIds[1] = {
		paf::IDParam(paf::s_empty_name, 0x8E351533u)
	};
	PopupListViewConfig cfg;
	ConfigureStandardPopup(cfg, plugin, static_cast<paf::ui::Widget *>(self));
	cfg.maxSize = paf::math::v4(760.0f, 500.0f, 0.0f, 0.0f);
	const wchar_t *str = plugin->GetString(s_subscribedOptionIds[0]);
	cfg.legacyLabels.push_back(paf::wstring(str != NULL ? str : L""));
	cfg.itemCount = 1;
	PopupListViewSetSelectCallback(&cfg, OnSubscribedOptionSelected, NULL);
	PopupListViewOpen(cfg, 0, -1);
}

/* 0x81007712 */
static void OnSubscribedBackClicked(int32_t type, paf::ui::Handler *self,
				    paf::ui::Event *e, void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	(void)userdata;
	ContactsPageStack *stack = ContactsPageStack::GetInstance();
	if (stack != NULL) {
		stack->PopPage(true);
		stack->PopFurlWidget();
	}
	ContactsPageManager *mgr = ContactsPageManager::GetInstance();
	if (mgr != NULL && mgr->m_plugin != NULL) {
		paf::ui::Scene *flPage =
			mgr->m_plugin->PageRoot(paf::IDParam(paf::s_empty_name, kPageFriendList));
		if (flPage != NULL) {
			paf::ui::Widget *area = FindChildByHash(flPage, 0x64D0C31Cu);
			if (area != NULL) {
				paf::ui::Widget *listWidget = FindChildByHash(area, 0x5CA46B64u);
				if (listWidget != NULL)
					listWidget->Show(0xff, NULL, NULL, 0.0f);
				paf::ui::Widget *optionBtn = FindChildByHash(area, 0x6262CE94u);
				if (optionBtn != NULL)
					optionBtn->Show(0xff, NULL, NULL, 0.0f);
				paf::ui::Widget *subOptionBtn = FindChildByHash(area, 0xB8A940A6u);
				if (subOptionBtn != NULL)
					subOptionBtn->Show(0xff, NULL, NULL, 0.0f);
			}
		}
		mgr->ClosePage(paf::IDParam(paf::s_empty_name, kPageSubscribed));
	}
}

/* 0x81008128 */
static void CloseBlockedPageCleanup()
{
	ContactsPageStack *stack = ContactsPageStack::GetInstance();
	if (stack != NULL) {
		stack->PopPage(true);
		ContactsListPageBase *base = stack->GetPageAt(0);
		if (base != NULL && base->m_listKind == 2)
			static_cast<FriendListPage *>(base)->UpdateGlowAnim();
	}
	ContactsPageManager *mgr = ContactsPageManager::GetInstance();
	if (mgr != NULL)
		mgr->ClosePage(paf::IDParam(paf::s_empty_name, kPageBlocked));
}

/* 0x81008204 */
static void OnBlockedBackTimerDone(int32_t type, paf::ui::Handler *self,
				   paf::ui::Event *e, void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	(void)userdata;
	if (ContactsListController::GetInstance() != NULL)
		CloseBlockedPageCleanup();
}

/* 0x81007faa */
static void OnBlockedBackClicked(int32_t type, paf::ui::Handler *self,
				 paf::ui::Event *e, void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	(void)userdata;
	ContactsPageManager *mgr = ContactsPageManager::GetInstance();
	if (mgr == NULL || mgr->m_plugin == NULL)
		return;
	paf::ui::Scene *scene =
		mgr->m_plugin->PageRoot(paf::IDParam(paf::s_empty_name, kPageBlocked));
	if (scene == NULL)
		return;
	paf::ui::Widget *panel = FindChildByHash(scene, 0x4DB58F9Du);
	if (panel != NULL) {
		float duration = ScePafCommon_B48C9BDC(
			0.0f, panel,
			static_cast<paf::common::transition::Type>(15), false, false);
		panel->SetTimeoutEvent(kTimerTransitionDone, duration,
				       OnBlockedBackTimerDone, NULL);
		ScePafMisc_CAABF0B0(kInputLockAll, duration);
	}
}

/* 0x81008218 */
static void OnWidgetFocusCallback(int32_t type, paf::ui::Handler *self,
				  paf::ui::Event *e, void *userdata)
{
	(void)type;
	(void)e;
	(void)userdata;
	if (self != NULL) {
		static_cast<paf::ui::Widget *>(self)->SetFocus(
			static_cast<paf::ui::Widget::SetFocusInfo *>(NULL));
	}
}

/* 0x8100859a */
static void OnHistoryMeBackBtnClicked(int32_t type, paf::ui::Handler *self,
				      paf::ui::Event *e, void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	(void)userdata;
	if (ContactsListController::GetInstance() != NULL)
		ContactsListController::GetInstance()->HandleBackHistoryMe();
}

/* 0x81008b12 */
static void OnHistoryMeBackTransitionDone(int32_t type, paf::ui::Handler *self,
					  paf::ui::Event *e, void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	(void)userdata;
	if (ContactsPageStack::GetInstance() != NULL)
		ContactsPageStack::GetInstance()->PopPage(true);
	if (ContactsPageManager::GetInstance() != NULL)
		ContactsPageManager::GetInstance()->ClosePage(
			paf::IDParam(paf::s_empty_name, kPageHistoryMe));
	if (ContactsListController::GetInstance() != NULL)
		ContactsListController::GetInstance()->InvokeCallbackAndPop(3, 0, NULL);
}

/* 0x81008bca */
static void OnHistoryMeReturnTransitionDone(int32_t type, paf::ui::Handler *self,
					    paf::ui::Event *e, void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	(void)userdata;
	if (ContactsPageStack::GetInstance() != NULL)
		ContactsPageStack::GetInstance()->PopPage(true);
	if (ContactsPageManager::GetInstance() != NULL)
		ContactsPageManager::GetInstance()->ClosePage(
			paf::IDParam(paf::s_empty_name, kPageHistoryMe));
	if (ContactsListController::GetInstance() != NULL)
		ContactsListController::GetInstance()->InvokeCallbackAndPop(2, 0, NULL);
}

/* 0x810085ae */
static void OnHistoryMeBackAnimStart(int32_t type, paf::ui::Handler *self,
				     paf::ui::Event *e, void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	(void)userdata;
	ContactsPageManager *mgr = ContactsPageManager::GetInstance();
	if (mgr == NULL || mgr->m_plugin == NULL)
		return;
	paf::ui::Scene *scene =
		mgr->m_plugin->PageRoot(paf::IDParam(paf::s_empty_name, kPageHistoryMe));
	if (scene == NULL)
		return;
	paf::ui::Widget *hdr = FindChildByHash(scene, 0x1584EC9Eu);
	ContactsPageStack *stack = ContactsPageStack::GetInstance();
	if (hdr != NULL && stack != NULL && stack->GetTopPageWidget() != NULL) {
		stack->RunTransition(3, hdr, stack->GetTopPageWidget(), NULL,
				     OnHistoryMeReturnTransitionDone, NULL);
		paf::ui::Widget *optBtn = FindChildByHash(scene, kWidgetHistoryOptBtn);
		if (optBtn != NULL) {
			ScePafWidget_F1176ACC(optBtn,
					      static_cast<paf::common::transition::Type>(13),
					      0.0f, NULL, NULL);
		}
	}
}

/* 0x81008ade */
static void OnHistoryMeOptionSelected(int32_t index, const PopupListItemData *item,
				      void *userdata)
{
	(void)item;
	(void)userdata;
	if (index == 0 && ContactsPageStack::GetInstance() != NULL) {
		ContactsListPageBase *top = ContactsPageStack::GetInstance()->GetTopPage();
		if (top != NULL && top->m_listKind == 7)
			static_cast<HistoryMeListPage *>(top)->OpenClearConfirmDialog();
	}
}

/* 0x81008778 */
static void OnHistoryMeOptionClicked(int32_t type, paf::ui::Handler *self,
				     paf::ui::Event *e, void *userdata)
{
	(void)type;
	(void)e;
	(void)userdata;
	ContactsListController *ctrl = ContactsListController::GetInstance();
	paf::Plugin *plugin = (ctrl != NULL) ? ctrl->m_plugin : NULL;
	if (plugin == NULL || self == NULL)
		return;
	static paf::IDParam s_historyOptionIds[1] = {
		paf::IDParam(paf::s_empty_name, 0x840B1B21u)
	};
	PopupListViewConfig cfg;
	ConfigureStandardPopup(cfg, plugin, static_cast<paf::ui::Widget *>(self));
	cfg.maxSize = paf::math::v4(760.0f, 500.0f, 0.0f, 0.0f);
	const wchar_t *str = plugin->GetString(s_historyOptionIds[0]);
	cfg.legacyLabels.push_back(paf::wstring(str != NULL ? str : L""));
	cfg.itemCount = 1;
	PopupListViewSetSelectCallback(&cfg, OnHistoryMeOptionSelected, NULL);
	PopupListViewOpen(cfg, 0, -1);
}

/* 0x8100907e */
static void OnHistoryPlayerBackBtnClicked(int32_t type, paf::ui::Handler *self,
					  paf::ui::Event *e, void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	(void)userdata;
	if (ContactsListController::GetInstance() != NULL)
		ContactsListController::GetInstance()->HandleBackHistoryPlayer();
}

/* 0x810091d4 */
static void OnHistoryPlayerBackTransitionDone(int32_t type, paf::ui::Handler *self,
					      paf::ui::Event *e, void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	(void)userdata;
	if (ContactsPageStack::GetInstance() != NULL)
		ContactsPageStack::GetInstance()->PopPage(true);
	if (ContactsPageManager::GetInstance() != NULL)
		ContactsPageManager::GetInstance()->ClosePage(
			paf::IDParam(paf::s_empty_name, kPageHistoryPlayer));
	if (ContactsListController::GetInstance() != NULL)
		ContactsListController::GetInstance()->InvokeCallbackAndPop(3, 0, NULL);
}

/* 0x8100928c */
static void OnHistoryPlayerReturnTransitionDone(int32_t type, paf::ui::Handler *self,
						paf::ui::Event *e, void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	(void)userdata;
	if (ContactsPageStack::GetInstance() != NULL)
		ContactsPageStack::GetInstance()->PopPage(true);
	if (ContactsPageManager::GetInstance() != NULL)
		ContactsPageManager::GetInstance()->ClosePage(
			paf::IDParam(paf::s_empty_name, kPageHistoryPlayer));
	if (ContactsListController::GetInstance() != NULL)
		ContactsListController::GetInstance()->InvokeCallbackAndPop(2, 0, NULL);
}

/* 0x81009092 */
static void OnHistoryPlayerBackAnimStart(int32_t type, paf::ui::Handler *self,
					 paf::ui::Event *e, void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	(void)userdata;
	ContactsPageManager *mgr = ContactsPageManager::GetInstance();
	if (mgr == NULL || mgr->m_plugin == NULL)
		return;
	paf::ui::Scene *scene =
		mgr->m_plugin->PageRoot(paf::IDParam(paf::s_empty_name, kPageHistoryPlayer));
	if (scene == NULL)
		return;
	paf::ui::Widget *hdr = FindChildByHash(scene, 0x51907FC6u);
	ContactsPageStack *stack = ContactsPageStack::GetInstance();
	if (hdr != NULL && stack != NULL && stack->GetTopPageWidget() != NULL) {
		stack->RunTransition(3, hdr, stack->GetTopPageWidget(), NULL,
				     OnHistoryPlayerReturnTransitionDone, NULL);
	}
}

/* 0x8100959c */
static void OnHistoryPlayerSubBackBtnClicked(int32_t type, paf::ui::Handler *self,
					     paf::ui::Event *e, void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	(void)userdata;
	if (ContactsListController::GetInstance() != NULL)
		ContactsListController::GetInstance()->HandleBackHistoryPlayerSub();
}

/* 0x810097c0 */
static void OnHistoryPlayerSubBackTransitionDone(int32_t type, paf::ui::Handler *self,
						 paf::ui::Event *e, void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	(void)userdata;
	if (ContactsPageStack::GetInstance() != NULL)
		ContactsPageStack::GetInstance()->PopPage(true);
	ContactsPageManager *mgr = ContactsPageManager::GetInstance();
	if (mgr != NULL) {
		mgr->ClosePage(paf::IDParam(paf::s_empty_name, kPageHistoryPlayerSub));
		mgr->ClosePage(paf::IDParam(paf::s_empty_name, kPageHistoryPlayer));
	}
	if (ContactsListController::GetInstance() != NULL)
		ContactsListController::GetInstance()->InvokeCallbackAndPop(3, 0, NULL);
}

/* 0x810098dc */
static void OnHistoryPlayerSubReturnTransitionDone(int32_t type, paf::ui::Handler *self,
						   paf::ui::Event *e, void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	(void)userdata;
	ContactsPageManager *mgr = ContactsPageManager::GetInstance();
	if (mgr == NULL || mgr->m_plugin == NULL)
		return;
	mgr->ClosePage(paf::IDParam(paf::s_empty_name, kPageHistoryPlayerSub));
	paf::ui::Scene *parentScene =
		mgr->m_plugin->PageRoot(paf::IDParam(paf::s_empty_name, kPageHistoryPlayer));
	if (parentScene == NULL)
		return;
	paf::ui::Widget *panel = FindChildByHash(parentScene, 0xD60BDF05u);
	if (panel != NULL) {
		panel->Show(0xff, NULL, NULL, 0.0f);
		ContactsPageStack *stack = ContactsPageStack::GetInstance();
		if (stack != NULL && stack->GetTopPageWidget() != NULL) {
			stack->RunTransition(1, NULL, stack->GetTopPageWidget(), NULL, NULL, NULL);
			AppSetBackButtonCallback(kEvDecide, OnHistoryPlayerBackAnimStart, NULL);
		}
	}
}

/* 0x810095b0 */
static void OnHistoryPlayerSubBackAnimStart(int32_t type, paf::ui::Handler *self,
					    paf::ui::Event *e, void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	(void)userdata;
	ContactsPageManager *mgr = ContactsPageManager::GetInstance();
	if (mgr == NULL || mgr->m_plugin == NULL)
		return;
	paf::ui::Scene *scene =
		mgr->m_plugin->PageRoot(paf::IDParam(paf::s_empty_name, kPageHistoryPlayerSub));
	if (scene == NULL)
		return;
	paf::ui::Widget *box = FindChildByHash(scene, kWidgetPlayerListBox);
	if (box != NULL && box->IsInherit(paf::ui::ListView::TypeName()) &&
	    ContactsPageStack::GetInstance() != NULL) {
		ContactsPageStack::GetInstance()->RunTransition(
			3, NULL, box, NULL, OnHistoryPlayerSubReturnTransitionDone, NULL);
	}
}

/* 0x81009fb2 */
static void OnSelectSingleCancelTimerDone(int32_t type, paf::ui::Handler *self,
					  paf::ui::Event *e, void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	(void)userdata;
	if (ContactsPageManager::GetInstance() != NULL)
		ContactsPageManager::GetInstance()->ClosePage(
			paf::IDParam(paf::s_empty_name, kPageSelectSingle));
	if (ContactsListController::GetInstance() != NULL)
		ContactsListController::GetInstance()->InvokeCallbackAndPop(3, 0, NULL);
}

/* 0x81009d72 */
static void OnSelectSingleCancelClicked(int32_t type, paf::ui::Handler *self,
					paf::ui::Event *e, void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	(void)userdata;
	ContactsPageManager *mgr = ContactsPageManager::GetInstance();
	if (mgr == NULL || mgr->m_plugin == NULL)
		return;
	paf::ui::Scene *scene =
		mgr->m_plugin->PageRoot(paf::IDParam(paf::s_empty_name, kPageSelectSingle));
	if (scene == NULL)
		return;
	paf::ui::Widget *panel = FindChildByHash(scene, 0x87FC47CCu);
	if (panel == NULL)
		return;

	ContactsListParam curParam;
	if (ContactsListController::GetInstance() != NULL)
		ContactsListController::GetInstance()->GetCurrentParam(&curParam);
	if (curParam.bgPlane != NULL) {
		ScePafCommon_B48C9BDC(0.0f, curParam.bgPlane,
				      static_cast<paf::common::transition::Type>(15),
				      false, false);
	}
	float duration = ScePafCommon_B48C9BDC(
		0.0f, panel, static_cast<paf::common::transition::Type>(15), false, false);
	panel->SetTimeoutEvent(kTimerTransitionDone, duration,
			       OnSelectSingleCancelTimerDone, NULL);
	ScePafMisc_CAABF0B0(kInputLockAll, duration);
}

/* 0x8100a540 */
static void OnSelectMultiCancelTimerDone(int32_t type, paf::ui::Handler *self,
					 paf::ui::Event *e, void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	(void)userdata;
	if (ContactsListController::GetInstance() != NULL)
		ContactsListController::GetInstance()->InvokeCallbackAndPop(3, 0, NULL);
}

/* 0x8100a300 */
static void OnSelectMultiCancelClicked(int32_t type, paf::ui::Handler *self,
				       paf::ui::Event *e, void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	(void)userdata;
	ContactsPageManager *mgr = ContactsPageManager::GetInstance();
	if (mgr == NULL || mgr->m_plugin == NULL)
		return;
	paf::ui::Scene *scene =
		mgr->m_plugin->PageRoot(paf::IDParam(paf::s_empty_name, kPageSelectMulti));
	if (scene == NULL)
		return;
	paf::ui::Widget *panel = FindChildByHash(scene, 0x6ED1492Au);
	if (panel == NULL)
		return;

	ContactsListParam curParam;
	if (ContactsListController::GetInstance() != NULL)
		ContactsListController::GetInstance()->GetCurrentParam(&curParam);
	if (curParam.bgPlane != NULL) {
		ScePafCommon_B48C9BDC(0.0f, curParam.bgPlane,
				      static_cast<paf::common::transition::Type>(15),
				      false, false);
	}
	float duration = ScePafCommon_B48C9BDC(
		0.0f, panel, static_cast<paf::common::transition::Type>(15), false, false);
	panel->SetTimeoutEvent(kTimerTransitionDone, duration,
			       OnSelectMultiCancelTimerDone, NULL);
	ScePafMisc_CAABF0B0(kInputLockAll, duration);
}

/* 0x8100a7f4 */
static void OnFoFMeBackBtnClicked(int32_t type, paf::ui::Handler *self,
				  paf::ui::Event *e, void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	(void)userdata;
	if (ContactsListController::GetInstance() != NULL)
		ContactsListController::GetInstance()->HandleBackFoFMe();
}

/* 0x8100a94a */
static void OnFoFMeBackTransitionDone(int32_t type, paf::ui::Handler *self,
				      paf::ui::Event *e, void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	(void)userdata;
	if (ContactsPageStack::GetInstance() != NULL)
		ContactsPageStack::GetInstance()->PopPage(true);
	if (ContactsPageManager::GetInstance() != NULL)
		ContactsPageManager::GetInstance()->ClosePage(
			paf::IDParam(paf::s_empty_name, kPageFoFMe));
	if (ContactsListController::GetInstance() != NULL)
		ContactsListController::GetInstance()->InvokeCallbackAndPop(3, 0, NULL);
}

/* 0x8100aa02 */
static void OnFoFMeReturnTransitionDone(int32_t type, paf::ui::Handler *self,
					paf::ui::Event *e, void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	(void)userdata;
	if (ContactsPageStack::GetInstance() != NULL)
		ContactsPageStack::GetInstance()->PopPage(true);
	if (ContactsPageManager::GetInstance() != NULL)
		ContactsPageManager::GetInstance()->ClosePage(
			paf::IDParam(paf::s_empty_name, kPageFoFMe));
	if (ContactsListController::GetInstance() != NULL)
		ContactsListController::GetInstance()->InvokeCallbackAndPop(2, 0, NULL);
}

/* 0x8100a808 */
static void OnFoFMeBackAnimStart(int32_t type, paf::ui::Handler *self,
				 paf::ui::Event *e, void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	(void)userdata;
	ContactsPageManager *mgr = ContactsPageManager::GetInstance();
	if (mgr == NULL || mgr->m_plugin == NULL)
		return;
	paf::ui::Scene *scene =
		mgr->m_plugin->PageRoot(paf::IDParam(paf::s_empty_name, kPageFoFMe));
	if (scene == NULL)
		return;
	paf::ui::Widget *hdr = FindChildByHash(scene, 0x20E1C429u);
	ContactsPageStack *stack = ContactsPageStack::GetInstance();
	if (hdr != NULL && stack != NULL && stack->GetTopPageWidget() != NULL) {
		stack->RunTransition(3, hdr, stack->GetTopPageWidget(), NULL,
				     OnFoFMeReturnTransitionDone, NULL);
	}
}

/* 0x8100b0a2 */
static void OnPrivacyCloseTimerDone(int32_t type, paf::ui::Handler *self,
				    paf::ui::Event *e, void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	(void)userdata;
	if (ContactsPageManager::GetInstance() != NULL)
		ContactsPageManager::GetInstance()->ClosePage(
			paf::IDParam(paf::s_empty_name, kPagePrivacy));
	if (SceFriendListData::GetInstance() != NULL)
		SceFriendListData::GetInstance()->InvokeCallback(0);
}

/* 0x8100ae5a */
static void OnPrivacyCancelClicked(int32_t type, paf::ui::Handler *self,
				   paf::ui::Event *e, void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	(void)userdata;
	ContactsPageManager *mgr = ContactsPageManager::GetInstance();
	if (mgr == NULL || mgr->m_plugin == NULL)
		return;
	paf::ui::Scene *scene =
		mgr->m_plugin->PageRoot(paf::IDParam(paf::s_empty_name, kPagePrivacy));
	if (scene == NULL)
		return;
	paf::ui::Widget *panel = FindChildByHash(scene, 0x87FC47CCu);
	if (panel == NULL)
		return;

	ContactsListParam curParam;
	if (ContactsListController::GetInstance() != NULL)
		ContactsListController::GetInstance()->GetCurrentParam(&curParam);
	if (curParam.bgPlane != NULL) {
		ScePafCommon_B48C9BDC(0.0f, curParam.bgPlane,
				      static_cast<paf::common::transition::Type>(15),
				      false, false);
	}
	float duration = ScePafCommon_B48C9BDC(
		0.0f, panel, static_cast<paf::common::transition::Type>(15), false, false);
	if (SceFriendListData::GetInstance() != NULL)
		SceFriendListData::GetInstance()->m_resultCode = 3;
	panel->SetTimeoutEvent(kTimerTransitionDone, duration,
			       OnPrivacyCloseTimerDone, NULL);
	ScePafMisc_CAABF0B0(kInputLockAll, duration);
}

/* 0x8100b146 */
static void OnPrivacyOkClicked(int32_t type, paf::ui::Handler *self,
			       paf::ui::Event *e, void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	(void)userdata;
	ContactsPageManager *mgr = ContactsPageManager::GetInstance();
	if (mgr == NULL || mgr->m_plugin == NULL)
		return;
	paf::ui::Scene *scene =
		mgr->m_plugin->PageRoot(paf::IDParam(paf::s_empty_name, kPagePrivacy));
	if (scene == NULL)
		return;
	paf::ui::Widget *panel = FindChildByHash(scene, 0x87FC47CCu);
	if (panel == NULL)
		return;

	ContactsListParam curParam;
	if (ContactsListController::GetInstance() != NULL)
		ContactsListController::GetInstance()->GetCurrentParam(&curParam);
	if (curParam.bgPlane != NULL) {
		ScePafCommon_B48C9BDC(0.0f, curParam.bgPlane,
				      static_cast<paf::common::transition::Type>(15),
				      false, false);
	}
	float duration = ScePafCommon_B48C9BDC(
		0.0f, panel, static_cast<paf::common::transition::Type>(15), false, false);
	if (SceFriendListData::GetInstance() != NULL)
		SceFriendListData::GetInstance()->m_resultCode = 0;
	panel->SetTimeoutEvent(kTimerTransitionDone, duration,
			       OnPrivacyCloseTimerDone, NULL);
	ScePafMisc_CAABF0B0(kInputLockAll, duration);
}

} /* namespace */

/* --- ContactsListController (0x81004620..0x81006570) --- */

ContactsListController::ContactsListController(paf::Plugin *plugin)
	: m_plugin(plugin),
	  m_state(0),
	  m_hideTopOnOpen(false),
	  m_paramStack(),
	  m_transitionFlag(0),
	  m_infoDialogId(-1),
	  m_hasNewSubscribed(false),
	  m_jobSlots(),
	  m_subscribedCount(-1)
{
	sce_paf_memset(&m_stateNpId, 0, sizeof(m_stateNpId));
	m_jobSlots.SetRemovedFunction(OnCheckNewSubscribedRemoved, this);
}

inline __attribute__((always_inline)) ContactsListController::~ContactsListController()
{
	m_jobSlots.CancelAll();
}

/* 0x81004620 */
void ContactsListController::OnCheckNewSubscribedRemoved(
	uint32_t slotIndex, paf::common::SharedPtr<paf::job::JobItem> job, void *userdata)
{
	(void)slotIndex;
	(void)job;
	ContactsListController *self = static_cast<ContactsListController *>(userdata);
	if (self == NULL || ContactsPageManager::GetInstance() == NULL)
		return;
	paf::Plugin::PageOpenParam pop;
	pop.overwrite_draw_priority = 145;
	paf::IDParam id(paf::s_empty_name, kPageFriendList);
	ContactsPageManager::GetInstance()->OpenPage(id, pop);
}

/* 0x810046de */
void ContactsListController::Create(paf::Plugin *plugin)
{
	if (plugin == NULL || s_instance != NULL)
		return;
	s_instance = new ContactsListController(plugin);
	ContactsPageManager::Create(plugin);
}

/* 0x81004788 */
void ContactsListController::Destroy()
{
	ContactsPageStack::Destroy();
	ContactsPageManager::Destroy();
	if (s_instance != NULL) {
		delete s_instance;
		s_instance = NULL;
	}
}

void ContactsListController::OnResumeEvent()
{
	if (ContactsPageStack::GetInstance() != NULL) {
		ContactsListPageBase *top = ContactsPageStack::GetInstance()->GetTopPage();
		if (top != NULL && top->m_listKind == 2)
			static_cast<FriendListPage *>(top)->RefreshMeCell();
	}
}

/* 0x81004844 */
SceInt32 ContactsListController::OnReturnToFriendList(ContactsListParam *param)
{
	if (ProfilePluginLauncher::GetInstance() != NULL)
		ProfilePluginLauncher::GetInstance()->m_launched = false;
	ContactsPageStack *stack = ContactsPageStack::GetInstance();
	if (stack == NULL)
		return SCE_OK;

	if (stack->GetTopPageWidget() != NULL) {
		stack->GetTopPageWidget()->Show(0xff, NULL, NULL, 0.0f);
		paf::ui::Widget *sub = stack->GetSubPageContainer(0);
		if (sub != NULL) {
			if (sub->m_parent != NULL)
				sub->m_parent->Show(0xff, NULL, NULL, 0.0f);
			sub->Show(0xff, NULL, NULL, 0.0f);
		}
	}
	if (stack->GetPageAt(1) != NULL)
		static_cast<FriendListPage *>(stack->GetPageAt(1))->RefreshMeCell();

	if (param->type == 0) {
		stack->HideBusyOverlay();
		if (ContactsPageStack::GetInstance() != NULL) {
			ContactsPageStack::GetInstance()->PopPage(false);
			ContactsPageStack::GetInstance()->PopFurlWidget();
		}
		paf::ui::Scene *flPage =
			m_plugin->PageRoot(paf::IDParam(paf::s_empty_name, kPageFriendList));
		if (flPage != NULL) {
			paf::ui::Widget *area = FindChildByHash(flPage, 0x64D0C31Cu);
			if (area != NULL) {
				paf::ui::Widget *listWidget = FindChildByHash(area, 0x5CA46B64u);
				if (listWidget != NULL)
					listWidget->Show(0xff, NULL, NULL, 0.0f);
				paf::ui::Widget *optionBtn = FindChildByHash(area, 0x6262CE94u);
				if (optionBtn != NULL)
					optionBtn->Show(0xff, NULL, NULL, 0.0f);
				paf::ui::Widget *subOptionBtn = FindChildByHash(area, 0xB8A940A6u);
				if (subOptionBtn != NULL)
					subOptionBtn->Hide(0xff, NULL, NULL, 0.0f);
			}
		}
		if (ContactsPageManager::GetInstance() != NULL) {
			ContactsPageManager::GetInstance()->ClosePage(
				paf::IDParam(paf::s_empty_name, kPageSubscribed));
		}
	}
	return SCE_OK;
}

/* 0x81004d18 */
SceInt32 ContactsListController::OnReturnFromProfile(ContactsListParam *param)
{
	if (ProfilePluginLauncher::GetInstance() != NULL)
		ProfilePluginLauncher::GetInstance()->m_launched = false;
	ContactsPageStack *stack = ContactsPageStack::GetInstance();
	if (stack == NULL)
		return SCE_OK;

	if (stack->GetTopPageWidget() != NULL) {
		stack->GetTopPageWidget()->Show(0xff, NULL, NULL, 0.0f);
		paf::ui::Widget *sub = stack->GetSubPageContainer(0);
		if (sub != NULL) {
			if (sub->m_parent != NULL)
				sub->m_parent->Show(0xff, NULL, NULL, 0.0f);
			sub->Show(0xff, NULL, NULL, 0.0f);
		}
	}
	if (stack->GetPageAt(1) != NULL)
		static_cast<FriendListPage *>(stack->GetPageAt(1))->RefreshMeCell();

	if (param->type == 0) {
		stack->HideBusyOverlay();
		if (param->listType == 0) {
			if (stack->GetPageAt(2) != NULL)
				static_cast<FriendListPage *>(stack->GetPageAt(2))->UpdateGlowAnim();
		} else if (param->listType == 2) {
			paf::ui::Scene *blkPage =
				m_plugin->PageRoot(paf::IDParam(paf::s_empty_name, kPageBlocked));
			if (blkPage != NULL) {
				paf::ui::Widget *area = FindChildByHash(blkPage, 0x4DB58F9Du);
				if (area != NULL) {
					paf::ui::Widget *anchor = FindChildByHash(area, 0x80EBA3B7u);
					if (anchor != NULL) {
						paf::ui::Widget *hdr =
							FindChildByHash(area, 0x51907FC6u);
						if (hdr == NULL) {
							paf::Plugin::TemplateOpenParam top;
							m_plugin->TemplateOpen(
								area,
								paf::IDParam(paf::s_empty_name,
									     0x5CD3F47Bu),
								top);
							hdr = FindChildByHash(area, 0x51907FC6u);
							if (hdr != NULL) {
								hdr->SetForward(anchor);
								paf::ui::Widget *titleW =
									FindChildByHash(
										area, 0x19163009u);
								if (titleW != NULL) {
									SetWidgetText(
										titleW,
										GetPluginWString(
											m_plugin,
											0xC00ED735u));
								}
								paf::ui::Widget *backW =
									FindChildByHash(
										area, 0x552BB58Au);
								if (backW != NULL) {
									ScePafWidget_21125870(
										backW, 32);
									backW->SetForward(hdr);
								}
							}
						}
						if (stack->GetTopPageWidget() != NULL) {
							if (m_transitionFlag == 2) {
								stack->RunTransition(
									1, hdr,
									stack->GetTopPageWidget(),
									NULL,
									OnWidgetFocusCallback,
									NULL);
							}
							m_transitionFlag = 0;
						}
					}
				}
			}
		}
	}
	return SCE_OK;
}

/* 0x8100534c */
SceInt32 ContactsListController::Open(ContactsListParam *param)
{
	if (param == NULL)
		return -1;

	if (m_state == 0)
		s_listActive = true;

	if (param->mode == 2 && SceFriendListData::GetInstance() != NULL)
		SceFriendListData::GetInstance()->SetParam(param);

	if (!m_paramStack.empty()) {
		const ContactsListParam &cur = m_paramStack.back();
		if (cur.type == 0 && static_cast<SceUInt32>(cur.listType) <= 2u &&
		    param->type == 0) {
			if (static_cast<SceUInt32>(param->listType) <= 2u)
				return OnReturnFromProfile(param);
			if (param->listType == 8)
				return OnReturnToFriendList(param);
		}
	}

	m_paramStack.push_back(*param);
	if (ContactsPageStack::GetInstance() == NULL)
		ContactsPageStack::Create(m_plugin);

	ContactsPageManager *mgr = ContactsPageManager::GetInstance();
	if (mgr == NULL)
		return -1;

	if (param->type == 3) {
		if (param->listType == 3) {
			mgr->OpenPage(paf::IDParam(paf::s_empty_name, kPageSelectSingle));
		} else if (param->listType == 4) {
			mgr->OpenPage(paf::IDParam(paf::s_empty_name, kPageSelectMulti));
		} else if (param->listType == 9) {
			paf::ui::Scene *scene =
				mgr->OpenPage(paf::IDParam(paf::s_empty_name, kPagePrivacy));
			if (scene != NULL) {
				paf::ui::Widget *hdr =
					FindChildByHash(scene, kWidgetHeaderTitle);
				if (hdr != NULL) {
					SetWidgetText(hdr,
						      GetPluginWString(m_plugin, kStrPrivacyTitle));
				}
			}
		}
	} else if (param->type == 1) {
		if (param->listType == 5)
			mgr->OpenPage(paf::IDParam(paf::s_empty_name, kPageHistoryMe));
		else if (param->listType == 6)
			mgr->OpenPage(paf::IDParam(paf::s_empty_name, kPageHistoryPlayer));
		else if (param->listType == 7)
			mgr->OpenPage(paf::IDParam(paf::s_empty_name, kPageFoFMe));
	} else if (param->type == 0) {
		if (!IsAccountSignedIn()) {
			mgr->OpenPage(paf::IDParam(paf::s_empty_name, kPageSignIn));
		} else if (IsNpOnline() > 0) {
			paf::Plugin::PageOpenParam pop;
			pop.overwrite_draw_priority = 145;
			if (param->listType == 0) {
				paf::common::SharedPtr<paf::job::JobItem> job(
					new JobCheckNewSubscribed(&m_hasNewSubscribed));
				m_jobSlots.Enqueue(
					0,
					paf::ui::filelist::Manager::GetJobQueue(
						paf::ui::filelist::Manager::QUEUE_TYPE_NORMAL),
					job);
			} else if (param->listType == 1) {
				mgr->OpenPage(paf::IDParam(paf::s_empty_name, kPageFriendList),
					      pop);
				mgr->OpenPage(paf::IDParam(paf::s_empty_name, kPageSubscribed),
					      pop);
			} else if (param->listType == 2) {
				mgr->OpenPage(paf::IDParam(paf::s_empty_name, kPageFriendList),
					      pop);
				mgr->OpenPage(paf::IDParam(paf::s_empty_name, kPageBlocked),
					      pop);
			}
		}
	}

	return SCE_OK;
}

/* 0x81005cc2 */
SceInt32 ContactsListController::Close()
{
	m_paramStack.clear();
	sce_paf_memset(&m_stateNpId, 0, sizeof(m_stateNpId));
	s_listActive = false;
	if (ProfilePluginLauncher::GetInstance() != NULL)
		ProfilePluginLauncher::GetInstance()->m_launched = false;
	ContactsPageStack::Destroy();
	ContactsPageManager::CloseAllPages();
	return SCE_OK;
}

/* 0x81005d62 */
SceInt32 ContactsListController::HandleBackFoFMe()
{
	if (m_plugin == NULL)
		return -1;
	paf::ui::Scene *scene = m_plugin->PageRoot(paf::IDParam(paf::s_empty_name, kPageFoFMe));
	if (scene == NULL)
		return -1;
	if (AppHasBackTarget() == 0)
		return -1;
	if (ContactsPageStack::GetInstance() != NULL) {
		ContactsPageStack::GetInstance()->RunTransition(
			3, NULL, scene, NULL, OnFoFMeBackTransitionDone, NULL);
	}
	return SCE_OK;
}

/* 0x81005e38 */
SceInt32 ContactsListController::HandleBackHistoryPlayer()
{
	if (m_plugin == NULL)
		return -1;
	paf::ui::Scene *scene =
		m_plugin->PageRoot(paf::IDParam(paf::s_empty_name, kPageHistoryPlayer));
	if (scene == NULL)
		return -1;
	if (AppHasBackTarget() == 0)
		return -1;
	if (ContactsPageStack::GetInstance() != NULL) {
		ContactsPageStack::GetInstance()->RunTransition(
			3, NULL, scene, NULL, OnHistoryPlayerBackTransitionDone, NULL);
	}
	return SCE_OK;
}

/* 0x81005f0e */
SceInt32 ContactsListController::HandleBackHistoryPlayerSub()
{
	if (m_plugin == NULL)
		return -1;
	paf::ui::Scene *scene =
		m_plugin->PageRoot(paf::IDParam(paf::s_empty_name, kPageHistoryPlayerSub));
	if (scene == NULL)
		return -1;
	if (AppHasBackTarget() == 0)
		return -1;
	if (ContactsPageStack::GetInstance() != NULL) {
		ContactsPageStack::GetInstance()->RunTransition(
			3, NULL, scene, NULL, OnHistoryPlayerSubBackTransitionDone, NULL);
	}
	return SCE_OK;
}

/* 0x81005fe4 */
SceInt32 ContactsListController::HandleBackHistoryMe()
{
	if (m_plugin == NULL)
		return -1;
	paf::ui::Scene *scene =
		m_plugin->PageRoot(paf::IDParam(paf::s_empty_name, kPageHistoryMe));
	if (scene == NULL)
		return -1;
	if (AppHasBackTarget() == 0)
		return -1;
	if (ContactsPageStack::GetInstance() != NULL) {
		ContactsPageStack::GetInstance()->RunTransition(
			3, NULL, scene, NULL, OnHistoryMeBackTransitionDone, NULL);
	}
	return SCE_OK;
}

/* 0x810060ba */
SceInt32 ContactsListController::NotifyAction(const char *action)
{
	if (action == NULL)
		return -1;
	SceInt32 ret = -1;
	if (sce_paf_strncmp(action, "t_his_me", 16) == 0) {
		ret = HandleBackHistoryMe();
	} else if (sce_paf_strncmp(action, "t_his_player", 16) == 0) {
		if (m_plugin != NULL &&
		    m_plugin->PageRoot(paf::IDParam(paf::s_empty_name,
						    kPageHistoryPlayerSub)) != NULL) {
			ret = HandleBackHistoryPlayerSub();
		} else {
			ret = HandleBackHistoryPlayer();
		}
	} else if (sce_paf_strncmp(action, "t_fof_me", 16) == 0) {
		ret = HandleBackFoFMe();
	}

	if (ret == SCE_OK && m_infoDialogId != -1) {
		SceCommonGuiDialog_BC311DC0(m_infoDialogId);
		m_infoDialogId = -1;
	}
	return ret;
}

/* 0x81006230 */
void ContactsListController::UpdateState(SceInt32 state, const SceNpId *npId, bool hideTop)
{
	m_state = state;
	if (state == 3 && npId != NULL)
		sce_paf_memcpy(&m_stateNpId, npId, sizeof(m_stateNpId));
	m_hideTopOnOpen = hideTop;
}

/* 0x81006256 */
void ContactsListController::GetState(SceInt32 *outState, SceNpId *outNpId, bool *outHideTop)
{
	if (outState != NULL)
		*outState = m_state;
	if (m_state == 3 && outNpId != NULL)
		sce_paf_memcpy(outNpId, &m_stateNpId, sizeof(SceNpId));
	if (outHideTop != NULL)
		*outHideTop = m_hideTopOnOpen;
}

/* 0x8100627a */
void ContactsListController::InvokeCallbackAndPop(SceInt32 reason, SceInt32 status,
						  const SceNpId *npId)
{
	if (m_paramStack.empty())
		return;

	ContactsListParam topParam = m_paramStack.back();
	ContactsListParam bottomParam = m_paramStack[0];

	if (topParam.selected != NULL) {
		const SceNpId *cbNpId =
			(topParam.type == 3 && topParam.mode == 1 && reason == 0 && npId != NULL)
				? npId
				: NULL;
		ContactsListSelectedExtCb extCb =
			reinterpret_cast<ContactsListSelectedExtCb>(topParam.selected);
		extCb(reason, status, cbNpId, topParam.userdata);
	}

	m_paramStack.pop_back();

	if (!(bottomParam.type == 3 && (bottomParam.listType == 3 || bottomParam.listType == 4))) {
		if (reason == 3)
			FriendPluginRouterFinish();
		else if (reason == 2)
			FriendPluginRouterReturn(0, 0);
	}
}

/* 0x81006516 */
void ContactsListController::GetCurrentParam(ContactsListParam *outParam)
{
	if (outParam != NULL && !m_paramStack.empty())
		*outParam = m_paramStack.back();
}

/* 0x81006544 */
void ContactsListController::PopCurrentParam()
{
	if (!m_paramStack.empty())
		m_paramStack.pop_back();
}

/* --- 11 InitEventHandler Page Initializers (0x81006570..0x8100ae5a) --- */

/* 0x81006570 */
void OnInitPage_1698F452(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userdata)
{
	(void)type;
	(void)e;
	(void)userdata;
	paf::ui::Widget *root = static_cast<paf::ui::Widget *>(self);
	if (root == NULL)
		return;
	paf::ui::Widget *btn = FindChildByHash(root, 0x2B77352Bu);
	if (btn != NULL)
		btn->AddEventCallback(kEvDecide, OnSignInLaunchFriends, NULL, true);
	paf::ui::Widget *area = FindChildByHash(root, 0xD0A5D21Eu);
	if (area != NULL && ContactsPageStack::GetInstance() != NULL)
		ContactsPageStack::GetInstance()->PushPage(area, 1);
}

/* 0x810066d4 */
void OnInitPage_2A5D2E66(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userdata)
{
	(void)type;
	(void)e;
	(void)userdata;
	paf::ui::Widget *root = static_cast<paf::ui::Widget *>(self);
	if (root == NULL)
		return;
	paf::ui::Widget *optBtn = FindChildByHash(root, 0x6262CE94u);
	if (optBtn != NULL)
		optBtn->AddEventCallback(kEvDecide, OnFriendListOptionClicked, NULL, true);
	ContactsPageStack *stack = ContactsPageStack::GetInstance();
	if (stack == NULL)
		return;
	paf::ui::Widget *area = FindChildByHash(root, 0x64D0C31Cu);
	if (area == NULL)
		return;
	stack->PushPage(area, 2);
	stack->PushFurlWidget();
	paf::ui::Widget *topWidget = stack->GetTopPageWidget();
	if (topWidget != NULL) {
		ContactsListController *ctrl = ContactsListController::GetInstance();
		if (ctrl != NULL && ctrl->m_state == 3 &&
		    ProfilePluginLauncher::GetInstance() != NULL) {
			ProfilePluginLauncher::GetInstance()->ShowLocal(&ctrl->m_stateNpId);
		} else {
			topWidget->Show(0xff, NULL, NULL, 0.0f);
		}
		if (stack->GetSubPageContainer(0) != NULL)
			stack->GetSubPageContainer(0)->Show(0xff, NULL, NULL, 0.0f);
	}
}

/* 0x810071aa */
void OnInitPage_E8EBFCDA(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userdata)
{
	(void)type;
	(void)e;
	(void)userdata;
	paf::ui::Widget *root = static_cast<paf::ui::Widget *>(self);
	if (root == NULL)
		return;
	paf::ui::Widget *backBtn = FindChildByHash(root, 0xA28FEA0Fu);
	if (backBtn != NULL)
		backBtn->AddEventCallback(kEvDecide, OnSubscribedBackClicked, NULL, true);
	paf::ui::Widget *optBtn = FindChildByHash(root, 0xB8A940A6u);
	if (optBtn != NULL) {
		optBtn->AddEventCallback(kEvDecide, OnSubscribedOptionClicked, NULL, true);
		optBtn->Hide(0xff, NULL, NULL, 0.0f);
	}
	ContactsPageStack *stack = ContactsPageStack::GetInstance();
	if (stack == NULL)
		return;
	paf::ui::Widget *area = FindChildByHash(root, 0xC4C2C996u);
	if (area == NULL)
		return;
	stack->PushPage(area, 3);
	stack->PushFurlWidget();
	ContactsPageManager *mgr = ContactsPageManager::GetInstance();
	if (mgr != NULL && mgr->m_plugin != NULL) {
		paf::ui::Scene *flPage =
			mgr->m_plugin->PageRoot(paf::IDParam(paf::s_empty_name, kPageFriendList));
		if (flPage != NULL) {
			paf::ui::Widget *flArea = FindChildByHash(flPage, 0x64D0C31Cu);
			if (flArea != NULL) {
				paf::ui::Widget *listWidget = FindChildByHash(flArea, 0x5CA46B64u);
				if (listWidget != NULL)
					listWidget->Hide(0xff, NULL, NULL, 0.0f);
				paf::ui::Widget *optionBtn = FindChildByHash(flArea, 0x6262CE94u);
				if (optionBtn != NULL)
					optionBtn->Hide(0xff, NULL, NULL, 0.0f);
			}
		}
	}
	if (stack->GetTopPageWidget() != NULL) {
		if (backBtn != NULL) {
			backBtn->SetFocusDirectionWidget(3, stack->GetTopPageWidget());
			stack->GetTopPageWidget()->SetFocusDirectionWidget(2, backBtn);
		}
		if (stack->GetSubPageContainer(0) != NULL)
			stack->GetSubPageContainer(0)->Show(0xff, NULL, NULL, 0.0f);
	}
}

/* 0x81007a8e */
void OnInitPage_6F340A98(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userdata)
{
	(void)type;
	(void)e;
	(void)userdata;
	paf::ui::Widget *root = static_cast<paf::ui::Widget *>(self);
	ContactsPageManager *mgr = ContactsPageManager::GetInstance();
	if (root == NULL || mgr == NULL || mgr->m_plugin == NULL)
		return;
	paf::ui::Widget *panel = FindChildByHash(root, 0x4DB58F9Du);
	if (panel == NULL)
		return;
	panel->SetColor(paf::math::v4(1.0f, 1.0f, 1.0f, 1.0f),
			NULL, 0x10001, 0, 0.0f, NULL, NULL);
	paf::ui::Widget *area = FindChildByHash(panel, 0x80EBA3B7u);
	if (area == NULL)
		return;
	area->SetColor(paf::math::v4(1.0f, 1.0f, 1.0f, 1.0f),
		       NULL, 0x10001, 0, 0.0f, NULL, NULL);
	paf::ui::Widget *hdr = FindChildByHash(panel, 0x51907FC6u);
	if (hdr != NULL) {
		paf::ui::Widget *title = FindChildByHash(panel, 0x19163009u);
		if (title != NULL) {
			SetWidgetText(title,
				      GetPluginWString(mgr->m_plugin, 0xC00ED735u));
		}
		ContactsPageStack *stack = ContactsPageStack::GetInstance();
		if (stack != NULL) {
			stack->PushPage(area, 4);
			if (stack->GetTopPageWidget() != NULL) {
				paf::ui::Widget *backBtn = FindChildByHash(root, kWidgetBackBtn);
				if (backBtn != NULL) {
					backBtn->AddEventCallback(kEvDecide, OnBlockedBackClicked,
								  NULL, true);
					backBtn->SetFocusDirectionWidget(
						1, stack->GetTopPageWidget());
					backBtn->AddEventCallback(0x10000002,
								  OnWidgetFocusCallback,
								  NULL, true);
				}
				if (stack->GetSubPageContainer(0) != NULL)
					stack->GetSubPageContainer(0)->Show(0xff, NULL, NULL, 0.0f);
			}
		}
	}
}

/* 0x8100822a */
void OnInitPage_44A409E5(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userdata)
{
	(void)type;
	(void)e;
	(void)userdata;
	paf::ui::Widget *root = static_cast<paf::ui::Widget *>(self);
	if (root == NULL)
		return;
	paf::ui::Widget *area = FindChildByHash(root, 0x41DAE194u);
	if (area == NULL)
		return;
	paf::ui::Widget *hdr = FindChildByHash(area, 0x1584EC9Eu);
	ContactsPageStack *stack = ContactsPageStack::GetInstance();
	ContactsListController *ctrl = ContactsListController::GetInstance();
	if (hdr == NULL || stack == NULL || ctrl == NULL)
		return;

	stack->PushPage(area, 7);
	paf::ui::Widget *topWidget = stack->GetTopPageWidget();
	if (topWidget == NULL)
		return;

	if (ctrl->m_transitionFlag == 1)
		stack->RunTransition(0, hdr, topWidget, NULL, NULL, NULL);
	else if (ctrl->m_transitionFlag == 2)
		stack->RunTransition(1, hdr, topWidget, NULL, NULL, NULL);
	ctrl->m_transitionFlag = 0;

	paf::ui::Widget *backBtn = FindChildByHash(root, kWidgetHistoryBack);
	if (backBtn != NULL) {
		backBtn->AddEventCallback(kEvDecide, OnHistoryMeBackBtnClicked, NULL, true);
		backBtn->SetForward(topWidget);
		paf::ui::Widget *appBack = AppGetBackButtonWidget();
		if (appBack != NULL)
			backBtn->SetFocusDirectionWidget(2, appBack);
	}
	AppSetBackButtonCallback(kEvDecide, OnHistoryMeBackAnimStart, NULL);

	paf::ui::Widget *optBtn = FindChildByHash(root, kWidgetHistoryOptBtn);
	if (optBtn != NULL) {
		optBtn->AddEventCallback(kEvDecide, OnHistoryMeOptionClicked, NULL, true);
		optBtn->SetForward(topWidget);
	}
}

/* 0x81008c82 */
void OnInitPage_5EA7AF6C(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userdata)
{
	(void)type;
	(void)e;
	(void)userdata;
	paf::ui::Widget *root = static_cast<paf::ui::Widget *>(self);
	ContactsPageManager *mgr = ContactsPageManager::GetInstance();
	if (root == NULL || mgr == NULL || mgr->m_plugin == NULL)
		return;
	paf::ui::Widget *area = FindChildByHash(root, 0xD60BDF05u);
	if (area == NULL)
		return;
	paf::ui::Widget *hdr = FindChildByHash(area, 0x51907FC6u);
	if (hdr == NULL)
		return;
	paf::ui::Widget *title = FindChildByHash(area, 0x19163009u);
	if (title != NULL)
		SetWidgetText(title, GetPluginWString(mgr->m_plugin, 0x3A77CD27u));

	ContactsPageStack *stack = ContactsPageStack::GetInstance();
	if (stack == NULL)
		return;
	stack->PushPage(area, 8);
	paf::ui::Widget *topWidget = stack->GetTopPageWidget();
	if (topWidget == NULL)
		return;

	stack->RunTransition(0, hdr, topWidget, NULL, NULL, NULL);
	paf::ui::Widget *backBtn = FindChildByHash(root, kWidgetPlayerBack);
	if (backBtn != NULL) {
		backBtn->AddEventCallback(kEvDecide, OnHistoryPlayerBackBtnClicked, NULL, true);
		backBtn->SetForward(topWidget);
		paf::ui::Widget *appBack = AppGetBackButtonWidget();
		if (appBack != NULL)
			backBtn->SetFocusDirectionWidget(2, appBack);
	}
	AppSetBackButtonCallback(kEvDecide, OnHistoryPlayerBackAnimStart, NULL);
}

/* 0x81009344 */
void OnInitPage_1C6A89C2(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userdata)
{
	(void)type;
	(void)e;
	(void)userdata;
	paf::ui::Widget *root = static_cast<paf::ui::Widget *>(self);
	ContactsPageManager *mgr = ContactsPageManager::GetInstance();
	if (root == NULL || mgr == NULL || mgr->m_plugin == NULL)
		return;
	paf::ui::Scene *parentScene =
		mgr->m_plugin->PageRoot(paf::IDParam(paf::s_empty_name, kPageHistoryPlayer));
	if (parentScene != NULL) {
		paf::ui::Widget *panel = FindChildByHash(parentScene, 0xD60BDF05u);
		if (panel != NULL)
			panel->Hide(0xff, NULL, NULL, 0.0f);
	}
	paf::ui::Widget *backBtn = FindChildByHash(root, 0x6648A077u);
	if (backBtn != NULL) {
		backBtn->AddEventCallback(kEvDecide, OnHistoryPlayerSubBackBtnClicked, NULL, true);
		paf::ui::Widget *appBack = AppGetBackButtonWidget();
		if (appBack != NULL)
			backBtn->SetFocusDirectionWidget(2, appBack);
		backBtn->SetFocusDirectionWidget(3, backBtn);
	}
	AppSetBackButtonCallback(kEvDecide, OnHistoryPlayerSubBackAnimStart, NULL);
	if (ContactsPageStack::GetInstance() != NULL) {
		ContactsListPageBase *top = ContactsPageStack::GetInstance()->GetTopPage();
		if (top != NULL && top->m_listKind == 8)
			static_cast<HistoryPlayerListPage *>(top)->SetupSubPageListView();
	}
}

/* 0x81009aca */
void OnInitPage_0BCF3740(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userdata)
{
	(void)type;
	(void)e;
	(void)userdata;
	paf::ui::Widget *root = static_cast<paf::ui::Widget *>(self);
	if (root == NULL)
		return;
	paf::ui::Widget *panel = FindChildByHash(root, 0x87FC47CCu);
	if (panel == NULL)
		return;
	paf::ui::Widget *cancelBtn = FindChildByHash(root, 0x6F1EB8AAu);
	if (cancelBtn != NULL) {
		cancelBtn->AddEventCallback(kEvDecide, OnSelectSingleCancelClicked, NULL, true);
		ScePafWidget_21125870(cancelBtn, 32);
	}
	ContactsPageStack *stack = ContactsPageStack::GetInstance();
	if (stack != NULL) {
		stack->PushPage(panel, 5);
		if (stack->GetTopPageWidget() != NULL && cancelBtn != NULL)
			cancelBtn->SetForward(stack->GetTopPageWidget());
	}
	ScePafWidget_42C5A4D4(panel, 0, 0);
	float duration = ScePafCommon_6CF3A3C8(
		0.0f, panel, static_cast<paf::common::transition::Type>(15), true, false);
	ContactsListParam curParam;
	if (ContactsListController::GetInstance() != NULL)
		ContactsListController::GetInstance()->GetCurrentParam(&curParam);
	if (curParam.bgPlane != NULL) {
		curParam.bgPlane->Show(0xff, NULL, NULL, 0.0f);
		duration = ScePafCommon_6CF3A3C8(
			0.0f, curParam.bgPlane,
			static_cast<paf::common::transition::Type>(15), true, false);
	}
	ScePafMisc_CAABF0B0(kInputLockAll, duration);
}

/* 0x8100a058 */
void OnInitPage_0A77C9CB(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userdata)
{
	(void)type;
	(void)e;
	(void)userdata;
	paf::ui::Widget *root = static_cast<paf::ui::Widget *>(self);
	if (root == NULL)
		return;
	paf::ui::Widget *panel = FindChildByHash(root, 0x6ED1492Au);
	if (panel == NULL)
		return;
	paf::ui::Widget *cancelBtn = FindChildByHash(root, 0x3D1FB957u);
	if (cancelBtn != NULL) {
		cancelBtn->AddEventCallback(kEvDecide, OnSelectMultiCancelClicked, NULL, true);
		ScePafWidget_21125870(cancelBtn, 32);
	}
	ContactsPageStack *stack = ContactsPageStack::GetInstance();
	if (stack != NULL) {
		stack->PushPage(panel, 6);
		if (stack->GetTopPageWidget() != NULL && cancelBtn != NULL)
			cancelBtn->SetForward(stack->GetTopPageWidget());
	}
	ScePafWidget_42C5A4D4(panel, 0, 0);
	float duration = ScePafCommon_6CF3A3C8(
		0.0f, panel, static_cast<paf::common::transition::Type>(15), true, false);
	ContactsListParam curParam;
	if (ContactsListController::GetInstance() != NULL)
		ContactsListController::GetInstance()->GetCurrentParam(&curParam);
	if (curParam.bgPlane != NULL) {
		curParam.bgPlane->Show(0xff, NULL, NULL, 0.0f);
		duration = ScePafCommon_6CF3A3C8(
			0.0f, curParam.bgPlane,
			static_cast<paf::common::transition::Type>(15), true, false);
	}
	ScePafMisc_CAABF0B0(kInputLockAll, duration);
}

/* 0x8100a558 */
void OnInitPage_7DE3984D(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userdata)
{
	(void)type;
	(void)e;
	(void)userdata;
	paf::ui::Widget *root = static_cast<paf::ui::Widget *>(self);
	if (root == NULL)
		return;
	paf::ui::Widget *area = FindChildByHash(root, 0x31B03B6Bu);
	if (area == NULL)
		return;
	paf::ui::Widget *hdr = FindChildByHash(area, 0x20E1C429u);
	ContactsPageStack *stack = ContactsPageStack::GetInstance();
	ContactsListController *ctrl = ContactsListController::GetInstance();
	if (hdr == NULL || stack == NULL || ctrl == NULL)
		return;

	stack->PushPage(area, 9);
	paf::ui::Widget *topWidget = stack->GetTopPageWidget();
	if (topWidget == NULL)
		return;

	if (ctrl->m_transitionFlag == 1)
		stack->RunTransition(0, hdr, topWidget, NULL, NULL, NULL);
	else if (ctrl->m_transitionFlag == 2)
		stack->RunTransition(1, hdr, topWidget, NULL, NULL, NULL);
	ctrl->m_transitionFlag = 0;

	paf::ui::Widget *backBtn = FindChildByHash(root, kWidgetCancelFocus);
	if (backBtn != NULL) {
		backBtn->AddEventCallback(kEvDecide, OnFoFMeBackBtnClicked, NULL, true);
		backBtn->SetForward(topWidget);
		paf::ui::Widget *appBack = AppGetBackButtonWidget();
		if (appBack != NULL)
			backBtn->SetFocusDirectionWidget(2, appBack);
	}
	AppSetBackButtonCallback(kEvDecide, OnFoFMeBackAnimStart, NULL);
}

/* 0x8100aaba */
void OnInitPage_911642AE(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userdata)
{
	(void)type;
	(void)e;
	(void)userdata;
	paf::ui::Widget *root = static_cast<paf::ui::Widget *>(self);
	if (root == NULL)
		return;
	paf::ui::Widget *panel = FindChildByHash(root, 0x87FC47CCu);
	if (panel == NULL)
		return;
	paf::ui::Widget *cancelBtn = FindChildByHash(root, 0x6F1EB8AAu);
	if (cancelBtn != NULL) {
		cancelBtn->AddEventCallback(kEvDecide, OnPrivacyCancelClicked, NULL, true);
		ScePafWidget_21125870(cancelBtn, 32);
	}
	paf::ui::Widget *okBtn = FindChildByHash(root, 0x1638E903u);
	if (okBtn != NULL) {
		static_cast<paf::ui::ButtonBase *>(okBtn)->Disable(false);
		okBtn->AddEventCallback(kEvDecide, OnPrivacyOkClicked, NULL, true);
	}
	SceFriendListData *data = SceFriendListData::GetInstance();
	if (data == NULL)
		return;
	SceInt32 listType = 0;
	ContactsPageStack *stack = ContactsPageStack::GetInstance();
	if (data->GetListType(&listType) == SCE_OK && listType == 9 && stack != NULL)
		stack->PushPage(panel, 5);
	if (stack != NULL && stack->GetTopPageWidget() != NULL && cancelBtn != NULL)
		cancelBtn->SetForward(stack->GetTopPageWidget());
	ScePafWidget_42C5A4D4(panel, 0, 0);
	float duration = ScePafCommon_6CF3A3C8(
		0.0f, panel, static_cast<paf::common::transition::Type>(15), true, false);
	ContactsListParam curParam;
	if (ContactsListController::GetInstance() != NULL)
		ContactsListController::GetInstance()->GetCurrentParam(&curParam);
	if (curParam.bgPlane != NULL) {
		curParam.bgPlane->Show(0xff, NULL, NULL, 0.0f);
		duration = ScePafCommon_6CF3A3C8(
			0.0f, curParam.bgPlane,
			static_cast<paf::common::transition::Type>(15), true, false);
	}
	ScePafMisc_CAABF0B0(kInputLockAll, duration);
}

/* --- ContactsPageStack (0x8100b436..0x8100bcec) --- */

/* 0x8100b436 */
inline __attribute__((always_inline)) ContactsPageStack::ContactsPageStack(paf::Plugin *plugin)
	: m_plugin(plugin),
	  m_pages(),
	  m_dirty(false),
	  m_furlStack(NULL),
	  m_connHolder(),
	  m_presenceJobStarted(false),
	  m_presenceJobDone(false)
{
	FurlStack *furl = new FurlStack(false);
	if (furl != NULL)
		furl->SetAnimDuration(400.0f);
	m_furlStack = furl;

	dbutil::Connection *conn = NULL;
	if (GetFriendsStorageDbConn(&conn) == SCE_OK && conn != NULL) {
		m_connHolder = paf::intrusive_ptr<filelist::DBConnectionHolder>(
			new filelist::DBConnectionHolder(conn));
	}
}

inline __attribute__((always_inline)) void ContactsPageStack::PopAllPages()
{
	while (!m_pages.empty())
		PopPage(false);
}

inline __attribute__((always_inline)) ContactsPageStack::~ContactsPageStack()
{
	PopAllPages();
	if (m_furlStack != NULL) {
		delete static_cast<FurlStack *>(m_furlStack);
		m_furlStack = NULL;
	}
}

void ContactsPageStack::Create(paf::Plugin *plugin)
{
	if (s_instance == NULL)
		s_instance = new ContactsPageStack(plugin);
}

void ContactsPageStack::Destroy()
{
	if (s_instance != NULL) {
		delete s_instance;
		s_instance = NULL;
	}
}

/* 0x8100b51a */
void ContactsPageStack::PopPage(bool recordTick)
{
	if (m_pages.empty())
		return;
	ContactsListPageBase *top = m_pages.back();
	if (top != NULL) {
		if (top->m_listKind == 3 && recordTick) {
			paf::rtc::Tick tick = 0;
			paf::rtc::GetCurrentNetworkTick(&tick);
			AppSetLastSubscribedTick(tick);
		}
		top->Destroy();
		delete top;
	}
	m_pages.pop_back();
}

/* 0x8100b602 */
void ContactsPageStack::PushPage(paf::ui::Widget *root, SceInt32 listKind)
{
	ContactsListPageBase *page = NULL;
	switch (listKind) {
	case 1:
	case 2:
	case 5:
	case 9:
		page = new FriendListPage(m_plugin, root, listKind);
		break;
	case 3:
		page = new SubscribedListPage(m_plugin, root, listKind);
		break;
	case 4:
		page = new BlockedListPage(m_plugin, root, listKind);
		break;
	case 6:
	case 7:
		page = new HistoryMeListPage(m_plugin, root, listKind);
		break;
	case 8:
		page = new HistoryPlayerListPage(m_plugin, root, listKind);
		break;
	default:
		break;
	}
	if (page == NULL)
		return;

	ContactsListParam curParam;
	if (ContactsListController::GetInstance() != NULL)
		ContactsListController::GetInstance()->GetCurrentParam(&curParam);
	page->Create(&curParam);
	m_pages.push_back(page);
}

ContactsListPageBase *ContactsPageStack::GetTopPage()
{
	if (m_pages.empty())
		return NULL;
	return m_pages.back();
}

ContactsListPageBase *ContactsPageStack::GetPageAt(SceUInt32 index)
{
	if (index >= m_pages.size())
		return NULL;
	return m_pages[index];
}

const char *ContactsPageStack::GetTopPageName()
{
	ContactsListPageBase *top = GetTopPage();
	if (top == NULL)
		return "";
	switch (top->m_listKind) {
	case 1:
	case 2:
	case 5:
	case 9:
		return kFriendListPageName;
	case 3:
		return kSubscribedListPageName;
	case 4:
		return kBlockedListPageName;
	case 6:
	case 7:
		return kHistoryMeListPageName;
	case 8:
		return kHistoryPlayerListPageName;
	default:
		return "";
	}
}

paf::ui::Widget *ContactsPageStack::GetTopPageWidget()
{
	ContactsListPageBase *top = GetTopPage();
	return (top != NULL) ? top->GetFileList() : NULL;
}

/* 0x8100ba70 */
paf::ui::Widget *ContactsPageStack::GetSubPageContainer(SceUInt32 index)
{
	if (m_furlStack != NULL)
		return static_cast<FurlStack *>(m_furlStack)->GetWidget(index);
	return NULL;
}

/* 0x8100b984 */
void ContactsPageStack::GetConnectionHolder(
	paf::intrusive_ptr<filelist::DBConnectionHolder> &outHolder)
{
	outHolder = m_connHolder;
}

/* 0x8100ba80 */
void ContactsPageStack::RunTransition(SceInt32 transitionType,
				      paf::ui::Widget *prevWidget,
				      paf::ui::Widget *nextWidget,
				      paf::ui::Widget *extraWidget,
				      paf::ui::HandlerCB cb, void *userdata)
{
	ContactsListPageBase *top = GetTopPage();
	if (top != NULL) {
		top->PlayTransitionAnim(transitionType, prevWidget, nextWidget,
					extraWidget, cb, userdata);
	}
}

/* 0x8100b9c8 */
void ContactsPageStack::PushFurlWidget()
{
	if (m_furlStack != NULL && !m_pages.empty()) {
		ContactsListPageBase *top = m_pages[m_pages.size() - 1];
		if (top != NULL && top->GetFileList() != NULL) {
			FurlStack *furl = static_cast<FurlStack *>(m_furlStack);
			if (furl->GetWidget(1) != NULL) {
				paf::math::v4 zeroOffset(0.0f, 0.0f, 0.0f, 0.0f);
				furl->GetWidget(1)->GetPos(0, NULL, zeroOffset);
			}
			furl->Push(top->GetFileList());
		}
	}
}

void ContactsPageStack::PopFurlWidget()
{
	if (m_furlStack != NULL)
		static_cast<FurlStack *>(m_furlStack)->Pop();
}

/* 0x8100bae0 */
void ContactsPageStack::ShowBusyOverlay()
{
	if (m_pages.empty())
		return;
	ContactsListPageBase *top = m_pages[m_pages.size() - 1];
	if (top == NULL || top->m_parentWidget == NULL || m_plugin == NULL)
		return;
	paf::ui::Widget *root = top->m_parentWidget;
	paf::Plugin::TemplateOpenParam topParam;
	m_plugin->TemplateOpen(root, paf::IDParam(paf::s_empty_name, kWidgetBusyTemplate), topParam);
	paf::ui::Widget *busy = FindChildByHash(root, kWidgetBusyRoot);
	if (busy != NULL && busy->m_parent != NULL)
		busy->SetParent(busy->m_parent, NULL, 6);
	ScePafWidget_A96A0B4A(root, 1);
	root->m_not_hit_target = true;
	root->m_composite_focus = true;
}

/* 0x8100bc1a */
void ContactsPageStack::HideBusyOverlay()
{
	if (m_pages.empty())
		return;
	ContactsListPageBase *top = m_pages[m_pages.size() - 1];
	if (top == NULL || top->m_parentWidget == NULL || m_plugin == NULL)
		return;
	paf::ui::Widget *root = top->m_parentWidget;
	ScePafWidget_A96A0B4A(root, -1);
	root->m_not_hit_target = false;
	root->m_composite_focus = false;
	paf::ui::Widget *busy = FindChildByHash(root, kWidgetBusyRoot);
	if (busy != NULL)
		busy->DestroyWidget();
}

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
		*outSql += FormatInt64Decimal(2).c_str();
		*outSql += " OR ";
		*outSql += "player_type";
		*outSql += " == ";
		*outSql += FormatInt64Decimal(4).c_str();
		*outSql += " AND ";
		*outSql += "online_status";
		*outSql += " <> ";
		*outSql += FormatInt64Decimal(-2).c_str();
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
		*outSql += FormatInt64Decimal(3).c_str();
		*outSql += " ORDER BY (";
		*outSql += "friend_req_received_date";
		*outSql += " ) DESC";
		break;
	case 4:
		*outSql += "tbl_game_psn_players";
		*outSql += " WHERE ";
		*outSql += "player_type";
		*outSql += " == ";
		*outSql += FormatInt64Decimal(5).c_str();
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
		*outSql += FormatInt64Decimal(4).c_str();
		*outSql += " AND ";
		*outSql += "online_status";
		*outSql += " <> ";
		*outSql += FormatInt64Decimal(-2).c_str();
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
		*outSql += FormatInt64Decimal(4).c_str();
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

} /* namespace fl_dlg */
