#include "StringBase.h"
#include "../IbisMailEngine/PRXMain.h"

void StringBase::Clear()
{
	if (m_buffer)
		emailFree(m_buffer);
	m_buffer = NULL;
	m_length = 0;
	m_capacity = 0;
	m_hash = -1;
}

char *StringBase::Resize(int size)
{
	if (size < 0 || (size <= m_capacity && m_buffer)) {
		m_length = size - 1;
		return m_buffer;
	}

	int oldLength = m_length;
	int capacity = m_capacity;
	while (capacity <= size)
		capacity += 16;
	char *buffer = static_cast<char *>(emailRealloc(m_buffer, capacity));
	if (!buffer) {
		Clear();
		return NULL;
	}
	m_buffer = buffer;
	m_length = size - 1;
	m_capacity = capacity;
	email_memset(buffer + oldLength, 0, capacity - oldLength);
	m_hash = -1;
	return m_buffer;
}

StringBase::StringBase()
{
	m_type = StringType;
	m_buffer = NULL;
	m_length = 0;
	m_capacity = 0;
	m_hash = -1;
}

StringBase::StringBase(const char *text, int length)
{
	m_type = StringType;
	m_buffer = NULL;
	m_length = 0;
	m_capacity = 0;
	m_hash = -1;
	if (text) {
		if (length < 0) {
			length = 0;
			while (text[length])
				++length;
		}
		char *buffer = Resize(length + 1);
		if (buffer) {
			email_memcpy(buffer, text, length);
			buffer[length] = 0;
		}
	}
}

StringBase::StringBase(const StringBase *source)
{
	m_type = StringType;
	if (!source) {
		m_buffer = NULL;
		m_length = 0;
		m_capacity = 0;
		m_hash = -1;
		return;
	}
	const char *text = source->m_buffer;
	int length = source->m_length;
	m_buffer = NULL;
	m_length = 0;
	m_capacity = 0;
	m_hash = -1;
	if (text) {
		if (length < 0) {
			length = 0;
			while (text[length])
				++length;
		}
		char *buffer = Resize(length + 1);
		if (buffer) {
			email_memcpy(buffer, text, length);
			buffer[length] = 0;
		}
	}
}

StringBase::~StringBase()
{
	Clear();
}

void StringBase::Append(const char *text, int length)
{
	if (!text)
		return;
	int start = m_length;
	if (length < 0) {
		length = 0;
		while (text[length])
			++length;
	}
	char *buffer = Resize(start + length + 1);
	if (buffer) {
		email_memcpy(buffer + start, text, length);
		buffer[start + length] = 0;
	}
}

char *StringBase::GetBuffer()
{
	if (!m_buffer)
		Append("");
	return m_buffer;
}

__attribute__((noinline)) const char *StringBase::GetString() const
{
	if (!m_buffer)
		const_cast<StringBase *>(this)->Append("");
	return m_buffer;
}

unsigned int StringBase::GetHashCode() const
{
	if (m_hash != static_cast<unsigned int>(-1))
		return m_hash;
	if (!m_buffer)
		return 0;
	unsigned int hash = 0;
	for (const char *text = m_buffer; *text; ++text)
		hash = hash * 5 + static_cast<signed char>(*text);
	m_hash = hash;
	return hash;
}

bool StringBase::Equals(const IbisObject *other) const
{
	if (!other || other->m_type != StringType)
		return false;
	const StringBase *text = static_cast<const StringBase *>(other);
	if (text->m_length != m_length)
		return false;
	const char *buffer = m_buffer;
	const char *value = text->GetString();
	return email_memcmp(buffer, value, m_length) == 0;
}

bool StringBase::operator==(const StringBase &other) const
{
	if (!m_buffer || !other.GetString())
		return false;
	if (other.m_length != m_length)
		return false;
	const char *text = other.GetString();
	return email_memcmp(text, m_buffer, m_length) == 0;
}

char StringBase::CharAt(int index) const
{
	if (m_buffer && index >= 0 && index < m_length)
		return m_buffer[index];
	return 0;
}

void StringBase::Append(const StringBase *text)
{
	if (text) {
		const char *value = text->GetString();
		Append(value, text->m_length);
	}
}

void StringBase::Append(char value)
{
	Append(&value, 1);
}

__attribute__((noinline)) void StringBase::Insert(int index, const char *text, int length)
{
	if (!text)
		return;
	int oldLength = m_length;
	if (index < 0)
		index = 0;
	if (index > oldLength)
		index = oldLength;
	if (length < 0) {
		length = 0;
		while (text[length])
			++length;
	}

	char *buffer = Resize(oldLength + length + 1);
	if (buffer) {
		char *position = buffer + index;
		email_memmove(position + length, position, oldLength - index);
		email_memcpy(position, text, length);
		m_buffer[oldLength + length] = 0;
	}
}

void StringBase::Insert(int index, const StringBase *text)
{
	if (text) {
		const char *value = text->GetString();
		Insert(index, value, text->m_length);
	}
}

void StringBase::Insert(int index, char value)
{
	Insert(index, &value, 1);
}

bool StringBase::IsEmpty() const
{
	if (m_length <= 0)
		return true;
	return false;
}

bool StringBase::StartsWith(const char *prefix, int start) const
{
	if (!prefix || start < 0)
		return false;
	if (!m_buffer)
		return !*prefix;
	int length = email_strlen(prefix);
	if (length > m_length - start)
		return false;
	if (!length)
		return true;
	return email_memcmp(m_buffer + start, prefix, length) == 0;
}

bool StringBase::EndsWith(const char *suffix) const
{
	if (!suffix)
		return false;
	if (!m_buffer)
		return !*suffix;

	// Compare the trailing bytes of the shorter string against the longer one.
	int start = 0;
	int length = email_strlen(suffix);
	if (length >= m_length) {
		start = length - m_length;
		length = m_length;
	} else if (!length) {
		return true;
	}
	return email_memcmp(m_buffer + m_length - length, suffix + start, length) == 0;
}

bool StringBase::Equals(const char *text, int length) const
{
	if (!text)
		return false;
	if (length < 0)
		length = email_strlen(text);
	return length == m_length && email_memcmp(m_buffer, text, length) == 0;
}

bool StringBase::EqualsIgnoreCase(const char *text, int length) const
{
	if (!text)
		return false;
	if (length < 0)
		length = email_strlen(text);
	return length == m_length && email_strcasecmp(m_buffer, text) == 0;
}

int StringBase::IndexOf(const char *text, int start) const
{
	if (!text)
		return -1;
	if (start < 0)
		start = 0;
	if (start > m_length)
		start = m_length;
	int length = email_strlen(text);
	if (!length)
		return start;
	if (!m_buffer)
		return -1;
	for (int i = start; i <= m_length - length; ++i) {
		if (m_buffer[i] == *text && !email_memcmp(m_buffer + i, text, length))
			return i;
	}
	return -1;
}

int StringBase::LastIndexOf(const char *text, int start) const
{
	if (!text)
		return -1;
	int length = email_strlen(text);
	if (start < 0)
		start = m_length - length;
	if (start >= m_length - length)
		start = m_length - length;
	if (!length)
		return start;
	if (!m_buffer || length > m_length)
		return -1;
	for (int i = start; i >= 0; --i) {
		if (m_buffer[i] == *text && !email_memcmp(m_buffer + i, text, length))
			return i;
	}
	return -1;
}
