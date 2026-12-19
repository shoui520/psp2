#pragma once

#include "../Utility/Object.h"
#include "ProtocolBase.h"

class ImapFetchInputStream;
class ImapSelectResult;
class ImapStatusResult;
struct ImapUidList;
class Pop3UidlInputStream;
class ProtocolInputStream;
class EmailFolder;
class ImapListInputStream;
class ReceiveClientBase;
class SocketEventListener;
class SqliteDatabase;
class StringBase;
class IbisInteger;
template <typename T> class IbisPointerVector;
template <typename K, typename V> class IbisHashtable;

struct Pop3UidlEntry {
	Pop3UidlEntry()
		: msgNum(0)
		, uid(NULL)
	{
	}
	~Pop3UidlEntry()
	{
		msgNum = 0;
		if (uid) {
			delete uid;
			uid = NULL;
		}
	}

	int msgNum;
	StringBase *uid;
};

class MailReceiveManager : public IbisObject {
public:
	MailReceiveManager();
	virtual ~MailReceiveManager();

	int Disconnect();
	StringBase *GetServerMessage() const;
	int Connect(int accountId, const char *host, int protocolType, int port, const char *user,
		    const char *password, const char *pathPrefix, int useSsl, int useStartTls,
		    int authType, SocketEventListener *listener);

	ReceiveClientBase *CreateReceiveClient(int accountId, int callbackContext, int *outError);
	ImapListInputStream *ImapList(int accountId, const char *reference, int *outError);
	ImapStatusResult *GetImapFolderStatus(int accountId, const char *mailbox, const char *items, int *outError);
	void GetImapFolderStatusList(int accountId, IbisPointerVector<EmailFolder> *folders, const char *items, int *outError);
	ImapSelectResult *SelectImapFolder(int accountId, const char *mailbox, int *outError);
	ImapFetchInputStream *Fetch(int accountId, const char *mailbox, const char *seqSet,
				    const char *items, int *outError);
	ImapFetchInputStream *UidFetch(int accountId, const char *mailbox, const char *uidSet,
				       const char *items, int *outError);
	ImapUidList *UidSearch(int accountId, const char *mailbox, const char *criteria, int *outError);
	int GetPop3MessageCount(int accountId, int unused, int *outCount);
	int Pop3Uidl(int accountId, int msgNum, Pop3UidlInputStream **outStream);
	int Pop3UidlSingle(int accountId, int msgNum, IbisPointerVector<Pop3UidlEntry> *outList);
	int Pop3UidlList(int accountId, IbisPointerVector<Pop3UidlEntry> *outList);
	int Pop3Retr(int accountId, int msgNum, ProtocolInputStream **outStream);
	int Pop3Dele(int accountId, int msgNum);
	int IsReceivedUid(int accountId, SqliteDatabase *db, StringBase *messageUid);
	int Pop3GetMessageUid(int accountId, SqliteDatabase *db, int msgNum, StringBase **outUid);
	bool CloseImapMailbox(int accountId, int *outError);
	int ImapUidStore(int accountId, const char *mailbox, const char *uidSet, int flagOp,
			 int *outError);
	int ImapAppend(int accountId, const char *mailbox, const char *flags, const char *headers,
		       IbisPointerVector<IbisObject> *parts, StringBase *boundary,
		       StringBase *outAppendUid);
	int ImapUidCopy(int accountId, const char *mailbox, const char *uidSet,
			const char *destMailbox,
			IbisHashtable<IbisInteger, IbisInteger> **outUidMap);

	int GetAccountId() const { return m_accountId; }
	int GetProtocolType() const { return m_protocolType; }
	ProtocolBase *GetProtocol() const { return m_protocol; }
	bool IsConnected(int accountId) const
	{
		return m_accountId == accountId && m_protocol != NULL &&
		       m_protocol->m_socket != NULL && m_protocol->m_recvStopped != true;
	}

private:
	void SaveServerMessage()
	{
		if (m_protocol->GetServerMessage()) {
			if (m_serverMessage) {
				delete m_serverMessage;
				m_serverMessage = NULL;
			}
			m_serverMessage = new StringBase(m_protocol->GetServerMessage()->GetString(), -1);
		}
	}

	int m_accountId;
	int m_protocolType;
	ProtocolBase *m_protocol;
	StringBase *m_serverMessage;
};
