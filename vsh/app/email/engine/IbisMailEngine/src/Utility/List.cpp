#include "List.h"

IbisList::IbisList(IbisVector *vector) : m_vector(vector)
{
}

IbisList::~IbisList()
{
	if (m_vector) {
		delete m_vector;
		m_vector = NULL;
	}
}

int IbisList::GetCount() const
{
	if (!m_vector)
		return 0;
	return m_vector->GetCount();
}

IbisObject *IbisList::GetAt(int index) const
{
	if (!m_vector)
		return NULL;
	if (index < 0 || index >= m_vector->GetCount())
		return NULL;
	return m_vector->GetAt(index);
}

void IbisList::Add(IbisObject *item)
{
	if (!m_vector)
		return;
	m_vector->Add(item);
}

void IbisList::RemoveAt(int index)
{
	if (!m_vector)
		return;
	if (index < 0 || index >= m_vector->GetCount())
		return;
	m_vector->RemoveRange(index, index + 1);
}
