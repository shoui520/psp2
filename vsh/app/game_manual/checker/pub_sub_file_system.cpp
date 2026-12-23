#include "pub_fs.h"

#define SUB_FS_ERROR_TOO_LONG	(-3)

CSubFileSystem::CSubFileSystem(const char *root) : m_root(NULL)
{
	if (root != NULL) {
		int length = PubStrlen(root);

		if (length == 0) {
			root = ".";
			length = 1;
		}
		m_root = new char[length + 1];
		PubStrncpy(m_root, root, length + 1);
	}
}

CSubFileSystem::~CSubFileSystem()
{
	delete[] m_root;
	m_root = NULL;
}

int CSubFileSystem::getPathMax()
{
	return PUB_PATH_MAX;
}

int CSubFileSystem::getNativePath(const char *path, char *nativePath, int size)
{
	if (m_root == NULL || path == NULL || nativePath == NULL)
		return -1;

	int rootLength = PubStrlen(m_root);
	int length = PubStrlen(path);
	if (rootLength + length + 2 > size)
		return SUB_FS_ERROR_TOO_LONG;
	PubStrncpy(nativePath, m_root, rootLength + 1);
	if (length > 0 && *path != '/')
		PubStrncat(nativePath, "/", 1);
	PubStrncat(nativePath, path, length);

	for (char *character = &nativePath[rootLength]; *character != '\0'; character++) {
		if (*character == '/')
			*character = PUB_PATH_SEPARATOR;
	}
	return 0;
}
