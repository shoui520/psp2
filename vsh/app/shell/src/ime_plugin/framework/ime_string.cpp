#include "ime_candidate_list.h"
#include "ime_unit.h"
#include <std/string.h>

ImeString::ImeString()
{
	m_raw[0] = 0;
	m_raw[1] = 0;
}

void ImeString::Assign(const uint16_t *src)
{
	uint16_t *dst = Data();
	sce_paf_wcsncpy(reinterpret_cast<wchar_t *>(dst),
			reinterpret_cast<const wchar_t *>(src), m_capacity + 1u);
	dst[m_capacity] = 0;
}

void ImeString::Clear()
{
	if (m_capacity <= 2) {
		m_raw[0] = 0;
		m_raw[1] = 0;
	} else {
		uint16_t *p = m_ptr;
		m_raw[0] = 0;
		m_raw[1] = 0;
		delete[] p;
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

ImeString::ImeString(const uint16_t *src, uint16_t len)
{
	m_raw[0] = 0;
	m_raw[1] = 0;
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

ImeString::ImeString(int capacity)
{
	uint16_t cap = static_cast<uint16_t>(capacity);
	m_raw[0] = 0;
	m_raw[1] = 0;
	m_capacity = cap;
	size_t bytes = 2u * (cap + 1u);
	if (cap > 2) {
		uint16_t *buf = ImeAllocPodArray<uint16_t>(cap + 1u, ImeGetStringHeap());
		m_ptr = buf;
		m_inline0 = 0;
		sce_paf_memset(buf, 0, 2u * (m_capacity + 1u));
	} else {
		sce_paf_memset(&m_inline0, 0, bytes);
	}
}

uint32_t ImeString::Length() const
{
	const uint16_t *p = Data();
	if (p != NULL)
		return (uint32_t)sce_paf_wcsnlen(reinterpret_cast<const wchar_t *>(p), m_capacity);
	return 0;
}

ImeString::ImeString(const ImeString &other)
{
	m_raw[0] = 0;
	m_raw[1] = 0;
	uint32_t len = other.Length();
	if (m_capacity <= 2) {
		m_raw[0] = 0;
		m_raw[1] = 0;
	} else {
		uint16_t *p = m_ptr;
		m_raw[0] = 0;
		m_raw[1] = 0;
		delete[] p;
	}
	uint16_t cap = static_cast<uint16_t>(len);
	m_capacity = cap;
	size_t bytes = (static_cast<size_t>(cap) + 1u) << 1;
	if (cap <= 2) {
		sce_paf_memset(&m_inline0, 0, bytes);
	} else {
		uint16_t *buf = static_cast<uint16_t *>(
			_ZnajPN3paf6memory13HeapAllocatorE(bytes, ImeGetStringHeap()));
		m_ptr = buf;
		m_inline0 = 0;
		sce_paf_memset(buf, 0, (static_cast<size_t>(m_capacity) + 1u) << 1);
	}
	const uint16_t *src = other.Data();
	uint16_t *dst = Data();
	sce_paf_wcsncpy(reinterpret_cast<wchar_t *>(dst),
			reinterpret_cast<const wchar_t *>(src), m_capacity + 1u);
	dst[m_capacity] = 0;
}

ImeString::~ImeString()
{
	Clear();
}

uint16_t ImeString::CharAt(uint32_t index) const
{
	if (index >= m_capacity)
		return 0;
	return Data()[index];
}

void ImeString::InsertChar(int pos, uint16_t ch)
{
	uint32_t curLen = Length();
	if (curLen < m_capacity && (uint32_t)pos <= curLen && pos >= 0) {
		uint16_t *buf = Data();
		for (int i = (int)curLen; i >= pos; --i)
			buf[i + 1] = buf[i];
		buf[pos] = ch;
	}
}

void ImeString::EraseRange(uint32_t pos, uint32_t count)
{
	uint32_t curLen = Length();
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
		}
	}
}

void ImeString::Truncate()
{
	uint16_t *p = Data();
	if (p != NULL)
		*p = 0;
}

void ImeString::ZeroBuffer()
{
	sce_paf_memset(Data(), 0, 2u * (m_capacity + 1u));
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

void ImeString::Append(const uint16_t *src)
{
	uint32_t curLen = Length();
	uint16_t *dst = Data();
	sce_paf_wcsncat(reinterpret_cast<wchar_t *>(dst),
			reinterpret_cast<const wchar_t *>(src),
			m_capacity - curLen);
}

void ImeString::CopyTo(uint16_t *dst, int maxChars) const
{
	const uint16_t *src = Data();
	sce_paf_wcsncpy(reinterpret_cast<wchar_t *>(dst),
			reinterpret_cast<const wchar_t *>(src), maxChars + 1);
	dst[maxChars] = 0;
}

void ImeString::SwapEndian()
{
	uint16_t *p = Data();
	int i = 0;
	uint16_t *cur = p;
	for (; i < m_capacity; ++i, ++cur) {
		uint16_t ch = *cur;
		if (ch == 0)
			break;
		*cur = static_cast<uint16_t>((ch >> 8) | (ch << 8));
	}
	p[i] = 0;
}
