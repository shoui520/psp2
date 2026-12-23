/* Checks whole contents: an application with its patches and additional contents, or a theme. */
#ifndef CHECKER_PUB_CONTENT_CHECKER_H
#define CHECKER_PUB_CONTENT_CHECKER_H

#include <stdint.h>
#include "pub_file_check.h"
#include "pub_fs.h"
#include "pub_log.h"

/* a content's flags: what it is and how it is checked */
#define PUB_CONTENT_MASK	0xff0000
#define PUB_CONTENT_APP		0x010000
#define PUB_CONTENT_PATCH	0x020000
#define PUB_CONTENT_ADDITIONAL	0x030000
#define PUB_CONTENT_LIVEAREA	0x050000
#define PUB_CONTENT_THEME	0x080000
#define PUB_MODE_MASK		0x000f00
#define PUB_MODE_SOURCE		0x000100
#define PUB_MODE_PACKAGE	0x000200
/* as it is installed */
#define PUB_MODE_VERIFY		0x000300
#define PUB_MODE_SUBMISSION	0x000900

/* the more severe of two messages' codes stays */
static inline void KeepWorst(uint32_t &worst, uint32_t code)
{
	if (PUB_LEVEL(code) > PUB_LEVEL(worst))
		worst = code;
}

static inline bool IsFailed(uint32_t code)
{
	return PUB_LEVEL(code) == PUB_LEVEL_ERROR || PUB_LEVEL(code) == PUB_LEVEL_FATAL;
}

/* the sizes a content's files take in a package and when installed */
class CCapacity {
public:
	void add(CLog *log, CFsEntry *entry, const char *path, int depth);
	/* the files the installed content has besides its own */
	void addPfs(CLog *log);
	void addPackage(CLog *log, CDirectory *root, int flags);
	uint32_t checkLiveArea(CLog *log);

	int m_fileNum;
	int m_pfsFileNum;
	int m_packageFileNum;
	int m_systemFileNum;
	int m_directoryNum;
	int m_systemDirectoryNum;
	int64_t m_fileSize;
	int64_t m_pfsSize;
	int64_t m_packageSize;
	int64_t m_systemSize;
	int64_t m_fileBlockSize;
	int64_t m_pfsBlockSize;
	int64_t m_packageBlockSize;
	int64_t m_systemBlockSize;
	int64_t m_directoryBlockSize;
	int64_t m_systemDirectoryBlockSize;
	int64_t m_hashSize;
	int64_t m_headerSize;
	int64_t m_liveAreaSize;
	int64_t m_retailLiveAreaSize;
	bool m_hasPfs;
	bool m_hasPackageDirectory;
	bool m_hasPackageFile;
	char *m_text;
};

class CContentChecker {
public:
	CContentChecker(CLog *log, int options);
	virtual ~CContentChecker();

	void addContent(CFsEntry *directory, int flags);
	uint32_t run();

private:
	/* a value the checks pass to later ones */
	struct Property {
		Property() : m_next(NULL), m_name(NULL), m_isNumber(false), m_capacity(0),
			     m_text(NULL), m_number(0)
		{
		}
		~Property();

		Property *m_next;
		char *m_name;
		bool m_isNumber;
		int m_capacity;
		char *m_text;
		int64_t m_number;
	};

	struct Content {
		Content *m_next;
		CDirectory *m_directory;
		int m_flags;
	};

	void setText(const char *name, const char *text);
	void appendText(const char *name, const char *text);
	void setNumber(const char *name, int64_t number);
	const char *getText(const char *name);
	int getNumber(const char *name, int64_t *number);
	void removeProperty(const char *name);

	uint32_t countContents(int *num, int *appNum, int *patchNum, int *additionalNum);
	uint32_t printSystem();
	uint32_t printTarget();
	uint32_t printCapacity();
	uint32_t printResult();

	uint32_t checkContent(CDirectory *root, int flags);
	uint32_t checkCapacity(CDirectory *root, int flags);
	uint32_t checkConsistency(CDirectory *root, int flags);
	uint32_t checkFile(CFsEntry *file, int flags, int type, int *actualType);
	uint32_t compareFile(CFile *parent, CFile *child, int flags, int mode);
	uint32_t checkProgramVersions(CFsEntry *file);
	uint32_t checkSceModule(CDirectory *directory, int flags);
	uint32_t checkScePfs(CDirectory *directory, int flags);
	uint32_t checkSceSys(CDirectory *directory, int flags);
	uint32_t checkManual(CDirectory *directory, int flags, bool isLocalized);
	uint32_t checkChangeInfo(CDirectory *directory, int flags);
	uint32_t checkAbout(CDirectory *directory, int flags);
	uint32_t checkPackage(CDirectory *directory, int flags);
	uint32_t checkTrophySet(CDirectory *directory, int flags);
	uint32_t checkTrophy(CDirectory *directory, int flags);
	uint32_t checkDirectory(CDirectory *directory, int flags, int depth, int nameLengthMax);
	/* LiveArea's files (pub_livearea.cpp) */
	uint32_t checkLiveArea(CDirectory *directory, int flags);
	uint32_t checkRetail(CDirectory *directory, int flags);
	uint32_t checkLiveAreaContents(CDirectory *directory, int flags);

	CLog *m_log;
	int m_options;
	CTempStorage *m_storage;
	CheckContext *m_context;
	CCheckAbort *m_abort;
	CCheckLog *m_fileLog;
	Property *m_properties;
	Content *m_contents;
	/* the application's param.sfo, which its patches are compared with */
	CFile *m_appParam;
};

/* what a content's entry of a name must be; 0 or the message's code */
uint32_t CheckFileRequired(CLog *log, bool isRequired, CFsEntry *entry, const char *name);
uint32_t CheckDirectoryRequired(CLog *log, bool isRequired, CFsEntry *entry, const char *name);
uint32_t CheckFileOptional(CLog *log, bool isAllowed, CFsEntry *entry, const char *name);
uint32_t CheckDirectoryOptional(CLog *log, bool isAllowed, CFsEntry *entry, const char *name);
uint32_t CheckMustNotExist(CLog *log, bool isForbidden, CFsEntry *entry, const char *name);
bool IsValidName(const char *name);

/* "xx.yyy" */
#define VERSION_TEXT_SIZE	8
const char *FormatVersion(char *text, int size, uint32_t version);

#endif
