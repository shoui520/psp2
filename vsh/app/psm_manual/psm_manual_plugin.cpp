/*
 * ScePsmManual plugin UI: opens the manual page, populates the copyright TextBox inside the
 * ScrollView, auto-scrolls at 60 Hz after a 1-second fade-in, pauses on user touch/drag (resuming
 * after 2 seconds of idle), and closes cleanly via the back button or 2 seconds after the end.
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <framework.h>
#include <plugin.h>
#include <timer/timer.h>
#include <versatileparam/idparam.h>
#include <widget/core/widget.h>
#include <widget/core/handler.h>
#include <widget/w_scene.h>
#include <widget/w_scroll_view_base.h>
#include <widget/w_text_box.h>
#include <math/using_vectormath/v2.h>
#include <std/string>
#include <std/string.h>
#include "psm_manual.h"

extern "C" {
int sceAppMgrSetInfobarState(int visibility, int color, int transparency);
int sceKernelPowerTick(int type);
}

using namespace paf;

namespace {

enum ResourceHash {
	PAGE_MANUAL = 0x15A70CC4,
	WIDGET_BACK_BUTTON = 0x321F336F,
	WIDGET_SCROLL_VIEW = 0xEFB23258,
	WIDGET_COPYRIGHT_TEXT = 0x74F6C382
};

enum TimerId {
	TIMER_IDLE_RESUME = 0,
	TIMER_AUTO_SCROLL = 1,
	TIMER_AUTO_CLOSE = 2
};

enum {
	INFOBAR_INVISIBLE = 0,
	INFOBAR_VISIBLE = 1,
	INFOBAR_COLOR_BLACK = 0,
	INFOBAR_TRANSPARENCY_OPAQUE = 0
};

Plugin *g_plugin;
ui::Scene *g_page;
bool g_textShown;
PsmCopyrightList *g_copyrightList;

void onTextShown(Timer *t, ui::AnimListener *anim, void *data1, void *data2, void *data3)
{
	(void)t;
	(void)anim;
	(void)data1;
	(void)data2;
	(void)data3;

	g_textShown = true;
}

void onAutoCloseTimer(int32_t type, ui::Handler *self, ui::Event *e, void *userdata)
{
	(void)type;
	(void)e;
	(void)userdata;

	self->KillIntervalEvent(TIMER_AUTO_CLOSE);

	ui::Widget *backBtn = g_page->FindChild(IDParam(WIDGET_BACK_BUTTON), 0);
	ScePafWidget_F1176ACC(backBtn, (common::transition::Type)0xFF, 0.0f, NULL, NULL);

	Plugin::PageCloseParam closeParam;
	closeParam.fade = true;
	closeParam.fade_time_ms = 250.0f;
	g_plugin->PageClose(IDParam(PAGE_MANUAL), closeParam);
	g_page = NULL;

	sceAppMgrSetInfobarState(INFOBAR_INVISIBLE, INFOBAR_COLOR_BLACK,
				 INFOBAR_TRANSPARENCY_OPAQUE);
	Framework::Instance()->RequestShutdown();
}

void onScrollTick(int32_t type, ui::Handler *self, ui::Event *e, void *userdata)
{
	(void)type;
	(void)e;
	(void)userdata;

	if (!g_textShown)
		return;

	ui::ScrollViewBase *scrollView = static_cast<ui::ScrollViewBase *>(self);
	math::v2 focus = scrollView->GetViewFocus();
	math::v2 nextFocus(0.0f, focus.extract_y() - 1.0f);
	math::v2 viewBoxSize = scrollView->m_view_box_size;

	if (focus.extract_y() >= 224.0f - viewBoxSize.extract_y()) {
		scrollView->SetViewFocus(nextFocus, NULL, false, false);
	} else {
		scrollView->KillIntervalEvent(TIMER_AUTO_SCROLL);
		scrollView->SetIntervalEvent(TIMER_AUTO_CLOSE, 2000.0f, onAutoCloseTimer);
	}

	sceKernelPowerTick(0);
}

void onScrollResume(int32_t type, ui::Handler *self, ui::Event *e, void *userdata)
{
	(void)type;
	(void)e;
	(void)userdata;

	self->KillIntervalEvent(TIMER_IDLE_RESUME);
	self->SetIntervalEvent(TIMER_AUTO_SCROLL, 16.6f, onScrollTick);
}

void onScrollTouchBegin(int32_t type, ui::Handler *self, ui::Event *e, void *userdata)
{
	(void)type;
	(void)e;
	(void)userdata;

	ui::Widget *scrollView = static_cast<ui::Widget *>(self);
	ui::Widget *backBtn = scrollView->m_parent->FindChild(IDParam(WIDGET_BACK_BUTTON), 0);
	if (backBtn == NULL || !backBtn->m_cursor_on) {
		scrollView->KillIntervalEvent(TIMER_IDLE_RESUME);
		scrollView->KillIntervalEvent(TIMER_AUTO_SCROLL);
		scrollView->KillIntervalEvent(TIMER_AUTO_CLOSE);
	}
}

void onScrollTouchEnd(int32_t type, ui::Handler *self, ui::Event *e, void *userdata)
{
	(void)type;
	(void)e;
	(void)userdata;

	self->SetIntervalEvent(TIMER_IDLE_RESUME, 2000.0f, onScrollResume);
}

void onBackDecide(int32_t type, ui::Handler *self, ui::Event *e, void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	(void)userdata;

	Plugin::PageCloseParam closeParam;
	closeParam.fade = true;
	closeParam.fade_time_ms = 250.0f;
	g_plugin->PageClose(IDParam(PAGE_MANUAL), closeParam);
	g_page = NULL;

	sceAppMgrSetInfobarState(INFOBAR_INVISIBLE, INFOBAR_COLOR_BLACK,
				 INFOBAR_TRANSPARENCY_OPAQUE);
	Framework::Instance()->RequestShutdown();
}

void setupScrollPage()
{
	ui::ScrollView *scrollView =
		static_cast<ui::ScrollView *>(g_page->FindChild(IDParam(WIDGET_SCROLL_VIEW), 0));
	g_textShown = false;

	scrollView->SetIntervalEvent(TIMER_AUTO_SCROLL, 16.6f, onScrollTick);
	scrollView->AddEventCallback(0x1000D, onScrollTouchBegin);
	scrollView->AddEventCallback(0x10001, onScrollTouchBegin);
	scrollView->AddEventCallback(0x10003, onScrollTouchBegin);
	scrollView->AddEventCallback(0x1000C, onScrollTouchEnd);
	scrollView->AddEventCallback(0x10002, onScrollTouchEnd);

	ui::TextBox *textBox =
		static_cast<ui::TextBox *>(scrollView->FindChild(IDParam(WIDGET_COPYRIGHT_TEXT), 0));
	ScePafWidget_DA5F91F8(textBox, scrollView);
	textBox->Hide(0.0f, 0.0f);

	wstring entryText[1];
	wstring fullText;
	fullText.clear();
	for (uint32_t i = 0; i < 1; i++) {
		entryText[i].clear();
		entryText[i] = g_copyrightList->GetText(i);
		fullText.append(entryText[i]);
		fullText.append(L"\n\n\n\n\n\n\n\n\n\n\n\n\n\n\n\n\n\n");
	}
	textBox->SetString(fullText);

	textBox->Show(0xFF, new Timer(1500.0f, Timer::FUNC_EXPO_OUT), onTextShown, 1000.0f);
}

} /* namespace */

void psmManualInit(Plugin *plugin)
{
	g_plugin = plugin;
}

void psmManualStart(Plugin *plugin)
{
	(void)plugin;

	g_copyrightList = new PsmCopyrightList();
	g_copyrightList->Load(g_plugin, g_plugin->GetArg("app_path", NULL));

	sceAppMgrSetInfobarState(INFOBAR_VISIBLE, INFOBAR_COLOR_BLACK,
				 INFOBAR_TRANSPARENCY_OPAQUE);

	Plugin::PageOpenParam openParam;
	openParam.fade = true;
	openParam.fade_time_ms = 250.0f;
	g_page = g_plugin->PageOpen(IDParam(PAGE_MANUAL), openParam);

	ui::Widget *backBtn = g_page->FindChild(IDParam(WIDGET_BACK_BUTTON), 0);
	ScePafWidget_44B22ACA(backBtn, (common::transition::Type)0xFF, 250.0f, NULL, NULL);
	backBtn->SetParent(backBtn->m_parent, NULL, 6);
	backBtn->AddEventCallback(0x10000008, onBackDecide);

	setupScrollPage();
}

void psmManualStop(Plugin *plugin)
{
	(void)plugin;

	g_plugin->PageCloseAll();
	if (g_copyrightList != NULL) {
		g_copyrightList->Clear();
		delete g_copyrightList;
		g_copyrightList = NULL;
	}
	g_page = NULL;
	g_textShown = false;
}

void psmManualExit(Plugin *plugin)
{
	(void)plugin;

	g_plugin = NULL;
}

void psmManualSetParam(Plugin::InitParam2 *param)
{
	(void)param;
}

void psmManualOnLoadFinish(Plugin *plugin)
{
	(void)plugin;
}

void psmManualOnUnload(void *userdata)
{
	(void)userdata;
}
