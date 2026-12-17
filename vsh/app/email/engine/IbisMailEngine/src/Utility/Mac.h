#pragma once

#include "Object.h"
#include "Mutex.h"
#include "StringBase.h"
#include "InputStream.h"
#include "ByteArrayOutputStream.h"

class IbisKey : public IbisObject {
public:
	virtual ~IbisKey() = 0;
	virtual const char *GetAlgorithm() = 0;

	StringBase *m_encoded;
};

class SecretKeySpec : public IbisKey {
public:
	SecretKeySpec(const char *data, int offset, int length, const char *algorithm);
	virtual ~SecretKeySpec();
	virtual const char *GetAlgorithm();
};

class IbisMac : public IbisObject {
public:
	IbisMac();
	virtual ~IbisMac();

	virtual void Init(IbisKey *key) { m_key = key; }
	virtual int Update(const char *data, int offset, int length) = 0;
	virtual int Update(IbisInputStream *stream) = 0;
	virtual int GetMacLength() = 0;
	virtual int DoFinal(char *out, int offset, int length) = 0;

	static IbisMac *GetInstance(const char *algorithm);

protected:
	IbisMutex *m_mutex;
	IbisKey *m_key;
};

class IbisHmacMd5 : public IbisMac {
public:
	IbisHmacMd5();
	virtual ~IbisHmacMd5();

	virtual int Update(const char *data, int offset, int length);
	virtual int Update(IbisInputStream *stream);
	virtual int GetMacLength();
	virtual int DoFinal(char *out, int offset, int length);

private:
	ByteArrayOutputStream *m_buffer;
	int m_error;
};
