#pragma once

#include "../Utility/StringBase.h"
#include <stddef.h>

class SmtpPart : public IbisObject {
public:
	SmtpPart();
	virtual ~SmtpPart();

	StringBase *header;
	int partType;
	StringBase *contentType;
	StringBase *charset;
	StringBase *fileName;
	StringBase *filePath;
	StringBase *encoding;
};
