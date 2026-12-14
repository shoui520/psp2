/*
 * Sony CalendarCore CalHeapString heap-backed string (0x81020038..0x8102017c).
 */
#include <std/string.h>
#include <allocator/heap_allocator.h>

#include "calendar_core_types.h"

namespace {

static char s_emptyCalHeapString[4] = { 0 };

} /* namespace */

CalHeapString::CalHeapString(paf::memory::HeapAllocator *heap)
	: m_str(s_emptyCalHeapString)
	, m_heap(heap)
{
	if (m_heap == NULL)
		m_heap = static_cast<paf::memory::HeapAllocator *>(GetGlobalHeapAllocator());
}

const char *CalHeapString::Get() const
{
	return m_str;
}

void CalHeapString::Set(const char *str)
{
	if (m_heap == NULL)
		return;

	if (m_str != s_emptyCalHeapString) {
		m_heap->sce_paf_free(m_str);
		m_str = s_emptyCalHeapString;
	}
	if (str != NULL) {
		size_t len = sce_paf_strlen(str);
		if (len != 0) {
			void *buf = m_heap->sce_paf_malloc(len + 1);
			if (buf != NULL) {
				m_str = (char *)buf;
				sce_paf_memset(m_str, 0, len + 1);
				sce_paf_memcpy(m_str, str, len);
			} else {
				m_str = s_emptyCalHeapString;
			}
		}
	}
}

CalHeapString::CalHeapString(const CalHeapString &other)
	: m_str(s_emptyCalHeapString)
	, m_heap(NULL)
{
	if (&other != this) {
		paf::memory::HeapAllocator *heap = other.m_heap;
		if (heap == NULL)
			heap = static_cast<paf::memory::HeapAllocator *>(GetGlobalHeapAllocator());
		m_heap = heap;
		Set(other.m_str);
	}
}

CalHeapString::~CalHeapString()
{
	if (m_heap != NULL && m_str != s_emptyCalHeapString) {
		m_heap->sce_paf_free(m_str);
		m_str = s_emptyCalHeapString;
	}
	m_heap = NULL;
}

CalHeapString &CalHeapString::operator=(const CalHeapString &other)
{
	if (&other != this) {
		if (m_heap != NULL && m_str != s_emptyCalHeapString) {
			m_heap->sce_paf_free(m_str);
			m_str = s_emptyCalHeapString;
		}
		paf::memory::HeapAllocator *heap = other.m_heap;
		if (heap == NULL)
			heap = static_cast<paf::memory::HeapAllocator *>(GetGlobalHeapAllocator());
		m_heap = heap;
		Set(other.m_str);
	}
	return *this;
}

void CalHeapString::Clear()
{
	if (m_heap != NULL && m_str != s_emptyCalHeapString) {
		m_heap->sce_paf_free(m_str);
		m_str = s_emptyCalHeapString;
	}
}

bool CalHeapString::IsEmpty() const
{
	return m_str == s_emptyCalHeapString;
}
