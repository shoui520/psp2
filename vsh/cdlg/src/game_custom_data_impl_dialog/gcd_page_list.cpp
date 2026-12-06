/*
 * SceNpGameCustomDataDlgImpl (vs0:sys/external/libcdlg_game_custom_data_impl.suprx):
 * DataListPage (pageId=3, res=0x05029453) - received Game Custom Data items list.
 */
#include <stddef.h>
#include <string.h>
#include <scetypes.h>
#include <std/stdio.h>
#include <std/string.h>
#include <wchar.h>
#include <widget/w_list_view.h>
#include <widget/w_list_item.h>
#include <widget/w_button.h>
#include <widget/w_text.h>
#include <widget/w_plane.h>
#include "gcd_common.h"

namespace gcd_dlg {

namespace {

static const SceUInt32 kPageResId          = 0x05029453u;
static const SceUInt32 kWidgetListView     = 0xAD24A0DDu;
static const SceUInt32 kWidgetBackBtn      = 0x7CEDD8B1u;
static const SceUInt32 kWidgetRefreshBtn   = 0xC3494A0Du;
static const SceUInt32 kWidgetSpinner      = 0x73F5917Au;
static const SceUInt32 kWidgetStatusText   = 0x6CCBF889u;
static const SceUInt32 kWidgetEmptyText    = 0xC76C8002u;
static const SceUInt32 kWidgetHeaderTitle  = 0x7F3D2562u;
static const SceUInt32 kWidgetBusyArea     = 0xC35130ECu;
static const SceUInt32 kTemplateListItem   = 0x1080888Fu;
static const SceUInt32 kItemBtnWidget      = 0x2CF91E93u;
static const SceUInt32 kItemAvatarWidget   = 0x3209A5D8u;
static const SceUInt32 kItemSenderText     = 0x5514BA2Du;
static const SceUInt32 kItemDataNameText   = 0x5915AABBu;
static const SceUInt32 kItemDateText       = 0x5A6A405Cu;
static const SceUInt32 kItemNewBadge       = 0x5B86E01Au;
static const SceUInt32 kItemUsedBadge      = 0x6539FFC4u;
static const SceUInt32 kItemExpiredBadge   = 0x6A651ADDu;
static const SceUInt32 kItemBgLeft         = 0x580EB100u;
static const SceUInt32 kItemBgRight        = 0x91661F69u;
static const SceUInt32 kItemPlatformText   = 0x8845B4B2u;
static const SceUInt32 kItemAvatarBg       = 0xB2FEE7F2u;
static const SceUInt32 kStrListTitle       = 0xBE483F79u;
static const SceUInt32 kStrListEmpty       = 0xC0A711E0u;
static const SceUInt32 kStrExpired         = 0xE3A93F91u;
static const SceUInt32 kStrUsed            = 0xE68633CEu;
static const SceUInt32 kStrOtherPlatform   = 0xF2157D33u;
static const SceInt32  kErrListFetch       = (SceInt32)0x8056142Du;

class DataListPage;

class DataListFactory : public paf::ui::listview::ItemFactory {
public:
	explicit DataListFactory(DataListPage *page) : m_page(page) {}
	virtual ~DataListFactory() {}

	virtual paf::ui::ListItem *Create(CreateParam &param);
	virtual void Dispose(DisposeParam &param) { (void)param; }
	virtual void Start(StartParam &param) { (void)param; }
	virtual void Stop(StopParam &param) { (void)param; }

private:
	DataListPage *m_page;
};

class DataListPage : public PageBase {
public:
	DataListPage()
		: m_listView(NULL),
		  m_backBtn(NULL),
		  m_refreshBtn(NULL),
		  m_spinner(NULL),
		  m_statusText(NULL),
		  m_emptyText(NULL),
		  m_factory(NULL),
		  m_inited(false),
		  m_loading(false)
	{
	}

	virtual ~DataListPage()
	{
		if (m_factory != NULL) {
			delete m_factory;
			m_factory = NULL;
		}
	}

	virtual SceInt32 GetPageId() const { return PAGE_ID_DATA_LIST; }
	virtual paf::IDParam GetPageResourceId() const { return paf::IDParam(kPageResId); }

	paf::ui::ListItem *CreateRow(paf::ui::listview::ItemFactory::CreateParam &param)
	{
		paf::Plugin *plugin = GetApp()->GetPlugin();
		if (plugin == NULL || param.m_parent == NULL)
			return NULL;

		paf::Plugin::TemplateOpenParam top;
		plugin->TemplateOpen(param.m_parent, paf::IDParam(kTemplateListItem), top);

		paf::ui::ListItem *item =
			static_cast<paf::ui::ListItem *>(param.m_parent->GetChild(
				static_cast<int32_t>(param.m_parent->m_children.size()) - 1));
		if (item == NULL)
			return NULL;

		char nameBuf[32];
		sce_paf_snprintf(nameBuf, sizeof(nameBuf), "Item%p", static_cast<void *>(item));
		item->SetName(nameBuf);

		if (static_cast<SceSize>(param.m_cell) < m_snapshot.size()) {
			const IntrusivePtr<GcdItemEntry> &entry = m_snapshot[param.m_cell];
			gcd_core::GcdItem *gi = (entry.Get() != NULL) ? entry->GetItem() : NULL;
			IntrusivePtr<UserItem> sender = (entry.Get() != NULL) ? entry->GetSender() : IntrusivePtr<UserItem>();

			paf::ui::Widget *btnW = item->FindChild(paf::IDParam(kItemBtnWidget), 0);
			if (btnW != NULL) {
				btnW->AddEventListener(paf::ui::ButtonBase::CB_BTN_DECIDE, this, 0);
				m_btnIndexMap[btnW] = static_cast<SceSize>(param.m_cell);
			}

			paf::ui::Widget *senderW = item->FindChild(paf::IDParam(kItemSenderText), 0);
			if (senderW != NULL && gi != NULL) {
				paf::wstring ws;
				gcd_core::ConvertUtf8ToUtf16(gi->GetFromOnlineId().c_str(),
							     gi->GetFromOnlineId().size(), ws);
				static_cast<paf::ui::Text *>(senderW)->SetString(ws);
			}

			paf::ui::Widget *nameW = item->FindChild(paf::IDParam(kItemDataNameText), 0);
			if (nameW != NULL && gi != NULL) {
				const paf::string &dn = gi->GetGameDataDetail().GetDataName();
				paf::wstring ws;
				gcd_core::ConvertUtf8ToUtf16(dn.c_str(), dn.size(), ws);
				static_cast<paf::ui::Text *>(nameW)->SetString(ws);
			}

			paf::ui::Widget *dateW = item->FindChild(paf::IDParam(kItemDateText), 0);
			if (dateW != NULL && gi != NULL) {
				paf::wstring dateStr = FormatDateTick(gi->GetReceivedDateTick());
				static_cast<paf::ui::Text *>(dateW)->SetString(dateStr);
			}

			paf::ui::Widget *newW = item->FindChild(paf::IDParam(kItemNewBadge), 0);
			if (newW != NULL && gi != NULL) {
				if (!gi->IsSeen())
					newW->Show(0xff, NULL, NULL, 0.0f);
				else
					newW->Hide(0xff, NULL, NULL, 0.0f);
			}

			paf::ui::Widget *usedW = item->FindChild(paf::IDParam(kItemUsedBadge), 0);
			if (usedW != NULL && gi != NULL) {
				if (gi->IsDataUsed()) {
					const wchar_t *s = plugin->GetString(paf::IDParam(kStrUsed));
					if (s != NULL) {
						paf::wstring ws(s);
						static_cast<paf::ui::Text *>(usedW)->SetString(ws);
					}
					usedW->Show(0xff, NULL, NULL, 0.0f);
				} else {
					usedW->Hide(0xff, NULL, NULL, 0.0f);
				}
			}

			paf::ui::Widget *expW = item->FindChild(paf::IDParam(kItemExpiredBadge), 0);
			if (expW != NULL && entry.Get() != NULL) {
				if (entry->IsExpired()) {
					const wchar_t *s = plugin->GetString(paf::IDParam(kStrExpired));
					if (s != NULL) {
						paf::wstring ws(s);
						static_cast<paf::ui::Text *>(expW)->SetString(ws);
					}
					expW->Show(0xff, NULL, NULL, 0.0f);
				} else {
					expW->Hide(0xff, NULL, NULL, 0.0f);
				}
			}

			paf::ui::Widget *platW = item->FindChild(paf::IDParam(kItemPlatformText), 0);
			if (platW != NULL && entry.Get() != NULL) {
				if (!entry->IsVitaSupported()) {
					const wchar_t *s = plugin->GetString(paf::IDParam(kStrOtherPlatform));
					if (s != NULL) {
						paf::wstring ws(s);
						static_cast<paf::ui::Text *>(platW)->SetString(ws);
					}
					platW->Show(0xff, NULL, NULL, 0.0f);
				} else {
					platW->Hide(0xff, NULL, NULL, 0.0f);
				}
			}

			paf::ui::Widget *avW = item->FindChild(paf::IDParam(kItemAvatarWidget), 0);
			if (avW != NULL && sender.Get() != NULL)
				sender->ApplyAvatarToWidget(avW);

			paf::ui::Widget *avBg = item->FindChild(paf::IDParam(kItemAvatarBg), 0);
			if (avBg != NULL && sender.Get() != NULL)
				AttachUserAvatarBg(avBg, sender);

			(void)kItemBgLeft;
			(void)kItemBgRight;
		}
		return item;
	}

	void RefreshListView()
	{
		if (m_listView == NULL)
			return;

		m_btnIndexMap.clear();
		m_snapshot = GetApp()->GetDataMgr()->GetListSnapshot();
		m_listView->BlockSync();
		m_listView->Clear();
		m_listView->InsertSegment(0, 1);
		if (!m_snapshot.empty()) {
			m_listView->InsertCell(0, 0, static_cast<int32_t>(m_snapshot.size()));
			if (m_emptyText != NULL)
				m_emptyText->Hide(0xff, NULL, NULL, 0.0f);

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
		m_listView->UnblockSync();
	}

	void RequestFetchList()
	{
		if (m_loading)
			return;
		m_loading = true;
		StartBusySpinner(m_statusText, m_spinner, m_refreshBtn);
		GetApp()->GetTaskMgr()->Enqueue(CreateListTask(0, 100));
	}

	virtual void OnActivate(SceInt32 fromPageId, const IntrusivePtr<RefObj> &param)
	{
		(void)fromPageId;
		(void)param;

		if (m_pageWidget == NULL)
			return;

		m_listView = static_cast<paf::ui::ListView *>(
			m_pageWidget->FindChild(paf::IDParam(kWidgetListView), 0));
		m_backBtn = m_pageWidget->FindChild(paf::IDParam(kWidgetBackBtn), 0);
		m_refreshBtn = m_pageWidget->FindChild(paf::IDParam(kWidgetRefreshBtn), 0);
		m_spinner = m_pageWidget->FindChild(paf::IDParam(kWidgetSpinner), 0);
		m_statusText = m_pageWidget->FindChild(paf::IDParam(kWidgetStatusText), 0);
		m_emptyText = m_pageWidget->FindChild(paf::IDParam(kWidgetEmptyText), 0);
		m_busyShowWidget = m_pageWidget->FindChild(paf::IDParam(kWidgetBusyArea), 0);

		paf::ui::Widget *hdrW = m_pageWidget->FindChild(paf::IDParam(kWidgetHeaderTitle), 0);
		if (hdrW != NULL && GetApp()->GetPlugin() != NULL) {
			const wchar_t *s = GetApp()->GetPlugin()->GetString(paf::IDParam(kStrListTitle));
			if (s != NULL) {
				paf::wstring ws(s);
				static_cast<paf::ui::Text *>(hdrW)->SetString(ws);
			}
		}

		if (m_backBtn != NULL)
			m_backBtn->AddEventListener(paf::ui::ButtonBase::CB_BTN_DECIDE, this, 0);
		if (m_refreshBtn != NULL)
			m_refreshBtn->AddEventListener(paf::ui::ButtonBase::CB_BTN_DECIDE, this, 0);

		if (m_listView != NULL && m_factory == NULL) {
			m_factory = new DataListFactory(this);
			m_listView->SetItemFactory(m_factory);
			m_listView->InsertSegment(0, 1);
			paf::math::v4 cellSize(880.0f, 108.0f, 0.0f, 0.0f);
			m_listView->SetCellSizeDefault(0, cellSize);
			m_listView->SetSegmentLayoutType(0, paf::ui::ListView::LAYOUT_TYPE_LIST);
		}

		if (m_inited)
			RefreshListView();
	}

	virtual void OnEvent(const IntrusivePtr<DialogEvent> &ev)
	{
		if (ev.Get() == NULL)
			return;

		switch (ev->m_id) {
		case EV_TASK_INIT_DONE: {
			SceInt32 ret = static_cast<SceInt32>(ev->m_valueA);
			if (ret < 0) {
				ShowErrorAndFinish(ret);
			} else {
				m_inited = true;
				RequestFetchList();
			}
			break;
		}
		case EV_TASK_LIST_DONE: {
			m_loading = false;
			HideRefreshSpinner(m_statusText, m_spinner, m_refreshBtn);
			SceInt32 ret = static_cast<SceInt32>(ev->m_valueA);
			if (ret < 0) {
				if (ret == kErrListFetch)
					ShowErrorDialog(ret, EV_NONE);
				else
					ShowErrorDialog(ret, EV_NONE);
			}
			RefreshListView();
			break;
		}
		case EV_TASK_FATAL_ERROR:
			ShowErrorAndFinish(static_cast<SceInt32>(ev->m_valueA));
			break;
		case EV_NET_FETCH_PROFILE_DONE:
			if (IsActive() && m_listView != NULL)
				RefreshListView();
			break;
		default:
			break;
		}
	}

	virtual int32_t Do(int32_t type, paf::ui::Handler *self, paf::ui::Event *e)
	{
		(void)type;
		(void)e;
		if (self == NULL)
			return 0;

		paf::ui::Widget *w = static_cast<paf::ui::Widget *>(self);
		SceUInt32 hash = w->m_name.GetIDHash();

		switch (hash) {
		case kWidgetBackBtn:
			GetApp()->GetEventMgr().PostMainEvent(EV_APP_FINISH,
							      SCE_COMMON_DIALOG_RESULT_USER_CANCELED);
			break;
		case kWidgetRefreshBtn:
			RequestFetchList();
			break;
		case kItemBtnWidget: {
			paf::map<paf::ui::Widget *, SceSize>::iterator it = m_btnIndexMap.find(w);
			if (it != m_btnIndexMap.end() && it->second < m_snapshot.size() &&
			    m_snapshot[it->second].Get() != NULL &&
			    m_snapshot[it->second]->GetItem() != NULL) {
				const IntrusivePtr<GcdItemEntry> &entry = m_snapshot[it->second];
				IntrusivePtr<StringPayload> idParam(
					new StringPayload(entry->GetItem()->GetItemId()));
				/* Route URL / external app items vs standard detail items */
				if (entry->GetItem()->GetPostType() == "gameData") {
					GetApp()->GetEventMgr().PostMainEvent(
						EV_PAGE_ACTIVATE, PAGE_ID_DATA_DETAIL, 0,
						IntrusivePtr<RefObj>(idParam.Get()));
				} else {
					GetApp()->GetEventMgr().PostMainEvent(
						EV_PAGE_ACTIVATE, PAGE_ID_DATA_GET, 0,
						IntrusivePtr<RefObj>(idParam.Get()));
				}
			}
			break;
		}
		default:
			break;
		}
		return 0;
	}

private:
	paf::ui::ListView *m_listView;
	paf::ui::Widget *m_backBtn;
	paf::ui::Widget *m_refreshBtn;
	paf::ui::Widget *m_spinner;
	paf::ui::Widget *m_statusText;
	paf::ui::Widget *m_emptyText;
	DataListFactory *m_factory;
	paf::vector<IntrusivePtr<GcdItemEntry> > m_snapshot;
	paf::map<paf::ui::Widget *, SceSize> m_btnIndexMap;
	bool m_inited;
	bool m_loading;
};

paf::ui::ListItem *DataListFactory::Create(CreateParam &param)
{
	return (m_page != NULL) ? m_page->CreateRow(param) : NULL;
}

} /* namespace */

PageBase *CreateDataListPage()
{
	return new DataListPage();
}

} /* namespace gcd_dlg */
