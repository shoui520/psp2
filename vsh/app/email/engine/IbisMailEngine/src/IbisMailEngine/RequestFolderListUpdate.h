#pragma once

#include "EventRequest.h"
#include "../Protocol/Socket.h"
#include "../Utility/Hashtable.h"

class EmailFolder;
class IbisInteger;
class SqliteDatabase;
class StringBase;
struct ImapListEntry;

class RequestFolderListUpdate : public EventRequest, public SocketEventListener {
public:
	explicit RequestFolderListUpdate(int sequenceId);
	virtual ~RequestFolderListUpdate();
	virtual bool Execute(EventListener *listener);
	virtual bool CheckParameter(EventListener *listener);
	virtual void OnCancel() {}
	virtual void ClearParameter();
	virtual void OnSocketEvent(int event);

	int m_accountId;
	int m_mode;
	StringBase *m_imapPathPrefix;
	bool m_autoAssignSpecial;
	bool m_resetFolders;
	IbisPointerVector<EmailFolder> *m_sentCandidates;
	IbisPointerVector<EmailFolder> *m_draftCandidates;
	IbisPointerVector<EmailFolder> *m_trashCandidates;
	EventListener *m_listener;

private:
	void UpdateImapPathPrefix(SqliteDatabase *db, int accountId, StringBase *prefix, int *outErr);
	void UpdateAccountUnreadCount(SqliteDatabase *db, int accountId, int unreadCount, int *outErr);
	int SelectAccountUnreadSum(SqliteDatabase *db, int accountId, int *outUnreadCount);
	void InsertFolder(SqliteDatabase *db, EmailFolder *folder, int *outErr);
	void DeleteAllFolders(SqliteDatabase *db, int accountId, int *outErr);
	int ReplaceFolders(SqliteDatabase *db, int accountId, IbisPointerVector<EmailFolder> *folders);
	int AssignFolderIdsAndParents(IbisPointerVector<EmailFolder> *folders,
				      IbisPointerVector<IbisHashtable<StringBase, StringBase> > *metaList);
	int EnsureDefaultSpecialFolders(IbisPointerVector<EmailFolder> *folders, int accountId);
	StringBase *DecodeModifiedUtf7(const StringBase *src);
	int AssignSpecialFolders(int accountId, bool isInitial, bool autoAssign,
				 IbisPointerVector<EmailFolder> *mergedFolders,
				 IbisPointerVector<EmailFolder> *localOnlyFolders,
				 IbisPointerVector<IbisHashtable<StringBase, StringBase> > *metaList);
	int GetFolderMessageIds(SqliteDatabase *db, IbisPointerVector<IbisInteger> *outIds,
				int accountId, int folderId);
	void DeleteFolderAndMessages(SqliteDatabase *db, int accountId, int folderId, int *outErr);
	int MergeFolderLists(SqliteDatabase *db, IbisPointerVector<EmailFolder> *serverFolders,
			     IbisPointerVector<EmailFolder> *localFolders,
			     IbisPointerVector<EmailFolder> *outMerged,
			     IbisPointerVector<EmailFolder> *outLocalOnly, bool isInitial);
	int UpdateFolderStatuses(IbisPointerVector<EmailFolder> *folders);
	int ParseImapListEntry(ImapListEntry *entry, EventListener *listener,
			       IbisPointerVector<EmailFolder> *outFolders);
	static void ReplaceEntryAt(int index,
				   IbisPointerVector<IbisHashtable<StringBase, StringBase> > *metaList,
				   IbisPointerVector<ImapListEntry> *entries, ImapListEntry *entry);
	void EnsureSpecialEntryIncluded(int *primaryIdx, ImapListEntry *primaryEntry,
					int *firstProtectedIdx, int *secondProtectedIdx,
					int *thirdProtectedIdx,
					IbisPointerVector<IbisHashtable<StringBase, StringBase> > *metaList,
					IbisPointerVector<ImapListEntry> *entries,
					ImapListEntry *fallbackEntry, int *fallbackIdx,
					int *firstFallbackIdx, int *secondFallbackIdx);
	bool MatchesFolderNameList(ImapListEntry *entry, ImapListEntry *currentBest,
				   const char **names, int count);
	__attribute__((noinline)) bool MatchesTrashName(ImapListEntry *entry, ImapListEntry *currentBest);
	__attribute__((noinline)) bool MatchesSentName(ImapListEntry *entry, ImapListEntry *currentBest);
	bool MatchesExistingSpecialFolder(int specialFolderId, ImapListEntry *entry,
					  IbisPointerVector<EmailFolder> *localFolders);
	__attribute__((noinline)) bool MatchesInboxName(ImapListEntry *entry, ImapListEntry *currentBest);
	int FetchImapFolders(IbisPointerVector<EmailFolder> *outFolders,
			     const StringBase *imapPathPrefix, StringBase *unusedPrefix,
			     IbisPointerVector<IbisHashtable<StringBase, StringBase> > *outMetaList,
			     IbisPointerVector<EmailFolder> *localFolders, bool isInitial,
			     bool autoAssign, bool *outMaxExceeded, bool *outPathTooLong);
	int LoadLocalFolders(SqliteDatabase *db, IbisPointerVector<EmailFolder> *outFolders,
			     int accountId, const StringBase *imapPathPrefix);
	int InsertDefaultFolders(SqliteDatabase *db, int accountId);
	int ResetAccountFolders(SqliteDatabase *db, int accountId);
	int SelectFolderById(SqliteDatabase *db, EmailFolder *outFolder, int accountId, int folderId);
};
