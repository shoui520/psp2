/*
 * signup_num_spin.cpp: SignupNumSpinController
 * (0x81035380..0x810355a8).
 */
#include <stddef.h>
#include <stdint.h>
#include <graphics/drawobj/draw_obj.h>
#include <graphics/drawobj/text_obj.h>
#include <graphics/text/text_style.h>
#include <plugin.h>
#include <widget/w_num_spin.h>
#include <widget/w_spin_base.h>
#include "signup_env.h"
#include "signup_ui_base.h"

using namespace paf;
using namespace paf::ui;
using namespace paf::graph;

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
