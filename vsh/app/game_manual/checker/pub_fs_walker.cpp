#include "pub_fs.h"

#define PUB_WALKER_ERROR_ARGUMENT	(-1)
#define PUB_WALKER_ERROR_NOT_DIRECTORY	(-2)
#define PUB_WALKER_ERROR_AT_ROOT	(-5)

CFsWalker::CFsWalker(CFsEntry *entry, bool owns) : m_current(entry), m_levels(NULL), m_owns(owns)
{
}

CFsWalker::~CFsWalker()
{
	while (m_levels != NULL) {
		delete m_current;

		Level *level = m_levels;
		Level *next = level->m_next;
		m_current = level->m_entry;
		m_levels = next;
		delete level;
	}
	if (m_owns) {
		delete m_current;
		m_current = NULL;
	}
}

int CFsWalker::down(bool *moved, bool next, const char *name)
{
	*moved = false;
	if (next && name != NULL)
		return PUB_WALKER_ERROR_ARGUMENT;
	if (m_current == NULL || m_current->isFile())
		return PUB_WALKER_ERROR_NOT_DIRECTORY;

	CDirectory *directory = static_cast<CDirectory *>(m_current);
	CFsEntry *entry;
	if (name != NULL)
		entry = directory->find(name, false);
	else if (!next)
		entry = directory->getFirst();
	else
		entry = directory->getNext();
	if (entry == NULL)
		return 0;

	Level *level = new Level(m_levels, directory);
	m_current = entry;
	m_levels = level;
	*moved = true;
	return 0;
}

int CFsWalker::next(bool *moved)
{
	*moved = false;
	if (m_current == NULL || m_levels == NULL || m_levels->m_entry == NULL)
		return PUB_WALKER_ERROR_AT_ROOT;

	delete m_current;

	Level *level = m_levels;
	Level *next = level->m_next;
	m_current = level->m_entry;
	m_levels = next;
	delete level;
	return down(moved, true, NULL);
}
