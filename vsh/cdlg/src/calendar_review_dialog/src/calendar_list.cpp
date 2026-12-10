/*
 * Sony CalendarCore CalendarList container (0x8101f668..0x8101fe76).
 */
#include "calendar_core_types.h"
#include "cal_core_const.h"

CalendarList::CalendarList()
	: m_list()
{
}

CalendarList::~CalendarList()
{
}

int CalendarList::GetCount() const
{
	return (int)m_list.size();
}

CalendarCollection *CalendarList::GetAt(int index) const
{
	if (index < 0 || index >= (int)m_list.size())
		return NULL;
	return m_list.at((size_t)index);
}

void CalendarList::Clear()
{
	for (paf::vector<CalendarCollection *>::iterator it = m_list.begin();
	     it != m_list.end(); ++it) {
		if (*it != NULL)
			delete *it;
	}
	m_list.clear();
}

void CalendarList::Add(CalendarCollection *col)
{
	m_list.push_back(col);
}
