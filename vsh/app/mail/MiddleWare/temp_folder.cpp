#include <kernel/appmgr.h>
#include <std/stdio.h>
#include <std/string.h>
#include "directory_util.h"
#include "mw_util.h"
#include "temp_folder.h"

namespace msgmw {

TempFolder::TempFolder() : m_mountPoint(NULL)
{
	m_mutex.Create("SceMsgMwTempFolder");
}

void TempFolder::Term()
{
	RemoveDirectory(m_workPath, false, 0);
	if (m_mountPoint != NULL) {
		sceAppMgrUmount(m_mountPoint->drive_id);
		sce_paf_free(m_mountPoint);
		m_mountPoint = NULL;
	}
}

TempFolder::~TempFolder()
{
	Term();
}

int TempFolder::Init()
{
	m_mountPoint = (ScePfsRndDriveId *)sce_paf_malloc(sizeof(*m_mountPoint));
	if (m_mountPoint == NULL)
		return MSG_ERROR_OUT_OF_MEMORY;
	sce_paf_memset(m_mountPoint, 0, sizeof(*m_mountPoint));

	int err = sceAppMgrWorkDirMount(201, m_mountPoint);
	if (err != 0 && err != APPMGR_ERROR_ALREADY_MOUNTED)
		return MSG_ERROR_FILE;

	m_path = "ur0:temp/attach";
	MakeDirectory(m_path);
	m_workPath = "ur0:temp/attach/mailwork";
	MakeDirectory(m_workPath);
	RemoveDirectory(m_workPath, false, 0);
	return 0;
}

int TempFolder::CreateWorkDirectory(SceUInt64 sessionId, WorkDirectory *directory)
{
	ScopedLock lock(&m_mutex);
	paf::string path;

	AssignFormat(&path, "%s/%016llx", m_workPath.c_str(), sessionId);
	int err = MakeDirectory(path.c_str());
	if (directory != NULL) {
		sce_paf_snprintf(directory->path, sizeof(directory->path), "%s", path.c_str());
		directory->sessionId = sessionId;
	}
	return err;
}

void TempFolder::RemoveWorkDirectory(SceUInt64 sessionId)
{
	ScopedLock lock(&m_mutex);
	paf::string path;

	AssignFormat(&path, "%s/%016llx", m_workPath.c_str(), sessionId);
	RemoveDirectory(path, true, 0);
}

}
