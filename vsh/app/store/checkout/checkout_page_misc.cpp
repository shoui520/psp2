/*
 * SceStoreCheckoutPlugin: CheckoutPage20A, CheckoutPage209, CheckoutSignInSubView,
 * CheckoutPage104, CheckoutProceedToPurchase, and CheckoutPage208
 * (0x8103CC68..0x8103EDCC).
 */
#include "checkout_page_misc.h"

#include <std/new>
#include <std/string>
#include <std/string.h>
#include <common/string_util.h>
#include <plugin.h>
#include <job/job.h>
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>
#include <vsh/cdlg/src/netcheck_dialog/nc_common.h>
#include "checkout_commerce.h"
#include "checkout_data.h"
#include "checkout_job_manager.h"
#include "checkout_page_cart.h"
#include "checkout_page_controller.h"
#include "checkout_store_xml.h"
#include "checkout_string.h"
#include "checkout_util.h"

namespace {

class CheckoutPage209DialogHandler : public CommonGuiDialogHandler {
public:
	CheckoutPage209DialogHandler(CheckoutPage209 *page, uint32_t dialogType)
		: m_page(page),
		  m_dialogType(dialogType)
	{
	}

	virtual ~CheckoutPage209DialogHandler() {}

	virtual void operator()(SceInt32 value, SceInt32 button)
	{
		(void)value;
		(void)button;
		if (m_dialogType == 5)
			CheckoutPageBase::Abort(0);
		else
			CheckoutPageBase::Abort(1);
	}

	CheckoutPage209 *m_page;	/* +0x04 */
	uint32_t m_dialogType;		/* +0x08 */
};

class VerifyAccountPasswordCallbackBase {
public:
	virtual ~VerifyAccountPasswordCallbackBase() {}
	virtual void OnResult(int32_t result, const paf::string &password)
	{
		(void)result;
		(void)password;
	}
	virtual void OnCancel() {}
};

class VerifyAccountPasswordJob : public paf::job::JobItem {
public:
	VerifyAccountPasswordJob(CheckoutCommerceClient *client, const paf::string &password,
				 paf::common::SharedPtr<VerifyAccountPasswordCallbackBase> cb)
		: paf::job::JobItem("VerifyAccountPasswordJob", NULL),
		  m_client(client),
		  m_password(password),
		  m_callback(cb)
	{
		paf::wstring msg(CheckoutPageBase::GetString(0x632B6733u));
		CheckoutPageBase::OpenWaitDialog(msg, false, NULL, true);
	}

	virtual ~VerifyAccountPasswordJob()
	{
		SceCommonGuiDialog_BC311DC0(CheckoutPageBase::s_dialogId);
		CheckoutPageBase::s_dialogId = -1;
	}

	virtual void Cancel()
	{
		if (m_callback.get() != NULL)
			m_callback->OnCancel();
		m_client->Abort();
	}

	virtual int32_t Run()
	{
		return m_client->VerifyAccount(m_password.c_str());
	}

	virtual void Finish(int32_t result)
	{
		if (m_callback.get() != NULL) {
			m_callback->OnResult(result, m_password);
			m_callback.reset();
		}
	}

	CheckoutCommerceClient *m_client;					/* +0x1C */
	paf::string m_password;							/* +0x20 */
	paf::common::SharedPtr<VerifyAccountPasswordCallbackBase> m_callback;	/* +0x2C */
};

class SignInDialogOpenHandler : public CommonGuiLayoutDialogOpenHandler {
public:
	explicit SignInDialogOpenHandler(CheckoutSignInSubView *owner)
		: m_owner(owner)
	{
	}

	virtual ~SignInDialogOpenHandler() {}

	virtual void operator()(SceInt32 id)
	{
		(void)id;
		m_owner->LoadSigninPlugin();
	}

	CheckoutSignInSubView *m_owner;		/* +0x04 */
};

class SignInDialogCloseHandler : public CommonGuiDialogHandler {
public:
	SignInDialogCloseHandler(CheckoutSignInSubView *owner,
				 paf::common::SharedPtr<CheckoutSignInSubViewHandler> handler)
		: m_owner(owner),
		  m_handler(handler)
	{
	}

	virtual ~SignInDialogCloseHandler() {}

	virtual void operator()(SceInt32 value, SceInt32 button)
	{
		(void)value;
		(void)button;
		if (m_handler.get() != NULL) {
			switch (m_owner->m_signinResult) {
			case 1:
				m_owner->StartVerifyPasswordJob(m_handler);
				break;
			case 2:
				m_handler->OnCancel();
				break;
			default:
				m_handler->OnClose();
				break;
			}
			m_handler.reset();
		}
	}

	CheckoutSignInSubView *m_owner;					/* +0x04 */
	paf::common::SharedPtr<CheckoutSignInSubViewHandler> m_handler;	/* +0x08 */
};

class SignInRetryDialogHandler : public CommonGuiDialogHandler {
public:
	SignInRetryDialogHandler(CheckoutSignInSubView *owner,
				 paf::common::SharedPtr<CheckoutSignInSubViewHandler> handler)
		: m_owner(owner),
		  m_handler(handler)
	{
	}

	virtual ~SignInRetryDialogHandler() {}

	virtual void operator()(SceInt32 value, SceInt32 button)
	{
		(void)value;
		if (m_handler.get() != NULL) {
			m_owner->m_retryDialogId = -1;
			if (button == 2)
				m_owner->OpenPasswordDialog(m_handler);
			m_handler.reset();
		}
	}

	CheckoutSignInSubView *m_owner;					/* +0x04 */
	paf::common::SharedPtr<CheckoutSignInSubViewHandler> m_handler;	/* +0x08 */
};

class VerifyAccountPasswordCallback : public VerifyAccountPasswordCallbackBase {
public:
	VerifyAccountPasswordCallback(CheckoutSignInSubView *owner,
				      paf::common::SharedPtr<CheckoutSignInSubViewHandler> handler)
		: m_owner(owner),
		  m_handler(handler)
	{
	}

	virtual ~VerifyAccountPasswordCallback() {}

	virtual void OnResult(int32_t result, const paf::string &password)
	{
		if (m_handler.get() != NULL) {
			m_owner->ResetVerifyJob();
			if (result == (int32_t)0x80551014u)
				m_owner->OpenRetryDialog(m_handler);
			else
				m_handler->OnResult(result, password);
			m_handler.reset();
		}
	}

	CheckoutSignInSubView *m_owner;					/* +0x04 */
	paf::common::SharedPtr<CheckoutSignInSubViewHandler> m_handler;	/* +0x08 */
};

class CheckoutPage104SignInHandler : public CheckoutSignInSubViewHandler {
public:
	explicit CheckoutPage104SignInHandler(CheckoutManager *manager)
		: m_manager(manager)
	{
	}

	virtual ~CheckoutPage104SignInHandler() {}

	virtual void OnResult(int32_t result, const paf::string &password)
	{
		if (result != 0) {
			m_manager->ReportErrorWrapper(result);
			return;
		}
		m_manager->m_pageController->ClearStack();
		CheckoutVoucherData *voucher = CheckoutGetVoucherData();
		voucher->code = password;
		m_manager->StartJob(3);
	}

	virtual void OnCancel()
	{
		m_manager->m_pageController->PopToPage(0, 1, true);
	}

	virtual void OnClose()
	{
		m_manager->m_pageController->PopToPage(0, 1, true);
	}

	CheckoutManager *m_manager;	/* +0x04 */
};

} /* anonymous namespace */

/* =========================================================================
 * CheckoutPage20A (0x8103CC68..0x8103D16C)
 * ========================================================================= */

void CheckoutPage20A::SetupDialog(int32_t dialogType)
{
	int32_t legalIdx = 0;
	switch (dialogType) {
	case 1:
		m_analyticsEventId = 20319;
		legalIdx = 1;
		break;
	case 2:
		m_analyticsEventId = 20320;
		legalIdx = 2;
		break;
	case 3:
		m_analyticsEventId = 20321;
		legalIdx = 3;
		break;
	case 4:
		if (s_manager->m_storeXmlParser->HasLegalText(5))
			legalIdx = 5;
		break;
	case 5:
		if (s_manager->m_storeXmlParser->HasLegalText(6))
			legalIdx = 6;
		break;
	default:
		return;
	}

	paf::string utf8;
	s_manager->m_storeXmlParser->GetLegalText(legalIdx, &utf8);

	paf::wstring title(L"");
	paf::wstring message(L"");
	if (utf8.length() != 0) {
		paf::wstring converted;
		paf::common::Utf8ToUtf16(utf8, &converted, 0);
		message = converted;
	}

	OpenDialog(4, message, title);
}

CheckoutPage20A::CheckoutPage20A(int32_t dialogType, CheckoutLegalDialogCallbackBase *callback)
	: CheckoutConfirmDialogBase(false, 0, 0, 1),
	  m_dialogType(dialogType),
	  m_analyticsEventId(-1),
	  m_callback()
{
	m_callback = paf::common::SharedPtr<CheckoutLegalDialogCallbackBase>(callback);
	SetupDialog(dialogType);
}

CheckoutPage20A::~CheckoutPage20A()
{
	m_callback.reset();
}

void CheckoutPage20A::OnAccept()
{
	paf::string query("&choice=y");
	if (m_analyticsEventId >= 0)
		SendAnalyticsEvent(m_analyticsEventId, query.c_str());

	if (s_busyJobCount == 0) {
		paf::common::SharedPtr<CheckoutLegalDialogCallbackBase> cb(m_callback);
		if (cb.get() != NULL)
			cb->OnAccept();
	}
}

void CheckoutPage20A::OnBack()
{
	paf::string query("&choice=n");
	if (m_analyticsEventId >= 0)
		SendAnalyticsEvent(m_analyticsEventId, query.c_str());

	if (m_callback.get() != NULL)
		m_callback->OnCancel();
	CheckoutConfirmDialogBase::OnBack();
}

/* =========================================================================
 * CheckoutPage209 (0x8103D16C..0x8103D390)
 * ========================================================================= */

void CheckoutPage209::OpenMessageDialog()
{
	CommonGuiMessageDialogParam param;
	param.resourcePlugin = s_plugin;
	*(paf::math::v4 *)param.bgColor = s_manager->m_bgColor;
	*(paf::math::v4 *)param.dimmerColor = s_manager->m_dimmerColor;
	param.defaultButton = 0;
	param.cancelButton = 0;
	param.messageId = 0x073B4655u;
	param.type = 0;
	param.handler = new CheckoutPage209DialogHandler(this, GetDialogType());
	SceCommonGuiDialog_20B141F1(&param);
}

CheckoutPage209::CheckoutPage209()
	: CheckoutPageBase(0xB25B9A27u, -1)
{
	OpenMessageDialog();
}

CheckoutPage209::~CheckoutPage209()
{
}

/* =========================================================================
 * CheckoutSignInSubView (0x8103D390..0x8103E7B8)
 * ========================================================================= */

void CheckoutSignInSubView::LoadSigninPlugin()
{
	paf::Plugin::InitParam param;
	param.name = "signin_plugin";
	param.resource_file = "vs0:data/external/cdlg/signin_plugin.rco";
	param.caller_name = "store_checkout_plugin";
	param.init_func = nc_dlg::SigninPluginInit;
	param.start_func = nc_dlg::SigninPluginStart;
	param.stop_func = nc_dlg::SigninPluginStop;
	param.exit_func = nc_dlg::SigninPluginExit;
	param.set_param_func = OnSigninPluginSetParam;
	param.private_heap_size = 307200;
	param.draw_priority = m_plugin->m_draw_priority - 3;
	param.surface_pool = m_manager->m_surfacePool;
	param.param = this;
	paf::Plugin::LoadAsync(param, OnSigninPluginLoaded, 0);
}

bool CheckoutSignInSubView::StartVerifyPasswordJob(
	paf::common::SharedPtr<CheckoutSignInSubViewHandler> handler)
{
	if (m_verifyJob.get() != NULL)
		return false;

	VerifyAccountPasswordCallbackBase *rawCb =
		new VerifyAccountPasswordCallback(this, handler);
	paf::common::SharedPtr<VerifyAccountPasswordCallbackBase> cb(rawCb);
	VerifyAccountPasswordJob *job =
		new VerifyAccountPasswordJob(m_manager->m_commerceClient, m_passwordUtf8, cb);
	m_verifyJob = paf::common::SharedPtr<paf::job::JobItem>(job);
	m_manager->EnqueueJob(m_verifyJob);
	return true;
}

bool CheckoutSignInSubView::IsOpen()
{
	return m_passwordDialogId != -1;
}

bool CheckoutSignInSubView::OpenPasswordDialog(
	paf::common::SharedPtr<CheckoutSignInSubViewHandler> handler)
{
	if (m_passwordDialogId != -1)
		return false;

	CommonGuiDialogPage page = { { 0xFD0A3AD2u, 0x438C7285u, 0xBB3E0CC0u } };
	paf::ui::Dialog::PartsList parts;
	parts.index = 0;
	parts.id = paf::IDParam("");

	CommonGuiDialogButton buttons[1];
	sce_paf_memset(buttons, 0, sizeof(buttons));

	CommonGuiLayoutDialogParam param;
	param.layout.page = &page;
	param.layout.parts = &parts;
	param.layout.buttons = buttons;
	param.resourcePlugin = m_plugin;
	param.wait = false;
	param.priority = m_plugin->m_draw_priority - 3;
	*(paf::math::v4 *)param.bgColor = m_manager->m_bgColor;
	*(paf::math::v4 *)param.dimmerColor = m_manager->m_dimmerColor;
	param.text = L"";
	param.handler = new SignInDialogCloseHandler(this, handler);
	param.notifyClose = true;
	param.openHandler = new SignInDialogOpenHandler(this);

	m_passwordUtf8.assign(NULL, 0);
	m_signinResult = 0;
	m_passwordDialogId = SceCommonGuiDialog_CCFCD9A6(&param);
	return true;
}

bool CheckoutSignInSubView::OpenRetryDialog(
	paf::common::SharedPtr<CheckoutSignInSubViewHandler> handler)
{
	if (m_retryDialogId != -1)
		return false;

	CommonGuiMessageDialogParam param;
	param.resourcePlugin = m_plugin;
	param.messageId = 0x7398FC27u;
	param.closeOnSelect = false;
	param.handler = new SignInRetryDialogHandler(this, handler);
	param.defaultButton = 0;
	param.cancelButton = 0;
	param.priority = m_plugin->m_draw_priority - 3;
	*(paf::math::v4 *)param.bgColor = m_manager->m_bgColor;
	*(paf::math::v4 *)param.dimmerColor = m_manager->m_dimmerColor;

	m_retryDialogId = SceCommonGuiDialog_20B141F1(&param);
	return true;
}

void CheckoutSignInSubView::ResetVerifyJob()
{
	m_verifyJob.reset();
}

CheckoutSignInSubView::CheckoutSignInSubView(paf::Plugin *plugin, CheckoutManager *manager)
	: m_plugin(plugin),
	  m_manager(manager),
	  m_passwordDialogId(-1),
	  m_retryDialogId(-1),
	  m_verifyJob(),
	  m_signinResult(0),
	  m_passwordUtf8()
{
}

CheckoutSignInSubView::~CheckoutSignInSubView()
{
	m_verifyJob.reset();
}

bool CheckoutSignInSubView::Open(
	const paf::common::SharedPtr<CheckoutSignInSubViewHandler> &handler)
{
	if (m_passwordDialogId == -1 && m_retryDialogId == -1 && m_verifyJob.get() == NULL)
		return OpenPasswordDialog(handler);
	return false;
}

void CheckoutSignInSubView::CancelVerifyJob()
{
	if (m_verifyJob.get() != NULL) {
		m_verifyJob->Cancel();
		m_verifyJob.reset();
	}
}

void CheckoutSignInSubView::Close()
{
	if (m_passwordDialogId != -1) {
		paf::Plugin *plugin = paf::Plugin::Find("signin_plugin");
		if (plugin != NULL)
			paf::Plugin::UnloadAsync(plugin, NULL, 0);
		SceCommonGuiDialog_BC311DC0(m_passwordDialogId);
		m_passwordDialogId = -1;
	}
	if (m_retryDialogId != -1) {
		SceCommonGuiDialog_BC311DC0(m_retryDialogId);
		m_retryDialogId = -1;
	}
	CancelVerifyJob();
}

void CheckoutSignInSubView::OnSigninPluginLoaded(paf::Plugin *plugin)
{
	(void)plugin;
	paf::Plugin *found = paf::Plugin::Find("signin_plugin");
	if (found != NULL) {
		nc_dlg::SigninPluginInterface *iface =
			static_cast<nc_dlg::SigninPluginInterface *>(found->GetInterface(1));
		if (iface != NULL) {
			CheckoutSignInSubView *self =
				static_cast<CheckoutSignInSubView *>(found->m_param);
			if (iface->startPasswordOnly(
				    reinterpret_cast<void (*)(int, const char *, void *)>(
					    OnPasswordEntered),
				    self) != 0) {
				CheckoutSignInSubView *owner =
					static_cast<CheckoutSignInSubView *>(found->m_param);
				if (owner != NULL && owner->m_passwordDialogId != -1) {
					paf::Plugin *p = paf::Plugin::Find("signin_plugin");
					if (p != NULL)
						paf::Plugin::UnloadAsync(p, NULL, 0);
					SceCommonGuiDialog_BC311DC0(owner->m_passwordDialogId);
					owner->m_passwordDialogId = -1;
				}
			}
		}
	}
}

void CheckoutSignInSubView::OnSigninPluginResult(int32_t status, const paf::string &password)
{
	switch (status) {
	case 0:
		m_signinResult = 1;
		break;
	case 1:
		m_signinResult = 2;
		break;
	default:
		break;
	}
	m_passwordUtf8 = password;
	if (m_passwordDialogId != -1) {
		paf::Plugin *plugin = paf::Plugin::Find("signin_plugin");
		if (plugin != NULL)
			paf::Plugin::UnloadAsync(plugin, NULL, 0);
		SceCommonGuiDialog_BC311DC0(m_passwordDialogId);
		m_passwordDialogId = -1;
	}
}

void CheckoutSignInSubView::OnPasswordEntered(int32_t status, const wchar_t *password,
					      void *userData)
{
	CheckoutSignInSubView *self = static_cast<CheckoutSignInSubView *>(userData);
	if (self != NULL) {
		paf::string utf8;
		paf::wstring wpass(password);
		paf::common::Utf16ToUtf8(wpass, &utf8);
		self->OnSigninPluginResult(status, utf8);
	}
}

void CheckoutSignInSubView::OnSigninPluginSetParam(paf::Plugin::InitParam2 *param)
{
	param->graphics_flag = 6;
}

/* =========================================================================
 * CheckoutPage104 (0x8103E7B8..0x8103E9CC)
 * ========================================================================= */

int32_t CheckoutPage104::UnusedStub()
{
	CheckoutSignInSubViewHandler *raw = new CheckoutPage104SignInHandler(s_manager);
	CheckoutSignInSubView *sub = GetOrCreateSubDialog();
	paf::common::SharedPtr<CheckoutSignInSubViewHandler> sp(raw);
	return sub->Open(sp);
}

CheckoutPage104::CheckoutPage104()
	: CheckoutPageBase(0xB25B9A27u, -1)
{
	UnusedStub();
}

CheckoutPage104::~CheckoutPage104()
{
	DestroySubDialog();
}

/* =========================================================================
 * CheckoutProceedToPurchase (0x8103E9CC..0x8103EC90)
 * ========================================================================= */

void CheckoutProceedToPurchase(CheckoutManager *manager, paf::Plugin *plugin)
{
	if (manager == NULL || plugin == NULL)
		return;
	CheckoutPageController *ctrl = manager->m_pageController;
	if (ctrl == NULL)
		return;
	CheckoutCartData *cart = CheckoutGetCartData();
	if (cart == NULL)
		return;

	cart->m_hasTax = true;

	bool hasSubscription = false;
	for (paf::vector<CheckoutCartItem *>::iterator it = cart->m_items.begin();
	     it != cart->m_items.end(); ++it) {
		if (((*it)->itemFlags & 4) != 0) {
			hasSubscription = true;
			break;
		}
	}

	if (!hasSubscription && cart->m_isPreorder && cart->m_hasDiscount) {
		ctrl->PushPage(0x203);
		return;
	}

	if ((int32_t)cart->m_requiredFunds < 0 && !g_checkoutIsSubAccount) {
		bool hasSubWallet = false;
		for (paf::vector<CheckoutCartItem *>::iterator it = cart->m_items.begin();
		     it != cart->m_items.end(); ++it) {
			if (((*it)->itemFlags & 4) != 0) {
				hasSubWallet = true;
				break;
			}
		}

		if (!hasSubWallet) {
			CheckoutCartData *cart2 = CheckoutGetCartData();
			bool hasPreorder = false;
			for (paf::vector<CheckoutCartItem *>::iterator it = cart2->m_items.begin();
			     it != cart2->m_items.end(); ++it) {
				if ((*it)->isPreorder) {
					hasPreorder = true;
					break;
				}
			}

			if (!hasPreorder) {
				ctrl->PushPage(0x204);
				return;
			}

			manager->m_imageLoader->Cancel();
			paf::wstring waitMsg(plugin->GetString(paf::IDParam(0x632B6733u)));
			CheckoutPageBase::OpenWaitDialog(waitMsg, false, NULL, true);
			manager->StartJob(5);
			return;
		}
	}

	manager->m_imageLoader->Cancel();
	paf::wstring waitMsg(plugin->GetString(paf::IDParam(0x632B6733u)));
	CheckoutPageBase::OpenWaitDialog(waitMsg, false, NULL, true);

	if (cart->m_walletBalance != 0) {
		bool hasSubPaid = false;
		for (paf::vector<CheckoutCartItem *>::iterator it = cart->m_items.begin();
		     it != cart->m_items.end(); ++it) {
			if (((*it)->itemFlags & 4) != 0) {
				hasSubPaid = true;
				break;
			}
		}
		if (!hasSubPaid) {
			manager->StartJob(6);
			return;
		}
	}

	CheckoutCartData *cart3 = CheckoutGetCartData();
	for (paf::vector<CheckoutCartItem *>::iterator it = cart3->m_items.begin();
	     it != cart3->m_items.end(); ++it) {
		if ((*it)->isPreorder) {
			manager->StartJob(4);
			return;
		}
	}

	manager->StartJob(7);
}

/* =========================================================================
 * CheckoutPage208 (0x8103EC90..0x8103EDCC)
 * ========================================================================= */

CheckoutPage208::CheckoutPage208()
	: CheckoutConfirmDialogBase(false, 0, 0, 1)
{
	paf::wstring title(L"");
	paf::wstring message(GetString(0xC3906886u));
	OpenDialog(0, message, title);
}

void CheckoutPage208::OnAccept()
{
	NavigateToPage(0, -1);
	RequestPageAction(0x101);
}
