/*
 * SceInvitationDlgImplPlugin (vs0:sys/external/libcdlg_invitation_impl.suprx):
 * InvitationListPage (pageId=5, res=0xA8B0C645) - received invitations list view.
 */
#include <stddef.h>
#include <scetypes.h>
#include <std/stdio.h>
#include <std/string.h>
#include <common/char_encoding.h>
#include "si_common.h"

namespace si_dlg {

namespace {

static const SceUInt32 kIdListView       = 0x5A6A405Cu;
static const SceUInt32 kIdBusySpinner    = 0xC0A711E0u;
static const SceUInt32 kIdBtnClose       = 0x6539FFC4u;
static const SceUInt32 kIdBtnRefresh     = 0xBE483F79u;
static const SceUInt32 kIdEmptyText      = 0x73F5917Au;
static const SceUInt32 kIdItemTemplate   = 0x1080888Fu;
static const SceUInt32 kIdRowButton      = 0x2CF91E93u;
static const SceUInt32 kIdRowAvatar      = 0x5514BA2Du;
static const SceUInt32 kIdRowSender      = 0x5915AABBu;
static const SceUInt32 kIdRowTitle       = 0x1E0A1BCEu;
static const SceUInt32 kIdRowDate        = 0x0F6497C9u;
static const SceUInt32 kIdRowNewBadge    = 0x0505EB40u;
static const SceUInt32 kStrListEmpty     = 0x1E0A1BCEu;

class InvitationListPage;

class InvitationListFactory : public paf::ui::listview::ItemFactory {
public:
	explicit InvitationListFactory(InvitationListPage *owner) : m_owner(owner) {}
	virtual ~InvitationListFactory() {}

	virtual paf::ui::ListItem *Create(CreateParam &param);
	virtual void Start(StartParam &param) { (void)param; }
	virtual void Stop(StopParam &param) { (void)param; }
	virtual void Dispose(DisposeParam &param) { (void)param; }

private:
	InvitationListPage *m_owner;
};

class InvitationListPage : public PageBase {
public:
	InvitationListPage()
		: m_listView(NULL),
		  m_spinner(NULL),
		  m_closeBtn(NULL),
		  m_refreshBtn(NULL),
		  m_emptyText(NULL),
		  m_factory(NULL),
		  m_loading(false),
		  m_coreReady(false),
		  m_segmentReady(false) {}

	virtual ~InvitationListPage()
	{
		if (m_factory != NULL) {
			delete m_factory;
			m_factory = NULL;
		}
	}

	virtual SceInt32 GetPageId() const { return PAGE_ID_LIST; }
	virtual paf::IDParam GetPageResourceId() const { return paf::IDParam(kPageResList); }

	paf::ui::ListItem *BuildRowItem(paf::ui::listview::ItemFactory::CreateParam &param)
	{
		paf::Plugin *plugin = GetApp()->GetPlugin();
		if (plugin == NULL || param.m_parent == NULL)
			return NULL;

		SceSize idx = static_cast<SceSize>(param.m_cell);
		if (idx >= m_snapshot.size())
			return NULL;

		paf::Plugin::TemplateOpenParam tp;
		plugin->TemplateOpen(param.m_parent, paf::IDParam(kIdItemTemplate), tp);
		paf::ui::ListItem *row = static_cast<paf::ui::ListItem *>(
			param.m_parent->GetChild(
				static_cast<int32_t>(param.m_parent->m_children.size()) - 1));
		if (row == NULL)
			return NULL;

		char idBuf[32];
		sce_paf_snprintf(idBuf, sizeof(idBuf), "Item%p", row);

		IntrusivePtr<SiInvitationEntry> entry = m_snapshot[idx];
		if (entry.Get() != NULL && entry->GetInvitation() != NULL) {
			si_core::SiInvitation *inv = entry->GetInvitation();

			paf::ui::Widget *senderW = row->FindChild(paf::IDParam(kIdRowSender), 0);
			if (senderW != NULL) {
				paf::wstring ws;
				paf::common::Utf8ToUtf16(inv->GetFromOnlineId(), &ws, 0);
				static_cast<paf::ui::Text *>(senderW)->SetString(ws);
			}

			paf::ui::Widget *titleW = row->FindChild(paf::IDParam(kIdRowTitle), 0);
			if (titleW != NULL) {
				const paf::string &subj =
					!inv->GetSubject().empty()
						? inv->GetSubject()
						: inv->GetNpTitleDetail().GetNpTitleName();
				paf::wstring ws;
				paf::common::Utf8ToUtf16(subj, &ws, 0);
				static_cast<paf::ui::Text *>(titleW)->SetString(ws);
			}

			paf::ui::Widget *dateW = row->FindChild(paf::IDParam(kIdRowDate), 0);
			if (dateW != NULL && inv->GetReceivedDateTick() > 0) {
				paf::wstring ws = FormatDateTick(inv->GetReceivedDateTick());
				static_cast<paf::ui::Text *>(dateW)->SetString(ws);
			}

			paf::ui::Widget *badgeW = row->FindChild(paf::IDParam(kIdRowNewBadge), 0);
			if (badgeW != NULL) {
				if (!inv->IsSeen())
					badgeW->Show(0xff, NULL, NULL, 0.0f);
				else
					badgeW->Hide(0xff, NULL, NULL, 0.0f);
			}

			paf::ui::Widget *avatarW = row->FindChild(paf::IDParam(kIdRowAvatar), 0);
			if (avatarW != NULL && entry->GetSender().Get() != NULL)
				entry->GetSender()->ApplyAvatarToWidget(avatarW);

			paf::ui::Widget *btnW = row->FindChild(paf::IDParam(kIdRowButton), 0);
			if (btnW != NULL) {
				btnW->AddEventListener(0x10000008, this);
				m_rowIndexMap[btnW] = static_cast<SceUInt32>(idx);
			}
		}

		return row;
	}

	void RefreshListView()
	{
		m_rowIndexMap.clear();
		if (GetApp()->GetDataMgr() != NULL)
			m_snapshot = GetApp()->GetDataMgr()->GetListSnapshot();
		else
			m_snapshot.clear();

		if (m_listView != NULL)
			m_listView->DeleteCell(0, 0, m_listView->GetCellNum(0));

		if (!m_snapshot.empty()) {
			if (m_emptyText != NULL)
				m_emptyText->Hide(0xff, NULL, NULL, 0.0f);
			if (m_listView != NULL)
				m_listView->InsertCell(0, 0, m_snapshot.size());

			paf::vector<IntrusivePtr<UserItem> > senders;
			for (SceSize i = 0; i < m_snapshot.size(); ++i) {
				if (m_snapshot[i].Get() != NULL && m_snapshot[i]->GetSender().Get() != NULL)
					senders.push_back(m_snapshot[i]->GetSender());
			}
			if (!senders.empty() && GetApp()->GetNetworkMgr() != NULL) {
				IntrusivePtr<UserListPayload> pl(new UserListPayload());
				pl->m_users = senders;
				GetApp()->GetEventMgr().PostSubEvent(
					EV_NET_FETCH_PROFILE, 0, 0,
					IntrusivePtr<RefObj>(pl.Get()));
			}
		} else if (m_emptyText != NULL) {
			const wchar_t *s = GetApp()->GetPlugin()->GetString(paf::IDParam(kStrListEmpty));
			if (s != NULL) {
				paf::wstring ws(s);
				static_cast<paf::ui::Text *>(m_emptyText)->SetString(ws);
			}
			m_emptyText->Show(0xff, NULL, NULL, 0.0f);
		}
	}

	void RequestFetchList()
	{
		if (m_loading)
			return;
		m_loading = true;
		StartBusySpinner(m_spinner, m_listView, m_emptyText);
		GetApp()->GetTaskMgr()->Enqueue(CreateListTask(paf::string(), -1));
	}

	virtual void OnActivate(SceInt32 fromPageId, const IntrusivePtr<RefObj> &param)
	{
		(void)fromPageId;
		(void)param;
		if (m_pageWidget == NULL)
			return;

		m_listView = static_cast<paf::ui::ListView *>(
			m_pageWidget->FindChild(paf::IDParam(kIdListView), 0));
		m_spinner = m_pageWidget->FindChild(paf::IDParam(kIdBusySpinner), 0);
		m_closeBtn = m_pageWidget->FindChild(paf::IDParam(kIdBtnClose), 0);
		m_refreshBtn = m_pageWidget->FindChild(paf::IDParam(kIdBtnRefresh), 0);
		m_emptyText = m_pageWidget->FindChild(paf::IDParam(kIdEmptyText), 0);

		if (m_closeBtn != NULL)
			m_closeBtn->AddEventListener(0x10000008, this);
		if (m_refreshBtn != NULL)
			m_refreshBtn->AddEventListener(0x10000008, this);

		if (m_listView != NULL) {
			if (m_factory == NULL)
				m_factory = new InvitationListFactory(this);
			m_listView->SetItemFactory(m_factory);
			if (!m_segmentReady) {
				m_segmentReady = true;
				m_listView->InsertSegment(0, 1);
				m_listView->SetCellSizeDefault(0, paf::math::v4(960.0f, 112.0f, 0.0f, 0.0f));
			}
		}

		if (m_coreReady)
			RequestFetchList();
		else
			StartBusySpinner(m_spinner, m_listView, m_emptyText);
	}

	virtual void OnEvent(const IntrusivePtr<DialogEvent> &ev)
	{
		if (ev.Get() == NULL || !IsActive())
			return;

		switch (ev->m_id) {
		case EV_SI_INIT_DONE: {
			SceInt32 ret = static_cast<SceInt32>(ev->m_valueA);
			if (ret < 0) {
				m_loading = false;
				HideRefreshSpinner(m_spinner, m_listView, NULL);
				ShowErrorAndFinish(ret);
			} else {
				m_coreReady = true;
				RequestFetchList();
			}
			break;
		}
		case EV_SI_LIST_DONE: {
			m_loading = false;
			HideRefreshSpinner(m_spinner, m_listView, NULL);
			SceInt32 ret = static_cast<SceInt32>(ev->m_valueA);
			if (ret < 0) {
				ShowErrorAndFinish(ret);
			} else {
				RefreshListView();
			}
			break;
		}
		case EV_NET_FETCH_PROFILE_DONE:
			RefreshListView();
			break;
		case EV_ERROR_FINISH_OK:
			GetApp()->GetEventMgr().PostMainEvent(
				EV_APP_FINISH, SCE_COMMON_DIALOG_RESULT_ABORTED,
				static_cast<SceInt32>(ev->m_valueA));
			break;
		default:
			break;
		}
	}

	virtual SceInt32 Do(SceInt32 type, paf::ui::Handler *self, paf::ui::Event *ev)
	{
		(void)ev;
		if (!IsActive() || type != 0x10000008 || self == NULL)
			return 0;

		paf::ui::Widget *w = static_cast<paf::ui::Widget *>(self);
		SceUInt32 id = w->m_name.GetIDHash();

		if (id == kIdBtnClose) {
			GetApp()->GetEventMgr().PostMainEvent(
				EV_APP_FINISH, SCE_COMMON_DIALOG_RESULT_USER_CANCELED, 0);
			return 0;
		}

		if (id == kIdBtnRefresh) {
			RequestFetchList();
			return 0;
		}

		paf::map<paf::ui::Widget *, SceUInt32>::iterator it = m_rowIndexMap.find(w);
		if (it != m_rowIndexMap.end() && it->second < m_snapshot.size()) {
			IntrusivePtr<SiInvitationEntry> entry = m_snapshot[it->second];
			if (entry.Get() != NULL && entry->GetInvitation() != NULL) {
				const paf::string &invId = entry->GetInvitation()->GetInvitationId();
				IntrusivePtr<StringPayload> pl(new StringPayload(invId));
				SceInt32 targetPage = entry->GetInvitation()->GetSessionId().empty()
							      ? PAGE_ID_GET
							      : PAGE_ID_DETAIL;
				GetApp()->GetEventMgr().PostMainEvent(
					EV_PAGE_OPEN, targetPage, 0,
					IntrusivePtr<RefObj>(pl.Get()));
			}
		}
		return 0;
	}

private:
	paf::ui::ListView *m_listView;
	paf::ui::Widget *m_spinner;
	paf::ui::Widget *m_closeBtn;
	paf::ui::Widget *m_refreshBtn;
	paf::ui::Widget *m_emptyText;
	InvitationListFactory *m_factory;
	paf::vector<IntrusivePtr<SiInvitationEntry> > m_snapshot;
	paf::map<paf::ui::Widget *, SceUInt32> m_rowIndexMap;
	bool m_loading;
	bool m_coreReady;
	bool m_segmentReady;
};

paf::ui::ListItem *InvitationListFactory::Create(CreateParam &param)
{
	if (m_owner == NULL)
		return NULL;
	return m_owner->BuildRowItem(param);
}

} /* namespace */

PageBase *CreateInvitationListPage()
{
	return new InvitationListPage();
}

} /* namespace si_dlg */
