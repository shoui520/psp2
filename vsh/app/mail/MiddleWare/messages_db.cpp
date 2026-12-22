#include "messages_db.h"
#include "mw_util.h"
#include "user_session.h"
#include "user_storage.h"

namespace msgmw {

MessagesDb::MessagesDb(UserSession *session) : m_session(session), m_opened(false)
{
	m_mutex.Create("SceMsgMwMessagesDB");
}

MessagesDb::~MessagesDb()
{
}

int MessagesDb::Open()
{
	m_db = new SqliteDb();

	paf::string path = m_session->m_storage->GetDbPath();

	/* the file that marks a corrupt database */
	if (FileExists(path + "-corrupt", NULL))
		return MSG_ERROR_DB;
	if (m_db->Open(path.c_str(), 1) != 0)
		return MSG_ERROR_DB;
	return 0;
}

int MessagesDb::Init()
{
	m_opened = Open() == 0;
	return 0;
}

void MessagesDb::Close()
{
	m_db.Reset();
}

int MessagesDb::Term()
{
	Close();
	return 0;
}

void MessagesDb::Flush()
{
}

}
