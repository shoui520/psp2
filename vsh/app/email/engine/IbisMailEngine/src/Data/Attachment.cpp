#include "Attachment.h"
#include <stddef.h>

EmailAttachment::EmailAttachment()
	: mimeType(NULL)
	, fileName(NULL)
	, filePath(NULL)
	, partIndex(0)
{
}

EmailAttachment::EmailAttachment(const EmailAttachment *source)
	: mimeType(NULL)
	, fileName(NULL)
	, filePath(NULL)
	, partIndex(0)
{
	Set(source->mimeType, source->fileName, source->filePath, source->partIndex);
}

EmailAttachment::EmailAttachment(const StringBase *type, const StringBase *name, const StringBase *path, int index)
	: mimeType(NULL)
	, fileName(NULL)
	, filePath(NULL)
	, partIndex(0)
{
	Set(type, name, path, index);
}

void EmailAttachment::Set(const StringBase *type, const StringBase *name, const StringBase *path, int index)
{
	if (fileName) {
		delete fileName;
		fileName = NULL;
	}
	fileName = new StringBase(name);
	if (filePath) {
		delete filePath;
		filePath = NULL;
	}
	filePath = new StringBase(path);
	if (mimeType) {
		delete mimeType;
		mimeType = NULL;
	}
	if (!type)
		mimeType = new StringBase("application/octetstream");
	else
		mimeType = new StringBase(type);
	partIndex = index;
}

EmailAttachment::~EmailAttachment()
{
	if (mimeType) {
		delete mimeType;
		mimeType = NULL;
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
