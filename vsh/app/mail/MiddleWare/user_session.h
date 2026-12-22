/* What the middleware has for one user. */
#ifndef MAIL_MIDDLEWARE_USER_SESSION_H
#define MAIL_MIDDLEWARE_USER_SESSION_H

#include <np/np_common.h>
#include <scetypes.h>
#include <std/string>
#include "event_manager.h"
#include "mw_sync.h"
#include "mw_types.h"
#include "server.h"

namespace msgmw {

class Config;
class LiveArea;
class MessagesDb;
class MessageText;
class ReceiveManager;
class SendManager;
class UserStorage;

class UserSession : public EventListener, public HeapObj {
public:
	UserSession(Server *server, int userId);
	virtual ~UserSession();

	int Term();
	int Init();
	void Start();

	virtual int OnEvent(IntrusivePtr<Event> event);

	/* empty when the user is not signed in to NP */
	const paf::string &GetOnlineId();
	int IsNetworkAllowed();
	int GetWebApiContext(int index);

	int ListAttachments(AttachmentList *list);
	int CreateAttachment(SceUInt64 groupId, SceUInt64 serialId, const char *serialName,
			     const char *contentType, SceSize size,
			     IntrusivePtr<FileStream> *stream);
	int CreateThumbnail(SceUInt64 groupId, SceUInt64 serialId, const char *extension,
			    SceSize size, IntrusivePtr<FileStream> *stream);
	int CommitThumbnail(SceUInt64 groupId, SceUInt64 serialId);
	void Notify(int kind, SceUInt64 sessionId);
	void NotifyNothing();

	Server *m_server;		/* +0x0C */
	MessageText *m_messageText;	/* +0x10 */
	EventManager *m_eventManager;	/* +0x14 */
	UserStorage *m_storage;		/* +0x18 */
	LiveArea *m_liveArea;		/* +0x1C */
	Config *m_config;		/* +0x20 */
	MessagesDb *m_db;		/* +0x24 */
	ReceiveManager *m_receiveManager;	/* +0x28 */
	SendManager *m_sendManager;	/* +0x2C */
	paf::string m_onlineId;		/* +0x30 */
	int m_userId;			/* +0x3C */
	SceNpOnlineId m_npOnlineId;	/* +0x40 */
	Semaphore m_startSemaphore;	/* +0x54 */
};

}

#endif
