#include "FileOutputStream.h"
#include "../IbisMailEngine/PRXMain.h"
#include <kernel/threadmgr.h>

extern "C" int sceFiosKernelOverlayResolveSync(SceUID pid, int resolveFlag, const char *inPath,
					       char *outPath, SceSize maxPath);

__attribute__((noinline)) int FileOutputStream::CheckWritePath(const char *path)
{
	const char *allowedPrefixes[1] = { "ux0:/email/message/" };
	char resolved[256];
	email_memset(resolved, 0, sizeof(resolved));
	int pid = sceKernelGetProcessId();
	if (pid < 0)
		return pid;
	int res = sceFiosKernelOverlayResolveSync(pid, 1, path, resolved, sizeof(resolved) - 1);
	if (res < 0)
		return res;
	StringBase *resolvedPath = new StringBase(resolved);
	int result = static_cast<int>(0x80106A41u);
	for (unsigned int i = 0; i < 1; ++i) {
		if (resolvedPath->StartsWith(allowedPrefixes[i], 0)) {
			result = 0;
			break;
		}
	}
	if (resolvedPath)
		delete resolvedPath;
	return result;
}

FileOutputStream::FileOutputStream(IbisFile *file)
	: m_fd(-1)
	, m_file(file)
	, m_error(0)
{
	if (!file->m_path->GetString()) {
		m_error = static_cast<int>(0x80106A41u);
		return;
	}
	int check = CheckWritePath(file->m_path->GetString());
	if (check < 0) {
		m_error = check;
		return;
	}
	SceUID fd = sceIoOpen(file->m_path->GetString(), SCE_O_WRONLY | SCE_O_CREAT | 0x10000, 6);
	if (fd >= 0)
		m_fd = fd;
	else
		m_error = fd;
}

FileOutputStream::FileOutputStream(IbisFile *file, bool append)
	: m_fd(-1)
	, m_file(file)
	, m_error(0)
{
	int flags = append ? (SCE_O_WRONLY | SCE_O_CREAT | SCE_O_APPEND) : (SCE_O_WRONLY | SCE_O_CREAT);
	if (!file->m_path->GetString()) {
		m_error = static_cast<int>(0x80106A41u);
		return;
	}
	int check = CheckWritePath(file->m_path->GetString());
	if (check < 0) {
		m_error = check;
		return;
	}
	SceUID fd = sceIoOpen(file->m_path->GetString(), flags, 6);
	if (fd >= 0)
		m_fd = fd;
	else
		m_error = fd;
}

void FileOutputStream::Close()
{
	if (m_fd != -1) {
		sceIoLseek(m_fd, 0, SCE_SEEK_END);
		sceIoClose(m_fd);
		m_fd = -1;
	}
}

FileOutputStream::~FileOutputStream()
{
	if (m_fd != -1) {
		sceIoLseek(m_fd, 0, SCE_SEEK_END);
		sceIoClose(m_fd);
		m_fd = -1;
	}
	if (m_file) {
		delete m_file;
		m_file = NULL;
	}
}

int FileOutputStream::Write(const char *buffer, int offset, int length)
{
	if (m_error != 0)
		return m_error;
	int n = sceIoWrite(m_fd, buffer + offset, length);
	m_error = (n < 0) ? n : 0;
	return n;
}

void FileOutputStream::Flush()
{
}
