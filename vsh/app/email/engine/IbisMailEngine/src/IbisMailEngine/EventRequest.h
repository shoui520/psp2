#pragma once

#include "../Utility/Object.h"


class EmailConsoleInfo : public IbisObject {
public:
	enum Kind {
		None = 0,
		SingleCounter = 1,
		MessageCounters = 2,
		AccountCounts = 4,
		AutoFetch = 5
	};

	EmailConsoleInfo();
	virtual ~EmailConsoleInfo();
	void AddCounter(int count);
	void AddMessageCounters(int first, int second, int third);
	void AddAccountCounts(int protocolOne, int protocolZero, int gmail, int yahoo);
	void SetAutoFetch(int setting);

	bool pending;
	Kind kind;
	int *values;
};
