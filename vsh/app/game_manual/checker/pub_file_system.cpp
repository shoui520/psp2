#include "pub_fs.h"

CFileSystem::CFileSystem() : m_base(NULL)
{
}

CFileSystem::~CFileSystem()
{
	delete[] m_base;
	m_base = NULL;
}

int CFileSystem::setBase(CFsEntry *entry)
{
	int size = getPathMax();
	char *path = new char[size];

	int ret = getPath(entry, path, size);
	if (ret != 0) {
		delete[] path;
		return ret;
	}
	delete[] m_base;
	m_base = path;
	return 0;
}

int CFileSystem::getRelativePath(CFsEntry *entry, char *path, int size)
{
	if (m_base == NULL || m_base[0] == '\0')
		return getPath(entry, path, size);

	int fullSize = getPathMax();
	char *full = new char[fullSize];

	int ret = getPath(entry, full, fullSize);
	if (ret != 0) {
		delete[] full;
		return ret;
	}

	int baseLength = PubStrlen(m_base);
	int length = PubStrlen(full);
	if (length > baseLength + 1 && PubStrncmp(m_base, full, baseLength) == 0 &&
	    full[baseLength] == PUB_PATH_SEPARATOR && size > length - baseLength - 1) {
		PubStrncpy(path, &full[baseLength + 1], length - baseLength - 1);
		path[length - baseLength - 1] = '\0';
		delete[] full;
		return 0;
	}
	delete[] full;
	return -1;
}

CFsEntry *CFileSystem::findFile(CFsEntry *directory, const char *name, bool ignoreCase)
{
	CFsEntry *entry = find(directory, name, ignoreCase);

	if (entry != NULL) {
		if (entry->isFile())
			return entry;
		delete entry;
	}
	return NULL;
}

CFsEntry *CFileSystem::findDirectory(CFsEntry *directory, const char *name, bool ignoreCase)
{
	CFsEntry *entry = find(directory, name, ignoreCase);

	if (entry != NULL) {
		if (!entry->isFile())
			return entry;
		delete entry;
	}
	return NULL;
}
