/*
 * Sony CalendarCore CalendarFilterBase & CalendarCollectionFilter
 * (0x81022b62..0x81022dd2).
 */
#include "calendar_core_types.h"

namespace {

static const paf::string kFilterEmptyStr("");

} /* namespace */

/* 0x81022b62 */
__attribute__((noinline)) CalendarFilterBase::CalendarFilterBase()
	: m_selectedIds()
{
}

/* 0x81022b78 / 0x81022baa / 0x81022be0 */
__attribute__((noinline)) CalendarFilterBase::~CalendarFilterBase()
{
}

/* 0x81022c12 */
int CalendarFilterBase::AddCondition(const int32_t *condition)
{
	int added = 1;
	size_t count = m_selectedIds.size();
	CalendarColumnId target = static_cast<CalendarColumnId>(*condition);
	for (size_t i = 0; i < count; ++i) {
		if (target == m_selectedIds.at(i))
			added = 0;
	}
	if (added != 0)
		m_selectedIds.push_back(target);
	return added;
}

/* 0x810e8570 */
int CalendarFilterBase::GetColumnCount() const
{
	return (int)m_selectedIds.size();
}

/* 0x81022c8c */
int CalendarFilterBase::CopySelectedColumns(CalendarColumnDef *outCols) const
{
	int copied = 0;
	size_t count = m_selectedIds.size();
	for (size_t i = 0; i < count; ++i) {
		int32_t targetId = static_cast<int32_t>(m_selectedIds.at(i));
		const CalendarColumnDef *all = GetAllColumns();
		unsigned int allCount = GetAllColumnCount();
		for (unsigned int j = 0; j < allCount; ++j) {
			if (targetId == all[j].colId) {
				outCols->colId = all[j].colId;
				outCols->tableId = all[j].tableId;
				outCols->colName = all[j].colName;
				outCols->selected = all[j].selected;
				outCols->aliasCode = all[j].aliasCode;
				++copied;
				++outCols;
			}
		}
	}
	return copied != 0 ? 1 : 0;
}

/* 0x81022d30 */
void CalendarFilterBase::SelectAll()
{
	const CalendarColumnDef *all = GetAllColumns();
	unsigned int allCount = GetAllColumnCount();
	for (unsigned int i = 0; i < allCount; ++i)
		AddCondition(&all[i].colId);
}

/* 0x810e85b0 */
unsigned int CalendarCollectionFilter::GetAllColumnCount() const
{
	return 19u;
}

/* 0x810e85b4 */
const CalendarColumnDef *CalendarCollectionFilter::GetAllColumns() const
{
	return kCalendarCollectionColumns;
}
