#pragma once

class IbisObject {
public:
	IbisObject();
	virtual ~IbisObject() = 0;
	virtual bool Equals(const IbisObject *other) const;

private:
	bool m_enabled;
	unsigned int m_state;
};
