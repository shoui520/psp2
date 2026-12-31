#pragma once

#include <stddef.h>
#include <stdint.h>
#include <versatileparam/idparam.h>
#include <math/using_vectormath/v4.h>
#include <widget/core/event.h>
#include <widget/core/handler.h>
#include <widget/core/widget.h>
#include <widget/w_num_spin.h>
#include <widget/w_scroll_view_base.h>
#include <widget/w_text.h>
#include <std/string>
#include "signup_internal.h"
#include "signup_models.h"
#include "signup_account_models.h"

#define RCO_STYLE_DIALOG_SHADOW		0x7D361522U

/* dialog animation constants and the field error colour, shared module-wide
   (0x8107ec38 200.0f, 0x8107ec3c 1.1f, 0x8107ec40 0.8f, 0x8107ec6c 0xFF4F00E5) */
extern const float g_signupDialogOpenTime;
extern const float g_signupDialogShadowScale;
extern const float g_signupDialogShadowTime;
extern const uint32_t g_signupFieldErrorColor;

template <typename Obj>
class MemberEventListener : public paf::ui::EventListener {
public:
	typedef void (Obj::*Method)(paf::ui::EventListener *, int32_t, paf::ui::Handler *,
				    paf::ui::Event *, void *);

	MemberEventListener(Obj *obj, Method method, void *userData)
		: m_obj(obj), m_method(method), m_userData(userData)
	{
	}

	virtual ~MemberEventListener() {}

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

/* ---- Auto-shrink text helper (0x810283e0) ---- */
void SignupSetAutoShrinkText(paf::ui::Widget *widget, const wchar_t *text, float extraWidth = 0.0f);

/* ---- FieldLabel (0x81022048..0x81022566) ---- */
class SignupFieldLabel {
public:
	SignupFieldLabel();
	virtual ~SignupFieldLabel();

	void Bind(paf::ui::Widget *widget, const paf::IDParam &textId);
	void SetRequired(bool required);
	void SetError(int32_t errorCode);

	paf::ui::Text *m_text;
	paf::ui::Text *m_subText;
	paf::IDParam m_textId;
};

/* ---- FormRowBase (0x810225f8) ---- */
class SignupFormRowBase {
public:
	SignupFormRowBase() : m_container(NULL) {}
	virtual ~SignupFormRowBase() {}
	virtual float GetBoxSpacing() { return 20.0f; }
	virtual paf::ui::Widget *GetContainer() { return m_container; }
	virtual void SetContainer(paf::ui::Widget *container) { m_container = container; }

	void SetupContainer(paf::ui::Widget *parent, bool verticalBox, bool openWrapperTemplate);

	paf::ui::Widget *m_container;
};

/* ---- DialogBase (40B = 0x28, 0x8101ce90..0x8101d83c) ---- */
class SignupDialogBase {
public:
	SignupDialogBase();
	virtual ~SignupDialogBase();

	virtual void PrepareAndShow(bool playOpenAnim);
	virtual void PlayOpenAnim();
	virtual void PlayCloseAnim();
	virtual void Close(bool animate);

	paf::IDParam m_pageId;
	int32_t m_commonDialogId;
	paf::ui::Widget *m_parentScene;
	paf::ui::Widget *m_parentMoreButton;
	paf::ui::Scene *m_scene;
	paf::ui::Widget *m_panel;
};

/* ---- PageDialogBase (48B = 0x30, 0x81025aac..0x81026636) ---- */
class PageDialogBase : public SignupDialogBase {
public:
	PageDialogBase();
	virtual ~PageDialogBase();

	virtual void PrepareAndShow(bool playOpenAnim);
	virtual void PlayOpenAnim();
	virtual void PlayCloseAnim();
	virtual void Close(bool animate);

	paf::ui::Widget *m_fadeTarget;
	bool m_fadeEnabled;
	bool m_canceled;
};

/* ---- NumSpinController (16B = 0x10, 0x81035380..0x810355a8) ---- */
class SignupNumSpinController {
public:
	SignupNumSpinController();
	virtual ~SignupNumSpinController();

	void Bind(paf::ui::Widget *widget, SignupSpinFieldModel *model, Callback1<int32_t> *onChanged);
	void SyncFromModel();
	void OnValueChanged(paf::ui::EventListener *listener, int32_t type,
			    paf::ui::Handler *self, paf::ui::Event *e, void *userData);

	paf::ui::NumSpin *m_spin;
	SignupSpinFieldModel *m_model;
	Callback1<int32_t> *m_onChanged;
};

/* ---- DateSelectButton & SignupDateSelect (0x81034690..0x81035380) ---- */
struct SignupDateSelectParam {
	paf::ui::Widget *anchorWidget;
	const wchar_t *title;
	SignupBirthDateModel *model;
	Callback1<SignupBirthDateModel *> *callback;
};

int32_t SignupDateSelectOpen(const SignupDateSelectParam *param);
void SignupDateSelectInit();
void SignupDateSelectClose();
void SignupDateSelectTerm();

class DateSelectButton {
public:
	DateSelectButton();
	virtual ~DateSelectButton();

	void Bind(paf::ui::Widget *button, const paf::IDParam &titleId,
		  SignupBirthDateModel *model, Callback1<SignupBirthDateModel *> *onSelected);
	void RefreshText();
	void OnButtonPressed(paf::ui::EventListener *listener, int32_t type,
			     paf::ui::Handler *self, paf::ui::Event *e, void *userData);
	void OnDialogResult(SignupBirthDateModel *result, void *userData);

	paf::ui::Widget *m_button;
	paf::IDParam m_titleId;
	SignupBirthDateModel *m_model;
	Callback1<SignupBirthDateModel *> *m_onSelected;
};

/* ---- PeriodSelectButton & SignupPeriodSelect (0x810355ac..0x81036118) ---- */
struct SignupPeriodSelectParam {
	paf::ui::Widget *anchorWidget;
	const wchar_t *title;
	CardDateField *model;
	Callback1<CardDateField *> *callback;
};

int32_t SignupPeriodSelectOpen(const SignupPeriodSelectParam *param);
void SignupPeriodSelectInit();
void SignupPeriodSelectClose();
void SignupPeriodSelectTerm();

class PeriodSelectButton {
public:
	PeriodSelectButton();
	virtual ~PeriodSelectButton();

	void Bind(paf::ui::Widget *button, const paf::IDParam &titleId,
		  CardDateField *model, Callback1<CardDateField *> *onSelected);
	void RefreshText();
	void OnButtonPressed(paf::ui::EventListener *listener, int32_t type,
			     paf::ui::Handler *self, paf::ui::Event *e, void *userData);
	void OnDialogResult(CardDateField *result, void *userData);

	paf::ui::Widget *m_button;
	paf::IDParam m_titleId;
	CardDateField *m_model;
	Callback1<CardDateField *> *m_onSelected;
};

/* ---- SignupScrollListEdgeHelper (0x81022b8c) ---- */
class ListEdge;

class SignupScrollListEdgeHelper {
public:
	SignupScrollListEdgeHelper() : m_listEdge(NULL) {}
	virtual ~SignupScrollListEdgeHelper() {}

	void Attach(paf::ui::Widget *parent, paf::ui::Widget *target,
		    const paf::IDParam &styleId, const paf::math::v4 &pos,
		    const paf::math::v4 &size);

	ListEdge *m_listEdge;
};

class SignupNoopScrollBarController : public paf::ui::ScrollViewScrollBarController {
public:
	SignupNoopScrollBarController() {}
	virtual ~SignupNoopScrollBarController() {}
	virtual void UpdateLayout(const paf::ui::ScrollViewBarLayout &layout) { (void)layout; }
};

/* ---- Common Dialog (0x8101dab8..0x8101e870) ---- */
int32_t SignupCommonDialogShow(int32_t kind, const paf::wstring &message,
			       paf::ui::Widget *parentScene, Callback1<int32_t> *callback);
void SignupCommonDialogDismiss(int32_t result);
void SignupCommonDialogInit();
void SignupCommonDialogClose();
void SignupCommonDialogTerm();

/* ---- Hint Dialog (0x810203e0..0x81020d84) ---- */
int32_t SignupHintDialogOpen(const paf::IDParam &titleId, const paf::IDParam &templateId,
			     paf::ui::Widget *parentScene, Callback0 *callback);
paf::ui::Widget *SignupHintDialogGetScrollBase();
void SignupHintDialogInit();
void SignupHintDialogClose();
void SignupHintDialogTerm();

/* ---- Error Dialog (0x8101e870..0x8102016e) ---- */
struct SignupErrorInfo {
	paf::IDParam titleId;
	int32_t errorCode;
	uint32_t detailFlags;
	paf::wstring message;

	SignupErrorInfo(const paf::IDParam &title, int32_t code, uint32_t flags)
		: titleId(title), errorCode(code), detailFlags(flags) {}
};

void SignupErrorBuildContent(paf::ui::Widget *parent, SignupErrorInfo *info, bool inDialog);
int32_t SignupErrorDialogShow(SignupErrorInfo *info, paf::ui::Widget *parentScene,
			      Callback0 *callback);
void SignupErrorDialogInit();
void SignupErrorDialogClose();
void SignupErrorDialogTerm();

/* ---- IME Dialog (0x81021538..0x81022048) ---- */
struct SignupImeDialogParam {
	paf::ui::Widget *fadeTarget;
	const wchar_t *title;
	TextInputField *field;
	Callback1<const wchar_t *> *callback;
	Callback2<paf::ui::Widget *, Callback0 *> *hintCallback;
	const wchar_t *guideText;
	const wchar_t *caution;
};

int32_t SignupImeDialogOpen(const SignupImeDialogParam *param);
void SignupImeDialogInit();
void SignupImeDialogClose();
void SignupImeDialogTerm();

/* ---- ListSelectButton & ListSelectDialog (0x810227b8..0x81023820) ---- */
struct ListSelectDialogParam {
	paf::ui::Widget *anchorWidget;
	const wchar_t *title;
	int32_t itemCount;
	int32_t selectedIndex;
	Callback2<paf::ui::Widget *, int32_t> *itemBinder;
	Callback1<int32_t> *onSelected;
};

int32_t SignupListSelectOpen(const ListSelectDialogParam *param);
void SignupListSelectInit();
void SignupListSelectClose();
void SignupListSelectTerm();

class SignupListSelectButton {
public:
	SignupListSelectButton();
	virtual ~SignupListSelectButton();

	void Bind(paf::ui::Widget *button, const paf::IDParam &titleId, ListModel *model,
		  Callback1<int32_t> *onSelected);
	void RefreshText();
	void OnButtonPressed(paf::ui::EventListener *listener, int32_t type,
			     paf::ui::Handler *self, paf::ui::Event *e, void *userData);
	void OnBindItem(paf::ui::Widget *item, int32_t index, void *userData);
	void OnDialogResult(int32_t index, void *userData);

	paf::ui::Widget *m_button;
	paf::IDParam m_titleId;
	ListModel *m_model;
	Callback1<int32_t> *m_onSelected;
};
