#pragma once

#include "quick_signup_page.h"

class SignupCompleteScene : public SignupPageBase {
public:
	SignupCompleteScene();
	virtual ~SignupCompleteScene() {}
	virtual void OnCreate();
	virtual void SetupCloseTransition();

	SignupHeaderBar m_header;
	SignupFooterBar m_footer;
};
