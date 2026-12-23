#pragma once

#include "quick_signup_app.h"
#include "quick_signup_navigation.h"

class SignupPageBase : public QuickSignupScene {
public:
	explicit SignupPageBase(const paf::IDParam &pageId);
	virtual ~SignupPageBase();
	virtual void Start(Callback1<int32_t> *callback);
	virtual void Finish();
	virtual void Abort();
	virtual void Open();
	virtual void CloseWithResult(int32_t result);
	virtual void OnCreate() = 0;
	virtual void SetupCloseTransition();
	virtual void OnButtonPressed(int32_t buttonId, void *userData);

	void PlayOpenAnim();
	void PlayCloseAnim();
	void OnCloseTimer(paf::ui::EventListener *, int32_t, paf::ui::Handler *, paf::ui::Event *, void *);

	paf::IDParam m_pageId;
	paf::ui::Scene *m_scene;
	paf::ui::Widget *m_scrollView;
	SignupScrollListEdge m_edgeBinder;
};

extern int32_t g_signupTransitionMode;
