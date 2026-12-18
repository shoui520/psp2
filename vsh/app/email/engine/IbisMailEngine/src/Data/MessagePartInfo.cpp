#include "MessagePartInfo.h"
#include <stddef.h>

EmailMessagePartInfo::EmailMessagePartInfo()
	: updateType(0)
	, index(0)
	, count(0)
	, version(0)
	, data(NULL)
{
}

EmailMessagePartInfo::~EmailMessagePartInfo()
{
	if (data) {
		delete data;
		data = NULL;
	}
}
