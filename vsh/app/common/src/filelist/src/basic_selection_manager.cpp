/*
 * Shared DB-backed PAF FileList framework: BasicSelectionManager.
 */
#include "../db_filelist.h"

namespace filelist {

BasicSelectionManager::BasicSelectionManager(
	const dbutil::Allocator<paf::pair<const SceInt64, SceInt32> > &alloc)
	: m_enabled(false),
	  m_selected(alloc)
{
}

BasicSelectionManager::~BasicSelectionManager()
{
}

void BasicSelectionManager::BeginSelect()
{
	m_enabled = true;
}

void BasicSelectionManager::EndSelect()
{
	m_enabled = false;
}

bool BasicSelectionManager::IsSelecting()
{
	return m_enabled;
}

void BasicSelectionManager::Select(SceInt64 id)
{
	if (IsSelecting())
		m_selected[id] = 1;
}

void BasicSelectionManager::Deselect(SceInt64 id)
{
	if (IsSelecting()) {
		SelectionMap::iterator it = m_selected.find(id);
		if (it != m_selected.end())
			m_selected.erase(it);
	}
}

SceInt32 BasicSelectionManager::GetSelectState(SceInt64 id)
{
	if (!IsSelecting())
		return -1;
	SelectionMap::iterator it = m_selected.find(id);
	if (it != m_selected.end())
		return it->second;
	return 0;
}

SceSize BasicSelectionManager::GetSelectedCount()
{
	if (!IsSelecting())
		return 0;
	return m_selected.size();
}

void BasicSelectionManager::Clear()
{
	m_selected.clear();
}

} /* namespace filelist */
