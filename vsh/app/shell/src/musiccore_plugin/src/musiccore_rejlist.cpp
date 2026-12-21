/*
 * musiccore_rejlist.cpp: intrusive arena-backed linked list used by
 * musiccore_plugin (3.650.011-CEX: 0x811F3468..0x811F35D9).
 */
#include "musiccore_rejlist.h"

int32_t g_musicCoreRejListNextId = 0;

static inline uint32_t alignUp8(uint32_t value)
{
	return ((value - 1u) & ~7u) + 8u;
}

/* 0x811F3468 */
MusicCoreRejList::MusicCoreRejList(uint32_t minItemSize, uint32_t bufSize)
	: m_base(NULL),
	  m_head(NULL),
	  m_tail(NULL),
	  m_freeBytes(0),
	  m_count(0),
	  m_id(g_musicCoreRejListNextId++)
{
	uint32_t needed = ((minItemSize - 1u) & ~7u) + 0x28u;
	if (bufSize < needed)
		return;
	uintptr_t self = reinterpret_cast<uintptr_t>(this);
	if (((self - 1u) & ~7u) + 8u != self)
		return;

	m_base = reinterpret_cast<uint8_t *>(this) + 0x20u;
	m_freeBytes = bufSize + 0x20u;
}

/* 0x811F3504 / 0x811F34BA */
MusicCoreRejList::~MusicCoreRejList()
{
	MusicCoreRejNode *cur = m_head;
	while (cur != NULL) {
		MusicCoreRejNode *next = cur->m_next;
		--m_count;
		m_freeBytes += cur->GetSize();
		delete cur;
		cur = next;
	}
	m_base = NULL;
	m_head = NULL;
	m_tail = NULL;
}

/* 0x811F3548 */
void *MusicCoreRejList::AllocSlot(uint32_t size)
{
	if (m_base == NULL)
		return NULL;
	if (alignUp8(size) > m_freeBytes)
		return NULL;
	if (m_head == NULL)
		return m_base;

	uint32_t tailSize = m_tail->GetSize();
	return reinterpret_cast<uint8_t *>(m_tail) + alignUp8(tailSize);
}

/* 0x811F3582 */
void MusicCoreRejList::PushBack(MusicCoreRejNode *node)
{
	if (node == NULL || m_base == NULL)
		return;
	if (m_head == NULL) {
		m_head = node;
	} else {
		MusicCoreRejNode *prev = m_tail;
		node->m_next = prev;
		prev->m_prev = node;
	}
	m_tail = node;
	++m_count;
	m_freeBytes -= node->GetSize();
}

/* 0x811F35B4 */
MusicCoreRejNode *MusicCoreRejList::GetAt(uint32_t index) const
{
	if (m_head == NULL)
		return NULL;
	if (index >= m_count)
		return NULL;
	MusicCoreRejNode *cur = m_head;
	for (uint32_t i = 0; i < index; ++i) {
		if (cur == NULL)
			break;
		cur = cur->m_next;
	}
	return cur;
}
