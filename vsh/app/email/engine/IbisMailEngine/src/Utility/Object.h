#pragma once

class IbisObject {
public:
	IbisObject();
	virtual ~IbisObject() = 0;
	virtual bool Equals(const IbisObject *other) const;

protected:
	friend class IbisInteger;
	friend class StringBase;
	enum { IntegerType = 1, StringType = 2 };
	bool m_enabled;
	unsigned int m_type;
};
