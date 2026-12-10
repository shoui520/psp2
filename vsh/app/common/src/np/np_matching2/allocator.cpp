/*
 * SceNpMatching2: the allocation functions a socket's resolver and SSL session are given.
 */

#include "np_matching2_internal.h"

Allocator::Allocator(void)
{
	m_freeFunc = NULL;
	m_state = ALLOCATOR_STATE_NONE;
	m_allocFunc = NULL;
}

Allocator::~Allocator()
{
}

bool Allocator::init(void *(*allocFunc)(SceSize size), void *(*reallocFunc)(void *ptr, SceSize size),
	void (*freeFunc)(void *ptr))
{
	if (m_state != ALLOCATOR_STATE_NONE)
		return false;
	m_state = ALLOCATOR_STATE_READY;
	m_allocFunc = allocFunc;
	m_reallocFunc = reallocFunc;
	m_freeFunc = freeFunc;
	return true;
}

void *Allocator::alloc(SceSize size)
{
	if (m_state == ALLOCATOR_STATE_NONE)
		return NULL;
	if (m_allocFunc == NULL)
		return NULL;
	return m_allocFunc(size);
}

void *Allocator::realloc(void *ptr, SceSize size)
{
	if (m_state == ALLOCATOR_STATE_NONE)
		return NULL;
	if (m_reallocFunc == NULL)
		return NULL;
	return m_reallocFunc(ptr, size);
}

void Allocator::free(void *ptr)
{
	if (m_state == ALLOCATOR_STATE_NONE)
		return;
	if (m_freeFunc != NULL)
		m_freeFunc(ptr);
}
