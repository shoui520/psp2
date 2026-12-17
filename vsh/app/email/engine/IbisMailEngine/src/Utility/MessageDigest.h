#pragma once

#include "Object.h"
#include "Mutex.h"
#include "StringBase.h"
#include "InputStream.h"
#include <libmd5.h>

class IbisMessageDigest : public IbisObject {
public:
	IbisMessageDigest();
	virtual ~IbisMessageDigest();

	virtual int Update(const char *data, int offset, int length) = 0;
	virtual int Update(const StringBase *text) = 0;
	virtual int Update(IbisInputStream *stream) = 0;
	virtual int GetDigestLength() = 0;
	virtual int Digest(char *out, int offset, int length) = 0;

	static IbisMessageDigest *GetInstance(const char *algorithm);
	static int ToHexString(const unsigned char *src, int srcLen, char *dst, int dstOffset, int dstLen);

protected:
	IbisMutex *m_mutex;
};

class IbisMd5MessageDigest : public IbisMessageDigest {
public:
	IbisMd5MessageDigest();
	virtual ~IbisMd5MessageDigest();

	virtual int Update(const char *data, int offset, int length);
	virtual int Update(const StringBase *text);
	virtual int Update(IbisInputStream *stream);
	virtual int GetDigestLength();
	virtual int Digest(char *out, int offset, int length);

private:
	SceMd5Context *m_context;
	int m_error;
};
