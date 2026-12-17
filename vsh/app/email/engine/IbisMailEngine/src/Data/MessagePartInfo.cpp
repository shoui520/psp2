#include "MessagePartInfo.h"
#include <stddef.h>

EmailMessagePartInfo::EmailMessagePartInfo()
	: accountId(0)
	, folderId(0)
	, messageId(0)
	, partId(0)
	, payload(NULL)
{
}

EmailMessagePartInfo::~EmailMessagePartInfo()
{
	if (payload) {
		delete payload;
		payload = NULL;
	}
}
