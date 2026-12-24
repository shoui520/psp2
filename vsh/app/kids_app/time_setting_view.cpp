/*
 * TimeSettingView (time_setting_view.h), and the part its layouts share.
 */
#include <std/new>
#include <graphics/drawobj/text_obj.h>
#include "time_setting_view_internal.h"

using namespace paf;
using common::SharedPtr;

#define HOURS_PER_DAY		24
#define MINUTES_PER_HOUR	60

#define TEXT_FONT_SIZE		30.0f

static const math::v4 s_textColor(1.0f, 1.0f, 1.0f, 1.0f);
static const math::v4 s_darkShadowColor(0.15f, 0.2f, 0.5f, 0.5f);

TimeSettingParam::TimeSettingParam()
	: height(TIME_SETTING_HEIGHT_NORMAL), shadow(TIME_SETTING_SHADOW_DEFAULT), plugin(NULL),
	  parent(NULL)
{
}

TimeSettingView::TimeSettingView()
{
}

TimeSettingView::~TimeSettingView()
{
}

int32_t TimeSettingView::Build(const TimeSettingParam &param)
{
	m_impl = SharedPtr<TimeSettingImpl>(new QuarterTimeSettingImpl());
	if (m_impl.get() != NULL)
		return m_impl->Build(param);
	return TIME_SETTING_ERROR_INVALID_PARAM;
}

int32_t TimeSettingView::Cancel()
{
	if (m_impl.get() == NULL)
		return 0;
	m_impl->Cancel();
	m_impl.reset();
	return 0;
}

int32_t TimeSettingView::SetTime(const SettingTime &time)
{
	if (m_impl.get() != NULL)
		return m_impl->SetTime(time);
	return TIME_SETTING_ERROR_NOT_BUILT;
}

int32_t TimeSettingView::GetTime(SettingTime *time)
{
	if (m_impl.get() != NULL)
		return m_impl->GetTime(time);
	return TIME_SETTING_ERROR_NOT_BUILT;
}

TimeSettingImpl::TimeSettingImpl() : m_callback(NULL), m_userdata(NULL), m_plugin(NULL)
{
}

TimeSettingImpl::~TimeSettingImpl()
{
}

float TimeSettingImpl::CalcTotalWidth()
{
	float width = 0.0f;

	for (vector<ui::SpinBase *>::iterator it = m_spins.begin(); it != m_spins.end(); ++it)
		width += (*it)->GetSize(ui::Widget::GET_CURRENT)->extract_x();
	for (vector<ui::Text *>::iterator it = m_texts.begin(); it != m_texts.end(); ++it)
		width += (*it)->GetSize(ui::Widget::GET_CURRENT)->extract_x();
	return width;
}

void TimeSettingImpl::LayoutWidgets()
{
	vector<ui::Widget *> widgets;

	CollectOrderedWidgets(m_spins, m_texts, &widgets);

	float x = CalcTotalWidth() * -0.5f;

	for (vector<ui::Widget *>::iterator it = widgets.begin(); it != widgets.end(); ++it) {
		ui::Widget *widget = *it;
		math::v4 pos = widget->GetPos(ui::Widget::GET_CURRENT, NULL,
					      math::v4(0.0f, 0.0f, 0.0f, 0.0f));

		pos.set_x(pos.extract_x() + x);
		widget->SetPos(pos);
		x += widget->GetSize(ui::Widget::GET_CURRENT)->extract_x();
	}
	for (vector<ui::Widget *>::iterator it = widgets.begin(); it != widgets.end(); ++it) {
		ui::Widget *widget = *it;

		if (widget->IsInherit(ui::SpinBase::TypeName())) {
			widget->SetFocus(NULL);
			break;
		}
	}
}

void TimeSettingImpl::SetupTexts(const TimeSettingParam &param)
{
	for (vector<ui::Text *>::iterator it = m_texts.begin(); it != m_texts.end(); ++it) {
		ui::Text *text = *it;

		text->SetAlign(ui::Widget::ALIGN_LEFT, 0, 0, NULL);
		text->SetLayoutAttribute((graph::TextLayoutAttribute)0, (int32_t)1);
		scePafWidgetSetFontSize(text, TEXT_FONT_SIZE, graph::TextStyleAttribute_Point, 0, 0);
		text->SetStyleAttribute((graph::TextStyleAttribute)7, 0u, 0u, true);
		text->SetStyleAttribute((graph::TextStyleAttribute)12, 0u, 0u, true);
		text->SetAdjustY(2);
		if (param.shadow == TIME_SETTING_SHADOW_DARK)
			text->SetStyleAttribute((graph::TextStyleAttribute)3, 0u, 0u,
						s_darkShadowColor);
	}
}

void TimeSettingImpl::SetupSpins(const TimeSettingParam &param)
{
	for (vector<ui::SpinBase *>::iterator it = m_spins.begin(); it != m_spins.end(); ++it) {
		ui::SpinBase *spin = *it;

		spin->SetAlign(ui::Widget::ALIGN_LEFT, 0, 0, NULL);
		ScePafWidget_176F3B21(spin, 0);
		spin->AddEventCallback(ui::SpinBase::CB_VALUE_CHANGED, SpinEventHandler, this);
		for (int32_t i = ui::SpinBase::OBJ_DRUM; i <= ui::SpinBase::OBJ_DRUM_END; ++i) {
			graph::TextObj *text = static_cast<graph::TextObj *>(spin->GetDrawObj(i));

			text->SetStyleAttribute((graph::TextStyleAttribute)12, 0, 0, true);
			text->SetStyleAttribute((graph::TextStyleAttribute)7, 0, 0, true);
			text->SetStyleAttribute((graph::TextStyleAttribute)2, 0, 0, s_textColor);
			if (param.shadow == TIME_SETTING_SHADOW_DARK)
				text->SetStyleAttribute((graph::TextStyleAttribute)3, 0, 0,
							s_darkShadowColor);
		}
		m_spinBg->DecorateSpin(spin);
	}
}

void TimeSettingImpl::CreateSpinBg(const TimeSettingParam &param)
{
	switch (param.height) {
	case TIME_SETTING_HEIGHT_NORMAL:
		m_spinBg = SharedPtr<SpinBgDecorator>(new SpinBgDecorator(param.plugin, kSpinBgNormal));
		break;
	case TIME_SETTING_HEIGHT_LOW:
		m_spinBg = SharedPtr<SpinBgDecorator>(new SpinBgDecorator(param.plugin, kSpinBgLow));
		break;
	default:
		break;
	}
}

int32_t TimeSettingImpl::Build(const TimeSettingParam &param)
{
	InitLayoutParams(param);
	CreateSpinBg(param);

	TimeSettingParam checked = param;
	int32_t error = ValidateParam(&checked);

	if (error != 0)
		return error;
	m_plugin = checked.plugin;
	CreateSpinWidgets(checked, &m_spins, m_spinBg->GetSpinHeight());
	SetupSpins(checked);
	CreateSeparatorTexts(checked.parent, &m_texts);
	SetupTexts(checked);
	m_spinBg->BuildBackground(checked.parent, CalcTotalWidth());
	LayoutWidgets();
	return 0;
}

int32_t TimeSettingImpl::Cancel()
{
	m_spins.clear();
	m_texts.clear();
	m_spinBg.reset();
	return 0;
}

static inline bool IsValidTime(const SettingTime &time)
{
	return time.hour >= 0 && time.hour < HOURS_PER_DAY && time.minute >= 0 &&
		time.minute < MINUTES_PER_HOUR;
}

int32_t TimeSettingImpl::SetTime(const SettingTime &time)
{
	SettingTime checked = time;

	if (!IsValidTime(checked))
		return TIME_SETTING_ERROR_INVALID_PARAM;
	ApplyTime(checked);
	return 0;
}

int32_t TimeSettingImpl::GetTime(SettingTime *time)
{
	if (time == NULL)
		return TIME_SETTING_ERROR_INVALID_PARAM;
	ReadTime(time);
	return 0;
}

int32_t TimeSettingImpl::ValidateParam(TimeSettingParam *param)
{
	if (param->parent == NULL)
		return TIME_SETTING_ERROR_INVALID_PARAM;
	if (!IsValidTime(param->time))
		return TIME_SETTING_ERROR_INVALID_PARAM;
	return 0;
}

ui::SpinBase *TimeSettingImpl::GetSpin(uint32_t index)
{
	if (index >= m_spins.size())
		return NULL;
	if (m_spins.at(index) != NULL && m_spins.at(index)->IsInherit(ui::SpinBase::TypeName()))
		return m_spins.at(index);
	return NULL;
}

void TimeSettingImpl::NotifyChanged()
{
	if (m_callback != NULL)
		m_callback(m_userdata);
}

void TimeSettingImpl::SpinEventHandler(int32_t type, ui::Handler *widget, ui::Event *event,
				       void *userdata)
{
	TimeSettingImpl *self = static_cast<TimeSettingImpl *>(userdata);

	if (self != NULL)
		self->OnSpinEvent(type, static_cast<ui::Widget *>(widget), event);
}
