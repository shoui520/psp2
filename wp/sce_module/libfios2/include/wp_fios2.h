#ifndef WP_SCE_MODULE_LIBFIOS2_WP_FIOS2_H
#define WP_SCE_MODULE_LIBFIOS2_WP_FIOS2_H

#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef int32_t SceUID;
typedef uint32_t SceSize;
typedef int64_t SceOff;
typedef int32_t WpFiosHandle;
typedef WpFiosHandle WpFiosOp;
typedef WpFiosHandle WpFiosFH;
typedef WpFiosHandle WpFiosDH;
typedef int32_t WpFiosOverlayID;
typedef int64_t WpFiosTime;
typedef int64_t WpFiosTimeInterval;
typedef uint64_t WpFiosDate;
typedef int64_t WpFiosOffset;
typedef int64_t WpFiosSize;

#define WP_FIOS_OK                       0
#define WP_FIOS_ERROR_UNIMPLEMENTED      (-2138963967) /* 0x80820001 */
#define WP_FIOS_ERROR_CANT_ALLOCATE_OP   (-2138963966) /* 0x80820002 */
#define WP_FIOS_ERROR_CANT_ALLOCATE_FH   (-2138963965) /* 0x80820003 */
#define WP_FIOS_ERROR_CANT_ALLOCATE_DH   (-2138963964) /* 0x80820004 */
#define WP_FIOS_ERROR_BAD_ID             (-2138963963) /* 0x80820005 */
#define WP_FIOS_ERROR_BAD_PATH           (-2138963962) /* 0x80820006 */
#define WP_FIOS_ERROR_BAD_PTR            (-2138963961) /* 0x80820007 */
#define WP_FIOS_ERROR_BAD_OFFSET         (-2138963960) /* 0x80820008 */
#define WP_FIOS_ERROR_BAD_SIZE           (-2138963959) /* 0x80820009 */
#define WP_FIOS_ERROR_BAD_IOVCNT         (-2138963958) /* 0x8082000A */
#define WP_FIOS_ERROR_BAD_ALIGNMENT      (-2138963957) /* 0x8082000B */
#define WP_FIOS_ERROR_BAD_PARAMS         (-2138963956) /* 0x8082000C */
#define WP_FIOS_ERROR_BAD_ORDER          (-2138963955) /* 0x8082000D */
#define WP_FIOS_ERROR_BAD_OVERLAY        (-2138963954) /* 0x8082000E */
#define WP_FIOS_ERROR_TIMEOUT            (-2138963953) /* 0x8082000F */
#define WP_FIOS_ERROR_CANCELLED          (-2138963952) /* 0x80820010 */
#define WP_FIOS_ERROR_EOF                (-2138963951) /* 0x80820011 */
#define WP_FIOS_ERROR_NOT_A_FILE         (-2138963950) /* 0x80820012 */
#define WP_FIOS_ERROR_NOT_A_DIRECTORY    (-2138963949) /* 0x80820013 */
#define WP_FIOS_ERROR_ACCESS             (-2138963948) /* 0x80820014 */
#define WP_FIOS_ERROR_DECOMPRESSION      (-2138963947) /* 0x80820015 */
#define WP_FIOS_ERROR_READ_ONLY          (-2138963946) /* 0x80820016 */
#define WP_FIOS_ERROR_WRITE_ONLY         (-2138963945) /* 0x80820017 */
#define WP_FIOS_ERROR_MEDIA_GONE         (-2138963944) /* 0x80820018 */
#define WP_FIOS_ERROR_PATH_TOO_LONG      (-2138963943) /* 0x80820019 */
#define WP_FIOS_ERROR_TOO_MANY_OVERLAYS  (-2138963942) /* 0x8082001A */

#define WP_FIOS_FH_INVALID               0
#define WP_FIOS_DH_INVALID               0
#define WP_FIOS_OP_INVALID               0

#define WP_FIOS_O_RDONLY                 0x0001
#define WP_FIOS_O_WRONLY                 0x0002
#define WP_FIOS_O_RDWR                   0x0003
#define WP_FIOS_O_APPEND                 0x0004
#define WP_FIOS_O_CREAT                  0x0008
#define WP_FIOS_O_TRUNC                  0x0010

#define WP_FIOS_SEEK_SET                 0
#define WP_FIOS_SEEK_CUR                 1
#define WP_FIOS_SEEK_END                 2

typedef struct WpFiosBuffer {
	void *pPtr;
	size_t length;
} WpFiosBuffer;

/* Exact 0.996.070 SceFiosParams (88 bytes = 0x58) */
typedef struct WpFiosParams {
	uint32_t initialized : 1;
	uint32_t paramsSize : 15;
	uint32_t pathMax : 16;
	uint32_t profiling;
	uint32_t ioThreadCount;
	uint32_t threadsPerScheduler;
	uint32_t extraFlag;
	uint32_t maxChunk;
	uint8_t maxDecompressorThreadCount;
	uint8_t reservedByteA;
	uint8_t reservedByteB;
	uint8_t reservedByteC;
	int32_t threadPriority[3];
	int32_t threadAffinity[3];
	int32_t threadStackSize[3];
	WpFiosBuffer opStorage;
	WpFiosBuffer fhStorage;
	WpFiosBuffer dhStorage;
	WpFiosBuffer chunkStorage;
	void *pVprintf;
	void *pMemcpy;
	uint32_t trailingWord;
} WpFiosParams;

typedef struct WpFiosOpAttr {
	WpFiosTime deadline;
	void *pCallback;
	void *pCallbackContext;
	int32_t priority : 8;
	uint32_t opflags : 24;
	uint32_t userTag;
	void *userPtr;
	void *pReserved;
} WpFiosOpAttr;

typedef struct WpFiosOpenParams {
	uint16_t openFlags;
	uint16_t opFlags;
	uint32_t reservedWord;
	WpFiosBuffer buffer;
} WpFiosOpenParams;

typedef struct WpFiosTuple {
	WpFiosOffset offset;
	WpFiosSize length;
} WpFiosTuple;

typedef struct WpFiosStat {
	WpFiosOffset fileSize;
	WpFiosDate accessDate;
	WpFiosDate modificationDate;
	WpFiosDate creationDate;
	uint32_t statFlags;
	uint32_t reservedWord;
	int64_t uid;
	int64_t gid;
	int64_t dev;
	int64_t ino;
	int64_t mode;
} WpFiosStat;

typedef struct WpFiosDirEntry {
	WpFiosOffset fileSize;
	uint32_t statFlags;
	uint16_t nameOffset;
	uint16_t nameLength;
	uint16_t fullPathLength;
	uint16_t offsetToName;
	uint16_t reservedShortA;
	uint16_t reservedShortB;
	char fullPath[1024];
} WpFiosDirEntry;

typedef struct WpFiosDateComponents {
	int64_t year;
	uint8_t month;
	uint8_t day;
	uint8_t hour;
	uint8_t minute;
	uint8_t second;
	uint8_t padByteA;
	uint16_t padShort;
	uint32_t nanosecond;
	uint32_t dayOfYear;
	uint32_t dayOfWeek;
} WpFiosDateComponents;

typedef struct WpSceDateTime {
	uint16_t year;
	uint16_t month;
	uint16_t day;
	uint16_t hour;
	uint16_t minute;
	uint16_t second;
	uint32_t microsecond;
} WpSceDateTime;

typedef struct WpSceIoStat {
	int32_t mode;
	uint32_t attr;
	int64_t size;
	WpSceDateTime ctime;
	WpSceDateTime atime;
	WpSceDateTime mtime;
	uint32_t privateWords[6];
} WpSceIoStat;

typedef struct WpSceIoDirent {
	WpSceIoStat stat;
	char name[256];
	void *privatePtr;
	int32_t extraWord;
} WpSceIoDirent;

typedef struct WpFiosOverlay {
	uint8_t type;
	uint8_t order;
	uint16_t dstLen;
	uint16_t srcLen;
	uint16_t reservedShort;
	SceUID pid;
	WpFiosOverlayID id;
	char dst[292];
	char src[292];
} WpFiosOverlay;

typedef struct WpFiosKernelOverlayResolveSyncParams {
	const char *pInPath;
	char *pOutPath;
	size_t maxPath;
	uint32_t reservedWord;
} WpFiosKernelOverlayResolveSyncParams;

/* Kernel / user imports */
extern SceUID sceIoOpen(const char *path, int flags, int mode);
extern int32_t sceIoClose(SceUID fd);
extern int32_t sceIoRead(SceUID fd, void *buf, SceSize len);
extern int32_t sceIoWrite(SceUID fd, const void *buf, SceSize len);
extern int32_t sceIoPread(SceUID fd, void *buf, SceSize len, SceOff offset);
extern int32_t sceIoPwrite(SceUID fd, const void *buf, SceSize len, SceOff offset);
extern SceOff sceIoLseek(SceUID fd, SceOff offset, int whence);
extern int32_t sceIoGetstat(const char *path, WpSceIoStat *stat);
extern int32_t sceIoGetstatByFd(SceUID fd, WpSceIoStat *stat);
extern int32_t sceIoChstat(const char *path, const WpSceIoStat *stat, uint32_t cbit);
extern int32_t sceIoChstatByFd(SceUID fd, const WpSceIoStat *stat, uint32_t cbit);
extern SceUID sceIoDopen(const char *path);
extern int32_t sceIoDread(SceUID fd, WpSceIoDirent *entry);
extern int32_t sceIoDclose(SceUID fd);
extern int32_t sceIoMkdir(const char *path, int mode);
extern int32_t sceIoRmdir(const char *path);
extern int32_t sceIoRemove(const char *path);
extern int32_t sceIoRename(const char *oldPath, const char *newPath);
extern int32_t sceIoSync(const char *dev, int flags);
extern int32_t sceIoSyncByFd(SceUID fd, int flags);
extern int32_t sceIoIoctl(SceUID fd, uint32_t cmd, void *inBuf, SceSize inLen, void *outBuf, SceSize outLen);
extern int32_t sceIoDevctl(const char *dev, uint32_t cmd, void *inBuf, SceSize inLen, void *outBuf, SceSize outLen);

extern uint64_t sceKernelGetProcessTimeWide(void);
extern int32_t sceRtcGetCurrentTick(uint64_t *tick);
extern int32_t sceRtcSetTick(WpSceDateTime *dt, const uint64_t *tick);
extern int32_t sceRtcGetTick(const WpSceDateTime *dt, uint64_t *tick);
extern int32_t sceClibPrintf(const char *fmt, ...);
extern int32_t sceClibVprintf(const char *fmt, va_list ap);
extern int32_t sceClibSnprintf(char *buf, size_t len, const char *fmt, ...);
extern void *sceClibMemcpy(void *dst, const void *src, size_t len);
extern void *sceClibMemset(void *dst, int value, size_t len);
extern int32_t sceClibStrcmp(const char *lhs, const char *rhs);
extern int32_t sceClibStrncmp(const char *lhs, const char *rhs, size_t len);
extern size_t sceClibStrnlen(const char *str, size_t maxLen);
extern char *sceClibStrncpy(char *dst, const char *src, size_t len);

#ifdef __cplusplus
}
#endif

#endif
