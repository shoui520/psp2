#pragma once

#include "../Utility/Object.h"

class EmailServerCheckResult : public IbisObject {
public:
	EmailServerCheckResult();
	virtual ~EmailServerCheckResult();

	int sslType;
	int authType;
};
