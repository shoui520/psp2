#pragma once

class IbisObject {
public:
	IbisObject();
	virtual ~IbisObject() = 0;
	virtual bool Equals(const IbisObject *other) const;

private:
	friend class StringBase;
	enum { StringType = 2 };
	bool m_enabled;
	unsigned int m_type;
};
