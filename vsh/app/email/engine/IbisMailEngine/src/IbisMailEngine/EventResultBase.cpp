#include "EventResultBase.h"
#include <libkernel/libkernel.h>
#include <stddef.h>

EventResultBase::EventResultBase(int sequence, int event)
	: sequenceId(sequence), eventId(event), error(0), errorDetail(0), errorMessage(NULL)
	, result(NULL), consoleInfo(NULL), sourceFile(""), sourceLine(0)
{
}

EventResultBase::EventResultBase(int sequence, int event, IbisObject *data)
	: sequenceId(sequence), eventId(event), error(0), errorDetail(0), errorMessage(NULL)
	, result(data), consoleInfo(NULL), sourceFile(""), sourceLine(0)
{
}

EventResultBase::EventResultBase(int sequence, int event, int code, int detail, const char *message,
				 const char *file, int line)
	: sequenceId(sequence), eventId(event), error(code), errorDetail(detail), errorMessage(NULL)
{
	errorMessage = new StringBase(message);
	result = NULL;
	consoleInfo = NULL;
	sourceFile = file;
	sourceLine = line;
}

EventResultBase::~EventResultBase()
{
	if (result) {
		delete result;
		result = NULL;
	}
	if (errorMessage) {
		delete errorMessage;
		errorMessage = NULL;
	}
	if (consoleInfo) {
		delete consoleInfo;
		consoleInfo = NULL;
	}
}

bool EventResultBase::IsError() const
{
	return error != 0;
}

StringBase *EventResultBase::ToString() const
{
	char buffer[64];
	StringBase *text = new StringBase("EventResultBase:");
	sceClibSnprintf(buffer, sizeof(buffer), " SequenceID=%d", sequenceId);
	text->Append(buffer);
	sceClibSnprintf(buffer, sizeof(buffer), " EventID=%d", eventId);
	text->Append(buffer);
	text->Append("\n");
	if (error) {
		sceClibSnprintf(buffer, sizeof(buffer), "\tError=0x%08X\n", static_cast<unsigned int>(error));
		text->Append(buffer);
	}
	return text;
}
