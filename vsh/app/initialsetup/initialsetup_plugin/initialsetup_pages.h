/*
 * initialsetup_pages.h: the 18 wizard page classes owned by InitialSetupApp.
 */
#ifndef VSH_APP_INITIALSETUP_INITIALSETUP_PLUGIN_INITIALSETUP_PAGES_H
#define VSH_APP_INITIALSETUP_INITIALSETUP_PLUGIN_INITIALSETUP_PAGES_H

#include <stdint.h>
#include <common/shared_ptr.h>
#include <module/module.h>
#include "initialsetup_plugin.h"

/* Page 0 (0x8101eb18..0x8101f2c8, 64B, vtables 0x8108B1C4 / 0x8108B200) */
class PageLanguage : public InitialSetupPageBase, public FirstBootPageBase {
public:
	PageLanguage();
	virtual ~PageLanguage();
	virtual void OnBack();
	virtual void OnProceed();
	virtual void OnOpen();
	virtual int32_t OnDataAccess(uint16_t jobId);
	virtual void OnDataAccessComplete(uint16_t jobId, int32_t result);
	virtual const wchar_t *GetLanguageString(int32_t index);
	virtual void SelectLanguage(int32_t index);

private:
	SystemLanguageView *m_view;
	int32_t m_selected;
	SystemLanguageModel *m_model;
};

/* Page 1 (0x8101f2c8..0x8101fb88, 60B, vtables 0x8108B21C / 0x8108B25C) */
class PageTimeZone : public InitialSetupPageBase, public FirstBootPageBase {
public:
	PageTimeZone();
	virtual ~PageTimeZone();
	virtual void OnBack();
	virtual void OnProceed();
	virtual void OnCancel();
	virtual void OnOpen();
	virtual const wchar_t *GetLanguageString(int32_t index);
	virtual const wchar_t *GetSubString(int32_t index);
	virtual void SelectLanguage(int32_t index);

private:
	SystemLanguageView *m_view;
	int32_t m_selected;
};

/* Page 2 (0x8100ee40..0x8100f854, 44B, vtable 0x8108ADF0) */
class PageDateTime : public InitialSetupPageBase {
public:
	PageDateTime();
	virtual ~PageDateTime();
	virtual void OnBack();
	virtual void OnProceed();
	virtual void OnCancel();
	virtual void OnOpen();
	virtual int32_t OnDataAccess(uint16_t jobId);

private:
	int32_t ResetScreenLockRegistry();

	paf::common::SharedPtr<DateTimeSettingView> m_view;
};

/* Page 3 (0x8100f854..0x810100d4, 48B, vtable 0x8108AE24) */
class PageTelReg : public InitialSetupPageBase {
public:
	PageTelReg();
	virtual ~PageTelReg();
	virtual void OnBack();
	virtual void OnProceed();
	virtual void OnCancel();
	virtual void OnOpen();
	virtual int32_t OnDataAccess(uint16_t jobId);

private:
	void LoadTelRegPlugin();
	void LoadWebUiPlugin();
	void UnloadWebUiModule();

	static void OnWebUiPluginUnloaded(void *userdata);
	static void OnTelRegPluginUnloaded(void *userdata);
	static void OnTelRegEvent(int32_t event, void *userdata);

	paf::common::SharedPtr<paf::Module> m_webUiModule;
	int16_t m_prevPage;
};

/* Page 4 (0x81011298..0x81011420, 36B, vtable 0x8108AE8C) */
class PageNetworkGuide : public InitialSetupPageBase {
public:
	PageNetworkGuide();
	virtual ~PageNetworkGuide();
	virtual void OnProceed();
	virtual void OnCancel();
	virtual void OnOpen();
};

/* Page 5 (0x8101d708..0x8101dcb4, 60B, vtables 0x8108B0E0 / 0x8108B11C) */
class PageAccountCheck : public InitialSetupPageBase, public FirstBootPageBase {
public:
	PageAccountCheck();
	virtual ~PageAccountCheck();
	virtual void OnBack();
	virtual void OnProceed();
	virtual void OnCancel();
	virtual void OnOpen();
	virtual const wchar_t *GetLanguageString(int32_t index);
	virtual void SelectLanguage(int32_t index);

private:
	SystemLanguageView *m_view;
	int32_t m_selected;
};

/* Page 6 (0x8101e130..0x8101eb18, 64B, vtables 0x8108B16C / 0x8108B1A8) */
class PageAccountLinkCheck : public InitialSetupPageBase, public FirstBootPageBase {
public:
	PageAccountLinkCheck();
	virtual ~PageAccountLinkCheck();
	virtual void OnBack();
	virtual void OnProceed();
	virtual void OnCancel();
	virtual void OnSystemEvent(const int32_t *event);
	virtual void OnOpen();
	virtual const wchar_t *GetLanguageString(int32_t index);
	virtual void SelectLanguage(int32_t index);

private:
	SystemLanguageView *m_view;
	int32_t m_selected;
	bool m_launchedWifi;
};

/* Page 7 (0x8101be68..0x8101c0e8, 36B, vtable 0x8108AFC8) */
class PageAccountSelect : public InitialSetupPageBase {
public:
	PageAccountSelect();
	virtual ~PageAccountSelect();
	virtual void OnBack();
	virtual void OnProceed();
	virtual void OnCancel();
	virtual void OnOpen();
};

/* Page 8 (0x81011420..0x81013a9c, 40B, vtable 0x8108AED0) */
class PageSignInInput : public InitialSetupPageBase {
public:
	PageSignInInput();
	virtual ~PageSignInInput();
	virtual void OnBack();
	virtual void OnProceed();
	virtual void OnCancel();
	virtual void OnDialogButton(const paf::string &pageName, int32_t buttonIndex);
	virtual void OnOpen();

private:
	void UpdateFooterLocks();
	void BuildInputPanel();
	void OnLogoutComplete(int32_t result);
	void OnTextCommitted(int32_t field, const paf::wstring &text);
	void OnTextNext(int32_t field);
	void OnTextBeginEdit(int32_t field);

	static void OnLogoutCallback(int32_t result, void *userdata);
	static void OnTextBoxEvent(int32_t eventId, paf::ui::Handler *handler, paf::ui::Event *event,
				   void *userdata);

	int32_t m_state;
};

/* Page 9 (0x81013a9c..0x81015180, 40B, vtable 0x8108AF04) */
class PageSignInExecute : public InitialSetupPageBase {
public:
	PageSignInExecute();
	virtual ~PageSignInExecute();
	virtual void OnBack();
	virtual void OnProceed();
	virtual void OnCancel();
	virtual void OnDialogButton(const paf::string &pageName, int32_t buttonIndex);
	virtual void OnOpen();

private:
	void ShowNoticePanel();
	void ShowErrorPanel(int32_t result);
	void OnSignInComplete(int32_t result);

	static void OnSignInCallback(int32_t result, void *userdata);

	int32_t m_state;
};

/* Page 10 (0x8101c8f8..0x8101d03c, 68B, vtables 0x8108B030 / 0x8108B06C) */
class PagePsnCountry : public InitialSetupPageBase, public FirstBootPageBase {
public:
	PagePsnCountry();
	virtual ~PagePsnCountry();
	virtual void OnBack();
	virtual void OnProceed();
	virtual void OnCancel();
	virtual void OnOpen();
	virtual int32_t OnDataAccess(uint16_t jobId);
	virtual const wchar_t *GetLanguageString(int32_t index);
	virtual void SelectLanguage(int32_t index);

private:
	SystemLanguageView *m_view;
	int32_t m_countryIndex;
	int32_t m_langIndex;
	int32_t m_countryCount;
};

/* Page 11 (0x8101d03c..0x8101d708, 68B, vtables 0x8108B088 / 0x8108B0C4) */
class PagePsnLang : public InitialSetupPageBase, public FirstBootPageBase {
public:
	PagePsnLang();
	virtual ~PagePsnLang();
	virtual void OnBack();
	virtual void OnProceed();
	virtual void OnCancel();
	virtual void OnOpen();
	virtual int32_t OnDataAccess(uint16_t jobId);
	virtual void OnDataAccessComplete(uint16_t jobId, int32_t result);
	virtual const wchar_t *GetLanguageString(int32_t index);
	virtual void SelectLanguage(int32_t index);

private:
	SystemLanguageView *m_view;
	int32_t m_langPos;
	int32_t m_countryIndex;
	int32_t m_langCount;
};

/* Page 12 (0x8101c0e8..0x8101c8f8, 60B, vtable 0x8108AFFC) */
class PageBirthDate : public InitialSetupPageBase {
public:
	PageBirthDate();
	virtual ~PageBirthDate();
	virtual void OnBack();
	virtual void OnProceed();
	virtual void OnCancel();
	virtual void OnOpen();
	virtual int32_t OnDataAccess(uint16_t jobId);

private:
	int32_t SaveBirthDate();
	static void OnDateChangedCallback(void *userdata);

	paf::common::SharedPtr<DateTimeSettingView> m_view;
	int32_t m_year;
	int32_t m_month;
	int32_t m_day;
	int32_t m_reserved;
};

/* Page 13 (0x81015180..0x8101b54c, 56B, vtable 0x8108AF4C) */
class PageCreditCard : public InitialSetupPageBase {
public:
	PageCreditCard();
	virtual ~PageCreditCard();
	virtual void OnBack();
	virtual void OnProceed();
	virtual void OnCancel();
	virtual void OnDialogButton(const paf::string &pageName, int32_t buttonIndex);
	virtual void OnOpen();

private:
	void UpdateFooterLocks();
	void BuildStartDatePanel();
	void BuildExpireDatePanel();
	void SetupFocusDirections(int32_t accountType);
	void UpdateStartDateText();
	void UpdateExpireDateText();
	void BuildMainPanel();
	void OnImageReady(const char *url, int32_t result,
			  paf::intrusive_ptr<paf::graph::Surface> *surface, void *userdata);
	void EndActiveTextEdit();
	void OnBoxReady();
	void OpenRemovePanel();
	void OnDateCancel();
	void OnStartDateOk();
	void OnExpireDateOk();
	void OnTextCommitted(int32_t field);
	void OnTextEnter(int32_t field);
	void OnTextBeginEdit(int32_t field);
	void OpenDatePanel(int32_t field);

	static void OnBoxReadyCallback(int32_t eventId, paf::ui::Handler *handler,
				       paf::ui::Event *event, void *userdata);
	static void OnRemoveButtonCallback(int32_t eventId, paf::ui::Handler *handler,
					   paf::ui::Event *event, void *userdata);
	static void OnLegalButtonCallback(int32_t eventId, paf::ui::Handler *handler,
					  paf::ui::Event *event, void *userdata);
	static void OnDatePanelButtonCallback(int32_t eventId, paf::ui::Handler *handler,
					      paf::ui::Event *event, void *userdata);
	static void OnTextBoxEvent(int32_t eventId, paf::ui::Handler *handler,
				   paf::ui::Event *event, void *userdata);
	static void OnDateFieldClickCallback(int32_t eventId, paf::ui::Handler *handler,
					     paf::ui::Event *event, void *userdata);

	int32_t m_state;
	paf::common::SharedPtr<DateTimeSettingView> m_expireDateView;
	paf::common::SharedPtr<DateTimeSettingView> m_startDateView;
};

/* Page 14 (0x8101b54c..0x8101be68, 36B, vtable 0x8108AF94) */
class PageAccountComplete : public InitialSetupPageBase {
public:
	PageAccountComplete();
	virtual ~PageAccountComplete();
	virtual void OnDialogButton(const paf::string &pageName, int32_t buttonIndex);
	virtual void OnOpen();

private:
	void OnComplete(int32_t result);
	static void OnCompleteCallback(int32_t result, void *userdata);
};

/* Page 15 (0x8101dcb4..0x8101e130, 36B, vtable 0x8108B138) */
class PageSubAccountComplete : public InitialSetupPageBase {
public:
	PageSubAccountComplete();
	virtual ~PageSubAccountComplete();
	virtual void OnDialogButton(const paf::string &pageName, int32_t buttonIndex);
	virtual void OnOpen();

private:
	void OnComplete(int32_t result);
	static void OnCompleteCallback(int32_t result, void *userdata);
};

/* Page 16 (0x8100eb98..0x8100ee40, 36B, vtable 0x8108ADBC) */
class PageLocationNotice : public InitialSetupPageBase {
public:
	PageLocationNotice();
	virtual ~PageLocationNotice();
	virtual void OnCancel();
	virtual void OnDialogButton(const paf::string &pageName, int32_t buttonIndex);
	virtual void OnOpen();
};

/* Page 17 (0x810100d4..0x81011298, 36B, vtable 0x8108AE58) */
class PageComplete : public InitialSetupPageBase {
public:
	PageComplete();
	virtual ~PageComplete();
	virtual void OnOpen();

private:
	void OnBoxReady();

	static void OnStartButtonCallback(int32_t eventId, paf::ui::Handler *handler,
					  paf::ui::Event *event, void *userdata);
	static void OnBoxReadyCallback(int32_t eventId, paf::ui::Handler *handler,
				       paf::ui::Event *event, void *userdata);
};

#endif
