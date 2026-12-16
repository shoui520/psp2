/*
 * initialsetup_plugin/datetime_setting_view.cpp: date/time spinner view facade and
 * DateTimeSettingImpl base (0x8103c154..0x8103d1d4).
 */
#include "datetime_setting_view_internal.h"

static const paf::math::v4 s_darkTextColor(0.15f, 0.2f, 0.5f, 0.5f);

/* --- DateTimeSettingParam --- */

DateTimeSettingParam::DateTimeSettingParam()
	: mode(0),
	  flags(0),
	  showSeconds(0),
	  dateFormat(0),
	  timeFormat(0),
	  minYear(0),
	  maxYear(0),
	  plugin(NULL),
	  parentPlane(NULL)
{
	dateTime.year = 0;
	dateTime.month = 1;
	dateTime.day = 1;
	dateTime.hour = 0;
	dateTime.minute = 0;
	dateTime.second = 0;
	dateTime.microsecond = 0;
}

/* --- DateTimeSettingView --- */

DateTimeSettingView::DateTimeSettingView()
{
}

DateTimeSettingView::~DateTimeSettingView()
{
}

int32_t DateTimeSettingView::Build(const DateTimeSettingParam &param)
{
	switch (param.mode) {
	case 0:
		m_impl = paf::common::SharedPtr<DateTimeSettingImpl>(new DateTimeFullImpl());
		break;
	case 1:
		m_impl = paf::common::SharedPtr<DateTimeSettingImpl>(new DateSettingImpl());
		break;
	case 2:
		m_impl = paf::common::SharedPtr<DateTimeSettingImpl>(new YearMonthSettingImpl());
		break;
	default:
		break;
	}
	if (m_impl.get() != NULL)
		return m_impl->Build(param);
	return -2;
}

int32_t DateTimeSettingView::Cancel()
{
	if (m_impl.get() == NULL)
		return 0;
	m_impl->Cancel();
	m_impl.reset();
	return 0;
}

void DateTimeSettingView::SetChangeCallback(ChangeCallback callback, void *userdata)
{
	if (m_impl.get() != NULL)
		m_impl->SetChangeCallback(callback, userdata);
}

void DateTimeSettingView::Focus()
{
	if (m_impl.get() != NULL)
		m_impl->Focus();
}

int32_t DateTimeSettingView::SetDateTime(const SceDateTime &dt)
{
	if (m_impl.get() != NULL)
		return m_impl->SetDateTime(dt);
	return -3;
}

int32_t DateTimeSettingView::GetSelectedDateTime(SceDateTime *out)
{
	if (m_impl.get() != NULL)
		return m_impl->GetSelectedDateTime(out);
	return -3;
}

bool DateTimeSettingView::IsBusy()
{
	if (m_impl.get() != NULL)
		return m_impl->IsBusy();
	return false;
}

/* --- DateTimeSettingImpl --- */

DateTimeSettingImpl::~DateTimeSettingImpl()
{
}

float DateTimeSettingImpl::CalcTotalWidth()
{
	float total = 0.0f;
	for (paf::vector<paf::ui::SpinBase *>::iterator it = m_spins.begin();
	     it != m_spins.end(); ++it)
		total += (*it)->GetSize(paf::ui::Widget::GET_CURRENT)->extract_x();
	for (paf::vector<paf::ui::Text *>::iterator it = m_texts.begin();
	     it != m_texts.end(); ++it)
		total += (*it)->GetSize(paf::ui::Widget::GET_CURRENT)->extract_x();
	return total;
}

void DateTimeSettingImpl::LayoutWidgets()
{
	paf::vector<paf::ui::Widget *> widgets;
	CollectOrderedWidgets(m_spins, m_texts, &widgets);

	float x = CalcTotalWidth() * -0.5f;
	for (paf::vector<paf::ui::Widget *>::iterator it = widgets.begin();
	     it != widgets.end(); ++it) {
		paf::ui::Widget *w = *it;
		paf::math::v4 pos = w->GetPos(paf::ui::Widget::GET_CURRENT, NULL,
					      paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f));
		pos.set_x(pos.extract_x() + x);
		w->SetPos(pos);
		x += w->GetSize(paf::ui::Widget::GET_CURRENT)->extract_x();
	}

	for (paf::vector<paf::ui::Widget *>::iterator it = widgets.begin();
	     it != widgets.end(); ++it) {
		paf::ui::Widget *w = *it;
		if (w->IsInherit(paf::ui::SpinBase::TypeName())) {
			w->SetFocus(NULL);
			break;
		}
	}
}

void DateTimeSettingImpl::SetupTexts(const DateTimeSettingParam &param)
{
	for (paf::vector<paf::ui::Text *>::iterator it = m_texts.begin();
	     it != m_texts.end(); ++it) {
		paf::ui::Text *text = *it;
		text->SetAlign(paf::ui::Widget::ALIGN_LEFT, 0, 0, NULL);
		text->SetLayoutAttribute((paf::graph::TextLayoutAttribute)0, (int32_t)1);
		scePafWidgetSetFontSize(text, 30.0f, (paf::graph::TextStyleAttribute)1, 0, 0);
		text->SetStyleAttribute((paf::graph::TextStyleAttribute)12, 0u, 0u, true);
		text->SetAdjustY(2);
		if (param.showSeconds == 1)
			text->SetStyleAttribute((paf::graph::TextStyleAttribute)3, 0u, 0u,
						s_darkTextColor);
	}
}

void DateTimeSettingImpl::SetupSpins(const DateTimeSettingParam &param)
{
	for (paf::vector<paf::ui::SpinBase *>::iterator it = m_spins.begin();
	     it != m_spins.end(); ++it) {
		paf::ui::SpinBase *spin = *it;
		spin->SetAlign(paf::ui::Widget::ALIGN_LEFT, 0, 0, NULL);
		ScePafWidget_176F3B21(spin, 0);
		spin->AddEventCallback(paf::ui::SpinBase::CB_VALUE_CHANGED, SpinEventHandler,
				       this);
		for (int32_t i = paf::ui::SpinBase::OBJ_DRUM;
		     i <= paf::ui::SpinBase::OBJ_DRUM_END; ++i) {
			paf::graph::TextObj *obj =
				static_cast<paf::graph::TextObj *>(spin->GetDrawObj(i));
			obj->SetStyleAttribute((paf::graph::TextStyleAttribute)12, 0, 0, true);
			obj->SetStyleAttribute((paf::graph::TextStyleAttribute)7, 0, 0, true);
			if (param.showSeconds == 1)
				obj->SetStyleAttribute((paf::graph::TextStyleAttribute)3, 0, 0,
						       s_darkTextColor);
		}
		m_spinBg->DecorateSpin(spin);
	}
}

void DateTimeSettingImpl::CreateSpinBg(const DateTimeSettingParam &param)
{
	switch (param.flags) {
	case 0:
		m_spinBg = paf::common::SharedPtr<SpinBgDecorator>(
			new SpinBgDecorator(param.plugin, kSpinBgNormal));
		break;
	case 1:
		m_spinBg = paf::common::SharedPtr<SpinBgDecorator>(
			new SpinBgDecorator(param.plugin, kSpinBgLow));
		break;
	default:
		break;
	}
}

int32_t DateTimeSettingImpl::Build(const DateTimeSettingParam &param)
{
	InitLayoutParams(param);
	CreateSpinBg(param);

	DateTimeSettingParam localParam = param;
	int32_t ret = ValidateParam(&localParam);
	if (ret != 0)
		return ret;

	m_plugin = localParam.plugin;
	float spinHeight = m_spinBg->GetSpinHeight();
	CreateSpinWidgets(localParam, &m_spins, spinHeight);
	SetupSpins(localParam);
	CreateSeparatorTexts(localParam.parentPlane, &m_texts);
	SetupTexts(localParam);
	m_spinBg->BuildBackground(localParam.parentPlane, CalcTotalWidth());
	LayoutWidgets();
	return 0;
}

int32_t DateTimeSettingImpl::Cancel()
{
	m_spins.clear();
	m_texts.clear();
	m_spinBg.reset();
	return 0;
}

bool DateTimeSettingImpl::IsBusy()
{
	for (paf::vector<paf::ui::SpinBase *>::iterator it = m_spins.begin();
	     it != m_spins.end(); ++it) {
		if ((*it)->m_state == paf::ui::SpinBase::STATE_TURNING)
			return true;
	}
	return false;
}

void DateTimeSettingImpl::SetChangeCallback(DateTimeSettingView::ChangeCallback callback,
					    void *userdata)
{
	m_callback = callback;
	m_userdata = userdata;
}

void DateTimeSettingImpl::Focus()
{
	paf::vector<paf::ui::Widget *> widgets;
	CollectOrderedWidgets(m_spins, m_texts, &widgets);
	for (paf::vector<paf::ui::Widget *>::iterator it = widgets.begin();
	     it != widgets.end(); ++it) {
		paf::ui::Widget *w = *it;
		if (w->IsInherit(paf::ui::SpinBase::TypeName())) {
			w->SetFocus(NULL);
			break;
		}
	}
}

int32_t DateTimeSettingImpl::DaysInMonth(int16_t year, int16_t month)
{
	if (month == 2) {
		if (year % 400 == 0)
			return 29;
		if (year % 100 == 0)
			return 28;
		if (year % 4 == 0)
			return 29;
		return 28;
	}
	if (month == 4 || month == 6 || month == 9 || month == 11)
		return 30;
	return 31;
}

int32_t DateTimeSettingImpl::ValidateDateTime(const SceDateTime *dt)
{
	if ((int16_t)dt->month < 1 || (int16_t)dt->month > 12)
		return -2;
	if ((int16_t)dt->day < 1)
		return -2;
	if ((int16_t)dt->day > DaysInMonth((int16_t)dt->year, (int16_t)dt->month))
		return -2;
	if ((int16_t)dt->hour < 0 || (int16_t)dt->hour > 23)
		return -2;
	if ((int16_t)dt->minute < 0 || (int16_t)dt->minute > 59)
		return -2;
	return 0;
}

int32_t DateTimeSettingImpl::SetDateTime(const SceDateTime &dt)
{
	SceDateTime local = dt;
	int32_t ret = ValidateDateTime(&local);
	if (ret == 0) {
		ApplyDate(local);
		ApplyTime(local);
		return 0;
	}
	return ret;
}

int32_t DateTimeSettingImpl::GetSelectedDateTime(SceDateTime *out)
{
	if (out == NULL)
		return -2;
	ReadDate(out);
	ReadTime(out);
	return 0;
}

int32_t DateTimeSettingImpl::ValidateParam(DateTimeSettingParam *param)
{
	if (param->parentPlane == NULL)
		return -2;
	int32_t ret = ValidateDateTime(&param->dateTime);
	if (ret != 0)
		return ret;
	if (param->dateFormat < 0 || param->dateFormat > 2)
		return -2;
	if (param->timeFormat < 0 || param->timeFormat > 2)
		return -2;
	if (param->minYear < 0 || param->maxYear < 0 || param->minYear > param->maxYear)
		return -2;
	return 0;
}

paf::ui::SpinBase *DateTimeSettingImpl::GetSpin(uint32_t index)
{
	if (index >= m_spins.size())
		return NULL;
	if (m_spins[index] != NULL &&
	    m_spins.at(index)->IsInherit(paf::ui::SpinBase::TypeName()))
		return m_spins.at(index);
	return NULL;
}

void DateTimeSettingImpl::NotifyChanged()
{
	if (m_callback != NULL)
		m_callback(m_userdata);
}

void DateTimeSettingImpl::SpinEventHandler(int32_t eventId, paf::ui::Handler *widget,
					   paf::ui::Event *event, void *userdata)
{
	DateTimeSettingImpl *self = static_cast<DateTimeSettingImpl *>(userdata);
	if (self != NULL)
		self->OnSpinEvent(eventId, static_cast<paf::ui::Widget *>(widget),
				  reinterpret_cast<int32_t>(event));
}
