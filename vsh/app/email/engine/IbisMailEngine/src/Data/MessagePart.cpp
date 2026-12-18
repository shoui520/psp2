#include "MessagePart.h"
#include <stddef.h>

EmailMessagePart::EmailMessagePart()
	: accountId(-1)
	, folderId(-1)
	, messageId(-1)
	, partId(-1)
	, type(-1)
	, section(NULL)
	, contentType(NULL)
	, charset(NULL)
	, encoding(NULL)
	, fileName(NULL)
	, contentId(NULL)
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
	if (charset) {
		delete charset;
		charset = NULL;
	}
	if (encoding) {
		delete encoding;
		encoding = NULL;
	}
	if (fileName) {
		delete fileName;
		fileName = NULL;
	}
	if (contentId) {
		delete contentId;
		contentId = NULL;
	}
	if (filePath) {
		delete filePath;
		filePath = NULL;
	}
}
