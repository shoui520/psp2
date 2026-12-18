#pragma once

#include "../Utility/StringBase.h"
#include "EventRequest.h"

class EventResultBase : public IbisObject {
public:
	EventResultBase(int sequence, int event);
	EventResultBase(int sequence, int event, IbisObject *data);
	EventResultBase(int sequence, int event, int code, int detail, const char *message,
			const char *file, int line);
	virtual ~EventResultBase();
	bool IsError() const;
	virtual StringBase *ToString() const;

	void SetResult(IbisObject *value)
	{
		if (result)
			delete result;
		result = value;
	}

	int sequenceId;
	int eventId;
	int error;
	int errorDetail;
	StringBase *errorMessage;
	IbisObject *result;
	EmailConsoleInfo *consoleInfo;
	const char *sourceFile;
	int sourceLine;
};
