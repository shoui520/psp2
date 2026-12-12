/*
 * SwString: the SWS support library's string, a pointer to a SwStringBuf
 * (15-byte inline buffer, heap beyond that) plus the NUL character returned
 * for out-of-range indexing. A NULL buffer is the "null" string; failed
 * allocations leave the string null.
 */

#include "sw_osal_cpp.h"

#include <string.h>

extern "C" char *swStrStrCopy(const char *haystack, const char *needle);

static SwString s_nullString((const char *)NULL);

bool operator==(const SwString &lhs, const SwString &rhs)
{
	SwStringBuf *lhsBuf = lhs.m_buf;
	SwStringBuf *rhsBuf = rhs.m_buf;
	bool result = false;

	if (lhsBuf == rhsBuf)
		return true;
	if (lhsBuf != NULL && rhsBuf != NULL && lhsBuf->m_length == rhsBuf->m_length &&
	    strcmp(lhsBuf->data(), rhsBuf->data()) == 0)
		return true;
	return result;
}

bool operator==(const SwString &lhs, const char *rhs)
{
	if (!lhs.hasBuf() && rhs == NULL)
		return true;
	if (!lhs.hasBuf() || rhs == NULL)
		return false;
	return strcmp(lhs.data(), rhs) == 0;
}

bool operator==(const char *lhs, const SwString &rhs)
{
	if (lhs == NULL && !rhs.hasBuf())
		return true;
	if (lhs == NULL || !rhs.hasBuf())
		return false;
	return strcmp(lhs, rhs.data()) == 0;
}

bool operator!=(const SwString &lhs, const SwString &rhs)
{
	bool result;

	if (!lhs.hasBuf() && !rhs.hasBuf())
		return false;
	if (!lhs.hasBuf() || !rhs.hasBuf())
		return true;
	result = false;
	if (lhs.length() != rhs.length())
		return true;
	if (strcmp(lhs.data(), rhs.data()) != 0)
		return true;
	return result;
}

bool operator!=(const SwString &lhs, const char *rhs)
{
	if (!lhs.hasBuf() && rhs == NULL)
		return false;
	if (!lhs.hasBuf() || rhs == NULL)
		return true;
	return strcmp(lhs.data(), rhs) != 0;
}

bool operator!=(const char *lhs, const SwString &rhs)
{
	if (lhs == NULL && !rhs.hasBuf())
		return false;
	if (lhs == NULL || !rhs.hasBuf())
		return true;
	return strcmp(lhs, rhs.data()) != 0;
}

bool operator<(const SwString &lhs, const SwString &rhs)
{
	if (!lhs.hasBuf() || !rhs.hasBuf())
		return false;
	return strcmp(lhs.data(), rhs.data()) < 0;
}

bool operator<(const SwString &lhs, const char *rhs)
{
	if (!lhs.hasBuf() || rhs == NULL)
		return false;
	return strcmp(lhs.data(), rhs) < 0;
}

bool operator<(const char *lhs, const SwString &rhs)
{
	if (lhs == NULL || !rhs.hasBuf())
		return false;
	return strcmp(lhs, rhs.data()) < 0;
}

bool operator<=(const SwString &lhs, const SwString &rhs)
{
	if (!lhs.hasBuf() && !rhs.hasBuf())
		return true;
	if (!lhs.hasBuf() || !rhs.hasBuf())
		return false;
	return strcmp(lhs.data(), rhs.data()) <= 0;
}

bool operator<=(const SwString &lhs, const char *rhs)
{
	if (!lhs.hasBuf() && rhs == NULL)
		return true;
	if (!lhs.hasBuf() || rhs == NULL)
		return false;
	return strcmp(lhs.data(), rhs) <= 0;
}

bool operator<=(const char *lhs, const SwString &rhs)
{
	if (lhs == NULL && !rhs.hasBuf())
		return true;
	if (lhs == NULL || !rhs.hasBuf())
		return false;
	return strcmp(lhs, rhs.data()) <= 0;
}

bool operator>(const SwString &lhs, const SwString &rhs)
{
	if (!lhs.hasBuf() || !rhs.hasBuf())
		return false;
	return strcmp(lhs.data(), rhs.data()) > 0;
}

bool operator>(const SwString &lhs, const char *rhs)
{
	if (!lhs.hasBuf() || rhs == NULL)
		return false;
	return strcmp(lhs.data(), rhs) > 0;
}

bool operator>(const char *lhs, const SwString &rhs)
{
	if (lhs == NULL || !rhs.hasBuf())
		return false;
	return strcmp(lhs, rhs.data()) > 0;
}

bool operator>=(const SwString &lhs, const SwString &rhs)
{
	if (!lhs.hasBuf() && !rhs.hasBuf())
		return true;
	if (!lhs.hasBuf() || !rhs.hasBuf())
		return false;
	return strcmp(lhs.data(), rhs.data()) >= 0;
}

bool operator>=(const SwString &lhs, const char *rhs)
{
	if (!lhs.hasBuf() && rhs == NULL)
		return true;
	if (!lhs.hasBuf() || rhs == NULL)
		return false;
	return strcmp(lhs.data(), rhs) >= 0;
}

bool operator>=(const char *lhs, const SwString &rhs)
{
	if (lhs == NULL && !rhs.hasBuf())
		return true;
	if (lhs == NULL || !rhs.hasBuf())
		return false;
	return strcmp(lhs, rhs.data()) >= 0;
}

SwString operator+(const SwString &lhs, const SwString &rhs)
{
	if (lhs.hasBuf() && rhs.hasBuf()) {
		SwString result(lhs.length() + rhs.length());

		result += lhs;
		result += rhs;
		return result;
	}
	return s_nullString;
}

SwString operator+(const SwString &lhs, const char *rhs)
{
	if (lhs.hasBuf() && rhs != NULL) {
		SwString result(lhs.length() + strlen(rhs));

		result += lhs;
		result += rhs;
		return result;
	}
	return s_nullString;
}

SwString operator+(const char *lhs, const SwString &rhs)
{
	if (lhs != NULL && rhs.hasBuf()) {
		SwString result(strlen(lhs) + rhs.length());

		result += lhs;
		result += rhs;
		return result;
	}
	return s_nullString;
}

SwString::SwString()
	: m_nul(0)
{
	init("", 0);
}

SwString::SwString(const char *src)
	: m_nul(0)
{
	const char *text = src;
	size_t len = 0;

	if (src != NULL) {
		text = src;
		len = strlen(src);
	}
	init(text, len);
}

SwString::SwString(size_t capacity)
	: m_nul(0)
{
	m_buf = new (std::nothrow) SwStringBuf(capacity, "", 0);
	if (m_buf == NULL || (!m_buf->isInline() && m_buf->m_heap == NULL)) {
		delete m_buf;
		m_buf = NULL;
	}
}

SwString::SwString(const SwString &other)
	: m_nul(0)
{
	if (other.m_buf != NULL)
		m_buf = other.m_buf->clone();
	else
		m_buf = NULL;
}

SwString::~SwString()
{
	delete m_buf;
	m_buf = NULL;
}

SwString &SwString::assign(const SwString &other)
{
	return *this = other;
}

SwString &SwString::operator=(const char *src)
{
	return assign(src);
}

SwString &SwString::operator+=(const SwString &other)
{
	return append(other.data(), other.length());
}

SwString &SwString::operator+=(const char *src)
{
	const char *text = src;
	size_t len = 0;

	if (src != NULL) {
		text = src;
		len = strlen(src);
	}
	return append(text, len);
}

const char *SwString::data() const
{
	return c_str();
}

int SwString::reserve(size_t capacity)
{
	char *heap;

	if (m_buf == NULL)
		return 2;
	if (capacity > m_buf->m_capacity) {
		heap = new (std::nothrow) char[capacity + 1];
		if (heap == NULL)
			return 3;
		memcpy(heap, m_buf->data(), capacity);
		heap[capacity] = '\0';
		if (!m_buf->isInline())
			delete[] m_buf->m_heap;
		m_buf->m_heap = heap;
		m_buf->m_capacity = capacity;
	}
	return 0;
}

void SwString::swap(SwString &other)
{
	SwStringBuf *buf = m_buf;

	m_buf = other.m_buf;
	other.m_buf = buf;
}

SwString &SwString::operator=(const SwString &other)
{
	if (this != &other && m_buf != other.m_buf) {
		delete m_buf;
		if (other.m_buf != NULL)
			m_buf = other.m_buf->clone();
		else
			m_buf = NULL;
	}
	return *this;
}

SwString &SwString::assign(const char *src)
{
	const char *text = src;
	size_t len = 0;

	if (src != NULL) {
		text = src;
		len = strlen(src);
	}
	return assign(text, len);
}

SwString &SwString::assign(const char *src, size_t len)
{
	if (src != NULL) {
		if (m_buf != NULL) {
			m_buf->assign(src, len);
		} else {
			m_buf = new (std::nothrow) SwStringBuf(src, len);
			if (m_buf == NULL || (!m_buf->isInline() && m_buf->m_heap == NULL)) {
				delete m_buf;
				m_buf = NULL;
			}
		}
	} else {
		delete m_buf;
		m_buf = NULL;
	}
	return *this;
}

SwString &SwString::append(const char *src)
{
	const char *text = src;
	size_t len = 0;

	if (src != NULL) {
		text = src;
		len = strlen(src);
	}
	return append(text, len);
}

SwString &SwString::append(const char *src, size_t len)
{
	if (m_buf != NULL) {
		if (src == NULL) {
			delete m_buf;
			m_buf = NULL;
		} else if (reserve(m_buf->m_length + len) == 0) {
			memcpy(m_buf->data() + m_buf->m_length, src, len);
			m_buf->m_length += len;
			m_buf->data()[m_buf->m_length] = '\0';
		} else {
			delete m_buf;
			m_buf = NULL;
		}
	}
	return *this;
}

char &SwString::operator[](size_t pos)
{
	if (m_buf == NULL || pos >= m_buf->m_length)
		return m_nul;
	append("");
	return m_buf->data()[pos];
}

const char &SwString::operator[](size_t pos) const
{
	if (m_buf != NULL && pos < m_buf->m_length)
		return m_buf->data()[pos];
	return m_nul;
}

SwString &SwString::erase(size_t pos, size_t count)
{
	if (m_buf != NULL && count != 0 && pos < m_buf->m_length) {
		append("");
		if (count == (size_t)-1 || pos + count >= m_buf->m_length) {
			m_buf->m_length = pos;
			m_buf->data()[m_buf->m_length] = '\0';
		} else {
			memmove(m_buf->data() + pos, m_buf->data() + pos + count,
				m_buf->m_length - (pos + count));
			m_buf->m_length -= count;
			m_buf->data()[m_buf->m_length] = '\0';
		}
	}
	return *this;
}

int SwString::compare(const char *other) const
{
	if (m_buf == NULL && other == NULL)
		return 0;
	if (m_buf == NULL)
		return -1;
	if (other == NULL)
		return 1;
	return strcmp(m_buf->data(), other);
}

size_t SwString::find(const char *needle, size_t pos) const
{
	char *found;

	if (m_buf == NULL)
		return (size_t)-1;
	if (needle == NULL)
		return (size_t)-1;
	if (pos >= m_buf->m_length)
		return (size_t)-1;
	found = swStrStrCopy(m_buf->data() + pos, needle);
	if (found != NULL)
		return found - m_buf->data();
	return (size_t)-1;
}

size_t SwString::find(char ch, size_t pos) const
{
	char needle[2];

	needle[0] = ch;
	needle[1] = '\0';
	return find(needle, pos);
}

SwString SwString::substr(size_t pos, size_t count) const
{
	SwString result(*this);

	result.append("");
	if (count != (size_t)-1)
		result.erase(pos + count, (size_t)-1);
	result.erase(0, pos);
	return result;
}

size_t SwString::find_last_of(const SwString &set, size_t pos) const
{
	size_t start;
	size_t found;
	size_t i;
	size_t j;
	char ch;

	if (empty() || set.empty())
		return (size_t)-1;
	start = pos;
	if (size() < pos || pos == (size_t)-1)
		start = size() - 1;
	found = (size_t)-1;
	for (i = start; found == (size_t)-1 && i != (size_t)-1; --i) {
		for (j = 0; j < set.size(); ++j) {
			ch = m_buf->data()[i];
			if (ch == set[j])
				found = i;
		}
	}
	return found;
}

SwString &SwString::replace(size_t pos, size_t count, const char *src)
{
	return replace(pos, count, SwString(src), 0, strlen(src));
}

SwString &SwString::replace(size_t pos, size_t count, const SwString &src,
			    size_t subpos, size_t sublen)
{
	SwString head = substr(0, pos);
	SwString tail = substr(pos + count, size() - (pos + count));
	SwString mid = src.substr(subpos, sublen);

	*this = head + mid + tail;
	return *this;
}

SwString &SwString::insert(size_t pos, const SwString &src)
{
	SwString head = substr(0, pos);
	SwString tail = substr(pos, size() - pos);

	*this = head + src + tail;
	return *this;
}

size_t SwString::rfind(const SwString &needle, size_t pos) const
{
	size_t start = pos;
	size_t found = (size_t)-1;
	size_t i;

	if (size() < pos || start == (size_t)-1)
		start = size();
	if (needle.empty()) {
		found = size();
		if (size() != start)
			return start;
	} else if (empty()) {
		return (size_t)-1;
	} else {
		for (i = start; i != (size_t)-1 && found == (size_t)-1; --i) {
			found = find(needle.c_str(), i);
			if (found != (size_t)-1 && start < found)
				found = (size_t)-1;
		}
	}
	return found;
}

void SwString::init(const char *src, size_t len)
{
	if (src != NULL) {
		m_buf = new (std::nothrow) SwStringBuf(src, len);
		if (m_buf == NULL || (!m_buf->isInline() && m_buf->m_heap == NULL)) {
			delete m_buf;
			m_buf = NULL;
		}
	} else {
		m_buf = NULL;
	}
}

SwStringBuf::SwStringBuf(const char *src, size_t len)
{
	init(len, src, len);
}

SwStringBuf::SwStringBuf(size_t cap, const char *src, size_t len)
{
	init(cap, src, len);
}

void SwStringBuf::init(size_t cap, const char *src, size_t len)
{
	m_length = len;
	if (cap > 15) {
		m_capacity = cap;
		m_heap = new (std::nothrow) char[m_capacity + 1];
		if (m_heap != NULL) {
			memcpy(m_heap, src, m_length);
			m_heap[m_length] = '\0';
		}
	} else {
		memcpy(m_inline, src, m_length);
		m_inline[m_length] = '\0';
		m_capacity = 15;
	}
}

SwStringBuf::~SwStringBuf()
{
	if (!isInline())
		delete[] m_heap;
}

SwStringBuf *SwStringBuf::clone() const
{
	return new (std::nothrow) SwStringBuf(m_capacity, data(), m_length);
}

void SwStringBuf::assign(const char *src, size_t len)
{
	m_length = len;
	if (isInline() && m_length <= 15) {
		memcpy(m_inline, src, m_length);
		m_inline[m_length] = '\0';
	} else {
		if (m_length > m_capacity) {
			if (!isInline())
				delete[] m_heap;
			m_capacity = m_length;
			m_heap = new (std::nothrow) char[m_capacity + 1];
		}
		if (m_heap != NULL) {
			memcpy(m_heap, src, m_length);
			m_heap[m_length] = '\0';
		}
	}
}
