#include <np/np_manager/np_manager.h>
#include <std/string.h>
#include "app.h"
#include "config.h"
#include "live_area.h"
#include "message_text.h"
#include "messages_db.h"
#include "receive_manager.h"
#include "send_manager.h"
#include "user_session.h"
#include "user_storage.h"

extern "C" int SceNpManager_A775A452(void);

namespace msgmw {

UserSession::UserSession(Server *server, int userId) :
	m_server(server), m_messageText(NULL), m_eventManager(NULL), m_storage(NULL),
	m_liveArea(NULL), m_config(NULL), m_db(NULL), m_receiveManager(NULL), m_sendManager(NULL),
	m_onlineId(""), m_userId(userId)
{
	m_startSemaphore.Create("", 0, 1);
}

int UserSession::Term()
{
	if (m_sendManager != NULL)
		m_sendManager->CancelAll();
	if (m_receiveManager != NULL)
		m_receiveManager->CancelAll();
	if (m_eventManager != NULL)
		m_eventManager->ClearListeners();
	if (m_sendManager != NULL) {
		m_sendManager->Term();
		m_sendManager->Release();
		m_sendManager = NULL;
	}
	if (m_receiveManager != NULL) {
		m_receiveManager->Term();
		m_receiveManager->Release();
		m_receiveManager = NULL;
	}
	if (m_liveArea != NULL) {
		m_liveArea->Term();
		delete m_liveArea;
		m_liveArea = NULL;
	}
	if (m_db != NULL) {
		m_db->Term();
		delete m_db;
		m_db = NULL;
	}
	if (m_config != NULL) {
		delete m_config;
		m_config = NULL;
	}
	if (m_storage != NULL) {
		m_storage->Term();
		delete m_storage;
		m_storage = NULL;
	}
	if (m_eventManager != NULL) {
		m_eventManager->Term();
		delete m_eventManager;
		m_eventManager = NULL;
	}
	if (m_messageText != NULL) {
		m_messageText->Term();
		delete m_messageText;
		m_messageText = NULL;
	}
	return 0;
}

UserSession::~UserSession()
{
	Term();
}

int UserSession::Init()
{
	int err;

	if (m_messageText == NULL) {
		m_messageText = new MessageText(this);
		err = m_messageText->Init();
		if (err != 0)
			return err;
	}
	if (m_eventManager == NULL) {
		m_eventManager = new EventManager(this);
		err = m_eventManager->Init();
		if (err != 0)
			return err;
		m_eventManager->AddListener(this);
	}
	if (m_storage == NULL) {
		m_storage = new UserStorage(this);
		err = m_storage->Init();
		if (err != 0)
			return err;
	}
	if (m_config == NULL) {
		m_config = new Config(this);
		m_config->Load();
	}
	if (m_db == NULL) {
		m_db = new MessagesDb(this);
		err = m_db->Init();
		if (err != 0)
			return err;
	}
	if (m_liveArea == NULL) {
		m_liveArea = new LiveArea(this);
		err = m_liveArea->Init();
		if (err != 0)
			return err;
	}
	if (m_receiveManager == NULL) {
		m_receiveManager = new ReceiveManager(this);
		m_receiveManager->AddRef();
		err = m_receiveManager->Init();
		if (err != 0)
			return err;
		m_eventManager->AddListener(m_receiveManager);
	}
	if (m_sendManager == NULL) {
		m_sendManager = new SendManager(this);
		m_sendManager->AddRef();
		err = m_sendManager->Init();
		if (err != 0)
			return err;
		m_eventManager->AddListener(m_sendManager);
	}
	return 0;
}

void UserSession::Start()
{
	m_startSemaphore.Signal();
}

int UserSession::OnEvent(IntrusivePtr<Event> event)
{
	return 0;
}

const paf::string &UserSession::GetOnlineId()
{
	if (SceNpManager_A775A452() == 1) {
		NpManagerAccountInfo info;

		sce_paf_memset(&info, 0, sizeof(info));
		if (SceNpManager_E45E4003(&info) == 0) {
			m_onlineId = info.npId.handle.data;
			m_npOnlineId = info.npId.handle;
		} else {
			m_onlineId.assign(NULL, 0);
		}
	} else {
		m_onlineId.assign(NULL, 0);
	}
	return m_onlineId;
}

int UserSession::IsNetworkAllowed()
{
	return 1;
}

int UserSession::GetWebApiContext(int index)
{
	return msgmw::GetWebApiContext(index);
}

int UserSession::ListAttachments(AttachmentList *list)
{
	return m_server->ListAttachments(m_userId, list);
}

int UserSession::CreateAttachment(SceUInt64 groupId, SceUInt64 serialId, const char *serialName,
				  const char *contentType, SceSize size,
				  IntrusivePtr<FileStream> *stream)
{
	return m_server->CreateAttachment(m_userId, groupId, serialId, serialName, contentType,
					  size, stream);
}

int UserSession::CreateThumbnail(SceUInt64 groupId, SceUInt64 serialId, const char *extension,
				 SceSize size, IntrusivePtr<FileStream> *stream)
{
	return m_server->CreateThumbnail(m_userId, groupId, serialId, extension, size, stream);
}

int UserSession::CommitThumbnail(SceUInt64 groupId, SceUInt64 serialId)
{
	return m_server->CommitThumbnail(m_userId, groupId, serialId);
}

void UserSession::Notify(int kind, SceUInt64 sessionId)
{
	if (m_server != NULL)
		m_server->Notify(m_userId, kind, sessionId);
}

void UserSession::NotifyNothing()
{
	if (m_server != NULL)
		m_server->NotifyNothing();
}

}
