#include "SmtpPart.h"

SmtpPart::SmtpPart()
	: header(NULL)
	, partType(0)
	, contentType(NULL)
	, charset(NULL)
	, fileName(NULL)
	, filePath(NULL)
	, encoding(NULL)
{
}

SmtpPart::~SmtpPart()
{
	if (header) {
		delete header;
		header = NULL;
	}
	if (contentType) {
		delete contentType;
		contentType = NULL;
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
	if (encoding) {
		delete encoding;
		encoding = NULL;
	}
}
