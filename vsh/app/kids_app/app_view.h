/*
 * The base of the application's views: a panel in its page's root with a header and a footer,
 * and the animations it comes and goes with. Names ours.
 */
#ifndef APP_VIEW_H
#define APP_VIEW_H

#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <plugin.h>
#include <std/string>
#include <versatileparam/idparam.h>
#include <widget/core/widget.h>
#include <widget/w_button.h>
#include <widget/w_text.h>
#include "view_base.h"

/* what a view tells its listeners */
enum AppViewEvent {
	APP_VIEW_EVENT_OK = 1,
	APP_VIEW_EVENT_CANCEL = 2,
	/* the view's last animation has ended */
	APP_VIEW_EVENT_EXITED = 3
};

/* the directions of SetFocusDirectionWidget */
enum AppFocusDirection {
	APP_FOCUS_DIRECTION_UP = 0,
	APP_FOCUS_DIRECTION_DOWN = 1,
	APP_FOCUS_DIRECTION_LEFT = 2,
	APP_FOCUS_DIRECTION_RIGHT = 3
};

/* a widget's child when it is of the type */
#define APP_FIND_CHILD(parent, type, hash)						\
	((parent)->FindChild(paf::IDParam((uint32_t)hash), 0) != NULL &&		\
	 (parent)->FindChild(paf::IDParam((uint32_t)hash), 0)->IsInherit(type::TypeName()) ? \
	 static_cast<type *>((parent)->FindChild(paf::IDParam((uint32_t)hash), 0)) : NULL)

/* a widget's draw object when it is of the type */
#define APP_GET_DRAW_OBJ(widget, type)							\
	((widget)->GetDrawObj(0) != NULL &&						\
	 (widget)->GetDrawObj(0)->IsInherit(type::DrawObjType()) ?			\
	 static_cast<type *>((widget)->GetDrawObj(0)) : NULL)

/* the panel's children's clipping and the panel */
#define APP_ID_CLIPPER		0x7B0AAB5A
#define APP_ID_PANEL		0x983E1D16

/* the dialog's buttons (SceCommonGuiDialog_6CD802FC) */
#define APP_DIALOG_BUTTON_YES	4
#define APP_DIALOG_BUTTON_NO	5

class AppView : public ViewBase {
public:
	AppView(paf::Plugin *plugin);
	virtual ~AppView();

	virtual void Show();
	virtual void Hide();
	virtual void Create(paf::ui::Widget *root);
	virtual void Destroy();

	virtual bool IsReady()
	{
		return m_root != NULL;
	}

	/* the view comes to the front, goes behind another, comes back, or goes */
	virtual void Enter();
	virtual void Leave();
	virtual void Return();
	virtual void Exit();

	/* the footer's buttons */
	virtual void OnCancel();
	virtual void OnOk();
	virtual void SetHeader(const paf::wstring &title, bool hide);
	/* the answer to OpenConfirmDialog */
	virtual void OnConfirmYes();
	virtual void OnConfirmNo();

	void CreateHeader(paf::ui::Widget *parent, const paf::wstring &title);
	void CreateHeader(paf::ui::Widget *parent, const paf::IDParam &titleId);
	void CreateFooter(paf::ui::Widget *parent);
	/* asks before the applications are closed for the changed settings */
	void OpenConfirmDialog();
	void OnConfirmButton(SceInt32 dialogId, SceInt32 button);

	static void OnExitedCB(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
			       void *userdata);

	paf::ui::Widget *m_base;
	paf::ui::Widget *m_header;
	paf::ui::Text *m_title;
	paf::ui::Widget *m_footer;
	paf::ui::Widget *m_panel;
	paf::ui::Button *m_cancelButton;
	paf::ui::Button *m_okButton;
};

/* what a listener that was taken off its widget returns, as paf::ui::EventCBListener does (name
   ours) */
#define APP_LISTENER_ERROR_KILLED	0x80AF4101

/* a listener that calls a method of an object, without the event's arguments */
template<class T>
class AppMemberListener : public paf::ui::EventListener {
public:
	typedef void (T::*Method)();

	AppMemberListener(T *object, Method method) : m_object(object), m_method(method)
	{
	}

	virtual ~AppMemberListener()
	{
	}

	virtual int32_t Do(int32_t type, paf::ui::Handler *self, paf::ui::Event *e)
	{
		if (m_killed)
			return APP_LISTENER_ERROR_KILLED;
		(m_object->*m_method)();
		return 0;
	}

	T *m_object;
	Method m_method;
};

/* the same, with an argument of its own */
template<class T, class A>
class AppMemberArgListener : public paf::ui::EventListener {
public:
	typedef void (T::*Method)(A arg);

	AppMemberArgListener(T *object, Method method, A arg)
		: m_object(object), m_method(method), m_arg(arg)
	{
	}

	virtual ~AppMemberArgListener()
	{
	}

	virtual int32_t Do(int32_t type, paf::ui::Handler *self, paf::ui::Event *e)
	{
		if (m_killed)
			return APP_LISTENER_ERROR_KILLED;
		(m_object->*m_method)(m_arg);
		return 0;
	}

	T *m_object;
	Method m_method;
	A m_arg;
};

/* a listener with the method, and with its argument */
template<class T>
static inline paf::ui::EventListener *NewListener(T *object, void (T::*method)())
{
	return new AppMemberListener<T>(object, method);
}

template<class T, class A>
static inline paf::ui::EventListener *NewListener(T *object, void (T::*method)(A arg), A arg)
{
	return new AppMemberArgListener<T, A>(object, method, arg);
}

#endif
