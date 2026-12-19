#pragma once

#include "EventRequest.h"

class StringBase;

class RequestMessageBodyLine : public EventRequest {
public:
	explicit RequestMessageBodyLine(int sequenceId);
	virtual ~RequestMessageBodyLine();
	virtual bool Execute(EventListener *listener);
	virtual bool CheckParameter(EventListener *listener);
	virtual void OnCancel() {}
	virtual void ClearParameter();

	int m_accountId;
	int m_folderId;
	int m_messageId;
	int m_offset;
	int m_length;

private:
	int GetPartInfo();

	StringBase *m_charset;
	StringBase *m_filePath;
};
