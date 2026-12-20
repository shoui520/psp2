#pragma once

#include "../Utility/StringBase.h"
#include <stddef.h>

class SmtpPart : public IbisObject {
public:
	SmtpPart();
	virtual ~SmtpPart();

	__attribute__((noinline)) void SetHeader(const char *s, int len)
	{
		if (header != NULL) {
			delete header;
			header = NULL;
		}
		header = new StringBase(s, len);
	}
	__attribute__((noinline)) void SetContentType(const char *s, int len)
	{
		if (contentType != NULL) {
			delete contentType;
			contentType = NULL;
		}
		contentType = new StringBase(s, len);
	}
	__attribute__((noinline)) void SetCharset(const char *s, int len)
	{
		if (charset != NULL) {
			delete charset;
			charset = NULL;
		}
		charset = new StringBase(s, len);
	}
	__attribute__((noinline)) void SetFileName(const char *s, int len)
	{
		if (fileName != NULL) {
			delete fileName;
			fileName = NULL;
		}
		fileName = new StringBase(s, len);
	}
	__attribute__((noinline)) void SetFilePath(const char *s, int len)
	{
		if (filePath != NULL) {
			delete filePath;
			filePath = NULL;
		}
		filePath = new StringBase(s, len);
	}

	StringBase *header;
	int partType;
	StringBase *contentType;
	StringBase *charset;
	StringBase *fileName;
	StringBase *filePath;
	StringBase *encoding;
};
