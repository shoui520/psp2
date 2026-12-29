#pragma once

#include <stdint.h>
#include <versatileparam/idparam.h>
#include <math/using_vectormath/v4.h>
#include <std/string>
#include <std/vector>
#include <widget/core/widget.h>
#include <widget/w_scene.h>
#include <widget/w_scroll_view_base.h>
#include "signup_env.h"
#include "signup_ui_base.h"
#include "signup_ui_rows.h"

template <typename A1> class Callback1;

struct SignupScrollEntry {
	int32_t kind;
	union {
		float posY;
		uint32_t widgetId;
	};
};

extern paf::vector<SignupScrollEntry> g_signupScrollHistory;
extern int32_t g_signupTransitionMode;

class SignupScene {
public:
	SignupScene();
	virtual ~SignupScene();
	virtual void Start(Callback1<int32_t> *callback);
	virtual void Finish();
	virtual void Abort();
	virtual void OnSessionExpired();
	virtual void OnSessionExpiredClosed(void *userData);

	void OnFinish(int32_t result) { m_result = result; Finish(); }

	Callback1<int32_t> *m_finishCallback;
	int32_t m_result;
};

class SignupPageScene : public SignupScene {
public:
	explicit SignupPageScene(const paf::IDParam &pageId);
	virtual ~SignupPageScene();

	virtual void Start(Callback1<int32_t> *callback);
	virtual void Finish();
	virtual void Abort();
	virtual void OnSessionExpired();
	virtual void OnSessionExpiredClosed(void *userData);
	virtual void OpenPage();
	virtual void CloseWithResult(int32_t result);
	virtual void OnPageOpen() = 0;
	virtual void OnFocusIn(paf::ui::EventListener *listener, int32_t type,
			       paf::ui::Handler *src, paf::ui::Event *e, void *userData);
	virtual void OnFocusOut(paf::ui::EventListener *listener, int32_t type,
				paf::ui::Handler *src, paf::ui::Event *e, void *userData);
	virtual void OnSetupLinkText();
	virtual void OnSaveScrollFocus(paf::ui::Widget *focusWidget, bool pushMarker);
	virtual void OnRestoreScrollFocus();
	virtual void OnPageClose();
	virtual void OnNaviPressed(int32_t button, void *userData);
	virtual void OnMoreButtonPressed(paf::ui::EventListener *listener, int32_t type,
					 paf::ui::Handler *src, paf::ui::Event *e, void *userData);
	virtual void OnScrollMore(paf::ui::EventListener *listener, int32_t type,
				  paf::ui::Handler *src, paf::ui::Event *e, void *userData);
	virtual void OnScrollViewChanged(paf::ui::EventListener *listener, int32_t type,
					 paf::ui::Handler *src, paf::ui::Event *e, void *userData);
	virtual void OnScrollViewReady(paf::ui::EventListener *listener, int32_t type,
				       paf::ui::Handler *src, paf::ui::Event *e, void *userData);

	void Complete(int32_t result);
	void CompleteFromCallback(int32_t result, void *userData);

	void BeginOpenTransition();
	void BeginCloseTransition();
	void AddFocusListeners(paf::ui::Widget *widget);
	void OnCloseTimer(paf::ui::EventListener *listener, int32_t type,
			  paf::ui::Handler *src, paf::ui::Event *e, void *userData);
	void OnRestoreScrollPos(paf::ui::EventListener *listener, int32_t type,
				paf::ui::Handler *src, paf::ui::Event *e, void *userData);
	void OnRestoreWidgetFocus(paf::ui::EventListener *listener, int32_t type,
				  paf::ui::Handler *src, paf::ui::Event *e, void *userData);
	void OnRestoreWidgetFocusAndScroll(paf::ui::EventListener *listener, int32_t type,
					   paf::ui::Handler *src, paf::ui::Event *e, void *userData);

	paf::IDParam m_pageId;
	paf::ui::Widget *m_scene;
	paf::ui::ScrollViewBase *m_scrollView;
	ScrollListEdgeHelper m_edgeHelper;
	int32_t m_hasFooterLink;
	float m_footerLinkOffset;
	paf::ui::Widget *m_moreButton;
	bool m_moreEnabled;
};

class SignupState {
public:
	SignupState() : m_scene(0) {}
	virtual ~SignupState() {}
	virtual void CreateScene() = 0;
	virtual SignupState *Next(int32_t *result) = 0;

	SignupScene *m_scene;
};

class SignupApp {
public:
	SignupApp();
	virtual ~SignupApp();
	void Start(Callback1<int32_t> *callback);
	void Abort();
	void OnStateFinished(int32_t result, void *userData);

private:
	void Shutdown();

	Callback1<int32_t> *m_finishCallback;
	SignupState *m_state;
	int32_t m_result;
};

/* Complete scenes (defined in signup_scenes_intro.cpp) */
class CompleteScene : public SignupPageScene {
public:
	explicit CompleteScene(int32_t mode);
	virtual ~CompleteScene();
	virtual void OnPageClose();
	virtual void OnPageOpen();

	int32_t m_mode;
	SignupTitleView m_title;
	NaviBar m_naviBar;
};

class CompleteAltScene : public SignupPageScene {
public:
	CompleteAltScene();
	virtual ~CompleteAltScene();
	virtual void OnPageOpen();
	virtual void OnNaviPressed(int32_t button, void *userData);
	void OnLoginDone(int32_t result, void *userData);
	void OnPasswordLoginDone(int32_t result, void *userData);
	void OnMasterLoginDone(int32_t result, void *userData);
	void OnSubProfileForResetDone(int32_t result, void *userData);
	void OnLogoutAfterError(int32_t unused, int32_t origError);
	void OnRegisterDone(int32_t result, void *userData);
	void OnPrefsDone(int32_t unused, void *userData);
	void OnCompleteRetry(void *userData);
	void OnCompleteBilling(int32_t unused, void *userData);
	void OnCompleteReset(int32_t unused, void *userData);

	SignupTitleView m_title;
	NaviBar m_naviBar;
};

/* Scene factory declarations (implemented in signup_scenes_*.cpp) */
SignupScene *CreateWelcomeScene();
SignupScene *CreateCountryScene();
SignupScene *CreateExistScene();
SignupScene *CreateTosuaScene();
SignupScene *CreateLegalNoticeScene();
SignupScene *CreateLegalSingleScene(int32_t mode);
SignupScene *CreatePrivacyPolicyScene();
SignupScene *CreateOnlineIdScene(int32_t mode);
SignupScene *CreateAccountScene(int32_t step);
SignupScene *CreateConfirmScene();
SignupScene *CreateMasterNewScene();
SignupScene *CreateMasterExistScene();
SignupScene *CreateSubScene();
SignupScene *CreateSubBillingInfoScene();
SignupScene *CreateSubLegalNoticeScene();
SignupScene *CreateSubVerifyScene();
SignupScene *CreateBillingScene();
SignupScene *CreateVerifyBillingScene();
