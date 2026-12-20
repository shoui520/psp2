#pragma once

#include "../Utility/Object.h"
#include "EventRequest.h"

class StringBase;
template <typename T> class IbisPointerVector;

class AddressParser : public IbisObject {
public:
	AddressParser();
	virtual ~AddressParser();

	IbisPointerVector<ParsedAddress> *Parse(const StringBase *input);

private:
	int SkipFws();
	void SetComment(const StringBase *comment);
	void SetComments(IbisPointerVector<StringBase> *comments);
	char ParseQuotedPair();
	StringBase *ParseComment();
	int SkipCfws();
	StringBase *ParseAtom(bool *outHasDot, bool skipCfws);
	StringBase *ParseQuotedString(bool skipCfws);
	StringBase *ParseDomain(bool skipCfws);
	bool ParseAddrSpec(ParsedAddress *entry);
	bool ParseAngleAddr(ParsedAddress *entry, bool skipCfws);
	StringBase *ParsePhrase(bool *outIsQuoted);
	void ParseGroup(const StringBase *groupName);
	void ParseAddress();

	const StringBase *m_input;
	int m_currentChar;
	int m_pos;
	StringBase *m_pendingLocalPart;
	IbisPointerVector<ParsedAddress> *m_results;
	ParsedAddress *m_currentEntry;
	StringBase *m_comment;
};
