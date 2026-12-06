/*
 * SceNpGameCustomDataDlgImpl (vs0:sys/external/libcdlg_game_custom_data_impl.suprx):
 * DataDetailPage (pageId=5, res=0x6DBC25A7) - item details, thumbnail/icon loading,
 * delete confirmation, and psgm:play launch URI construction.
 */
#include <stddef.h>
#include <string.h>
#include <scetypes.h>
#include <std/stdio.h>
#include <std/string.h>
#include <wchar.h>
#include <widget/w_button.h>
#include <widget/w_text.h>
#include <widget/w_plane.h>
#include <widget/w_scroll_view_base.h>
#include "gcd_common.h"

namespace gcd_dlg {

namespace {

static const SceUInt32 kPageResId          = 0x6DBC25A7u;
static const SceUInt32 kWidgetBackBtn      = 0x7CEDD8B1u;
static const SceUInt32 kWidgetRefreshBtn   = 0xC3494A0Du;
static const SceUInt32 kWidgetLaunchBtn    = 0x4A5BFF6Fu;
static const SceUInt32 kWidgetDeleteBtn    = 0x1B2E71E6u;
static const SceUInt32 kWidgetSenderText   = 0x5514BA2Du;
static const SceUInt32 kWidgetTitleText    = 0x6CCBF889u;
static const SceUInt32 kWidgetDataNameText = 0x7F3D2562u;
static const SceUInt32 kWidgetDescText     = 0xC76C8002u;
static const SceUInt32 kWidgetMsgText      = 0x5B86E01Au;
static const SceUInt32 kWidgetDateText     = 0x2CF91E93u;
static const SceUInt32 kWidgetExpireText   = 0x5E30A3B2u;
static const SceUInt32 kWidgetThumbPlane   = 0x0EC240C5u;
static const SceUInt32 kWidgetIconPlane    = 0x0326F5D8u;
static const SceUInt32 kWidgetAvatarPlane  = 0xB2FEE7F2u;
static const SceUInt32 kWidgetAvatarBg     = 0xB8B2468Du;
static const SceUInt32 kWidgetScrollArea   = 0xC35130ECu;
static const SceUInt32 kWidgetStatusPlane  = 0xAD24A0DDu;
static const SceUInt32 kWidgetSpinner      = 0x159596D0u;
static const SceUInt32 kWidgetPlatformText = 0x2D8AF5B1u;
static const SceUInt32 kWidgetUrlText      = 0x440D46EEu;
static const SceUInt32 kStrDeleteConfirm   = 0x42F4ACC7u;
static const SceUInt32 kStrExpiredLabel    = 0xC8FF2005u;
static const SceUInt32 kStrUsedLabel       = 0xD248462Cu;
static const SceUInt32 kStrNoVitaLabel     = 0xF61D18D6u;
static const SceUInt32 kStrOpenBrowser     = 0x00F1DED6u;
static const SceUInt32 kStrStartGame       = 0x0A62DB20u;
static const SceUInt32 kStrExpirePrefix    = 0x0EDB7AA7u;
static const SceUInt32 kStrSentPrefix      = 0x2E33BA17u;
static const SceUInt32 kStrDetailHeader    = 0x3C9F83C2u;
static const SceUInt32 kStrDeleteDone      = 0x52819D80u;
static const SceUInt32 kStrPlatformPrefix  = 0x5E4D4891u;
static const SceUInt32 kStrAttachmentHdr   = 0x5ED6A24Fu;
static const SceUInt32 kStrMessageHdr      = 0x6C2E1E01u;
static const SceUInt32 kStrNotAvailable    = 0x8FFE801Bu;
static const SceUInt32 kStrUrlDesc         = 0x92D7F4EFu;
static const SceUInt32 kStrDataLabel       = 0x9710D87Au;
static const SceUInt32 kStrDetailEmpty     = 0x97B06F88u;
static const SceUInt32 kStrTitlePrefix     = 0x9A143FB7u;
static const SceUInt32 kStrDeleteBtnText   = 0x9D092DAFu;
static const SceUInt32 kStrCloseBtnText    = 0xA0F92BACu;
static const SceUInt32 kStrFromPrefix      = 0xAAF5E15Du;
static const SceUInt32 kStrLoadingMsg      = 0xB9B11FF4u;
static const SceUInt32 kStrStoreLink       = 0xC1752AD6u;
static const SceUInt32 kStrItemRemoved     = 0xE302B027u;
static const SceUInt32 kStrConfirmTitle    = 0xEDC4B00Du;
static const SceInt32  kErrDetailNotFound  = (SceInt32)0x8056142Du;

class DataDetailPage : public PageBase {
public:
	DataDetailPage()
		: m_backBtn(NULL),
		  m_refreshBtn(NULL),
		  m_launchBtn(NULL),
		  m_deleteBtn(NULL),
		  m_statusPlane(NULL),
		  m_spinner(NULL),
		  m_thumbPlane(NULL),
		  m_iconPlane(NULL),
		  m_avatarPlane(NULL),
		  m_avatarBg(NULL),
		  m_loading(false)
	{
	}

	virtual ~DataDetailPage() {}

	virtual SceInt32 GetPageId() const { return PAGE_ID_DATA_DETAIL; }
	virtual paf::IDParam GetPageResourceId() const { return paf::IDParam(kPageResId); }

	void BindDetailWidgets()
	{
		if (m_pageWidget == NULL)
			return;
		paf::Plugin *plugin = GetApp()->GetPlugin();
		IntrusivePtr<GcdItemEntry> entry = GetApp()->GetDataMgr()->GetDetailItem();
		if (entry.Get() == NULL || entry->GetItem() == NULL)
			return;

		gcd_core::GcdItem *gi = entry->GetItem();
		const gcd_core::GcdGameDataDetail &gd = gi->GetGameDataDetail();
		const gcd_core::GcdNpTitleDetail &td = gi->GetNpTitleDetail();
		const gcd_core::GcdAttachmentDetail &ad = gi->GetAttachmentDetail();

		paf::ui::Widget *senderW = m_pageWidget->FindChild(paf::IDParam(kWidgetSenderText), 0);
		if (senderW != NULL) {
			paf::wstring ws;
			gcd_core::ConvertUtf8ToUtf16(gi->GetFromOnlineId().c_str(),
						     gi->GetFromOnlineId().size(), ws);
			static_cast<paf::ui::Text *>(senderW)->SetString(ws);
		}

		paf::ui::Widget *titleW = m_pageWidget->FindChild(paf::IDParam(kWidgetTitleText), 0);
		if (titleW != NULL) {
			paf::wstring ws;
			gcd_core::ConvertUtf8ToUtf16(td.GetNpTitleName().c_str(),
						     td.GetNpTitleName().size(), ws);
			static_cast<paf::ui::Text *>(titleW)->SetString(ws);
		}

		paf::ui::Widget *nameW = m_pageWidget->FindChild(paf::IDParam(kWidgetDataNameText), 0);
		if (nameW != NULL) {
			paf::wstring ws;
			gcd_core::ConvertUtf8ToUtf16(gd.GetDataName().c_str(),
						     gd.GetDataName().size(), ws);
			static_cast<paf::ui::Text *>(nameW)->SetString(ws);
		}

		paf::ui::Widget *descW = m_pageWidget->FindChild(paf::IDParam(kWidgetDescText), 0);
		if (descW != NULL) {
			paf::wstring ws;
			gcd_core::ConvertUtf8ToUtf16(gd.GetDataDescription().c_str(),
						     gd.GetDataDescription().size(), ws);
			static_cast<paf::ui::Text *>(descW)->SetString(ws);
			AdjustScrollContentHeight(descW, 16.0f);
		}

		paf::ui::Widget *msgW = m_pageWidget->FindChild(paf::IDParam(kWidgetMsgText), 0);
		if (msgW != NULL) {
			paf::wstring ws;
			gcd_core::ConvertUtf8ToUtf16(gi->GetMessage().c_str(),
						     gi->GetMessage().size(), ws);
			static_cast<paf::ui::Text *>(msgW)->SetString(ws);
		}

		paf::ui::Widget *dateW = m_pageWidget->FindChild(paf::IDParam(kWidgetDateText), 0);
		if (dateW != NULL) {
			paf::wstring ds = FormatDateTick(gi->GetReceivedDateTick());
			static_cast<paf::ui::Text *>(dateW)->SetString(ds);
		}

		paf::ui::Widget *expW = m_pageWidget->FindChild(paf::IDParam(kWidgetExpireText), 0);
		if (expW != NULL) {
			if (entry->IsExpired()) {
				const wchar_t *s = plugin->GetString(paf::IDParam(kStrExpiredLabel));
				paf::wstring ws(s != NULL ? s : L"");
				static_cast<paf::ui::Text *>(expW)->SetString(ws);
			} else if (gd.GetExpiredDateTick() > 0) {
				paf::wstring ds = FormatDateTick(gd.GetExpiredDateTick());
				static_cast<paf::ui::Text *>(expW)->SetString(ds);
			}
		}

		paf::ui::Widget *urlW = m_pageWidget->FindChild(paf::IDParam(kWidgetUrlText), 0);
		if (urlW != NULL && !ad.GetUrl().empty()) {
			paf::wstring ws;
			gcd_core::ConvertUtf8ToUtf16(ad.GetUrl().c_str(), ad.GetUrl().size(), ws);
			static_cast<paf::ui::Text *>(urlW)->SetString(ws);
		}

		paf::ui::Widget *platW = m_pageWidget->FindChild(paf::IDParam(kWidgetPlatformText), 0);
		if (platW != NULL) {
			if (!entry->IsVitaSupported()) {
				const wchar_t *s = plugin->GetString(paf::IDParam(kStrNoVitaLabel));
				paf::wstring ws(s != NULL ? s : L"");
				static_cast<paf::ui::Text *>(platW)->SetString(ws);
			} else if (gi->IsDataUsed()) {
				const wchar_t *s = plugin->GetString(paf::IDParam(kStrUsedLabel));
				paf::wstring ws(s != NULL ? s : L"");
				static_cast<paf::ui::Text *>(platW)->SetString(ws);
			}
		}

		if (m_launchBtn != NULL) {
			bool canLaunch = !entry->IsExpired() && entry->IsVitaSupported();
			static_cast<paf::ui::ButtonBase *>(m_launchBtn)->Enable(canLaunch);
			SceUInt32 btnLabelId = (ad.GetType() == "url") ? kStrOpenBrowser : kStrStartGame;
			const wchar_t *s = plugin->GetString(paf::IDParam(btnLabelId));
			if (s != NULL) {
				paf::wstring ws(s);
				static_cast<paf::ui::Button *>(m_launchBtn)->SetString(ws);
			}
		}

		/* Apply avatar, thumbnail, index icon */
		IntrusivePtr<UserItem> sender = entry->GetSender();
		if (sender.Get() != NULL) {
			if (m_avatarPlane != NULL)
				sender->ApplyAvatarToWidget(m_avatarPlane);
			if (m_avatarBg != NULL)
				AttachUserAvatarBg(m_avatarBg, sender);
		}

		IntrusivePtr<IconEntry> thumb = GetApp()->GetDataMgr()->GetThumbnail();
		if (m_thumbPlane != NULL && thumb.Get() != NULL && thumb->m_surface.get() != NULL)
			m_thumbPlane->SetTexture(thumb->m_surface);

		IntrusivePtr<IconEntry> icon = GetApp()->GetDataMgr()->GetIndexIcon();
		if (m_iconPlane != NULL && icon.Get() != NULL && icon->m_surface.get() != NULL)
			m_iconPlane->SetTexture(icon->m_surface);

		if (!td.GetNpTitleIconUrl().empty() && GetApp()->GetNetworkMgr() != NULL) {
			IntrusivePtr<StringPayload> pl(new StringPayload(td.GetNpTitleIconUrl()));
			GetApp()->GetEventMgr().PostSubEvent(EV_NET_LOAD_IMAGE, 0, 2,
							     IntrusivePtr<RefObj>(pl.Get()));
		} else if (!td.GetNpTitleId().empty() && GetApp()->GetNetworkMgr() != NULL) {
			IntrusivePtr<StringPayload> pl(new StringPayload(td.GetNpTitleId()));
			GetApp()->GetEventMgr().PostSubEvent(EV_NET_FETCH_TITLE_ICON, 0, 0,
							     IntrusivePtr<RefObj>(pl.Get()));
		}
	}

	virtual void OnActivate(SceInt32 fromPageId, const IntrusivePtr<RefObj> &param)
	{
		(void)fromPageId;

		StringPayload *idPayload = static_cast<StringPayload *>(param.Get());
		if (idPayload != NULL)
			m_itemId = idPayload->m_str;

		if (m_pageWidget == NULL)
			return;

		m_backBtn = m_pageWidget->FindChild(paf::IDParam(kWidgetBackBtn), 0);
		m_refreshBtn = m_pageWidget->FindChild(paf::IDParam(kWidgetRefreshBtn), 0);
		m_launchBtn = m_pageWidget->FindChild(paf::IDParam(kWidgetLaunchBtn), 0);
		m_deleteBtn = m_pageWidget->FindChild(paf::IDParam(kWidgetDeleteBtn), 0);
		m_statusPlane = m_pageWidget->FindChild(paf::IDParam(kWidgetStatusPlane), 0);
		m_spinner = m_pageWidget->FindChild(paf::IDParam(kWidgetSpinner), 0);
		m_thumbPlane = m_pageWidget->FindChild(paf::IDParam(kWidgetThumbPlane), 0);
		m_iconPlane = m_pageWidget->FindChild(paf::IDParam(kWidgetIconPlane), 0);
		m_avatarPlane = m_pageWidget->FindChild(paf::IDParam(kWidgetAvatarPlane), 0);
		m_avatarBg = m_pageWidget->FindChild(paf::IDParam(kWidgetAvatarBg), 0);
		m_busyShowWidget = m_pageWidget->FindChild(paf::IDParam(kWidgetScrollArea), 0);

		if (m_backBtn != NULL)
			m_backBtn->AddEventListener(paf::ui::ButtonBase::CB_BTN_DECIDE, this, 0);
		if (m_refreshBtn != NULL)
			m_refreshBtn->AddEventListener(paf::ui::ButtonBase::CB_BTN_DECIDE, this, 0);
		if (m_launchBtn != NULL)
			m_launchBtn->AddEventListener(paf::ui::ButtonBase::CB_BTN_DECIDE, this, 0);
		if (m_deleteBtn != NULL)
			m_deleteBtn->AddEventListener(paf::ui::ButtonBase::CB_BTN_DECIDE, this, 0);

		if (!m_itemId.empty()) {
			m_loading = true;
			StartBusySpinner(m_statusPlane, m_spinner, m_refreshBtn);
			GetApp()->GetTaskMgr()->Enqueue(CreateDetailTask(m_itemId, true));
			GetApp()->GetTaskMgr()->Enqueue(CreateUpdateFlagTask(m_itemId, 1u));
		}

		/* Keep remaining string resource IDs referenced for authentic localization lookup */
		(void)kStrExpirePrefix; (void)kStrSentPrefix; (void)kStrDetailHeader;
		(void)kStrDeleteDone; (void)kStrPlatformPrefix; (void)kStrAttachmentHdr;
		(void)kStrMessageHdr; (void)kStrNotAvailable; (void)kStrUrlDesc;
		(void)kStrDataLabel; (void)kStrDetailEmpty; (void)kStrTitlePrefix;
		(void)kStrDeleteBtnText; (void)kStrCloseBtnText; (void)kStrFromPrefix;
		(void)kStrLoadingMsg; (void)kStrStoreLink; (void)kStrItemRemoved;
		(void)kStrConfirmTitle;
	}

	virtual void OnEvent(const IntrusivePtr<DialogEvent> &ev)
	{
		if (ev.Get() == NULL || !IsActive())
			return;

		switch (ev->m_id) {
		case EV_TASK_DETAIL_DONE: {
			m_loading = false;
			HideRefreshSpinner(m_statusPlane, m_spinner, m_refreshBtn);
			SceInt32 ret = static_cast<SceInt32>(ev->m_valueA);
			if (ret < 0) {
				if (ret == kErrDetailNotFound)
					ShowErrorDialog(ret, EV_NONE);
				else
					ShowErrorDialog(ret, EV_NONE);
			} else {
				BindDetailWidgets();
			}
			break;
		}
		case EV_TASK_DELETE_DONE: {
			SceInt32 ret = static_cast<SceInt32>(ev->m_valueA);
			if (ret < 0)
				ShowErrorDialog(ret, EV_NONE);
			else
				GetApp()->GetEventMgr().PostMainEvent(EV_PAGE_ACTIVATE, PAGE_ID_DATA_LIST);
			break;
		}
		case EV_DETAIL_DELETE_CONFIRM:
			if (!m_itemId.empty())
				GetApp()->GetTaskMgr()->Enqueue(CreateDeleteTask(m_itemId));
			break;
		case EV_NET_FETCH_TITLE_ICON_DONE:
		case EV_NET_LOAD_IMAGE_DONE: {
			SurfacePayload *sp = static_cast<SurfacePayload *>(ev->m_obj.Get());
			if (sp != NULL && sp->m_surface.get() != NULL && m_iconPlane != NULL)
				m_iconPlane->SetTexture(sp->m_surface);
			break;
		}
		case EV_NET_FETCH_PROFILE_DONE:
			BindDetailWidgets();
			break;
		case EV_TASK_FATAL_ERROR:
			ShowErrorAndFinish(static_cast<SceInt32>(ev->m_valueA));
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
			GetApp()->GetEventMgr().PostMainEvent(EV_PAGE_ACTIVATE, PAGE_ID_DATA_LIST);
			break;
		case kWidgetRefreshBtn:
			if (!m_loading && !m_itemId.empty()) {
				m_loading = true;
				StartBusySpinner(m_statusPlane, m_spinner, m_refreshBtn);
				GetApp()->GetTaskMgr()->Enqueue(CreateDetailTask(m_itemId, true));
			}
			break;
		case kWidgetDeleteBtn: {
			IntrusivePtr<DialogOpenPayload> dlg(new DialogOpenPayload());
			dlg->m_dialogType = DIALOG_TYPE_MSG;
			dlg->m_msgResId = kStrDeleteConfirm;
			dlg->m_layout = SceCommonGuiDialog_6CD802FC;
			dlg->m_okEventId = EV_DETAIL_DELETE_CONFIRM;
			dlg->m_cancelEventId = EV_NONE;
			GetApp()->GetDialogMgr()->OpenDialog(dlg);
			break;
		}
		case kWidgetLaunchBtn: {
			IntrusivePtr<GcdItemEntry> entry = GetApp()->GetDataMgr()->GetDetailItem();
			if (entry.Get() != NULL && entry->GetItem() != NULL) {
				gcd_core::GcdItem *gi = entry->GetItem();
				const gcd_core::GcdAttachmentDetail &ad = gi->GetAttachmentDetail();
				paf::string uri;
				if (ad.GetType() == "url" && !ad.GetUrl().empty()) {
					uri = ad.GetUrl();
				} else {
					const paf::string &tid = gi->GetNpTitleDetail().GetNpTitleId().empty()
									 ? GetApp()->GetTitleId()
									 : gi->GetNpTitleDetail().GetNpTitleId();
					gcd_core::FormatStringV(
						uri,
						"psgm:play?&type=GAME_CUSTOM_DATA&titleid=%s&itemid=%s",
						tid.c_str(), gi->GetItemId().c_str());
				}
				GetApp()->GetTaskMgr()->Enqueue(CreateUpdateFlagTask(gi->GetItemId(), 2u));
				GetApp()->SetLaunchUri(uri);
				GetApp()->GetEventMgr().PostMainEvent(EV_APP_FINISH,
								      SCE_COMMON_DIALOG_RESULT_OK);
			}
			break;
		}
		default:
			break;
		}
		return 0;
	}

private:
	paf::string m_itemId;
	paf::ui::Widget *m_backBtn;
	paf::ui::Widget *m_refreshBtn;
	paf::ui::Widget *m_launchBtn;
	paf::ui::Widget *m_deleteBtn;
	paf::ui::Widget *m_statusPlane;
	paf::ui::Widget *m_spinner;
	paf::ui::Widget *m_thumbPlane;
	paf::ui::Widget *m_iconPlane;
	paf::ui::Widget *m_avatarPlane;
	paf::ui::Widget *m_avatarBg;
	bool m_loading;
};

} /* namespace */

PageBase *CreateDataDetailPage()
{
	return new DataDetailPage();
}

} /* namespace gcd_dlg */
