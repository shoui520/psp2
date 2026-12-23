#pragma once

#include "quick_signup_dialog.h"

class SignupHeaderBar {
public:
	SignupHeaderBar();
	virtual ~SignupHeaderBar();
	void Open(paf::ui::Widget *parent);
	void Init(paf::ui::Widget *parent, const paf::IDParam &title);

	paf::ui::Widget *m_titleWidget;
	paf::IDParam m_titleId;
};

class SignupFooterBar {
public:
	SignupFooterBar();
	virtual ~SignupFooterBar();
	void Init(paf::ui::Widget *parent, Callback1<int32_t> *onButton);
	void SetButtonVisible(int32_t index, bool visible);
	void SetNextLabel(const paf::IDParam &label);
	void SetNextEnabled(bool enabled);
	void OnBackgroundReady(paf::ui::EventListener *, int32_t, paf::ui::Handler *, paf::ui::Event *, void *);
	void OnButtonEvent(paf::ui::EventListener *, int32_t, paf::ui::Handler *, paf::ui::Event *, void *);

	Callback1<int32_t> *m_onButton;
	ListEdge *m_background;
	paf::ui::Widget *m_root;
	paf::ui::Widget *m_buttons[2];
	paf::IDParam m_nextLabelId;
	paf::ui::EventListener *m_backgroundListener;
};
