#pragma once

#include "../Utility/BufferedInputStream.h"
#include "../Utility/Hashtable.h"
#include "../Utility/Object.h"
#include "../Utility/StringBase.h"

struct MimeContentType {
	MimeContentType()
		: type(NULL)
		, charset(NULL)
		, name(NULL)
		, boundary(NULL)
	{
	}

	StringBase *type;
	StringBase *charset;
	StringBase *name;
	StringBase *boundary;
};

struct MimeHeaderParams {
	MimeHeaderParams()
		: value(NULL)
		, params(new IbisHashtable<StringBase, StringBase>())
	{
	}

	StringBase *value;
	IbisHashtable<StringBase, StringBase> *params;
};

class MimeHeaderParser : public IbisObject {
public:
	explicit MimeHeaderParser(IbisInputStream *stream);
	virtual ~MimeHeaderParser();

	int TerminateLine();
	int ReadHeaderLine();
	IbisHashtable<StringBase, StringBase> *ParseHeaders(int *outError);
	static MimeContentType *ParseContentType(const StringBase *headerValue);
	static MimeHeaderParams *ParseHeaderParams(const StringBase *headerValue);

private:
	BufferedInputStream *m_stream;
	char *m_lineBuf;
	int m_lineCap;
	int m_lineLen;
	int m_bytesRead;
	char *m_readBuf;
	int m_readBufCap;
	int m_readBufPos;
	int m_readBufLen;
};
