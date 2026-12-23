#pragma once

#include "quick_signup_page.h"
#include "quick_signup_rows.h"

class SignupCountryScene : public SignupPageBase {
public:
	SignupCountryScene();
	virtual ~SignupCountryScene() {}
	virtual void Start(Callback1<int32_t> *callback);
	virtual void Finish();
	virtual void OnCreate();
	virtual void OnButtonPressed(int32_t buttonId, void *userData);

	void UpdateLayout();
	void OnSubAccountBoxReady(paf::ui::EventListener *, int32_t, paf::ui::Handler *, paf::ui::Event *, void *);
	void OnChildBoxReady(paf::ui::EventListener *, int32_t, paf::ui::Handler *, paf::ui::Event *, void *);
	void OnRestrictionBoxReady(paf::ui::EventListener *, int32_t, paf::ui::Handler *, paf::ui::Event *, void *);
	void OnCountrySelected(int32_t index, void *);
	void OnLanguageSelected(int32_t index, void *);
	void OnSubAccountChanged(bool value, void *);
	void OnOptionChanged(bool value, void *userData);
	void OnBirthDateSelected(SignupBirthDate *date, void *);
	void OnAccountCreated(int32_t result, void *);
	void OnAccountRegistered(int32_t result, void *);
	void OnErrorClosed(void *);

	SignupHeaderBar m_header;
	SignupListRow m_countryRow;
	SignupListRow m_languageRow;
	SignupCheckRow m_subAccountRow;
	SignupCheckRow m_chatRow;
	SignupCheckRow m_restrictionRow;
	SignupDateRow m_birthDateRow;
	SignupFooterBar m_footer;
	paf::ui::Widget *m_frame;
	/* the boxes of the sub-account options and of the settings one enables */
	paf::ui::Widget *m_subAccountBox;
	paf::ui::Widget *m_childBox;
	QuickSignupAccount *m_account;
};
