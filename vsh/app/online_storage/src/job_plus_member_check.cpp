/*
 * job_plus_member_check.cpp: Job_PlusMemberCheck (0x8100CF20..0x8100D50C).
 */
#include <stddef.h>
#include <scetypes.h>
#include <std/string.h>
#include <thread/thread.h>
#include <file/localfile.h>
#include <dir/dir.h>
#include <appmgr.h>

#include "plus_jobs.h"

#define ONLINE_STORAGE_ERR_IO_SHORT	((int)0x8010810B)
#define POSIX_ERR_EEXIST		((int)0x80010011)

extern "C" {
int sceAppMgrGetUserDirPath(int type, char *path, SceSize size);
int SceNpManager_BF8921C8(int *outState);
int SceShell_7FE4E732(int eventId, int (*cb)(int, int, int, void *), void *userData);
int SceShell_D4C7D2B7(int eventId, int (*cb)(int, int, int, void *), void *userData);
}

struct PlusAppStatusBuf {
	SceUInt8 header[0x38];
	SceInt32 running;
	SceUInt8 tail[0x44];
};

/* 0x8100D4FE */
int Job_PlusMemberCheck::OnShellEvent(int eventId, int eventArg, int eventFlags, void *userData)
{
	(void)eventId;
	(void)eventArg;
	(void)eventFlags;
	Job_PlusMemberCheck *self = (Job_PlusMemberCheck *)userData;
	self->Cancel();
	return 0;
}

/* 0x8100CF20 */
Job_PlusMemberCheck::Job_PlusMemberCheck(FinishCallback cb, const paf::string &titleId, void *userData)
	: paf::job::JobItem("Job_PlusMemberCheck", NULL),
	  m_callback(cb),
	  m_isMember(0),
	  m_userData(userData),
	  m_titleId(titleId)
{
	SceShell_7FE4E732(12, OnShellEvent, this);
}

/* 0x8100CF7C / 0x8100CFB0 */
Job_PlusMemberCheck::~Job_PlusMemberCheck()
{
}

/* 0x8100CFE8 */
void Job_PlusMemberCheck::Cancel(void)
{
	paf::job::JobItem::Cancel();
}

/* 0x8100CFF0 */
int Job_PlusMemberCheck::WriteLiveAreaJoin(void)
{
	int err = 0;
	char userDir[32];
	sce_paf_memset(userDir, 0, sizeof(userDir));
	int ret = sceAppMgrGetUserDirPath(2, userDir, sizeof(userDir));
	if (ret < 0)
		return ret;
	err = ret;

	paf::string dirPath(userDir);
	dirPath.append("/savedata_plus/cinfo");
	if (!paf::LocalFile::Exists(dirPath.c_str())) {
		int mk = paf::Dir::CreateRecursive(dirPath.c_str(), 6);
		if (mk != 0 && mk != POSIX_ERR_EEXIST)
			return mk;
	}

	paf::string filePath(dirPath);
	filePath.append("/la_join.dat");
	paf::common::SharedPtr<paf::File> file;
	if (!paf::LocalFile::Exists(filePath.c_str())) {
		file = paf::LocalFile::Open(filePath.c_str(), 0x203, 6, &err);
	} else {
		SceOff sz = paf::LocalFile::GetFileSize(filePath.c_str());
		if (sz >= 100)
			return err;
		file = paf::LocalFile::Open(filePath.c_str(), 0x103, 6, &err);
	}

	if (err < 0 && err != POSIX_ERR_EEXIST)
		return err;

	char entry[12];
	sce_paf_memset(entry, 0, 10);
	sce_paf_memcpy(entry, m_titleId.c_str(), 10);
	entry[sce_paf_strlen(entry)] = ',';
	int wr = file->Write(entry, 10);
	if (wr != 10)
		err = (wr < 0) ? wr : ONLINE_STORAGE_ERR_IO_SHORT;
	if (file.get() != NULL)
		file->Close();
	return err;
}

/* 0x8100D41E */
int Job_PlusMemberCheck::Run(void)
{
	paf::thread::Sleep(500);
	PlusAppStatusBuf status;
	while (sceAppMgrGetStatusByName("NPXS10035", &status) != 0 || status.running == 0) {
		if (IsCanceled())
			return 0;
		paf::thread::Sleep(16);
	}
	while (sceAppMgrGetStatusByName("NPXS10035", &status) == 0 && !IsCanceled() && status.running != 0)
		paf::thread::Sleep(16);
	paf::thread::Sleep(500);

	paf::thread::RMutex::main_thread_mutex.Lock();
	int isPlus = 0;
	if (SceNpManager_BF8921C8(&isPlus) == 0 && isPlus != 0) {
		m_isMember = 1;
		WriteLiveAreaJoin();
	}
	paf::thread::RMutex::main_thread_mutex.Unlock();
	return 0;
}

/* 0x8100D4D8 */
void Job_PlusMemberCheck::Finish(int result)
{
	SceShell_D4C7D2B7(12, OnShellEvent, this);
	if (m_callback != NULL)
		m_callback(result, m_isMember, m_userData);
}
