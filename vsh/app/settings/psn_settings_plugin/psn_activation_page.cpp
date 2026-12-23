/*
 * SceSettings psn_settings_plugin — PsnActivationPage
 * (0x8107525c..0x81076090 CEX).
 */
#include "psn_settings_internal.h"

class PsnActivationPage : public PsnPageHandlerBase {
public:
	PsnActivationPage();
	virtual ~PsnActivationPage();

	virtual void onPageInit(void);
	virtual void onPreCreate(void);
	virtual SceInt32 onCheckVisible(const char *elementId, bool *visible);
	virtual void onPostCreate(const char *elementId, paf::ui::Widget *widget);
	virtual SceInt32 onPress(const char *elementId, const char *value, paf::ui::Widget *widget);
	virtual void onTermPage(void);

	void showCloseAppsConfirmDialog(SceInt32 contentType);
	void showDeactivateConfirmDialog(SceInt32 contentType);
	void showServiceUnavailableDialog(void);
	void startActivationAction(void);

	bool m_readyVisible;                       /* +0x40 */
	bool m_done;                               /* +0x41 */
	paf::ui::Widget *m_deactivateTextWidget;   /* +0x44 */
	paf::ui::Widget *m_okButton;               /* +0x48 */
	paf::ui::Widget *m_cancelButton;           /* +0x4c */
};

class PsnActivationCallback : public PsnAsyncCallback {
public:
	explicit PsnActivationCallback(PsnActivationPage *page)
		: m_page(page) {}
	virtual ~PsnActivationCallback() {}
	virtual void onComplete(SceInt32 result);

	PsnActivationPage *m_page;
};

class PsnDeactivateAllCallback : public PsnAsyncCallback {
public:
	explicit PsnDeactivateAllCallback(PsnActivationPage *page)
		: m_page(page) {}
	virtual ~PsnDeactivateAllCallback() {}
	virtual void onComplete(SceInt32 result);

	PsnActivationPage *m_page;
};

class ServiceUnavailableDialogCb : public CommonGuiDialogHandler {
public:
	explicit ServiceUnavailableDialogCb(PsnActivationPage *page) : m_page(page) {}
	virtual ~ServiceUnavailableDialogCb() {}
	virtual void operator()(SceInt32 dialogId, SceInt32 eventType);

	PsnActivationPage *m_page;
};

class DeactivateConfirmDialogCb : public CommonGuiDialogHandler {
public:
	DeactivateConfirmDialogCb(PsnActivationPage *page, SceInt32 contentType)
		: m_page(page), m_contentType(contentType), m_needCloseApps(false) {}
	virtual ~DeactivateConfirmDialogCb() {}
	virtual void operator()(SceInt32 dialogId, SceInt32 eventType);

	PsnActivationPage *m_page;
	SceInt32 m_contentType;
	bool m_needCloseApps;
};

class CloseAppsConfirmDialogCb : public CommonGuiDialogHandler {
public:
	CloseAppsConfirmDialogCb(PsnActivationPage *page, SceInt32 contentType)
		: m_page(page), m_contentType(contentType) {}
	virtual ~CloseAppsConfirmDialogCb() {}
	virtual void operator()(SceInt32 dialogId, SceInt32 eventType);

	PsnActivationPage *m_page;
	SceInt32 m_contentType;
};

void PsnActivationPage::showCloseAppsConfirmDialog(SceInt32 contentType)
{
	if (g_psnPlugin == NULL)
		return;
	paf::IDParam id(0x38728B58u); /* msg_close_applications_conf */
	const wchar_t *str = g_psnPlugin->GetString(id);
	paf::wstring title;
	paf::wstring msg(str != NULL ? str : L"");
	SceCommonGuiDialog_FA31832E(g_psnPlugin, title, msg, &SceCommonGuiDialog_6CD802FC,
		new CloseAppsConfirmDialogCb(this, contentType));
}

PsnActivationPage::PsnActivationPage()
	: PsnPageHandlerBase(),
	  m_readyVisible(false),
	  m_done(false),
	  m_deactivateTextWidget(NULL),
	  m_okButton(NULL),
	  m_cancelButton(NULL)
{
}

PsnActivationPage::~PsnActivationPage()
{
}

void PsnActivationPage::onPageInit(void)
{
	if (m_pageWidget != NULL)
		m_pageWidget->Hide(0xff, NULL, NULL, 0.0f);
	static const PsnInitStepFn kSteps[3] = {
		psnAccountManagerInitSession,
		psnAccountManagerAuthenticate,
		psnAccountManagerFetchNsxVideoXml
	};
	psnPageInitSteps(this, kSteps, 3);
}

void PsnActivationPage::showDeactivateConfirmDialog(SceInt32 contentType)
{
	if (g_psnPlugin == NULL)
		return;
	paf::IDParam id(0xFCEA0DF6u); /* deactivate confirmation */
	const wchar_t *str = g_psnPlugin->GetString(id);
	paf::wstring title;
	paf::wstring msg(str != NULL ? str : L"");
	SceCommonGuiDialog_FA31832E(g_psnPlugin, title, msg, &SceCommonGuiDialog_6CD802FC,
		new DeactivateConfirmDialogCb(this, contentType));
}

void PsnActivationPage::showServiceUnavailableDialog(void)
{
	if (g_psnPlugin == NULL)
		return;
	paf::IDParam id(0x546E63C5u); /* msg_error_this_service_unavailable_your_country */
	const wchar_t *str = g_psnPlugin->GetString(id);
	paf::wstring title;
	paf::wstring msg(str != NULL ? str : L"");
	SceCommonGuiDialog_FA31832E(g_psnPlugin, title, msg, &SceCommonGuiDialog_AF75CA6D,
		new ServiceUnavailableDialogCb(this));
}

void PsnActivationPage::startActivationAction(void)
{
	m_readyVisible = true;
	const char *id = m_pageId;
	if (id == NULL) {
		psnReloadPage();
		return;
	}
	if (sce_paf_strcmp(id, "video_activation") == 0) {
		if (psnAccountManagerHasVideoService() || psnAccountManagerHasVideoService2())
			psnReloadPage();
		else
			showServiceUnavailableDialog();
	} else if (sce_paf_strcmp(id, "psm_activation") == 0) {
		psnReloadPage();
	} else if (sce_paf_strcmp(id, "activate_game") == 0) {
		psnAccountManagerSetActivation(0, true, new PsnActivationCallback(this));
		psnReloadPage();
	} else if (sce_paf_strcmp(id, "activate_video") == 0) {
		psnAccountManagerSetActivation(1, true, new PsnActivationCallback(this));
		psnReloadPage();
	} else if (sce_paf_strcmp(id, "activate_psm") == 0) {
		psnAccountManagerSetActivation(2, true, new PsnActivationCallback(this));
		psnReloadPage();
	} else if (sce_paf_strcmp(id, "deactivate_game") == 0) {
		showDeactivateConfirmDialog(0);
		psnReloadPage();
	} else if (sce_paf_strcmp(id, "deactivate_video") == 0) {
		showDeactivateConfirmDialog(1);
		psnReloadPage();
	} else if (sce_paf_strcmp(id, "deactivate_psm") == 0) {
		showDeactivateConfirmDialog(2);
		psnReloadPage();
	} else if (sce_paf_strcmp(id, "deactivate_all") == 0) {
		psnAccountManagerSetActivation(0, false, new PsnDeactivateAllCallback(this));
		psnReloadPage();
	} else {
		psnReloadPage();
	}
}

void PsnActivationPage::onPreCreate(void)
{
	if (m_pageWidget != NULL)
		m_pageWidget->Show(0xff, NULL, NULL, 0.0f);
	startActivationAction();
}

SceInt32 PsnActivationPage::onCheckVisible(const char *, bool *visible)
{
	*visible = m_readyVisible;
	return 0;
}

void PsnActivationPage::onPostCreate(const char *elementId, paf::ui::Widget *widget)
{
	if (sce_paf_strcmp(elementId, "activation_desc") == 0) {
		psnSetNoticeText(this, widget, "activation_notice", 0x48EA3A73u, 0);
		return;
	}
	if (sce_paf_strncmp(elementId, "activate_text", 13) == 0) {
		if (m_done)
			psnSetStaticText(this, widget, 0xD51567F8u, 0);
		else
			psnSetStaticText(this, widget, 0x014471BDu, 1);
		return;
	}
	if (sce_paf_strncmp(elementId, "deactivate_text", 15) == 0) {
		m_deactivateTextWidget = widget;
		if (m_done)
			psnSetStaticText(this, widget, 0xE42FC6C5u, 0);
		else
			psnSetStaticText(this, widget, 0x632B6733u, 1);
		return;
	}
	if (sce_paf_strcmp(elementId, "OK") == 0) {
		m_okButton = widget;
		if (g_psnPlugin != NULL) {
			paf::IDParam id(0x805BECA6u); /* msg_ok */
			const wchar_t *str = g_psnPlugin->GetString(id);
			paf::wstring ws(str != NULL ? str : L"");
			widget->SetString(ws);
		}
		psnSetButtonSound(widget, 0x20413274u); /* _common_sound_button_enter */
		if (m_done)
			widget->Show(0xff, NULL, NULL, 0.0f);
		else
			widget->Hide(0xff, NULL, NULL, 0.0f);
		return;
	}
	if (sce_paf_strcmp(elementId, "CANCEL") == 0) {
		m_cancelButton = widget;
		if (g_psnPlugin != NULL) {
			paf::IDParam id(0xADCD9ADFu); /* msg_cancel_vb */
			const wchar_t *str = g_psnPlugin->GetString(id);
			paf::wstring ws(str != NULL ? str : L"");
			widget->SetString(ws);
		}
		psnSetButtonSound(widget, 0xC17D7980u); /* _common_sound_button_cancel */
		if (m_done)
			widget->Hide(0xff, NULL, NULL, 0.0f);
		else
			widget->Show(0xff, NULL, NULL, 0.0f);
	}
}

SceInt32 PsnActivationPage::onPress(const char *elementId, const char *, paf::ui::Widget *)
{
	if (sce_paf_strcmp(elementId, "OK") == 0) {
		psnForceSignin(this);
		return static_cast<SceInt32>(0x8010084Cu);
	}
	if (sce_paf_strcmp(elementId, "CANCEL") == 0) {
		psnAccountManagerStop();
		return static_cast<SceInt32>(0x8010084Cu);
	}
	return 0;
}

void PsnActivationPage::onTermPage(void)
{
	if (!m_readyVisible)
		PsnPageHandlerBase::onTermPage();
}

class PsnActivationErrorDialogCb : public CommonGuiDialogHandler {
public:
	PsnActivationErrorDialogCb(PsnActivationPage *page, void (*fn)(PsnPageHandlerBase *))
		: m_page(page), m_fn(fn), m_reserved(0) {}
	virtual ~PsnActivationErrorDialogCb() {}
	virtual void operator()(SceInt32 dialogId, SceInt32)
	{
		if (m_fn != NULL)
			m_fn(m_page);
		SceCommonGuiDialog_BC311DC0(dialogId);
	}

	PsnActivationPage *m_page;
	void (*m_fn)(PsnPageHandlerBase *);
	SceUInt32 m_reserved;
};

void PsnActivationCallback::onComplete(SceInt32 result)
{
	if (result != 0) {
		psnShowErrorDialog(result, new PsnActivationErrorDialogCb(m_page, psnPopPage));
		return;
	}
	m_page->m_done = true;
	paf::ui::Widget *okBtn = m_page->m_okButton;
	okBtn->Show(0xff, NULL, NULL, 0.0f);
	ScePafWidget_FF5BC957(okBtn, NULL, 2, 0.0f, NULL);
	paf::ui::Widget *cancelBtn = m_page->m_cancelButton;
	cancelBtn->Hide(0xff, NULL, NULL, 0.0f);
	ScePafWidget_4588699E(cancelBtn, NULL, 2, 0.0f, NULL);
	psnReloadPage();
}

void PsnDeactivateAllCallback::onComplete(SceInt32 result)
{
	if (result != 0) {
		psnShowErrorDialog(result, new PsnActivationErrorDialogCb(m_page, psnPopPage));
		return;
	}
	if (psnAccountManagerHasVideoService() || psnAccountManagerHasVideoService2()) {
		psnAccountManagerSetActivation(1, false, new PsnActivationCallback(m_page));
		return;
	}
	m_page->m_done = true;
	paf::ui::Widget *okBtn = m_page->m_okButton;
	okBtn->Show(0xff, NULL, NULL, 0.0f);
	ScePafWidget_FF5BC957(okBtn, NULL, 2, 0.0f, NULL);
	paf::ui::Widget *cancelBtn = m_page->m_cancelButton;
	cancelBtn->Hide(0xff, NULL, NULL, 0.0f);
	ScePafWidget_4588699E(cancelBtn, NULL, 2, 0.0f, NULL);
	psnReloadPage();
}

void ServiceUnavailableDialogCb::operator()(SceInt32 dialogId, SceInt32)
{
	SceCommonGuiDialog_BC311DC0(dialogId);
	psnPopPage(m_page);
}

void DeactivateConfirmDialogCb::operator()(SceInt32 dialogId, SceInt32 eventType)
{
	if (eventType == 4) {
		if (m_contentType == 0 || m_contentType == 2) {
			m_needCloseApps = true;
			if (m_page->m_deactivateTextWidget != NULL)
				m_page->m_deactivateTextWidget->Hide(0xff, NULL, NULL, 0.0f);
		} else {
			psnAccountManagerSetActivation(m_contentType, false,
				new PsnActivationCallback(m_page));
		}
		SceCommonGuiDialog_BC311DC0(dialogId);
	} else if (eventType == 5) {
		psnPopPage(m_page);
		SceCommonGuiDialog_BC311DC0(dialogId);
	} else if (eventType == 0 && m_needCloseApps) {
		m_page->showCloseAppsConfirmDialog(m_contentType);
	}
}

void CloseAppsConfirmDialogCb::operator()(SceInt32 dialogId, SceInt32 eventType)
{
	if (eventType == 4) {
		if (m_page->m_deactivateTextWidget != NULL)
			m_page->m_deactivateTextWidget->Show(0xff, NULL, NULL, 0.0f);
		psnAccountManagerSetActivation(m_contentType, false,
			new PsnActivationCallback(m_page));
	} else {
		psnPopPage(m_page);
	}
	SceCommonGuiDialog_BC311DC0(dialogId);
}

PsnPageHandlerBase *psnCreateActivationPage(void)
{
	return new PsnActivationPage();
}
