#include "quick_signup_select.h"
#include "quick_signup_internal.h"
#include <widget/w_button_base.h>

using namespace paf;
using namespace paf::ui;

struct SignupDateDialogParam {
	SignupDateDialogParam() : anchor(NULL), title(NULL), model(NULL), callback(NULL) {}

	Widget *anchor;
	const wchar_t *title;
	SignupBirthDate *model;
	Callback1<SignupBirthDate *> *callback;
};

class SignupDateDialog : public QuickSignupDialog {
public:
	SignupDateDialog() : m_okButton(NULL) {}
	virtual ~SignupDateDialog();
	void Open(const SignupDateDialogParam &param);
	void OnFieldChanged(int32_t value, int32_t field);
	void OnOkPressed(EventListener *, int32_t, Handler *, Event *, void *);
	void OnCancelPressed(EventListener *, int32_t, Handler *, Event *, void *);

	SignupSpinController m_yearSpin;
	SignupSpinController m_monthSpin;
	SignupSpinController m_daySpin;
	SignupScrollListEdge m_edgeBinder;
	SignupBirthDate m_date;
	ButtonBase *m_okButton;
};

static SignupDateDialog *s_dateDialog;
static Callback1<SignupBirthDate *> *s_dateDialogCallback;

static int32_t ShowDateDialog(const SignupDateDialogParam &param);

SignupDateButton::SignupDateButton() : m_button(NULL), m_model(NULL), m_onSelected(NULL)
{
}

SignupDateButton::~SignupDateButton()
{
	if (m_onSelected != NULL)
		delete m_onSelected;
}

void SignupDateButton::Bind(Widget *button, const IDParam &title, SignupBirthDate *model,
			    Callback1<SignupBirthDate *> *onSelected)
{
	m_button = button;
	m_titleId = title;
	m_model = model;
	m_onSelected = onSelected;
	m_button->AddEventListener(ButtonBase::CB_BTN_DECIDE,
		new SignupEventListener<SignupDateButton>(this, &SignupDateButton::OnPressed, NULL), false);
}

void SignupDateButton::RefreshText()
{
	if (m_button != NULL && m_model != NULL)
		m_button->SetString(m_model->FormatDisplayString());
}

void SignupDateButton::OnPressed(EventListener *, int32_t, Handler *, Event *, void *)
{
	SignupDateDialogParam param;
	param.anchor = m_button;
	param.title = QuickSignupGetString(m_titleId);
	param.model = m_model;
	param.callback = new MemberCallback1<SignupDateButton, SignupBirthDate *>(
		this, &SignupDateButton::OnDialogResult);
	ShowDateDialog(param);
}

void SignupDateButton::OnDialogResult(SignupBirthDate *date, void *)
{
	if (date != NULL && m_onSelected != NULL)
		m_onSelected->Invoke(date);
}

void SignupDateDialog::Open(const SignupDateDialogParam &param)
{
	m_parentScene = param.anchor->m_scene;
	m_pageId.SetIDHash(RCO_PAGE_DOB_DIALOG);
	m_date.CopyFrom(*param.model);
	if (m_date.m_year.m_value < 0)
		m_date.SetYear(m_date.Year().GetMin());
	if (m_date.m_month.m_value < 0)
		m_date.SetMonth(m_date.Month().GetMin());
	if (m_date.m_day.m_value < 0)
		m_date.SetDay(m_date.Day().GetMin());

	Plugin::PageOpenParam openParam;
	openParam.overwrite_draw_priority = 1;
	m_scene = QuickSignupPageOpenWithParam(m_pageId, openParam);
	m_panel = m_scene->FindChild(IDParam(RCO_DIALOG_PANEL), 0);
	m_okButton = static_cast<ButtonBase *>(m_scene->FindChild(IDParam(RCO_BTN_OK), 0));
	Widget *cancelButton = m_scene->FindChild(IDParam(RCO_BTN_CANCEL), 0);
	Widget *spinBox = m_scene->FindChild(IDParam(RCO_DOB_SPIN_BOX), 0);
	Widget *leftSpin = spinBox->FindChild(IDParam(RCO_DOB_SPIN_1), 0);
	Widget *leftSlash = spinBox->FindChild(IDParam(RCO_DOB_SLASH_1), 0);
	Widget *centerSpin = spinBox->FindChild(IDParam(RCO_DOB_SPIN_2), 0);
	Widget *rightSlash = spinBox->FindChild(IDParam(RCO_DOB_SLASH_2), 0);
	Widget *rightSpin = spinBox->FindChild(IDParam(RCO_DOB_SPIN_3), 0);
	Widget *background = m_scene->FindChild(IDParam(0x209FFCC8U), 0);

	background->m_hit_detect_b_mode = 3;
	background->m_hit_detect_mode = 3;
	spinBox->m_hit_detect_mode = 0;
	spinBox->m_hit_detect_b_mode = 0;
	spinBox->m_clip_children = true;
	leftSlash->SetString(wstring(L"/"));
	rightSlash->SetString(wstring(L"/"));
	SigninExtSetAutoShrinkText(m_scene->FindChild(IDParam(RCO_DIALOG_TITLE), 0), param.title);

	Widget *yearSpin;
	Widget *monthSpin;
	Widget *daySpin;
	switch (m_date.m_dateFormat) {
	default:
		yearSpin = leftSpin;
		monthSpin = centerSpin;
		daySpin = rightSpin;
		break;
	case 1:
		yearSpin = rightSpin;
		monthSpin = leftSpin;
		daySpin = centerSpin;
		break;
	case 2:
		yearSpin = rightSpin;
		monthSpin = centerSpin;
		daySpin = leftSpin;
		break;
	}

	m_yearSpin.Bind(yearSpin, &m_date.m_year,
		new MemberCallback1<SignupDateDialog, int32_t, int32_t>(
			this, &SignupDateDialog::OnFieldChanged, 0), true);
	m_yearSpin.SyncFromModel();
	m_monthSpin.Bind(monthSpin, &m_date.m_month,
		new MemberCallback1<SignupDateDialog, int32_t, int32_t>(
			this, &SignupDateDialog::OnFieldChanged, 1), false);
	m_monthSpin.SyncFromModel();
	m_daySpin.Bind(daySpin, &m_date.m_day,
		new MemberCallback1<SignupDateDialog, int32_t, int32_t>(
			this, &SignupDateDialog::OnFieldChanged, 2), false);
	m_daySpin.SyncFromModel();

	m_okButton->AddEventListener(ButtonBase::CB_BTN_DECIDE,
		new SignupEventListener<SignupDateDialog>(this, &SignupDateDialog::OnOkPressed, NULL), false);
	cancelButton->AddEventListener(ButtonBase::CB_BTN_DECIDE,
		new SignupEventListener<SignupDateDialog>(this, &SignupDateDialog::OnCancelPressed, NULL), false);
	yearSpin->SetFocus(NULL);
	if (m_date.IsComplete())
		m_okButton->Enable(false);
	else
		m_okButton->Disable(false);

	SigninExtPlayCommonSE(4);
	QuickSignupDialog::PrepareAndShow(true);
}

static int32_t ShowDateDialog(const SignupDateDialogParam &param)
{
	if (s_dateDialog != NULL) {
		if (param.callback != NULL)
			delete param.callback;
		return SIGNIN_EXT_ERROR_BUSY;
	}
	s_dateDialogCallback = param.callback;
	s_dateDialog = new SignupDateDialog();
	s_dateDialog->Open(param);
	return 0;
}

SignupDateDialog::~SignupDateDialog()
{
}

void SignupDateDialog::OnFieldChanged(int32_t value, int32_t field)
{
	m_date.SetField(field, value);
	m_yearSpin.SyncFromModel();
	m_monthSpin.SyncFromModel();
	m_daySpin.SyncFromModel();
	if (m_date.IsComplete())
		m_okButton->Enable(false);
	else
		m_okButton->Disable(false);
}

static inline void CompleteDateDialog(SignupBirthDate *date)
{
	SignupDateDialog *dialog = s_dateDialog;
	if (dialog == NULL)
		return;

	if (date == NULL)
		SigninExtPlayCommonSE(1);
	else
		SigninExtPlayCommonSE(0);
	dialog->QuickSignupDialog::Close(true);
	delete s_dateDialog;
	s_dateDialog = NULL;
	if (s_dateDialogCallback != NULL) {
		Callback1<SignupBirthDate *> *callback = s_dateDialogCallback;
		s_dateDialogCallback = NULL;
		callback->Invoke(date);
		delete callback;
	}
}

void SignupDateDialog::OnOkPressed(EventListener *, int32_t, Handler *, Event *, void *)
{
	CompleteDateDialog(&m_date);
}

void SignupDateDialog::OnCancelPressed(EventListener *, int32_t, Handler *, Event *, void *)
{
	CompleteDateDialog(NULL);
}
