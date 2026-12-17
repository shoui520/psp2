#pragma once

#include "../Utility/StringBase.h"

class MessageBody : public IbisObject {
public:
	explicit MessageBody(const char *charset);
	virtual ~MessageBody();

	const char *GetText() const;
	void Append(const char *text, int length);
	int GetLength() const;
	const char *GetCharset() const;

private:
	StringBase *m_text;
	StringBase *m_charset;
};
