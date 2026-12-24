/*
 * MailView, ViewTransition, and ViewStack (0x8104E4C8..0x810525E4).
 */
#ifndef VSH_APP_MAIL_MAILCLIENTS_VIEW_VIEW_STACK_H
#define VSH_APP_MAIL_MAILCLIENTS_VIEW_VIEW_STACK_H

#include <stdint.h>
#include <std/map>
#include <std/memory>
#include <std/string>
#include <widget/w_plane.h>
#include <widget/w_scene.h>
#include <widget/w_text.h>
#include <widget/w_button_base.h>
#include <widget/core/widget.h>
#include <widget/core/handler.h>
#include "controller/include/mail_event.h"

namespace mail {

class GroupInfo;
class MessageInfo;
class MailView;
class HeaderFooterView;
class MessageListView;
class OnlineIdInputView;
class RecipientView;
class RootView;
class SignInView;

/* Base class for page/header transitions (0x81051288..0x81051CC4) */
class ViewTransition : public paf::common::RefObj {
public:
	ViewTransition() : RefObj(), m_objectId(0), m_mode(0) {}
	virtual ~ViewTransition() {}
	virtual void Start(MailView *view) = 0;

	void AnimateHeaderWidget(paf::ui::Widget *header, int32_t animType);

	uint32_t m_objectId;		/* +0x08 */
	int32_t m_mode;			/* +0x0C (0=open, 1=close) */
};

class PageSlideInTransition : public ViewTransition {
public:
	explicit PageSlideInTransition(int32_t dir) : ViewTransition(), m_dir(dir) {}
	virtual ~PageSlideInTransition() {}
	virtual void Start(MailView *view);

	int32_t m_dir;			/* +0x10 */
};

class PageSlideOutTransition : public ViewTransition {
public:
	explicit PageSlideOutTransition(int32_t dir) : ViewTransition(), m_dir(dir) {}
	virtual ~PageSlideOutTransition() {}
	virtual void Start(MailView *view);

	int32_t m_dir;			/* +0x10 */
};

class FadeTransition : public ViewTransition {
public:
	explicit FadeTransition(float targetAlpha)
		: ViewTransition(), m_targetAlpha(targetAlpha) {}
	virtual ~FadeTransition() {}
	virtual void Start(MailView *view);

	float m_targetAlpha;		/* +0x10 */
};

class FlipInTransition : public ViewTransition {
public:
	FlipInTransition(int32_t dir, int32_t headerAnim, bool reverse)
		: ViewTransition()
		, m_dir(dir)
		, m_headerAnim(headerAnim)
		, m_reverse(reverse)
	{
	}
	virtual ~FlipInTransition() {}
	virtual void Start(MailView *view);

	int32_t m_dir;			/* +0x10 */
	int32_t m_headerAnim;		/* +0x14 */
	bool m_reverse;			/* +0x18 */
};

class FlipOutTransition : public ViewTransition {
public:
	FlipOutTransition(int32_t dir, int32_t headerAnim, bool reverse)
		: ViewTransition()
		, m_dir(dir)
		, m_headerAnim(headerAnim)
		, m_reverse(reverse)
	{
	}
	virtual ~FlipOutTransition() {}
	virtual void Start(MailView *view);

	int32_t m_dir;			/* +0x10 */
	int32_t m_headerAnim;		/* +0x14 */
	bool m_reverse;			/* +0x18 */
};

/* Base helper so MailView places paf::ui::EventListener at +0x0C */
class MailViewObject : public paf::common::RefObj {
public:
	MailViewObject() : RefObj(), m_objectId(0) {}
	virtual ~MailViewObject() {}

	uint32_t m_objectId;		/* +0x08 */
};

/* Base class for all 12 ScePsnMail UI views (0x1C bytes) */
class MailView : public MailViewObject, public paf::ui::EventListener {
public:
	MailView();
	virtual ~MailView();

	virtual uint32_t GetViewId() const { return 0; }
	virtual int32_t OnEvent(paf::intrusive_ptr<MailEvent> event);
	virtual paf::ui::Widget *GetHeaderWidget() { return NULL; }
	virtual int32_t Do(int32_t type, paf::ui::Handler *handler, paf::ui::Event *ev) { return 0; }
	virtual int32_t OnOpen(uint32_t prevViewId, int64_t param,
			       paf::intrusive_ptr<paf::common::RefObj> data);
	virtual void OnOpenDone();
	virtual int32_t OnClose(uint32_t nextViewId);
	virtual void OnCloseDone();
	virtual paf::intrusive_ptr<ViewTransition> CreateTransition(uint32_t fromId,
								    uint32_t toId);

	static void CloseAllPopupsOrDispatch();
	void SetCurrentGroup(paf::intrusive_ptr<GroupInfo> group);
	paf::intrusive_ptr<GroupInfo> GetCurrentGroup();
	static void ClearReportTask();

	void ResumeInput();
	void ShowPage();
	void PauseInput();
	void Open(uint32_t prevViewId, int64_t param,
		  paf::intrusive_ptr<paf::common::RefObj> data);
	void HideOrDestroyPage();
	void Close(uint32_t nextViewId);
	void DisableInputWithHeader();
	void EnableInputWithHeader();

	void ResetActionFlags();
	void ResetActionFlagsWithError(bool showError, int32_t errorCode);
	void ReportMessage(paf::intrusive_ptr<MessageInfo> msg,
				       int32_t result);
	void LaunchUriDeferred(paf::string uri);
	void ShowAttachmentErrorIcon(int32_t errorCode);
	void OpenAttachment(paf::intrusive_ptr<MessageInfo> msg,
			    paf::ui::Text *bodyText, paf::ui::Widget *callerWidget);
	void RequestMessageDetail(paf::intrusive_ptr<MessageInfo> msg);
	void OpenOrFetchMessageDetail(paf::intrusive_ptr<MessageInfo> msg,
				      paf::ui::Text *bodyText, paf::ui::Widget *callerWidget);
	void StartReportMessage(paf::intrusive_ptr<MessageInfo> msg,
				    paf::ui::Text *bodyText, paf::ui::Widget *callerWidget);
	int32_t CancelReportTask();
	void LaunchOfferUrl(paf::intrusive_ptr<MessageInfo> msg);
	void OnAttachmentAction(paf::intrusive_ptr<MessageInfo> msg,
				paf::ui::Text *bodyText, paf::ui::Widget *callerWidget,
				const paf::IDParam &progressDialogId);
	void UpdateMessageItemWidget(paf::intrusive_ptr<MessageInfo> msg,
				     paf::ui::Widget *itemWidget, int32_t flags,
				     paf::ui::Widget *bodyWidget);
	void OpenSenderProfile(paf::intrusive_ptr<MessageInfo> msg,
			       paf::ui::ButtonBase *button);

	static void OnFadeInDoneCb(paf::Timer *timer, paf::ui::AnimListener *listener,
				   void *userData, void *, void *);
	static void OnFadeOutDoneCb(paf::Timer *timer, paf::ui::AnimListener *listener,
				    void *userData, void *, void *);
	static void OnTimerOpenDoneCb(int32_t type, paf::ui::Handler *handler,
				      paf::ui::Event *ev, void *userData);
	static void OnTimerCloseDoneCb(int32_t type, paf::ui::Handler *handler,
				       paf::ui::Event *ev, void *userData);

	paf::ui::Widget *m_page;	/* +0x14 */
	uint32_t m_viewFlags;		/* +0x18 */
};

class ViewStack : public MailEventObserver {
public:
	ViewStack();
	virtual ~ViewStack();

	void Initialize();
	void Finalize();
	void RegisterView(paf::intrusive_ptr<MailView> view);
	paf::intrusive_ptr<MailView> FindView(uint32_t viewId);
	paf::ui::Scene *GetBasePage(const paf::IDParam &) { return m_basePage; }
	paf::intrusive_ptr<MailView> GetCurrentView() { return m_currentView; }
	paf::intrusive_ptr<MailView> GetPrevView() { return m_prevView; }
	void CloseAllPopups();
	virtual int32_t OnEvent(paf::intrusive_ptr<MailEvent> event);
	void SetViewsInputDisabled(bool disabled);
	void LockInput();
	void UnlockInput();

	uint32_t m_objectId;						/* +0x08 */
	paf::map<uint32_t, paf::intrusive_ptr<MailView> > m_views;	/* +0x0C */
	paf::intrusive_ptr<MailView> m_currentView;			/* +0x18 */
	paf::intrusive_ptr<MailView> m_prevView;			/* +0x1C */
	paf::ui::Scene *m_basePage;					/* +0x20 */
	paf::ui::Plane *m_bgPlane;					/* +0x24 */
	paf::ui::Plane *m_dimmerPlane;					/* +0x28 */
	int32_t m_inputLockCount;					/* +0x2C */
	bool m_isReady;							/* +0x30 */
};

} /* namespace mail */

#endif /* VSH_APP_MAIL_MAILCLIENTS_VIEW_VIEW_STACK_H */
