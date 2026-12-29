/*
 * signup_background.cpp: Persistent background page (page_bg) controller
 * (0x8101a430..0x8101a6a0).
 */
#include <stddef.h>
#include <stdint.h>
#include <versatileparam/idparam.h>
#include <widget/core/widget.h>
#include "signup_env.h"

using namespace paf;
using namespace paf::ui;

#define RCO_PAGE_BG	0x9573096EU
#define RCO_BG		0x80F87C88U

class SignupBackground {
public:
	SignupBackground();
	virtual ~SignupBackground();

	Widget *GetBgWidget() const { return m_bg; }

	Widget *m_page;
	Widget *m_bg;
};

static SignupBackground *s_signupBackground = NULL;

SignupBackground::SignupBackground()
	: m_page(NULL),
	  m_bg(NULL)
{
	m_page = SignupPageOpen(IDParam("", RCO_PAGE_BG));
	m_bg = m_page->FindChild(IDParam("", RCO_BG), 0);
}

SignupBackground::~SignupBackground()
{
	SignupPageClose(IDParam("", RCO_PAGE_BG));
}

void SignupBackgroundCreate()
{
	s_signupBackground = new SignupBackground();
}

void SignupBackgroundDestroy()
{
	if (s_signupBackground != NULL) {
		delete s_signupBackground;
		s_signupBackground = NULL;
	}
}

Widget *SignupBackgroundGetWidget()
{
	if (s_signupBackground != NULL)
		return s_signupBackground->GetBgWidget();
	return NULL;
}
