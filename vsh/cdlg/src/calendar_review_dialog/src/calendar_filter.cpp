/*
 * Sony CalendarCore CalendarFilter wrapper (0x8101e69a..0x8101e72c).
 */
#include "calendar_core_types.h"

CalendarFilter::CalendarFilter(bool initDefault)
	: m_mode(0)
	, m_flags(0)
	, m_impl(NULL)
{
	CalendarCollectionFilter *impl = new CalendarCollectionFilter();
	if (impl != NULL && initDefault)
		impl->SelectAll();
	m_impl = impl;
}

CalendarFilter::~CalendarFilter()
{
	if (m_impl != NULL) {
		delete m_impl;
		m_impl = NULL;
	}
}

int CalendarFilter::AddCondition(const int32_t *condition)
{
	if (m_impl != NULL)
		return m_impl->AddCondition(condition);
	return 0;
}

int CalendarFilter::GetColumnCount() const
{
	if (m_impl != NULL)
		return m_impl->GetColumnCount();
	return 0;
}

int CalendarFilter::CopySelectedColumns(CalendarColumnDef *outCols) const
{
	if (m_impl != NULL)
		return m_impl->CopySelectedColumns(outCols);
	return 0;
}
