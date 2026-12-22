#include "quick_signup_plugin.h"
#include "signin_ext_internal.h"
#include <skeleton.h>

void QuickSignupSetParam(paf::Plugin::InitParam2 *param)
{
	SigninExtRegisterWidgetFactory();
	param->draw_priority = 100;
}

STUB_VOID(QuickSignupInit, (paf::Plugin *plugin))
STUB_VOID(QuickSignupStart, (paf::Plugin *plugin))
STUB_VOID(QuickSignupStop, (paf::Plugin *plugin))
STUB_VOID(QuickSignupExit, (paf::Plugin *plugin))
