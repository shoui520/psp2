#include "ime_candidate_list.h"
#include "ime_candidate_widget.h"
#include "ime_unit.h"
#include "ime_framework.h"
#include <std/string.h>

ImeString::ImeString() : m_capacity(0), m_inline0(0)
{
	m_ptr = NULL;
}

ImeString::ImeString(uint16_t capacity) : m_capacity(0), m_inline0(0)
{
	m_ptr = NULL;
	m_capacity = capacity;
	size_t bytes = 2u * (capacity + 1u);
	if (capacity > 2) {
		uint16_t *buf = ImeAllocPodArray<uint16_t>(capacity + 1u, ImeGetStringHeap());
		m_ptr = buf;
		m_inline0 = 0;
		sce_paf_memset(buf, 0, 2u * (m_capacity + 1u));
	} else {
		sce_paf_memset(&m_inline0, 0, bytes);
	}
}

ImeString::ImeString(const uint16_t *src, uint16_t len) : m_capacity(0), m_inline0(0)
{
	m_ptr = NULL;
	m_capacity = len;
	size_t bytes = 2u * (len + 1u);
	if (len > 2) {
		uint16_t *buf = ImeAllocPodArray<uint16_t>(len + 1u, ImeGetStringHeap());
		m_ptr = buf;
		m_inline0 = 0;
		sce_paf_memset(buf, 0, 2u * (m_capacity + 1u));
	} else {
		sce_paf_memset(&m_inline0, 0, bytes);
	}
	uint16_t *dst = Data();
	sce_paf_wcsncpy(reinterpret_cast<wchar_t *>(dst),
			reinterpret_cast<const wchar_t *>(src), m_capacity + 1u);
	dst[m_capacity] = 0;
}

ImeString::ImeString(const ImeString &other) : m_capacity(0), m_inline0(0)
{
	m_ptr = NULL;
	const uint16_t *src = other.Data();
	uint16_t len = 0;
	if (src != NULL)
		len = (uint16_t)sce_paf_wcslen(reinterpret_cast<const wchar_t *>(src));
	Reserve(len);
	uint16_t *dst = Data();
	sce_paf_wcsncpy(reinterpret_cast<wchar_t *>(dst),
			reinterpret_cast<const wchar_t *>(other.Data()), m_capacity + 1u);
	dst[m_capacity] = 0;
}

ImeString::~ImeString()
{
	Clear();
}

void ImeString::Clear()
{
	if (m_capacity > 2) {
		uint16_t *p = m_ptr;
		m_capacity = 0;
		m_inline0 = 0;
		m_ptr = NULL;
		delete[] p;
	} else {
		m_capacity = 0;
		m_inline0 = 0;
		m_ptr = NULL;
	}
}

void ImeString::Reserve(uint16_t capacity)
{
	Clear();
	m_capacity = capacity;
	size_t bytes = 2u * (capacity + 1u);
	if (capacity > 2) {
		uint16_t *buf = ImeAllocPodArray<uint16_t>(capacity + 1u, ImeGetStringHeap());
		m_ptr = buf;
		m_inline0 = 0;
		sce_paf_memset(buf, 0, 2u * (m_capacity + 1u));
	} else {
		sce_paf_memset(&m_inline0, 0, bytes);
	}
}

int ImeString::Assign(const uint16_t *src)
{
	uint16_t *dst = Data();
	sce_paf_wcsncpy(reinterpret_cast<wchar_t *>(dst),
			reinterpret_cast<const wchar_t *>(src), m_capacity + 1u);
	dst[m_capacity] = 0;
	return (int)(m_capacity * 2u);
}

int ImeString::Append(const uint16_t *src)
{
	const uint16_t *curPtr = Data();
	uint32_t curLen = 0;
	if (curPtr != NULL) {
		curLen = (uint32_t)sce_paf_wcsnlen(
			reinterpret_cast<const wchar_t *>(curPtr), m_capacity);
	}
	uint16_t *dst = Data();
	sce_paf_wcsncat(reinterpret_cast<wchar_t *>(dst),
			reinterpret_cast<const wchar_t *>(src),
			m_capacity - curLen);
	return 0;
}

int ImeString::CopyTo(uint16_t *dst, int maxChars) const
{
	const uint16_t *src = Data();
	sce_paf_wcsncpy(reinterpret_cast<wchar_t *>(dst),
			reinterpret_cast<const wchar_t *>(src), maxChars + 1);
	dst[maxChars] = 0;
	return 2 * maxChars;
}

uint32_t ImeString::Length() const
{
	const uint16_t *p = Data();
	if (p != NULL)
		return (uint32_t)sce_paf_wcslen(reinterpret_cast<const wchar_t *>(p));
	return 0;
}

uint16_t ImeString::CharAt(uint32_t index) const
{
	if (index >= m_capacity)
		return 0;
	return Data()[index];
}

int ImeString::InsertChar(int pos, uint16_t ch)
{
	uint32_t curLen = 0;
	const uint16_t *p = Data();
	if (p != NULL)
		curLen = (uint32_t)sce_paf_wcslen(reinterpret_cast<const wchar_t *>(p));

	if (curLen < m_capacity && (uint32_t)pos <= curLen && pos >= 0) {
		uint16_t *buf = Data();
		for (int i = (int)curLen; i >= pos; --i)
			buf[i + 1] = buf[i];
		buf[pos] = ch;
		return 2 * pos;
	}
	return (int)curLen;
}

uint32_t ImeString::EraseRange(uint32_t pos, uint32_t count)
{
	uint32_t curLen = 0;
	const uint16_t *p = Data();
	if (p != NULL)
		curLen = (uint32_t)sce_paf_wcslen(reinterpret_cast<const wchar_t *>(p));

	uint16_t *buf = Data();
	if (pos < curLen) {
		uint32_t end = pos + count;
		if (end <= curLen) {
			if (curLen != end) {
				uint32_t rem = curLen - end;
				uint16_t *src = &buf[end];
				uint16_t *dst = &buf[pos];
				while (rem != 0) {
					*dst++ = *src++;
					--rem;
				}
			}
			curLen -= count;
			buf[curLen] = 0;
			return 2u * curLen;
		}
	}
	return curLen;
}

uint16_t *ImeString::Truncate()
{
	uint16_t *p = Data();
	if (p != NULL) {
		*p = 0;
		return NULL;
	}
	return &m_capacity;
}

void ImeString::ZeroBuffer()
{
	sce_paf_memset(Data(), 0, 2u * (m_capacity + 1u));
}

void ImeString::SwapEndian()
{
	uint16_t *p = Data();
	uint16_t idx = 0;
	while (idx < m_capacity) {
		uint16_t ch = p[idx];
		if (ch == 0)
			break;
		p[idx] = static_cast<uint16_t>((ch >> 8) | (ch << 8));
		++idx;
	}
	p[idx] = 0;
}

bool ImeString::IsEmpty() const
{
	return *Data() == 0;
}

bool ImeString::Equals(const uint16_t *other) const
{
	const uint16_t *p = Data();
	if (m_capacity == 0)
		return true;
	for (int i = 0; i < m_capacity; ++i) {
		if (p[i] != other[i])
			return false;
		if (p[i] == 0)
			return true;
	}
	return true;
}

ImeCandidateList::ImeCandidateList(int mode, uint16_t maxCount)
	: m_mutex("SceImeCandidateList", 0), m_count(0), m_sentCount(0), m_maxCount(maxCount),
	  m_open(false), m_entries(NULL), m_mode(0)
{
	m_entries = ImeAllocCandidateArray(maxCount, ImeGetHeap());
	if (m_entries != NULL) {
		for (uint16_t i = 0; i < maxCount; ++i) {
			m_entries[i].text.Reserve(90);
			m_entries[i].extra = 0;
		}
	}
	if (mode == 0) {
		for (uint16_t i = 0; i < m_maxCount; ++i)
			m_entries[i].text.Reserve(2);
	}
}

ImeCandidateList::~ImeCandidateList()
{
	if (m_entries != NULL)
		delete[] m_entries;
}

void ImeCandidateList::Reset()
{
	m_mutex.Lock();
	m_count = 0;
	m_sentCount = 0;
	m_mutex.Unlock();
}

void ImeCandidateList::Begin()
{
	m_mutex.Lock();
	m_open = true;
	m_count = 0;
	m_sentCount = 0;
	m_mutex.Unlock();
}

void ImeCandidateList::End()
{
	m_mutex.Lock();
	m_open = false;
	m_mutex.Unlock();
}

void ImeCandidateList::Finish()
{
	m_mutex.Lock();
	m_open = false;
	m_count = 0;
	m_sentCount = 0;
	m_mutex.Unlock();
}

int ImeCandidateList::AddItem(const ImeCandidateEntry &entry)
{
	m_mutex.Lock();
	if (!m_open) {
		m_mutex.Unlock();
		return -2146433110;
	}
	if (m_count >= m_maxCount) {
		m_mutex.Unlock();
		return -2146433116;
	}
	m_entries[m_count].text.Assign(entry.text.Data());
	m_entries[m_count].extra = entry.extra;
	++m_count;
	m_mutex.Unlock();
	return 0;
}

bool ImeCandidateList::FlushToView()
{
	m_mutex.Lock();
	if (m_sentCount < m_count) {
		ImeCandidateView *view = ImeGetCandidateView();
		if (view != NULL) {
			for (; m_sentCount < m_count; ++m_sentCount)
				view->AddEntry(m_entries[m_sentCount]);
		}
		m_sentCount = m_count;
	}
	bool closed = !m_open;
	m_mutex.Unlock();
	return closed;
}

void ImeCandidateList::ResetSentCount()
{
	m_mutex.Lock();
	m_sentCount = 0;
	m_mutex.Unlock();
}
