#include "MessageStatus.h"
#include <stddef.h>

EmailMessageStatus::EmailMessageStatus()
	: accountId(-1)
	, folderId(0)
	, messageId(-1)
	, uid(NULL)
	, extra(NULL)
	, flags(0)
{
}

EmailMessageStatus::~EmailMessageStatus()
{
	if (uid) {
		delete uid;
		uid = NULL;
	}
	if (extra) {
		delete extra;
		extra = NULL;
	}
}
