/*
 * SceSettings psn_settings_plugin — PsnFacebookPage (vtable @ 0x81281f28, 0x8107efbe CEX).
 */
#include "psn_settings_internal.h"

namespace {

class PsnFacebookPage : public PsnPageHandlerBase {
public:
	PsnFacebookPage() : PsnPageHandlerBase() {}
	virtual ~PsnFacebookPage() {}

	virtual void onPageInit(void) {}

	virtual SceInt32 onUpdateValue(const char *elementId, const char *, paf::ui::Widget *widget)
	{
		if (sce_paf_strcmp(elementId, "facebook_not_available") == 0)
			psnSetStaticText(this, widget, 0xB6EC6B9Bu, 0);
		return 0;
	}
};

} /* anonymous namespace */

PsnPageHandlerBase *psnCreateFacebookPage(void)
{
	return new PsnFacebookPage();
}
