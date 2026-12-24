/*
 * The view of the application's menu: what is set, and the way to each setting. Names ours.
 */
#ifndef MENU_VIEW_H
#define MENU_VIEW_H

#include <stdint.h>
#include <plugin.h>
#include <graphics/drawobj/text_obj.h>
#include <widget/w_button.h>
#include <widget/w_text.h>
#include "app_view.h"

/* what the view tells its listeners, besides AppViewEvent */
enum MenuViewEvent {
	MENU_VIEW_EVENT_FEATURES = 4,
	MENU_VIEW_EVENT_GAMES = 5,
	MENU_VIEW_EVENT_PSN = 6,
	MENU_VIEW_EVENT_DURATION = 7,
	MENU_VIEW_EVENT_PASSCODE = 8
};

class MenuView : public AppView {
public:
	MenuView(paf::Plugin *plugin);
	virtual ~MenuView();

	virtual void Create(paf::ui::Widget *root);
	virtual void Destroy();
	virtual void Enter();

	void OpenWelcomeDialog();
	/* shows what is set now */
	void Update();

	void OnFeatures();
	void OnGames();
	void OnPsn();
	void OnDuration();
	void OnPasscode();
	void FitDurationLabel(paf::graph::TextObj *text);
	void FitLabel(paf::graph::TextObj *text);
	void FitStateText(paf::ui::Text *text);
	void StartScroll(paf::ui::Text *text);
	void StopScroll(paf::ui::Text *text);

	paf::ui::Button *m_featuresButton;
	paf::ui::Button *m_gamesButton;
	paf::ui::Button *m_durationButton;
	paf::ui::Button *m_passcodeButton;
	paf::ui::Button *m_psnButton;
};

#endif
