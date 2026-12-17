#pragma once

#include "Object.h"

class IbisVector;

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
	int GetLength() const { return m_length; }
	unsigned int GetHashCode() const;
	bool operator==(const StringBase &other) const;
	char CharAt(int index) const;
	void Append(const StringBase *text);
	void Append(char value);
	void Insert(int index, const char *text, int length = -1);
	void Insert(int index, const StringBase *text);
	void Insert(int index, char value);
	bool IsEmpty() const;
	bool StartsWith(const char *prefix, int start = 0) const;
	bool EndsWith(const char *suffix) const;
	bool Equals(const char *text, int length = -1) const;
	bool EqualsIgnoreCase(const char *text, int length = -1) const;
	int IndexOf(const char *text, int start = 0) const;
	int LastIndexOf(const char *text, int start = -1) const;
	IbisVector *Split(const char *delim) const;
	static StringBase *ValueOf(int value);
	static StringBase *ValueOf(unsigned int value);
	StringBase *Substring(int start, int end) const;
	StringBase *Substring(int start) const;
	StringBase *Replace(const char *target, const char *replacement) const;
	StringBase *Trim() const;
	StringBase *TrimSpace() const;
	StringBase *ToUpperCase() const;
	StringBase *ToLowerCase() const;
	StringBase *SubstringByCount(int unused, int count) const;
	static void ConvertLfToCrLf(const unsigned char *src, unsigned char *dst, int srcLen, int *outLen);
	bool IsNumeric() const;

private:
	friend class MessageBody;
	char *Resize(int size);
	char *m_buffer;
	int m_length;
	int m_capacity;
	mutable unsigned int m_hash;
};
