/*
 * page_complete: final "setup complete" wizard page (Page 17, 0x810100d4..0x81011298).
 */
#include <stddef.h>
#include <stdint.h>
#include <math/using_vectormath/v4.h>
#include <plugin.h>
#include <widget/w_appicon_simple.h>
#include <widget/w_box.h>
#include <widget/w_button.h>
#include <widget/w_plane.h>
#include <widget/w_text.h>
#include "initialsetup_pages.h"

using namespace paf;

PageComplete::PageComplete()
{
}

PageComplete::~PageComplete()
{
}

void PageComplete::OnOpen()
{
	Plugin *plugin = Plugin::Find("initialsetup_plugin");

	OpenSubPage("main_panel", IDParam(0x074B32C2u));
	InitialSetupApp::Create()->SetBackVisible(false);
	InitialSetupApp::Create()->SetProceedVisible(false);

	wstring heading(static_cast<const wchar_t *>(NULL));
	if (isDolceModel())
		heading = plugin->GetString(IDParam(0x5A75F68Bu));
	else
		heading = plugin->GetString(IDParam(0x3156AF36u));

	ui::Text *headingText = FIND_PAGE_CHILD(ui::Text, "main_panel", IDParam(0x87A7DDC7u));
	if (headingText != NULL) {
		headingText->SetString(heading);
		scePafWidgetSetFontSize(headingText, 20.0f, static_cast<graph::TextStyleAttribute>(1),
					0, 0);
		headingText->SetLayoutAttribute(static_cast<graph::TextLayoutAttribute>(0), 0);
	}

	ui::Plane *devicePlane = FIND_PAGE_CHILD(ui::Plane, "main_panel", IDParam(0x83D92745u));
	if (devicePlane != NULL) {
		if (isDolceModel())
			devicePlane->SetTexture(plugin->GetTexture(IDParam(0xD6FA51B5u)));
		else
			devicePlane->SetTexture(plugin->GetTexture(IDParam(0x15D9572Fu)));
	}

	ui::Widget *iconSlot = FindPageChild("main_panel", IDParam(0x7BE4835Du));
	intrusive_ptr<graph::Surface> iconTex;
	iconSlot->GetTexture(iconTex);
	iconSlot->SetColor(math::v4(0.0f, 0.0f, 0.0f, 0.0f), NULL, 0x10001, 0, 0.0f, NULL, NULL);
	ui::AppIconSimple *appIcon = new ui::AppIconSimple(iconSlot, NULL);
	appIcon->SetTexture(iconTex, 0, 0);
	appIcon->SetSize(*iconSlot->GetSize(0), NULL, 0x10004, 0, 0.0f, NULL, NULL);

	ui::Text *bodyText = FIND_PAGE_CHILD(ui::Text, "main_panel", IDParam(0x7683D034u));
	if (bodyText != NULL) {
		scePafWidgetSetFontSize(bodyText, 15.0f, static_cast<graph::TextStyleAttribute>(1), 0,
					0);
		bodyText->SetLayoutAttribute(static_cast<graph::TextLayoutAttribute>(1), 2);
	}

	ui::Button *startBtn = FIND_PAGE_CHILD(ui::Button, "main_panel", IDParam(0x5EF9E26Du));
	if (startBtn != NULL) {
		startBtn->AddEventCallback(0x10000008, OnStartButtonCallback, this);
	}

	ui::Box *box = FIND_PAGE_CHILD(ui::Box, "main_panel", IDParam(0xC0277F3Du));
	if (box != NULL) {
		box->AddEventCallback(0x00100004, OnBoxReadyCallback, this);
	}

	EnableDrawTarget(FindPageChild("main_panel", IDParam(0x33B23E32u)));
	SwitchSubPage("main_panel");
}

void PageComplete::OnStartButtonCallback(int32_t eventId, ui::Handler *handler, ui::Event *event,
					 void *userdata)
{
	(void)eventId;
	(void)handler;
	(void)event;
	(void)userdata;
	InitialSetupApp::Create()->Finish();
}

void PageComplete::OnBoxReady()
{
	ScrollToTop(FindPageChild("main_panel", IDParam(0x33B23E32u)), 0.0f, 200.0f);
	FocusWidget(FindPageChild("main_panel", IDParam(0x5EF9E26Du)));
}

void PageComplete::OnBoxReadyCallback(int32_t eventId, ui::Handler *handler, ui::Event *event,
				      void *userdata)
{
	(void)eventId;
	(void)event;
	handler->DeleteEventCallback(0x00100004, OnBoxReadyCallback, NULL);
	static_cast<PageComplete *>(userdata)->OnBoxReady();
}
