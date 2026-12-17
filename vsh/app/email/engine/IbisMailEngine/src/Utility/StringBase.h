#pragma once

#include "Object.h"

class StringBase : public IbisObject {
public:
	StringBase();
	explicit StringBase(const char *text, int length = -1);
	explicit StringBase(const StringBase *source);
	virtual ~StringBase();
	virtual bool Equals(const IbisObject *other) const;

	void Clear();
	void Append(const char *text, int length = -1);
	char *GetBuffer();
	const char *GetString() const;
	unsigned int GetHashCode() const;

private:
	char *Resize(int size);
	char *m_buffer;
	int m_length;
	int m_capacity;
	mutable unsigned int m_hash;
};
