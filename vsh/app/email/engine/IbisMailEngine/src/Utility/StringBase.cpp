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
