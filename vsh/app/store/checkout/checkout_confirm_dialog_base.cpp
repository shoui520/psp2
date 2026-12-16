/*
 * SceStoreCheckoutPlugin: CheckoutConfirmDialogBase (0x8101D3CC..0x8101D990),
 * CheckoutBgPage (0x81016738..0x810167C0), and CheckoutPage201 (0x810164B4..0x81016738).
 */
#include "checkout_confirm_dialog_base.h"

#include <std/new>
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>
#include "checkout_data.h"
#include "checkout_manager.h"
#include "checkout_util.h"

int32_t g_checkoutBackDisabled = 0;
bool g_checkoutVoucherBgFade = false;

static const CommonGuiDialogButton s_confirmCancelConfirmButtons[] = {
	{ 12, 0xADCD9ADFu, 3, 0xC17D7980u },
	{ 13, 0x38C3968Cu, 6, 0x20413274u },
	{ 0, 0, 0, 0 },
};

static const CommonGuiDialogButton s_confirmCustomButtons[] = {
	{ 12, 0x010D881Cu, 3, 0xC17D7980u },
	{ 13, 0x9EC72C80u, 2, 0x20413274u },
	{ 0, 0, 0, 0 },
};

class CheckoutConfirmDialogListener : public CommonGuiDialogHandler,
				      public CommonGuiLayoutDialogOpenHandler {
public:
	explicit CheckoutConfirmDialogListener(CheckoutConfirmDialogBase *owner)
		: m_owner(owner)
	{
	}
	virtual ~CheckoutConfirmDialogListener() {}

	virtual void operator()(SceInt32 value, SceInt32 button)
	{
		(void)value;
		switch (button) {
		case 3:
		case 5:
			m_owner->OnBack();
			break;
		default:
			m_owner->OnAccept();
			break;
		}
	}

	virtual void operator()(SceInt32 id)
	{
		(void)id;
	}

private:
	CheckoutConfirmDialogBase *m_owner;
};

/* -------------------------------------------------------------------------- */
/* CheckoutConfirmDialogBase (0x8101D3CC..0x8101D8FA)                         */
/* -------------------------------------------------------------------------- */

bool CheckoutConfirmDialogBase::OpenDialog(int32_t style, paf::wstring msg, paf::wstring title)
{
	if (m_isDialogOpen)
		return true;

	CheckoutConfirmDialogListener *listener = new CheckoutConfirmDialogListener(this);
	if (listener == NULL)
		return false;

	CommonGuiDialogLayout layout;
	CommonGuiDialogPage customPage;

	switch (style) {
	case 0:
		layout = SceCommonGuiDialog_AF75CA6D;
		break;
	case 1:
		layout = SceCommonGuiDialog_92752DE2;
		break;
	case 2:
		layout = SceCommonGuiDialog_EF7F04DD;
		break;
	case 3:
		layout = SceCommonGuiDialog_6CD802FC;
		break;
	case 4:
		layout.page = SceCommonGuiDialog_92752DE2.page;
		layout.parts = SceCommonGuiDialog_92752DE2.parts;
		layout.buttons = s_confirmCancelConfirmButtons;
		break;
	case 5:
		customPage.id[0] = SceCommonGuiDialog_92752DE2.page->id[0];
		customPage.id[1] = SceCommonGuiDialog_92752DE2.page->id[1];
		customPage.id[2] = 0x193FC755u;
		layout.page = &customPage;
		layout.parts = SceCommonGuiDialog_92752DE2.parts;
		layout.buttons = s_confirmCustomButtons;
		break;
	default:
		break;
	}

	CommonGuiLayoutDialogParam param;
	param.resourcePlugin = CheckoutPageBase::s_plugin;
	param.text = msg;
	param.priority = CheckoutPageBase::s_plugin->m_draw_priority - 3;
	param.layout = layout;
	param.handler = listener;

	m_dialogId = SceCommonGuiDialog_CCFCD9A6(&param);
	if (m_dialogId < 0)
		return false;

	m_isDialogOpen = true;
	if (!title.empty())
		SceCommonGuiDialog_7775C6B6(m_dialogId, title);

	SceCommonGuiDialog_206623FF(m_dialogId, CheckoutPageBase::s_manager->m_dimmerColor,
		CheckoutPageBase::s_manager->m_dimmerColor);

	if (style == 4) {
		paf::ui::Widget *btn12 = SceCommonGuiDialog_8947FC23(m_dialogId, 12);
		if (btn12 != NULL)
			btn12->SetFocusDirectionWidget(2, btn12);
		paf::ui::Widget *btn13 = SceCommonGuiDialog_8947FC23(m_dialogId, 13);
		if (btn13 != NULL && btn12 != NULL)
			btn13->SetFocusDirectionWidget(2, btn12);
	}

	return true;
}

CheckoutConfirmDialogBase::CheckoutConfirmDialogBase(bool openImmediately, uint32_t msgHash,
						     uint32_t titleHash, int32_t style)
	: CheckoutPageBase(0xB25B9A27u, -1), m_dialogId(-1), m_isClosing(false),
	  m_isDialogOpen(false)
{
	if (openImmediately) {
		paf::wstring msg(L"");
		paf::wstring title(L"");
		if (msgHash != 0)
			msg = CheckoutPageBase::GetString(msgHash);
		if (titleHash != 0)
			title = CheckoutPageBase::GetString(titleHash);
		OpenDialog(style, msg, title);
	}
}

__attribute__((noinline)) CheckoutConfirmDialogBase::~CheckoutConfirmDialogBase()
{
	if (m_dialogId >= 0) {
		SceCommonGuiDialog_BC311DC0(m_dialogId);
		m_dialogId = -1;
		m_isDialogOpen = false;
	}
}

__attribute__((noinline)) void CheckoutConfirmDialogBase::OnBack()
{
	if (!m_isClosing) {
		m_isClosing = true;
		if (g_checkoutBackDisabled == 0)
			CheckoutPageBase::NavigateToPage(0, 1);
	}
}

/* -------------------------------------------------------------------------- */
/* CheckoutBgPage (0x81016738..0x810167C0)                                    */
/* -------------------------------------------------------------------------- */

CheckoutBgPage::CheckoutBgPage()
	: CheckoutPageBase(0x248A20B6u, -1)
{
	if (g_checkoutMode == 0x100 ||
	    (CheckoutPageBase::GetMode() == 2 &&
	     (CheckoutPageBase::GetDialogType() == 5 ||
	      CheckoutPageBase::GetDialogType() == 6)) ||
	    (g_checkoutVoucherBgFade && CheckoutPageBase::GetDialogType() == 7)) {
		ShowPageFade(400.0f);
	}
}

/* -------------------------------------------------------------------------- */
/* CheckoutPage201 (0x810164B4..0x81016738)                                   */
/* -------------------------------------------------------------------------- */

CheckoutPage201::CheckoutPage201()
	: CheckoutConfirmDialogBase(false, 0, 0, 1)
{
	paf::wstring title(L"");
	paf::wstring msg(CheckoutPageBase::GetString(0xB195D146u));
	OpenDialog(4, msg, title);
}

void CheckoutPage201::OnAccept()
{
	CheckoutPageBase::SendAnalyticsEvent(20304, "&choice=y");
	uint32_t dlgType = CheckoutPageBase::GetDialogType();
	if (dlgType == 7) {
		CheckoutGetDetailData()->ready = true;
		CheckoutPageBase::StartJob(13);
		return;
	}
	if (dlgType == 3) {
		if ((g_checkoutDialogType == 3 && (g_checkoutFlags & 0x40000000u) != 0) ||
		    (g_checkoutDialogType == 3 && (g_checkoutFlags & 0x20000000u) != 0)) {
			CheckoutPageBase::NavigateToPage(0, -1);
			CheckoutPageBase::OpenWaitDialog(
				paf::wstring(CheckoutPageBase::GetString(0x632B6733u)),
				false, NULL, true);
			CheckoutGetVoucherData()->isValid = true;
			CheckoutCartData *cart = CheckoutGetCartData();
			for (paf::vector<CheckoutCartItem *>::iterator it = cart->m_items.begin();
			     it != cart->m_items.end(); ++it) {
				if ((*it)->isDownloadable) {
					CheckoutPageBase::StartJob(4);
					return;
				}
			}
			CheckoutPageBase::StartJob(7);
			return;
		}
		CheckoutGetVoucherData()->isValid = true;
		CheckoutPageBase::StartJob(3);
		return;
	}
	CheckoutGetVoucherData()->isValid = true;
	CheckoutPageBase::StartJob(3);
}

void CheckoutPage201::OnBack()
{
	CheckoutPageBase::SendAnalyticsEvent(20304, "&choice=n");
	CheckoutConfirmDialogBase::OnBack();
}
