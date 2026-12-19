#pragma once

#include "ProtocolBase.h"
#include "../Utility/Hashtable.h"
#include "../Utility/Integer.h"

class EmailFolder;

struct ImapSelectResult {
	int exists;
	int recent;
};

struct ImapStatusResult {
	ImapStatusResult();
	ImapStatusResult(const StringBase *line, int literalLen);

	~ImapStatusResult()
	{
		if (uidValidity) {
			delete uidValidity;
			uidValidity = NULL;
		}
	}

	StringBase *uidValidity;
	int unseen;
};

struct ImapUidList {
	ImapUidList()
		: uids(NULL)
		, count(0)
	{
	}

	~ImapUidList()
	{
		if (uids) {
			delete[] uids;
			uids = NULL;
		}
		count = 0;
	}

	int *uids;
	int count;
};

struct ImapListEntry {
	ImapListEntry()
		: name(NULL)
		, delimiter(NULL)
		, attributes(NULL)
	{
	}

	~ImapListEntry()
	{
		if (name) {
			delete name;
			name = NULL;
		}
		if (delimiter) {
			delete delimiter;
			delimiter = NULL;
		}
		if (attributes) {
			delete attributes;
			attributes = NULL;
		}
	}

	StringBase *name;
	StringBase *delimiter;
	StringBase *attributes;
};

class ImapProtocol;
class RequestBase;

struct ImapFetchResponse {
	ImapFetchResponse()
		: seqNum(0)
		, uid(NULL)
		, flags(NULL)
		, header(NULL)
		, body(NULL)
	{
	}

	virtual ~ImapFetchResponse()
	{
		if (uid) {
			delete uid;
			uid = NULL;
		}
		if (flags) {
			delete flags;
			flags = NULL;
		}
		if (header) {
			delete header;
			header = NULL;
		}
		if (body) {
			delete body;
			body = NULL;
		}
	}

	int seqNum;
	StringBase *uid;
	StringBase *flags;
	StringBase *header;
	StringBase *body;
};

struct ImapBodyStructurePart {
	enum MediaType {
		Text = 1,
		Image = 2,
		Message = 3,
		Other = 4
	};

	enum Subtype {
		Plain = 1,
		Html = 2,
		Rfc822 = 3,
		Gif = 4,
		Png = 5,
		Jpeg = 6,
		OtherSubtype = 7
	};

	ImapBodyStructurePart();
	~ImapBodyStructurePart();

	MediaType mediaType;
	Subtype subtype;
	StringBase *mimeType;
	IbisHashtable<StringBase, StringBase> *parameters;
	StringBase *contentId;
	StringBase *description;
	StringBase *encoding;
	int octets;
	int lines;
	unsigned int flags;
	StringBase *section;
	int partType;
	StringBase *fileName;
	StringBase *filePath;
};

class ImapListInputStream : public IbisInputStream {
public:
	ImapListInputStream(ImapProtocol *protocol, const char *tag)
		: m_protocol(protocol)
		, m_tag(new StringBase(tag, -1))
	{
	}

	virtual ~ImapListInputStream();
	virtual void Close();

	void ParseListLine(const StringBase *line, ImapListEntry *outEntry);
	ImapListEntry *ReadListEntry(int *outError);

private:
	ImapProtocol *m_protocol;
	StringBase *m_tag;
};

class ImapFetchInputStream : public IbisInputStream {
public:
	ImapFetchInputStream(ImapProtocol *protocol, const char *tag)
		: m_protocol(protocol)
		, m_tag(new StringBase(tag, -1))
		, m_preview(NULL)
	{
	}

	virtual ~ImapFetchInputStream();
	virtual void Close();

	StringBase *ReadLiteralString(int length, int *outError);
	StringBase *ReadToken(StringBase **line, int *position, bool splitLists, int *error);
	ImapFetchResponse *ReadFetchResponse(int *outError);
	StringBase *WriteFetchBody(const char *path, const char *encoding, int *downloadState,
				   RequestBase *request, int accountId, SceUInt32 maxSize,
				   bool capturePreview, int *error);
	StringBase *TakePreview()
	{
		StringBase *p = m_preview;
		m_preview = NULL;
		return p;
	}

private:
	ImapProtocol *m_protocol;
	StringBase *m_tag;
	StringBase *m_preview;
};

class ImapLiteralInputStream : public IbisInputStream {
public:
	ImapLiteralInputStream(ImapProtocol *protocol, int length)
		: m_protocol(protocol)
		, m_length(length)
		, m_readBytes(0)
	{
	}

	virtual ~ImapLiteralInputStream();
	virtual int Read(char *buffer, int offset, int length);
	virtual int Read();
	virtual void Close();

private:
	ImapProtocol *m_protocol;
	int m_length;
	int m_readBytes;
};

class ImapBodyStructureTokenizer {
public:
	explicit ImapBodyStructureTokenizer(IbisPushbackInputStream *stream);
	~ImapBodyStructureTokenizer();

	StringBase *NextToken();
	ImapBodyStructurePart *ReadPart(const StringBase *media);
	int ReadParts(IbisPointerVector<ImapBodyStructurePart> *parts, const StringBase *section,
		      int *plainIndex, int *htmlIndex);
	IbisPointerVector<ImapBodyStructurePart> *ReadRootParts(int *plainIndex, int *htmlIndex);
	IbisPointerVector<ImapBodyStructurePart> *ReadBodyStructure(int *plainIndex, int *htmlIndex);

private:
	IbisPushbackInputStream *m_stream;
	char *m_buf;
	int m_bufCap;
	int m_bufPos;
	int m_bufLen;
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
	ImapStatusResult *Status(const char *mailbox, const char *items, int *outError, bool useLock);
	void Status(IbisPointerVector<EmailFolder> *folders, const char *items, int *outError, bool useLock);
	bool IsUntaggedLine(const StringBase *line);
	ImapSelectResult *SelectMailbox(const char *mailbox, int *outError);
	ImapSelectResult *Select(const char *mailbox, int *outError, bool useLock);
	bool CloseMailbox(int *outError, bool useLock);
	ImapUidList *UidSearch(const char *mailbox, const char *criteria, int *outError, bool useLock);
	ImapFetchInputStream *Fetch(const char *mailbox, const char *seqSet, const char *items, int *outError);
	ImapFetchInputStream *UidFetch(const char *mailbox, const char *uidSet, const char *items, int *outError);
	int UidStore(const char *mailbox, const char *uidSet, int flagOp, int *outError, bool useLock);
	IbisInteger *ParseAppendUid(const StringBase *line);
	int BuildAppendMessageFile(const char *headers, IbisPointerVector<IbisObject> *parts, StringBase *boundary,
	                           SceInt64 *outSize, int doWrite, const char *filePath);
	int Append(const char *mailbox, const char *flags, const char *headers, IbisPointerVector<IbisObject> *parts,
	           StringBase *boundary, StringBase *outAppendUid, bool useLock);
	IbisHashtable<IbisInteger, IbisInteger> *ParseCopyUid(const char *destMailbox, const StringBase *line);
	int UidCopy(const char *mailbox, const char *uidSet, const char *destMailbox, IbisHashtable<IbisInteger, IbisInteger> **outUidMap, bool useLock);

private:
	friend class MailReceiveManager;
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
