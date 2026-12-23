#include "quick_signup_internal.h"
#include "quick_signup_app.h"
#include <widget/w_scene.h>

namespace {

const uint32_t page_bg = 0x9573096E;
const uint32_t bg = 0x80F87C88;

class QuickSignupBackground {
public:
	QuickSignupBackground();
	virtual ~QuickSignupBackground();

	paf::ui::Scene *m_page;
	paf::ui::Widget *m_background;
};

QuickSignupBackground *s_background;

QuickSignupBackground::QuickSignupBackground()
{
	m_page = QuickSignupPageOpen(paf::IDParam(page_bg));
	m_background = m_page->FindChild(paf::IDParam(bg), 0);
}

QuickSignupBackground::~QuickSignupBackground()
{
	QuickSignupPageClose(paf::IDParam(page_bg));
}

}

void QuickSignupBackgroundCreate()
{
	s_background = new QuickSignupBackground();
}

void QuickSignupBackgroundDestroy()
{
	if (s_background != NULL) {
		delete s_background;
		s_background = NULL;
	}
}

paf::ui::Widget *QuickSignupGetBackground()
{
	return s_background != NULL ? s_background->m_background : NULL;
}
