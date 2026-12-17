#pragma once

#include "../Utility/StringBase.h"

class EmailAttachment : public IbisObject {
public:
	EmailAttachment();
	explicit EmailAttachment(const EmailAttachment *source);
	EmailAttachment(const StringBase *type, const StringBase *name, const StringBase *path, int index);
	virtual ~EmailAttachment();

	void Set(const StringBase *type, const StringBase *name, const StringBase *path, int index);

	StringBase *mimeType;
	StringBase *fileName;
	StringBase *filePath;
	int partIndex;
};
