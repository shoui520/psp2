#include "AddressParser.h"
#include "../Protocol/ReceiveClientBase.h"
#include "../Utility/List.h"
#include "../Utility/StringBase.h"

static inline bool IsAtext(int ch)
{
	return (ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z') || (ch >= '0' && ch <= '9')
	       || ch == '!' || ch == '#' || ch == '$' || ch == '%' || ch == '&' || ch == '\''
	       || ch == '*' || ch == '+' || ch == '-' || ch == '/' || ch == '=' || ch == '?'
	       || ch == '^' || ch == '_' || ch == '`' || ch == '{' || ch == '|' || ch == '}'
	       || (ch >= 0x80 && ch <= 0xFF);
}

static inline int AdvanceChar(const StringBase *input, int &pos, int &cur)
{
	int nextPos = pos + 1;
	pos = nextPos;
	if (input != NULL && nextPos < input->GetLength()) {
		cur = (unsigned char)input->CharAt(nextPos);
	} else {
		if (input != NULL)
			pos = input->GetLength();
		cur = -1;
	}
	return cur;
}

int AddressParser::SkipFws()
{
	int count = 0;
	if (m_currentChar == ' ' || m_currentChar == '\t' || m_currentChar == '\r'
	    || m_currentChar == '\n') {
		count = 1;
		while (true) {
			AdvanceChar(m_input, m_pos, m_currentChar);
			if (m_currentChar != ' ' && m_currentChar != '\t' && m_currentChar != '\r'
			    && m_currentChar != '\n')
				break;
			++count;
		}
	}
	return count;
}

void AddressParser::SetComment(const StringBase *comment)
{
	if (comment == NULL)
		return;
	if (m_comment != NULL && m_comment->GetLength() > 0)
		return;
	if (m_comment == NULL) {
		m_comment = new StringBase(comment);
	} else if (comment->GetLength() > 0) {
		delete m_comment;
		m_comment = new StringBase(comment);
	}
}

void AddressParser::SetComments(IbisPointerVector<StringBase> *comments)
{
	if (comments == NULL)
		return;
	if (m_comment != NULL && m_comment->GetLength() > 0)
		return;
	for (int i = 0; i < comments->GetCount(); ++i)
		SetComment(comments->GetAt(i));
}

char AddressParser::ParseQuotedPair()
{
	if (m_currentChar != '\\')
		return (char)m_currentChar;

	AdvanceChar(m_input, m_pos, m_currentChar);
	if (m_currentChar == -1)
		return '\\';
	if ((m_currentChar >= 1 && m_currentChar <= 9) || m_currentChar == 11
	    || m_currentChar == 12 || (m_currentChar >= 14 && m_currentChar <= 127)
	    || (m_currentChar >= 128 && m_currentChar <= 255))
		return (char)m_currentChar;
	if (m_currentChar >= 0 && m_currentChar <= 127)
		return (char)m_currentChar;

	if (m_input != NULL && m_pos > 0) {
		--m_pos;
		m_currentChar = (unsigned char)m_input->CharAt(m_pos);
	} else {
		m_currentChar = 0;
	}
	return '\\';
}

StringBase *AddressParser::ParseComment()
{
	StringBase *result = new StringBase("", -1);
	if (m_currentChar != '(')
		return result;

	AdvanceChar(m_input, m_pos, m_currentChar);
	while (m_currentChar != -1 && m_currentChar != ')') {
		if (SkipFws() != 0)
			result->Append(' ');
		int start = m_pos;
		while (m_currentChar != -1 && m_currentChar != ')') {
			int ch = m_currentChar;
			bool isCtext = (ch == 11 || ch == 12 || (ch >= 14 && ch <= 31) || ch == 127
					|| (ch >= 128 && ch <= 255) || (ch >= 33 && ch <= 39)
					|| (ch >= 42 && ch <= 91) || (ch >= 93 && ch <= 126));
			if (!isCtext) {
				if (start < m_pos) {
					StringBase *sub = m_input != NULL
								  ? m_input->Substring(start, m_pos)
								  : new StringBase("", -1);
					result->Append(sub);
					start = m_pos + 1;
					delete sub;
				}
				if (ch == '\\') {
					result->Append(ParseQuotedPair());
					start = m_pos + 1;
				} else if (ch == '(') {
					result->Append('(');
					StringBase *nested = ParseComment();
					result->Append(nested);
					result->Append(')');
					start = m_pos + 1;
					delete nested;
				} else {
					break;
				}
			}
			AdvanceChar(m_input, m_pos, m_currentChar);
		}
		if (m_pos > start) {
			StringBase *sub = m_input != NULL ? m_input->Substring(start, m_pos)
							  : new StringBase("", -1);
			result->Append(sub);
			delete sub;
		}
	}
	if (m_currentChar == ')')
		AdvanceChar(m_input, m_pos, m_currentChar);
	return result;
}

int AddressParser::SkipCfws()
{
	IbisPointerVector<StringBase> *comments = new IbisPointerVector<StringBase>(false, true);
	int wsCount = 0;
	while (m_currentChar != -1 && m_currentChar != ',') {
		int ws = SkipFws();
		if (ws == 0 && m_currentChar != '(')
			break;
		wsCount += ws;
		if (m_currentChar == '(') {
			StringBase *comment = ParseComment();
			comments->Add(comment);
		}
	}
	SetComments(comments);
	delete comments;
	return wsCount;
}

StringBase *AddressParser::ParseAtom(bool *outHasDot, bool skipCfws)
{
	StringBase *result = new StringBase("", -1);
	if (skipCfws)
		SkipCfws();
	*outHasDot = false;
	if (!IsAtext(m_currentChar))
		return result;

	int start = m_pos;
	while (IsAtext(m_currentChar) || m_currentChar == '.') {
		if (m_currentChar == '.')
			*outHasDot = true;
		AdvanceChar(m_input, m_pos, m_currentChar);
	}
	if (m_pos > start) {
		StringBase *sub = m_input != NULL ? m_input->Substring(start, m_pos)
						  : new StringBase("", -1);
		delete result;
		result = sub;
	}
	if (skipCfws)
		SkipCfws();
	return result;
}

StringBase *AddressParser::ParseQuotedString(bool skipCfws)
{
	StringBase *result = new StringBase("", -1);
	if (skipCfws)
		SkipCfws();
	if (m_currentChar != '"')
		return result;

	AdvanceChar(m_input, m_pos, m_currentChar);
	while (m_currentChar != -1 && m_currentChar != '"') {
		if (SkipFws() != 0)
			result->Append(' ');
		int start = m_pos;
		while (m_currentChar != -1 && m_currentChar != '"') {
			int ch = m_currentChar;
			if (ch == '\\') {
				if (start < m_pos) {
					StringBase *sub = m_input != NULL
								  ? m_input->Substring(start, m_pos)
								  : new StringBase("", -1);
					result->Append(sub);
					delete sub;
				}
				result->Append(ParseQuotedPair());
				start = m_pos + 1;
			} else {
				bool isQtext = (ch == 11 || ch == 12 || (ch >= 14 && ch <= 31)
						|| ch == 127 || (ch >= 128 && ch <= 255)
						|| ch == 33 || (ch >= 35 && ch <= 91)
						|| (ch >= 93 && ch <= 126));
				if (!isQtext)
					break;
			}
			AdvanceChar(m_input, m_pos, m_currentChar);
		}
		if (m_pos > start) {
			StringBase *sub = m_input != NULL ? m_input->Substring(start, m_pos)
							  : new StringBase("", -1);
			result->Append(sub);
			delete sub;
		}
	}
	if (m_currentChar == '"')
		AdvanceChar(m_input, m_pos, m_currentChar);
	if (skipCfws)
		SkipCfws();
	return result;
}

StringBase *AddressParser::ParseDomain(bool skipCfws)
{
	StringBase *result = NULL;
	if (skipCfws)
		SkipCfws();

	if (m_currentChar == '[') {
		result = new StringBase("", -1);
		result->Append('[');
		bool inLiteral = true;
		while (inLiteral && m_currentChar != -1 && m_currentChar != ',') {
			if (SkipFws() != 0)
				result->Append(' ');
			int start = m_pos + 1;
			while (true) {
				AdvanceChar(m_input, m_pos, m_currentChar);
				int ch = m_currentChar;
				if (ch == ']') {
					inLiteral = false;
					break;
				}
				bool isDtext = (ch == 11 || ch == 12 || (ch >= 14 && ch <= 31)
						|| ch >= 127 || (ch >= 33 && ch <= 90)
						|| ch >= 94);
				if (!isDtext) {
					if (start < m_pos) {
						StringBase *sub =
							m_input != NULL
								? m_input->Substring(start, m_pos)
								: new StringBase("", -1);
						result->Append(sub);
						start = m_pos + 1;
						delete sub;
					}
					if (ch == '\\') {
						result->Append(ParseQuotedPair());
						start = m_pos + 1;
					} else {
						break;
					}
				}
			}
			if (m_pos > start) {
				StringBase *sub = m_input != NULL ? m_input->Substring(start, m_pos)
								  : new StringBase("", -1);
				result->Append(sub);
				delete sub;
			}
		}
		SkipFws();
		if (m_currentChar == ']') {
			result->Append(']');
			AdvanceChar(m_input, m_pos, m_currentChar);
		} else {
			result->Clear();
		}
		if (skipCfws)
			SkipCfws();
	} else {
		while (true) {
			bool hasDot = false;
			if (result != NULL) {
				StringBase *atom = ParseAtom(&hasDot, skipCfws);
				result->Append(atom);
				delete atom;
			} else {
				result = ParseAtom(&hasDot, skipCfws);
			}
			if (m_currentChar == -1 || m_currentChar == ',')
				break;
			if (m_currentChar == '.') {
				result->Append('.');
				AdvanceChar(m_input, m_pos, m_currentChar);
			} else if (SkipFws() != 0 && m_currentChar == '.') {
				result->Append('.');
				AdvanceChar(m_input, m_pos, m_currentChar);
			} else {
				break;
			}
		}
	}

	if (result == NULL)
		result = new StringBase("", -1);
	return result;
}

bool AddressParser::ParseAddrSpec(ParsedAddress *entry)
{
	if (entry == NULL)
		return false;

	StringBase *localPart = NULL;
	if (m_pendingLocalPart != NULL && m_pendingLocalPart->GetLength() > 0) {
		localPart = m_pendingLocalPart;
		m_pendingLocalPart = NULL;
	} else {
		if (m_pendingLocalPart != NULL) {
			delete m_pendingLocalPart;
			m_pendingLocalPart = NULL;
		}
		localPart = new StringBase("", -1);
	}

	while (m_currentChar != -1 && m_currentChar != ',' && m_currentChar != '@') {
		if (m_currentChar == '"') {
			localPart->Append('"');
			StringBase *qs = ParseQuotedString(true);
			localPart->Append(qs);
			localPart->Append('"');
			delete qs;
		} else if (m_currentChar == '.') {
			localPart->Append('.');
			AdvanceChar(m_input, m_pos, m_currentChar);
		} else {
			bool hasDot = false;
			StringBase *atom = ParseAtom(&hasDot, true);
			if (atom != NULL && atom->GetLength() > 0)
				localPart->Append(atom);
			delete atom;
			break;
		}
	}

	if (m_currentChar != '@') {
		if (m_pendingLocalPart != NULL)
			delete m_pendingLocalPart;
		m_pendingLocalPart = localPart;
		return false;
	}

	localPart->Append('@');
	AdvanceChar(m_input, m_pos, m_currentChar);
	if (m_currentChar == -1 || m_currentChar == ',') {
		if (m_pendingLocalPart != NULL)
			delete m_pendingLocalPart;
		m_pendingLocalPart = localPart;
		return false;
	}

	StringBase *domain = ParseDomain(true);
	if (domain != NULL && domain->GetLength() > 0) {
		localPart->Append(domain);
		entry->address = localPart;
		delete domain;
		return true;
	}

	if (m_pendingLocalPart != NULL)
		delete m_pendingLocalPart;
	m_pendingLocalPart = localPart;
	delete domain;
	return false;
}

bool AddressParser::ParseAngleAddr(ParsedAddress *entry, bool skipCfws)
{
	if (entry == NULL)
		return false;
	if (skipCfws)
		SkipCfws();
	if (m_currentChar != '<')
		return false;

	AdvanceChar(m_input, m_pos, m_currentChar);
	StringBase *route = new StringBase("", -1);
	while (m_currentChar != -1 && m_currentChar != ':') {
		SkipCfws();
		if (m_currentChar != '@')
			break;
		route->Append('@');
		AdvanceChar(m_input, m_pos, m_currentChar);
		if (m_currentChar == -1)
			break;
		if (m_currentChar == ',')
			continue;
		StringBase *dom = ParseDomain(true);
		route->Append(dom);
		SkipCfws();
		if (m_currentChar == ',') {
			route->Append(',');
			AdvanceChar(m_input, m_pos, m_currentChar);
		}
		delete dom;
	}

	if (m_currentChar == -1 || m_currentChar == ',') {
		delete route;
		return false;
	}
	if (m_currentChar == ':') {
		route->Append(':');
		AdvanceChar(m_input, m_pos, m_currentChar);
	}
	SkipCfws();
	bool ok = ParseAddrSpec(entry);
	if (route->GetLength() > 0) {
		if (entry->address != NULL) {
			entry->address->Insert(0, route);
		} else {
			entry->address = route;
			route = NULL;
		}
	}
	if (m_currentChar == '>')
		AdvanceChar(m_input, m_pos, m_currentChar);
	if (skipCfws)
		SkipCfws();
	delete route;
	return ok;
}

StringBase *AddressParser::ParsePhrase(bool *outIsQuoted)
{
	StringBase *result = new StringBase("", -1);
	bool isEmpty = true;
	int wsCount = 0;

	while (m_currentChar != -1 && m_currentChar != ':' && m_currentChar != '<'
	       && m_currentChar != ',') {
		if (m_currentChar == '"') {
			*outIsQuoted = true;
			StringBase *qs = ParseQuotedString(false);
			if (m_currentChar == '@') {
				if (m_pendingLocalPart != NULL)
					delete m_pendingLocalPart;
				m_pendingLocalPart = new StringBase("", -1);
				m_pendingLocalPart->Append('"');
				m_pendingLocalPart->Append(qs);
				m_pendingLocalPart->Append('"');
				break;
			}
			if (wsCount > 0)
				result->Append(' ');
			isEmpty = false;
			result->Append(qs);
			delete qs;
		} else {
			bool hasDot = false;
			StringBase *atom = ParseAtom(&hasDot, false);
			if (atom != NULL && atom->GetLength() > 0) {
				if (m_currentChar == '@') {
					if (m_pendingLocalPart != NULL)
						delete m_pendingLocalPart;
					m_pendingLocalPart = atom;
					break;
				}
				if (wsCount > 0)
					result->Append(' ');
				isEmpty = false;
				result->Append(atom);
			}
			delete atom;
		}
		wsCount = SkipCfws();
	}

	if (isEmpty)
		*outIsQuoted = false;
	return result;
}

void AddressParser::ParseGroup(const StringBase *groupName)
{
	if (m_results == NULL)
		return;
	if (m_currentChar != ':') {
		AdvanceChar(m_input, m_pos, m_currentChar);
		return;
	}
	AdvanceChar(m_input, m_pos, m_currentChar);

	bool isFirst = true;
	ParsedAddress *lastEntry = NULL;

	while (m_currentChar != -1 && m_currentChar != ';') {
		ParsedAddress *entry = new ParsedAddress();
		bool isQuoted = false;
		SkipCfws();

		StringBase *phrase = NULL;
		if (m_currentChar == '<') {
			bool ok = ParseAngleAddr(entry, false);
			SkipCfws();
			if (ok) {
				entry->hasAddress = true;
				if (isFirst) {
					entry->groupName = new StringBase(groupName);
					isFirst = false;
				}
				if (m_comment != NULL)
					entry->displayName = ReceiveClientBase::DecodeHeaderString(m_comment);
				else
					entry->displayName = new StringBase("", -1);
				lastEntry = entry;
				m_results->Add(entry);
				if (m_comment != NULL) {
					delete m_comment;
					m_comment = NULL;
				}
				continue;
			}
			phrase = m_pendingLocalPart;
			m_pendingLocalPart = NULL;
		} else {
			while (!IsAtext(m_currentChar) && m_currentChar != '"' && m_currentChar != -1
			       && m_currentChar != ',') {
				int prevPos = m_pos;
				SkipCfws();
				if (prevPos == m_pos)
					AdvanceChar(m_input, m_pos, m_currentChar);
			}
			if (m_currentChar == -1) {
				delete entry;
				return;
			}
			if (m_currentChar == ',') {
				delete entry;
				continue;
			}
			phrase = ParsePhrase(&isQuoted);
		}

		if (m_currentChar == -1 || m_currentChar == ';') {
			delete phrase;
			delete entry;
			break;
		}
		if (m_currentChar == ',') {
			delete phrase;
			delete entry;
			continue;
		}

		bool ok = false;
		if (m_currentChar == '<') {
			ok = ParseAngleAddr(entry, false);
			if (ok)
				entry->hasAddress = true;
		} else {
			ok = ParseAddrSpec(entry);
		}

		if (ok) {
			if (isFirst)
				entry->groupName = new StringBase(groupName);
			if (phrase != NULL && phrase->GetLength() > 0) {
				entry->displayName = ReceiveClientBase::DecodeHeaderString(phrase);
				entry->hasDisplayName = isQuoted;
			} else if (m_comment != NULL) {
				entry->displayName = ReceiveClientBase::DecodeHeaderString(m_comment);
			} else {
				entry->displayName = new StringBase("", -1);
			}
			lastEntry = entry;
			m_results->Add(entry);
			entry = NULL;
			isFirst = false;
		}

		if (m_comment != NULL) {
			delete m_comment;
			m_comment = NULL;
		}
		SkipCfws();
		while (m_currentChar != -1 && m_currentChar != ',' && m_currentChar != ';') {
			int prevPos = m_pos;
			SkipCfws();
			if (prevPos == m_pos)
				AdvanceChar(m_input, m_pos, m_currentChar);
		}
		if (m_currentChar != ',') {
			delete phrase;
			delete entry;
			break;
		}
		AdvanceChar(m_input, m_pos, m_currentChar);
		delete phrase;
		delete entry;
	}

	if (m_currentChar == ';')
		AdvanceChar(m_input, m_pos, m_currentChar);
	if (lastEntry != NULL && !isFirst)
		lastEntry->groupName = new StringBase(groupName);
}

void AddressParser::ParseAddress()
{
	ParsedAddress *entry = new ParsedAddress();
	SkipCfws();
	if (m_currentChar == ',' || m_currentChar == -1) {
		delete entry;
		return;
	}

	bool isQuoted = false;
	StringBase *phrase = NULL;
	if (m_currentChar == '<') {
		bool ok = ParseAngleAddr(entry, true);
		SkipCfws();
		if (ok) {
			entry->hasAddress = true;
			if (m_comment != NULL)
				entry->displayName = ReceiveClientBase::DecodeHeaderString(m_comment);
			else
				entry->displayName = new StringBase("", -1);
			m_results->Add(entry);
			if (m_comment != NULL) {
				delete m_comment;
				m_comment = NULL;
			}
			return;
		}
		phrase = m_pendingLocalPart;
		m_pendingLocalPart = NULL;
	} else {
		while (!IsAtext(m_currentChar) && m_currentChar != '"' && m_currentChar != -1
		       && m_currentChar != ',') {
			int prevPos = m_pos;
			SkipCfws();
			if (prevPos == m_pos)
				AdvanceChar(m_input, m_pos, m_currentChar);
		}
		if (m_currentChar == -1 || m_currentChar == ',') {
			delete entry;
			return;
		}
		phrase = ParsePhrase(&isQuoted);
	}

	bool ok = false;
	switch (m_currentChar) {
	case -1:
	case ',':
		delete phrase;
		delete entry;
		return;
	case ':':
		if (m_comment != NULL) {
			delete m_comment;
			m_comment = NULL;
		}
		ParseGroup(phrase);
		break;
	case '<':
		ok = ParseAngleAddr(entry, true);
		if (ok)
			entry->hasAddress = true;
		break;
	default:
		ok = ParseAddrSpec(entry);
		break;
	}

	if (ok) {
		if (phrase != NULL && phrase->GetLength() > 0) {
			entry->displayName = ReceiveClientBase::DecodeHeaderString(phrase);
			entry->hasDisplayName = isQuoted;
		} else if (m_comment != NULL && m_comment->GetLength() > 0) {
			entry->displayName = ReceiveClientBase::DecodeHeaderString(m_comment);
		} else {
			entry->displayName = new StringBase("", -1);
		}
		ParsedAddress *added = entry;
		entry = NULL;
		m_results->Add(added);
	}

	while (m_currentChar != -1 && m_currentChar != ',') {
		int prevPos = m_pos;
		SkipCfws();
		if (prevPos == m_pos)
			AdvanceChar(m_input, m_pos, m_currentChar);
	}

	if (m_comment != NULL) {
		delete m_comment;
		m_comment = NULL;
	}
	delete phrase;
	delete entry;
}

AddressParser::AddressParser()
	: m_input(NULL)
	, m_currentChar(0)
	, m_pos(-1)
	, m_pendingLocalPart(NULL)
	, m_results(NULL)
	, m_currentEntry(NULL)
	, m_comment(NULL)
{
	m_pendingLocalPart = new StringBase("", -1);
}

AddressParser::~AddressParser()
{
	if (m_pendingLocalPart != NULL) {
		delete m_pendingLocalPart;
		m_pendingLocalPart = NULL;
	}
	if (m_currentEntry != NULL) {
		delete m_currentEntry;
		m_currentEntry = NULL;
	}
	if (m_comment != NULL) {
		delete m_comment;
		m_comment = NULL;
	}
}

IbisPointerVector<ParsedAddress> *AddressParser::Parse(const StringBase *input)
{
	IbisPointerVector<ParsedAddress> *results = new IbisPointerVector<ParsedAddress>(false, true);
	if (input != NULL) {
		m_results = results;
		m_input = input;
		int pos = 0;
		while (true) {
			m_pos = pos;
			if (m_input != NULL && pos < m_input->GetLength()) {
				m_currentChar = (unsigned char)m_input->CharAt(pos);
			} else {
				m_pos = m_input->GetLength();
				m_currentChar = -1;
			}
			if (m_currentChar == -1)
				break;
			ParseAddress();
			pos = m_pos + 1;
		}
		m_input = NULL;
		m_results = NULL;
		if (m_currentEntry != NULL) {
			delete m_currentEntry;
			m_currentEntry = NULL;
		}
		if (m_comment != NULL) {
			delete m_comment;
			m_comment = NULL;
		}
	}
	return results;
}
