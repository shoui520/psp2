/*
 * SceStoreCheckoutPlugin: CheckoutPageBase & UI helper utilities
 * (0x8102629A..0x81027DC4).
 */
#ifndef STORE_CHECKOUT_PAGE_BASE_H
#define STORE_CHECKOUT_PAGE_BASE_H

#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <rtc.h>
#include <plugin.h>
#include <common/shared_ptr.h>
#include <common/transition.h>
#include <graphics/surface/surface.h>
#include <std/string>
#include <versatileparam/idparam.h>
#include <widget/core/widget.h>
#include <widget/w_text.h>
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>

class CheckoutManager;
class CheckoutPageController;

class CheckoutSignInSubViewHandler {
public:
	virtual ~CheckoutSignInSubViewHandler() {}
	virtual void OnResult(int32_t result, const paf::string &password) = 0;
	virtual void OnCancel() {}
	virtual void OnClose() {}
};

class CheckoutSignInSubView {
public:
	CheckoutSignInSubView(paf::Plugin *plugin, CheckoutManager *manager);
	virtual ~CheckoutSignInSubView();
	virtual bool Open(const paf::common::SharedPtr<CheckoutSignInSubViewHandler> &handler);
	virtual void Close();

	bool IsOpen();
	void LoadSigninPlugin();
	bool StartVerifyPasswordJob(paf::common::SharedPtr<CheckoutSignInSubViewHandler> handler);
	bool OpenPasswordDialog(paf::common::SharedPtr<CheckoutSignInSubViewHandler> handler);
	bool OpenRetryDialog(paf::common::SharedPtr<CheckoutSignInSubViewHandler> handler);
	void ResetVerifyJob();
	void CancelVerifyJob();
	void OnSigninPluginResult(int32_t status, const paf::string &password);

	static void OnSigninPluginLoaded(paf::Plugin *plugin);
	static void OnPasswordEntered(int32_t status, const wchar_t *password, void *userData);
	static void OnSigninPluginSetParam(paf::Plugin::InitParam2 *param);

	paf::Plugin *m_plugin;						/* +0x04 */
	CheckoutManager *m_manager;					/* +0x08 */
	int32_t m_passwordDialogId;					/* +0x0C */
	int32_t m_retryDialogId;					/* +0x10 */
	paf::common::SharedPtr<paf::job::JobItem> m_verifyJob;		/* +0x14 */
	int32_t m_signinResult;						/* +0x1C */
	paf::string m_passwordUtf8;					/* +0x20 */
};

class CheckoutWebView;

class CheckoutPageBase {
public:
	CheckoutPageBase(uint32_t pageIdHash, int32_t priority = -1);
	virtual ~CheckoutPageBase() {}
	virtual int32_t GetPageType() = 0;
	virtual void OnUpdate() {}
	virtual void Close(float delay = -1.0f);
	virtual void PageActivate();
	virtual void PageInactivate();
	virtual bool IsSubDialogOpen();
	virtual void CloseSubDialog();
	virtual int32_t UnusedStub();
	virtual CheckoutSignInSubView *GetOrCreateSubDialog();
	virtual void DestroySubDialog();
	virtual void OnExit() {}
	virtual void OnBack() {}

	void ShowPageFade(float duration);
	float PushTransition(paf::ui::Widget *widget, paf::common::transition::Type type,
			     bool autoDelete, float delay);
	float ShowDialogTransition(paf::ui::Widget *unused, paf::common::transition::Type type,
				   bool autoDelete, float delay);
	float PopTransition(paf::ui::Widget *widget, paf::common::transition::Type type,
			    bool autoDelete, float delay);
	float HideDialogTransition(paf::ui::Widget *unused, paf::common::transition::Type type,
				   bool autoDelete, float delay);
	void SetupTextLinkStyle(paf::ui::Text *text);

	static void SetContext(paf::Plugin *plugin, CheckoutManager *manager);
	static void ClearContext();
	static void IncBusyCount();
	static void DecBusyCount();

	static const wchar_t *GetString(uint32_t idHash);
	static paf::intrusive_ptr<paf::graph::Surface> GetTexture(uint32_t idHash);
	static void SetLocale(Locale locale);
	static int32_t GetPluginLocale();

	static void OpenWaitDialog(const paf::wstring &message, bool showCancel,
				   CommonGuiDialogHandler *handler, bool waitTransition);

	static int32_t OpenLegalDialog(const paf::wstring &message);
	static void GetCountryLegalMessage(paf::wstring &outMessage);

	static uint32_t GetMode();
	static uint32_t GetDialogType();

	static void Abort(int32_t reason);
	static void StartJob(int32_t jobIndex);
	static void CancelCurrentJob();

	static void RequestPageAction(int32_t action);
	static void NavigateToPage(int32_t pageId, int32_t arg);
	static void PopPage();

	static void WebViewActivate();
	static void WebViewInactivate();
	static void WebViewClose();
	static void WebViewSetVisible(bool visible);

	static void NotifyPageReady();
	static void CloseCurrentPage();

	static paf::intrusive_ptr<paf::graph::Surface> RequestImage(const char *url, int32_t width,
								    int32_t height, float scale,
								    int32_t *outStatus);
	static void CancelImageRequests();
	static void SendAnalyticsEvent(int32_t eventId, const char *querySuffix);

	static void SetWidgetTexture(paf::ui::Widget *widget,
				     const paf::intrusive_ptr<paf::graph::Surface> &surf,
				     bool showHide);
	static void LoadWidgetImage(paf::ui::Widget *widget, const paf::string &url,
				    bool showHide);
	static void LoadWidgetImageWithFallback(paf::ui::Widget *widget, const paf::string &url,
						bool showHide);

	static void SetWidgetText(paf::ui::Widget *widget, const paf::wstring &text, int32_t obj);
	static void SetWidgetTextByHash(paf::ui::Widget *widget, uint32_t idHash, int32_t obj);
	static void SetWidgetTextUtf8(paf::ui::Widget *widget, const paf::string &utf8,
				      int32_t obj);
	static void SetWidgetTextTick(paf::ui::Widget *widget, const SceRtcTick &tick,
				      int32_t obj);
	static void SetWidgetTextDirect(paf::ui::Widget *widget, const paf::wstring &text);

	static void OnDialogTimer(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				  void *userData);
	static void DeleteCallbackData(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				       void *userData);

	static paf::Plugin *s_plugin;
	static CheckoutManager *s_manager;
	static int32_t s_dialogId;
	static int32_t s_busyJobCount;
	static bool s_uiFlag;

	paf::IDParam m_pageId;				/* +0x04 */
	paf::ui::Widget *m_rootWidget;			/* +0x14 */
	int32_t m_pageFlags;				/* +0x18 */
	CheckoutSignInSubView *m_subDialog;		/* +0x1C */
};

class CheckoutWebView : public CheckoutPageBase {
public:
	CheckoutWebView(int32_t priority);
	virtual ~CheckoutWebView();

	virtual int32_t GetPageType() { return 3; }
	virtual void OnUpdate();

	void AnimateHeader(float duration, float delay);
	void HideButtons(float duration, float delay);
	void OnPageActivate();
	void OnPageInactivate();
	void OnPageClose();
	void ShowHeader(bool flag);
	void SetVisible(bool visible);
	bool NeedsLegalConfirm(int32_t pageType);

	virtual void OnCloseButton();
	virtual void OnBackButton();
	virtual void OnNextButton();

	static void OnCloseClick(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				 void *userData);
	static void OnBackClick(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				void *userData);
	static void OnNextClick(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				void *userData);
};

#endif
