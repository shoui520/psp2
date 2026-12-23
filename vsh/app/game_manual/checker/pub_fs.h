/*
 * Files and directories as the checks see them: entries of a file system, which may be the
 * console's (CNativeFs) or, for a file, a block of memory.
 */
#ifndef CHECKER_PUB_FS_H
#define CHECKER_PUB_FS_H

#include <stddef.h>
#include <stdint.h>
#include "pub_crt.h"

#define PUB_PATH_MAX		256
#define PUB_PATH_SEPARATOR	'/'
#define PUB_HANDLE_NONE		(-1LL)
/* the types of a stat's mode */
#define PUB_MODE_TYPE		0xf000
#define PUB_MODE_DIRECTORY	0x1000
#define PUB_MODE_FILE		0x2000

class CFileSystem;

/* a file or a directory */
class CFsEntry {
public:
	CFsEntry(CFileSystem *fs);
	virtual ~CFsEntry();

	virtual int getRelativePath(char *path, int size);
	virtual int getPath(char *path, int size);
	virtual bool isFile() = 0;
	virtual const char *getName();
	virtual PubTime getTime();
	virtual CFsEntry *clone();

	CFileSystem *m_fs;
	/* the file system's own: an open handle and the path */
	int64_t m_handle;
	union {
		char *m_path;
		int64_t m_id;
	};
	bool m_ownsFs;
};

class CDirectory : public CFsEntry {
public:
	CDirectory(CFileSystem *fs);
	virtual ~CDirectory();

	virtual bool isFile()
	{
		return false;
	}
	/* makes it the one that relative paths start from */
	virtual int setBase();

	CFsEntry *find(const char *name, bool ignoreCase);
	CFsEntry *getFirst();
	CFsEntry *getNext();
	int closeFind();
};

class CFile : public CFsEntry {
public:
	CFile(CFileSystem *fs);
	virtual ~CFile();

	virtual bool isFile()
	{
		return true;
	}

	bool isOpen();
	int open(bool readOnly, bool create);
	int close();
	int seek(uint64_t offset);
	int read(void *data, int size);
	int write(const void *data, int size);
	int64_t getSize();

	/* a file in memory, one without a file system */
	uint32_t m_capacity;
	uint8_t *m_data;
	uint32_t m_size;
	uint32_t m_position;
	bool m_readOnly;
	bool m_open;
};

/* goes through a directory's entries, down into directories and back */
class CFsWalker {
public:
	CFsWalker(CFsEntry *entry, bool owns);
	virtual ~CFsWalker();

	/* into the directory it is at: to the entry of a name, the next or the first */
	int down(bool *moved, bool next, const char *name);
	/* to the entry after the one it is at */
	int next(bool *moved);

	struct Level {
		Level(Level *next, CFsEntry *entry) : m_next(next), m_entry(entry)
		{
		}

		Level *m_next;
		CFsEntry *m_entry;
	};

	CFsEntry *m_current;
	Level *m_levels;
	bool m_owns;
};

class CFileSystem {
public:
	CFileSystem();
	virtual ~CFileSystem();

	virtual int getPathMax() = 0;
	virtual int getPath(CFsEntry *entry, char *path, int size) = 0;
	virtual int setBase(CFsEntry *entry);
	virtual int getRelativePath(CFsEntry *entry, char *path, int size);
	virtual void onCreate(CFsEntry *entry) = 0;
	virtual int onDelete(CFsEntry *entry) = 0;
	virtual const char *getName(CFsEntry *entry) = 0;
	virtual PubTime getTime(CFsEntry *entry) = 0;
	virtual CFsEntry *getEntry(const char *path) = 0;
	virtual CFsEntry *find(CFsEntry *directory, const char *name, bool ignoreCase) = 0;
	virtual CFsEntry *findFile(CFsEntry *directory, const char *name, bool ignoreCase);
	virtual CFsEntry *findDirectory(CFsEntry *directory, const char *name, bool ignoreCase);
	virtual CFsEntry *getFirst(CFsEntry *directory) = 0;
	virtual CFsEntry *getNext(CFsEntry *directory) = 0;
	virtual int closeFind(CFsEntry *directory) = 0;
	virtual int flush() = 0;
	virtual CFsEntry *getRoot()
	{
		return getEntry("");
	}
	virtual CFsEntry *clone(CFsEntry *entry) = 0;
	virtual int createFile(CFsEntry *directory, const char *name)
	{
		return create(directory, true, name);
	}
	virtual int createDirectory(CFsEntry *directory, const char *name)
	{
		return create(directory, false, name);
	}
	virtual int create(CFsEntry *directory, bool file, const char *name) = 0;
	virtual int remove(CFsEntry *directory, const char *name, bool force) = 0;
	virtual int open(CFsEntry *file, bool readOnly, bool create) = 0;
	virtual int close(CFsEntry *file) = 0;
	virtual bool isOpen(CFsEntry *file) = 0;
	virtual int seek(CFsEntry *file, uint64_t offset) = 0;
	virtual int read(CFsEntry *file, void *data, int size) = 0;
	virtual int write(CFsEntry *file, const void *data, int size) = 0;
	virtual int64_t getSize(CFsEntry *file) = 0;

	char *m_base;
};

/* a file system below a directory of another */
class CSubFileSystem : public CFileSystem {
public:
	CSubFileSystem(const char *root);
	virtual ~CSubFileSystem();

	virtual int getPathMax();
	virtual int getNativePath(const char *path, char *nativePath, int size);
	virtual int getNativePath(CFsEntry *entry, char *nativePath, int size) = 0;

	char *m_root;
};

class CNativeFileSystem : public CSubFileSystem {
public:
	CNativeFileSystem(const char *root);
	virtual ~CNativeFileSystem();

	virtual int getPath(CFsEntry *entry, char *path, int size);
	virtual void onCreate(CFsEntry *entry);
	virtual int onDelete(CFsEntry *entry);
	virtual const char *getName(CFsEntry *entry);
	virtual PubTime getTime(CFsEntry *entry);
	virtual CFsEntry *getEntry(const char *path);
	virtual CFsEntry *find(CFsEntry *directory, const char *name, bool ignoreCase)
	{
		return read(directory, true, name, ignoreCase);
	}
	virtual CFsEntry *getFirst(CFsEntry *directory)
	{
		return read(directory, true, NULL, false);
	}
	virtual CFsEntry *getNext(CFsEntry *directory)
	{
		return read(directory, false, NULL, false);
	}
	virtual int closeFind(CFsEntry *directory);
	virtual int flush()
	{
		return 0;
	}
	virtual CFsEntry *clone(CFsEntry *entry);
	virtual int create(CFsEntry *directory, bool file, const char *name);
	virtual int remove(CFsEntry *directory, const char *name, bool force);
	virtual int open(CFsEntry *file, bool readOnly, bool create);
	virtual int close(CFsEntry *file);
	virtual bool isOpen(CFsEntry *file);
	virtual int seek(CFsEntry *file, uint64_t offset);
	virtual int read(CFsEntry *file, void *data, int size);
	virtual int write(CFsEntry *file, const void *data, int size);
	virtual int64_t getSize(CFsEntry *file);
	using CSubFileSystem::getNativePath;
	virtual int getNativePath(CFsEntry *entry, char *nativePath, int size);
	/* a directory's entry: the first again or the next, of the name when one is given */
	virtual CFsEntry *read(CFsEntry *directory, bool first, const char *name, bool ignoreCase);
};

/* the console's files by their paths */
class CNativeFs {
public:
	static CFileSystem *create(const char *root);
	static int createDir(const char *path);
	static bool exists(const char *path, bool *isFile);
	/* a file with a file system of its own; made when it is not one that must exist */
	static CFile *openFile(const char *path, bool mustExist);
	static int64_t getFileSize(const char *path);
	static int getFileTime(const char *path, PubTime *time);
	static int deleteFile(const char *path, bool force);
	static int createFile(const char *path);
	static int deleteDir(const char *path, bool recursive, bool force);
};

#endif
