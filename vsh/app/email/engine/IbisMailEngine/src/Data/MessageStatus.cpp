#include "MessageStatus.h"
#include "../Utility/StringBase.h"
#include <stddef.h>

EmailMessageStatus::EmailMessageStatus()
	: accountId(-1)
	, folderId(0)
	, messageId(-1)
	, uid(NULL)
	, sortKey(NULL)
	, flags(0)
{
}

EmailMessageStatus::~EmailMessageStatus()
{
	if (uid) {
		delete uid;
		uid = NULL;
	}
	if (sortKey) {
		delete sortKey;
		sortKey = NULL;
	}
}
