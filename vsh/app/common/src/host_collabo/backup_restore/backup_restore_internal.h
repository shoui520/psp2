/*
 * backup_restore_internal.h: SceBackupRestore's classes and state (a header of ours: no record
 * names one). Pipe, pipe::read, read2, write2, tarHeader::getTargetPath, GenerateTarData,
 * RestorePath, fpBefore and fpFinal are Sony's names (its messages); the thread names are Sony's.
 */
#ifndef _BACKUP_RESTORE_INTERNAL_H
#define _BACKUP_RESTORE_INTERNAL_H

#include <fw.h>
#include <stddef.h>
#include <scetypes.h>
#include <kernel/threadmgr.h>
#include <kernel/iofilemgr_stat.h>
#include <kernel/iofilemgr_dirent.h>
#include <std/stdlib.h>
#include <std/string.h>
#include <kernel/openpsid.h>
#include <std/string>
#include <std/vector>

/* what Sony's stripped messages left: an error is printed in two parts */
#define BACKUP_RESTORE_PRINT_ERROR()			\
	do {						\
		sce_paf_printf_dummy();			\
		sce_paf_printf_dummy();			\
	} while (0)

/* ASSERT(%s %d "%s") */
#define BACKUP_RESTORE_ASSERT(cond)			\
	do {						\
		if (!(cond)) {				\
			sce_paf_printf_dummy();		\
			while (1)			\
				;			\
		}					\
	} while (0)

/* sceIoOpen's 0x10000 (the SDK's SCE_O_PWLOCK) */
#define BACKUP_O_PWLOCK		0x10000

#define SCE_BACKUP_RESTORE_ERROR_NOT_STARTED	0x80105C01
#define SCE_BACKUP_RESTORE_ERROR_INVALID_ARG	0x80105C02
#define SCE_BACKUP_RESTORE_ERROR_NAME_TOO_LONG	0x80105C03
#define SCE_BACKUP_RESTORE_ERROR_NO_MEMORY	0x80105C04
#define SCE_BACKUP_RESTORE_ERROR_MTP_TIMEOUT	0x80105C05	/* the host did not connect in time */
#define SCE_BACKUP_RESTORE_ERROR_MTP_METADATA	0x80105C08	/* the host's metadata was too large */
#define SCE_BACKUP_RESTORE_ERROR_MISMATCH	0x80105C07
#define SCE_BACKUP_RESTORE_ERROR_CANCELED	0x80105C0B	/* the MTP transfer was cancelled */
#define SCE_BACKUP_RESTORE_ERROR_NOT_FOUND	0x80105C0C
#define SCE_BACKUP_RESTORE_ERROR_MTP_HOST_STATE	0x80105C0E	/* the host is in state 5 */
#define SCE_BACKUP_RESTORE_ERROR_FILE_TOO_LARGE	0x80105C17	/* not restored: over the size limit */
#define SCE_BACKUP_RESTORE_ERROR_FILE_BROKEN	0x80105C18	/* not restored: its data was not read */
#define SCE_BACKUP_RESTORE_ERROR_PFS_MOUNTED	0x80105C19	/* a tree to back up is a mounted PFS */
/* zlib's Z_ERRNO to Z_VERSION_ERROR */
#define SCE_BACKUP_RESTORE_ERROR_ZLIB_ERRNO	0x80105C11
#define SCE_BACKUP_RESTORE_ERROR_ZLIB_STREAM	0x80105C12
#define SCE_BACKUP_RESTORE_ERROR_ZLIB_DATA	0x80105C13
#define SCE_BACKUP_RESTORE_ERROR_ZLIB_MEM	0x80105C14
#define SCE_BACKUP_RESTORE_ERROR_ZLIB_BUF	0x80105C15
#define SCE_BACKUP_RESTORE_ERROR_ZLIB_VERSION	0x80105C16

/* a ring buffer in a memory block */
class RingBuffer {
public:
	RingBuffer(SceSize size, int *error);
	~RingBuffer();

	SceSize getFreeSize(void);
	SceSize getDataSize(void);
	void read(void *dst, SceSize size, SceSize *readSize);
	void write(const void *src, SceSize size, SceSize *writtenSize);

	SceUID block;
	char *base;
	SceSize size;
	char *writePos;
	char *readPos;
};

/* the pipe states */
enum PipeStatus {
	PIPE_STATUS_OPEN = 0,
	PIPE_STATUS_INIT = 1,
	PIPE_STATUS_CLOSED = 2,
	PIPE_STATUS_EOF = 3
};

/* a ring buffer one stage thread writes and the next one reads */
class Pipe {
public:
	Pipe(SceSize size, const char *name, int *error);
	~Pipe();

	int read(void *dst, SceSize size, SceSize *readSize);
	int read2(void *dst, SceSize size, SceSize *readSize);
	int write(const void *src, SceSize size, SceSize *writtenSize);
	int write2(const void *src, SceSize size, SceSize *writtenSize);
	int setStatus(int status, int error);
	void getStatus(int *status, int *error);
	bool waitData(SceSize size);

	RingBuffer *ring;
	SceUID cond;
	SceUID mutex;
	char name[32];
	int status;
	bool writerWaiting;
	SceSize dataSize;
	SceSize freeSize;
	int postedError;
	SceUInt64 totalReadSize;
	SceUInt64 totalWrittenSize;
};

/* how a compress or decompress stage codes the data */
enum CodecMode {
	CODEC_MODE_ZLIB = 0,
	CODEC_MODE_NONE = 1
};

/* what a compress or decompress stage thread is given (through a pointer to a pointer) */
struct CodecArg {
	int mode;
	Pipe *in;
	Pipe *out;
};

/* what an encrypt or decrypt stage thread is given */
struct CipherArg {
	Pipe *in;
	Pipe *out;
	const void *key;
	SceSize keySize;
	void *iv;	/* encrypt: where the IV goes; decrypt: the IV expected, or NULL */
};

int deflateStage(SceSize argSize, void *argp);
int compressCopyStage(SceSize argSize, void *argp);
int Compress(SceSize argSize, void *argp);
int inflateStage(SceSize argSize, void *argp);
int decompressCopyStage(SceSize argSize, void *argp);
int Decompress(SceSize argSize, void *argp);
int Encrypt(SceSize argSize, void *argp);
int Decrypt(SceSize argSize, void *argp);

/* the data after a .psvmd header: none, or a 4-byte value (type 2) */
class BackupAdditionalData {
public:
	virtual ~BackupAdditionalData() {}
	virtual int get(void) = 0;
	virtual void set(int value) = 0;
	virtual int write(void *dst, SceSize size) = 0;
};

class BackupAdditionalDataNone : public BackupAdditionalData {
public:
	int get(void) { return 0; }
	void set(int value) { (void)value; BACKUP_RESTORE_PRINT_ERROR(); }
	int write(void *dst, SceSize size) { (void)dst; (void)size; return 0; }
};

class BackupAdditionalDataValue : public BackupAdditionalData {
public:
	BackupAdditionalDataValue() {}
	BackupAdditionalDataValue(const void *data) { sce_paf_memcpy(&value, data, sizeof(value)); }
	int get(void) { return value; }
	void set(int value) { this->value = value; }
	int write(void *dst, SceSize size) { (void)size; sce_paf_memcpy(dst, &value, sizeof(value)); return 0; }

	int value;
};

#define BACKUP_METADATA_MAGIC		0xFEE1900D
#define BACKUP_METADATA_MAGIC_DOLCE	0xFEE1900E
#define BACKUP_METADATA_TYPE		2
#define BACKUP_METADATA_FILE_SIZE	0xA8	/* what a .psvmd holds before the additional data */

/* a .psvmd: the backup image's metadata */
class BackupMetadata {
public:
	BackupMetadata(bool checkModel);
	~BackupMetadata();

	int init(void);
	void setName(const char *name);
	void setAdditionalValue(int value);
	int getAdditionalValue(void);

	SceUInt32 magic;
	SceUInt32 type;
	SceUInt64 fwVersion;
	SceKernelOpenPsId psid;
	char name[64];
	SceUInt64 imageSize;
	SceUInt64 version;
	SceUInt64 totalSize;
	unsigned char iv[16];
	SceUInt64 storageInfo[4];
	BackupAdditionalData *additionalData;
	SceUInt32 defaultMagic;
};

int backupRestoreCreateAdditionalData(int type, const void *data, BackupAdditionalData **out);

/* what the .psvinf and .psvmd stage threads are given */
struct BackupInfoArg {
	Pipe *out;
	const void *data;
	SceSize size;
};

struct BackupMetadataArg {
	const char *path;
	BackupMetadata *metadata;
	Pipe *pipe;
};

int backupRestoreWriteInf(SceSize argSize, void *argp);
int backupRestoreWriteAdditionalInf(SceSize argSize, void *argp);
int backupRestoreWriteMetadata(SceSize argSize, void *argp);
int backupRestoreReadMetadata(SceSize argSize, void *argp);

/* a NULL-terminated array of pointers; the target tables point at these objects */
template <typename T>
class BackupList {
public:
	BackupList(T **items) : items(items) {}

	T **items;
};

typedef BackupList<const char> BackupPattern;		/* strings a path holds, in this order */
typedef BackupList<BackupPattern> BackupPatternList;	/* a path matches when one pattern does */

/* a tree the system backup covers (an entry of the white list) */
struct BackupTarget {
	const char *path;
	const char *imagePath;		/* the name in the image (NULL: path); 0.995 kept a host0: path here */
	const SceMode *dirModes;	/* the restore's sceIoMkdir modes for path's levels (NULL: 06) */
	SceUInt32 reserved;		/* zero in every firmware */
	BackupPatternList *skipList;	/* below path, what is not backed up */
	BackupPatternList *psidBoundList;	/* below path, what only this console (its OpenPsId) restores */
	int enabled;
	int (*fpBefore)(bool *abort);
	int (*fpFinal)(bool *abort, int result);
	/* given the entry's attribute (setPaths' attr: the target's enabled) */
	int (*fpRestoreBefore)(int attr);
	int (*fpRestoreFinal)(int attr, int result);

	const char *getImagePath(void) const { return imagePath != NULL ? imagePath : path; }
};

typedef BackupList<BackupTarget> BackupWhiteList;

/* the white list's callbacks (backup_restore_callback.cpp) */
int backupRegistryBefore(bool *abort);
int backupRegistryFinal(bool *abort, int result);
int restoreRegistryBefore(int attr);
int restoreRegistryFinal(int attr, int result);
int restoreShellFinal(int attr, int result);

extern BackupWhiteList g_whiteList;
extern BackupWhiteList g_whiteListIdu;

int checkWhiteList(BackupWhiteList *whiteList);
int find(BackupWhiteList *whiteList, const char *path, BackupTarget **target);
int matchPatternList(BackupPatternList *list, const char *path);
int truncateUtf8(const char *src, char *dst, int maxChars);
void dumpStat(const SceIoStat *stat);

int rmDir(const char *path);
int mkDirs(const char *path);
int launchThread(const char *name, SceKernelThreadEntry entry, SceUID *thid, void *arg,
	int priorityOffset, int cpuAffinityMask);
char *backupRestoreFindChar(char *s, int c);
char *backupRestoreFindLastChar(char *s, int c);
void backupRestoreReplaceControlChars(char *s, SceSize length, char replacement);
int backupRestoreGetRegistryBackupMode(int *mode);

/* walks a tree one directory level at a time (init, final, incrementDepth, decrementDepth and
 * getEntry are Sony's names) */
#define DIR_ITERATOR_MAX_DEPTH	64
#define DIR_ITERATOR_PATH_MAX	1024

class DirIterator {
public:
	DirIterator()
	{
		path[0] = '\0';
		depth = 0;
		fd[0] = -1;
	}

	int init(const char *topDirectory);
	int final(void);
	void incrementDepth(const char *name);
	void decrementDepth(void);
	int getEntry(SceIoDirent *dirEnt, bool *isEmpty);

	int depth;
	SceUID fd[DIR_ITERATOR_MAX_DEPTH];
	char path[DIR_ITERATOR_PATH_MAX];
};

#define TAR_FORMAT_VERSION_1	1
#define TAR_FORMAT_VERSION_2	2

#define TAR_HEADER_FLAG_PSID_BOUND	0x1	/* restored only on the console (OpenPsId) it came from */
#define TAR_TAILER_FLAG_ERROR		0x1	/* the entry's data is incomplete */

/* the record before each entry of a .psvimg (TarHeader::dump and getTargetPath are Sony's) */
class TarHeader {
public:
	virtual ~TarHeader() {}
	virtual void init(void) = 0;
	virtual void setStat(const SceIoStat *stat) = 0;
	virtual void getStat(SceIoStat **stat) = 0;
	virtual void setParentPath(const char *path) = 0;
	virtual void setAttr(int attr) = 0;
	virtual void setRelativePath(const char *path) = 0;
	virtual void getParentPath(char **path) = 0;
	virtual void getAttr(int *attr) = 0;
	virtual void getRelativePath(char **path) = 0;
	virtual bool isValid(void) = 0;
	virtual void setPsidBound(void) = 0;
	virtual bool isPsidBound(void) = 0;
	virtual void *getData(void) = 0;
	virtual SceSize getSize(void) = 0;
	virtual void dump(void) = 0;
	virtual void setPaths(const char *parentPath, int attr, const char *relativePath);
	virtual void getPaths(char **parentPath, int *attr, char **relativePath);
#if defined(DIRECTORY_ARCHIVE_RESTORE_PATH)
	virtual int getTargetPath(const char *restoreDirPath, char *path, SceSize size);
#else
	virtual int getTargetPath(char *path, SceSize size);
#endif
};

/* the record after each entry of a .psvimg */
class TarTailer {
public:
	virtual ~TarTailer() {}
	virtual void init(void) = 0;
	virtual bool isValid(void) = 0;
	virtual void setError(void) = 0;
	virtual bool hasError(void) = 0;
	virtual void *getData(void) = 0;
	virtual SceSize getSize(void) = 0;
	virtual void dump(void) = 0;
};

#pragma pack(push, 4)

struct TarHeaderDataV1 {
	SceUInt64 systemTime;
	SceUInt64 flags;
	SceIoStat stat;
	char reserved[16];
	char parentPath[256];
	int attr;
	char relativePath[256];
	char padding[0x400 - 0x27C];	/* the end marker is in the last bytes */
};

struct TarHeaderDataV2 {
	SceUInt64 systemTime;
	SceUInt64 flags;
	SceIoStat stat;
	char parentPath[256];
	int attr;
	char relativePath[256];
	char padding[0x600 - 0x26C];
};

struct TarTailerDataV2 {
	SceUInt64 flags;
	char padding[0x400 - 0x8];
};

class TarHeaderV1 : public TarHeader {
public:
	TarHeaderV1();
	void init(void);
	void setStat(const SceIoStat *stat);
	void getStat(SceIoStat **stat);
	void setParentPath(const char *path);
	void setAttr(int attr);
	void setRelativePath(const char *path);
	void getParentPath(char **path);
	void getAttr(int *attr);
	void getRelativePath(char **path);
	bool isValid(void);
	void setPsidBound(void);
	bool isPsidBound(void);
	void *getData(void) { return &data; }
	SceSize getSize(void) { return sizeof(data); }
	void dump(void);

	TarHeaderDataV1 data;
};

class TarHeaderV2 : public TarHeader {
public:
	TarHeaderV2();
	void init(void);
	void setStat(const SceIoStat *stat);
	void getStat(SceIoStat **stat);
	void setParentPath(const char *path);
	void setAttr(int attr);
	void setRelativePath(const char *path);
	void getParentPath(char **path);
	void getAttr(int *attr);
	void getRelativePath(char **path);
	bool isValid(void);
	void setPsidBound(void);
	bool isPsidBound(void);
	void *getData(void) { return &data; }
	SceSize getSize(void) { return sizeof(data); }
	void dump(void);

	TarHeaderDataV2 data;
};

class TarTailerV1 : public TarTailer {
public:
	void init(void);
	bool isValid(void);
	void setError(void);
	bool hasError(void);
	void *getData(void) { return data; }
	SceSize getSize(void) { return sizeof(data); }
	void dump(void);

	char data[0x400];
};

class TarTailerV2 : public TarTailer {
public:
	void init(void);
	bool isValid(void);
	void setError(void);
	bool hasError(void);
	void *getData(void) { return &data; }
	SceSize getSize(void) { return sizeof(data); }
	void dump(void);

	TarTailerDataV2 data;
};

#pragma pack(pop)

int createTarHeader(SceUInt64 version, TarHeader **header);
int createTarTailer(SceUInt64 version, TarTailer **tailer);

extern TarHeader *g_tarHeader;
extern TarTailer *g_tarTailer;
extern const char *g_restoreErrorTest;
extern SceUInt64 g_tarDataSize;

/* parse_main2's conditions and results: an attribute's name and value */
struct XmlAttribute {
	const char *name;
	const char *value;
};

struct XmlResult {
	const char *name;
	char *value;
};

int parse_main2(const char *xml, int size, bool skipWhiteSpace, bool resolveEntity,
		const char *targetPath, const XmlAttribute *conditions, int conditionCount,
		XmlResult *results, int resultCount);
int checkPathInMountPoint(const char *path, const char *mountPoint);

/* what the TarTree stage thread is given (through a pointer to a pointer) */
struct TarTreeArg {
	BackupWhiteList *whiteList;
	Pipe *out;
	bool checkPfs;
};

int GenerateTarData(const char *path, SceIoStat *stat, bool psidBound, BackupTarget *target,
		    Pipe *out);
int TarTree(SceSize argSize, void *argp);

/* the paths a restore could not write, with the error: at most RESTORE_ERROR_LIST_MAX */
#define RESTORE_ERROR_LIST_MAX	1000

struct RestoreError {
	RestoreError(const char *path, int error) : path(path), error(error) {}

	paf::string path;
	int error;
};

PAF_VECTOR_NOINLINE_PUSH_BACK(RestoreError, paf::allocator<RestoreError>)

class RestoreErrorList {
public:
	RestoreErrorList();
	virtual ~RestoreErrorList();
	void clear(void);
	void add(const char *path, int error);

	paf::vector<RestoreError> *errors;
};

/* what the RestoreTree stage thread is given (through a pointer to a pointer) */
struct RestoreTreeArg {
	BackupWhiteList *whiteList;
	const SceKernelOpenPsId *psid;		/* the console the image was made on */
	SceUInt64 version;			/* the image's tar format */
	Pipe *in;
	RestoreErrorList *errorList;
	SceInt64 maxFileSize;			/* larger files are not written (0: no limit) */
	const char *from;			/* a path prefix restored under to instead */
	const char *to;
};

int PrepareRestoreDir(TarHeader *header, const char *from, const char *to);
int SkipPath(TarHeader *header, Pipe *in);
int RestorePath(TarHeader *header, Pipe *in, RestoreErrorList *errorList, SceInt64 maxFileSize,
		const char *from, const char *to);
int RestoreTree(SceSize argSize, void *argp);

/* an object on the MTP host: what parse_main2 reads from its metadata */
#define MTP_ENTRY_NAME_MAX	64

enum MtpEntryType {
	MTP_ENTRY_FILE = 1,
	MTP_ENTRY_FOLDER = 2
};

struct MtpEntry {
	char name[MTP_ENTRY_NAME_MAX];
	int ohfi;
	int type;
	SceUInt64 size;
};

/* what GetSystemBackupImageListOverMtp returns for each image folder */
struct BackupImageInfo {
	char name[MTP_ENTRY_NAME_MAX];
	char reserved[16];
	SceDateTime updated;			/* its .psvimg's dateTimeUpdated, local time */
};

/* what GetBackupImageAttrOverMtp returns */
struct BackupImageAttr {
	char name[MTP_ENTRY_NAME_MAX];
	int type;
	int reserved;
	SceUInt64 size;
};

/* what the SendOverMtp and ReceiveOverMtp stage threads are given (through a pointer to a
 * pointer) */
struct SendOverMtpArg {
	Pipe *in;
	int parentId;
	char *path;
	SceUInt64 *sentSize;
};

struct ReceiveOverMtpArg {
	Pipe *out;
	int parentId;
	char *path;
};

/* the MTP transfer's cancel request and progress */
#define BACKUP_RESTORE_CANCEL_MTP	0x1

extern volatile SceUInt32 g_cancelFlags;
extern volatile SceUInt64 g_receivedSize;	/* the restore's progress */
extern SceUInt64 g_totalSize;

int SendOverMtp(SceSize argSize, void *argp);
int ReceiveOverMtp(SceSize argSize, void *argp);
int GetSystemBackupImageListOverMtp(int parentId, char *path, BackupImageInfo **infos, int *num);
int GetBackupImageAttrOverMtp(int parentId, char *path, BackupImageAttr *attr);
int DeleteBackupImageOverMtp(int parentId, char *path);
int CreateDirOverMtp(int parentId, const char *name);
int RenameOverMtp(int parentId, char *path, const char *name);
int GetSystemFreeSpaceOverMtp(SceUInt64 *freeSpace, bool *available);

/* the user library's sceKernelExitThread (SceThreadmgrCoredumpTime) */
extern "C" int SceThreadmgrCoredumpTime_sceKernelExitThread(int status);

/* /CONFIG/SPECIFIC/backup_key: 1 = the image key is all zeroes */
int backupRestoreGetBackupKeyMode(int *mode);

/* what the engine is doing (BRGetProgressOfBackup and BRGetProgressOfRestore read it) */
#define BACKUP_RESTORE_FLAG_BACKUP		0x01
#define BACKUP_RESTORE_FLAG_BACKUP_IMAGE	0x02
#define BACKUP_RESTORE_FLAG_BACKUP_METADATA	0x04
#define BACKUP_RESTORE_FLAG_BACKUP_INF		0x08
#define BACKUP_RESTORE_FLAG_RESTORE		0x10
#define BACKUP_RESTORE_FLAG_RESTORE_IMAGE	0x20
#define BACKUP_RESTORE_FLAG_RESTORE_METADATA	0x40

/* the last backup or restore (getStatus) */
enum BackupRestoreState {
	BACKUP_RESTORE_STATE_INVALID = 0,
	BACKUP_RESTORE_STATE_BACKUP = 1,
	BACKUP_RESTORE_STATE_RESTORE = 2,
	BACKUP_RESTORE_STATE_BACKUP_DONE = 3,
	BACKUP_RESTORE_STATE_RESTORE_DONE = 4
};

extern volatile SceUInt32 g_backupRestoreFlags;
extern volatile SceUInt64 g_sentSize;		/* the backup's progress */
extern SceUInt64 g_backupTotalSize;
extern int g_backupRestoreState;

/* what the .psvinf stage thread is given: the key it writes */
struct BackupKeyArg {
	Pipe *out;
	const void *key;
};

/* a backup image as SceBackupRestore_1E7AC3F7 lists it */
struct BackupImageEntry {
	char name[MTP_ENTRY_NAME_MAX];
	SceUInt64 imageSize;
	SceUInt64 fwVersion;
	SceUInt64 totalSize;
	SceUInt64 storageInfo[4];
	char title[192];		/* the .psvinf's text, or the name */
	int reserved;
	SceDateTime updated;
	int reservedEnd;
};

/* what SceBackupRestore_1FE3E3FF returns */
struct BackupRestoreStatus {
	SceUInt64 doneSize;
	SceUInt64 totalSize;
};

#define BACKUP_PATH_MAX		(128 + 1)
#define BACKUP_KEY_SIZE		8
#define BACKUP_NAME_LEN_MAX	63	/* a backup name is an MTP entry name */
#define BACKUP_PROGRESS_MAX	0.99	/* what the transfer counts for */
#define RESTORE_PROGRESS_START	0.01f
#define PIPE_SIZE		0x400000
#define SAVEDATA_NAME		"savedata"	/* the image whose .psvinf holds its key */
#define SCE_ERROR_ENOMEM	12

/* sets a stage's flag for the lifetime of a scope */
class BackupRestoreFlag {
public:
	BackupRestoreFlag(SceUInt32 flag) : m_flags(&g_backupRestoreFlags), m_flag(flag) { *m_flags |= flag; }
	~BackupRestoreFlag() { *m_flags &= ~m_flag; }

private:
	volatile SceUInt32 *m_flags;
	SceUInt32 m_flag;
};

/* resets the cancel request when a backup or restore ends */
class BackupRestoreCancelReset {
public:
	BackupRestoreCancelReset() : m_flags(&g_cancelFlags) {}
	~BackupRestoreCancelReset() { *m_flags = 0; }

private:
	volatile SceUInt32 *m_flags;
};

/* deletes a stage thread that was created */
#define DELETE_STAGE_THREAD(thid)				\
	do {							\
		if ((thid) > 0) {				\
			if (sceKernelDeleteThread(thid) < 0)	\
				BACKUP_RESTORE_PRINT_ERROR();	\
			(thid) = 0;				\
		}						\
	} while (0)

int getNpAccountId(void *accountId);
void makeTmpMetadataPath(const char *name, char *path, SceSize size);
void makeTmpImagePath(const char *name, char *path, SceSize size);
void makeTmpInfPath(const char *name, char *path, SceSize size);
void makeDirPath(const char *name, char *path, SceSize size);
void makeMetadataPath(const char *name, char *path, SceSize size);
void makeImagePath(const char *name, char *path, SceSize size);
void makeInfPath(const char *name, char *path, SceSize size);
#if FW_TYPE_TOOL
void makeSavedataInfPath(char *path, SceSize size);

/* the devkit's restore from a host file system path (backup_restore_host_fs.cpp) */
struct ReceiveHostFsArg {
	Pipe *out;
	const char *root;
	const char *path;
};

#define HOST_FS_PATH_SIZE	1031

int ReceiveHostFs(SceSize argSize, void *argp);
#endif

extern "C" {
int SceBackupRestore_977D47A2(BackupWhiteList *whiteList, int parentId, const char *name, int reserved,
	SceUInt64 totalSize, const SceUInt64 *storageInfo, bool *hasIoError, const char *additionalInf,
	bool checkModel, bool checkPfs);
int SceBackupRestore_8952E4A4(int parentId, const char *name, BackupWhiteList *whiteList,
	const char *from, const char *to, bool checkModel);
int SceBackupRestore_1E7AC3F7(int parentId, BackupImageEntry **entries, int *num, bool checkModel);
int SceBackupRestore_264B7CA1(int parentId, char *name);
int SceBackupRestore_156A9E66(void);
int SceBackupRestore_28A22272(void);
int SceBackupRestore_89E6220D(float *progress);
int SceBackupRestore_FAE75E6C(float *progress);
}

int checkBackupImage(int parentId, const char *name, bool checkModel);
int getStatus(BackupRestoreStatus *status);
int resetCancel(void);

#endif /* _BACKUP_RESTORE_INTERNAL_H */
