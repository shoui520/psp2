/*
 * QuarterTimeSettingImpl (time_setting_view_internal.h).
 */
#include <std/new>
#include <widget/w_item_spin.h>
#include <widget/w_num_spin.h>
#include "time_setting_view_internal.h"

using namespace paf;

static const char *const s_hourName = "spin_hour";
static const char *const s_minuteName = "spin_minute";

/* the spinners in m_spins, and the texts in m_texts */
#define SPIN_INDEX_HOUR		0
#define SPIN_INDEX_MINUTE	1
#define TEXT_INDEX_LEFT		0
#define TEXT_INDEX_RIGHT	1
#define TEXT_INDEX_COLON	2

#define SPIN_WIDTH		206.0f
#define TEXT_HEIGHT		54.0f
#define MARGIN_WIDTH		6.0f
#define COLON_WIDTH		34.0f

#define MINUTES_PER_QUARTER	15
#define QUARTERS_PER_HOUR	4

QuarterTimeSettingImpl::QuarterTimeSettingImpl()
{
	m_minutes.push_back(wstring(L"00"));
	m_minutes.push_back(wstring(L"15"));
	m_minutes.push_back(wstring(L"30"));
	m_minutes.push_back(wstring(L"45"));
}

QuarterTimeSettingImpl::~QuarterTimeSettingImpl()
{
}

void QuarterTimeSettingImpl::InitLayoutParams(const TimeSettingParam &param)
{
}

int32_t QuarterTimeSettingImpl::ValidateParam(TimeSettingParam *param)
{
	int32_t error = TimeSettingImpl::ValidateParam(param);

	if (error != 0)
		return error;
	return 0;
}

void QuarterTimeSettingImpl::CreateSpinWidgets(const TimeSettingParam &param,
					       vector<ui::SpinBase *> *spins, float spinHeight)
{
	ui::NumSpin *hourSpin = new ui::NumSpin(param.parent, NULL);

	spins->push_back(hourSpin);
	hourSpin->SetName(s_hourName);
	hourSpin->Create(0, 23, param.time.hour, true, 0);
	hourSpin->SetSize(math::v4(SPIN_WIDTH, spinHeight, 0.0f, 0.0f));

	ui::ItemSpin *minuteSpin = new ui::ItemSpin(param.parent, NULL);

	spins->push_back(minuteSpin);
	minuteSpin->SetName(s_minuteName);
	minuteSpin->Create(m_minutes, 0, true);
	minuteSpin->SetSize(math::v4(SPIN_WIDTH, spinHeight, 0.0f, 0.0f));
}

void QuarterTimeSettingImpl::CreateMarginTexts(ui::Widget *parent, vector<ui::Text *> *texts)
{
	ui::Text *left = new ui::Text(parent, NULL);

	texts->push_back(left);
	left->SetSize(math::v4(MARGIN_WIDTH, TEXT_HEIGHT, 0.0f, 0.0f));

	ui::Text *right = new ui::Text(parent, NULL);

	texts->push_back(right);
	right->SetSize(math::v4(MARGIN_WIDTH, TEXT_HEIGHT, 0.0f, 0.0f));
}

void QuarterTimeSettingImpl::CreateSeparatorTexts(ui::Widget *parent, vector<ui::Text *> *texts)
{
	CreateMarginTexts(parent, texts);

	ui::Text *colon = new ui::Text(parent, NULL);

	texts->push_back(colon);
	colon->SetString(wstring(L":"));
	colon->SetSize(math::v4(COLON_WIDTH, TEXT_HEIGHT, 0.0f, 0.0f));
}

void QuarterTimeSettingImpl::CollectTimeWidgets(const vector<ui::SpinBase *> &spins,
						const vector<ui::Text *> &texts,
						vector<ui::Widget *> *widgets)
{
	widgets->push_back(spins.at(SPIN_INDEX_HOUR));
	widgets->push_back(texts.at(TEXT_INDEX_COLON));
	widgets->push_back(spins.at(SPIN_INDEX_MINUTE));
}

void QuarterTimeSettingImpl::CollectOrderedWidgets(const vector<ui::SpinBase *> &spins,
						   const vector<ui::Text *> &texts,
						   vector<ui::Widget *> *widgets)
{
	if (widgets == NULL)
		return;
	widgets->push_back(texts.at(TEXT_INDEX_LEFT));
	CollectTimeWidgets(spins, texts, widgets);
	widgets->push_back(texts.at(TEXT_INDEX_RIGHT));
}

void QuarterTimeSettingImpl::ApplyTime(const SettingTime &time)
{
	GetSpin(SPIN_INDEX_HOUR)->SetValue(time.hour);
	GetSpin(SPIN_INDEX_MINUTE)->SetValue(time.minute / MINUTES_PER_QUARTER % QUARTERS_PER_HOUR);
}

int32_t QuarterTimeSettingImpl::ReadTime(SettingTime *time)
{
	time->hour = (int16_t)GetSpin(SPIN_INDEX_HOUR)->m_value;
	time->minute = (int16_t)(GetSpin(SPIN_INDEX_MINUTE)->m_value * MINUTES_PER_QUARTER);
	time->second = 0;
	time->microsecond = 0;
	return 0;
}

void QuarterTimeSettingImpl::OnSpinEvent(int32_t type, ui::Widget *widget, ui::Event *event)
{
	string name = widget->m_name.GetID();

	if (name == s_hourName || name == s_minuteName)
		NotifyChanged();
}
