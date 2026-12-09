/*
 * NGP/kermit/sdk/2.00/lib/updater_core/pointer_list.cpp
 *
 * Self-contained dynamic pointer array used across SceUpdaterCore
 * (0x81004638..0x81004a0e in manu_updater_peri1.elf).
 */

#include "updater_core_internal.h"

/* 0x810049d8 */
PointerList::PointerList(SceUInt32 initialCapacity)
	: m_items(SCE_NULL), m_count(0), m_capacity(initialCapacity)
{
	m_items = (void **)g_updaterMalloc(sizeof(void *) * initialCapacity);
	if (m_items != SCE_NULL)
		sceClibMemset(m_items, 0, sizeof(void *) * m_capacity);
	else
		m_capacity = 0;
}

/* 0x81004638 / 0x81004734 */
PointerList::~PointerList()
{
	if (m_items != SCE_NULL) {
		g_updaterFree(m_items);
		m_items = SCE_NULL;
	}
}

/* 0x81004768 */
int PointerList::append(void *item)
{
	int ret = ensureCapacity(m_count);

	if (ret == 0) {
		m_items[m_count] = item;
		m_count++;
	}
	return ret;
}

/* 0x81004664 */
int PointerList::appendRange(void **items, SceUInt32 count)
{
	SceUInt32 i;

	for (i = 0; i < count; i++) {
		int ret = append(items[i]);
		if (ret != 0)
			return ret;
	}
	return 0;
}

/* 0x81004724 */
void *PointerList::get(SceUInt32 index)
{
	if (m_count <= index)
		return SCE_NULL;
	return m_items[index];
}

/* 0x81004788 */
int PointerList::set(SceUInt32 index, void *item)
{
	int ret = ensureCapacity(index);

	if (ret == 0) {
		if (index >= m_count)
			m_count = index + 1u;
		m_items[index] = item;
	}
	return ret;
}

/* 0x810047ac */
int PointerList::ensureCapacity(SceUInt32 index)
{
	SceUInt32 newCap = m_capacity;
	void **newBuf;

	if (newCap > index)
		return 0;

	while (newCap <= 0xFFu && index >= newCap)
		newCap = (newCap * 2u) + 1u;

	if (newCap > 0xFFu)
		newCap &= ~0xFFu;

	while (index >= newCap)
		newCap += 128u;

	if (index < 0x800u && newCap > 0x800u)
		newCap = 0x800u;

	newBuf = (void **)g_updaterMalloc(sizeof(void *) * newCap);
	if (newBuf == SCE_NULL)
		return SCE_UPDATER_ERR_NOMEM;

	sceClibMemset(newBuf + m_capacity, 0, sizeof(void *) * (newCap - m_capacity));
	if (m_items != SCE_NULL) {
		sceClibMemcpy(newBuf, m_items, sizeof(void *) * m_capacity);
		g_updaterFree(m_items);
	}
	m_items = newBuf;
	m_capacity = newCap;
	return 0;
}

/* 0x81004878 */
int PointerList::shift(SceUInt32 index, int shiftRight)
{
	int ret = 0;

	if (shiftRight != 0) {
		int i;
		for (i = (int)m_count - 1; i >= (int)index; i--) {
			ret = set((SceUInt32)(i + 1), get((SceUInt32)i));
			if (ret != 0)
				return ret;
		}
		return 0;
	}

	while (index < m_count) {
		ret = set(index - 1u, get(index));
		if (ret != 0)
			return ret;
		index++;
	}
	return 0;
}
