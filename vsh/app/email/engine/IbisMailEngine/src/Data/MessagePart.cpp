#include "MessagePart.h"
#include <stddef.h>

EmailMessagePart::EmailMessagePart()
	: accountId(-1)
	, folderId(-1)
	, messageId(-1)
	, partId(-1)
	, size(-1)
	, section(NULL)
	, contentType(NULL)
	, contentId(NULL)
	, encoding(NULL)
	, charset(NULL)
	, fileName(NULL)
	, filePath(NULL)
	, downloadStatus(0)
{
}

EmailMessagePart::~EmailMessagePart()
{
	if (section) {
		delete section;
		section = NULL;
	}
	if (contentType) {
		delete contentType;
		contentType = NULL;
	}
	if (contentId) {
		delete contentId;
		contentId = NULL;
	}
	if (encoding) {
		delete encoding;
		encoding = NULL;
	}
	if (charset) {
		delete charset;
		charset = NULL;
	}
	if (fileName) {
		delete fileName;
		fileName = NULL;
	}
	if (filePath) {
		delete filePath;
		filePath = NULL;
	}
}
