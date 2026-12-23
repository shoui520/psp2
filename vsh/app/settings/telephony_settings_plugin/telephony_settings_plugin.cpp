#include <stddef.h>
#include <plugin.h>
#include <ui_manager/ui_manager.h>
#include "telephony_settings_plugin.h"
#include "tel_common.h"
#include "src/gui/tel_handler_base.h"
#include "src/gui/tel_mediator.h"

namespace {

using namespace telephony::settings;

static TelMediator *s_mediator = NULL;

/* 0x810ECAEC */
static void onSystemEvent(SceInt32 *event)
{
	SceInt32 id = *event;

	if (id == 0x20000004 || id == 0x20000001)
		return;
	if (id == 0x10000003) {
		if (!UIManager::isSubMode()) {
			if (s_mediator != NULL)
				s_mediator->Stop();
			UIManager::backToPage("network_settings", false);
		}
	}
}

static AppSettingsInterfaceCallbacks s_interface = {
	TelHandlerBase::OnStartPageTransitionStatic,
	TelHandlerBase::OnPageActivateStatic,
	TelHandlerBase::OnPageDeactivateStatic,
	TelHandlerBase::OnCheckVisibleStatic,
	TelHandlerBase::OnPreCreateStatic,
	TelHandlerBase::OnPostCreateStatic,
	TelHandlerBase::OnPressStatic,
	NULL,
	(AppSettingsTermCallback)onSystemEvent,
	NULL,
	NULL
};

} /* namespace */

/* 0x810ECB38 */
void telephonySettingsPluginInit(paf::Plugin *plugin)
{
	paf::string traceConfig("tel_settings_trace_config.ini");

	telephony::telTraceInitialize(traceConfig);
	plugin->SetInterface(1, &s_interface);
	s_mediator = new TelMediator(plugin);
	if (s_mediator->Initialize() != 0)
		paf::Plugin::UnloadAsync(plugin, NULL, 0);
}

/* 0x810ECBEE */
void telephonySettingsPluginStart(paf::Plugin *plugin)
{
	if (s_mediator->Start() != 0)
		paf::Plugin::UnloadAsync(plugin, NULL, 0);
}

/* 0x810ECC12 */
void telephonySettingsPluginStop(paf::Plugin *plugin)
{
	(void)plugin;
	s_mediator->Abort();
}

/* 0x810ECC24 */
void telephonySettingsPluginExit(paf::Plugin *plugin)
{
	(void)plugin;
	s_mediator->Terminate();
	if (s_mediator != NULL) {
		delete s_mediator;
		s_mediator = NULL;
	}
	telephony::telTraceTerminate();
}
