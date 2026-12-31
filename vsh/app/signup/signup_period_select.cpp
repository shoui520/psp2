/*
 * signup_period_select.cpp: PeriodSelectButton and SignupPeriodSelect
 * (0x810355ac..0x81036118).
 */
#include <stddef.h>
#include <stdint.h>
#include <plugin.h>
#include <widget/w_button_base.h>
#include <widget/w_scene.h>
#include "signup_env.h"
#include "signup_ui_base.h"

using namespace paf;
using namespace paf::ui;

#define RCO_PAGE_PERIOD		0xB3DEBE6AU
#define RCO_BASE		0x1405DF66U
#define RCO_OK_BUTTON		0xCB4F8CA9U
#define RCO_CANCEL_BUTTON	0x28BE1C5CU
#define RCO_PERIOD_BASE		0x5C9BEB23U
#define RCO_MONTH		0x021710FAU
#define RCO_SPACER		0x26C0BA3CU
#define RCO_YEAR		0x4FF0B153U
#define RCO_PERIOD_BG		0xA10904EFU
#define RCO_TITLE		0x3C6DE1B7U

/* ---- SignupPeriodSelectDialog (0x810357c6..0x81036118) ---- */

class SignupPeriodSelectDialog : public PageDialogBase {
public:
	SignupPeriodSelectDialog();
	virtual ~SignupPeriodSelectDialog();

	void Open(const SignupPeriodSelectParam *param);
	void OnFieldChanged(int32_t value, int32_t fieldIndex);
	void OnOkPressed(EventListener *listener, int32_t type, Handler *self,
			 Event *e, void *userData);
	void OnCancelPressed(EventListener *listener, int32_t type, Handler *self,
			     Event *e, void *userData);

	SignupNumSpinController m_spinYear;
	SignupNumSpinController m_spinMonth;
	SignupScrollListEdgeHelper m_edgeHelper;
	CardDateField m_model;
	ButtonBase *m_okButton;
};

static SignupPeriodSelectDialog *s_periodDialog = NULL;
static Callback1<CardDateField *> *s_periodCallback = NULL;

SignupPeriodSelectDialog::SignupPeriodSelectDialog()
	: m_model(0, 0), m_okButton(NULL)
{
}

SignupPeriodSelectDialog::~SignupPeriodSelectDialog()
{
}

void SignupPeriodSelectDialog::Open(const SignupPeriodSelectParam *param)
{
	m_pageId.SetIDHash(RCO_PAGE_PERIOD);
	m_fadeTarget = param->anchorWidget;
	m_model.CopyFrom(*param->model);

	SignupSpinFieldModel *yearField = &m_model.m_year;
	SignupSpinFieldModel *monthField = &m_model.m_month;
	if (m_model.m_year.m_value < 0)
		yearField->SetValue(yearField->GetMin());
	if (m_model.m_month.m_value < 0)
		monthField->SetValue(monthField->GetMin());

	Plugin::PageOpenParam openParam;
	openParam.overwrite_draw_priority = 1;
	m_scene = static_cast<Scene *>(SignupPageOpen(m_pageId, &openParam));
	m_panel = m_scene->FindChild(IDParam(RCO_BASE), 0);
	m_okButton = static_cast<ButtonBase *>(m_scene->FindChild(IDParam(RCO_OK_BUTTON), 0));
	Widget *cancelButton = m_scene->FindChild(IDParam(RCO_CANCEL_BUTTON), 0);

	Widget *periodBase = m_scene->FindChild(IDParam(RCO_PERIOD_BASE), 0);
	Widget *monthWidget = periodBase->FindChild(IDParam(RCO_MONTH), 0);
	Widget *spacer = periodBase->FindChild(IDParam(RCO_SPACER), 0);
	Widget *yearWidget = periodBase->FindChild(IDParam(RCO_YEAR), 0);
	Widget *periodBg = m_scene->FindChild(IDParam(RCO_PERIOD_BG), 0);

	periodBg->m_hit_detect_b_mode = 3;
	periodBg->m_hit_detect_mode = 3;
	periodBase->m_hit_detect_mode = 0;
	periodBase->m_hit_detect_b_mode = 0;
	periodBase->m_clip_children = true;

	spacer->SetString(wstring(L"/"));

	SignupSetAutoShrinkText(m_scene->FindChild(IDParam(RCO_TITLE), 0),
			       param->title, 0.0f);

	m_spinYear.Bind(yearWidget, yearField,
			new MemberCallback1<SignupPeriodSelectDialog, int32_t, int32_t>(
				this, &SignupPeriodSelectDialog::OnFieldChanged, 0));
	m_spinYear.SyncFromModel();

	m_spinMonth.Bind(monthWidget, monthField,
			 new MemberCallback1<SignupPeriodSelectDialog, int32_t, int32_t>(
				 this, &SignupPeriodSelectDialog::OnFieldChanged, 1));
	m_spinMonth.SyncFromModel();

	m_okButton->AddEventListener(
		ButtonBase::CB_BTN_DECIDE,
		new MemberEventListener<SignupPeriodSelectDialog>(
			this, &SignupPeriodSelectDialog::OnOkPressed, NULL),
		false);
	cancelButton->AddEventListener(
		ButtonBase::CB_BTN_DECIDE,
		new MemberEventListener<SignupPeriodSelectDialog>(
			this, &SignupPeriodSelectDialog::OnCancelPressed, NULL),
		false);

	if (m_model.m_year.m_value >= 0 && m_model.m_month.m_value >= 0)
		m_okButton->Enable(true);
	else
		m_okButton->Disable(true);

	SignupPlayCommonSE(4, 1.0f);
	PageDialogBase::PrepareAndShow(true);
}

void SignupPeriodSelectDialog::OnFieldChanged(int32_t value, int32_t fieldIndex)
{
	m_model.SetField(fieldIndex, value);
	m_spinYear.SyncFromModel();
	m_spinMonth.SyncFromModel();
	if (m_model.m_year.m_value < 0 || m_model.m_month.m_value < 0)
		m_okButton->Disable(false);
	else
		m_okButton->Enable(false);
}

static inline void FinishPeriodSelectDialog(CardDateField *result)
{
	SignupPeriodSelectDialog *dlg = s_periodDialog;
	if (dlg == NULL)
		return;

	if (result == NULL) {
		dlg->m_canceled = true;
		SignupPlayCommonSE(1, 1.0f);
	} else {
		SignupPlayCommonSE(0, 1.0f);
	}

	dlg->PageDialogBase::Close(true);
	delete s_periodDialog;
	s_periodDialog = NULL;

	Callback1<CardDateField *> *cb = s_periodCallback;
	if (cb != NULL) {
		s_periodCallback = NULL;
		cb->Invoke(result);
		delete cb;
	}
}

void SignupPeriodSelectDialog::OnOkPressed(EventListener *listener, int32_t type, Handler *self,
					   Event *e, void *userData)
{
	(void)listener;
	(void)type;
	(void)self;
	(void)e;
	(void)userData;
	FinishPeriodSelectDialog(&m_model);
}

void SignupPeriodSelectDialog::OnCancelPressed(EventListener *listener, int32_t type,
					       Handler *self, Event *e, void *userData)
{
	(void)listener;
	(void)type;
	(void)self;
	(void)e;
	(void)userData;
	FinishPeriodSelectDialog(NULL);
}

int32_t SignupPeriodSelectOpen(const SignupPeriodSelectParam *param)
{
	if (s_periodDialog != NULL) {
		if (param->callback != NULL)
			delete param->callback;
		return SIGNUP_ERROR_BUSY;
	}
	s_periodCallback = param->callback;
	s_periodDialog = new SignupPeriodSelectDialog();
	s_periodDialog->Open(param);
	return 0;
}

void SignupPeriodSelectInit()
{
}

void SignupPeriodSelectClose()
{
	if (s_periodDialog == NULL)
		return;
	s_periodDialog->Close(false);
	delete s_periodDialog;
	s_periodDialog = NULL;
	if (s_periodCallback != NULL) {
		delete s_periodCallback;
		s_periodCallback = NULL;
	}
}

void SignupPeriodSelectTerm()
{
	SignupPeriodSelectClose();
}

/* ---- PeriodSelectButton (0x810355ac..0x810357b2) ---- */

PeriodSelectButton::PeriodSelectButton()
	: m_button(NULL), m_titleId(), m_model(NULL), m_onSelected(NULL)
{
}

PeriodSelectButton::~PeriodSelectButton()
{
	if (m_onSelected != NULL)
		delete m_onSelected;
}

void PeriodSelectButton::Bind(Widget *button, const IDParam &titleId,
			      CardDateField *model,
			      Callback1<CardDateField *> *onSelected)
{
	m_button = button;
	m_titleId = titleId;
	m_model = model;
	m_onSelected = onSelected;
	m_button->AddEventListener(
		ButtonBase::CB_BTN_DECIDE,
		new MemberEventListener<PeriodSelectButton>(
			this, &PeriodSelectButton::OnButtonPressed, NULL),
		false);
}

void PeriodSelectButton::RefreshText()
{
	if (m_button != NULL && m_model != NULL)
		m_button->SetString(m_model->Format());
}

void PeriodSelectButton::OnButtonPressed(EventListener *listener, int32_t type, Handler *self,
					 Event *e, void *userData)
{
	(void)listener;
	(void)type;
	(void)self;
	(void)e;
	(void)userData;
	SignupPeriodSelectParam param;
	param.anchorWidget = m_button;
	param.title = SignupGetString(m_titleId);
	param.model = m_model;
	param.callback = new MemberCallback1<PeriodSelectButton, CardDateField *>(
		this, &PeriodSelectButton::OnDialogResult, NULL);
	SignupPeriodSelectOpen(&param);
}

void PeriodSelectButton::OnDialogResult(CardDateField *result, void *userData)
{
	(void)userData;
	if (result != NULL && m_onSelected != NULL)
		m_onSelected->Invoke(result);
}
