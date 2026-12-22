#include <kernel/appmgr.h>
#include <std/string.h>
#include "mw_util.h"
#include "user_storage.h"

namespace msgmw {

UserStorage::UserStorage(UserSession *session) : m_session(session), m_mountPoint(NULL)
{
}

int UserStorage::Term()
{
	if (m_mountPoint != NULL) {
		sceAppMgrUmount(m_mountPoint->drive_id);
		sce_paf_free(m_mountPoint);
		m_mountPoint = NULL;
	}
	return 0;
}

UserStorage::~UserStorage()
{
	Term();
}

int UserStorage::Init()
{
	m_mountPoint = (ScePfsRndDriveId *)sce_paf_malloc(sizeof(*m_mountPoint));
	if (m_mountPoint == NULL)
		return MSG_ERROR_OUT_OF_MEMORY;
	sce_paf_memset(m_mountPoint, 0, sizeof(*m_mountPoint));

	int err = sceAppMgrAppDataMount(102, m_mountPoint);
	if (err != 0 && err != APPMGR_ERROR_ALREADY_MOUNTED)
		return MSG_ERROR_FILE;

	m_path = m_mountPoint->drive_id;
	return 0;
}

paf::string UserStorage::GetDbPath() const
{
	return FormatString("%s/messages.db", m_path.c_str());
}

paf::string UserStorage::GetCorruptMarkPath() const
{
	return FormatString("%s/messages.db-corrupt", m_path.c_str());
}

paf::string UserStorage::GetConfigPath() const
{
	return FormatString("%s/mwconfig.bin", m_path.c_str());
}

paf::string UserStorage::GetConfigTempPath() const
{
	return FormatString("%s/mwconfig.bin.temp", m_path.c_str());
}

paf::string UserStorage::GetResendListPath() const
{
	return FormatString("%s/resend.dat", m_path.c_str());
}

paf::string UserStorage::GetResendDataPath() const
{
	return FormatString("%s/resend.bin", m_path.c_str());
}

}
