#include "MessageBody.h"
#include <stddef.h>

MessageBody::MessageBody(const char *charset)
	: m_text(new StringBase)
	, m_charset(new StringBase(charset))
{
}

MessageBody::~MessageBody()
{
	if (m_text) {
		delete m_text;
		m_text = NULL;
	}
	if (m_charset) {
		delete m_charset;
		m_charset = NULL;
	}
}

const char *MessageBody::GetText() const
{
	return m_text->GetString();
}

void MessageBody::Append(const char *text, int length)
{
	m_text->Append(text, length);
}

int MessageBody::GetLength() const
{
	return m_text->m_length;
}

const char *MessageBody::GetCharset() const
{
	return m_charset ? m_charset->GetString() : "";
}
