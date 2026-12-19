#pragma once

#include "RequestMessageListSearch2.h"

class RequestMoreMessageListSearch2 : public RequestMessageListSearch2 {
public:
	explicit RequestMoreMessageListSearch2(int sequenceId);
	virtual ~RequestMoreMessageListSearch2();
	virtual bool Execute(EventListener *listener);
};
