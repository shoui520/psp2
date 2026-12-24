/*
 * The view of the content's parental control level: a slide bar with the levels, the marks of the
 * country's rating organisation that are allowed, and what age the level is for. Names ours.
 */
#ifndef GAMES_VIEW_H
#define GAMES_VIEW_H

#include <stdint.h>
#include <plugin.h>
#include <std/string>
#include <std/vector>
#include <widget/w_button.h>
#include <widget/w_scroll_view_base.h>
#include <widget/w_slidebar.h>
#include <widget/w_text.h>
#include "app_view.h"

class KidsAppRating;

/* the level from which content for an age is allowed; a table ends with one without a name */
class KidsAppAge {
public:
	const char *name;
	int32_t age;
	int32_t level;
};

class GamesView : public AppView {
public:
	/* a rating mark's plane, and the level it takes */
	class Mark {
	public:
		paf::ui::Widget *widget;
		int32_t level;
	};

	GamesView(paf::Plugin *plugin);
	virtual ~GamesView();

	virtual void Create(paf::ui::Widget *root);
	virtual void Destroy();
	virtual void OnCancel();
	virtual void OnOk();
	virtual void OnConfirmYes();
	virtual void OnConfirmNo();

	paf::wstring GetLevelText(uint32_t level);
	void UpdateLevelText();
	void UpdateMarks();
	/* the country's marks and ages, or NULL */
	void FindRatings(paf::string country, const KidsAppRating **ratings, const KidsAppAge **ages);
	void StartGlow(paf::ui::Widget *slideBar);
	void OnSlide();
	void OnDragEnd();
	void OpenHint();
	/* the address of a page of the country's legal documents */
	void GetLegalUrl(paf::string *url, const char *country, const char *page, const char *language);
	void OpenRatingPage();
	void FitOffText();

	static void OnKeyCB(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userdata);

	paf::Plugin *m_resourcePlugin;
	paf::ui::ScrollView *m_scrollView;
	paf::ui::SlideBar *m_slideBar;
	paf::ui::Text *m_levelText;
	paf::ui::ButtonBase *m_hintButton;
	/* 1 to 11, or 0 without a restriction */
	int32_t m_level;
	/* the level before the slider was last let go */
	int32_t m_previousLevel;
	paf::vector<Mark> m_marks;
	const KidsAppAge *m_ages;
	paf::string m_country;
	paf::string m_language;
	bool m_glowing;
};

#endif
