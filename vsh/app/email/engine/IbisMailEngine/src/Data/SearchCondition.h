#pragma once

#include "../Utility/StringBase.h"

struct EmailSearchTerm {
	EmailSearchTerm() : index(0), matchType(0), keyword() {}
	int index;
	int matchType;
	StringBase keyword;
};

class EmailSearchCondition : public IbisObject {
public:
	EmailSearchCondition();
	virtual ~EmailSearchCondition();

	void SetMatchType(int index, int matchType);
	int GetMatchType(int index) const;
	void AppendKeyword(int index, const char *text);
	const char *GetKeyword(int index) const;
	bool HasFlag(int mask) const;

	int mode;
	EmailSearchTerm terms[2];
	bool caseSensitive;
	bool includeSubfolders;
	bool unreadOnly;
	int activeMask;
};
