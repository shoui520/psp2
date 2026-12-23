#include "pub_fs.h"

CDirectory::CDirectory(CFileSystem *fs) : CFsEntry(fs)
{
	if (m_fs != NULL)
		m_fs->onCreate(this);
}

CDirectory::~CDirectory()
{
	if (m_fs != NULL)
		m_fs->onDelete(this);
	if (m_ownsFs)
		delete m_fs;
}

int CDirectory::setBase()
{
	if (m_fs == NULL)
		return -1;
	return m_fs->setBase(this);
}

CFsEntry *CDirectory::find(const char *name, bool ignoreCase)
{
	if (m_fs == NULL)
		return NULL;
	return m_fs->find(this, name, ignoreCase);
}

CFsEntry *CDirectory::getFirst()
{
	if (m_fs == NULL)
		return NULL;
	return m_fs->getFirst(this);
}

CFsEntry *CDirectory::getNext()
{
	if (m_fs == NULL)
		return NULL;
	return m_fs->getNext(this);
}

int CDirectory::closeFind()
{
	if (m_fs == NULL)
		return -1;
	return m_fs->closeFind(this);
}

CFile::CFile(CFileSystem *fs)
	: CFsEntry(fs), m_capacity(0), m_data(NULL), m_size(0), m_position(0), m_readOnly(false),
	  m_open(false)
{
	if (m_fs != NULL)
		m_fs->onCreate(this);
}

CFile::~CFile()
{
	if (m_fs != NULL)
		m_fs->onDelete(this);
	if (m_ownsFs)
		delete m_fs;
	delete[] m_data;
}

bool CFile::isOpen()
{
	if (m_fs != NULL)
		return m_fs->isOpen(this);
	if (m_data != NULL)
		return m_open;
	return false;
}

int CFile::open(bool readOnly, bool create)
{
	if (m_fs != NULL)
		return m_fs->open(this, readOnly, create);
	if (m_data == NULL)
		return -1;
	if (readOnly) {
		m_readOnly = true;
		m_open = true;
	} else if (create) {
		m_readOnly = false;
		m_open = true;
		m_size = 0;
	} else {
		m_readOnly = false;
		m_open = true;
	}
	m_position = 0;
	return 0;
}

int CFile::close()
{
	if (m_fs != NULL)
		return m_fs->close(this);
	if (m_data == NULL)
		return -1;
	m_open = false;
	return 0;
}

int CFile::seek(uint64_t offset)
{
	if (m_fs != NULL)
		return m_fs->seek(this, offset);
	if (m_data == NULL)
		return -1;
	if (m_size < offset)
		return -1;
	m_position = offset;
	return 0;
}

int CFile::read(void *data, int size)
{
	if (m_fs != NULL)
		return m_fs->read(this, data, size);
	if (m_data == NULL)
		return -1;
	if (!m_open)
		return -1;
	if (size < 0)
		return -1;
	if (size == 0)
		return 0;
	if (m_position + size > m_size)
		size = m_size - m_position;
	PubMemcpy(data, &m_data[m_position], size);
	m_position += size;
	return size;
}

int CFile::write(const void *data, int size)
{
	if (m_fs != NULL)
		return m_fs->write(this, data, size);
	if (m_data == NULL)
		return -1;
	if (!m_open || m_readOnly)
		return -1;
	if (size < 0)
		return -1;
	if (size == 0)
		return 0;
	if (m_position + size > m_capacity)
		size = m_capacity - m_position;
	PubMemcpy(&m_data[m_position], data, size);
	m_position += size;
	if (m_position > m_size)
		m_size = m_position;
	return size;
}

int64_t CFile::getSize()
{
	if (m_fs != NULL)
		return m_fs->getSize(this);
	if (m_data != NULL)
		return m_size;
	return -1;
}

CFsEntry::CFsEntry(CFileSystem *fs) : m_fs(fs), m_handle(0), m_id(0), m_ownsFs(false)
{
}

CFsEntry::~CFsEntry()
{
}

int CFsEntry::getRelativePath(char *path, int size)
{
	if (m_fs == NULL)
		return -1;
	return m_fs->getRelativePath(this, path, size);
}

int CFsEntry::getPath(char *path, int size)
{
	if (m_fs == NULL)
		return -1;
	return m_fs->getPath(this, path, size);
}

const char *CFsEntry::getName()
{
	if (m_fs == NULL)
		return NULL;
	return m_fs->getName(this);
}

PubTime CFsEntry::getTime()
{
	if (m_fs != NULL)
		return m_fs->getTime(this);

	PubTime time;

	PubMemset(&time, 0, sizeof(time));
	return time;
}

CFsEntry *CFsEntry::clone()
{
	if (m_fs == NULL)
		return NULL;
	return m_fs->clone(this);
}
