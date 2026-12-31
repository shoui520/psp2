/*
 * signin_ext_app_dtors.cpp: inline destructor emission for SigninExtApp.
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <plugin.h>
#include <widget/factory.h>
#include "signin_ext_internal.h"

using namespace paf;
using namespace paf::ui;

SigninExtApp::~SigninExtApp()
{
	SigninExtPageCloseAll();
	SigninExtEnvTerm();
}
