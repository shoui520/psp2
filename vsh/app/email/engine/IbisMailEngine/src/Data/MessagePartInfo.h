#pragma once

#include "../Utility/Object.h"

class EmailMessagePartInfo : public IbisObject {
public:
	EmailMessagePartInfo();
	virtual ~EmailMessagePartInfo();

	void SetData(IbisObject *value)
	{
		if (data)
			delete data;
		data = value;
	}

	int updateType;
	int index;
	int count;
	int version;
	IbisObject *data;
};
