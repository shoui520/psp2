#pragma once

#include "StringBase.h"

class IbisInteger : public IbisObject {
public:
	explicit IbisInteger(int value);
	virtual ~IbisInteger();

	bool EqualsValue(const IbisInteger *other) const;
	unsigned int GetHashCode() const { return (unsigned int)value; }
	bool operator==(const IbisInteger &other) const { return EqualsValue(&other); }
	static int ParseInt(const char *text, int length = -1);
	static StringBase *ToHexString(int value);

	int value;
};

class IbisLong {
public:
	static long long ParseLong(const char *text, int length = -1);
};
