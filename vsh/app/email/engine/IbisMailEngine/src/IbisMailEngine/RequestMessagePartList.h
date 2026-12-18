#pragma once

#include "EventRequest.h"

class RequestMessagePartList : public EventRequest {
public:
	explicit RequestMessagePartList(int sequenceId);
	virtual ~RequestMessagePartList();
	virtual bool Execute(EventListener *listener);
	virtual bool CheckParameter(EventListener *listener);
	virtual void OnCancel() {}
	virtual void ClearParameter();

	int m_accountId;
	int m_folderId;
	int m_messageId;
};
