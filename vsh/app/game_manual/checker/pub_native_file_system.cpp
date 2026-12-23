#include <scetypes.h>
#include <kernel/iofilemgr.h>
#include <kernel/iofilemgr_dirent.h>
#include <kernel/iofilemgr_stat.h>
#include "pub_fs.h"

#define NATIVE_READ_MODE	0x100
#define NATIVE_WRITE_MODE	0x186

static inline CFsEntry *NewEntry(CFileSystem *fs, bool isFile)
{
	CFsEntry *entry;

	if (isFile)
		entry = new CFile(fs);
	else
		entry = new CDirectory(fs);
	return entry;
}

CNativeFileSystem::CNativeFileSystem(const char *root) : CSubFileSystem(root)
{
}

CNativeFileSystem::~CNativeFileSystem()
{
}

int CNativeFileSystem::getNativePath(CFsEntry *entry, char *nativePath, int size)
{
	if (entry == NULL)
		return -1;
	return CSubFileSystem::getNativePath(entry->m_path, nativePath, size);
}

int CNativeFileSystem::getPath(CFsEntry *entry, char *path, int size)
{
	const char *from = entry->m_path;

	if (from == NULL)
		return -1;
	if (*from == PUB_PATH_SEPARATOR)
		from++;

	int length = PubStrlen(from) + 1;
	if (length > size)
		return -1;
	PubStrncpy(path, from, length);
	return 0;
}

void CNativeFileSystem::onCreate(CFsEntry *entry)
{
	if (entry->isFile())
		entry->m_handle = PUB_HANDLE_NONE;
	else
		entry->m_handle = PUB_HANDLE_NONE;
}

int CNativeFileSystem::onDelete(CFsEntry *entry)
{
	if (entry->isFile()) {
		if (isOpen(entry))
			close(entry);
	} else {
		closeFind(entry);
	}
	if (entry->m_path != NULL)
		delete[] entry->m_path;
	entry->m_path = NULL;
	return 0;
}

const char *CNativeFileSystem::getName(CFsEntry *entry)
{
	const char *path = entry->m_path;
	const char *separator = PubStrrchr(path, PUB_PATH_SEPARATOR);

	if (separator != NULL)
		return separator + 1;
	return path;
}

PubTime CNativeFileSystem::getTime(CFsEntry *entry)
{
	PubTime time;
	char path[PUB_PATH_MAX];

	if (getNativePath(entry->m_path, path, sizeof(path)) == 0) {
		if (CNativeFs::getFileTime(path, &time) == 0)
			return time;
	}
	PubMemset(&time, 0, sizeof(time));
	return time;
}

CFsEntry *CNativeFileSystem::getEntry(const char *path)
{
	bool isFile;
	char nativePath[PUB_PATH_MAX];

	if (getNativePath(path, nativePath, sizeof(nativePath)) != 0)
		return NULL;
	if (!CNativeFs::exists(nativePath, &isFile))
		return NULL;

	if (isFile) {
		CFile *file = new CFile(this);

		file->m_path = PubDuplicate(path);
		return file;
	}

	CDirectory *directory = new CDirectory(this);

	directory->m_path = PubDuplicate(path);
	return directory;
}

CFsEntry *CNativeFileSystem::read(CFsEntry *directory, bool first, const char *name,
				  bool ignoreCase)
{
	char path[PUB_PATH_MAX];
	SceIoDirent dirent;

	if (directory == NULL || (!first && name != NULL))
		return NULL;
	if (getNativePath(directory->m_path, path, sizeof(path)) != 0)
		return NULL;
	if (first) {
		if (directory->m_handle != PUB_HANDLE_NONE)
			sceIoDclose(directory->m_handle);

		SceUID fd = sceIoDopen(path);
		directory->m_handle = fd < 0 ? PUB_HANDLE_NONE : fd;
	}

	for (;;) {
		if (sceIoDread(directory->m_handle, &dirent) <= 0)
			return NULL;
		if (PubStrcmp(dirent.d_name, "..") == 0 || PubStrcmp(dirent.d_name, ".") == 0)
			continue;
		if (name == NULL)
			break;
		if (ignoreCase) {
			if (PubIsSameName(dirent.d_name, name))
				break;
		} else {
			if (PubStrcmp(dirent.d_name, name) == 0)
				break;
		}
	}

	bool isFile = SCE_STM_ISREG(dirent.d_stat.st_mode);
	int directoryLength = PubStrlen(directory->m_path);
	int nameLength = PubStrlen(dirent.d_name);
	if (directoryLength + nameLength + 2 > PUB_PATH_MAX)
		return NULL;
	PubStrncpy(path, directory->m_path, directoryLength + 1);
	PubStrncat(path, "/", 1);
	PubStrncat(path, dirent.d_name, nameLength);

	if (isFile) {
		CFile *file = new CFile(this);

		file->m_path = PubDuplicate(path);
		return file;
	}

	CDirectory *entry = new CDirectory(this);

	entry->m_path = PubDuplicate(path);
	return entry;
}

int CNativeFileSystem::closeFind(CFsEntry *directory)
{
	if (directory == NULL)
		return -1;
	if (directory->m_handle == PUB_HANDLE_NONE)
		return -1;
	sceIoDclose(directory->m_handle);
	directory->m_handle = PUB_HANDLE_NONE;
	return 0;
}

CFsEntry *CNativeFileSystem::clone(CFsEntry *entry)
{
	if (entry == NULL || entry->m_path == NULL)
		return NULL;

	CFsEntry *copy = NewEntry(this, entry->isFile());
	const char *path = entry->m_path;

	copy->m_path = PubDuplicate(path);
	return copy;
}

int CNativeFileSystem::create(CFsEntry *directory, bool file, const char *name)
{
	char path[PUB_PATH_MAX];
	CFsEntry *existing = find(directory, name, true);

	if (existing != NULL) {
		delete existing;
		return -1;
	}
	if (getNativePath(directory->m_path, path, sizeof(path)) != 0)
		return -1;

	int directoryLength = PubStrlen(directory->m_path);
	int length = PubStrlen(path);
	int nameLength = PubStrlen(name);
	if (nameLength == 0 || length + nameLength + 2 > PUB_PATH_MAX ||
	    directoryLength + nameLength + 2 > PUB_PATH_MAX)
		return 0;
	if (length > 0)
		PubStrncat(path, "/", 1);
	PubStrncat(path, name, nameLength);
	if (file)
		return CNativeFs::createFile(path);
	return CNativeFs::createDir(path);
}

int CNativeFileSystem::remove(CFsEntry *directory, const char *name, bool force)
{
	char path[PUB_PATH_MAX];
	CFsEntry *entry = find(directory, name, false);

	if (entry == NULL)
		return -1;
	if (getNativePath(entry->m_path, path, sizeof(path)) != 0) {
		delete entry;
		return -1;
	}

	bool isFile = entry->isFile();
	delete entry;
	if (isFile)
		return CNativeFs::deleteFile(path, force);
	return CNativeFs::deleteDir(path, true, force);
}

int CNativeFileSystem::open(CFsEntry *file, bool readOnly, bool create)
{
	char path[PUB_PATH_MAX];
	SceUID fd;

	if (getNativePath(file->m_path, path, sizeof(path)) != 0)
		return -1;
	if (readOnly)
		fd = sceIoOpen(path, SCE_O_RDONLY, NATIVE_READ_MODE);
	else
		fd = sceIoOpen(path, create ? SCE_O_WRONLY | SCE_O_CREAT : SCE_O_WRONLY,
			       NATIVE_WRITE_MODE);
	file->m_handle = fd < 0 ? PUB_HANDLE_NONE : fd;
	return fd < 0 ? -1 : 0;
}

int CNativeFileSystem::close(CFsEntry *file)
{
	if (!isOpen(file))
		return -1;
	sceIoClose(file->m_handle);
	file->m_handle = PUB_HANDLE_NONE;
	return 0;
}

bool CNativeFileSystem::isOpen(CFsEntry *file)
{
	return file->m_handle != PUB_HANDLE_NONE;
}

int CNativeFileSystem::seek(CFsEntry *file, uint64_t offset)
{
	if (!isOpen(file))
		return -1;

	int ret = -1;
	if (sceIoLseek(file->m_handle, offset, SCE_SEEK_SET) >= 0)
		ret = 0;
	return ret;
}

int CNativeFileSystem::read(CFsEntry *file, void *data, int size)
{
	if (!isOpen(file))
		return -1;

	int ret = sceIoRead(file->m_handle, data, size);
	return ret < 0 ? -1 : ret;
}

int CNativeFileSystem::write(CFsEntry *file, const void *data, int size)
{
	if (!isOpen(file))
		return -1;

	int ret = sceIoWrite(file->m_handle, data, size);
	return ret < 0 ? -1 : ret;
}

int64_t CNativeFileSystem::getSize(CFsEntry *file)
{
	char path[PUB_PATH_MAX];

	if (getNativePath(file->m_path, path, sizeof(path)) != 0)
		return -1;
	return CNativeFs::getFileSize(path);
}
