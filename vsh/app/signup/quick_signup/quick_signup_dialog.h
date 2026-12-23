#pragma once

#include <plugin.h>

/* The server's refusal of an account whose country cannot use this device, and the message the
   application shows for it, sending the user to the web site (names ours) */
#define SIGNUP_ERROR_COMMERCE_COUNTRY_NOT_ALLOWED	(-2141908921)	/* 0x80551047 */
#define SIGNUP_ERROR_COUNTRY_NOT_ALLOWED		(-2130706431)	/* 0x81000001 */

class QuickSignupDialog {
public:
	QuickSignupDialog();
	virtual ~QuickSignupDialog();
	virtual void PrepareAndShow(bool playOpenAnim);
	virtual void PlayOpenAnim();
	virtual void PlayCloseAnim();
	virtual void Close(bool animate);

	paf::IDParam m_pageId;
	int32_t m_commonDialogId;
	paf::ui::Widget *m_parentScene;
	paf::ui::Scene *m_scene;
	paf::ui::Widget *m_panel;
};

void QuickSignupListDialogInit();
void QuickSignupListDialogTerm();
void QuickSignupPopupInit();
void QuickSignupPopupTerm();
void QuickSignupErrorInit();
void QuickSignupErrorTerm();
void QuickSignupPopupClose(int32_t result);
void QuickSignupPopupCloseImmediate();
void QuickSignupErrorCloseImmediate();
void QuickSignupListDialogCloseImmediate();
void QuickSignupCloseAllDialogs();
template <typename A1> class Callback1;
int32_t QuickSignupPopupShow(int32_t type, const paf::wstring &text,
			     paf::ui::Widget *parent, Callback1<int32_t> *callback);
class Callback0;
int32_t QuickSignupErrorShow(int32_t error, paf::ui::Widget *parent, Callback0 *callback);

template <typename Obj>
class SignupEventListener : public paf::ui::EventListener {
public:
	typedef void (Obj::*Method)(paf::ui::EventListener *, int32_t, paf::ui::Handler *, paf::ui::Event *, void *);

	SignupEventListener(Obj *obj, Method method, void *userData)
		: m_obj(obj), m_method(method), m_userData(userData)
	{
	}

	virtual ~SignupEventListener() {}

	virtual int32_t Do(int32_t type, paf::ui::Handler *self, paf::ui::Event *e)
	{
		if (m_killed)
			return -1;
		if (m_obj != NULL && m_method != NULL)
			(m_obj->*m_method)(this, type, self, e, m_userData);
		return 0;
	}

	Obj *m_obj;
	Method m_method;
	void *m_userData;
};

class ListEdge;

class SignupScrollListEdge {
public:
	SignupScrollListEdge() : m_listEdge(NULL) {}
	virtual ~SignupScrollListEdge() {}

	void Attach(paf::ui::Widget *parent, paf::ui::Widget *target, const paf::IDParam &style,
		    const paf::math::v4 &pos, const paf::math::v4 &size);

	ListEdge *m_listEdge;
};
