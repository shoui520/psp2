#include "FileInputStream.h"
#include "../IbisMailEngine/PRXMain.h"
#include <kernel/threadmgr.h>

extern "C" int sceFiosKernelOverlayResolveSync(SceUID pid, int resolveFlag, const char *inPath,
					       char *outPath, SceSize maxPath);

void FileInputStream::SetReadLimit(int limit)
{
	if (m_fd != -1) {
		SceIoStat stat;
		sceIoGetstatByFd(m_fd, &stat);
		m_readLimit = limit;
	}
}

FileInputStream::FileInputStream(IbisFile *file, bool ownFile)
	: m_fd(-1)
	, m_error(0)
	, m_file(file)
	, m_ownFile(ownFile)
	, m_readLimit(-1)
	, m_readBytes(0)
{
	if (!file->m_path->GetString()) {
		m_error = static_cast<int>(0x80106A41u);
		return;
	}
	const char *path = file->m_path->GetString();
	StringBase *origPath = new StringBase(path);
	const char *resolvedPrefixes[2] = { "ux0:/email/message/", "ux0:/calendar/" };
	const char *rawPrefixes[1] = { "photo0:/" };
	char resolved[256];
	email_memset(resolved, 0, sizeof(resolved));
	int check = sceKernelGetProcessId();
	if (check >= 0) {
		int res = sceFiosKernelOverlayResolveSync(check, 0, path, resolved, sizeof(resolved) - 1);
		if (res >= 0) {
			StringBase *resolvedPath = new StringBase(resolved);
			bool allowed = false;
			for (unsigned int i = 0; i < 2; ++i) {
				if (resolvedPath->StartsWith(resolvedPrefixes[i], 0)) {
					allowed = true;
					break;
				}
			}
			if (!allowed) {
				for (unsigned int i = 0; i < 1; ++i) {
					if (origPath->StartsWith(rawPrefixes[i], 0)) {
						allowed = true;
						break;
					}
				}
			}
			check = allowed ? 0 : static_cast<int>(0x80106A41u);
			if (origPath)
				delete origPath;
			if (resolvedPath)
				delete resolvedPath;
		} else {
			if (origPath)
				delete origPath;
			check = res;
		}
	} else {
		if (origPath)
			delete origPath;
	}
	if (check < 0) {
		m_error = check;
		return;
	}
	SceUID fd = sceIoOpen(file->m_path->GetString(), SCE_O_RDONLY, 0);
	if (fd >= 0)
		m_fd = fd;
	else
		m_error = fd;
	if (m_fd != -1) {
		SceIoStat stat;
		sceIoGetstatByFd(m_fd, &stat);
		m_readLimit = 0x7FFFFFFF;
	}
}

void FileInputStream::Close()
{
	if (m_fd != -1) {
		sceIoClose(m_fd);
		m_fd = -1;
	}
}

FileInputStream::~FileInputStream()
{
	if (m_fd != -1) {
		sceIoClose(m_fd);
		m_fd = -1;
	}
	if (m_ownFile && m_file) {
		delete m_file;
		m_file = NULL;
	}
}

int FileInputStream::Read(char *buffer, int offset, int length)
{
	if (!buffer)
		return 0;
	if (m_error != 0)
		return m_error;
	int toRead = length;
	if (m_readBytes + toRead > m_readLimit)
		toRead = m_readLimit - m_readBytes;
	int n = sceIoRead(m_fd, buffer + offset, toRead);
	if (n >= 0)
		m_readBytes += n;
	return n;
}

int FileInputStream::Read()
{
	IbisScopedLock lock(m_mutex);
	if (m_readBytes >= m_readLimit)
		return -1;
	char buf[1];
	int n = sceIoRead(m_fd, buf, 1);
	if (n == 0)
		return -1;
	if (n < 0)
		return n;
	++m_readBytes;
	return static_cast<unsigned char>(buf[0]);
}

int FileInputStream::Skip(int count)
{
	if (m_readBytes > m_readLimit)
		return 0;
	int maxSkip = m_readLimit - m_readBytes;
	if (count > maxSkip)
		count = maxSkip;
	SceOff pos = sceIoLseek(m_fd, static_cast<SceOff>(count), SCE_SEEK_CUR);
	if (pos < 0)
		return static_cast<int>(pos);
	int prev = m_readBytes;
	m_readBytes = static_cast<int>(pos);
	return static_cast<int>(pos) - prev;
}
