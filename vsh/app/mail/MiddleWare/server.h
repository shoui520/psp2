/* The users of the middleware, and the files that their messages come with. */
#ifndef MAIL_MIDDLEWARE_SERVER_H
#define MAIL_MIDDLEWARE_SERVER_H

#include <scetypes.h>
#include <std/list>
#include <std/map>
#include <std/string>
#include <std/vector>
#include "mw_sync.h"
#include "mw_types.h"
#include "mw_util.h"

namespace msgmw {

class CommandServer;
class ProcessManager;
class TempFolder;
class UserSession;
class UserSessionPowerManager;

/* an attachment's m_status */
enum {
	ATTACHMENT_STATUS_RECEIVING	= 1,
	ATTACHMENT_STATUS_RECEIVED	= 16
};

/* a file that a message has, as the AttachmentStatus table keeps it */
class AttachmentInfo : public RefObj, public HeapObj {
public:
	AttachmentInfo() : m_groupId(0), m_serialId(0), m_status(0), m_size(0) {}
	virtual ~AttachmentInfo() {}

	SceUInt64 m_groupId;		/* +0x10: the local ID of the message's group */
	SceUInt64 m_serialId;		/* +0x18 */
	paf::string m_serialName;	/* +0x20 */
	SceUInt64 m_rowId;		/* +0x30 */
	SceUInt64 m_status;		/* +0x38 */
	SceUInt64 m_size;		/* +0x40 */
};

typedef paf::list<IntrusivePtr<AttachmentInfo> > AttachmentList;

/* a file of the attachments' directory */
class StoredFile : public RefObj {
public:
	StoredFile(const char *name, SceUInt64 time, int size) :
		m_name(name), m_time(time), m_size(size)
	{
	}
	virtual ~StoredFile() {}

	paf::string m_name;		/* +0x08 */
	SceUInt64 m_time;		/* +0x18 */
	int m_size;			/* +0x20 */
};

typedef paf::vector<IntrusivePtr<StoredFile> > StoredFileVector;

class Server {
public:
	Server();
	~Server();

	void CreateSession(int userId);
	int Init();
	void Term();
	IntrusivePtr<UserSession> FindSession(int userId);

	int ListAttachments(int userId, AttachmentList *list);
	/* a new file for an attachment, in place of the oldest ones */
	int CreateAttachment(int userId, SceUInt64 groupId, SceUInt64 serialId,
			     const char *serialName, const char *contentType, SceSize size,
			     IntrusivePtr<FileStream> *stream);
	/* a new thumbnail, which counts once it is committed */
	int CreateThumbnail(int userId, SceUInt64 groupId, SceUInt64 serialId,
			    const char *extension, SceSize size,
			    IntrusivePtr<FileStream> *stream);
	int CommitThumbnail(int userId, SceUInt64 groupId, SceUInt64 serialId);

	void Notify(int userId, int kind, SceUInt64 sessionId);
	void NotifyNothing();

	Mutex m_mutex;					/* +0x00 */
	paf::map<int, IntrusivePtr<UserSession> > m_sessions;	/* +0x28 */
	CommandServer *m_commandServer;			/* +0x34 */
	TempFolder *m_tempFolder;			/* +0x38 */
	UserSessionPowerManager *m_powerManager;	/* +0x3C */
	ProcessManager *m_processManager;		/* +0x40 */
	paf::string m_attachDir;			/* +0x44 */
	paf::string m_thumbnailDir;			/* +0x50 */
};

}

#endif
