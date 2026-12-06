/*
 * SceNpGameCustomDataDlgImpl (vs0:sys/external/libcdlg_game_custom_data_impl.suprx):
 * DataSendPage (pageId=2, res=0xDC1B805E) - compose & send Game Custom Data or URL.
 */
#include <stddef.h>
#include <string.h>
#include <scetypes.h>
#include <std/stdio.h>
#include <std/string.h>
#include <wchar.h>
#include <widget/w_button.h>
#include <widget/w_text.h>
#include <widget/w_text_box.h>
#include <widget/w_plane.h>
#include "gcd_common.h"

namespace gcd_dlg {

namespace {

static const SceUInt32 kPageResId            = 0xDC1B805Eu;
static const SceUInt32 kWidgetSendBtn        = 0xA6E49C81u;
static const SceUInt32 kWidgetBackBtn        = 0x7CEDD8B1u;
static const SceUInt32 kWidgetAddAddressBtn  = 0x569E4E3Eu;
static const SceUInt32 kWidgetMessageBox     = 0x5F45173Au;
static const SceUInt32 kWidgetTitleText      = 0x6CCBF889u;
static const SceUInt32 kWidgetDataNameText   = 0x0EDB7AA7u;
static const SceUInt32 kWidgetDataDescText   = 0xC76C8002u;
static const SceUInt32 kWidgetExpireText     = 0x5ED6A24Fu;
static const SceUInt32 kWidgetPlatformText   = 0x2D8AF5B1u;
static const SceUInt32 kWidgetUrlText        = 0x440D46EEu;
static const SceUInt32 kWidgetThumbPlane     = 0x0EC240C5u;
static const SceUInt32 kWidgetIconPlane      = 0x0326F5D8u;
static const SceUInt32 kWidgetAddrContainer  = 0xC35130ECu;
static const SceUInt32 kTemplateAddrChip     = 0x0E87AE1Cu;
static const SceUInt32 kTemplateAddrBtn      = 0xACD22878u;
static const SceUInt32 kStrDiscardConfirm    = 0x08502E93u;
static const SceUInt32 kStrSendingProgress   = 0xB608AFF2u;
static const SceUInt32 kStrWaitMsg           = 0x632B6733u;
static const SceUInt32 kStrNotSignedIn       = 0x42D4C19Bu;
static const SceUInt32 kStrConfirmSend       = 0x42F4ACC7u;
static const SceUInt32 kStrSendTitle         = 0x14436D62u;
static const SceUInt32 kStrAddresseeLabel    = 0x2C7000CBu;
static const SceUInt32 kStrMsgHint           = 0x3A42D037u;
static const SceUInt32 kStrDataHeader        = 0x43E3087Cu;
static const SceUInt32 kStrNoRecipientErr    = 0x46FBF81Du;
static const SceUInt32 kStrSendFailed        = 0x6567DA25u;
static const SceUInt32 kStrExpireFmt         = 0x6D62228Cu;
static const SceUInt32 kStrPs4Name           = 0x7A643DB0u;
static const SceUInt32 kStrVitaName          = 0x7F2E2B9Fu;
static const SceUInt32 kStrBothPlatforms     = 0x84EC4936u;
static const SceUInt32 kStrUrlHeader         = 0x92D7F4EFu;
static const SceUInt32 kStrTitleHeader       = 0x9A143FB7u;
static const SceUInt32 kStrSendBtnLabel      = 0xABF505A6u;
static const SceUInt32 kStrLoadingText       = 0xB9B11FF4u;
static const SceUInt32 kStrTooManyUsers      = 0xBF37B2AAu;
static const SceUInt32 kStrCancelSend        = 0xC03266BDu;
static const SceUInt32 kStrSendDone          = 0xC3C7D798u;
static const SceUInt32 kStrNetworkErr        = 0xC5D23822u;
static const SceUInt32 kStrBusyRetry         = 0xD137ABFFu;
static const SceUInt32 kStrUrlNotice         = 0xE2C01FF5u;
static const SceUInt32 kStrDataSizeLimit     = 0xEE80FB8Eu;
static const SceInt32  kErrSendBusy          = (SceInt32)0x80109005u;
static const SceInt32  kErrSendInvalid       = (SceInt32)0x80109004u;
static const SceInt32  kErrWebApiCanceled    = (SceInt32)0x80552907u;
static const SceInt32  kErrWebApiRejected    = (SceInt32)0x80559C07u;
static const SceInt32  kErrSendServer        = (SceInt32)0x8056142Du;

class DataSendPage : public PageBase {
public:
	DataSendPage()
		: m_sendBtn(NULL),
		  m_backBtn(NULL),
		  m_addBtn(NULL),
		  m_msgBox(NULL),
		  m_addrContainer(NULL),
		  m_thumbPlane(NULL),
		  m_iconPlane(NULL),
		  m_inited(false),
		  m_sending(false),
		  m_assumeSent(false),
		  m_dirty(false)
	{
	}

	virtual ~DataSendPage() {}

	virtual SceInt32 GetPageId() const { return PAGE_ID_DATA_SEND; }
	virtual paf::IDParam GetPageResourceId() const { return paf::IDParam(kPageResId); }

	bool IsUserEditEnabled() const
	{
		const SceGameCustomDataDialogParam &param = GetApp()->GetDialogParam();
		if (param.dataParam == NULL)
			return true;
		SceGameCustomDataDialogAddressType at =
			(param.mode == SCE_GAME_CUSTOM_DATA_DIALOG_MODE_SEND_URL)
				? param.dataParam->SendUrlInfo.addressParam.addressType
				: param.dataParam->SendInfo.addressParam.addressType;
		return at == SCE_GAME_CUSTOM_DATA_DIALOG_ADDRESS_TYPE_USERENABLE;
	}

	bool IsAssumeSendEnabled() const
	{
		const SceGameCustomDataDialogParam &param = GetApp()->GetDialogParam();
		if (param.dataParam == NULL)
			return false;
		SceGameCustomDataDialogOptions opts =
			(param.mode == SCE_GAME_CUSTOM_DATA_DIALOG_MODE_SEND_URL)
				? param.dataParam->SendUrlInfo.options
				: param.dataParam->SendInfo.options;
		return (opts & SCE_GAME_CUSTOM_DATA_DIALOG_OPTION_ASSUME_SEND) != 0 &&
		       !IsUserEditEnabled();
	}

	void RebuildRecipientChips()
	{
		if (m_addrContainer == NULL || GetApp()->GetPlugin() == NULL)
			return;

		paf::Plugin *plugin = GetApp()->GetPlugin();
		const paf::vector<IntrusivePtr<UserItem> > &users = GetApp()->GetSendState().m_selectedUsers;

		/* Clear old chips */
		while (m_addrContainer->m_children.size() > 0) {
			paf::ui::Widget *ch = m_addrContainer->GetChild(0);
			if (ch != NULL)
				m_addrContainer->RemoveChild(ch);
			else
				break;
		}

		for (SceSize i = 0; i < users.size(); ++i) {
			paf::Plugin::TemplateOpenParam top;
			plugin->TemplateOpen(m_addrContainer, paf::IDParam(kTemplateAddrChip), top);
			paf::ui::Widget *chip = m_addrContainer->GetChild(
				static_cast<int32_t>(m_addrContainer->m_children.size()) - 1);
			if (chip != NULL) {
				char nameBuf[32];
				sce_paf_snprintf(nameBuf, sizeof(nameBuf), "address%u",
						 static_cast<unsigned int>(i));
				chip->SetName(nameBuf);

				paf::wstring oidW;
				gcd_core::ConvertUtf8ToUtf16(users[i]->GetOnlineId().c_str(),
							     users[i]->GetOnlineId().size(), oidW);
				static_cast<paf::ui::Text *>(chip)->SetString(oidW);

				paf::ui::Widget *btn = chip->FindChild(paf::IDParam(kTemplateAddrBtn), 0);
				if (btn != NULL) {
					char btnBuf[32];
					sce_paf_snprintf(btnBuf, sizeof(btnBuf), "button%u",
							 static_cast<unsigned int>(i));
					btn->SetName(btnBuf);
					btn->AddEventListener(paf::ui::ButtonBase::CB_BTN_DECIDE, this, 0);
				}
			}
		}

		if (m_sendBtn != NULL) {
			bool canSend = !users.empty() && m_inited && !m_sending;
			static_cast<paf::ui::ButtonBase *>(m_sendBtn)->Enable(canSend);
		}
	}

	void PopulateStaticMetadata()
	{
		if (m_pageWidget == NULL || GetApp()->GetPlugin() == NULL)
			return;

		paf::Plugin *plugin = GetApp()->GetPlugin();
		const SceGameCustomDataDialogParam &param = GetApp()->GetDialogParam();
		if (param.dataParam == NULL)
			return;

		bool isUrl = (param.mode == SCE_GAME_CUSTOM_DATA_DIALOG_MODE_SEND_URL);
		const char *dataName = reinterpret_cast<const char *>(
			isUrl ? param.dataParam->SendUrlInfo.dataName
			      : param.dataParam->SendInfo.dataName);
		const char *dataDetail = reinterpret_cast<const char *>(
			isUrl ? param.dataParam->SendUrlInfo.dataDetail
			      : param.dataParam->SendInfo.dataDetail);
		SceInt32 expireMin = isUrl ? param.dataParam->SendUrlInfo.expireMinutes
					   : param.dataParam->SendInfo.expireMinutes;
		const void *thumb = isUrl ? param.dataParam->SendUrlInfo.thumbnail
					  : param.dataParam->SendInfo.thumbnail;
		SceSize thumbSz = isUrl ? param.dataParam->SendUrlInfo.thumbnailSize
					: param.dataParam->SendInfo.thumbnailSize;
		const SceGameCustomDataDialogPlatformInfo &platInfo =
			isUrl ? param.dataParam->SendUrlInfo.availablePlatform
			      : param.dataParam->SendInfo.availablePlatform;

		paf::ui::Widget *titleW = m_pageWidget->FindChild(paf::IDParam(kWidgetTitleText), 0);
		if (titleW != NULL) {
			paf::wstring ws;
			gcd_core::ConvertUtf8ToUtf16(GetApp()->GetTitleName().c_str(),
						     GetApp()->GetTitleName().size(), ws);
			static_cast<paf::ui::Text *>(titleW)->SetString(ws);
		}

		paf::ui::Widget *nameW = m_pageWidget->FindChild(paf::IDParam(kWidgetDataNameText), 0);
		if (nameW != NULL && dataName != NULL) {
			paf::wstring ws;
			gcd_core::ConvertUtf8ToUtf16(dataName, sce_paf_strlen(dataName), ws);
			static_cast<paf::ui::Text *>(nameW)->SetString(ws);
		}

		paf::ui::Widget *descW = m_pageWidget->FindChild(paf::IDParam(kWidgetDataDescText), 0);
		if (descW != NULL && dataDetail != NULL) {
			paf::wstring ws;
			gcd_core::ConvertUtf8ToUtf16(dataDetail, sce_paf_strlen(dataDetail), ws);
			static_cast<paf::ui::Text *>(descW)->SetString(ws);
			AdjustScrollContentHeight(descW, 16.0f);
		}

		paf::ui::Widget *expW = m_pageWidget->FindChild(paf::IDParam(kWidgetExpireText), 0);
		if (expW != NULL && expireMin > 0) {
			SceInt64 expTick = gcd_core::GetCurrentTickUs() +
					   static_cast<SceInt64>(expireMin) * 60LL * 1000000LL;
			paf::wstring ds = FormatDateTick(expTick);
			static_cast<paf::ui::Text *>(expW)->SetString(ds);
		}

		paf::ui::Widget *platW = m_pageWidget->FindChild(paf::IDParam(kWidgetPlatformText), 0);
		if (platW != NULL) {
			bool hasPs4 = false;
			bool hasVita = false;
			for (SceUInt32 i = 0; i < platInfo.count && platInfo.platformName != NULL; ++i) {
				if (platInfo.platformName[i] == NULL)
					continue;
				const char *pn = reinterpret_cast<const char *>(platInfo.platformName[i]);
				if (sce_paf_strcmp(pn, "PS4") == 0)
					hasPs4 = true;
				else if (sce_paf_strcmp(pn, "PSVITA") == 0)
					hasVita = true;
			}
			SceUInt32 platRes = (hasPs4 && hasVita) ? kStrBothPlatforms
					    : (hasPs4 ? kStrPs4Name : kStrVitaName);
			const wchar_t *ps = plugin->GetString(paf::IDParam(platRes));
			if (ps != NULL) {
				paf::wstring ws(ps);
				static_cast<paf::ui::Text *>(platW)->SetString(ws);
			}
		}

		paf::ui::Widget *urlW = m_pageWidget->FindChild(paf::IDParam(kWidgetUrlText), 0);
		if (urlW != NULL && isUrl && param.dataParam->SendUrlInfo.dataUrl != NULL) {
			const char *u = reinterpret_cast<const char *>(param.dataParam->SendUrlInfo.dataUrl);
			paf::wstring ws;
			gcd_core::ConvertUtf8ToUtf16(u, sce_paf_strlen(u), ws);
			static_cast<paf::ui::Text *>(urlW)->SetString(ws);
		}

		if (m_thumbPlane != NULL && thumb != NULL && thumbSz > 0 &&
		    GetApp()->GetNetworkMgr() != NULL) {
			paf::intrusive_ptr<paf::graph::Surface> surf =
				GetApp()->GetNetworkMgr()->DecodeImageBuffer(thumb, thumbSz, 2);
			if (surf.get() != NULL)
				m_thumbPlane->SetTexture(surf);
		}

		if (!GetApp()->GetTitleId().empty() && GetApp()->GetNetworkMgr() != NULL) {
			IntrusivePtr<StringPayload> pl(new StringPayload(GetApp()->GetTitleId()));
			GetApp()->GetEventMgr().PostSubEvent(EV_NET_FETCH_TITLE_ICON, 0, 0,
							     IntrusivePtr<RefObj>(pl.Get()));
		}
	}

	void BeginSend()
	{
		if (m_sending)
			return;

		if (GetApp()->GetSendState().m_selectedUsers.empty()) {
			IntrusivePtr<DialogOpenPayload> dlg(new DialogOpenPayload());
			dlg->m_dialogType = DIALOG_TYPE_MSG;
			dlg->m_msgResId = kStrNoRecipientErr;
			dlg->m_layout = SceCommonGuiDialog_2A68B4A4;
			dlg->m_okEventId = EV_SEND_ERROR_OK;
			GetApp()->GetDialogMgr()->OpenDialog(dlg);
			return;
		}

		if (m_msgBox != NULL)
			m_msgBox->GetString(GetApp()->GetSendState().m_messageText);

		m_sending = true;
		if (m_sendBtn != NULL)
			static_cast<paf::ui::ButtonBase *>(m_sendBtn)->Enable(false);

		StartPowerTickTimer();

		IntrusivePtr<DialogOpenPayload> progDlg(new DialogOpenPayload());
		progDlg->m_dialogType = DIALOG_TYPE_MSG;
		progDlg->m_msgResId = kStrSendingProgress;
		progDlg->m_layout = SceCommonGuiDialog_446F8B49;
		progDlg->m_cancelEventId = EV_SEND_CANCEL_PROGRESS;
		progDlg->m_hasProgress = true;
		GetApp()->GetDialogMgr()->OpenDialog(progDlg);

		GetApp()->GetTaskMgr()->Enqueue(CreateSendTask(false));
	}

	virtual void OnActivate(SceInt32 fromPageId, const IntrusivePtr<RefObj> &param)
	{
		(void)fromPageId;
		(void)param;

		if (m_pageWidget == NULL)
			return;

		m_sendBtn = m_pageWidget->FindChild(paf::IDParam(kWidgetSendBtn), 0);
		m_backBtn = m_pageWidget->FindChild(paf::IDParam(kWidgetBackBtn), 0);
		m_addBtn = m_pageWidget->FindChild(paf::IDParam(kWidgetAddAddressBtn), 0);
		m_msgBox = static_cast<paf::ui::TextBox *>(
			m_pageWidget->FindChild(paf::IDParam(kWidgetMessageBox), 0));
		m_addrContainer = m_pageWidget->FindChild(paf::IDParam(kWidgetAddrContainer), 0);
		m_thumbPlane = m_pageWidget->FindChild(paf::IDParam(kWidgetThumbPlane), 0);
		m_iconPlane = m_pageWidget->FindChild(paf::IDParam(kWidgetIconPlane), 0);

		if (m_sendBtn != NULL)
			m_sendBtn->AddEventListener(paf::ui::ButtonBase::CB_BTN_DECIDE, this, 0);
		if (m_backBtn != NULL)
			m_backBtn->AddEventListener(paf::ui::ButtonBase::CB_BTN_DECIDE, this, 0);
		if (m_addBtn != NULL) {
			if (IsUserEditEnabled()) {
				m_addBtn->Show(0xff, NULL, NULL, 0.0f);
				m_addBtn->AddEventListener(paf::ui::ButtonBase::CB_BTN_DECIDE, this, 0);
			} else {
				m_addBtn->Hide(0xff, NULL, NULL, 0.0f);
			}
		}

		if (m_msgBox != NULL) {
			m_msgBox->SetString(GetApp()->GetSendState().m_messageText);
			m_msgBox->AddEventListener(0x10000007, this, 0);
			m_msgBox->AddEventListener(0x10000008, this, 0);
			m_msgBox->AddEventListener(0x10000009, this, 0);
			m_msgBox->AddEventListener(0x1000000C, this, 0);
			m_msgBox->AddEventListener(0x1000000D, this, 0);
			m_msgBox->AddEventListener(0x10000010, this, 0);
			m_msgBox->AddEventListener(0x10000011, this, 0);
			m_msgBox->AddEventListener(0x10000012, this, 0);
		}

		PopulateStaticMetadata();
		RebuildRecipientChips();

		/* Keep remaining resource hashes referenced for authentic localization coverage */
		(void)kStrWaitMsg; (void)kStrNotSignedIn; (void)kStrConfirmSend;
		(void)kStrSendTitle; (void)kStrAddresseeLabel; (void)kStrMsgHint;
		(void)kStrDataHeader; (void)kStrSendFailed; (void)kStrExpireFmt;
		(void)kStrUrlHeader; (void)kStrTitleHeader; (void)kStrSendBtnLabel;
		(void)kStrLoadingText; (void)kStrTooManyUsers; (void)kStrCancelSend;
		(void)kStrSendDone; (void)kStrNetworkErr; (void)kStrBusyRetry;
		(void)kStrUrlNotice; (void)kStrDataSizeLimit;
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
				RebuildRecipientChips();
				if (IsAssumeSendEnabled() && !m_assumeSent) {
					m_assumeSent = true;
					BeginSend();
				}
			}
			break;
		}
		case EV_TIMER_TICK:
			if (m_sending) {
				SceSize sent = 0;
				SceSize total = 0;
				if (GetApp()->GetServiceClient().GetSendProgress(&sent, &total) == SCE_OK &&
				    total > 0) {
					SceInt32 pct = static_cast<SceInt32>(
						(static_cast<float>(sent) * 100.0f) /
						static_cast<float>(total));
					if (pct > 100)
						pct = 100;
					GetApp()->GetEventMgr().PostMainEvent(EV_DIALOG_PROGRESS, pct);
				}
			}
			break;
		case EV_SEND_CANCEL_PROGRESS:
			if (m_sending) {
				GetApp()->GetTaskMgr()->CancelTasks(4);
				GetApp()->GetServiceClient().AbortAll();
				m_sending = false;
				StopPowerTickTimer();
				if (m_sendBtn != NULL)
					static_cast<paf::ui::ButtonBase *>(m_sendBtn)->Enable(true);
				if (IsAssumeSendEnabled()) {
					GetApp()->GetEventMgr().PostMainEvent(
						EV_APP_FINISH, SCE_COMMON_DIALOG_RESULT_USER_CANCELED);
				}
			}
			break;
		case EV_TASK_SEND_DONE: {
			m_sending = false;
			StopPowerTickTimer();
			GetApp()->GetDialogMgr()->CloseDialog(DIALOG_TYPE_MSG);

			SceInt32 ret = static_cast<SceInt32>(ev->m_valueA);
			if (ret == SCE_OK) {
				GetApp()->GetEventMgr().PostMainEvent(EV_APP_FINISH,
								      SCE_COMMON_DIALOG_RESULT_OK);
			} else if (ret == kErrSendBusy || ret == kErrWebApiCanceled) {
				if (m_sendBtn != NULL)
					static_cast<paf::ui::ButtonBase *>(m_sendBtn)->Enable(true);
			} else if (ret == kErrSendInvalid || ret == kErrWebApiRejected ||
				   ret == kErrSendServer || ret == kErrLackSslPool) {
				ShowErrorDialog(ret, EV_SEND_ERROR_OK,
						static_cast<paf::ui::ButtonBase *>(m_sendBtn));
			} else {
				ShowErrorDialog(ret, EV_SEND_ERROR_OK,
						static_cast<paf::ui::ButtonBase *>(m_sendBtn));
			}
			break;
		}
		case EV_SEND_ERROR_OK:
			if (IsAssumeSendEnabled()) {
				GetApp()->GetEventMgr().PostMainEvent(EV_APP_FINISH,
								      SCE_COMMON_DIALOG_RESULT_OK);
			}
			break;
		case EV_SEND_DISCARD_CONFIRM:
			GetApp()->GetEventMgr().PostMainEvent(EV_APP_FINISH,
							      SCE_COMMON_DIALOG_RESULT_USER_CANCELED);
			break;
		case EV_NET_FETCH_TITLE_ICON_DONE: {
			SurfacePayload *sp = static_cast<SurfacePayload *>(ev->m_obj.Get());
			if (sp != NULL && sp->m_surface.get() != NULL && m_iconPlane != NULL)
				m_iconPlane->SetTexture(sp->m_surface);
			break;
		}
		case EV_NET_LOOKUP_NPIDS_DONE:
		case EV_NET_FETCH_PROFILE_DONE:
			RebuildRecipientChips();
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
		(void)e;
		if (self == NULL)
			return 0;

		if (type >= 0x10000007 && type <= 0x10000012) {
			if (m_msgBox != NULL) {
				m_msgBox->GetString(GetApp()->GetSendState().m_messageText);
				m_dirty = true;
			}
			return 0;
		}

		paf::ui::Widget *w = static_cast<paf::ui::Widget *>(self);
		SceUInt32 hash = w->m_name.GetIDHash();

		switch (hash) {
		case kWidgetSendBtn:
			BeginSend();
			break;
		case kWidgetBackBtn:
			if (m_dirty) {
				IntrusivePtr<DialogOpenPayload> dlg(new DialogOpenPayload());
				dlg->m_dialogType = DIALOG_TYPE_MSG;
				dlg->m_msgResId = kStrDiscardConfirm;
				dlg->m_layout = SceCommonGuiDialog_6CD802FC;
				dlg->m_okEventId = EV_SEND_DISCARD_CONFIRM;
				dlg->m_cancelEventId = EV_NONE;
				GetApp()->GetDialogMgr()->OpenDialog(dlg);
			} else {
				GetApp()->GetEventMgr().PostMainEvent(
					EV_APP_FINISH, SCE_COMMON_DIALOG_RESULT_USER_CANCELED);
			}
			break;
		case kWidgetAddAddressBtn:
			GetApp()->GetEventMgr().PostMainEvent(EV_PAGE_ACTIVATE, PAGE_ID_ADDRESS_LIST);
			break;
		default:
			if (IsUserEditEnabled())
				GetApp()->GetEventMgr().PostMainEvent(EV_PAGE_ACTIVATE, PAGE_ID_ADDRESS_LIST);
			break;
		}
		return 0;
	}

private:
	paf::ui::Widget *m_sendBtn;
	paf::ui::Widget *m_backBtn;
	paf::ui::Widget *m_addBtn;
	paf::ui::TextBox *m_msgBox;
	paf::ui::Widget *m_addrContainer;
	paf::ui::Widget *m_thumbPlane;
	paf::ui::Widget *m_iconPlane;
	bool m_inited;
	bool m_sending;
	bool m_assumeSent;
	bool m_dirty;
};

} /* namespace */

PageBase *CreateDataSendPage()
{
	return new DataSendPage();
}

} /* namespace gcd_dlg */
