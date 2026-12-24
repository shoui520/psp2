/* The application's pages: what is called as each is made, and what the pages share. */
#ifndef REMOTEPLAY_UI_REMOTEPLAY_UI_H
#define REMOTEPLAY_UI_REMOTEPLAY_UI_H

#include <stdint.h>
#include <plugin.h>
#include <timer/timer.h>
#include <versatileparam/idparam.h>
#include <widget/core/handler.h>
#include <widget/core/widget.h>
#include <widget/w_button_base.h>

/* events of every widget */
enum {
	EVENT_LAYOUT_DONE = 0x100004,
	EVENT_PAGE_READY = 0x100008,
	EVENT_TAP = 0x20004,
	EVENT_DOUBLE_TAP = 0x20005
};

/* the page's button calls the callback when it is decided; NULL if the page has no such button */
static inline __attribute__((always_inline)) paf::ui::Widget *
SetButtonCallback(paf::ui::Widget *page, const paf::IDParam &id, paf::ui::HandlerCB callback,
		  void *data)
{
	paf::ui::Widget *button = page->FindChild(id, 0);

	if (button != NULL)
		button->AddEventCallback(paf::ui::ButtonBase::CB_BTN_DECIDE, callback, data);
	return button;
}

/* the page's button cannot be pressed */
static inline __attribute__((always_inline)) void DisableButton(paf::ui::Widget *page,
								const paf::IDParam &id)
{
	paf::ui::Widget *button = page->FindChild(id, 0);

	if (button != NULL)
		static_cast<paf::ui::ButtonBase *>(button)->Disable(false);
}

/* remoteplay_ui.cpp */
void OnReadyPage(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userdata);
void OnConfirmPage(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userdata);
void OnConnectingPage(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userdata);
void OnConnectPage(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userdata);
/* the first page's slow appearance */
void OnFirstPageReady(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userdata);

/* remoteplay_ui_config.cpp */
void OnConfigPadPage(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userdata);
void OnConfigInitSettingPage(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
			     void *userdata);
void EnableReadyButtons(bool enable);
int OpenSettings();
void CloseSettings();
void ShowSettings();
void HideSettings();

/* remoteplay_ui_devreg.cpp */
void OnDevregOpeningPage(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userdata);
void OnDevregFromMenuPage(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
			  void *userdata);
void OnDevregInputPage(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userdata);
void OnDevregRegisteringPage(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
			     void *userdata);
void OnDevregRegisteredPage(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
			    void *userdata);

/* remoteplay_app.cpp */
void CheckMemory(const char *file, int line);
int ClearLiveAreaFrame();
int UpdateLiveAreaFrame();

#endif /* REMOTEPLAY_UI_REMOTEPLAY_UI_H */
