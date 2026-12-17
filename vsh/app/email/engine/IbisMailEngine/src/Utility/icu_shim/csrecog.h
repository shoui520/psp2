#ifndef __CSRECOG_H
#define __CSRECOG_H

#include "unicode/uobject.h"

#if !UCONFIG_NO_CONVERSION

#include "inputext.h"

U_NAMESPACE_BEGIN

class CharsetRecognizer : public UMemory
{
public:
	virtual ~CharsetRecognizer();
	virtual const char *getName() const = 0;
	virtual const char *getLanguage() const;
	virtual int32_t match(InputText *textIn) = 0;
};

U_NAMESPACE_END

#endif
#endif
