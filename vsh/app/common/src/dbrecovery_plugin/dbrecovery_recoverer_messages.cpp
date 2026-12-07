/*
 * SceDbRecoveryPlugin: the recoverer of the messages' database.
 */
#include <stddef.h>
#include <scetypes.h>
#include <std/string.h>
#include <std/stdio.h>
#include <std/stdlib.h>
#include <std/string>
#include <kernel/iofilemgr.h>
#include <kernel/iofilemgr_stat.h>
#include <kernel/iofilemgr_dirent.h>
#include <appmgr/appmgr.h>
#include "dbrecovery_recoverer.h"

/* sceAppMgrGetUserDirPath: the partition the user's folder is taken of */
#define DB_MESSAGES_USER_DIR_PARTITION	1
#define DB_MESSAGES_USER_DIR_MAX	53

/* the files a message of the old tables keeps beside the database, named by the message's ID */
#define DB_MESSAGES_FILE_AVATAR_ICON	0
#define DB_MESSAGES_FILE_AVATAR_PANEL	1
#define DB_MESSAGES_FILE_ATTACHMENT	2

#define DB_MESSAGES_PATH_MAX		1024

/* an attachment's file: its version, then (version 2) a second header at this offset */
#define DB_MESSAGES_ATTACHMENT_VERSION_2	2
#define DB_MESSAGES_ATTACHMENT_HEADER_OFFSET	0x810

struct DbMessageAttachmentHeader {
	SceUInt32 version;
	SceUInt32 dataOffset;		/* where the attachment's data starts in the file */
	SceUInt8 info[0x804];
};

/* a row of LocalBackup: a message as the tables before version 32 kept it */
struct DbMessageBackup {
	SceInt64 uid;
	SceInt64 recvDate;
	int messageKind;
	int flags;
	char displayName[385];
	char titleId[10];
	int bgColor;
	char subject[385];
	char message[1537];
};

/* the buffer one of a message's files is read into */
struct DbMessageFile {
	DbMessageFile(SceSize bufferSize, int fileKind) : size(bufferSize), read(0), kind(fileKind)
	{
		buffer = sce_paf_malloc(bufferSize);
	}

	~DbMessageFile()
	{
		if (buffer != NULL)
			sce_paf_free(buffer);
	}

	void *buffer;
	SceSize size;
	SceSSize read;
	int kind;
};

#define DB_MESSAGES_AVATAR_ICON_MAX	0x2000
#define DB_MESSAGES_AVATAR_PANEL_MAX	0x6000
#define DB_MESSAGES_ATTACHMENT_MAX	0x4B000

/* Statement::Step: a row, and no row left; anything above is an error */
#define DB_STEP_ROW			0
#define DB_STEP_DONE			1

/* what a file and a folder weigh in the work there is to do */
#define DB_MESSAGES_FILE_WEIGHT		0.1f
#define DB_MESSAGES_FOLDER_WEIGHT	0.5f

/* what is told of each file of the messages' folders, and of each folder after its files */
class DbMessageFileVisitor {
public:
	DbMessageFileVisitor() : m_entries(0), m_kept(0), m_left(0)
	{
	}

	virtual ~DbMessageFileVisitor()
	{
	}

	virtual void OnFile(const char *directory, const char *name) = 0;
	virtual void OnDirectoryEnd(const char *directory) = 0;

	/* in the folder being read: what counts of it, and what is to stay in it */
	int m_entries;
	int m_kept;
	/* the sum over the folders read */
	int m_left;
};

/* counts the files and the folders there are to remove */
class DbMessageFileCounter : public DbMessageFileVisitor {
public:
	DbMessageFileCounter() : m_weight(0.0f)
	{
	}

	virtual void OnFile(const char *directory, const char *name)
	{
		m_entries++;
		m_weight += DB_MESSAGES_FILE_WEIGHT;
	}

	virtual void OnDirectoryEnd(const char *directory)
	{
		if (m_kept == 0) {
			m_entries++;
			m_weight += DB_MESSAGES_FOLDER_WEIGHT;
		}
		m_left += m_entries;
		m_entries = 0;
		m_kept = 0;
	}

	float m_weight;
};

/* removes the files, and the folders left empty */
class DbMessageFileRemover : public DbMessageFileVisitor {
public:
	DbMessageFileRemover(SceUInt32 *done, SceUInt32 total)
		: m_done(done), m_total(total), m_path(NULL), m_pathSize(0)
	{
	}

	virtual ~DbMessageFileRemover()
	{
		if (m_path != NULL) {
			sce_paf_free(m_path);
			m_path = NULL;
			m_pathSize = 0;
		}
	}

	virtual void OnFile(const char *directory, const char *name)
	{
		SceSize size = sce_paf_strlen(directory) + sce_paf_strlen(name) + 2;

		if (m_pathSize < size) {
			if (m_path != NULL) {
				sce_paf_free(m_path);
				m_path = NULL;
			}
			m_path = (char *)sce_paf_malloc(size);
			if (m_path == NULL) {
				m_pathSize = 0;
				return;
			}
			m_pathSize = size;
		}
		sce_paf_snprintf(m_path, m_pathSize, "%s/%s", directory, name);
		if (sceIoRemove(m_path) != 0)
			m_entries++;
		Step();
	}

	virtual void OnDirectoryEnd(const char *directory)
	{
		if (m_entries == 0 && m_kept == 0) {
			if (sceIoRmdir(directory) != 0)
				m_entries++;
			Step();
		}
		m_left += m_entries;
		m_kept = 0;
		m_entries = 0;
	}

	void Step()
	{
		SceUInt32 done = (*m_done)++;

		dbRecoverySetStepProgress(done, m_total);
	}

	SceUInt32 *m_done;
	SceUInt32 m_total;
	char *m_path;
	SceUInt32 m_pathSize;
};

/*
 * Reads the folders of the messages' folder, and tells the visitor of the files of each: all of
 * them, or those whose names begin as given.
 */
static int dbMessagesVisitFiles(DbMessageFileVisitor *visitor, bool removeConfig,
				const char *prefix)
{
	char userDir[DB_MESSAGES_USER_DIR_MAX];
	SceIoDirent folder;
	SceIoDirent file;

	sce_paf_memset(userDir, 0, sizeof(userDir));
	sceAppMgrGetUserDirPath(DB_MESSAGES_USER_DIR_PARTITION, userDir, sizeof(userDir));

	SceSize length = sce_paf_strlen(userDir);
	char name[] = "/psnmsg";

	sce_paf_strncpy(&userDir[length], name, sizeof(userDir) - length);

	SceUID dd = sceIoDopen(userDir);

	if (dd < 0)
		return dd;

	char *path = NULL;
	int pathSize = 0;
	int ret;

	while ((ret = sceIoDread(dd, &folder)) > 0) {
		if (folder.d_name[0] == '.' || !(folder.d_stat.st_mode & SCE_STM_FDIR))
			continue;

		int size = sce_paf_strlen(folder.d_name) + sizeof(userDir) + 1;

		if (pathSize < size) {
			if (path != NULL)
				sce_paf_free(path);
			pathSize = size;
			path = (char *)sce_paf_malloc(size);
			if (path == NULL)
				pathSize = 0;
		}
		if (path != NULL) {
			sce_paf_snprintf(path, pathSize, "%s/%s", userDir, folder.d_name);

			SceUID fd = sceIoDopen(path);

			if (fd > 0) {
				while (sceIoDread(fd, &file) > 0) {
					if (file.d_stat.st_mode & SCE_STM_FDIR)
						continue;
					if ((prefix != NULL
					     && sce_paf_strncmp(file.d_name, prefix,
								sce_paf_strlen(prefix)) == 0)
					    || prefix == NULL)
						visitor->OnFile(path, file.d_name);
				}
				sceIoDclose(fd);
			}
			visitor->OnDirectoryEnd(path);
		}
	}
	if (path != NULL)
		sce_paf_free(path);
	sceIoDclose(dd);
	if (removeConfig) {
		char config[DB_MESSAGES_USER_DIR_MAX] = { 0 };

		sce_paf_snprintf(config, sizeof(config), "%s/mwconfig.bin", userDir);
		sceIoRemove(config);
		sce_paf_snprintf(config, sizeof(config), "%s/mwconfig.bin.temp", userDir);
		sceIoRemove(config);
		sce_paf_snprintf(config, sizeof(config), "%s/decode.temp", userDir);
		sceIoRemove(config);
	}
	return ret;
}

int DbMessagesRecoverer::Count(int *outCount, int *outTotal)
{
	DbMessageFileCounter counter;

	dbMessagesVisitFiles(&counter, false, NULL);
	if (outCount != NULL)
		*outCount = counter.m_left;
	if (outTotal != NULL)
		*outTotal = (SceUInt32)counter.m_weight;
	return 0;
}

int DbMessagesRecoverer::Rebuild(int count, int total)
{
	SceUInt32 done = 0;
	DbMessageFileRemover remover(&done, count);

	dbMessagesVisitFiles(&remover, true, NULL);
	return 0;
}

/*
 * Reads one of a message's files into the buffer, as much as fits. False when the file is there
 * and could not be read whole; a file that is not there, or empty, reads as nothing.
 */
static bool dbMessagesReadFile(int kind, SceUInt64 uid, void *buffer, SceSize size,
			       SceSSize *outSize)
{
	SceUInt32 version;
	SceIoStat stat;
	DbMessageAttachmentHeader header;

	*outSize = 0;

	char userDir[DB_MESSAGES_USER_DIR_MAX] = { 0 };
	char path[DB_MESSAGES_PATH_MAX];

	sceAppMgrGetUserDirPath(DB_MESSAGES_USER_DIR_PARTITION, userDir, sizeof(userDir) - 1);
	switch (kind) {
	case DB_MESSAGES_FILE_AVATAR_ICON:
		sce_paf_snprintf(path, sizeof(path) - 1, "%s/psnmsg/AvatarIcon/%llu", userDir, uid);
		break;
	case DB_MESSAGES_FILE_AVATAR_PANEL:
		sce_paf_snprintf(path, sizeof(path) - 1, "%s/psnmsg/AvatarPanel/%llu", userDir, uid);
		break;
	case DB_MESSAGES_FILE_ATTACHMENT:
		sce_paf_snprintf(path, sizeof(path) - 1, "%s/psnmsg/Fake/%llu.bin", userDir, uid);
		break;
	}

	sce_paf_memset(&stat, 0, sizeof(stat));
	if (sceIoGetstat(path, &stat) != 0)
		return true;

	SceSize fileSize = (SceSize)stat.st_size;

	if (fileSize == 0)
		return true;

	SceUID fd = sceIoOpen(path, SCE_O_RDONLY, 0x100);
	bool ok;

	if (fd >= 0) {
		switch (kind) {
		case DB_MESSAGES_FILE_AVATAR_ICON:
		case DB_MESSAGES_FILE_AVATAR_PANEL: {
			if (size < fileSize)
				fileSize = size;

			SceSSize read = sceIoRead(fd, buffer, fileSize);

			*outSize = read;
			ok = (SceSize)read == fileSize;
			break;
		}
		case DB_MESSAGES_FILE_ATTACHMENT: {
			version = 0;
			if (sceIoRead(fd, &version, sizeof(version)) != sizeof(version)) {
				ok = true;
				break;
			}
			switch (version) {
			case 0:
				ok = true;
				break;
			case 1:
				ok = true;
				break;
			case DB_MESSAGES_ATTACHMENT_VERSION_2: {
				sceIoLseek(fd, DB_MESSAGES_ATTACHMENT_HEADER_OFFSET, SCE_SEEK_SET);
				if (sceIoRead(fd, &header, sizeof(header)) != sizeof(header)) {
					ok = true;
					break;
				}
				sceIoLseek(fd, header.dataOffset, SCE_SEEK_SET);
				fileSize -= header.dataOffset;
				if (size < fileSize)
					fileSize = size;

				SceSSize read = sceIoRead(fd, buffer, fileSize);

				*outSize = read;
				ok = (SceSize)read == fileSize;
				break;
			}
			default:
				ok = false;
				break;
			}
			break;
		}
		default:
			ok = true;
			break;
		}
		sceIoClose(fd);
	} else {
		ok = true;
	}
	return ok;
}

/*
 * Puts the messages kept in LocalBackup into the tables of version 32, each with the files it
 * had beside the database.
 */
static bool dbMessagesImportBackup(dbutil::Connection *connection)
{
	dbutil::RefPtr<dbutil::Statement> select;

	if (dbRecoveryPrepare(connection,
			      "SELECT uid, recv_date, message_kind, flags, display_name, title_id, "
			      "bg_color, subject, message FROM LocalBackup;", &select) != 0)
		return false;

	dbutil::RefPtr<dbutil::Statement> insertInfo;
	dbutil::RefPtr<dbutil::Statement> insertExtInfo;

	if (dbRecoveryPrepare(connection,
			      "INSERT INTO LocalInfo (message_kind, flags, recv_date) "
			      "VALUES (?, ?, ?);", &insertInfo) != 0)
		return false;
	if (dbRecoveryPrepare(connection,
			      "INSERT INTO LocalExtInfo (local_id, display_name, subject, message, title_id, bg_color, "
			      "avatar_icon, avatar_panel, attachment) VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?);", &insertExtInfo) != 0)
		return false;

	DbMessageFile icon(DB_MESSAGES_AVATAR_ICON_MAX, DB_MESSAGES_FILE_AVATAR_ICON);
	DbMessageFile panel(DB_MESSAGES_AVATAR_PANEL_MAX, DB_MESSAGES_FILE_AVATAR_PANEL);
	DbMessageFile attachment(DB_MESSAGES_ATTACHMENT_MAX, DB_MESSAGES_FILE_ATTACHMENT);
	DbMessageFile *files[] = { &icon, &panel, &attachment };

	while (select->Step(1) == DB_STEP_ROW) {
		DbMessageBackup row;
		dbutil::Value value;

		sce_paf_memset(&row, 0, sizeof(row));
		select->GetValue(0, &value);
		row.uid = value.data.integer;
		select->GetValue(1, &value);
		row.recvDate = value.data.integer;
		select->GetValue(2, &value);
		row.messageKind = (int)value.data.integer;
		select->GetValue(3, &value);
		row.flags = (int)value.data.integer;
		select->GetValue(4, &value);
		sce_paf_strncpy(row.displayName, value.data.text, sizeof(row.displayName) - 1);
		select->GetValue(5, &value);
		sce_paf_strncpy(row.titleId, value.data.text, sizeof(row.titleId) - 1);
		select->GetValue(6, &value);
		row.bgColor = (int)value.data.integer;
		select->GetValue(7, &value);
		sce_paf_strncpy(row.subject, value.data.text, sizeof(row.subject) - 1);
		select->GetValue(8, &value);
		sce_paf_strncpy(row.message, value.data.text, sizeof(row.message) - 1);

		for (int i = 0; i < 3; i++) {
			DbMessageFile *file = files[i];

			if (!dbMessagesReadFile(file->kind, row.uid, file->buffer, file->size,
						&file->read))
				return false;
		}

		dbutil::Value info[3];

		info[0] = dbRecoveryIntegerValue(row.messageKind);
		info[1] = dbRecoveryIntegerValue(row.flags);
		info[2] = dbRecoveryIntegerValue(row.recvDate);
		insertInfo->BindAll(info, 3);

		int ret = insertInfo->Step(1);

		insertInfo->Reset();
		if (ret != DB_STEP_ROW && ret != DB_STEP_DONE)
			return false;

		dbutil::Value extInfo[9];

		extInfo[0] = dbRecoveryIntegerValue(connection->GetLastInsertRowid());
		extInfo[1] = dbRecoveryTextValue(row.displayName);
		extInfo[2] = dbRecoveryTextValue(row.subject);
		extInfo[3] = dbRecoveryTextValue(row.message);
		extInfo[4] = dbRecoveryTextValue(row.titleId);
		extInfo[5] = dbRecoveryIntegerValue(row.bgColor);
		extInfo[6] = dbRecoveryBlobValue(icon.buffer, icon.read);
		extInfo[7] = dbRecoveryBlobValue(panel.buffer, panel.read);
		extInfo[8] = dbRecoveryBlobValue(attachment.buffer, attachment.read);
		insertExtInfo->BindAll(extInfo, 9);
		ret = insertExtInfo->Step(1);
		insertExtInfo->Reset();
		if (ret != DB_STEP_ROW && ret != DB_STEP_DONE)
			return false;
	}
	return true;
}

/* the versions the tables changed at */
#define DB_MESSAGES_VERSION_21		21
#define DB_MESSAGES_VERSION_22		22
#define DB_MESSAGES_VERSION_23		23
#define DB_MESSAGES_VERSION_30		30
#define DB_MESSAGES_VERSION_31		31
#define DB_MESSAGES_VERSION_32		32

#define DB_MESSAGES_UPGRADE_21_COUNT	1
#define DB_MESSAGES_UPGRADE_22_COUNT	18
#define DB_MESSAGES_UPGRADE_23_COUNT	3
#define DB_MESSAGES_UPGRADE_30_COUNT	21
#define DB_MESSAGES_UPGRADE_31_COUNT	3
#define DB_MESSAGES_UPGRADE_32_COUNT	3

/* the names the files of the messages cleared at versions 31 and 32 begin with */
#define DB_MESSAGES_PREFIX_31		"FFFFFFFFFFF9"
#define DB_MESSAGES_PREFIX_32		"000000000000"

#define DB_MESSAGES_TABLES_30_COUNT	12

/* the tables and the indexes of version 30 */
static const char *s_messagesTables30[DB_MESSAGES_TABLES_30_COUNT] = {
	"CREATE TABLE IF NOT EXISTS GroupInfo ( local_group_id INTEGER PRIMARY "
	"KEY AUTOINCREMENT NOT NULL, group_id TEXT NOT NULL UNIQUE, update_time "
	"INTEGER NOT NULL, group_type INTEGER, group_name TEXT, member_list TEXT "
	"NOT NULL, UNIQUE(local_group_id, group_id));",
	"CREATE TABLE IF NOT EXISTS MessageInfo ( uid INTEGER NOT NULL, local_group_id "
	"INTEGER NOT NULL, fake_uid INTEGER NOT NULL UNIQUE, online_id TEXT NOT "
	"NULL, message_kind INTEGER DEFAULT 1, flags INTEGER DEFAULT 0, recv_date "
	"INTEGER NOT NULL, expired_date INTEGER DEFAULT 0, states INTEGER DEFAULT "
	"0, np_comm_id TEXT, sent_message_id TEXT UNIQUE NOT NULL, PRIMARY KEY(uid,"
	" local_group_id));",
	"CREATE TABLE IF NOT EXISTS MessageExtInfo ( uid INTEGER NOT NULL, local_group_id "
	"INTEGER NOT NULL, fake_uid INTEGER NOT NULL UNIQUE, voice_seconds INTEGER,"
	" subject TEXT, message TEXT, sent_message_id TEXT UNIQUE NOT NULL, np_title_id "
	"TEXT, np_title_name TEXT, content_id TEXT, PRIMARY KEY(uid, local_group_id));",
	"CREATE TABLE IF NOT EXISTS InviteInfo ( invite_id TEXT NOT NULL, online_id "
	"TEXT NOT NULL, flags INTEGER DEFAULT 0, recv_date INTEGER NOT NULL, expired_date "
	"INTEGER NOT NULL, states INTEGER DEFAULT 0, np_comm_id TEXT, sender_platform "
	"TEXT, available_platforms TEXT, PRIMARY KEY(invite_id));",
	"CREATE TABLE IF NOT EXISTS InviteExtInfo ( invite_id TEXT NOT NULL, subject "
	"TEXT, message TEXT, np_title_id TEXT, np_title_name TEXT, content_id TEXT,"
	" PRIMARY KEY(invite_id))",
	"CREATE TABLE IF NOT EXISTS OfferInfo ( offer_id INTEGER NOT NULL, online_id "
	"TEXT NOT NULL, flags INTEGER DEFAULT 0, recv_date INTEGER NOT NULL, expired_date "
	"INTEGER NOT NULL, states INTEGER DEFAULT 0, np_comm_id TEXT, available_platforms "
	"TEXT, sent_message_id TEXT UNIQUE NOT NULL, PRIMARY KEY(offer_id));",
	"CREATE TABLE IF NOT EXISTS OfferExtInfo ( offer_id INTEGER NOT NULL, subject "
	"TEXT, message TEXT, np_title_id TEXT, np_title_name TEXT, content_id TEXT,"
	" sent_message_id TEXT UNIQUE NOT NULL, PRIMARY KEY(offer_id));",
	"CREATE TABLE IF NOT EXISTS SmapsInfo ( smaps_id INTEGER NOT NULL, flags "
	"INTEGER DEFAULT 0, message_kind INTEGER NOT NULL, recv_date INTEGER NOT "
	"NULL, expired_date INTEGER NOT NULL, states INTEGER DEFAULT 0, np_comm_id "
	"TEXT, group_name TEXT, PRIMARY KEY(smaps_id));",
	"CREATE TABLE IF NOT EXISTS SmapsExtInfo ( smaps_id INTEGER NOT NULL, subject "
	"TEXT, message TEXT, np_title_id TEXT, np_title_name TEXT, content_id TEXT,"
	" display_name TEXT, avatar_url TEXT, PRIMARY KEY(smaps_id));",
	"CREATE TABLE IF NOT EXISTS LocalInfo ( local_id INTEGER PRIMARY KEY AUTOINCREMENT "
	"NOT NULL, message_kind INTEGER NOT NULL, flags INTEGER DEFAULT 0, recv_date "
	"INTEGER NOT NULL );",
	"CREATE TABLE IF NOT EXISTS LocalExtInfo ( local_id INTEGER NOT NULL, display_name "
	"TEXT, subject TEXT, message TEXT, title_id TEXT, bg_color INTEGER, avatar_icon "
	"BLOB, avatar_panel BLOB, attachment BLOB, PRIMARY KEY(local_id));",
	"CREATE TABLE IF NOT EXISTS AttachmentStatus ( local_group_id INTEGER NOT "
	"NULL, serial_id INTEGER NOT NULL, serial_name TEXT NOT NULL, status INTEGER "
	"DEFAULT 0, size INTEGER DEFAULT 0, PRIMARY KEY(local_group_id, serial_id,"
	" serial_name));",
};

/* version 21: the sizes on disk are counted anew */
static const char *s_messagesUpgrade21[DB_MESSAGES_UPGRADE_21_COUNT] = {
	"UPDATE Mail SET DiskSize = 0;",
};

/* version 22: the subject, the preview and the header move to MailExt */
static const char *s_messagesUpgrade22[DB_MESSAGES_UPGRADE_22_COUNT] = {
	"DROP TABLE IF EXISTS MailBackup;",
	"CREATE TEMPORARY TABLE MailBackup ( UID\t\t\t\t\t\t\tINTEGER DEFAULT 0, SendDate\t"
	"\t\t\t\t\tINTEGER DEFAULT 0, DateTime\t\t\t\t\t\tINTEGER DEFAULT 0, RecvDate\t\t\t\t\t"
	"\tINTEGER DEFAULT 0, Flags\t\t\t\t\t\t\tINT DEFAULT 0, DiskSize\t\t\t\t\t\tINT DEFAULT "
	"0, X_GrpMsg_ExpiredDate\t\t\tINTEGER DEFAULT 0, X_GrpMsg_IndexIcon\t\t\tINT "
	"DEFAULT 0, X_GrpMsg_MessageKind\t\t\tINT DEFAULT 0, X_GrpMsg_ConvertType\t"
	"\t\tINT DEFAULT 0, MessageTypeId\t\t\t\t\tINT DEFAULT 0, OperationId\t\t\t\t\tINTEGER "
	"DEFAULT 0, ModifyFlags\t\t\t\t\tINT DEFAULT 0, FolderID\t\t\t\t\t\tTEXT, From_\t\t\t"
	"\t\t\t\tTEXT, FromDispName\t\t\t\t\tTEXT, Subject\t\t\t\t\t\tTEXT, Preview\t\t\t\t\t\tTEXT,"
	" X_GrpMsg_TitleID\t\t\t\tTEXT, X_GrpMsg_NPCommunicationID\tTEXT, X_GrpMsg_TitleName\t"
	"\t\tTEXT, X_GrpMsg_ContentID\t\t\tTEXT, MemberList\t\t\t\t\tTEXT, EmlHeader\t\t\t\t\t"
	"\tTEXT, PRIMARY KEY(UID, SendDate, From_));",
	"INSERT INTO MailBackup SELECT   CompId,  SendDate,  DateTime,  RecvDate,"
	"  Flags,  DiskSize,  X_GrpMsg_ExpiredDate,  X_GrpMsg_IndexIcon,  X_GrpMsg_MessageKind,"
	"  X_GrpMsg_ConvertType,  MessageTypeId,  OperationId,  ((isAvatarUrl & "
	"1) << 0) | ((ExistMyselfTo & 1) << 1) | ((Reserve_Int1 & 1) << 2),  FolderID,"
	"  From_,  Reserve_Txt1,  Subject,  Preview,  X_GrpMsg_TitleID,  X_GrpMsg_NPCommunicationID,"
	"  X_GrpMsg_TitleName,  X_GrpMsg_ContentID,  MemberList,  Message FROM "
	"Mail  LEFT JOIN Eml ON (Mail.UID = Eml.UID);",
	"DROP TABLE IF EXISTS PsnGroupBackup;",
	"CREATE TEMPORARY TABLE PsnGroupBackup ( GroupId\t\tINTEGER PRIMARY KEY AUTOINCREMENT,"
	" MemberList\tTEXT UNIQUE);",
	"INSERT INTO PsnGroupBackup SELECT   GroupId,  MemberList FROM PsnGroup;",
	"DROP TABLE IF EXISTS Mail;",
	"DROP TABLE IF EXISTS Eml;",
	"DROP TABLE IF EXISTS PsnGroup;",
	"DROP TABLE IF EXISTS Restrict;",
	"DROP TABLE IF EXISTS CacheConfig;",
	"DROP TABLE IF EXISTS MailExt;",
	"CREATE TABLE Mail ( UID\t\t\t\t\t\t\tINTEGER DEFAULT 0, SendDate\t\t\t\t\t\tINTEGER "
	"DEFAULT 0, DateTime\t\t\t\t\t\tINTEGER DEFAULT 0, RecvDate\t\t\t\t\t\tINTEGER DEFAULT "
	"0, Flags\t\t\t\t\t\t\tINT DEFAULT 0, DiskSize\t\t\t\t\t\tINT DEFAULT 0, X_GrpMsg_ExpiredDate\t"
	"\t\tINTEGER DEFAULT 0, X_GrpMsg_IndexIcon\t\t\tINT DEFAULT 0, X_GrpMsg_MessageKind\t"
	"\t\tINT DEFAULT 0, X_GrpMsg_ConvertType\t\t\tINT DEFAULT 0, X_GrpMsg_BGColor\t"
	"\t\t\tINTEGER DEFAULT 0, MessageTypeId\t\t\t\t\tINT DEFAULT 0, OperationId\t\t\t\t"
	"\tINTEGER DEFAULT 0, ModifyFlags\t\t\t\t\tINT DEFAULT 0, FolderID\t\t\t\t\t\tTEXT,"
	" From_\t\t\t\t\t\t\tTEXT, FromDispName\t\t\t\t\tTEXT, X_GrpMsg_TitleID\t\t\t\tTEXT, X_GrpMsg_NPCommunicationID\t"
	"TEXT, X_GrpMsg_TitleName\t\t\tTEXT, X_GrpMsg_ContentID\t\t\tTEXT, MemberList\t"
	"\t\t\t\tTEXT, PRIMARY KEY(UID, SendDate, From_));",
	"CREATE TABLE MailExt ( UIDExt\t\t\t\t\t\tINTEGER DEFAULT 0, Subject\t\t\t\t\tTEXT,"
	" Preview\t\t\t\t\tTEXT, EmlHeader\t\t\t\t\tTEXT, PRIMARY KEY(UIDExt));",
	"INSERT INTO Mail SELECT  UID,  SendDate,  DateTime,  RecvDate,  Flags,"
	"  DiskSize,  X_GrpMsg_ExpiredDate,  X_GrpMsg_IndexIcon,  X_GrpMsg_MessageKind,"
	"  X_GrpMsg_ConvertType,  0,  MessageTypeId,  OperationId,  ModifyFlags,"
	"  FolderID,  From_,  FromDispName,  X_GrpMsg_TitleID,  X_GrpMsg_NPCommunicationID,"
	"  X_GrpMsg_TitleName,  X_GrpMsg_ContentID,  MemberList FROM MailBackup;",
	"INSERT INTO MailExt SELECT  UID,  Subject,  Preview,  EmlHeader FROM MailBackup;",
	"CREATE TABLE PsnGroup ( GroupId\t\tINTEGER PRIMARY KEY AUTOINCREMENT, MemberList\t"
	"\tTEXT UNIQUE);",
	"INSERT INTO PsnGroup SELECT  GroupId,  MemberList FROM PsnGroupBackup;",
};

/* version 23: the messages of no type go, with what only they used */
static const char *s_messagesUpgrade23[DB_MESSAGES_UPGRADE_23_COUNT] = {
	"DELETE FROM Mail WHERE MessageTypeId = -1;",
	"DELETE FROM MailExt WHERE UIDExt NOT IN (SELECT UID AS UIDExt FROM Mail);",
	"DELETE FROM PsnGroup WHERE MemberList NOT IN (SELECT MemberList FROM Mail "
	"GROUP BY MemberList);",
};

/*
 * version 30: the old tables go, the local messages are kept in LocalBackup, and the tables of
 * version 30 are made.
 */
static const char *s_messagesUpgrade30[DB_MESSAGES_UPGRADE_30_COUNT] = {
	"DROP TABLE IF EXISTS LocalBackup;",
	"CREATE TEMPORARY TABLE LocalBackup ( uid\t\t\tINTEGER NOT NULL, recv_date\t"
	"\tINTEGER NOT NULL, message_kind\tINTEGER, flags\t\t\tINTEGER, display_name\t"
	"TEXT, title_id\t\tTEXT, bg_color\t\tINTEGER NOT NULL, subject\t\tTEXT, message\t"
	"\tTEXT);",
	"INSERT INTO LocalBackup SELECT  UID,  SendDate,  X_GrpMsg_MessageKind,"
	"  Flags,  FromDispName,  X_GrpMsg_TitleID,  X_GrpMsg_BGColor,  Subject,"
	"  Preview  FROM Mail LEFT JOIN MailExt ON (UID = UIDExt)  WHERE (UID & "
	"4611686018427387904) = 4611686018427387904  AND X_GrpMsg_TitleID <> 'NPXS10063';",
	"DROP TABLE IF EXISTS CacheConfig;",
	"DROP TABLE IF EXISTS Eml;",
	"DROP TABLE IF EXISTS Folder;",
	"DROP TABLE IF EXISTS Mail;",
	"DROP TABLE IF EXISTS MailExt;",
	"DROP TABLE IF EXISTS PsnGroup;",
	s_messagesTables30[0],
	s_messagesTables30[1],
	s_messagesTables30[2],
	s_messagesTables30[3],
	s_messagesTables30[4],
	s_messagesTables30[5],
	s_messagesTables30[6],
	s_messagesTables30[7],
	s_messagesTables30[8],
	s_messagesTables30[9],
	s_messagesTables30[10],
	s_messagesTables30[11],
};

/* version 31: the messages of the files named DB_MESSAGES_PREFIX_31 go */
static const char *s_messagesUpgrade31[DB_MESSAGES_UPGRADE_31_COUNT] = {
	"DELETE FROM SmapsInfo;",
	"DELETE FROM SmapsExtInfo;",
	"DELETE FROM AttachmentStatus WHERE local_group_id BETWEEN -458751 AND "
	"-393217;",
};

/* version 32: the messages of the files named DB_MESSAGES_PREFIX_32 go */
static const char *s_messagesUpgrade32[DB_MESSAGES_UPGRADE_32_COUNT] = {
	"DELETE FROM MessageInfo;",
	"DELETE FROM MessageExtInfo;",
	"DELETE FROM AttachmentStatus WHERE local_group_id BETWEEN 0 AND 65535;",
};

static inline bool dbMessagesUpgradePasses(int fromVersion, int toVersion, int version)
{
	return fromVersion < version && toVersion >= version;
}

int DbMessagesRecoverer::Migrate(dbutil::Connection *connection, int fromVersion, int toVersion)
{
	SceUInt32 total = 0;
	SceUInt32 done = 0;

	if (dbMessagesUpgradePasses(fromVersion, toVersion, DB_MESSAGES_VERSION_21)
	    || dbMessagesUpgradePasses(fromVersion, toVersion, DB_MESSAGES_VERSION_30)) {
		DbMessageFileCounter counter;

		dbMessagesVisitFiles(&counter, false, NULL);
		total = counter.m_left;
	}
	if (dbMessagesUpgradePasses(fromVersion, toVersion, DB_MESSAGES_VERSION_31)) {
		DbMessageFileCounter counter;

		dbMessagesVisitFiles(&counter, false, DB_MESSAGES_PREFIX_31);
		total += counter.m_left;
	}
	if (dbMessagesUpgradePasses(fromVersion, toVersion, DB_MESSAGES_VERSION_32)) {
		DbMessageFileCounter counter;

		dbMessagesVisitFiles(&counter, false, DB_MESSAGES_PREFIX_32);
		total += counter.m_left;
	}
	if (dbMessagesUpgradePasses(fromVersion, toVersion, DB_MESSAGES_VERSION_21))
		total += DB_MESSAGES_UPGRADE_21_COUNT;
	if (dbMessagesUpgradePasses(fromVersion, toVersion, DB_MESSAGES_VERSION_22))
		total += DB_MESSAGES_UPGRADE_22_COUNT;
	if (dbMessagesUpgradePasses(fromVersion, toVersion, DB_MESSAGES_VERSION_23))
		total += DB_MESSAGES_UPGRADE_23_COUNT;
	/* and the import of the local messages */
	if (dbMessagesUpgradePasses(fromVersion, toVersion, DB_MESSAGES_VERSION_30))
		total += DB_MESSAGES_UPGRADE_30_COUNT + 1;
	if (dbMessagesUpgradePasses(fromVersion, toVersion, DB_MESSAGES_VERSION_31))
		total += DB_MESSAGES_UPGRADE_31_COUNT;
	if (dbMessagesUpgradePasses(fromVersion, toVersion, DB_MESSAGES_VERSION_32))
		total += DB_MESSAGES_UPGRADE_32_COUNT;

	if (dbMessagesUpgradePasses(fromVersion, toVersion, DB_MESSAGES_VERSION_21)) {
		DbMessageFileRemover remover(&done, total);
		int err;

		if ((err = dbMessagesVisitFiles(&remover, false, NULL)) != 0)
			return err;
		for (SceUInt32 i = 0; i < DB_MESSAGES_UPGRADE_21_COUNT; i++) {
			if ((err = connection->Execute(paf::string(s_messagesUpgrade21[i]), 0, NULL, NULL, NULL,
						       NULL)) != 0)
				return err;
			done++;
			dbRecoverySetStepProgress(done, total);
		}
	}

	int ret = 0;

	if (dbMessagesUpgradePasses(fromVersion, toVersion, DB_MESSAGES_VERSION_22)) {
		for (SceUInt32 i = 0; i < DB_MESSAGES_UPGRADE_22_COUNT; i++) {
			if ((ret = connection->Execute(paf::string(s_messagesUpgrade22[i]), 0, NULL, NULL, NULL,
						       NULL)) != 0)
				return ret;
			done++;
			dbRecoverySetStepProgress(done, total);
		}
	}
	if (dbMessagesUpgradePasses(fromVersion, toVersion, DB_MESSAGES_VERSION_23)
	    && ret == 0) {
		for (SceUInt32 i = 0; i < DB_MESSAGES_UPGRADE_23_COUNT; i++) {
			if ((ret = connection->Execute(paf::string(s_messagesUpgrade23[i]), 0, NULL, NULL, NULL,
						       NULL)) != 0)
				return ret;
			done++;
			dbRecoverySetStepProgress(done, total);
		}
	}
	if (dbMessagesUpgradePasses(fromVersion, toVersion, DB_MESSAGES_VERSION_30)
	    && ret == 0) {
		for (SceUInt32 i = 0; i < DB_MESSAGES_UPGRADE_30_COUNT; i++) {
			if ((ret = connection->Execute(paf::string(s_messagesUpgrade30[i]), 0, NULL, NULL, NULL,
						       NULL)) != 0)
				return ret;
			done++;
			dbRecoverySetStepProgress(done, total);
		}
		dbMessagesImportBackup(connection);
		done++;
		dbRecoverySetStepProgress(done, total);

		DbMessageFileRemover remover(&done, total);

		dbMessagesVisitFiles(&remover, false, NULL);
	}
	if (dbMessagesUpgradePasses(fromVersion, toVersion, DB_MESSAGES_VERSION_31)
	    && ret == 0) {
		for (SceUInt32 i = 0; i < DB_MESSAGES_UPGRADE_31_COUNT; i++) {
			if ((ret = connection->Execute(paf::string(s_messagesUpgrade31[i]), 0, NULL, NULL, NULL,
						       NULL)) != 0)
				return ret;
			done++;
			dbRecoverySetStepProgress(done, total);
		}

		DbMessageFileRemover remover(&done, total);

		dbMessagesVisitFiles(&remover, false, DB_MESSAGES_PREFIX_31);
	}
	if (dbMessagesUpgradePasses(fromVersion, toVersion, DB_MESSAGES_VERSION_32)
	    && ret == 0) {
		for (SceUInt32 i = 0; i < DB_MESSAGES_UPGRADE_32_COUNT; i++) {
			if ((ret = connection->Execute(paf::string(s_messagesUpgrade32[i]), 0, NULL, NULL, NULL,
						       NULL)) != 0)
				return ret;
			done++;
			dbRecoverySetStepProgress(done, total);
		}

		DbMessageFileRemover remover(&done, total);

		dbMessagesVisitFiles(&remover, false, DB_MESSAGES_PREFIX_32);
	}
	return ret;
}

int DbGroupMessagesRecoverer::Count(int *outCount, int *outTotal)
{
	if (outCount != NULL)
		*outCount = 0;
	if (outTotal != NULL)
		*outTotal = 0;
	return 0;
}

int DbGroupMessagesRecoverer::Rebuild(int count, int total)
{
	return 0;
}

int DbGroupMessagesRecoverer::Migrate(dbutil::Connection *connection, int fromVersion,
				      int toVersion)
{
	return 0;
}
