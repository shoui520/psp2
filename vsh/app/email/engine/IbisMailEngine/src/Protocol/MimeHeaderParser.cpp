#include "MimeHeaderParser.h"
#include "ReceiveClientBase.h"

#include "../IbisMailEngine/PRXMain.h"

MimeHeaderParser::MimeHeaderParser(IbisInputStream *stream)
	: m_stream(new BufferedInputStream(stream, 1, false))
	, m_lineBuf(NULL)
	, m_lineCap(0)
	, m_lineLen(0)
	, m_bytesRead(0)
	, m_readBuf(NULL)
	, m_readBufCap(0)
	, m_readBufPos(0)
	, m_readBufLen(0)
{
}

MimeHeaderParser::~MimeHeaderParser()
{
	m_stream->Close();
	if (m_stream) {
		delete m_stream;
		m_stream = NULL;
	}
	if (m_lineBuf) {
		emailFree(m_lineBuf);
		m_lineBuf = NULL;
	}
	delete[] m_readBuf;
}

__attribute__((noinline)) int MimeHeaderParser::TerminateLine()
{
	if (!m_lineBuf || m_lineCap <= m_lineLen) {
		m_lineCap += 512;
		char *newBuf = (char *)emailRealloc(m_lineBuf, (SceSize)m_lineCap);
		if (!newBuf) {
			if (m_lineBuf) {
				emailFree(m_lineBuf);
				m_lineBuf = NULL;
			}
			m_lineCap = 0;
			m_lineLen = -1;
			return -1;
		}
		m_lineBuf = newBuf;
	}
	m_lineBuf[m_lineLen] = '\0';
	return m_lineLen;
}

int MimeHeaderParser::ReadHeaderLine()
{
	bool seenCrLf = false;
	bool firstChar = true;
	bool skippingFoldWs = false;

	if (m_lineBuf) {
		emailFree(m_lineBuf);
		m_lineBuf = NULL;
	}
	m_lineCap = 0;
	m_lineLen = 0;

	if (!m_readBuf) {
		for (int attempt = 0; attempt < 5 && !m_readBuf; ++attempt) {
			delete[] m_readBuf;
			int size = 78 >> attempt;
			m_readBuf = new char[size + 1];
			m_readBufCap = size;
		}
		if (!m_readBuf)
			return 0;
	}

	m_readBufPos = 0;
	m_readBufLen = 0;

	while (true) {
		int n = m_stream->Read(m_readBuf, 0, m_readBufCap);
		if (n <= 0) {
			m_bytesRead += m_readBufPos;
			return 0;
		}
		m_readBufPos = 0;
		m_readBufLen = n;

		while (m_readBufPos != m_readBufLen) {
			char ch = m_readBuf[m_readBufPos];
			++m_readBufPos;

			if (firstChar) {
				firstChar = false;
				if (ch == '.')
					continue;
			}

			if (ch == '\r' || ch == '\n') {
				seenCrLf = true;
				continue;
			}

			if (seenCrLf) {
				if (ch == ' ' || ch == '\t') {
					skippingFoldWs = true;
					seenCrLf = false;
					continue;
				}
				TerminateLine();
				m_stream->Unread(m_readBufLen - m_readBufPos + 1);
				return 0;
			}

			if (skippingFoldWs) {
				if (ch == ' ' || ch == '\t')
					continue;
				skippingFoldWs = false;
			}

			if (!m_lineBuf || m_lineCap <= m_lineLen) {
				m_lineCap += 512;
				char *newBuf = (char *)emailRealloc(m_lineBuf, (SceSize)m_lineCap);
				if (!newBuf) {
					if (m_lineBuf) {
						emailFree(m_lineBuf);
						m_lineBuf = NULL;
					}
					m_lineCap = 0;
					m_lineLen = 0;
					return 0;
				}
				m_lineBuf = newBuf;
			}
			m_lineBuf[m_lineLen] = ch;
			++m_lineLen;
			if (!m_lineBuf)
				return 0;
		}
	}
}

IbisHashtable<StringBase, StringBase> *MimeHeaderParser::ParseHeaders(int *outError)
{
	IbisHashtable<StringBase, StringBase> *headers = new IbisHashtable<StringBase, StringBase>();
	if (!m_stream || !outError)
		return headers;

	*outError = 0;
	while (true) {
		int err = ReadHeaderLine();
		if (err < 0) {
			*outError = err;
			if (headers)
				delete headers;
			return NULL;
		}
		if (m_lineLen == 0)
			break;

		int nameStart = -1;
		int nameEnd = -1;
		int colonPos = -1;
		for (int i = 0; i < m_lineLen; ++i) {
			char ch = m_lineBuf[i];
			if (ch == ':') {
				colonPos = i;
				break;
			}
			if (nameStart < 0 && ch != ' ' && ch != '\t')
				nameStart = i;
			if (ch != ' ' && ch != '\t')
				nameEnd = i;
		}

		if ((nameStart | nameEnd | colonPos) >= 0) {
			StringBase *rawName = new StringBase(m_lineBuf + nameStart, nameEnd - nameStart + 1);
			StringBase *rawValue = new StringBase(m_lineBuf + colonPos + 1, m_lineLen - colonPos - 1);
			if (rawName && rawValue) {
				StringBase *key = rawName->ToUpperCase();
				delete rawName;
				StringBase *val = rawValue->TrimSpace();
				delete rawValue;
				headers->Put(key, val);
			} else {
				if (rawValue)
					delete rawValue;
				if (rawName)
					delete rawName;
			}
		}
	}

	if (m_lineBuf) {
		emailFree(m_lineBuf);
		m_lineBuf = NULL;
	}
	m_lineCap = 0;
	m_lineLen = 0;
	return headers;
}

MimeHeaderParams *MimeHeaderParser::ParseHeaderParams(const StringBase *headerValue)
{
	MimeHeaderParams *result = new MimeHeaderParams();
	StringBase *upper = headerValue->ToUpperCase();
	const char *str = upper->GetString();
	int len = upper->GetLength();

	int semi = upper->IndexOf(";", 0);
	result->value = new StringBase(str, (semi < 0) ? len : semi);
	if (semi < 0) {
		if (upper)
			delete upper;
		return result;
	}

	int pos = semi + 1;
	while (true) {
		while (str[pos] == ' ' || str[pos] == '\t' || str[pos] == '\r' || str[pos] == '\n')
			++pos;

		int eq = upper->IndexOf("=", pos);
		if (eq < 0)
			break;

		StringBase *rawKey = new StringBase(str + pos, eq - pos);
		StringBase *key = rawKey->Trim();
		if (rawKey)
			delete rawKey;

		int valStart = eq + 1;
		while (str[valStart] == ' ' || str[valStart] == '\t' || str[valStart] == '\r' || str[valStart] == '\n')
			++valStart;

		int valEnd;
		if (str[valStart] == '"') {
			++valStart;
			valEnd = upper->IndexOf("\"", valStart);
			if (valEnd < 0) {
				if (key)
					delete key;
				break;
			}
		} else {
			valEnd = upper->IndexOf(";", valStart);
			if (valEnd < 0)
				valEnd = len;
			while (str[valEnd - 1] == ' ' || str[valEnd - 1] == '\t' || str[valEnd - 1] == '\r' || str[valEnd - 1] == '\n')
				--valEnd;
		}

		StringBase *rawVal = new StringBase(headerValue->GetString() + valStart, valEnd - valStart);
		StringBase *val = rawVal->Trim();
		if (rawVal)
			delete rawVal;

		StringBase *keyCopy = new StringBase(key->GetString(), -1);
		StringBase *upperKey = keyCopy->ToUpperCase();
		StringBase *valCopy = new StringBase(val->GetString(), -1);
		result->params->Put(upperKey, valCopy);

		int nextSemi = upper->IndexOf(";", valEnd);
		if (keyCopy)
			delete keyCopy;
		if (val)
			delete val;
		if (key)
			delete key;
		if (nextSemi < 0)
			break;
		pos = nextSemi + 1;
	}

	if (upper)
		delete upper;
	return result;
}

MimeContentType *MimeHeaderParser::ParseContentType(const StringBase *headerValue)
{
	MimeContentType *result = new MimeContentType();
	StringBase *upper = headerValue->ToUpperCase();
	const char *str = upper->GetString();
	int len = upper->GetLength();

	int semi = upper->IndexOf(";", 0);
	result->type = new StringBase(str, semi < 0 ? len : semi);
	if (semi < 0) {
		delete upper;
		return result;
	}

	int pos = semi + 1;
	for (;;) {
		while (str[pos] == ' ' || str[pos] == '\t' || str[pos] == '\r' || str[pos] == '\n')
			++pos;
		int eq = upper->IndexOf("=", pos);
		if (eq < 0)
			break;

		StringBase *rawKey = new StringBase(str + pos, eq - pos);
		StringBase *key = rawKey->Trim();
		delete rawKey;

		int valStart = eq + 1;
		while (str[valStart] == ' ' || str[valStart] == '\t' ||
		       str[valStart] == '\r' || str[valStart] == '\n')
			++valStart;

		int valEnd;
		if (str[valStart] == '"') {
			++valStart;
			valEnd = upper->IndexOf("\"", valStart);
			if (valEnd < 0) {
				delete key;
				break;
			}
		} else {
			valEnd = upper->IndexOf(";", valStart);
			if (valEnd < 0)
				valEnd = len;
			while (valEnd > valStart &&
			       (str[valEnd - 1] == ' ' || str[valEnd - 1] == '\t' ||
				str[valEnd - 1] == '\r' || str[valEnd - 1] == '\n'))
				--valEnd;
		}

		StringBase *rawVal = new StringBase(headerValue->GetString() + valStart, valEnd - valStart);
		StringBase *val = rawVal->Trim();
		delete rawVal;

		if (email_strcasecmp(key->GetString(), "CHARSET") == 0) {
			result->charset = val;
			val = NULL;
		}
		if (email_strcasecmp(key->GetString(), "NAME") == 0) {
			result->name = ReceiveClientBase::DecodeHeaderString(val);
		}
		if (email_strcasecmp(key->GetString(), "BOUNDARY") == 0) {
			result->boundary = val;
			val = NULL;
		}

		int nextSemi = upper->IndexOf(";", valEnd);
		delete val;
		delete key;
		if (nextSemi < 0)
			break;
		pos = nextSemi + 1;
	}

	delete upper;
	return result;
}
