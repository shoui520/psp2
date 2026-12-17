#pragma once

#include "../Utility/Object.h"

class EmailBaseSetting : public IbisObject {
public:
	EmailBaseSetting();
	virtual ~EmailBaseSetting();

	int autoFetchInterval;
	int bccMe;
	int viewOrder;
	int unreadCountDisplay;
};
