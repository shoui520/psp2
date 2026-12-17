#pragma once

#include "ProtocolBase.h"
#include "../Utility/Hashtable.h"
#include "../Utility/Integer.h"

struct ImapSelectResult {
	int exists;
	int recent;
};

class ImapProtocol;

class ImapListInputStream : public IbisInputStream {
public:
	ImapListInputStream(ImapProtocol *protocol, const char *tag)
		: m_protocol(protocol)
		, m_tag(new StringBase(tag, -1))
	{
	}

	virtual ~ImapListInputStream();
	virtual void Close();

private:
	ImapProtocol *m_protocol;
	StringBase *m_tag;
};

class ImapFetchInputStream : public IbisInputStream {
public:
	ImapFetchInputStream(ImapProtocol *protocol, const char *tag)
		: m_protocol(protocol)
		, m_tag(new StringBase(tag, -1))
		, m_extra(NULL)
	{
	}

	virtual ~ImapFetchInputStream();
	virtual void Close();

private:
	ImapProtocol *m_protocol;
	StringBase *m_tag;
	IbisObject *m_extra;
};

class ImapProtocol : public ProtocolBase {
public:
	ImapProtocol(const char *host, int port, const char *user, const char *password);
	ImapProtocol(const char *host, int port, const char *user, const char *password, const char *pathPrefix);
	virtual ~ImapProtocol();

	virtual int ReceiveGreeting();
	virtual int CheckStartTlsCapability();
	virtual int SendStartTls();
	virtual int Authenticate(int *outAuthResult);
	virtual int Quit();
	virtual int Noop(bool waitResponse);
	virtual void OnBeforeStartTls();
	virtual void ResetProtocolState();

	ImapListInputStream *List(const char *reference, int *outError);
	bool IsUntaggedLine(const StringBase *line);
	ImapSelectResult *SelectMailbox(const char *mailbox, int *outError);
	ImapSelectResult *Select(const char *mailbox, int *outError, bool useLock);
	bool CloseMailbox(int *outError, bool useLock);
	ImapFetchInputStream *Fetch(const char *mailbox, const char *seqSet, const char *items, int *outError);
	ImapFetchInputStream *UidFetch(const char *mailbox, const char *uidSet, const char *items, int *outError);
	int UidStore(const char *mailbox, const char *uidSet, int flagOp, int *outError, bool useLock);
	IbisInteger *ParseAppendUid(const StringBase *line);

private:
	StringBase *SendImapCommand(const char *command, StringBase **outTag);
	StringBase *FormatCurrentTag();
	StringBase *SendRawCommand(const char *command);
	int SendAuthChallenge(const char *mechanism, StringBase *outChallenge);
	int AuthLogin(int *outAuthResult);
	int AuthDigestMd5(int *outAuthResult);
	int AuthCramMd5(int *outAuthResult);
	int AuthPlain(int *outAuthResult);
	int SendId(IbisHashtable<StringBase, StringBase> *params);

	int m_tagCounter;
	StringBase *m_selectedMailbox;
	StringBase *m_pathPrefix;
};
