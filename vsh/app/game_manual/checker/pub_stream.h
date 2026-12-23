/*
 * What the checks read files and directories through: a path of the console's, a file of a file
 * system (pub_fs.h), a block of memory, a section of any of them or a temporary file. One object
 * goes down into directories and sections and comes back up.
 */
#ifndef CHECKER_PUB_STREAM_H
#define CHECKER_PUB_STREAM_H

#include <stdint.h>
#include "pub_crt.h"
#include "pub_fs.h"

class CStream {
public:
	enum Type {
		TYPE_NATIVE = 0,
		TYPE_FILE = 1,
		TYPE_SECTION = 2,
		TYPE_MEMORY = 3,
		TYPE_TEMPORARY = 4
	};

	/* what a file is, by the one who gave it */
	enum Kind {
		KIND_UNKNOWN = 0,
		/* one that should have been encrypted */
		KIND_PLAIN = 2
	};

	/* a type's way to do each operation */
	struct Operations {
		const char *separator;
		int (CStream::*create)(bool isFile, const char *path, int64_t size,
				       const PubTime &time, const void *source);
		int (CStream::*open)();
		int (CStream::*close)();
		bool (CStream::*isOpen)();
		int (CStream::*seek)(int64_t offset);
		int (CStream::*read)(void *data, int size);
		int (CStream::*openDirectory)();
		int (CStream::*closeDirectory)();
		bool (CStream::*isDirectoryOpen)();
		int (CStream::*enterEntry)(bool *found, bool next, const char *name);
	};

	/* what it is at; the ones it came from are linked */
	struct State {
		State() : m_time()
		{
		}

		State *m_previous;
		uint8_t m_isFile : 1;
		uint8_t m_kind : 2;
		const char *m_name;
		int64_t m_size;
		PubTime m_time;
		int m_type;
		union {
			int64_t m_handle;
			CFile *m_file;
			const uint8_t *m_data;
		};
		union {
			int64_t m_position;
			bool m_open;
			const char *m_temporaryPath;
		};
	};

	CStream(int type, void *userdata);

	__attribute__((always_inline)) int create(bool isFile, const char *path, int64_t size, const PubTime &time,
		   const void *source)
	{
		return (this->*s_operations[m_state.m_type].create)(isFile, path, size, time,
								    source);
	}
	__attribute__((always_inline)) int open()
	{
		return (this->*s_operations[m_state.m_type].open)();
	}
	__attribute__((always_inline)) int close()
	{
		return (this->*s_operations[m_state.m_type].close)();
	}
	__attribute__((always_inline)) bool isOpen()
	{
		return (this->*s_operations[m_state.m_type].isOpen)();
	}
	__attribute__((always_inline)) int seek(int64_t offset)
	{
		return (this->*s_operations[m_state.m_type].seek)(offset);
	}
	__attribute__((always_inline)) int read(void *data, int size)
	{
		return (this->*s_operations[m_state.m_type].read)(data, size);
	}
	__attribute__((always_inline)) int openDirectory()
	{
		return (this->*s_operations[m_state.m_type].openDirectory)();
	}
	__attribute__((always_inline)) int closeDirectory()
	{
		return (this->*s_operations[m_state.m_type].closeDirectory)();
	}
	__attribute__((always_inline)) bool isDirectoryOpen()
	{
		return (this->*s_operations[m_state.m_type].isDirectoryOpen)();
	}

	int rewindDirectory();
	/* the path grows by the name; the name shown may stay as it was */
	int push(int type, const char *name, bool named);
	int pop(bool keepOpen);
	/* a part of the file as a file of its own */
	int enterSection(const char *name, int64_t offset, int64_t size);
	int leaveSection();
	/* a text shown after the path */
	void clearSuffix();
	void setSuffix(const char *suffix);
	/* a temporary copy in the file's place */
	int enterTemporary(const char *path, int64_t size);
	int leaveTemporary();

	int createSection(bool isFile, const char *path, int64_t size, const PubTime &time,
			  const void *source);
	int openSection();
	int closeSection();
	bool isSectionOpen();
	int seekSection(int64_t offset);
	int readSection(void *data, int size);
	int openSectionDirectory();
	int closeSectionDirectory();
	bool isSectionDirectoryOpen();
	int enterSectionEntry(bool *found, bool next, const char *name);

	int createMemory(bool isFile, const char *path, int64_t size, const PubTime &time,
			 const void *source);
	int openMemory();
	int closeMemory();
	bool isMemoryOpen();
	int seekMemory(int64_t offset);
	int readMemory(void *data, int size);
	int openMemoryDirectory();
	int closeMemoryDirectory();
	bool isMemoryDirectoryOpen();
	int enterMemoryEntry(bool *found, bool next, const char *name);

	int createTemporary(bool isFile, const char *path, int64_t size, const PubTime &time,
			    const void *source);
	int openTemporary();
	int closeTemporary();
	bool isTemporaryOpen();
	int seekTemporary(int64_t offset);
	int readTemporary(void *data, int size);
	int openTemporaryDirectory();
	int closeTemporaryDirectory();
	bool isTemporaryDirectoryOpen();
	int enterTemporaryEntry(bool *found, bool next, const char *name);

	int createFile(bool isFile, const char *path, int64_t size, const PubTime &time,
		       const void *source);
	int openFile();
	int closeFile();
	bool isFileOpen();
	int seekFile(int64_t offset);
	int readFile(void *data, int size);
	int openFileDirectory();
	int closeFileDirectory();
	bool isFileDirectoryOpen();
	int enterFileEntry(bool *found, bool next, const char *name);

	int createNative(bool isFile, const char *path, int64_t size, const PubTime &time,
			 const void *source);
	int openNative();
	int closeNative();
	bool isNativeOpen();
	int seekNative(int64_t offset);
	int readNative(void *data, int size);
	int openNativeDirectory();
	int closeNativeDirectory();
	bool isNativeDirectoryOpen();
	int enterNativeEntry(bool *found, bool next, const char *name);

	static const Operations s_operations[];

	char m_path[PUB_PATH_MAX];
	char m_pathEnd;
	int m_suffixLength;
	State m_state;
	void *m_userdata;
};

#endif
