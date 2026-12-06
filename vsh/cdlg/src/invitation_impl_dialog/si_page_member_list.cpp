/*
 * SceInvitationDlgImplPlugin (vs0:sys/external/libcdlg_invitation_impl.suprx):
 * MemberListPage (pageId=9, res=0x66E41E43) - session member list view (`item%p`).
 */
#include <stddef.h>
#include <scetypes.h>
#include <std/stdio.h>
#include <std/string.h>
#include <common/char_encoding.h>
#include "si_common.h"

namespace si_dlg {

namespace {

static const SceUInt32 kIdListView       = 0x06FA09E9u;
static const SceUInt32 kIdBtnBack        = 0x0718B0BAu;
static const SceUInt32 kIdBusySpinner    = 0x0F046499u;
static const SceUInt32 kIdEmptyText      = 0x310FEAC1u;
static const SceUInt32 kIdItemTemplate   = 0x58B39DAEu;
static const SceUInt32 kIdRowAvatar      = 0x9A9AF90Du;
static const SceUInt32 kIdRowOnlineId    = 0xC194A5D5u;
static const SceUInt32 kIdRowPlatform    = 0xC35130ECu;
static const SceUInt32 kIdRowCreatorIcon = 0xCBE73C7Au;
static const SceUInt32 kIdRowButton      = 0xF18A9EC4u;
static const SceUInt32 kStrNoMembers     = 0x0A7A04C4u;

class MemberListPage;

class MemberListFactory : public paf::ui::listview::ItemFactory {
public:
	explicit MemberListFactory(MemberListPage *owner) : m_owner(owner) {}
	virtual ~MemberListFactory() {}

	virtual paf::ui::ListItem *Create(CreateParam &param);
	virtual void Start(StartParam &param) { (void)param; }
	virtual void Stop(StopParam &param) { (void)param; }
	virtual void Dispose(DisposeParam &param) { (void)param; }

private:
	MemberListPage *m_owner;
};

class MemberListPage : public PageBase {
public:
	MemberListPage()
		: m_listView(NULL),
		  m_backBtn(NULL),
		  m_spinner(NULL),
		  m_emptyText(NULL),
		  m_factory(NULL),
		  m_returnPageId(PAGE_ID_DETAIL),
		  m_segmentReady(false) {}

	virtual ~MemberListPage()
	{
		if (m_factory != NULL) {
			delete m_factory;
			m_factory = NULL;
		}
	}

	virtual SceInt32 GetPageId() const { return PAGE_ID_MEMBER_LIST; }
	virtual paf::IDParam GetPageResourceId() const { return paf::IDParam(kPageResMemberList); }

	paf::ui::ListItem *BuildMemberRow(paf::ui::listview::ItemFactory::CreateParam &param)
	{
		paf::Plugin *plugin = GetApp()->GetPlugin();
		if (plugin == NULL || param.m_parent == NULL)
			return NULL;

		SceSize idx = static_cast<SceSize>(param.m_cell);
		if (idx >= m_members.size())
			return NULL;

		paf::Plugin::TemplateOpenParam tp;
		plugin->TemplateOpen(param.m_parent, paf::IDParam(kIdItemTemplate), tp);
		paf::ui::ListItem *row = static_cast<paf::ui::ListItem *>(
			param.m_parent->GetChild(
				static_cast<int32_t>(param.m_parent->m_children.size()) - 1));
		if (row == NULL)
			return NULL;

		char idBuf[32];
		sce_paf_snprintf(idBuf, sizeof(idBuf), "item%p", row);

		const IntrusivePtr<UserItem> &user = m_members[idx];
		if (user.Get() != NULL) {
			paf::ui::Widget *nameW = row->FindChild(paf::IDParam(kIdRowOnlineId), 0);
			if (nameW != NULL) {
				paf::wstring ws;
				paf::common::Utf8ToUtf16(user->GetOnlineId(), &ws, 0);
				static_cast<paf::ui::Text *>(nameW)->SetString(ws);
			}

			paf::ui::Widget *avatarW = row->FindChild(paf::IDParam(kIdRowAvatar), 0);
			if (avatarW != NULL) {
				user->ApplyAvatarToWidget(avatarW);
				AttachUserAvatarBg(avatarW, user);
			}

			paf::ui::Widget *platW = row->FindChild(paf::IDParam(kIdRowPlatform), 0);
			if (platW != NULL && idx < m_platforms.size()) {
				paf::wstring ws;
				paf::common::Utf8ToUtf16(m_platforms[idx], &ws, 0);
				static_cast<paf::ui::Text *>(platW)->SetString(ws);
			}

			paf::ui::Widget *creatorW =
				row->FindChild(paf::IDParam(kIdRowCreatorIcon), 0);
			if (creatorW != NULL) {
				if (!m_creatorId.empty() && user->GetOnlineId() == m_creatorId)
					creatorW->Show(0xff, NULL, NULL, 0.0f);
				else
					creatorW->Hide(0xff, NULL, NULL, 0.0f);
			}

			paf::ui::Widget *btnW = row->FindChild(paf::IDParam(kIdRowButton), 0);
			if (btnW != NULL)
				btnW->AddEventListener(0x10000008, this);
		}

		return row;
	}

	void PopulateMembers()
	{
		m_members.clear();
		m_platforms.clear();
		m_creatorId.clear();

		if (GetApp()->GetDataMgr() != NULL) {
			IntrusivePtr<si_core::SiSession> sess =
				GetApp()->GetDataMgr()->GetCurrentSession();
			if (sess.Get() != NULL) {
				m_creatorId = sess->GetSessionCreator();
				const paf::vector<si_core::SiMemberInfo> &src = sess->GetMembers();
				for (SceSize i = 0; i < src.size(); ++i) {
					IntrusivePtr<UserItem> u =
						GetApp()->GetDataMgr()->GetOrCreateUser(
							src[i].onlineId.c_str());
					if (u.Get() != NULL) {
						m_members.push_back(u);
						m_platforms.push_back(src[i].platform);
					}
				}
			}
		}

		if (m_listView != NULL)
			m_listView->DeleteCell(0, 0, m_listView->GetCellNum(0));

		if (!m_members.empty()) {
			if (m_emptyText != NULL)
				m_emptyText->Hide(0xff, NULL, NULL, 0.0f);
			if (m_listView != NULL)
				m_listView->InsertCell(0, 0, m_members.size());

			IntrusivePtr<UserListPayload> pl(new UserListPayload());
			pl->m_users = m_members;
			GetApp()->GetEventMgr().PostSubEvent(
				EV_NET_FETCH_PROFILE, 0, 0,
				IntrusivePtr<RefObj>(pl.Get()));
		} else if (m_emptyText != NULL) {
			const wchar_t *s =
				GetApp()->GetPlugin()->GetString(paf::IDParam(kStrNoMembers));
			if (s != NULL) {
				paf::wstring ws(s);
				static_cast<paf::ui::Text *>(m_emptyText)->SetString(ws);
			}
			m_emptyText->Show(0xff, NULL, NULL, 0.0f);
		}
	}

	virtual void OnActivate(SceInt32 fromPageId, const IntrusivePtr<RefObj> &param)
	{
		m_returnPageId = (fromPageId != PAGE_ID_NONE) ? fromPageId : PAGE_ID_DETAIL;
		if (m_pageWidget == NULL)
			return;

		if (param.Get() != NULL) {
			StringPayload *sp = static_cast<StringPayload *>(param.Get());
			m_sessionId = sp->m_str;
		}
		if (m_sessionId.empty())
			m_sessionId = GetApp()->GetSessionId();

		m_listView = static_cast<paf::ui::ListView *>(
			m_pageWidget->FindChild(paf::IDParam(kIdListView), 0));
		m_backBtn = m_pageWidget->FindChild(paf::IDParam(kIdBtnBack), 0);
		m_spinner = m_pageWidget->FindChild(paf::IDParam(kIdBusySpinner), 0);
		m_emptyText = m_pageWidget->FindChild(paf::IDParam(kIdEmptyText), 0);

		if (m_backBtn != NULL)
			m_backBtn->AddEventListener(0x10000008, this);

		if (m_listView != NULL) {
			if (m_factory == NULL)
				m_factory = new MemberListFactory(this);
			m_listView->SetItemFactory(m_factory);
			if (!m_segmentReady) {
				m_segmentReady = true;
				m_listView->InsertSegment(0, 1);
				m_listView->SetCellSizeDefault(0, paf::math::v4(960.0f, 96.0f, 0.0f, 0.0f));
			}
		}

		PopulateMembers();
		if (!m_sessionId.empty()) {
			StartBusySpinner(m_spinner, NULL, NULL);
			GetApp()->GetTaskMgr()->Enqueue(
				CreateSessionInfoTask(m_sessionId, false));
		}
	}

	virtual void OnEvent(const IntrusivePtr<DialogEvent> &ev)
	{
		if (ev.Get() == NULL || !IsActive())
			return;

		switch (ev->m_id) {
		case EV_SI_SESSION_INFO_DONE: {
			HideRefreshSpinner(m_spinner, NULL, NULL);
			SceInt32 ret = static_cast<SceInt32>(ev->m_valueA);
			if (ret < 0 && ret != kErrAlreadySent)
				ShowErrorDialog(ret);
			else
				PopulateMembers();
			break;
		}
		case EV_NET_FETCH_PROFILE_DONE:
			PopulateMembers();
			break;
		default:
			PageBase::OnEvent(ev);
			break;
		}
	}

	virtual SceInt32 Do(SceInt32 type, paf::ui::Handler *self, paf::ui::Event *ev)
	{
		(void)ev;
		if (type == 0x10000008 && self == m_backBtn) {
			GetApp()->GetPageMgr()->SwitchToPage(m_returnPageId);
			return SCE_OK;
		}
		return PageBase::Do(type, self, ev);
	}

private:
	paf::ui::ListView *m_listView;
	paf::ui::Widget *m_backBtn;
	paf::ui::Widget *m_spinner;
	paf::ui::Widget *m_emptyText;
	MemberListFactory *m_factory;
	paf::string m_sessionId;
	paf::string m_creatorId;
	paf::vector<IntrusivePtr<UserItem> > m_members;
	paf::vector<paf::string> m_platforms;
	SceInt32 m_returnPageId;
	bool m_segmentReady;
};

paf::ui::ListItem *MemberListFactory::Create(CreateParam &param)
{
	return (m_owner != NULL) ? m_owner->BuildMemberRow(param) : NULL;
}

} /* namespace */

PageBase *CreateMemberListPage()
{
	return new MemberListPage();
}

} /* namespace si_dlg */
