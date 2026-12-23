#include "quick_signup_select.h"
#include <graphics/drawobj/text_obj.h>
#include <widget/w_spin_base.h>

using namespace paf::graph;
using namespace paf::ui;

SignupSpinController::SignupSpinController() : m_spin(NULL), m_model(NULL), m_onChanged(NULL)
{
}

SignupSpinController::~SignupSpinController()
{
	if (m_onChanged != NULL)
		delete m_onChanged;
	if (m_spin != NULL)
		m_spin->DeleteEventListener(SpinBase::CB_VALUE_CHANGED, NULL);
}

void SignupSpinController::Bind(Widget *widget, SpinFieldModel *model, Callback1<int32_t> *onChanged,
				bool isYear)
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
	spin->SetRange(model->GetMin(), m_model->GetMax());
	m_spin->SetValue(m_model->GetValue());

	if (isYear) {
		ScePafWidget_176F3B21(m_spin, 0);
		for (int32_t i = SpinBase::OBJ_DRUM; i <= SpinBase::OBJ_DRUM_END; ++i) {
			DrawObj *obj = m_spin->GetDrawObj(i);
			if (obj != NULL && obj->IsInherit(TextObj::DrawObjType())) {
				TextObj *text = static_cast<TextObj *>(obj);
				text->SetStyleAttribute(TextStyleAttribute_Shadow, 0, 0, true);
				text->SetStyleAttribute(TextStyleAttribute_Bold, 0, 0, true);
			}
		}
	} else {
		ScePafWidget_176F3B21(m_spin, 1);
		DrawObj *obj = m_spin->GetDrawObj(1);
		if (obj != NULL && obj->IsInherit(TextObj::DrawObjType())) {
			TextObj *text = static_cast<TextObj *>(obj);
			text->SetStyleAttribute(TextStyleAttribute_Shadow, 0, 0, true);
			text->SetStyleAttribute(TextStyleAttribute_Bold, 0, 0, true);
			text->SetStyleAttribute(TextStyleAttribute_Point, 0, 0, 32.0f);
		}
		m_spin->m_hit_detect_b_mode = 3;
		m_spin->m_hit_detect_mode = 3;
	}

	m_spin->AddEventListener(SpinBase::CB_VALUE_CHANGED,
		new SignupEventListener<SignupSpinController>(this, &SignupSpinController::OnValueChanged, NULL),
		false);
}

void SignupSpinController::SyncFromModel()
{
	if (m_spin == NULL || m_model == NULL)
		return;

	int32_t min = m_spin->m_min;
	int32_t max = m_spin->m_max;
	if (min != m_model->GetMin() || max != m_model->GetMax())
		m_spin->SetRange(m_model->GetMin(), m_model->GetMax());
	if (m_spin->m_value != m_model->GetValue())
		m_spin->SetValue(m_model->GetValue());
}

void SignupSpinController::OnValueChanged(EventListener *, int32_t, Handler *, Event *event, void *)
{
	int32_t value = event->m_data[0];
	if (m_onChanged != NULL)
		m_onChanged->Invoke(value);
}
