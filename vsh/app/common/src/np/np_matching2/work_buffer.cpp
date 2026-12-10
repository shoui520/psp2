/*
 * SceNpMatching2: a work buffer, the caller's own or allocated through the allocator it was
 * given, lent to one user at a time.
 */

#include "np_matching2_internal.h"

WorkBuffer::WorkBuffer(void)
{
	m_allocFunc = NULL;
	m_freeFunc = NULL;
	m_external = NULL;
	m_allocated = NULL;
	m_buffer = NULL;
	m_size = 0;
	m_maxUse = 1;
	m_useCount = 0;
}

int WorkBuffer::init(void *buffer, SceSize size)
{
	if (m_useCount != 0)
		return WORK_BUFFER_BUSY;
	m_buffer = NULL;
	m_external = NULL;
	if (m_allocated != NULL) {
		m_freeFunc(m_allocated);
		m_allocated = NULL;
	}
	if (buffer != NULL) {
		m_external = buffer;
		m_buffer = buffer;
	} else if (size != 0) {
		if (m_allocFunc == NULL || m_freeFunc == NULL)
			return WORK_BUFFER_INVALID_STATE;
		m_allocated = m_allocFunc(size);
		if (m_allocated == NULL)
			return WORK_BUFFER_NO_MEMORY;
		m_buffer = m_allocated;
	}
	m_size = size;
	return WORK_BUFFER_OK;
}

int WorkBuffer::acquire(void **buffer)
{
	int useCount;

	if (buffer == NULL)
		return WORK_BUFFER_NULL_ARGUMENT;
	useCount = m_useCount;
	if (useCount == m_maxUse)
		return WORK_BUFFER_BUSY;
	if (useCount < 0 || useCount > m_maxUse)
		return WORK_BUFFER_INVALID_STATE;
	*buffer = m_buffer;
	m_useCount = useCount + 1;
	return WORK_BUFFER_OK;
}

void WorkBuffer::release(void)
{
	m_useCount--;
}

SceSize WorkBuffer::getSize(void)
{
	return m_size;
}
