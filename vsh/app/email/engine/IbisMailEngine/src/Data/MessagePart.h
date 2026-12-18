#pragma once

#include "../Utility/StringBase.h"
#include <stddef.h>

class EmailMessagePart : public IbisObject {
public:
	EmailMessagePart();
	virtual ~EmailMessagePart();

	void SetFileName(const char *value)
	{
		if (fileName) {
			delete fileName;
			fileName = NULL;
		}
		fileName = new StringBase(value, -1);
	}
	void SetContentType(const char *value)
	{
		if (contentType) {
			delete contentType;
			contentType = NULL;
		}
		contentType = new StringBase(value, -1);
	}
	void SetFilePath(const char *value)
	{
		if (filePath) {
			delete filePath;
			filePath = NULL;
		}
		filePath = new StringBase(value, -1);
	}
	void SetContentId(const char *value)
	{
		if (contentId) {
			delete contentId;
			contentId = NULL;
		}
		contentId = new StringBase(value, -1);
	}
	void SetEncoding(const char *value)
	{
		if (encoding) {
			delete encoding;
			encoding = NULL;
		}
		encoding = new StringBase(value, -1);
	}
	void SetCharset(const char *value)
	{
		if (charset) {
			delete charset;
			charset = NULL;
		}
		charset = new StringBase(value, -1);
	}


	int accountId;
	int folderId;
	int messageId;
	int partId;
	int type;
	StringBase *section;
	StringBase *contentType;
	StringBase *charset;
	StringBase *encoding;
	StringBase *fileName;
	StringBase *contentId;
	StringBase *filePath;
	int downloadStatus;
};
