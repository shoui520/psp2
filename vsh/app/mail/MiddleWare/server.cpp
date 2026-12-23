#include <kernel/appmgr.h>
#include <kernel/iofilemgr.h>
#include <kernel/iofilemgr_common.h>
#include <rtc.h>
#include <std/string.h>
#include "command_server.h"
#include "directory_iterator.h"
#include "directory_util.h"
#include "mw_buffer.h"
#include "process_manager.h"
#include "server.h"
#include "temp_folder.h"
#include "user_session.h"
#include "user_session_power_manager.h"

namespace msgmw {

enum {
	ATTACHMENT_LIMIT	= 0x1400000,	/* what the attachments may take */
	THUMBNAIL_LIMIT		= 199
};

Server::Server() :
	m_commandServer(NULL), m_tempFolder(NULL), m_powerManager(NULL), m_processManager(NULL)
{
	m_mutex.Create("SceMsgMwUserSessionManager");
}

Server::~Server()
{
}

void Server::CreateSession(int userId)
{
	ScopedLock lock(&m_mutex);

	if (m_sessions.find(userId) == m_sessions.end()) {
		IntrusivePtr<UserSession> session(new UserSession(this, userId));

		m_sessions[userId] = session;
		session->Init();
		m_powerManager->StartSession(session);
	}
}

int Server::Init()
{
	if (m_tempFolder == NULL) {
		m_tempFolder = new TempFolder();
		m_tempFolder->Init();
	}
	{
		paf::string path;
		Buffer buffer(sizeof(ScePfsRndDriveId));
		ScePfsRndDriveId *mountPoint = (ScePfsRndDriveId *)buffer.m_data;

		sceAppMgrAppDataMount(102, mountPoint);
		path = mountPoint->drive_id;
		AssignFormat(&m_attachDir, "%s/attach/", path.c_str());
		MakeDirectory(m_attachDir);
		AssignFormat(&m_thumbnailDir, "%s/thumbnail/", path.c_str());
		MakeDirectory(m_thumbnailDir);
	}
	if (m_processManager == NULL)
		m_processManager = new ProcessManager(this);
	if (m_commandServer == NULL) {
		m_commandServer = new CommandServer(this);

		int err = m_commandServer->Init();
		if (err != 0)
			return err;
	}
	if (m_processManager != NULL)
		m_processManager->Init();
	if (m_powerManager == NULL)
		m_powerManager = new UserSessionPowerManager();
	CreateSession(1);
	return 0;
}

void Server::Term()
{
	m_sessions.clear();
	if (m_powerManager != NULL) {
		delete m_powerManager;
		m_powerManager = NULL;
	}
	if (m_processManager != NULL) {
		m_processManager->Term();
		delete m_processManager;
		m_processManager = NULL;
	}
	if (m_commandServer != NULL) {
		m_commandServer->Term();
		delete m_commandServer;
		m_commandServer = NULL;
	}
	if (m_tempFolder != NULL) {
		m_tempFolder->Term();
		delete m_tempFolder;
		m_tempFolder = NULL;
	}
}

IntrusivePtr<UserSession> Server::FindSession(int userId)
{
	ScopedLock lock(&m_mutex);
	paf::map<int, IntrusivePtr<UserSession> >::iterator it = m_sessions.find(userId);

	if (it != m_sessions.end())
		return it->second;
	return NULL;
}

int Server::ListAttachments(int userId, AttachmentList *list)
{
	DirectoryIterator it;

	if (it.Open(m_attachDir) < 0)
		return MSG_ERROR_FILE;

	while (!it.IsEnd()) {
		IntrusivePtr<AttachmentInfo> info(new AttachmentInfo());
		paf::string name(it.GetName());

		if (sce_paf_strcmp(name.c_str(), paf::string(".").c_str()) != 0 &&
		    sce_paf_strcmp(name.c_str(), paf::string("..").c_str()) != 0) {
			Buffer buffer(name.size());
			SceSize length = name.size();
			const char *p = name.c_str();
			const char *field = p;
			int index = 0;

			/* <group>_<serial>_<serial's name>_attach.<extension> */
			for (SceSize i = 0; i < length; ++i, ++p) {
				if (*p != '_')
					continue;
				if (index == 0)
					info->m_groupId = sce_paf_strtoull(field, NULL, 16);
				else if (index == 1)
					info->m_serialId = sce_paf_strtoull(field, NULL, 16);
				else if (index == 2)
					info->m_serialName.assign(field, p - field);
				else
					break;
				field = p + 1;
				++index;
			}
			info->m_size = (SceSize)it.GetSize();
			list->push_back(info);
		}
		it.Next();
	}
	return 0;
}

/* keeps the oldest file first */
static void InsertByTime(StoredFileVector *files, const char *name, SceUInt64 time, int size)
{
	int first = 0;
	int last = files->size() - 1;

	while (first <= last) {
		int middle = (first + last) / 2;

		if (time < (*files)[middle]->m_time)
			last = middle - 1;
		else
			first = middle + 1;
	}
	files->insert(files->begin() + first, new StoredFile(name, time, size));
}

int Server::CreateAttachment(int userId, SceUInt64 groupId, SceUInt64 serialId,
			     const char *serialName, const char *contentType, SceSize size,
			     IntrusivePtr<FileStream> *stream)
{
	struct {
		const char *contentType;
		const char *extension;
	} types[] = {
		{"text/plain",			"txt"},
		{"image/jpg",			"jpg"},
		{"image/jpeg",			"jpg"},
		{"image/gif",			"gif"},
		{"image/png",			"png"},
		{"image/bmp",			"bmp"},
		{"image/tiff",			"tiff"},
		{"image/mpo",			"mpo"},
		{"audio/3gpp",			"3gpp"},
		{"text/calendar",		"ics"},
		{"application/json",		"json"},
		{"application/octet-stream",	"bin"},
	};
	const char *extension = "bin";

	for (SceUInt32 i = 0; i < sizeof(types) / sizeof(types[0]); ++i) {
		if (sce_paf_strcasecmp(contentType, types[i].contentType) == 0) {
			extension = types[i].extension;
			break;
		}
	}

	paf::string name = FormatString("%016llX_%016llX_%s_attach.%s", groupId, serialId,
					serialName, extension);
	DirectoryIterator it;

	if (it.Open(m_attachDir) < 0)
		return MSG_ERROR_FILE;

	SceIoDevInfo device;
	int clusterSize = 0x8000;

	if (sceIoDevctl("ur0:", 0x3001, NULL, 0, &device, sizeof(device)) == 0)
		clusterSize = device.clusterSize;

	{
		StoredFileVector files;
		int total = 0;

		for (; !it.IsEnd(); it.Next()) {
			int fileSize = (it.GetSize() + clusterSize - 1) & ~(clusterSize - 1);

			InsertByTime(&files, it.GetName(),
				     it.GetTime(DirectoryIterator::TIME_CREATED), fileSize);
			total += fileSize;
		}

		int excess = ((size + clusterSize - 1) & ~(clusterSize - 1)) + total -
			     ATTACHMENT_LIMIT;

		while (excess > 0) {
			if (files.size() == 0)
				break;

			StoredFileVector::iterator oldest = files.begin();

			FileRemove(m_attachDir + (*oldest)->m_name);
			files.erase(oldest);
			excess -= (*oldest)->m_size;	/* sic: the next one's */
		}
	}

	paf::string path = m_attachDir + name;

	FileRemove(path);

	IntrusivePtr<FileStream> file(new FileStream());

	if (!file->Open(path.c_str(), FileStream::OPEN_WRITE_NEW))
		return MSG_ERROR_FILE;

	SceIoStat stat;
	SceRtcTick tick;
	SceDateTime time;

	sce_paf_memset(&stat, 0, sizeof(stat));
	tick.tick = GetCurrentTick();
	sceRtcSetTick(&time, &tick);
	stat.st_ctime = time;
	sceIoChstat(path.c_str(), &stat, SCE_CST_CT);
	*stream = file;
	return 0;
}

int Server::CreateThumbnail(int userId, SceUInt64 groupId, SceUInt64 serialId,
			    const char *extension, SceSize size,
			    IntrusivePtr<FileStream> *stream)
{
	paf::string name = FormatString("%016llX_%016llX_thumbnail.%s", groupId, serialId,
					extension);
	DirectoryIterator it;

	if (it.Open(m_thumbnailDir) < 0)
		return MSG_ERROR_FILE;

	{
		StoredFileVector files;

		while (!it.IsEnd()) {
			paf::string fileName(it.GetName());

			if (fileName.find(".tmp") == paf::string::npos)
				InsertByTime(&files, fileName.c_str(),
					     it.GetTime(DirectoryIterator::TIME_CREATED),
					     it.GetSize());
			else
				FileRemove(m_thumbnailDir + fileName);
			it.Next();
		}

		int excess = files.size() - THUMBNAIL_LIMIT;

		for (int i = 0; i < excess; ++i) {
			StoredFileVector::iterator oldest = files.begin();

			FileRemove(m_thumbnailDir + (*oldest)->m_name);
			files.erase(oldest);
		}
	}

	paf::string path = m_thumbnailDir + name + ".tmp";

	FileRemove(path);

	IntrusivePtr<FileStream> file(new FileStream());

	if (!file->Open(path.c_str(), FileStream::OPEN_WRITE_NEW))
		return MSG_ERROR_FILE;

	SceIoStat stat;
	SceRtcTick tick;
	SceDateTime time;

	sce_paf_memset(&stat, 0, sizeof(stat));
	tick.tick = GetCurrentTick();
	sceRtcSetTick(&time, &tick);
	stat.st_ctime = time;
	sceIoChstat(path.c_str(), &stat, SCE_CST_CT);
	*stream = file;
	return 0;
}

int Server::CommitThumbnail(int userId, SceUInt64 groupId, SceUInt64 serialId)
{
	const char *extensions[] = {"jpg", "gif", "png", "bmp", "tiff", "mpo"};
	paf::string tempPath;
	paf::string path;

	for (SceUInt32 i = 0; i < sizeof(extensions) / sizeof(extensions[0]); ++i) {
		path = m_thumbnailDir + FormatString("%016llX_%016llX_thumbnail.%s", groupId,
						     serialId, extensions[i]);

		paf::string candidate = path + ".tmp";

		if (FileExists(candidate, NULL)) {
			tempPath = candidate;
			break;
		}
	}
	if (tempPath.size() == 0)
		return MSG_ERROR_FILE;

	FileRemove(path);
	return RenameFile(tempPath, path);
}

void Server::Notify(int userId, int kind, SceUInt64 sessionId)
{
	if (m_commandServer != NULL)
		m_commandServer->Notify(userId, kind, sessionId);
}

void Server::NotifyNothing()
{
}

}
