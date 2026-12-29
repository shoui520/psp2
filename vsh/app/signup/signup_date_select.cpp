/*
 * signup_date_select.cpp: NumSpinController, DateSelectButton, SignupDateSelect
 * (0x81034690..0x810355a8).
 */
#include <stddef.h>
#include <stdint.h>
#include <graphics/drawobj/draw_obj.h>
#include <graphics/drawobj/text_obj.h>
#include <graphics/text/text_style.h>
#include <plugin.h>
#include <widget/w_button_base.h>
#include <widget/w_num_spin.h>
#include <widget/w_scene.h>
#include <widget/w_spin_base.h>
#include "signup_env.h"
#include "signup_ui_base.h"

using namespace paf;
using namespace paf::ui;
using namespace paf::graph;

#define RCO_PAGE_DATE		0x3AD8DBD1U
#define RCO_BASE		0x1405DF66U
#define RCO_OK_BUTTON		0xCB4F8CA9U
#define RCO_CANCEL_BUTTON	0x28BE1C5CU
#define RCO_DATE_BASE		0xBD0425DDU
#define RCO_DATE_LEFT		0x80099D52U
#define RCO_DATE_SPACER_1	0x5A83A724U
#define RCO_DATE_CENTER		0xECA4B275U
#define RCO_DATE_SPACER_2	0x81F08705U
#define RCO_DATE_RIGHT		0x97911E76U
#define RCO_DATE_BG		0x209FFCC8U
#define RCO_TITLE		0x3C6DE1B7U

/* ---- NumSpinController (0x81035380..0x810355a8) ---- */

SignupNumSpinController::SignupNumSpinController()
	: m_spin(NULL), m_model(NULL), m_onChanged(NULL)
{
}

SignupNumSpinController::~SignupNumSpinController()
{
	if (m_onChanged != NULL)
		delete m_onChanged;
	if (m_spin != NULL)
		m_spin->DeleteEventListener(SpinBase::CB_VALUE_CHANGED, NULL);
}

void SignupNumSpinController::Bind(Widget *widget, SignupSpinFieldModel *model, Callback1<int32_t> *onChanged)
{
	NumSpin *spin = NULL;
	if (widget != NULL && widget->IsInherit(NumSpin::TypeName()))
		spin = static_cast<NumSpin *>(widget);

	m_spin = spin;
	if (spin == NULL) {
		if (onChanged != NULL)
			delete onChanged;
		return;
	}

	m_model = model;
	m_onChanged = onChanged;
	m_spin->SetRange(m_model->GetMin(), m_model->GetMax());
	m_spin->SetValue(m_model->GetValue());
	ScePafWidget_176F3B21(m_spin, 0);

	for (int32_t i = SpinBase::OBJ_DRUM; i <= SpinBase::OBJ_DRUM_END; ++i) {
		DrawObj *obj = m_spin->GetDrawObj(i);
		if (obj != NULL && obj->IsInherit(TextObj::DrawObjType())) {
			TextObj *textObj = static_cast<TextObj *>(obj);
			textObj->SetStyleAttribute(TextStyleAttribute_Shadow, 0, 0, true);
			textObj->SetStyleAttribute(TextStyleAttribute_Bold, 0, 0, true);
		}
	}

	EventListener *listener = new MemberEventListener<SignupNumSpinController>(
		this, &SignupNumSpinController::OnValueChanged, NULL);
	m_spin->AddEventListener(SpinBase::CB_VALUE_CHANGED, listener, false);
}

void SignupNumSpinController::SyncFromModel()
{
	if (m_spin == NULL || m_model == NULL)
		return;

	int32_t curMin = m_spin->m_min;
	int32_t curMax = m_spin->m_max;
	if (curMin != m_model->GetMin() || curMax != m_model->GetMax())
		m_spin->SetRange(m_model->GetMin(), m_model->GetMax());

	if (m_spin->m_value != m_model->GetValue())
		m_spin->SetValue(m_model->GetValue());
}

void SignupNumSpinController::OnValueChanged(EventListener *listener, int32_t type, Handler *self,
				       Event *e, void *userData)
{
	(void)listener;
	(void)type;
	(void)self;
	(void)userData;
	if (m_onChanged != NULL)
		m_onChanged->Invoke(e->m_data[0]);
}

/* ---- SignupDateSelectDialog (0x810348aa..0x81035380) ---- */

class SignupDateSelectDialog : public PageDialogBase {
public:
	SignupDateSelectDialog() : m_okButton(NULL) {}
	virtual ~SignupDateSelectDialog();

	void Open(const SignupDateSelectParam *param);
	void OnFieldChanged(int32_t value, int32_t fieldIndex);
	void OnOkPressed(EventListener *listener, int32_t type, Handler *self,
			 Event *e, void *userData);
	void OnCancelPressed(EventListener *listener, int32_t type, Handler *self,
			     Event *e, void *userData);

	SignupNumSpinController m_spinYear;
	SignupNumSpinController m_spinMonth;
	SignupNumSpinController m_spinDay;
	SignupBirthDateModel m_model;
	ButtonBase *m_okButton;
};

static SignupDateSelectDialog *s_dateDialog = NULL;
static Callback1<SignupBirthDateModel *> *s_dateCallback = NULL;

SignupDateSelectDialog::~SignupDateSelectDialog()
{
}

void SignupDateSelectDialog::Open(const SignupDateSelectParam *param)
{
	m_pageId = IDParam(RCO_PAGE_DATE);
	m_fadeTarget = param->anchorWidget;
	m_model.CopyFrom(*param->model);

	if (m_model.m_year.m_value < 0)
		m_model.SetYear(m_model.m_year.GetMin());
	if (m_model.m_month.m_value < 0)
		m_model.SetMonth(m_model.m_month.GetMin());
	if (m_model.m_day.m_value < 0)
		m_model.SetDay(m_model.m_day.GetMin());

	Plugin::PageOpenParam openParam;
	openParam.overwrite_draw_priority = 1;
	m_scene = static_cast<Scene *>(SignupPageOpen(m_pageId, &openParam));
	m_panel = m_scene->FindChild(IDParam(RCO_BASE), 0);
	m_okButton = static_cast<ButtonBase *>(m_scene->FindChild(IDParam(RCO_OK_BUTTON), 0));
	Widget *cancelButton = m_scene->FindChild(IDParam(RCO_CANCEL_BUTTON), 0);

	Widget *dateBase = m_scene->FindChild(IDParam(RCO_DATE_BASE), 0);
	Widget *dateLeft = dateBase->FindChild(IDParam(RCO_DATE_LEFT), 0);
	Widget *spacer1 = dateBase->FindChild(IDParam(RCO_DATE_SPACER_1), 0);
	Widget *dateCenter = dateBase->FindChild(IDParam(RCO_DATE_CENTER), 0);
	Widget *spacer2 = dateBase->FindChild(IDParam(RCO_DATE_SPACER_2), 0);
	Widget *dateRight = dateBase->FindChild(IDParam(RCO_DATE_RIGHT), 0);
	Widget *dateBg = m_scene->FindChild(IDParam(RCO_DATE_BG), 0);

	dateBg->m_hit_detect_b_mode = 3;
	dateBg->m_hit_detect_mode = 3;
	dateBase->m_hit_detect_mode = 0;
	dateBase->m_hit_detect_b_mode = 0;
	dateBase->m_not_hit_target = true;

	wstring slash(L"/");
	spacer1->SetString(slash);
	spacer2->SetString(slash);

	Widget *title = m_scene->FindChild(IDParam(RCO_TITLE), 0);
	SignupSetAutoShrinkText(title, param->title, 0.0f);

	Widget *yearWidget = dateLeft;
	Widget *monthWidget = dateCenter;
	Widget *dayWidget = dateRight;
	if (m_model.m_dateFormat == 1) {
		yearWidget = dateRight;
		monthWidget = dateLeft;
		dayWidget = dateCenter;
	} else if (m_model.m_dateFormat == 2) {
		yearWidget = dateRight;
		monthWidget = dateCenter;
		dayWidget = dateLeft;
	}

	m_spinYear.Bind(yearWidget, &m_model.m_year,
			new MemberCallback1<SignupDateSelectDialog, int32_t, int32_t>(
				this, &SignupDateSelectDialog::OnFieldChanged, 0));
	m_spinYear.SyncFromModel();

	m_spinMonth.Bind(monthWidget, &m_model.m_month,
			 new MemberCallback1<SignupDateSelectDialog, int32_t, int32_t>(
				 this, &SignupDateSelectDialog::OnFieldChanged, 1));
	m_spinMonth.SyncFromModel();

	m_spinDay.Bind(dayWidget, &m_model.m_day,
		       new MemberCallback1<SignupDateSelectDialog, int32_t, int32_t>(
			       this, &SignupDateSelectDialog::OnFieldChanged, 2));
	m_spinDay.SyncFromModel();

	m_okButton->AddEventListener(
		ButtonBase::CB_BTN_DECIDE,
		new MemberEventListener<SignupDateSelectDialog>(
			this, &SignupDateSelectDialog::OnOkPressed, NULL),
		false);
	cancelButton->AddEventListener(
		ButtonBase::CB_BTN_DECIDE,
		new MemberEventListener<SignupDateSelectDialog>(
			this, &SignupDateSelectDialog::OnCancelPressed, NULL),
		false);

	dateLeft->SetFocus(NULL);
	if (m_model.m_status == 2)
		m_okButton->Disable(true);
	else
		m_okButton->Enable(true);

	SignupPlayCommonSE(4, 1.0f);
	PrepareAndShow(true);
}

void SignupDateSelectDialog::OnFieldChanged(int32_t value, int32_t fieldIndex)
{
	m_model.SetField(fieldIndex, value);
	m_spinYear.SyncFromModel();
	m_spinMonth.SyncFromModel();
	m_spinDay.SyncFromModel();
	if (m_model.m_status == 2)
		m_okButton->Disable(false);
	else
		m_okButton->Enable(false);
}

static inline void FinishDateSelectDialog(SignupBirthDateModel *result)
{
	SignupDateSelectDialog *dlg = s_dateDialog;
	if (dlg == NULL)
		return;

	if (result == NULL) {
		dlg->m_canceled = true;
		SignupPlayCommonSE(1, 1.0f);
	} else {
		SignupPlayCommonSE(0, 1.0f);
	}

	dlg->Close(true);
	delete s_dateDialog;
	s_dateDialog = NULL;

	Callback1<SignupBirthDateModel *> *cb = s_dateCallback;
	if (cb != NULL) {
		s_dateCallback = NULL;
		cb->Invoke(result);
		delete cb;
	}
}

void SignupDateSelectDialog::OnOkPressed(EventListener *listener, int32_t type, Handler *self,
					 Event *e, void *userData)
{
	(void)listener;
	(void)type;
	(void)self;
	(void)e;
	(void)userData;
	FinishDateSelectDialog(&m_model);
}

void SignupDateSelectDialog::OnCancelPressed(EventListener *listener, int32_t type, Handler *self,
					     Event *e, void *userData)
{
	(void)listener;
	(void)type;
	(void)self;
	(void)e;
	(void)userData;
	FinishDateSelectDialog(NULL);
}

int32_t SignupDateSelectOpen(const SignupDateSelectParam *param)
{
	if (s_dateDialog != NULL) {
		if (param->callback != NULL)
			delete param->callback;
		return SIGNUP_ERROR_BUSY;
	}
	s_dateCallback = param->callback;
	s_dateDialog = new SignupDateSelectDialog();
	s_dateDialog->Open(param);
	return 0;
}

void SignupDateSelectClose()
{
	if (s_dateDialog == NULL)
		return;
	s_dateDialog->Close(false);
	delete s_dateDialog;
	s_dateDialog = NULL;
	if (s_dateCallback != NULL) {
		delete s_dateCallback;
		s_dateCallback = NULL;
	}
}

void SignupDateSelectTerm()
{
	SignupDateSelectClose();
}

/* ---- DateSelectButton (0x81034690..0x81034896) ---- */

DateSelectButton::DateSelectButton()
	: m_button(NULL), m_titleId(0U), m_model(NULL), m_onSelected(NULL)
{
}

DateSelectButton::~DateSelectButton()
{
	if (m_onSelected != NULL)
		delete m_onSelected;
}

void DateSelectButton::Bind(Widget *button, const IDParam &titleId,
			    SignupBirthDateModel *model,
			    Callback1<SignupBirthDateModel *> *onSelected)
{
	m_button = button;
	m_titleId = titleId;
	m_model = model;
	m_onSelected = onSelected;
	m_button->AddEventListener(
		ButtonBase::CB_BTN_DECIDE,
		new MemberEventListener<DateSelectButton>(
			this, &DateSelectButton::OnButtonPressed, NULL),
		false);
}

void DateSelectButton::RefreshText()
{
	if (m_button != NULL && m_model != NULL)
		m_button->SetString(m_model->Format());
}

void DateSelectButton::OnButtonPressed(EventListener *listener, int32_t type, Handler *self,
				       Event *e, void *userData)
{
	(void)listener;
	(void)type;
	(void)self;
	(void)e;
	(void)userData;
	SignupDateSelectParam param;
	param.anchorWidget = m_button;
	param.title = SignupGetString(m_titleId);
	param.model = m_model;
	param.callback = new MemberCallback1<DateSelectButton, SignupBirthDateModel *>(
		this, &DateSelectButton::OnDialogResult, NULL);
	SignupDateSelectOpen(&param);
}

void DateSelectButton::OnDialogResult(SignupBirthDateModel *result, void *userData)
{
	(void)userData;
	if (result != NULL && m_onSelected != NULL)
		m_onSelected->Invoke(result);
}
