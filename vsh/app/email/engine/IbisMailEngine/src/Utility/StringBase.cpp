#include "StringBase.h"
#include "List.h"
#include "../IbisMailEngine/PRXMain.h"
#include <libkernel/libkernel.h>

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

__attribute__((noinline)) StringBase::StringBase()
{
	m_type = StringType;
	m_buffer = NULL;
	m_length = 0;
	m_capacity = 0;
	m_hash = -1;
}

__attribute__((noinline)) StringBase::StringBase(const char *text, int length)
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

__attribute__((noinline)) StringBase::StringBase(const StringBase *source)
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

IbisVector *StringBase::Split(const char *delim) const
{
	IbisVector *vec = new IbisVector();
	if (!delim) {
		vec->Add(new StringBase(this));
		return vec;
	}
	int delimLen = static_cast<int>(email_strlen(delim));
	int pos = 0;
	if (delimLen > 0) {
		while (true) {
			int idx = IndexOf(delim, pos);
			if (idx < 0)
				break;
			vec->Add(new StringBase(m_buffer + pos, idx - pos));
			pos = idx + delimLen;
		}
	}
	vec->Add(new StringBase(m_buffer + pos, m_length - pos));
	return vec;
}

StringBase *StringBase::ValueOf(int value)
{
	char buf[32];
	sceClibSnprintf(buf, sizeof(buf), "%d", value);
	return new StringBase(buf);
}

StringBase *StringBase::ValueOf(unsigned int value)
{
	char buf[32];
	sceClibSnprintf(buf, sizeof(buf), "%u", value);
	return new StringBase(buf);
}

StringBase *StringBase::Substring(int start, int end) const
{
	if (start < 0)
		start = 0;
	if (end > m_length)
		end = m_length;
	if (start > end)
		return new StringBase("");
	return new StringBase(m_buffer + start, end - start);
}

StringBase *StringBase::Substring(int start) const
{
	int end = m_length;
	if (start < 0)
		start = 0;
	if (start > end)
		return new StringBase("");
	return new StringBase(m_buffer + start, end - start);
}

StringBase *StringBase::Replace(const char *target, const char *replacement) const
{
	if (!target || !replacement)
		return new StringBase(this);
	int targetLen = static_cast<int>(email_strlen(target));
	int replLen = static_cast<int>(email_strlen(replacement));
	StringBase *out = new StringBase();
	int searchPos = 0;
	int copyPos = 0;
	while (searchPos <= m_length) {
		int found = IndexOf(target, searchPos);
		if (found < 0)
			break;
		if (copyPos < found)
			out->Append(m_buffer + copyPos, found - copyPos);
		searchPos = found + targetLen + 1;
		copyPos = found + targetLen;
		if (replLen > 0)
			out->Append(replacement, replLen);
	}
	int totalLen = m_length;
	if (totalLen > copyPos)
		out->Append(m_buffer + copyPos, totalLen - copyPos);
	return out;
}

StringBase *StringBase::Trim() const
{
	if (!m_buffer)
		return new StringBase("");
	int start = 0;
	int end = m_length - 1;
	while (start <= end && m_buffer[start] <= 0x20)
		++start;
	while (end >= start && m_buffer[end] <= 0x20)
		--end;
	int stop = end + 1;
	if (start == stop)
		return new StringBase("");
	return Substring(start, stop);
}

StringBase *StringBase::TrimSpace() const
{
	if (!m_buffer)
		return new StringBase("");
	int start = 0;
	int end = m_length - 1;
	while (start <= end && m_buffer[start] == ' ')
		++start;
	while (end >= start && m_buffer[end] == ' ')
		--end;
	int stop = end + 1;
	if (start == stop)
		return new StringBase("");
	return Substring(start, stop);
}

StringBase *StringBase::ToUpperCase() const
{
	StringBase *out = new StringBase();
	int needed = m_length + 1;
	out->Clear();
	out->Resize(needed);
	if (!out->GetString())
		return NULL;
	int i = 0;
	while (i < m_length) {
		unsigned char c = static_cast<unsigned char>(m_buffer[i]);
		if (c <= 0x7Fu) {
			out->m_buffer[i] = static_cast<char>(emailToUpper(c));
			++i;
		} else if ((c & 0xE0) == 0xC0 && i + 1 < m_length && (m_buffer[i + 1] & 0xC0) == 0x80) {
			int cp = ((c & 0x1F) << 6) | (m_buffer[i + 1] & 0x3F);
			cp = emailToUpper(cp);
			out->m_buffer[i] = static_cast<char>(((cp >> 6) & 0x1F) | 0xC0);
			out->m_buffer[i + 1] = static_cast<char>((cp & 0x3F) | 0x80);
			i += 2;
		} else {
			out->m_buffer[i] = static_cast<char>(c);
			++i;
		}
	}
	out->m_buffer[i] = 0;
	return out;
}

StringBase *StringBase::ToLowerCase() const
{
	StringBase *out = new StringBase();
	int needed = m_length + 1;
	out->Clear();
	out->Resize(needed);
	if (!out->GetString())
		return NULL;
	int i = 0;
	while (i < m_length) {
		unsigned char c = static_cast<unsigned char>(m_buffer[i]);
		if (c <= 0x7Fu) {
			out->m_buffer[i] = static_cast<char>(emailToLower(c));
			++i;
		} else if ((c & 0xE0) == 0xC0 && i + 1 < m_length && (m_buffer[i + 1] & 0xC0) == 0x80) {
			int cp = ((c & 0x1F) << 6) | (m_buffer[i + 1] & 0x3F);
			cp = emailToLower(cp);
			out->m_buffer[i] = static_cast<char>(((cp >> 6) & 0x1F) | 0xC0);
			out->m_buffer[i + 1] = static_cast<char>((cp & 0x3F) | 0x80);
			i += 2;
		} else {
			out->m_buffer[i] = static_cast<char>(c);
			++i;
		}
	}
	out->m_buffer[i] = 0;
	return out;
}

StringBase *StringBase::SubstringByCount(int, int count) const
{
	int found = 0;
	for (int i = 0; i < m_length; ++i) {
		if (GetString()[i] == ',')
			++found;
		if (found == count)
			return Substring(0, i);
	}
	return new StringBase(this);
}

void StringBase::ConvertLfToCrLf(const unsigned char *src, unsigned char *dst, int srcLen, int *outLen)
{
	*outLen = 0;
	int segLen = 0;
	const unsigned char *segStart = src;
	for (int i = 0; i < srcLen; ++i) {
		if (segStart[segLen] == '\n') {
			if (segLen == 0) {
				dst[0] = '\r';
				dst[1] = '\n';
				dst += 2;
				*outLen += 2;
			} else if (segStart[segLen - 1] == '\r') {
				email_memcpy(dst, segStart, segLen + 1);
				dst += segLen + 1;
				*outLen += 1;
			} else {
				email_memcpy(dst, segStart, segLen);
				dst[segLen] = '\r';
				dst[segLen + 1] = '\n';
				dst += segLen + 2;
				*outLen += 2;
			}
			segStart += segLen + 1;
			segLen = 0;
		} else {
			++segLen;
			*outLen += 1;
		}
	}
	if (segLen != 0)
		email_memcpy(dst, segStart, segLen + 1);
}

bool StringBase::IsNumeric() const
{
	if (m_length <= 0)
		return false;
	for (int i = 0; i < m_length; ++i) {
		if (m_buffer[i] < '0' || m_buffer[i] > '9')
			return false;
	}
	return true;
}
