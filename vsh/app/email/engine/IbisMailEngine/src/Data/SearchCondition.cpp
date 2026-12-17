#include "SearchCondition.h"
#include "../IbisMailEngine/PRXMain.h"
#include <stddef.h>

EmailSearchCondition::EmailSearchCondition()
	: mode(0)
	, caseSensitive(false)
	, includeSubfolders(false)
	, unreadOnly(false)
	, activeMask(0)
{
	email_memset(terms, 0, sizeof(terms));
	terms[0].index = 0;
	terms[1].index = 1;
}

EmailSearchCondition::~EmailSearchCondition()
{
}

void EmailSearchCondition::SetMatchType(int index, int matchType)
{
	if (index == 0 || index == 1)
		terms[index].matchType = matchType;
}

int EmailSearchCondition::GetMatchType(int index) const
{
	if (index == 0 || index == 1)
		return terms[index].matchType;
	return 0;
}

void EmailSearchCondition::AppendKeyword(int index, const char *text)
{
	if ((index == 0 || index == 1) && text) {
		activeMask |= (1 << index);
		terms[index].keyword.Append(text);
	}
}

const char *EmailSearchCondition::GetKeyword(int index) const
{
	if (index == 0 || index == 1)
		return terms[index].keyword.GetString();
	return NULL;
}

bool EmailSearchCondition::HasFlag(int mask) const
{
	return (activeMask & mask) != 0;
}
