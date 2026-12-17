#include "EventResultBase.h"
#include "EventResult.h"
#include "../Data/Account.h"
#include "../Data/Attachment.h"
#include "../Data/MessageBody.h"

class SceEmailAccount : public EmailAccount {
public:
	virtual ~SceEmailAccount();
};

SceEmailAccount::~SceEmailAccount()
{
}

class SceEmailAttachment : public EmailAttachment {
public:
	SceEmailAttachment();
	virtual ~SceEmailAttachment();
};

SceEmailAttachment::SceEmailAttachment()
{
}

SceEmailAttachment::~SceEmailAttachment()
{
}

class SceEmailMessageBody : public MessageBody {
public:
	virtual ~SceEmailMessageBody();
};

SceEmailMessageBody::~SceEmailMessageBody()
{
}

class SceEmailEventResult : public EventResultBase {
public:
	virtual ~SceEmailEventResult();
};

SceEmailEventResult::~SceEmailEventResult()
{
}

class SceEmailMessageListInitResult : public MessageListInitResult {
public:
	virtual ~SceEmailMessageListInitResult();
};

SceEmailMessageListInitResult::~SceEmailMessageListInitResult()
{
}

class SceEmailMessageBufferIDList : public MessageBufferIDList {
public:
	virtual ~SceEmailMessageBufferIDList();
};

SceEmailMessageBufferIDList::~SceEmailMessageBufferIDList()
{
}

class SceEmailUpdateDateResult : public UpdateDateResult {
public:
	virtual ~SceEmailUpdateDateResult();
};

SceEmailUpdateDateResult::~SceEmailUpdateDateResult()
{
}
