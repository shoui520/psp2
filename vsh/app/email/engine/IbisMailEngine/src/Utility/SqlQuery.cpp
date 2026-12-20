#include "SqlQuery.h"
#include <stddef.h>

const char *SqlQuery::InsertAccount()
{
	return " INSERT INTO `MT_ACCOUNT`(    `Enable`,`Type`,`AccountName`,`Name`,`Address`,`HostName`,`Port`,`EncryptedUserID`,`EncryptedPassword`,   `UseSSL`,`AuthType`,`ViewOrder`)  VALUES(    :Enable, :Type, :AccountName, :Name, :Address, :HostName, :Port, encrypt_credential(:UserID, :HostName), encrypt_credential(:Password, :Address),    :UseSSL, :AuthType,    CASE      WHEN (SELECT `ViewOrder` FROM `MT_ACCOUNT`) IS NULL THEN 0      ELSE (SELECT MAX(`ViewOrder`) + 1 FROM `MT_ACCOUNT`)    END ); ";
}

const char *SqlQuery::UpdateAccount()
{
	return " UPDATE `MT_ACCOUNT` SET `Enable` = :Enable,  `Type` = :Type,  `AccountName` = :AccountName,  `Name` = :Name,  `Address` = :Address,  `HostName` = :HostName,  `EncryptedUserID` = encrypt_credential(:UserID, :HostName),  `EncryptedPassword` = encrypt_credential(:Password, :Address),  `Port` = :Port,  `UseSSL` = :UseSSL,  `AuthType` = :AuthType  WHERE `AccountID` = :AccountID;";
}

const char *SqlQuery::SelectAccountByHostAndUser()
{
	return " SELECT `AccountID` FROM `MT_ACCOUNT` WHERE `HostName`=:HostName AND `EncryptedUserID`= encrypt_credential(:UserID, :HostName); ";
}

const char *SqlQuery::SelectActiveAccount()
{
	return " SELECT `AccountID` FROM `MT_ACCOUNT` WHERE `AccountID`=:AccountID AND Enable >= 0; ";
}

const char *SqlQuery::SelectEnabledAccount()
{
	return " SELECT `AccountID` FROM `MT_ACCOUNT` WHERE `AccountID`=:AccountID AND Enable = 1; ";
}

const char *SqlQuery::SelectMinOtherAccount()
{
	return " SELECT MIN(`AccountID`) AS `MinimumAccountID` FROM `MT_ACCOUNT` WHERE `Enable` >= 0 AND `AccountID` != :AccountID; ";
}

const char *SqlQuery::SelectAccountType()
{
	return " SELECT `Type` FROM `MT_ACCOUNT` WHERE `AccountID`=:AccountID; ";
}

const char *SqlQuery::SelectPrimarySmtpId()
{
	return " SELECT `PrimarySmtpID` FROM `MT_ACCOUNT` WHERE `AccountID`=:AccountID; ";
}

const char *SqlQuery::InsertDefaultFolder()
{
	return " INSERT INTO `DT_FOLDER`(`AccountID`,`FolderID`,`ParentFolderID`,`UnreadCount`,`Flag`)  VALUES (:AccountID, :FolderID, 0, 0, 0); ";
}

const char *SqlQuery::InsertFolder(int withCounts)
{
	if (withCounts == 0)
		return " INSERT INTO `DT_FOLDER`(`AccountID`,`FolderID`,`FolderUID`,`FolderName`,`ParentFolderID`, `FolderPath`)  VALUES (:AccountID, :FolderID, :FolderUID, :FolderName, :ParentFolderID, :FolderPath); ";
	return " INSERT INTO `DT_FOLDER`(`AccountID`,`FolderID`,`FolderUID`,`FolderName`,`ParentFolderID`,`FolderPath`,`UnreadCount`,`UnreadCountDisplayFlag`,`Flag` )  VALUES (:AccountID, :FolderID, :FolderUID, :FolderName, :ParentFolderID, :FolderPath, :UnreadCount, :UnreadCountDisplayFlag, :Flag ); ";
}

const char *SqlQuery::SelectAccountDetail()
{
	return " SELECT `AccountID`, `Enable`, `Type`, `AccountName`, `Name`, `Address`,  `HostName`, `Port`, decrypt_credential(EncryptedUserID, HostName), decrypt_credential(EncryptedPassword, Address), `UseSSL`, `AuthType`,  `ViewOrder`, `UnreadCount`, `PrimarySmtpID`, `LeaveMessageFlag`, `IMAPPathPrefix`, `UpdateDate`  FROM `MT_ACCOUNT` WHERE `AccountID` = :AccountID ";
}

const char *SqlQuery::SelectAccountList(int enabledOnly)
{
	if (enabledOnly == 1)
		return " SELECT `AccountID`, `Enable`, `Type`, `AccountName`, `ViewOrder`, `UnreadCount`  FROM `MT_ACCOUNT` WHERE `Enable` = 1 ORDER BY `ViewOrder` ASC ";
	return " SELECT `AccountID`, `Enable`, `Type`, `AccountName`, `ViewOrder`, `UnreadCount`  FROM `MT_ACCOUNT` WHERE `Enable` >= 0 ORDER BY `ViewOrder` ASC ";
}

const char *SqlQuery::SelectDeletedAccounts()
{
	return " SELECT `AccountID`  FROM `MT_ACCOUNT` WHERE `Enable` = -1 ORDER BY `ViewOrder` ASC; ";
}

const char *SqlQuery::SelectFolderById()
{
	return " SELECT `FolderID`,`FolderUID`,`FolderName`,`ParentFolderID`,`FolderPath`,`UnreadCount`,`UnreadCountDisplayFlag`,`Flag`  FROM `DT_FOLDER` WHERE `AccountID` = :AccountID  AND `FolderID` = :FolderID; ";
}

const char *SqlQuery::SelectFolders(int mode)
{
	if (mode == 0)
		return " SELECT `FolderID`,`FolderUID`,`FolderName`,`ParentFolderID`,`FolderPath`,`UnreadCount`,`UnreadCountDisplayFlag`,`Flag`  FROM `DT_FOLDER` WHERE `AccountID` = :AccountID  AND `FolderPath` IS NOT NULL; ";
	else if (mode == 1)
		return " SELECT `FolderID`,`FolderUID`,`FolderName`,`ParentFolderID`,`FolderPath`,`UnreadCount`,`UnreadCountDisplayFlag`,`Flag`  FROM `DT_FOLDER` WHERE `AccountID` = :AccountID; ";
	else if (mode == 2)
		return " SELECT `FolderID`,`FolderUID`,`FolderName`,`ParentFolderID`,`FolderPath`,`UnreadCount`,`UnreadCountDisplayFlag`,`Flag`  FROM `DT_FOLDER` WHERE `AccountID` = :AccountID AND FolderID != 0; ";
	else if (mode == 3)
		return " SELECT `FolderID`,`FolderUID`,`FolderName`,`ParentFolderID`,`FolderPath`,`UnreadCount`,`UnreadCountDisplayFlag`,`Flag`  FROM `DT_FOLDER` WHERE `AccountID` = :AccountID AND FolderID = :FolderID; ";
	else
		return " SELECT `FolderID`,`FolderUID`,`FolderName`,`ParentFolderID`,`FolderPath`,`UnreadCount`,`UnreadCountDisplayFlag`,`Flag`  FROM `DT_FOLDER` WHERE `AccountID` = :AccountID AND FolderID != 0 ORDER BY FolderPath ASC; ";
}

const char *SqlQuery::SelectFoldersByPath(int includeSelf)
{
	if (includeSelf == 0)
		return " SELECT `FolderID`,`FolderUID`,`FolderName`,`ParentFolderID`,`FolderPath`,`UnreadCount`,`UnreadCountDisplayFlag`,`Flag`  FROM `DT_FOLDER` WHERE `AccountID` = :AccountID AND `FolderID` != 0 AND `FolderPath` LIKE :FolderPath; ";
	return " SELECT `FolderID`,`FolderUID`,`FolderName`,`ParentFolderID`,`FolderPath`,`UnreadCount`,`UnreadCountDisplayFlag`,`Flag`  FROM `DT_FOLDER` WHERE `AccountID` = :AccountID AND `FolderID` != 0 AND (`FolderPath` = :FolderPath OR `FolderPath` LIKE :FolderPath2 ); ";
}

const char *SqlQuery::SelectAccountUnreadSumNonRoot()
{
	return " SELECT SUM(UnreadCount) FROM `DT_FOLDER` WHERE `AccountID` = :AccountID AND  `FolderID` != 0; ";
}

const char *SqlQuery::SelectDecryptedUserId()
{
	return " SELECT decrypt_credential(EncryptedUserID, :hostName) FROM `MT_ACCOUNT`  WHERE `HostName` = :hostName AND `EncryptedUserID` = encrypt_credential(:userID, :hostName); ";
}

const char *SqlQuery::DeleteSetting()
{
	return " DELETE FROM `DT_SETTING` WHERE `SettingID` = :SettingID; ";
}

const char *SqlQuery::InsertSetting()
{
	return " INSERT INTO `DT_SETTING`(    `SettingID`,`AutoFetch`,`Signature`,`BccMe`,`DefaultAccountID`,`NewMessageTemplate`,\t`ReplyMessageTemplate`,`ForwardMessageTemplate`)  VALUES(    :SettingID, :AutoFetch, :Signature, :BccMe, :DefaultAccountID, :NewMessageTemplate,\t:ReplyMessageTemplate, :ForwardMessageTemplate); ";
}

const char *SqlQuery::SelectSettingId()
{
	return " SELECT `SettingID` FROM `DT_SETTING`  WHERE `SettingID` = :SettingID; ";
}

const char *SqlQuery::SelectFolderIds(int byFolderId)
{
	if (byFolderId == 0)
		return " SELECT FolderID FROM DT_FOLDER WHERE AccountID= :AccountID; ";
	return " SELECT FolderID FROM DT_FOLDER WHERE AccountID= :AccountID AND `FolderID` = :FolderID; ";
}

const char *SqlQuery::SelectMessageIdExists()
{
	return " SELECT `MessageID` FROM `DT_MESSAGE_LIST` WHERE `AccountID` = :AccountID AND `FolderID` = :FolderID AND `MessageID` = :MessageID; ";
}

const char *SqlQuery::SelectMessageList(int mode)
{
	if (mode == 0)
		return " SELECT   `AccountID`,`FolderID`,`MessageID`,`MessageUID`,`MessageIDHeader`,`From`,`OriginalFrom`,`To`,   `OriginalTo`,`Cc`,`OriginalCc`,`Bcc`,`OriginalBcc`,`ReplyTo`,`OriginalReplyTo`,`InReplyTo`,   `References`,`Subject`,`OriginalSubject`,`SentDate`,`ReceiveDate`,`Priority`,`PreviewBody`,`AttachmentCount`,   `Flag`  FROM `DT_MESSAGE_LIST` WHERE `AccountID` = :AccountID; ";
	else if (mode == 1)
		return " SELECT   `AccountID`,`FolderID`,`MessageID`,`MessageUID`,`MessageIDHeader`,`From`,`OriginalFrom`,`To`,   `OriginalTo`,`Cc`,`OriginalCc`,`Bcc`,`OriginalBcc`,`ReplyTo`,`OriginalReplyTo`,`InReplyTo`,   `References`,`Subject`,`OriginalSubject`,`SentDate`,`ReceiveDate`,`Priority`,`PreviewBody`,`AttachmentCount`,   `Flag`  FROM `DT_MESSAGE_LIST` WHERE `AccountID` = :AccountID AND `FolderID` = :FolderID; ";
	else if (mode == 2)
		return " SELECT   `AccountID`,`FolderID`,`MessageID`,`MessageUID`,`MessageIDHeader`,`From`,`OriginalFrom`,`To`,   `OriginalTo`,`Cc`,`OriginalCc`,`Bcc`,`OriginalBcc`,`ReplyTo`,`OriginalReplyTo`,`InReplyTo`,   `References`,`Subject`,`OriginalSubject`,`SentDate`,`ReceiveDate`,`Priority`,`PreviewBody`,`AttachmentCount`,   `Flag`  FROM `DT_MESSAGE_LIST` WHERE `AccountID` = :AccountID AND `FolderID` = :FolderID AND `MessageID` = :MessageID; ";
	else if (mode == 3)
		return " SELECT   `AccountID`,`FolderID`,`MessageID`,`MessageUID`,`MessageIDHeader`,`From`,`OriginalFrom`,`To`,   `OriginalTo`,`Cc`,`OriginalCc`,`Bcc`,`OriginalBcc`,`ReplyTo`,`OriginalReplyTo`,`InReplyTo`,   `References`,`Subject`,`OriginalSubject`,`SentDate`,`ReceiveDate`,`Priority`,`PreviewBody`,`AttachmentCount`,   `Flag`  FROM `DT_MESSAGE_LIST` WHERE `AccountID` = :AccountID AND `FolderID` = :FolderID AND `MessageID` IN (:MessageID); ";
	else if (mode == 4)
		return " SELECT   `AccountID`,`FolderID`,`MessageID`,`MessageUID`,`MessageIDHeader`,`From`,`OriginalFrom`,`To`,   `OriginalTo`,`Cc`,`OriginalCc`,`Bcc`,`OriginalBcc`,`ReplyTo`,`OriginalReplyTo`,`InReplyTo`,   `References`,`Subject`,`OriginalSubject`,`SentDate`,`ReceiveDate`,`Priority`,`PreviewBody`,`AttachmentCount`,   `Flag`, `DownloadedFlag`, `MessageSize`  FROM `DT_MESSAGE_LIST` WHERE `AccountID` = :AccountID AND `MessageID` IN (:MessageID); ";
	else
		return " SELECT   `AccountID`,`FolderID`,`MessageID`,`MessageUID`,`MessageIDHeader`,`From`,`OriginalFrom`,`To`,   `OriginalTo`,`Cc`,`OriginalCc`,`Bcc`,`OriginalBcc`,`ReplyTo`,`OriginalReplyTo`,`InReplyTo`,   `References`,`Subject`,`OriginalSubject`,`SentDate`,`ReceiveDate`,`Priority`,`PreviewBody`,`AttachmentCount`,   `Flag`, `DownloadedFlag`, `MessageSize`,`Boundary`  FROM `DT_MESSAGE_LIST` WHERE `MessageID` = :MessageID; ";
}

const char *SqlQuery::SelectMessageParts(int mode)
{
	if (mode == 0)
		return " SELECT   `AccountID`,`FolderID`,`MessageID`,`PartIndex`,`Type`,`OriginalHeader`,`MimeType`,`Charset`,   `Encoding`,`FileName`,`CID`,`Section`,`FilePath`,`DownloadedFlag`  FROM `DT_MESSAGE_PART` WHERE `AccountID` = :AccountID; ";
	if (mode == 1)
		return " SELECT   `AccountID`,`FolderID`,`MessageID`,`PartIndex`,`Type`,`OriginalHeader`,`MimeType`,`Charset`,   `Encoding`,`FileName`,`CID`,`Section`,`FilePath`,`DownloadedFlag`  FROM `DT_MESSAGE_PART` WHERE `AccountID` = :AccountID AND `FolderID` = :FolderID AND `MessageID` = :MessageID  ORDER BY `PartIndex` ASC; ";
	if (mode == 2)
		return " SELECT   `AccountID`,`FolderID`,`MessageID`,`PartIndex`,`Type`,`OriginalHeader`,`MimeType`,`Charset`,   `Encoding`,`FileName`,`CID`,`Section`,`FilePath`,`DownloadedFlag`  FROM `DT_MESSAGE_PART` WHERE `AccountID` = :AccountID AND `FolderID` = :FolderID AND `MessageID` = :MessageID AND `PartIndex` = :PartIndex; ";
	return " SELECT   `AccountID`,`FolderID`,`MessageID`,`PartIndex`,`Type`,`OriginalHeader`,`MimeType`,`Charset`,   `Encoding`,`FileName`,`CID`,`Section`,`FilePath`,`DownloadedFlag`  FROM `DT_MESSAGE_PART` WHERE `AccountID` = :AccountID AND `FolderID` = :FolderID AND `MessageID` = :MessageID AND `Type` = :Type; ";
}

const char *SqlQuery::InsertTask(int withParams)
{
	if (withParams == 0)
		return " INSERT INTO `DT_TASK`(`AccountID`, `Type`) VALUES(:AccountID, 8); ";
	return " INSERT INTO `DT_TASK`(`AccountID`, `SequenceID`, `Type`, `Process`, `Prameter1`, `Prameter2`, `Prameter3`, `Prameter4`, `Prameter5`, `Prameter6`, `Prameter7`, `Prameter8`, `Prameter9`, `Prameter10`)  VALUES(:AccountID, :SequenceID, :Type, :Process, :Prameter1, :Prameter2, :Prameter3, :Prameter4, :Prameter5, :Prameter6, :Prameter7, :Prameter8, :Prameter9, :Prameter10); ";
}

const char *SqlQuery::UpdateAccountEnable()
{
	return " UPDATE `MT_ACCOUNT` SET `Enable` = :Enable WHERE `AccountID` = :AccountID; ";
}

const char *SqlQuery::DeleteReceivedUidList(int mode)
{
	if (mode == 0)
		return " DELETE FROM `DT_RECEIVED_UID_LIST` WHERE `AccountID` = :AccountID; ";
	if (mode == 1)
		return " DELETE FROM `DT_RECEIVED_UID_LIST` WHERE `AccountID` = :AccountID AND `FolderID` = :FolderID; ";
	if (mode == 2)
		return " DELETE FROM `DT_RECEIVED_UID_LIST` WHERE `AccountID` = :AccountID AND `MessageID` = :MessageID; ";
	return " DELETE FROM `DT_RECEIVED_UID_LIST` WHERE `AccountID` = :AccountID AND `MessageID` IN (:MessageID); ";
}

const char *SqlQuery::DeleteMessagePart(int mode)
{
	if (mode == 0)
		return " DELETE FROM `DT_MESSAGE_PART` WHERE `AccountID` = :AccountID; ";
	else if (mode == 1)
		return " DELETE FROM `DT_MESSAGE_PART` WHERE `AccountID` = :AccountID AND `FolderID` = :FolderID; ";
	else if (mode == 2)
		return " DELETE FROM `DT_MESSAGE_PART` WHERE `AccountID` = :AccountID AND `FolderID` = :FolderID AND `MessageID` = :MessageID; ";
	else if (mode == 3)
		return " DELETE FROM `DT_MESSAGE_PART` WHERE `AccountID` = :AccountID AND `MessageID` = :MessageID; ";
	else if (mode == 4)
		return " DELETE FROM `DT_MESSAGE_PART` WHERE  `DownloadedFlag` = :DownloadedFlag; ";
	else if (mode == 5)
		return " DELETE FROM `DT_MESSAGE_PART` WHERE `AccountID` = :AccountID AND `FolderID` = :FolderID AND `MessageID` IN (:MessageID); ";
	else if (mode == 6)
		return " DELETE FROM `DT_MESSAGE_PART` WHERE `AccountID` = :AccountID AND `FolderID` = :FolderID AND `MessageID` = :MessageID AND `PartIndex` = :PartIndex; ";
	else
		return NULL;
}

const char *SqlQuery::DeleteMessageList(int mode)
{
	if (mode == 0)
		return " DELETE FROM `DT_MESSAGE_LIST` WHERE `AccountID` = :AccountID; ";
	else if (mode == 1)
		return " DELETE FROM `DT_MESSAGE_LIST` WHERE `AccountID` = :AccountID AND `FolderID` = :FolderID; ";
	else if (mode == 2)
		return " DELETE FROM `DT_MESSAGE_LIST` WHERE `AccountID` = :AccountID AND `FolderID` = :FolderID AND `MessageID` = :MessageID; ";
	else if (mode == 3)
		return " DELETE FROM `DT_MESSAGE_LIST` WHERE `AccountID` = :AccountID AND `MessageID` = :MessageID; ";
	else if (mode == 4)
		return " DELETE FROM `DT_MESSAGE_LIST` WHERE  `DownloadedFlag` = :DownloadedFlag; ";
	else
		return " DELETE FROM `DT_MESSAGE_LIST` WHERE `AccountID` = :AccountID AND `FolderID` = :FolderID AND `MessageID` IN (:MessageID); ";
}

const char *SqlQuery::DeleteFolder(int mode)
{
	if (mode == 0)
		return " DELETE FROM `DT_FOLDER` WHERE `AccountID` = :AccountID; ";
	if (mode == 1)
		return " DELETE FROM `DT_FOLDER` WHERE `AccountID` = :AccountID AND `FolderID` = :FolderID; ";
	if (mode == 2)
		return " DELETE FROM `DT_FOLDER` WHERE `AccountID` = :AccountID AND `FolderPath` IS NOT NULL; ";
	return " DELETE FROM `DT_FOLDER` WHERE `AccountID` = :AccountID AND `FolderPath` LIKE :FolderPath; ";
}

const char *SqlQuery::DeleteAccount()
{
	return " DELETE FROM `MT_ACCOUNT` WHERE `AccountID` = :AccountID; ";
}

const char *SqlQuery::DeleteTaskById()
{
	return " DELETE FROM `DT_TASK` WHERE `TaskID` = :TaskID; ";
}

const char *SqlQuery::DeleteTasksByAccount(int byProcess)
{
	if (byProcess == 0)
		return " DELETE FROM `DT_TASK` WHERE `AccountID` = :AccountID; ";
	return " DELETE FROM `DT_TASK` WHERE `AccountID` = :AccountID AND `Process` = :Process; ";
}

const char *SqlQuery::SelectAccountTypeAndLeaveFlag()
{
	return " SELECT   `Type`, `LeaveMessageFlag`  FROM `MT_ACCOUNT` WHERE `AccountID` = :AccountID; ";
}

const char *SqlQuery::InsertSmtp()
{
	return " INSERT INTO `MT_SMTP`(    `HostName`,`Port`,`EncryptedUserID`,`EncryptedPassword`,`UseSSL`,`AuthType`)  VALUES(    :HostName, :Port, encrypt_credential(:UserID, :HostName), encrypt_credential(:Password, :UserID), :UseSSL, :AuthType); ";
}

const char *SqlQuery::DeleteSmtp()
{
	return " DELETE FROM `MT_SMTP` WHERE `SmtpID` = :SmtpID; ";
}

const char *SqlQuery::UpdateAccountPrimarySmtp()
{
	return " UPDATE MT_ACCOUNT SET `PrimarySmtpID` = :PrimarySmtpID WHERE `AccountID` = :AccountID; ";
}

const char *SqlQuery::SelectSmtpDetail()
{
	return " SELECT `SmtpID`, `HostName`, `Port`, decrypt_credential(EncryptedUserID, HostName), decrypt_credential(EncryptedPassword, decrypt_credential(EncryptedUserID, HostName)), `UseSSL`, `AuthType`  FROM `MT_SMTP` WHERE `SmtpID` = :SmtpID ";
}

const char *SqlQuery::UpdateSmtp()
{
	return " UPDATE `MT_SMTP` SET  `HostName` = :HostName,  `EncryptedUserID` = encrypt_credential(:UserID, :HostName),  `EncryptedPassword` = encrypt_credential(:Password, :UserID),  `Port` = :Port,  `UseSSL` = :UseSSL,  `AuthType` = :AuthType  WHERE `SmtpID` = :SmtpID;";
}

const char *SqlQuery::SelectSmtpExists()
{
	return " SELECT `SmtpID` FROM `MT_SMTP` WHERE `SmtpID`=:SmtpID; ";
}

const char *SqlQuery::InsertMessageList()
{
	return " INSERT INTO `DT_MESSAGE_LIST`(    `AccountID`,`FolderID`,            `MessageUID`,`MessageIDHeader`,`From`,`OriginalFrom`,`To`,   `OriginalTo`,`Cc`,`OriginalCc`,`Bcc`,`OriginalBcc`,`ReplyTo`,`OriginalReplyTo`,`InReplyTo`,   `References`,`Subject`,`OriginalSubject`,`SentDate`,`ReceiveDate`,`Priority`,`PreviewBody`,`AttachmentCount`,   `Flag`, `DownloadedFlag`,`MessageSize`,`StatusFlag` )  VALUES(    :AccountID, :FolderID,             :MessageUID, :MessageIDHeader, :From, :OriginalFrom, :To,    :OriginalTo, :Cc, :OriginalCc, :Bcc, :OriginalBcc, :ReplyTo, :OriginalReplyTo, :InReplyTo,    :References, :Subject, :OriginalSubject, :SentDate, :ReceiveDate, :Priority, :PreviewBody, :AttachmentCount,    :Flag, :DownloadedFlag, :MessageSize, :StatusFlag ); ";
}

const char *SqlQuery::InsertDraftMessageList()
{
	return " INSERT INTO `DT_MESSAGE_LIST`(    `AccountID`,`FolderID`,            `MessageUID`,`MessageIDHeader`,`From`,`OriginalFrom`,`To`,   `OriginalTo`,`Cc`,`OriginalCc`,`Bcc`,`OriginalBcc`,`ReplyTo`,`OriginalReplyTo`,`InReplyTo`,   `References`,`Subject`,`OriginalSubject`,`SentDate`,`ReceiveDate`,`Priority`,`PreviewBody`,`AttachmentCount`,   `Flag` ,`DownloadedFlag`,`MessageSize`,`StatusFlag`, \t`ReplyMessageID`,`ForwardMessageID`)  VALUES(    :AccountID, :FolderID,             :MessageUID, :MessageIDHeader, :From, :OriginalFrom, :To,    :OriginalTo, :Cc, :OriginalCc, :Bcc, :OriginalBcc, :ReplyTo, :OriginalReplyTo, :InReplyTo,    :References, :Subject, :OriginalSubject, :SentDate, :ReceiveDate, :Priority, :PreviewBody, :AttachmentCount,    :Flag, :DownloadedFlag, :MessageSize, :StatusFlag, \t:ReplyMessageID, :ForwardMessageID); ";
}

const char *SqlQuery::SelectMessageDetailWithReplyForward()
{
	return " SELECT   `AccountID`,`FolderID`,`MessageID`,`MessageUID`,`MessageIDHeader`,`From`,`OriginalFrom`,`To`,   `OriginalTo`,`Cc`,`OriginalCc`,`Bcc`,`OriginalBcc`,`ReplyTo`,`OriginalReplyTo`,`InReplyTo`,   `References`,`Subject`,`OriginalSubject`,`SentDate`,`ReceiveDate`,`Priority`,`PreviewBody`,`AttachmentCount`,   `Flag`, `DownloadedFlag`,`MessageSize`, `ReplyMessageID`, `ForwardMessageID`  FROM `DT_MESSAGE_LIST` WHERE `AccountID` = :AccountID AND `MessageID` = :MessageID; ";
}

const char *SqlQuery::InsertMessagePart(int mode)
{
	return " INSERT INTO `DT_MESSAGE_PART`(    `AccountID`,`FolderID`,`MessageID`,`PartIndex`,`Type`,`OriginalHeader`,`MimeType`,`Charset`,   `Encoding`,`FileName`,`CID`,`Section`,`FilePath`,`DownloadedFlag`,`StatusFlag`)  VALUES(    :AccountID, :FolderID, :MessageID, :PartIndex, :Type, :OriginalHeader, :MimeType, :Charset,    :Encoding, :FileName, :CID, :Section, :FilePath, :DownloadedFlag, :StatusFlag); ";
}

const char *SqlQuery::SelectMessagePartByIndex()
{
	return " SELECT   `AccountID`,`FolderID`,`MessageID`,`PartIndex`,`Type`,`OriginalHeader`,`MimeType`,`Charset`,   `Encoding`,`FileName`,`CID`,`Section`,`FilePath`,`DownloadedFlag`  FROM `DT_MESSAGE_PART` WHERE `AccountID` = :AccountID AND `MessageID` = :MessageID AND `PartIndex` = :PartIndex; ";
}

const char *SqlQuery::SelectSettingTemplate(int mode)
{
	if (mode == 0)
		return " SELECT `Signature`,`BccMe`,`DefaultAccountID`,`NewMessageTemplate` FROM `DT_SETTING` WHERE `SettingID` = 1; ";
	if (mode == 1)
		return " SELECT `Signature`,`BccMe`,`DefaultAccountID`,`ReplyMessageTemplate` FROM `DT_SETTING` WHERE `SettingID` = 1; ";
	return " SELECT `Signature`,`BccMe`,`DefaultAccountID`,`ForwardMessageTemplate` FROM `DT_SETTING` WHERE `SettingID` = 1; ";
}

const char *SqlQuery::UpdateMessageSize(int mode)
{
	return " UPDATE `DT_MESSAGE_LIST`\tSET `MessageSize` = :MessageSize\tWHERE `AccountID` = :AccountID \tAND `MessageID` = :MessageID ;";
}

const char *SqlQuery::UpdateMessagePartCharsetEncoding()
{
	return " UPDATE `DT_MESSAGE_PART` \tSET `Charset` = :Charset, \t    `Encoding` = :Encoding \tWHERE `AccountID` = :AccountID \tAND `FolderID` = :FolderID \tAND `MessageID` = :MessageID \tAND `PartIndex` = :PartIndex ;";
}

const char *SqlQuery::UpdateMessageDownloadedFlag()
{
	return " UPDATE `DT_MESSAGE_LIST`\tSET `DownloadedFlag` = :DownloadedFlag\tWHERE `AccountID` = :AccountID \tAND `MessageID` = :MessageID ;";
}

const char *SqlQuery::UpdateMessagePartsDownloadedFlag()
{
	return " UPDATE `DT_MESSAGE_PART`\tSET `DownloadedFlag` = :DownloadedFlag\tWHERE `AccountID` = :AccountID \tAND `MessageID` = :MessageID ;";
}

const char *SqlQuery::UpdateMessageBoundarySizeStatus()
{
	return " UPDATE `DT_MESSAGE_LIST`   SET `Boundary` = :Boundary,       `MessageSize` = :MessageSize, \t    `StatusFlag` = :StatusFlag \tWHERE `MessageID` = :MessageID ;";
}

const char *SqlQuery::UpdateMessageFlag()
{
	return " UPDATE `DT_MESSAGE_LIST`   SET `Flag` = :Flag\tWHERE `MessageID` = :MessageID;";
}

const char *SqlQuery::SelectReplySourceMessage()
{
	return " SELECT   `AccountID`,`FolderID`,`MessageID`,`MessageUID`,`MessageIDHeader`,`From`,`OriginalFrom`,`To`,   `OriginalTo`,`Cc`,`OriginalCc`,`Bcc`,`OriginalBcc`,`ReplyTo`,`OriginalReplyTo`,`InReplyTo`,   `References`,`Subject`,`OriginalSubject`,`SentDate`,`ReceiveDate`,`Priority`,`PreviewBody`,`AttachmentCount`,   `Flag`  FROM `DT_MESSAGE_LIST` WHERE `MessageID` =   (SELECT `ReplyMessageID` FROM `DT_MESSAGE_LIST` WHERE `MessageID` = :MessageID)";
}

const char *SqlQuery::SelectForwardSourceMessage()
{
	return " SELECT   `AccountID`,`FolderID`,`MessageID`,`MessageUID`,`MessageIDHeader`,`From`,`OriginalFrom`,`To`,   `OriginalTo`,`Cc`,`OriginalCc`,`Bcc`,`OriginalBcc`,`ReplyTo`,`OriginalReplyTo`,`InReplyTo`,   `References`,`Subject`,`OriginalSubject`,`SentDate`,`ReceiveDate`,`Priority`,`PreviewBody`,`AttachmentCount`,   `Flag`  FROM `DT_MESSAGE_LIST` WHERE `MessageID` =   (SELECT `ForwardMessageID` FROM `DT_MESSAGE_LIST` WHERE `MessageID` = :MessageID)";
}

const char *SqlQuery::SelectEnabledAccountAddresses()
{
	return " SELECT `Name`,`Address`,`AccountID` FROM MT_ACCOUNT WHERE Enable = 1; ";
}

const char *SqlQuery::SelectAccountNameAddress()
{
	return " SELECT `Name`,`Address` FROM MT_ACCOUNT WHERE `AccountID` = :AccountID; ";
}

const char *SqlQuery::SelectMessageAccountAndFolder()
{
	return " SELECT `AccountID`,`FolderID` FROM `DT_MESSAGE_LIST` WHERE `MessageID` = :MessageID; ";
}

const char *SqlQuery::SelectMessageAccountAttachmentSize()
{
	return " SELECT `AccountID`,`AttachmentCount`,`MessageSize` FROM `DT_MESSAGE_LIST` WHERE `MessageID` = :MessageID; ";
}

const char *SqlQuery::UpdateDraftPartDownloadedFlagByIndex(int mode)
{
	return " UPDATE `DT_MESSAGE_PART`\tSET `DownloadedFlag` = :DownloadedFlag\tWHERE `AccountID` = :AccountID    AND `FolderID` = -4 \tAND `MessageID` = :MessageID \tAND `PartIndex` = :PartIndex ;";
}

const char *SqlQuery::UpdateMessageDownloadedAndAttachmentCount(int mode)
{
	return " UPDATE `DT_MESSAGE_LIST`\tSET `DownloadedFlag` = :DownloadedFlag, `AttachmentCount` = :AttachmentCount\tWHERE `MessageID` = :MessageID ;";
}

const char *SqlQuery::UpdateDraftPartsDownloadedFlag(int mode)
{
	return " UPDATE `DT_MESSAGE_PART`\tSET `DownloadedFlag` = :DownloadedFlag\tWHERE `AccountID` = :AccountID    AND `FolderID` = -4 \tAND `MessageID` = :MessageID ;";
}

const char *SqlQuery::SelectPartFilePath()
{
	return " SELECT `FilePath` FROM `DT_MESSAGE_PART`\tWHERE `MessageID` = :MessageID\tAND `PartIndex` = :PartIndex;";
}

const char *SqlQuery::UpdateDraftPartsDownloadedFlagFromIndex(int mode)
{
	return " UPDATE `DT_MESSAGE_PART`\tSET `DownloadedFlag` = :DownloadedFlag\tWHERE `AccountID` = :AccountID    AND `FolderID` = -4 \tAND `MessageID` = :MessageID \tAND `PartIndex` >= :PartIndex ;";
}

const char *SqlQuery::DeleteDraftPartByIndex(int mode)
{
	return " DELETE FROM `DT_MESSAGE_PART`\tWHERE `AccountID` = :AccountID    AND `FolderID` = -4 \tAND `MessageID` = :MessageID \tAND `PartIndex` = :PartIndex ;";
}

const char *SqlQuery::UpdateMessageAttachmentCount(int mode)
{
	return " UPDATE `DT_MESSAGE_LIST`\tSET `AttachmentCount` = :AttachmentCount\tWHERE `MessageID` = :MessageID ;";
}

const char *SqlQuery::SelectPartsFromIndex()
{
	return " SELECT `MimeType`,`FileName`,`FilePath`,`PartIndex` FROM `DT_MESSAGE_PART`\tWHERE `MessageID` = :MessageID\tAND `PartIndex` >= :PartIndex\tORDER BY `PartIndex` ASC;";
}

const char *SqlQuery::UpdatePartFilePath(int mode)
{
	return " UPDATE `DT_MESSAGE_PART`\tSET `FilePath` = :FilePath\tWHERE `MessageID` = :MessageID\tAND `PartIndex` = :PartIndex;";
}

const char *SqlQuery::DecrementPartIndicesFrom(int mode)
{
	return " UPDATE `DT_MESSAGE_PART`\tSET `PartIndex` = `PartIndex` - 1\tWHERE `MessageID` = :MessageID \tAND `PartIndex` >= :PartIndex;";
}

const char *SqlQuery::UpdateMessageDownloadedFlagById(int mode)
{
	return " UPDATE `DT_MESSAGE_LIST`\tSET `DownloadedFlag` = :DownloadedFlag\tWHERE `MessageID` = :MessageID ;";
}

const char *SqlQuery::UpdateDraftPartsDownloadedFlagFromIndexNoSpace(int mode)
{
	return " UPDATE `DT_MESSAGE_PART`\tSET `DownloadedFlag` = :DownloadedFlag\tWHERE `AccountID` = :AccountID    AND `FolderID` = -4 \tAND `MessageID` = :MessageID \tAND `PartIndex` >= :PartIndex;";
}

const char *SqlQuery::UpdatePartCharsetEncodingByMessage()
{
	return " UPDATE `DT_MESSAGE_PART`\tSET\t`Charset` = :Charset,\t`Encoding` = :Encoding\tWHERE `MessageID` = :MessageID \tAND `PartIndex` = :PartIndex ;";
}

const char *SqlQuery::SelectBaseSetting()
{
	return " SELECT  `SettingID`, `AutoFetch`, `BccMe`, `DefaultAccountID` From `DT_SETTING` WHERE `SettingID` = :SettingID; ";
}

const char *SqlQuery::SelectSignature()
{
	return " SELECT `Signature` From `DT_SETTING` WHERE `SettingID` = :SettingID; ";
}

const char *SqlQuery::UpdateAutoFetch()
{
	return " UPDATE `DT_SETTING` SET `AutoFetch` = :AutoFetch WHERE `SettingID` = :SettingID; ";
}

const char *SqlQuery::UpdateSignature()
{
	return " UPDATE `DT_SETTING` SET `Signature` = :Signature WHERE `SettingID` = :SettingID;";
}

const char *SqlQuery::UpdateBccMe()
{
	return " UPDATE `DT_SETTING` SET `BccMe` = :BccMe WHERE `SettingID` = :SettingID;";
}

const char *SqlQuery::UpdateDefaultAccountId(int byCurrentDefault)
{
	if (byCurrentDefault == 0)
		return " UPDATE `DT_SETTING` SET `DefaultAccountID` = :DefaultAccountID WHERE `SettingID` = :SettingID;";
	return " UPDATE `DT_SETTING` SET `DefaultAccountID` = :DefaultAccountID1 WHERE `DefaultAccountID` = :DefaultAccountID2;";
}

const char *SqlQuery::UpdateLeaveMessageFlag()
{
	return " UPDATE `MT_ACCOUNT` SET `LeaveMessageFlag` = :LeaveMessageFlag WHERE `AccountID` = :AccountID;";
}

const char *SqlQuery::UpdateFolderIdAcrossTables(int tableMode)
{
	if (tableMode == 0)
		return " UPDATE `DT_FOLDER` SET `FolderID` = :DestFolderID  WHERE `AccountID` = :AccountID and `FolderID` = :SrcFolderID;";
	if (tableMode == 1)
		return " UPDATE `DT_MESSAGE_LIST` SET `FolderID` = :DestFolderID  WHERE `AccountID` = :AccountID and `FolderID` = :SrcFolderID;";
	return " UPDATE `DT_MESSAGE_PART` SET `FolderID` = :DestFolderID  WHERE `AccountID` = :AccountID and `FolderID` = :SrcFolderID;";
}

const char *SqlQuery::SelectAccountUnreadSum()
{
	return "SELECT SUM(`UnreadCount`) FROM `DT_FOLDER` WHERE `AccountID` = :AccountID; ";
}

const char *SqlQuery::SelectMessageHeadersPaged()
{
	return " SELECT  `AccountID`, `FolderID`, `MessageID`, `SentDate`, `From`, `Subject`, `Flag`  FROM `DT_MESSAGE_LIST`  WHERE `AccountID` = :AccountID  AND `FolderID` = :FolderID  AND `DownloadedFlag` != :DownloadedFlag  ORDER BY :SortKey  LIMIT :Limit OFFSET 0; ";
}

const char *SqlQuery::SelectMessagePartSummaries()
{
	return "SELECT  `PartIndex`, `Type`, `FileName`, `MimeType`, `FilePath`, `DownloadedFlag`, `CID`, `Charset`  FROM  `DT_MESSAGE_PART`  WHERE `AccountID` = :AccountID AND `FolderID` = :FolderID AND `MessageID` = :MessageID; ";
}

const char *SqlQuery::SelectMessageIdsAndDates()
{
	return "SELECT  `MessageID`, `SentDate` FROM `DT_MESSAGE_LIST`  WHERE 1 = 1  AND `AccountID` = :AccountID  AND `FolderID` = :FolderID ";
}

const char *SqlQuery::SelectDownloadedBodyParts()
{
	return "SELECT `DT_MESSAGE_PART`.`MessageID`, `Type`, `Charset`, `FilePath`  FROM `DT_MESSAGE_PART`, `DT_MESSAGE_LIST`  WHERE `DT_MESSAGE_PART`.`MessageID` = `DT_MESSAGE_LIST`.`MessageID`  AND `DT_MESSAGE_PART`.`AccountID` = :AccountID  AND `DT_MESSAGE_PART`.`FolderID` = :FolderID  AND (`Type` = 0 OR `Type` = 1)  AND `DT_MESSAGE_PART`.`DownloadedFlag` = :DownloadedFlag ORDER BY `SentDate` DESC ;";
}

const char *SqlQuery::SelectPartEncoding()
{
	return " SELECT  `Encoding` FROM `DT_MESSAGE_PART`  WHERE `AccountID` = :AccountID    AND `MessageID` = :MessageID    AND `PartIndex` = :PartIndex; ";
}

const char *SqlQuery::SelectMessageUids(int mode)
{
	if (mode == 0)
		return "SELECT  `MessageUID` FROM `DT_MESSAGE_LIST` WHERE `AccountID` = :AccountID AND `FolderID` = :FolderID AND `MessageID` = :MessageID;";
	if (mode == 1)
		return "SELECT  `MessageID`,`MessageUID` FROM `DT_MESSAGE_LIST` WHERE `AccountID` = :AccountID AND `FolderID` = :FolderID AND `MessageUID` NOT IN (:MessageUID)  AND `StatusFlag` != :StatusFlag; ";
	if (mode == 2)
		return "SELECT  `MessageID`,`MessageUID` FROM `DT_MESSAGE_LIST` WHERE `AccountID` = :AccountID AND `FolderID` = :FolderID    AND `MessageUID` BETWEEN :MessageUIDb AND :MessageUIDe    AND `StatusFlag` != :StatusFlag; ";
	return "SELECT  `MessageID`,`MessageUID` FROM `DT_MESSAGE_LIST` WHERE `AccountID` = :AccountID AND `FolderID` = :FolderID    AND `StatusFlag` != :StatusFlag; ";
}

const char *SqlQuery::SelectTasks(int mode)
{
	if (mode == 0)
		return " SELECT  `AccountID`, `TaskID`, `SequenceID`, `Type`, `Process`,  `Prameter1`, `Prameter2`, `Prameter3` , `Prameter4`, `Prameter5`, `Prameter6`, `Prameter7`, `Prameter8`, `Prameter9`, `Prameter10`  FROM `DT_TASK`  WHERE `Process` = :Process  ORDER BY `TaskID` :TaskID; ";
	else if (mode == 1)
		return " SELECT COUNT(`TaskID`)  FROM `DT_TASK`  WHERE `AccountID` = :AccountID; ";
	else if (mode == 2)
		return " SELECT  `AccountID`, `TaskID`, `SequenceID`, `Type`, `Process`,  `Prameter1`, `Prameter2`, `Prameter3` , `Prameter4`, `Prameter5`, `Prameter6`, `Prameter7`, `Prameter8`, `Prameter9`, `Prameter10`  FROM `DT_TASK`  WHERE `AccountID` = :AccountID  AND `Prameter7` IN (:Prameter7); ";
	else if (mode == 3)
		return " SELECT  `AccountID`, `TaskID`, `SequenceID`, `Type`, `Process`,  `Prameter1`, `Prameter2`, `Prameter3` , `Prameter4`, `Prameter5`, `Prameter6`, `Prameter7`, `Prameter8`, `Prameter9`, `Prameter10`  FROM `DT_TASK`  WHERE `AccountID` = :AccountID  AND `Prameter7` = :Prameter7; ";
	else if (mode == 4)
		return " SELECT  `TaskID`, `AccountID`, `SequenceID`, `Type`, `Process`,  `Prameter1`, `Prameter2`, `Prameter3` , `Prameter4`, `Prameter5`, `Prameter6`, `Prameter7`, `Prameter8`, `Prameter9`, `Prameter10`  FROM `DT_TASK`  WHERE `Prameter7` = :Prameter7; ";
	else
		return " SELECT  `TaskID`, `AccountID`, `SequenceID`, `Type`, `Process`,  `Prameter1`, `Prameter2`, `Prameter3` , `Prameter4`, `Prameter5`, `Prameter6`, `Prameter7`, `Prameter8`, `Prameter9`, `Prameter10`  FROM `DT_TASK`  ORDER BY TaskID ASC  LIMIT 1; ";
}

const char *SqlQuery::SelectPartFilePaths(int mode)
{
	if (mode == 0)
		return " SELECT  `FilePath`  FROM `DT_MESSAGE_PART`  WHERE `AccountID` = :AccountID  ORDER BY `PartIndex` LIMIT 200 OFFSET :Offset; ";
	else if (mode == 1)
		return " SELECT  `MessageID`, `FilePath`  FROM `DT_MESSAGE_PART`  WHERE `AccountID` = :AccountID  AND `FolderID` = :FolderID; ";
	else if (mode == 2)
		return " SELECT  `FilePath`  FROM `DT_MESSAGE_PART`  WHERE `AccountID` = :AccountID  AND `FolderID` = :FolderID  AND `MessageID` = :MessageID; ";
	else if (mode == 3)
		return " SELECT  `FilePath`  FROM `DT_MESSAGE_PART`  WHERE `AccountID` = :AccountID  AND `FolderID` = :FolderID  AND `MessageID` IN (:MessageID); ";
	else
		return " SELECT  `FilePath`  FROM `DT_MESSAGE_PART`  WHERE `MessageID` = :MessageID; ";
}

StringBase *SqlQuery::BuildUpdateReadFlagQuery(bool markRead, int scope)
{
	StringBase *sql = new StringBase();
	if (markRead)
		sql->Append(" UPDATE `DT_MESSAGE_LIST` SET `Flag` = `Flag` | 1 ");
	else
		sql->Append(" UPDATE `DT_MESSAGE_LIST` SET `Flag` = `Flag` & ~1 ");

	if (scope > 2) {
		if (scope <= 3) {
			sql->Append(" WHERE `AccountID` = :AccountID; ");
			return sql;
		}
		if (scope <= 4) {
			sql->Append(" WHERE `AccountID` = :AccountID AND `FolderID` = :FolderID AND `MessageID` = :MessageID; ");
			return sql;
		}
		sql->Append(" ; ");
		return sql;
	}
	if (scope <= 0) {
		sql->Append(" ; ");
		return sql;
	}
	if (scope <= 1)
		sql->Append(" WHERE `AccountID` = :AccountID AND `FolderID` = :FolderID AND `MessageID` IN (:MessageID); ");
	else
		sql->Append(" WHERE `AccountID` = :AccountID AND `FolderID` = :FolderID; ");
	return sql;
}

const char *SqlQuery::SelectPartCharsetAndFilePathByType()
{
	return " SELECT  `Charset`, `FilePath` FROM `DT_MESSAGE_PART`  WHERE `MessageID` = :MessageID  AND `Type` = :Type; ";
}

const char *SqlQuery::SelectPartCharsetAndFilePathByTypeAlt()
{
	return " SELECT  `Charset`, `FilePath` FROM `DT_MESSAGE_PART`  WHERE `MessageID` = :MessageID  AND `Type` = :Type; ";
}

const char *SqlQuery::UpdateMessageFolder(bool withStatus, int mode)
{
	if (mode == 0) {
		if (withStatus)
			return " UPDATE `DT_MESSAGE_LIST` SET `FolderID` = :destFolderID  , `MessageUID` = NULL  , `StatusFlag` = :StatusFlag  WHERE `AccountID` = :AccountID  AND `FolderID` = :srcFolderID  AND `MessageID` IN (:MessageID); ";
		return " UPDATE `DT_MESSAGE_LIST` SET `FolderID` = :destFolderID  , `MessageUID` = NULL  WHERE `AccountID` = :AccountID  AND `FolderID` = :srcFolderID  AND `MessageID` IN (:MessageID); ";
	}
	if (mode == 1) {
		if (withStatus)
			return " UPDATE `DT_MESSAGE_LIST` SET `FolderID` = :destFolderID,   `MessageUID` = NULL  , `StatusFlag` = :StatusFlag  WHERE `AccountID` = :AccountID  AND `FolderID` = :srcFolderID  AND `MessageID` = :MessageID; ";
		return " UPDATE `DT_MESSAGE_LIST` SET `FolderID` = :destFolderID,   `MessageUID` = NULL  WHERE `AccountID` = :AccountID  AND `FolderID` = :srcFolderID  AND `MessageID` = :MessageID; ";
	}
	if (withStatus)
		return " UPDATE `DT_MESSAGE_LIST` SET `FolderID` = :destFolderID,   `StatusFlag` = :StatusFlag  WHERE `AccountID` = :AccountID  AND `FolderID` = :srcFolderID  AND `MessageID` = :MessageID; ";
	return " UPDATE `DT_MESSAGE_LIST` SET `FolderID` = :destFolderID  WHERE `AccountID` = :AccountID  AND `FolderID` = :srcFolderID  AND `MessageID` = :MessageID; ";
}

const char *SqlQuery::UpdateMessageFolderSync(int mode)
{
	if (mode == 0)
		return " UPDATE `DT_MESSAGE_LIST` SET `FolderID` = :destFolderID  WHERE `AccountID` = :AccountID  AND `FolderID` = :srcFolderID  AND `MessageID` IN (:MessageID); ";
	if (mode == 1)
		return " UPDATE `DT_MESSAGE_LIST` SET `FolderID` = :destFolderID,   `MessageUID` = NULL  , `StatusFlag` = :StatusFlag  WHERE `AccountID` = :AccountID  AND `FolderID` = :srcFolderID  AND `MessageID` = :MessageID; ";
	return " UPDATE `DT_MESSAGE_LIST` SET `FolderID` = :destFolderID,   `MessageUID` = :MessageUID  , `StatusFlag` = :StatusFlag  WHERE `AccountID` = :AccountID  AND `FolderID` = :srcFolderID  AND `MessageID` = :MessageID; ";
}

const char *SqlQuery::UpdateMessagePartFolder(bool withStatus, int mode)
{
	if (mode == 0) {
		if (withStatus)
			return " UPDATE `DT_MESSAGE_PART` SET `FolderID` = :destFolderID  , `StatusFlag` = :StatusFlag  WHERE `AccountID` = :AccountID  AND `FolderID` = :srcFolderID  AND `MessageID` IN (:MessageID); ";
		return " UPDATE `DT_MESSAGE_PART` SET `FolderID` = :destFolderID  WHERE `AccountID` = :AccountID  AND `FolderID` = :srcFolderID  AND `MessageID` IN (:MessageID); ";
	}
	if (mode == 1) {
		if (withStatus)
			return " UPDATE `DT_MESSAGE_PART` SET `FolderID` = :destFolderID  , `StatusFlag` = :StatusFlag  WHERE `AccountID` = :AccountID  AND `FolderID` = :srcFolderID  AND `MessageID` = :MessageID; ";
		return " UPDATE `DT_MESSAGE_PART` SET `FolderID` = :destFolderID  WHERE `AccountID` = :AccountID  AND `FolderID` = :srcFolderID  AND `MessageID` = :MessageID; ";
	}
	if (withStatus)
		return " UPDATE `DT_MESSAGE_PART` SET `FolderID` = :destFolderID  , `StatusFlag` = :StatusFlag  WHERE `AccountID` = :AccountID  AND `MessageID` = :MessageID; ";
	return " UPDATE `DT_MESSAGE_PART` SET `FolderID` = :destFolderID  WHERE `AccountID` = :AccountID  AND `MessageID` = :MessageID; ";
}

const char *SqlQuery::UpdateMessagePartFolderByMessage(int withStatus)
{
	if (withStatus == 0)
		return " UPDATE `DT_MESSAGE_PART` SET `FolderID` = :destFolderID  WHERE `AccountID` = :AccountID  AND `FolderID` = :srcFolderID  AND `MessageID` = :MessageID; ";
	return " UPDATE `DT_MESSAGE_PART` SET `FolderID` = :destFolderID  , `StatusFlag` = :StatusFlag  WHERE `AccountID` = :AccountID  AND `MessageID` = :MessageID; ";
}

const char *SqlQuery::SelectFolderIdByPath(int mode)
{
	if (mode == 0)
		return " SELECT `FolderID` FROM `DT_FOLDER` WHERE `AccountID` = :AccountID AND `FolderPath` = :FolderPath; ";
	if (mode == 1)
		return " SELECT `FolderID` FROM `DT_FOLDER`  WHERE `AccountID` = :AccountID  AND `FolderUID` = :FolderUID  AND `FolderPath` = :FolderPath; ";
	return " SELECT `FolderID` FROM `DT_FOLDER`  WHERE `AccountID` = :AccountID  AND `FolderPath` <> ''  AND (`FolderUID` || '::' || `FolderPath`) NOT IN (:strSet); ";
}

const char *SqlQuery::SelectMaxFolderId()
{
	return " SELECT MAX(`FolderID`) AS `MaxFolderID` FROM `DT_FOLDER` WHERE `AccountID` = :AccountID; ";
}

const char *SqlQuery::UpdateAccountUnreadCount(int mode)
{
	if (mode == 0)
		return " UPDATE `MT_ACCOUNT` SET  `UnreadCount` = :UnreadCount  WHERE `AccountID` = :AccountID; ";
	if (mode == 1)
		return " UPDATE `MT_ACCOUNT` SET  `UnreadCount` = `UnreadCount` - 1  WHERE `AccountID` = :AccountID; ";
	return " UPDATE `MT_ACCOUNT` SET  `UnreadCount` = `UnreadCount` + 1  WHERE `AccountID` = :AccountID; ";
}

const char *SqlQuery::UpdateFolderUnreadCount(int mode)
{
	if (mode == 0)
		return " UPDATE `DT_FOLDER` SET  `UnreadCount` = :UnreadCount  WHERE `AccountID` = :AccountID  AND `FolderID` = :FolderID; ";
	if (mode == 1)
		return " UPDATE `DT_FOLDER` SET  `UnreadCount` = `UnreadCount` - 1  WHERE `AccountID` = :AccountID  AND `FolderID` = :FolderID; ";
	if (mode == 2)
		return " UPDATE `DT_FOLDER` SET  `UnreadCount` = `UnreadCount` + 1  WHERE `AccountID` = :AccountID  AND `FolderID` = :FolderID; ";
	return " UPDATE `DT_FOLDER` SET  `UnreadCount` = `UnreadCount` + :MoveUnreadCount  WHERE `AccountID` = :AccountID  AND   `FolderID`  = :FolderID; ";
}

const char *SqlQuery::UpdateImapPathPrefix()
{
	return " UPDATE `MT_ACCOUNT` SET  `IMAPPathPrefix` = :IMAPPathPrefix  WHERE `AccountID` = :AccountID; ";
}

const char *SqlQuery::UpdateParentFolderId(int reparentChildren)
{
	if (reparentChildren == 0)
		return " UPDATE `DT_FOLDER` SET `ParentFolderID` = -5  WHERE `AccountID` = :AccountID AND  `FolderID` = :FolderID;";
	return " UPDATE `DT_FOLDER` SET `ParentFolderID` = :ParentFolderID  WHERE `AccountID` = :AccountID AND  `ParentFolderID` = :FolderID;";
}

const char *SqlQuery::SelectSettingUpdateDate()
{
	return " SELECT `UpdateDate` From `DT_SETTING` WHERE `SettingID` = :SettingID; ";
}

const char *SqlQuery::SelectFolderUpdateDate()
{
	return " SELECT `UpdateDate` From `DT_FOLDER` WHERE `AccountID` = :AccountID AND `FolderID` = :FolderID ; ";
}

const char *SqlQuery::UpdateSettingUpdateDate()
{
	return " UPDATE `DT_SETTING` SET `UpdateDate` = :UpdateDate WHERE `SettingID` = :SettingID; ";
}

const char *SqlQuery::UpdateAccountUpdateDate()
{
	return " UPDATE `MT_ACCOUNT` SET `UpdateDate` = :UpdateDate WHERE `AccountID` = :AccountID; ";
}

const char *SqlQuery::UpdateFolderUpdateDate()
{
	return " UPDATE `DT_FOLDER` SET `UpdateDate` = :UpdateDate WHERE `AccountID` = :AccountID AND `FolderID` = :FolderID; ";
}

const char *SqlQuery::SelectOldestMessage(int mode)
{
	if (mode == 0)
		return " SELECT `AccountID`,`FolderID`,`MessageID` FROM `DT_MESSAGE_LIST`  WHERE `SentDate` = (SELECT MIN(`SentDate`) FROM `DT_MESSAGE_LIST` WHERE `FolderID` IN (-1, -5)); ";
	if (mode == 1)
		return " SELECT `FolderID`,`MessageID` FROM `DT_MESSAGE_LIST`  WHERE `AccountID` = :AccountID AND `SentDate` = (SELECT MIN(`SentDate`) FROM `DT_MESSAGE_LIST` WHERE `FolderID` IN (-1, -5)); ";
	return " SELECT `MessageID` FROM `DT_MESSAGE_LIST`  WHERE `AccountID` = :AccountID AND `FolderID` = :FolderID  ORDER BY SentDate LIMIT 1; ";
}

const char *SqlQuery::SelectOldestTrashMessage(bool withServerUid)
{
	if (withServerUid)
		return " SELECT   A.AccountID,   F.FolderID,   M.MessageID,   M.SentDate  FROM   MT_ACCOUNT A,   DT_FOLDER F,   DT_MESSAGE_LIST M  WHERE A.AccountID=F.AccountID  AND   F.AccountID=M.AccountID  AND   F.FolderID=M.FolderID  AND   A.Type=0  AND   F.FolderID=-5  AND   F.FolderUID IS NOT NULL AND 0<LENGTH(F.FolderUID)  AND   F.FolderPath IS NOT NULL AND 0<LENGTH(F.FolderPath)  AND   M.MessageUID IS NOT NULL AND 0<LENGTH(M.MessageUID)  AND   M.StatusFlag <> 3  ORDER BY M.SentDate ASC  LIMIT 1; ";
	return " SELECT   A.AccountID,   F.FolderID,   M.MessageID,   M.SentDate  FROM   MT_ACCOUNT A,   DT_FOLDER F,   DT_MESSAGE_LIST M  WHERE A.AccountID=F.AccountID  AND   F.AccountID=M.AccountID  AND   F.FolderID=M.FolderID  AND   A.Type=0  AND   F.FolderID=-5  AND   (F.FolderUID IS NULL OR LENGTH(F.FolderUID) < 1) AND   (F.FolderPath IS NULL OR LENGTH(F.FolderPath) < 1) AND   (M.MessageUID IS NULL OR LENGTH(M.MessageUID) < 1) AND   M.StatusFlag <> 3  ORDER BY M.SentDate ASC  LIMIT 1; ";
}

const char *SqlQuery::SelectOldestCustomFolderMessage()
{
	return " SELECT   A.AccountID,   F.FolderID,   M.MessageID,   M.SentDate  FROM   MT_ACCOUNT A,   DT_FOLDER F,   DT_MESSAGE_LIST M  WHERE A.AccountID=F.AccountID  AND   F.AccountID=M.AccountID  AND   F.FolderID=M.FolderID  AND   A.Type=0  AND   F.FolderID>0  AND   F.FolderUID IS NOT NULL AND 0<LENGTH(F.FolderUID)  AND   F.FolderPath IS NOT NULL AND 0<LENGTH(F.FolderPath)  AND   M.MessageUID IS NOT NULL AND 0<LENGTH(M.MessageUID)  AND   M.StatusFlag <> 3  ORDER BY M.SentDate ASC  LIMIT 1; ";
}

const char *SqlQuery::SelectOldestSentFolderMessage()
{
	return " SELECT   A.AccountID,   F.FolderID,   M.MessageID,   M.SentDate  FROM   MT_ACCOUNT A,  DT_FOLDER F,   DT_MESSAGE_LIST M  WHERE A.AccountID=F.AccountID  AND   F.AccountID=M.AccountID  AND   F.FolderID=M.FolderID  AND   A.Type=0  AND   F.FolderID=-2  AND   F.FolderUID IS NOT NULL AND 0<LENGTH(F.FolderUID)  AND   F.FolderPath IS NOT NULL AND 0<LENGTH(F.FolderPath)  AND   M.MessageUID IS NOT NULL AND 0<LENGTH(M.MessageUID)  AND   M.StatusFlag <> 3  ORDER BY M.SentDate ASC  LIMIT 1; ";
}

const char *SqlQuery::SelectOldestDraftFolderMessage()
{
	return " SELECT   A.AccountID,   F.FolderID,   M.MessageID,   M.SentDate  FROM   MT_ACCOUNT A,   DT_FOLDER F,   DT_MESSAGE_LIST M  WHERE A.AccountID=F.AccountID  AND   F.AccountID=M.AccountID  AND   F.FolderID=M.FolderID  AND   A.Type=0  AND   F.FolderID=-4  AND   F.FolderUID IS NOT NULL AND 0<LENGTH(F.FolderUID)  AND   F.FolderPath IS NOT NULL AND 0<LENGTH(F.FolderPath)  AND   M.MessageUID IS NOT NULL AND 0<LENGTH(M.MessageUID)  AND   M.StatusFlag <> 3  ORDER BY M.SentDate ASC  LIMIT 1; ";
}

const char *SqlQuery::SelectOldestInboxOrPopMessage()
{
	return " SELECT   A.AccountID,   F.FolderID,   M.MessageID,   M.SentDate  FROM   MT_ACCOUNT A,   DT_FOLDER F,   DT_MESSAGE_LIST M  WHERE A.AccountID=F.AccountID  AND   F.AccountID=M.AccountID  AND   F.FolderID=M.FolderID  AND   (            (A.Type=0 AND F.FolderID=-1 AND F.FolderUID IS NOT NULL AND 0<LENGTH(F.FolderUID) AND F.FolderPath IS NOT NULL AND 0<LENGTH(F.FolderPath) AND M.MessageUID IS NOT NULL AND 0<LENGTH(M.MessageUID) AND M.StatusFlag <> 3)            OR            (A.Type=1 AND F.FolderID IN (-1, -5))        )  ORDER BY M.SentDate ASC  LIMIT 1; ";
}

const char *SqlQuery::SelectOverflowPopMessage()
{
	return " SELECT   A.AccountID,   F.FolderID,   M.MessageID,   M.SentDate  FROM   MT_ACCOUNT A,   DT_FOLDER F,   DT_MESSAGE_LIST M  WHERE A.AccountID=:AccountID  AND   A.AccountID=F.AccountID  AND   F.AccountID=M.AccountID  AND   F.FolderID=M.FolderID  AND   A.Type=1  AND   F.FolderID IN (-1, -5)  AND   M.MessageID <> :ExcludeMessageID  AND   M.StatusFlag <> 3  ORDER BY M.SentDate DESC  LIMIT 1 OFFSET :MaxMessageCount; ";
}

const char *SqlQuery::UpdateMessageListDownloadedFlag(int mode)
{
	if (mode == 0)
		return " UPDATE `DT_MESSAGE_LIST` SET `DownloadedFlag` = :DownloadedFlag WHERE `AccountID` = :AccountID AND `FolderID` = :FolderID AND `MessageID` = :MessageID; ";
	else if (mode == 1)
		return NULL;
	else if (mode == 2)
		return " UPDATE `DT_MESSAGE_LIST` SET `DownloadedFlag` = :DownloadedFlag WHERE `AccountID` = :AccountID AND `FolderID` = :FolderID; ";
	else if (mode == 3)
		return " UPDATE `DT_MESSAGE_LIST` SET `DownloadedFlag` = :DownloadedFlag WHERE `AccountID` = :AccountID; ";
	else if (mode == 4)
		return " UPDATE `DT_MESSAGE_LIST` SET `DownloadedFlag` = :DownloadedFlag WHERE `AccountID` = :AccountID AND `FolderID` = :FolderID AND `MessageID` IN (:MessageID); ";
	else if (mode == 5)
		return " UPDATE `DT_MESSAGE_LIST` SET `DownloadedFlag` = :DownloadedFlag WHERE `AccountID` = :AccountID AND `FolderID` = :FolderID AND `StatusFlag` != :StatusFlag; ";
	else if (mode == 6)
		return " UPDATE `DT_MESSAGE_LIST` SET `DownloadedFlag` = :DownloadedFlag WHERE `AccountID` = :AccountID AND `FolderID` = :FolderID AND `StatusFlag` != :StatusFlag AND `MessageID` NOT IN (:MessageID); ";
	else
		return " UPDATE `DT_MESSAGE_LIST` SET `DownloadedFlag` = :DownloadedFlag WHERE `AccountID` = :AccountID AND `MessageID` IN (:MessageIDList); ";
}

const char *SqlQuery::UpdateMessagePartDownloadedFlag(int mode)
{
	if (mode == 0)
		return " UPDATE `DT_MESSAGE_PART` SET `DownloadedFlag` = :DownloadedFlag WHERE `AccountID` = :AccountID AND `FolderID` = :FolderID AND `MessageID` = :MessageID; ";
	else if (mode == 1)
		return " UPDATE `DT_MESSAGE_PART` SET `DownloadedFlag` = :DownloadedFlag WHERE `AccountID` = :AccountID AND `FolderID` = :FolderID AND `MessageID` = :MessageID AND `PartIndex` = :PartIndex; ";
	else if (mode == 2)
		return " UPDATE `DT_MESSAGE_PART` SET `DownloadedFlag` = :DownloadedFlag WHERE `AccountID` = :AccountID AND `FolderID` = :FolderID; ";
	else if (mode == 3)
		return " UPDATE `DT_MESSAGE_PART` SET `DownloadedFlag` = :DownloadedFlag WHERE `AccountID` = :AccountID; ";
	else if (mode == 4)
		return " UPDATE `DT_MESSAGE_PART` SET `DownloadedFlag` = :DownloadedFlag WHERE `AccountID` = :AccountID AND `FolderID` = :FolderID AND `MessageID` IN (:MessageID); ";
	else if (mode == 5)
		return " UPDATE `DT_MESSAGE_PART` SET `DownloadedFlag` = :DownloadedFlag WHERE `AccountID` = :AccountID AND `FolderID` = :FolderID AND `StatusFlag` != :StatusFlag; ";
	else if (mode == 6)
		return " UPDATE `DT_MESSAGE_PART` SET `DownloadedFlag` = :DownloadedFlag WHERE `AccountID` = :AccountID AND `FolderID` = :FolderID AND `StatusFlag` != :StatusFlag AND `MessageID` NOT IN (:MessageID); ";
	else
		return " UPDATE `DT_MESSAGE_PART` SET `DownloadedFlag` = :DownloadedFlag WHERE `AccountID` = :AccountID AND `MessageID` IN (:MessageIDList); ";
}

const char *SqlQuery::SelectMessagesByStatusFlag()
{
	return " SELECT   `AccountID`,`FolderID`,`MessageID`,`MessageUID`,`MessageIDHeader`,`From`,`OriginalFrom`,`To`,   `OriginalTo`,`Cc`,`OriginalCc`,`Bcc`,`OriginalBcc`,`ReplyTo`,`OriginalReplyTo`,`InReplyTo`,   `References`,`Subject`,`OriginalSubject`,`SentDate`,`ReceiveDate`,`Priority`,`PreviewBody`,`AttachmentCount`,   `Flag`  FROM `DT_MESSAGE_LIST` WHERE `AccountID` = :AccountID AND `FolderID` = :FolderID AND `StatusFlag` = :StatusFlag ; ";
}

const char *SqlQuery::UpdateMessageListStatusFlag()
{
	return " UPDATE  `DT_MESSAGE_LIST` SET `StatusFlag` = :StatusFlag  WHERE `MessageID` = :MessageID; ";
}

const char *SqlQuery::UpdateMessagePartStatusFlag()
{
	return " UPDATE  `DT_MESSAGE_PART` SET `StatusFlag` = :StatusFlag  WHERE `MessageID` = :MessageID; ";
}

const char *SqlQuery::SelectReceivedUidCount()
{
	return " SELECT COUNT(1) FROM `DT_RECEIVED_UID_LIST`  WHERE `AccountID` = :AccountID; ";
}

const char *SqlQuery::SelectMessageFoldersByDownloadedFlag()
{
	return " SELECT `FolderID`,`MessageID` FROM `DT_MESSAGE_LIST` WHERE `AccountID` = :AccountID AND `DownloadedFlag` = :DownloadedFlag;";
}

const char *SqlQuery::SelectMessageFoldersByAccount()
{
	return " SELECT `FolderID`,`MessageID` FROM `DT_MESSAGE_LIST` WHERE `AccountID` = :AccountID;";
}

const char *SqlQuery::SelectMessageListSequence()
{
	return " SELECT `seq` from `sqlite_sequence` WHERE name='DT_MESSAGE_LIST' ;";
}

const char *SqlQuery::SelectMessageSizeByFolderAndId()
{
	return " SELECT  `AccountID`,  `MessageID`,  `MessageSize`  FROM `DT_MESSAGE_LIST`  WHERE `FolderID` = :FolderID  AND `MessageID` = :MessageID ";
}

const char *SqlQuery::SelectPartFilePathByFolderAndType()
{
	return " SELECT  `MessageID`,  `FilePath`  FROM `DT_MESSAGE_PART`  WHERE `FolderID` = :FolderID  AND `MessageID` = :MessageID  AND `Type` = :Type ";
}

const char *SqlQuery::UpdateDraftMessageList()
{
	return " UPDATE `DT_MESSAGE_LIST`  SET  `AccountID` = :NewAccountID,  `FolderID` = :NewFolderID,  `MessageUID` = :MessageUID,  `From` = :From,  `OriginalFrom` = :OriginalFrom,  `To` = :To,  `OriginalTo` = :OriginalTo,  `Cc` = :Cc,  `OriginalCc` = :OriginalCc,  `Bcc` = :Bcc,  `OriginalBcc` = :OriginalBcc,  `Subject` = :Subject,  `OriginalSubject` = :OriginalSubject,  `SentDate` = :SentDate,  `ReceiveDate` = :ReceiveDate,  `PreviewBody` = :PreviewBody,  `DownloadedFlag` = :DownloadedFlag,  `StatusFlag` = :StatusFlag  WHERE  `AccountID` = :OldAccountID AND  `FolderID`  = :OldFolderID  AND  `MessageID` = :MessageID ";
}

const char *SqlQuery::UpdateDraftPartWithCharset()
{
	return " UPDATE `DT_MESSAGE_PART`  SET  `AccountID` = :NewAccountID,  `FolderID` = :NewFolderID,  `Charset` = :Charset,  `Encoding` = :Encoding,  `DownloadedFlag` = :DownloadedFlag,  `StatusFlag` = :StatusFlag  WHERE  `AccountID` = :OldAccountID AND  `FolderID`  = :OldFolderID  AND  `MessageID` = :MessageID  AND  `Type` = :Type; ";
}

const char *SqlQuery::UpdateDraftPartWithoutCharset()
{
	return " UPDATE `DT_MESSAGE_PART`  SET  `AccountID` = :NewAccountID,  `FolderID` = :NewFolderID , `DownloadedFlag` = :DownloadedFlag,  `StatusFlag` = :StatusFlag  WHERE  `AccountID` = :OldAccountID AND  `FolderID`  = :OldFolderID  AND  `MessageID` = :MessageID  AND  `Type` = :Type; ";
}

const char *SqlQuery::SelectMessagesBeyondOffset()
{
	return "SELECT `MessageID` FROM DT_MESSAGE_LIST WHERE `AccountID` = :AccountID AND `FolderID` = :FolderID AND `DownloadedFlag` != :DownloadedFlag ORDER BY `SentDate` DESC LIMIT -1 OFFSET :Offset;";
}

const char *SqlQuery::SelectAccountCount()
{
	return "SELECT COUNT(`AccountID`) FROM `MT_ACCOUNT`; ";
}

const char *SqlQuery::SelectAccountCountByTypeAndHost()
{
	return "SELECT `Type`, `HostName`, COUNT(*) FROM `MT_ACCOUNT` GROUP BY `Type`, `HostName`;";
}

const char *SqlQuery::SelectUndownloadedMessageIds()
{
	return " SELECT `MessageID` FROM DT_MESSAGE_LIST  WHERE `AccountID` = :AccountID  AND `DownloadedFlag` <> :DownloadedFlag  LIMIT :Limit ;";
}

const char *SqlQuery::SelectUndownloadedPartMessageIds()
{
	return " SELECT `MessageID` FROM DT_MESSAGE_PART  WHERE `AccountID` = :AccountID  AND `DownloadedFlag` <> :DownloadedFlag  LIMIT :Limit ;";
}

const char *SqlQuery::SelectFolderMessageCount()
{
	return " SELECT COUNT(`MessageID`) AS Cnt FROM `DT_MESSAGE_LIST`  WHERE `AccountID` = :AccountID  AND `FolderID` = :FolderID  AND DownloadedFlag <> :DownloadedFlag; ";
}

const char *SqlQuery::SelectFolderMessageIds()
{
	return " SELECT `MessageID` FROM `DT_MESSAGE_LIST`  WHERE `AccountID` = :AccountID  AND `FolderID` = :FolderID  AND DownloadedFlag <> :DownloadedFlag; ";
}

const char *SqlQuery::SetMessageFlagBits()
{
	return " UPDATE `DT_MESSAGE_LIST` SET `Flag` = `Flag` | :Flag  WHERE `AccountID` = :AccountID  AND `FolderID` = :FolderID  AND `MessageID` = :MessageID; ";
}

const char *SqlQuery::ClearMessageFlagBits()
{
	return " UPDATE `DT_MESSAGE_LIST` SET `Flag` = `Flag` & ~:Flag  WHERE `AccountID` = :AccountID  AND `FolderID` = :FolderID  AND `MessageID` = :MessageID; ";
}

const char *SqlQuery::SelectTaskParamsByUid()
{
	return " SELECT   `Prameter9`,   `Prameter7`  FROM `DT_TASK`  WHERE `AccountID` = :AccountID  AND   `Prameter1` = :FolderID  AND   `Prameter8` = :MessageUID ";
}

const char *g_sqlCreateTables =
	" CREATE TABLE IF NOT EXISTS `MT_ACCOUNT` (    `AccountID`    INTEGER  NOT NULL PRIMARY KEY AUTOINCREMENT,    `Enable`       INTEGER  NOT NULL DEFAULT 1,    `Type`         INTEGER  NOT NULL DEFAULT 0,    `AccountName`  TEXT     NOT NULL,    `Name`         TEXT,    `Address`      TEXT     NOT NULL,    `HostName`     TEXT     NOT NULL,    `Port`         INTEGER  NOT NULL,    `EncryptedUserID`       BLOB     NOT NULL,    `EncryptedPassword`     BLOB     NOT NULL,    `UseSSL`       INTEGER  NOT NULL DEFAULT 0,    `AuthType`     INTEGER  NOT NULL DEFAULT 0,    `ViewOrder`    INTEGER  NOT NULL,    `UnreadCount`  INTEGER  NOT NULL DEFAULT 0,    `PrimarySmtpID`  INTEGER  NOT NULL DEFAULT 0,    `LeaveMessageFlag`  INTEGER  NOT NULL DEFAULT 0,    `IMAPPathPrefix`         TEXT,    `UpdateDate`\tTEXT DEFAULT NULL  );  CREATE TABLE IF NOT EXISTS `MT_SMTP` (    `SmtpID`       INTEGER  NOT NULL PRIMARY KEY AUTOINCREMENT,    `HostName`     TEXT     NOT NULL,    `Port`         INTEGER  NOT NULL,    `EncryptedUserID`       BLOB,   `EncryptedPassword`     BLOB,    `UseSSL`       INTEGER  NOT NULL DEFAULT 0,    `AuthType`     INTEGER  NOT NULL DEFAULT 0  );  CREATE TABLE IF NOT EXISTS `DT_FOLDER` (    `AccountID`                 INTEGER  NOT NULL,    `FolderID`                  INTEGER  NOT NULL,    `FolderUID`                 TEXT,    `FolderName`                TEXT,    `ParentFolderID`            INTEGER  NOT NULL DEFAULT 0,    `FolderPath`                TEXT,    `UnreadCount`               INTEGER  NOT NULL DEFAULT 0,    `UnreadCountDisplayFlag`    INTEGER  NOT NULL DEFAULT 1,    `Flag`                      INTEGER  NOT NULL DEFAULT 0,    `MaxMessageUID`             TEXT DEFAULT NULL,    `UpdateDate`                TEXT DEFAULT NULL,    PRIMARY KEY (`AccountID`, `FolderID`)  );  CREATE TABLE IF NOT EXISTS `DT_MESSAGE_LIST` (    `AccountID`             INTEGER  NOT NULL,    `FolderID`              INTEGER  NOT NULL,    `MessageID`             INTEGER  NOT NULL PRIMARY KEY AUTOINCREMENT,    `MessageUID`            TEXT,    `MessageIDHeader`       TEXT,    `From`                  TEXT,    `OriginalFrom`          TEXT,    `To`                    TEXT,    `OriginalTo`            TEXT,    `Cc`                    TEXT,    `OriginalCc`            TEXT,    `Bcc`                   TEXT,    `OriginalBcc`           TEXT,    `ReplyTo`               TEXT,    `OriginalReplyTo`       TEXT,    `InReplyTo`             TEXT,    `References`            TEXT,    `Subject`               TEXT,    `OriginalSubject`       TEXT,    `SentDate`              TEXT,    `ReceiveDate`           TEXT,    `Priority`              TEXT     NOT NULL,    `PreviewBody`           TEXT,    `AttachmentCount`       INTEGER  NOT NULL DEFAULT 0,    `Flag`                  INTEGER  NOT NULL DEFAULT 0, \t`DownloadedFlag`\t\tINTEGER NOT NULL DEFAULT 0, \t`MessageSize`\t\t\tINTEGER NOT NULL DEFAULT 0,    `StatusFlag`\t\t\tINTEGER NOT NULL DEFAULT 0,    `ReplyMessageID`\t\tINTEGER NOT NULL DEFAULT 0,    `ForwardMessageID`\t\tINTEGER NOT NULL DEFAULT 0,    `Boundary`\t\t\t\tTEXT  );  CREATE INDEX IF NOT EXISTS DT_MESSAGE_LIST_INDEX_ACCOUNTID_FOLDERID_SENTDATE ON  DT_MESSAGE_LIST (      `AccountID`, `FolderID`, `SentDate`  );  CREATE INDEX IF NOT EXISTS DT_MESSAGE_LIST_INDEX_ACCOUNTID_FOLDERID_FROM_SENTDATE ON  DT_MESSAGE_LIST (      `AccountID`, `FolderID`, `From`, `SentDate`  );  CREATE INDEX IF NOT EXISTS DT_MESSAGE_LIST_INDEX_ACCOUNTID_FOLDERID_SUBJECT_SENTDATE ON  DT_MESSAGE_LIST (      `AccountID`, `FolderID`, `Subject`, `SentDate`  );  CREATE INDEX IF NOT EXISTS DT_MESSAGE_LIST_INDEX_ACCOUNTID_FOLDERID_MESSAGEUID ON  DT_MESSAGE_LIST (      `AccountID`, `FolderID`, `MessageUID`  );  CREATE INDEX IF NOT EXISTS DT_MESSAGE_LIST_INDEX_ACCOUNTID_FOLDERID_DOWNLOADEDFLAG ON  DT_MESSAGE_LIST (      `AccountID`, `FolderID`, `DownloadedFlag`  );  CREATE INDEX IF NOT EXISTS DT_MESSAGE_LIST_INDEX_ACCOUNTID_DOWNLOADEDFLAG ON  DT_MESSAGE_LIST (      `AccountID`, `DownloadedFlag`  );  CREATE TABLE IF NOT EXISTS `DT_MESSAGE_PART` (    `AccountID`        INTEGER  NOT NULL,    `FolderID`         INTEGER  NOT NULL,    `MessageID`        INTEGER  NOT NULL,    `PartIndex`        INTEGER  NOT NULL,    `Type`             INTEGER  NOT NULL DEFAULT 0,    `OriginalHeader`   BLOB,    `MimeType`         TEXT DEFAULT 'TEXT/PLAIN',    `Charset`          TEXT DEFAULT 'US-ASCII',    `Encoding`         TEXT,    `FileName`         TEXT,    `CID`              TEXT,    `Section`          TEXT,    `FilePath`         TEXT, \t`DownloadedFlag`   INTEGER NOT NULL DEFAULT 0,    `StatusFlag`\t   INTEGER NOT NULL DEFAULT 0,    PRIMARY KEY (`AccountID`, `FolderID`, `MessageID`, `PartIndex`)  );  CREATE INDEX IF NOT EXISTS DT_MESSAGE_PART_INDEX_MESSAGEID_TYPE ON  DT_MESSAGE_PART (      `MessageID`, `Type`  );  CREATE TABLE IF NOT EXISTS `DT_RECEIVED_UID_LIST` (    `AccountID`        INTEGER  NOT NULL,    `FolderID`         INTEGER  NOT NULL,    `MessageUID`       TEXT NOT NULL,    `MessageID`        INTEGER  NOT NULL,    PRIMARY KEY (`AccountID`, `FolderID`, `MessageUID`)  );  CREATE TABLE IF NOT EXISTS `DT_SETTING` (    `SettingID`\t\t\t\t\tINTEGER,    `AutoFetch`\t\t\t\t\tINTEGER,    `Signature`\t\t\t\t\tTEXT,    `BccMe`\t\t\t\t\t\tINTEGER,    `DefaultAccountID`\t\t\tINTEGER DEFAULT -1,    `NewMessageTemplate`\t    TEXT,    `ReplyMessageTemplate`\t\tTEXT,    `ForwardMessageTemplate`\tTEXT,    `BgReceivedFlag`\tINTEGER NOT NULL DEFAULT 0,    `UpdateDate`\t\t\t\tTEXT DEFAULT NULL,    PRIMARY KEY (`SettingID`)  );  CREATE TABLE IF NOT EXISTS `DT_TASK` (    `TaskID`           INTEGER  NOT NULL PRIMARY KEY AUTOINCREMENT,    `AccountID`        INTEGER  NOT NULL,    `SequenceID`       INTEGER,    `Type`             INTEGER  NOT NULL,    `Process`          INTEGER  NOT NULL,    `Prameter1`        TEXT,    `Prameter2`        TEXT,    `Prameter3`        TEXT,    `Prameter4`        TEXT,    `Prameter5`        TEXT,    `Prameter6`        TEXT,    `Prameter7`        TEXT,    `Prameter8`        TEXT,    `Prameter9`        TEXT,    `Prameter10`       TEXT  ); ";

const char *g_sqlReserveDatabase =
	" CREATE TABLE IF NOT EXISTS `MT_DUMMY` (a);  INSERT INTO `MT_DUMMY` VALUES(zeroblob(10000000));  DROP TABLE `MT_DUMMY`; ";

const char *g_sqlSelectPopAccounts =
	" SELECT   AccountID  FROM   MT_ACCOUNT  WHERE Type=1; ";

const char *g_sqlUpdateMessageFolderUidFlagStatus =
	" UPDATE `DT_MESSAGE_LIST` SET    `FolderID` = :destFolderID  , `MessageUID` = :MessageUID  , `Flag` = :Flag  , `StatusFlag` = :StatusFlag  WHERE `MessageID` = :MessageID; ";

const char *g_sqlSelectMessageById =
	" SELECT    `AccountID`, `FolderID`, `MessageID`, `MessageUID`, `From`, `To`, `Cc`, `Bcc`,    `Subject`, `SentDate`, `AttachmentCount`, `PreviewBody`, `Flag`, `DownloadedFlag`, `StatusFlag`  FROM  `DT_MESSAGE_LIST`    WHERE `MessageID` = :MessageID; ";

const char *g_sqlSelectMessageByUid =
	" SELECT    `AccountID`, `FolderID`, `MessageID`, `MessageUID`, `From`, `To`, `Cc`, `Bcc`,    `Subject`, `SentDate`, `AttachmentCount`, `PreviewBody`, `Flag`, `DownloadedFlag`  FROM  `DT_MESSAGE_LIST`  WHERE `AccountID` = :AccountID    AND `FolderID` = :FolderID    AND `MessageUID` = :MessageUID; ";

const char *g_sqlSelectUndownloadedMessages =
	" SELECT    `AccountID`, `FolderID`, `MessageID`, `MessageUID`, `From`, `To`, `Cc`, `Bcc`,    `Subject`, `SentDate`, `AttachmentCount`, `PreviewBody`, `Flag`, `DownloadedFlag`  FROM  `DT_MESSAGE_LIST`  WHERE `AccountID` = :AccountID    AND `FolderID` = :FolderID    AND `DownloadedFlag` = :DownloadedFlag    AND `StatusFlag` != :StatusFlag; ";

const char *g_sqlSelectMessageListPaged =
	" SELECT    `AccountID`, `FolderID`, `MessageID`, `MessageUID`, `From`, `To`, `Cc`, `Bcc`,    `Subject`, `SentDate`, `AttachmentCount`, `PreviewBody`, `Flag`, `DownloadedFlag`, `StatusFlag`  FROM `DT_MESSAGE_LIST`  WHERE `AccountID` = :AccountID  AND `FolderID` = :FolderID  AND `DownloadedFlag` != :DownloadedFlag  ORDER BY :SortKey  LIMIT :Limit OFFSET :Offset; ";

const char *g_sqlSelectMessageCount =
	" SELECT COUNT(`MessageID`) AS Cnt FROM `DT_MESSAGE_LIST`  WHERE `AccountID` = :AccountID    AND `FolderID` = :FolderID; ";

const char *g_sqlUpdateMessageUid =
	" UPDATE `DT_MESSAGE_LIST` SET  `MessageUID` = :MessageUID  WHERE `AccountID` = :AccountID    AND `FolderID` = :FolderID    AND `MessageID` = :MessageID; ";

const char *g_sqlSelectUnreadMessageCount =
	" SELECT COUNT(`AccountID`) FROM `DT_MESSAGE_LIST`  WHERE `AccountID` = :AccountID  AND `FolderID` = :FolderID  AND 0 = `Flag` & 1; ";

const char *g_sqlUpdateMessageSentDate =
	" UPDATE `DT_MESSAGE_LIST` SET    `SentDate` = :SentDate  WHERE `MessageID` = :MessageID; ";

const char *g_sqlInsertMessageList =
	" INSERT INTO `DT_MESSAGE_LIST`(    `AccountID`,`FolderID`,`MessageUID`,`MessageIDHeader`,`From`,`OriginalFrom`,`To`,   `OriginalTo`,`Cc`,`OriginalCc`,`Bcc`,`OriginalBcc`,`ReplyTo`,`OriginalReplyTo`,`InReplyTo`,   `References`,`Subject`,`OriginalSubject`,`SentDate`,`ReceiveDate`,`Priority`,`PreviewBody`,`AttachmentCount`,   `Flag`, `DownloadedFlag`)  VALUES(    :AccountID, :FolderID, :MessageUID, :MessageIDHeader, :From, :OriginalFrom, :To,    :OriginalTo, :Cc, :OriginalCc, :Bcc, :OriginalBcc, :ReplyTo, :OriginalReplyTo, :InReplyTo,    :References, :Subject, :OriginalSubject, :SentDate, :ReceiveDate, :Priority, :PreviewBody, :AttachmentCount,    :Flag, :DownloadedFlag); ";

const char *g_sqlInsertMessagePart =
	" INSERT INTO `DT_MESSAGE_PART`(    `AccountID`,`FolderID`,`MessageID`,`PartIndex`,`Type`,`OriginalHeader`,    `MimeType`,`Charset`,`Encoding`,`FileName`,`CID`,`Section`,`FilePath`,`DownloadedFlag`)  VALUES(    :AccountID, :FolderID, :MessageID, :PartIndex, :Type, :OriginalHeader,    :MimeType, :Charset, :Encoding, :FileName, :CID, :Section, :FilePath, :DownloadedFlag); ";

const char *g_sqlUpdatePartDownloadedFlag =
	" UPDATE `DT_MESSAGE_PART` SET    `DownloadedFlag` = :DownloadedFlag  WHERE `AccountID` = :AccountID    AND `MessageID` = :MessageID    AND `PartIndex` = :PartIndex; ";

const char *g_sqlUpdatePartCharset =
	" UPDATE `DT_MESSAGE_PART` SET    `Charset` = :Charset  WHERE `AccountID` = :AccountID    AND `MessageID` = :MessageID    AND `PartIndex` = :PartIndex; ";

const char *g_sqlUpdateMessageFlagByUid =
	" UPDATE `DT_MESSAGE_LIST` SET `Flag` = :Flag  WHERE `AccountID` = :AccountID  AND `FolderID` = :FolderID    AND `MessageUID` = :MessageUID; ";

const char *g_sqlSelectMessageFlagByUid =
	" SELECT `Flag`,`MessageID` FROM `DT_MESSAGE_LIST`  WHERE `AccountID` = :AccountID  AND `FolderID` = :FolderID    AND `MessageUID` = :MessageUID; ";

const char *g_sqlUpdatePartCharsetAndDownloadedFlag =
	" UPDATE `DT_MESSAGE_PART` SET  `Charset` = :Charset,  `DownloadedFlag` = :DownloadedFlag  WHERE `AccountID` = :AccountID    AND `MessageID` = :MessageID    AND `PartIndex` = :PartIndex; ";

const char *g_sqlInsertReceivedUid =
	" INSERT INTO `DT_RECEIVED_UID_LIST`(    `AccountID`,`FolderID`,`MessageUID`,`MessageID`) VALUES(    :AccountID, :FolderID, :MessageUID, :MessageID); ";

const char *g_sqlSelectReceivedUid =
	" SELECT `MessageID` FROM `DT_RECEIVED_UID_LIST`  WHERE `AccountID` = :AccountID    AND `MessageUID` = :MessageUID; ";

const char *g_sqlUpdateMessageList =
	" UPDATE `DT_MESSAGE_LIST` SET   `MessageUID` = :MessageUID,    `MessageIDHeader` = :MessageIDHeader,    `From` = :From,    `OriginalFrom` = :OriginalFrom,    `To` = :To,    `OriginalTo` = :OriginalTo,    `Cc` = :Cc,    `OriginalCc` = :OriginalCc,    `Bcc` = :Bcc,    `OriginalBcc` = :OriginalBcc,    `ReplyTo` = :ReplyTo,    `OriginalReplyTo` = :OriginalReplyTo,    `InReplyTo` = :InReplyTo,    `References` = :References,    `Subject` = :Subject,    `OriginalSubject` = :OriginalSubject,    `SentDate` = :SentDate,    `ReceiveDate` = :ReceiveDate,    `Priority` = :Priority,    `PreviewBody` = :PreviewBody,    `AttachmentCount` = :AttachmentCount,    `Flag` = (`Flag` & :KeepFlagMask),    `DownloadedFlag` = :DownloadedFlag  WHERE `AccountID` = :AccountID    AND `FolderID` = :FolderID    AND `MessageID` = :MessageID; ";

const char *g_sqlUpdateMessageListPreview =
	" UPDATE `DT_MESSAGE_LIST` SET    `PreviewBody` = :PreviewBody,    `Subject` = :Subject,    `From` = :From,    `To` = :To,    `Cc` = :Cc,    `Bcc` = :Bcc,    `ReplyTo` = :ReplyTo,    `AttachmentCount` = (      SELECT COUNT(`PartIndex`) FROM `DT_MESSAGE_PART`      WHERE `Type` = 2 AND `AccountID` = :AccountID         AND `MessageID` = :MessageID     )  WHERE `AccountID` = :AccountID    AND `MessageID` = :MessageID; ";

const char *g_sqlSelectTextParts =
	" SELECT `PartIndex`, `FilePath`, UPPER(`Charset`) FROM `DT_MESSAGE_PART`  WHERE `Type` = 0    AND `AccountID` = :AccountID    AND `MessageID` = :MessageID; ";
