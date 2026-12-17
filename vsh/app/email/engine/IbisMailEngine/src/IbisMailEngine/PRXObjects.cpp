#include "EventResultBase.h"
#include "EventResult.h"
#include "../Data/Account.h"
#include "../Data/Attachment.h"
#include "../Data/BaseSetting.h"
#include "../Data/DraftMessage.h"
#include "../Data/Folder.h"
#include "../Data/Message.h"
#include "../Data/MessageBody.h"
#include "../Data/MessagePart.h"
#include "../Data/MessagePartInfo.h"
#include "../Data/MessageStatus.h"
#include "../Data/ServerCheckResult.h"
#include "../Data/SmtpInfo.h"
#include "../Utility/Integer.h"
#include "../Utility/List.h"
#include "../Utility/StringBase.h"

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

class SceEmailReceiveProgressResult : public ReceiveProgressResult {
public:
	virtual ~SceEmailReceiveProgressResult();
};

SceEmailReceiveProgressResult::~SceEmailReceiveProgressResult()
{
}

class SceEmailSendProgressResult : public SendProgressResult {
public:
	virtual ~SceEmailSendProgressResult();
};

SceEmailSendProgressResult::~SceEmailSendProgressResult()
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

class SceEmailFolder : public EmailFolder {
public:
	virtual ~SceEmailFolder();
};

SceEmailFolder::~SceEmailFolder()
{
}

class SceEmailInteger : public IbisInteger {
public:
	virtual ~SceEmailInteger();
};

SceEmailInteger::~SceEmailInteger()
{
}

class SceEmailList : public IbisList {
public:
	virtual ~SceEmailList();
};

SceEmailList::~SceEmailList()
{
}

class SceEmailMessagePartInfo : public EmailMessagePartInfo {
public:
	virtual ~SceEmailMessagePartInfo();
};

SceEmailMessagePartInfo::~SceEmailMessagePartInfo()
{
}

class SceEmailMessageStatus : public EmailMessageStatus {
public:
	virtual ~SceEmailMessageStatus();
};

SceEmailMessageStatus::~SceEmailMessageStatus()
{
}

class SceEmailDraftMessage : public EmailDraftMessage {
public:
	virtual ~SceEmailDraftMessage();
};

SceEmailDraftMessage::~SceEmailDraftMessage()
{
}

class SceEmailMessage : public EmailMessage {
public:
	virtual ~SceEmailMessage();
};

SceEmailMessage::~SceEmailMessage()
{
}

class SceEmailMessagePart : public EmailMessagePart {
public:
	virtual ~SceEmailMessagePart();
};

SceEmailMessagePart::~SceEmailMessagePart()
{
}

class SceEmailServerCheckResult : public EmailServerCheckResult {
public:
	virtual ~SceEmailServerCheckResult();
};

SceEmailServerCheckResult::~SceEmailServerCheckResult()
{
}

class SceEmailBaseSetting : public EmailBaseSetting {
public:
	virtual ~SceEmailBaseSetting();
};

SceEmailBaseSetting::~SceEmailBaseSetting()
{
}

class SceEmailSmtpInfo : public EmailSmtpInfo {
public:
	virtual ~SceEmailSmtpInfo();
};

SceEmailSmtpInfo::~SceEmailSmtpInfo()
{
}

class SceEmailString : public StringBase {
public:
	virtual ~SceEmailString();
};

SceEmailString::~SceEmailString()
{
}
