/*
 * SceDs4Pairing (vs0:app/NPXS10103/ds4_pairing.self): DualShock 4 Bluetooth pairing utility
 * (TOOL firmware only). Runs the PAF UI, polls Bluetooth pairing state on a 100 ms interval,
 * displays a 25-second countdown, and returns the final pairing status code.
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <framework.h>
#include <plugin.h>
#include <resource/resource/resource_obj.h>
#include <versatileparam/idparam.h>
#include <widget/core/widget.h>
#include <widget/core/handler.h>
#include <widget/w_busyindicator.h>
#include <widget/w_scene.h>
#include <math/using_vectormath/v4.h>
#include <std/string>
#include <std/string.h>
#include <std/stdio.h>
#include "bt_pairing.h"

/* process and main thread parameters exported through crt0's sceProcessParam */
extern "C" {
const char sceProcessName[] = "SceDs4Pairing";
const char sceUserMainThreadName[] = "SceDs4PairingMain";
const int sceUserMainThreadPriority = 0x100000ED;
const unsigned int sceUserMainThreadStackSize = 0x8000;
}

using namespace paf;

namespace {

enum WidgetHash {
	WIDGET_STATUS_TEXT = 0x1BED11F9,
	WIDGET_BUSY_INDICATOR = 0x1332D6FC,
	WIDGET_COUNTDOWN_TEXT = 0x00A07F98
};

enum TimerId {
	TIMER_POLL = 0,
	TIMER_COUNTDOWN = 1,
	TIMER_CLOSE = 2
};

int g_countdownSec = 25;
math::v4 g_colorConnecting(1.0f, 1.0f, 0.0f, 1.0f);
math::v4 g_colorWaitingPort(0.0f, 1.0f, 0.0f, 1.0f);
Framework *g_framework;
Plugin *g_plugin;
math::v4 g_colorSearching(1.0f, 1.0f, 1.0f, 1.0f);

void onCloseTimer(int32_t type, ui::Handler *self, ui::Event *e, void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	(void)userdata;

	g_framework->RequestShutdown();
}

void onPollTimer(int32_t type, ui::Handler *self, ui::Event *e, void *userdata)
{
	(void)type;
	(void)e;
	(void)userdata;

	ui::Widget *page = static_cast<ui::Widget *>(self);
	ds4PairingPoll();

	ui::Widget *statusText = page->FindChild(IDParam(WIDGET_STATUS_TEXT), 0);
	ui::BusyIndicator *busyIndicator =
		static_cast<ui::BusyIndicator *>(page->FindChild(IDParam(WIDGET_BUSY_INDICATOR), 0));

	uint32_t statusHash = ds4PairingGetStatusHash();
	const wchar_t *msgStr = L"";
	uint32_t msgLen = 0;
	g_plugin->m_rscobj->GetString(statusHash, &msgStr, &msgLen);
	statusText->SetString(wstring(msgStr));

	if (statusHash == DS4_MSG_SEARCHING) {
		busyIndicator->SetColor(g_colorSearching, NULL, 0, ui::Widget::ANIM_COLOR, 0.0f,
					NULL, NULL);
		busyIndicator->Start();
	} else if (statusHash == DS4_MSG_CONNECTING) {
		busyIndicator->SetColor(g_colorConnecting, NULL, 0, ui::Widget::ANIM_COLOR, 0.0f,
					NULL, NULL);
		busyIndicator->Start();
	} else if (statusHash == DS4_MSG_WAITING_PORT) {
		busyIndicator->SetColor(g_colorWaitingPort, NULL, 0, ui::Widget::ANIM_COLOR, 0.0f,
					NULL, NULL);
		busyIndicator->Start();
	} else {
		busyIndicator->Stop();
	}

	if (ds4PairingGetResult(NULL) != DS4_PAIRING_STATUS_PENDING) {
		page->KillIntervalEvent(TIMER_POLL);
		page->KillIntervalEvent(TIMER_COUNTDOWN);
		page->SetTimeoutEvent(TIMER_CLOSE, 1000.0f, onCloseTimer);
	}
}

void onCountdownTimer(int32_t type, ui::Handler *self, ui::Event *e, void *userdata)
{
	(void)type;
	(void)e;
	(void)userdata;

	ui::Widget *page = static_cast<ui::Widget *>(self);
	g_countdownSec--;

	ui::Widget *countdownText = page->FindChild(IDParam(WIDGET_COUNTDOWN_TEXT), 0);
	wchar_t buf[32];
	sce_paf_swprintf(buf, 32, L"%d", g_countdownSec);
	countdownText->SetString(wstring(buf));

	if (g_countdownSec <= 0)
		g_framework->RequestShutdown();
}

void onPluginStart(Plugin *plugin)
{
	Plugin::PageOpenParam openParam;
	ui::Scene *page = plugin->PageOpen(IDParam("page_main"), openParam);
	if (page != NULL) {
		page->SetIntervalEvent(TIMER_POLL, 100.0f, onPollTimer);
		page->SetIntervalEvent(TIMER_COUNTDOWN, 1000.0f, onCountdownTimer);
		g_plugin = plugin;
	} else {
		g_framework->RequestShutdown();
	}
}

} /* namespace */

int main(int argc, char *argv[])
{
	(void)argc;
	(void)argv;

	if (ds4PairingInit() >= 0 && ds4PairingStartInquiry() >= 0) {
		Framework::InitParam fwParam;
		fwParam.mode = Framework::Mode_Application;
		fwParam.option |= Framework::Option_DisableInternalCallbackChecks;

		g_framework = new Framework(fwParam);
		if (g_framework != NULL) {
			g_framework->LoadCommonResourceAsync(NULL);

			Plugin::InitParam pluginParam;
			pluginParam.name = "ds4_pairing_plugin";
			pluginParam.resource_file = "vs0:app/NPXS10103/ds4_pairing.rco";
			pluginParam.caller_name = "__main__";
			pluginParam.init_func = NULL;
			pluginParam.start_func = onPluginStart;
			pluginParam.stop_func = NULL;
			pluginParam.exit_func = NULL;

			Plugin::LoadAsync(pluginParam, NULL, Plugin::LoadUnloadOption_None);
			g_framework->Run();

			delete g_framework;
		}
	}

	Ds4PairingResult result;
	ds4PairingGetResult(&result);
	if (result.status == DS4_PAIRING_STATUS_PENDING) {
		if (g_countdownSec <= 0) {
			result.status = DS4_PAIRING_STATUS_TIMEOUT;
			result.error = 0;
		} else {
			result.status = DS4_PAIRING_STATUS_ERROR;
			result.error = 0;
		}
	}

	ds4PairingFini();
	return result.status;
}
