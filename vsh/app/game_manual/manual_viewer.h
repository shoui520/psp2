/*
 * The manual's page (page_main): the list of the pages, one or two across, the buttons under it
 * and the slider the page is chosen with.
 */
#ifndef GAME_MANUAL_MANUAL_VIEWER_H
#define GAME_MANUAL_MANUAL_VIEWER_H

#include <stdint.h>
#include <common/shared_ptr.h>
#include <inputdevice/inputlistener.h>
#include <math/math.h>
#include <timer/timer.h>
#include <widget/core/animlistener.h>
#include <widget/core/event.h>
#include <widget/core/handler.h>
#include <widget/w_file_list.h>
#include "slide_file_list.h"

class ManualApp;

/* how many pages the screen shows */
enum ManualLayout {
	MANUAL_LAYOUT_SINGLE = 0,
	MANUAL_LAYOUT_DOUBLE = 1
};

class ManualViewer {
public:
	ManualViewer(ManualApp *app, int32_t pageNum);
	~ManualViewer();

	int32_t Initialize();
	int32_t Open(paf::ui::Widget *page, int32_t startPage);
	void RemoveInputListeners();

	void ShowSlider(bool show);
	void ShowFooter(bool transition);
	void UpdateButtons();
	void EnablePageFocus(bool enable);
	void SetSnapPoints(int32_t layout, SlideFileList *list, uint32_t pageNum);
	paf::intrusive_ptr<paf::ui::filelist::SegmentSource> CreateSegmentSource();
	paf::math::v2 GetGenerateMargin(const int32_t &layout);
	paf::math::v2 GetViewMargin(const int32_t &layout);
	SlideFileList *CreateList(paf::ui::Widget *parent, const paf::IDParam &id);
	int32_t SetLayout(int32_t layout);
	void SetPage(int32_t page);
	void CancelPageJobs();
	void UpdateSlider();
	bool IsButtonFocused();

	/* what the keys and the sticks do to the page shown */
	void ScrollRight();
	void ScrollLeft();
	void ScrollUp();
	void ScrollDown();
	void ZoomIn();
	void ZoomOut();

	void OnSliderChanged(int32_t type, paf::ui::Handler *self, paf::ui::Event *e);
	void OnSliderDragged(int32_t type, paf::ui::Handler *self, paf::ui::Event *e);
	void OnFooterShown(int32_t type, paf::ui::Handler *self, paf::ui::Event *e);
	void OnFooterFadeIn(paf::Timer *timer, paf::ui::AnimListener *listener, void *widget,
			    void *userdata, void *opt);
	void OnSliderShown(paf::Timer *timer, paf::ui::AnimListener *listener, void *widget,
			   void *userdata, void *opt);
	void OnSliderHidden(paf::Timer *timer, paf::ui::AnimListener *listener, void *widget,
			    void *userdata, void *opt);

	static void OnInitPrevButton(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				     void *userdata);
	static void OnInitNextButton(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				     void *userdata);
	static void OnInitLayoutButton(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				       void *userdata);
	static void OnInitPageButton(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				     void *userdata);
	static void OnMediaEvent(int event, void *arg, int reserved, void *userdata);
	static void OnPrev(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userdata);
	static void OnPrevHold(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
			       void *userdata);
	static void OnPrevRelease(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				  void *userdata);
	static void OnNext(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userdata);
	static void OnNextHold(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
			       void *userdata);
	static void OnNextRelease(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				  void *userdata);
	static void OnLayoutButton(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				   void *userdata);
	static void OnPageKey(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
			      void *userdata);
	static void OnPageButton(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				 void *userdata);
	static void OnListReady(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				void *userdata);
	static void OnListScrolled(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				   void *userdata);
	static void OnListTap(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
			      void *userdata);
	static void OnSliderChangedCB(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				      void *userdata);
	static void OnSliderDraggedCB(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				      void *userdata);
	static void OnSliderEnd(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				void *userdata);
	static void OnFooterShownCB(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				    void *userdata);
	static void OnFooterHidden(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				   void *userdata);
	static void OnFooterFadeInCB(paf::Timer *timer, paf::ui::AnimListener *listener,
				     void *widget, void *userdata, void *opt);
	static void OnSliderShownCB(paf::Timer *timer, paf::ui::AnimListener *listener,
				    void *widget, void *userdata, void *opt);
	static void OnSliderHiddenCB(paf::Timer *timer, paf::ui::AnimListener *listener,
				     void *widget, void *userdata, void *opt);

	ManualApp *m_app;
	uint32_t m_pageNum;
	int32_t m_layout;
	SlideFileList *m_list;
	bool m_footerShown;
	/* the page shown, from 1 */
	int32_t m_page;
	SceUInt64 m_lastTurnTime;
	paf::common::SharedPtr<paf::inputdevice::InputListener> m_padListener;
	paf::common::SharedPtr<paf::inputdevice::InputListener> m_stickListener;
	bool m_sliderShown;
	bool m_ready;
};

#endif
