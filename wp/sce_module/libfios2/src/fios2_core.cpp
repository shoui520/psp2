#include "wp_fios2.h"

namespace wp_fios2 {

static const uint32_t kMaxFileHandles = 128U;
static const uint32_t kMaxDirHandles = 32U;
static const uint32_t kMaxOps = 128U;
static const uint32_t kMaxOverlays = 64U;
static const uint32_t kMaxFilters = 16U;
static const uint32_t kMaxPathLen = 1024U;

static const int32_t kHandleKindOp = 1;
static const int32_t kHandleKindFH = 2;
static const int32_t kHandleKindDH = 3;

static const int32_t kDirectIoFhBase = 0x7FFF8000;

struct FileHandleEntry {
	bool inUse;
	SceUID fd;
	WpFiosOffset position;
	WpFiosOffset size;
	WpFiosOpenParams openParams;
	char path[kMaxPathLen];
};

struct DirHandleEntry {
	bool inUse;
	SceUID dd;
	char path[kMaxPathLen];
};

struct OpEntry {
	bool inUse;
	bool done;
	bool cancelled;
	int32_t errorCode;
	WpFiosSize requestCount;
	WpFiosSize actualCount;
	WpFiosOffset offset;
	void *buffer;
	WpFiosOpAttr attr;
	char path[kMaxPathLen];
};

struct FilterEntry {
	bool inUse;
	void *callback;
	void *context;
};

static bool sInitialized = false;
static uint32_t sSuspendCount = 0U;
static WpFiosParams sParams;
static WpFiosOpAttr sGlobalDefaultAttr;
static FileHandleEntry sFileHandles[kMaxFileHandles];
static DirHandleEntry sDirHandles[kMaxDirHandles];
static OpEntry sOps[kMaxOps];
static WpFiosOverlay sOverlays[kMaxOverlays];
static bool sOverlayUsed[kMaxOverlays];
static FilterEntry sFilters[kMaxFilters];
static uint32_t sNextHandleGen = 1U;
static SceUID sDirectFds[256];

static inline int32_t makeHandle(int32_t kind, uint32_t index)
{
	uint32_t gen = (sNextHandleGen++ & 0x7FFFU);
	if (gen == 0U || gen == 0x7FFFU)
		gen = 1U;
	return (int32_t)((gen << 16) | ((uint32_t)kind << 14) | (index & 0x3FFFU));
}

static inline int32_t handleKind(WpFiosHandle handle)
{
	return (handle >> 14) & 3;
}

static inline uint32_t handleIndex(WpFiosHandle handle)
{
	return (uint32_t)(handle & 0x3FFF);
}

static inline bool isDirectIoFh(WpFiosFH fh)
{
	return ((fh >> 16) & 0x7FFF) == 0x7FFF && handleKind(fh) == kHandleKindFH;
}

static int translateOpenFlags(uint16_t fiosFlags)
{
	int ioFlags = 0;
	int rw = fiosFlags & 3;
	if (rw == WP_FIOS_O_RDONLY) ioFlags |= 0x0001;
	else if (rw == WP_FIOS_O_WRONLY) ioFlags |= 0x0002;
	else if (rw == WP_FIOS_O_RDWR) ioFlags |= 0x0003;
	else ioFlags |= 0x0001;

	if (fiosFlags & WP_FIOS_O_APPEND) ioFlags |= 0x0100;
	if (fiosFlags & WP_FIOS_O_CREAT) ioFlags |= 0x0200;
	if (fiosFlags & WP_FIOS_O_TRUNC) ioFlags |= 0x0400;
	return ioFlags;
}

static size_t localStrnlen(const char *s, size_t maxLen)
{
	size_t n = 0U;
	while (n < maxLen && s[n] != '\0')
		++n;
	return n;
}

static void localStrncpy(char *dst, const char *src, size_t maxLen)
{
	size_t i = 0U;
	for (; i < maxLen && src[i] != '\0'; ++i)
		dst[i] = src[i];
	for (; i < maxLen; ++i)
		dst[i] = '\0';
}

static int32_t localStrcmp(const char *lhs, const char *rhs)
{
	while (*lhs && *lhs == *rhs) {
		++lhs;
		++rhs;
	}
	return (int32_t)(unsigned char)*lhs - (int32_t)(unsigned char)*rhs;
}

static uint64_t sceDateTimeToFiosDate(const WpSceDateTime *dt)
{
	uint64_t secs = 0ULL;
	if (dt && sceRtcGetTime64_t(dt, &secs) >= 0)
		return secs * 1000000000ULL + (uint64_t)dt->microsecond * 1000ULL;
	return 0ULL;
}

static void convertIoStatToFiosStat(const WpSceIoStat *src, WpFiosStat *dst)
{
	sceClibMemset(dst, 0, sizeof(*dst));
	dst->fileSize = src->size;
	dst->creationDate = sceDateTimeToFiosDate(&src->ctime);
	dst->accessDate = sceDateTimeToFiosDate(&src->atime);
	dst->modificationDate = sceDateTimeToFiosDate(&src->mtime);
	dst->mode = src->mode;
	dst->statFlags = (src->mode & 0x1000) ? 1U : 0U;
}

static FileHandleEntry *lookupFH(WpFiosFH fh)
{
	if (fh == WP_FIOS_FH_INVALID || handleKind(fh) != kHandleKindFH)
		return NULL;
	uint32_t idx = handleIndex(fh);
	if (idx >= kMaxFileHandles || !sFileHandles[idx].inUse)
		return NULL;
	return &sFileHandles[idx];
}

static DirHandleEntry *lookupDH(WpFiosDH dh)
{
	if (dh == WP_FIOS_DH_INVALID || handleKind(dh) != kHandleKindDH)
		return NULL;
	uint32_t idx = handleIndex(dh);
	if (idx >= kMaxDirHandles || !sDirHandles[idx].inUse)
		return NULL;
	return &sDirHandles[idx];
}

static OpEntry *lookupOp(WpFiosOp op)
{
	if (op == WP_FIOS_OP_INVALID || handleKind(op) != kHandleKindOp)
		return NULL;
	uint32_t idx = handleIndex(op);
	if (idx >= kMaxOps || !sOps[idx].inUse)
		return NULL;
	return &sOps[idx];
}

static WpFiosOp allocateCompletedOp(const WpFiosOpAttr *attr, int32_t err,
	WpFiosSize reqCount, WpFiosSize actCount, WpFiosOffset offset, void *buf, const char *path)
{
	for (uint32_t i = 0U; i < kMaxOps; ++i) {
		if (!sOps[i].inUse) {
			OpEntry &entry = sOps[i];
			sceClibMemset(&entry, 0, sizeof(entry));
			entry.inUse = true;
			entry.done = true;
			entry.cancelled = false;
			entry.errorCode = err;
			entry.requestCount = reqCount;
			entry.actualCount = actCount;
			entry.offset = offset;
			entry.buffer = buf;
			if (attr)
				entry.attr = *attr;
			else
				entry.attr = sGlobalDefaultAttr;
			if (path) {
				localStrncpy(entry.path, path, kMaxPathLen - 1U);
				entry.path[kMaxPathLen - 1U] = '\0';
			}
			return makeHandle(kHandleKindOp, i);
		}
	}
	return WP_FIOS_OP_INVALID;
}

static void resolveOverlays(const char *inPath, char *outPath, size_t maxLen)
{
	if (!inPath || !outPath || maxLen == 0U)
		return;
	localStrncpy(outPath, inPath, maxLen - 1U);
	outPath[maxLen - 1U] = '\0';
	for (uint32_t i = 0U; i < kMaxOverlays; ++i) {
		if (!sOverlayUsed[i])
			continue;
		size_t dstLen = localStrnlen(sOverlays[i].dst, sizeof(sOverlays[i].dst));
		if (dstLen > 0U && sceClibStrncmp(outPath, sOverlays[i].dst, dstLen) == 0) {
			char temp[kMaxPathLen];
			sceClibSnprintf(temp, sizeof(temp), "%s%s", sOverlays[i].src, outPath + dstLen);
			localStrncpy(outPath, temp, maxLen - 1U);
			outPath[maxLen - 1U] = '\0';
			break;
		}
	}
}

static void resetTables()
{
	sceClibMemset(sFileHandles, 0, sizeof(sFileHandles));
	sceClibMemset(sDirHandles, 0, sizeof(sDirHandles));
	sceClibMemset(sOps, 0, sizeof(sOps));
	sceClibMemset(sOverlays, 0, sizeof(sOverlays));
	sceClibMemset(sOverlayUsed, 0, sizeof(sOverlayUsed));
	sceClibMemset(sFilters, 0, sizeof(sFilters));
	for (uint32_t i = 0U; i < 256U; ++i)
		sDirectFds[i] = -1;
}

} /* namespace wp_fios2 */

using namespace wp_fios2;

extern "C" {

int32_t sceFiosIsInitialized(void);
void sceFiosTerminate(void);
int32_t sceFiosPrintf(const char *fmt, ...);
int32_t sceFiosVprintf(const char *fmt, va_list ap);
int32_t sceFiosUpdateParameters(const WpFiosParams *params);
int32_t sceFiosFHOpenSync(const WpFiosOpAttr *attr, WpFiosFH *outFH, const char *path, const WpFiosOpenParams *openParams);
WpFiosSize sceFiosFHReadSync(const WpFiosOpAttr *attr, WpFiosFH fh, void *buf, WpFiosSize length);
WpFiosSize sceFiosFHWriteSync(const WpFiosOpAttr *attr, WpFiosFH fh, const void *buf, WpFiosSize length);
WpFiosSize sceFiosFHPreadSync(const WpFiosOpAttr *attr, WpFiosFH fh, void *buf, WpFiosSize length, WpFiosOffset offset);
WpFiosSize sceFiosFHPwriteSync(const WpFiosOpAttr *attr, WpFiosFH fh, const void *buf, WpFiosSize length, WpFiosOffset offset);
int32_t sceFiosFHCloseSync(const WpFiosOpAttr *attr, WpFiosFH fh);

int module_start(SceSize arglen, const void *argp)
{
	(void)arglen;
	(void)argp;
	resetTables();
	return 0;
}

int module_stop(SceSize arglen, const void *argp)
{
	(void)arglen;
	(void)argp;
	if (sceFiosIsInitialized())
		sceFiosTerminate();
	return 0;
}

int module_exit(SceSize arglen, const void *argp)
{
	(void)arglen;
	(void)argp;
	if (sceFiosIsInitialized())
		sceFiosTerminate();
	return 0;
}

int32_t sceFiosVprintf(const char *fmt, va_list ap)
{
	typedef int (*VprintfFn)(const char *, va_list);
	if (sParams.pVprintf)
		return ((VprintfFn)sParams.pVprintf)(fmt, ap);
	char buf[512];
	int32_t n = sceClibVsnprintf(buf, sizeof(buf), fmt, ap);
	if (n > 0)
		sceClibPrintf("%s", buf);
	return n;
}

int32_t sceFiosPrintf(const char *fmt, ...)
{
	va_list ap;
	va_start(ap, fmt);
	int32_t ret = sceFiosVprintf(fmt, ap);
	va_end(ap);
	return ret;
}

int32_t sceFiosInitialize(const WpFiosParams *params)
{
	if (!params)
		return WP_FIOS_ERROR_BAD_PTR;
	if (sInitialized) {
		sceFiosUpdateParameters(params);
		return WP_FIOS_OK;
	}
	/* 0.996.070 libfios2 expects paramsSize == 88 (sizeof(WpFiosParams)) */
	if (params->paramsSize != 88U && params->paramsSize != sizeof(WpFiosParams)) {
		sceFiosPrintf("sceFiosInitialize: Unsupported paramsSize (%d, most recent is %d).\n",
			(int)params->paramsSize, 88);
		return WP_FIOS_ERROR_BAD_OFFSET;
	}
	sceClibMemcpy(&sParams, params, sizeof(WpFiosParams));
	if (!sParams.pMemcpy)
		sParams.pMemcpy = (void *)sceClibMemcpy;
	if (sParams.pathMax == 0U || sParams.pathMax > kMaxPathLen)
		sParams.pathMax = kMaxPathLen;
	if (sParams.ioThreadCount == 0U)
		sParams.ioThreadCount = 1U;
	else if (sParams.ioThreadCount > 2U)
		sParams.ioThreadCount = 2U;
	if (sParams.maxChunk == 0U)
		sParams.maxChunk = 0x40000U;
	resetTables();
	sceClibMemset(&sGlobalDefaultAttr, 0, sizeof(sGlobalDefaultAttr));
	sParams.initialized = 1U;
	sInitialized = true;
	sSuspendCount = 0U;
	return WP_FIOS_OK;
}

int32_t sceFiosUpdateParameters(const WpFiosParams *params)
{
	if (!params)
		return WP_FIOS_ERROR_BAD_PTR;
	sParams.profiling = params->profiling;
	if (params->pVprintf)
		sParams.pVprintf = params->pVprintf;
	return WP_FIOS_OK;
}

void sceFiosTerminate(void)
{
	if (!sInitialized)
		return;
	for (uint32_t i = 0U; i < kMaxFileHandles; ++i) {
		if (sFileHandles[i].inUse && sFileHandles[i].fd >= 0) {
			sceIoClose(sFileHandles[i].fd);
			sFileHandles[i].inUse = false;
		}
	}
	for (uint32_t i = 0U; i < kMaxDirHandles; ++i) {
		if (sDirHandles[i].inUse && sDirHandles[i].dd >= 0) {
			sceIoDclose(sDirHandles[i].dd);
			sDirHandles[i].inUse = false;
		}
	}
	sInitialized = false;
	sParams.initialized = 0U;
}

int32_t sceFiosIsInitialized(void)
{
	return sInitialized ? 1 : 0;
}

int32_t sceFiosIsIdle(void)
{
	return 1;
}

void sceFiosSuspend(void)
{
	++sSuspendCount;
}

uint32_t sceFiosGetSuspendCount(void)
{
	return sSuspendCount;
}

int32_t sceFiosIsSuspended(void)
{
	return sSuspendCount > 0U ? 1 : 0;
}

void sceFiosResume(void)
{
	if (sSuspendCount > 0U)
		--sSuspendCount;
}

void sceFiosCancelAllOps(void)
{
	for (uint32_t i = 0U; i < kMaxOps; ++i) {
		if (sOps[i].inUse)
			sOps[i].cancelled = true;
	}
}

void sceFiosShutdownAndCancelOps(void)
{
	sceFiosCancelAllOps();
}

void sceFiosCloseAllFiles(void)
{
	for (uint32_t i = 0U; i < kMaxFileHandles; ++i) {
		if (sFileHandles[i].inUse) {
			if (sFileHandles[i].fd >= 0)
				sceIoClose(sFileHandles[i].fd);
			sFileHandles[i].inUse = false;
		}
	}
}

int32_t sceFiosIsValidHandle(WpFiosHandle handle)
{
	if (isDirectIoFh(handle))
		return sDirectFds[handle & 0xFF] >= 0 ? 1 : 0;
	if (lookupFH(handle) || lookupDH(handle) || lookupOp(handle))
		return 1;
	return 0;
}

/* Global & default OpAttr */
void sceFiosSetGlobalDefaultOpAttr(const WpFiosOpAttr *attr)
{
	if (attr)
		sGlobalDefaultAttr = *attr;
}

int32_t sceFiosGetGlobalDefaultOpAttr(WpFiosOpAttr *outAttr)
{
	if (!outAttr)
		return WP_FIOS_ERROR_BAD_PTR;
	*outAttr = sGlobalDefaultAttr;
	return WP_FIOS_OK;
}

int32_t sceFiosGetDefaultOpAttr(WpFiosOpAttr *outAttr)
{
	return sceFiosGetGlobalDefaultOpAttr(outAttr);
}

/* Time & Date */
WpFiosTime sceFiosTimeGetCurrent(void)
{
	return (WpFiosTime)(sceKernelGetProcessTimeWide() * 1000ULL);
}

int64_t sceFiosTimeIntervalToNanoseconds(WpFiosTimeInterval interval)
{
	return interval;
}

WpFiosTimeInterval sceFiosTimeIntervalFromNanoseconds(int64_t ns)
{
	return ns;
}

WpFiosDate sceFiosDateGetCurrent(void)
{
	WpSceDateTime dt;
	sceClibMemset(&dt, 0, sizeof(dt));
	if (sceRtcGetCurrentClock(&dt, 0) >= 0)
		return sceDateTimeToFiosDate(&dt);
	return 0ULL;
}

WpFiosDate sceFiosDateFromSceDateTime(const WpSceDateTime *dt)
{
	return sceDateTimeToFiosDate(dt);
}

WpSceDateTime *sceFiosDateToSceDateTime(WpFiosDate date, WpSceDateTime *outDt)
{
	if (!outDt)
		return NULL;
	uint64_t secs = date / 1000000000ULL;
	sceRtcSetTime64_t(outDt, secs);
	outDt->microsecond = (uint32_t)((date % 1000000000ULL) / 1000ULL);
	return outDt;
}

WpFiosDate sceFiosDateFromComponents(const WpFiosDateComponents *components)
{
	if (!components)
		return 0ULL;
	WpSceDateTime dt;
	dt.year = (uint16_t)components->year;
	dt.month = components->month;
	dt.day = components->day;
	dt.hour = components->hour;
	dt.minute = components->minute;
	dt.second = components->second;
	dt.microsecond = components->nanosecond / 1000U;
	return sceDateTimeToFiosDate(&dt);
}

WpFiosDateComponents *sceFiosDateToComponents(WpFiosDate date, WpFiosDateComponents *outComponents)
{
	if (!outComponents)
		return NULL;
	WpSceDateTime dt;
	sceClibMemset(&dt, 0, sizeof(dt));
	sceFiosDateToSceDateTime(date, &dt);
	sceClibMemset(outComponents, 0, sizeof(*outComponents));
	outComponents->year = dt.year;
	outComponents->month = (uint8_t)dt.month;
	outComponents->day = (uint8_t)dt.day;
	outComponents->hour = (uint8_t)dt.hour;
	outComponents->minute = (uint8_t)dt.minute;
	outComponents->second = (uint8_t)dt.second;
	outComponents->nanosecond = dt.microsecond * 1000U;
	return outComponents;
}

/* Path utilities */
int32_t sceFiosPathcmp(const char *pathA, const char *pathB)
{
	if (!pathA || !pathB)
		return (pathA == pathB) ? 0 : (pathA ? 1 : -1);
	return localStrcmp(pathA, pathB);
}

int32_t sceFiosPathncmp(const char *pathA, const char *pathB, size_t len)
{
	if (!pathA || !pathB)
		return (pathA == pathB) ? 0 : (pathA ? 1 : -1);
	return sceClibStrncmp(pathA, pathB, len);
}

int32_t sceFiosPathNormalize(const char *inPath, char *outPath, size_t maxLen)
{
	if (!inPath || !outPath || maxLen == 0U)
		return WP_FIOS_ERROR_BAD_PTR;
	size_t outIdx = 0U;
	for (size_t i = 0U; inPath[i] != '\0' && outIdx + 1U < maxLen; ++i) {
		char ch = inPath[i];
		if (ch == '\\')
			ch = '/';
		if (ch == '/' && outIdx > 0U && outPath[outIdx - 1U] == '/')
			continue;
		outPath[outIdx++] = ch;
	}
	outPath[outIdx] = '\0';
	return WP_FIOS_OK;
}

/* File Handles */
int32_t sceFiosFHOpenWithModeSync(const WpFiosOpAttr *attr, WpFiosFH *outFH, const char *path,
	const WpFiosOpenParams *openParams, int32_t mode)
{
	(void)attr;
	if (!outFH || !path)
		return WP_FIOS_ERROR_BAD_PTR;
	*outFH = WP_FIOS_FH_INVALID;

	char resolved[kMaxPathLen];
	resolveOverlays(path, resolved, sizeof(resolved));

	uint16_t flags = openParams ? openParams->openFlags : WP_FIOS_O_RDONLY;
	SceUID fd = sceIoOpen(resolved, translateOpenFlags(flags), mode ? mode : 0666);
	if (fd < 0)
		return fd;

	for (uint32_t i = 0U; i < kMaxFileHandles; ++i) {
		if (!sFileHandles[i].inUse) {
			FileHandleEntry &entry = sFileHandles[i];
			sceClibMemset(&entry, 0, sizeof(entry));
			entry.inUse = true;
			entry.fd = fd;
			entry.position = 0;
			WpSceIoStat st;
			if (sceIoGetstatByFd(fd, &st) >= 0)
				entry.size = st.size;
			else
				entry.size = 0;
			if (openParams)
				entry.openParams = *openParams;
			else
				entry.openParams.openFlags = WP_FIOS_O_RDONLY;
			localStrncpy(entry.path, resolved, kMaxPathLen - 1U);
			entry.path[kMaxPathLen - 1U] = '\0';
			*outFH = makeHandle(kHandleKindFH, i);
			return WP_FIOS_OK;
		}
	}
	sceIoClose(fd);
	return WP_FIOS_ERROR_CANT_ALLOCATE_FH;
}

int32_t sceFiosFHOpenSync(const WpFiosOpAttr *attr, WpFiosFH *outFH, const char *path, const WpFiosOpenParams *openParams)
{
	return sceFiosFHOpenWithModeSync(attr, outFH, path, openParams, 0666);
}

WpFiosOp sceFiosFHOpenWithMode(const WpFiosOpAttr *attr, WpFiosFH *outFH, const char *path,
	const WpFiosOpenParams *openParams, int32_t mode)
{
	int32_t err = sceFiosFHOpenWithModeSync(attr, outFH, path, openParams, mode);
	return allocateCompletedOp(attr, err, 0, 0, 0, NULL, path);
}

WpFiosOp sceFiosFHOpen(const WpFiosOpAttr *attr, WpFiosFH *outFH, const char *path, const WpFiosOpenParams *openParams)
{
	return sceFiosFHOpenWithMode(attr, outFH, path, openParams, 0666);
}

WpFiosSize sceFiosFHReadSync(const WpFiosOpAttr *attr, WpFiosFH fh, void *buf, WpFiosSize length)
{
	(void)attr;
	if (length < 0)
		return WP_FIOS_ERROR_BAD_OFFSET;
	if (isDirectIoFh(fh)) {
		SceUID fd = sDirectFds[fh & 0xFF];
		return sceIoRead(fd, buf, (SceSize)length);
	}
	FileHandleEntry *entry = lookupFH(fh);
	if (!entry)
		return WP_FIOS_ERROR_BAD_ID;
	int32_t n = sceIoRead(entry->fd, buf, (SceSize)length);
	if (n > 0)
		entry->position += n;
	return n;
}

WpFiosOp sceFiosFHRead(const WpFiosOpAttr *attr, WpFiosFH fh, void *buf, WpFiosSize length)
{
	WpFiosSize n = sceFiosFHReadSync(attr, fh, buf, length);
	return allocateCompletedOp(attr, n < 0 ? (int32_t)n : WP_FIOS_OK, length, n < 0 ? 0 : n, 0, buf, NULL);
}

WpFiosSize sceFiosFHWriteSync(const WpFiosOpAttr *attr, WpFiosFH fh, const void *buf, WpFiosSize length)
{
	(void)attr;
	if (length < 0)
		return WP_FIOS_ERROR_BAD_OFFSET;
	if (isDirectIoFh(fh)) {
		SceUID fd = sDirectFds[fh & 0xFF];
		return sceIoWrite(fd, buf, (SceSize)length);
	}
	FileHandleEntry *entry = lookupFH(fh);
	if (!entry)
		return WP_FIOS_ERROR_BAD_ID;
	int32_t n = sceIoWrite(entry->fd, buf, (SceSize)length);
	if (n > 0) {
		entry->position += n;
		if (entry->position > entry->size)
			entry->size = entry->position;
	}
	return n;
}

WpFiosOp sceFiosFHWrite(const WpFiosOpAttr *attr, WpFiosFH fh, const void *buf, WpFiosSize length)
{
	WpFiosSize n = sceFiosFHWriteSync(attr, fh, buf, length);
	return allocateCompletedOp(attr, n < 0 ? (int32_t)n : WP_FIOS_OK, length, n < 0 ? 0 : n, 0, (void *)buf, NULL);
}

WpFiosSize sceFiosFHPreadSync(const WpFiosOpAttr *attr, WpFiosFH fh, void *buf, WpFiosSize length, WpFiosOffset offset)
{
	(void)attr;
	if (length < 0 || offset < 0)
		return WP_FIOS_ERROR_BAD_OFFSET;
	FileHandleEntry *entry = lookupFH(fh);
	if (!entry)
		return WP_FIOS_ERROR_BAD_ID;
	return sceIoPread(entry->fd, buf, (SceSize)length, offset);
}

WpFiosOp sceFiosFHPread(const WpFiosOpAttr *attr, WpFiosFH fh, void *buf, WpFiosSize length, WpFiosOffset offset)
{
	WpFiosSize n = sceFiosFHPreadSync(attr, fh, buf, length, offset);
	return allocateCompletedOp(attr, n < 0 ? (int32_t)n : WP_FIOS_OK, length, n < 0 ? 0 : n, offset, buf, NULL);
}

WpFiosSize sceFiosFHPwriteSync(const WpFiosOpAttr *attr, WpFiosFH fh, const void *buf, WpFiosSize length, WpFiosOffset offset)
{
	(void)attr;
	if (length < 0 || offset < 0)
		return WP_FIOS_ERROR_BAD_OFFSET;
	FileHandleEntry *entry = lookupFH(fh);
	if (!entry)
		return WP_FIOS_ERROR_BAD_ID;
	int32_t n = sceIoPwrite(entry->fd, buf, (SceSize)length, offset);
	if (n > 0 && offset + n > entry->size)
		entry->size = offset + n;
	return n;
}

WpFiosOp sceFiosFHPwrite(const WpFiosOpAttr *attr, WpFiosFH fh, const void *buf, WpFiosSize length, WpFiosOffset offset)
{
	WpFiosSize n = sceFiosFHPwriteSync(attr, fh, buf, length, offset);
	return allocateCompletedOp(attr, n < 0 ? (int32_t)n : WP_FIOS_OK, length, n < 0 ? 0 : n, offset, (void *)buf, NULL);
}

WpFiosSize sceFiosFHReadvSync(const WpFiosOpAttr *attr, WpFiosFH fh, const WpFiosBuffer *iov, int32_t iovcnt)
{
	if (!iov || iovcnt < 0)
		return WP_FIOS_ERROR_BAD_IOVCNT;
	WpFiosSize total = 0;
	for (int32_t i = 0; i < iovcnt; ++i) {
		WpFiosSize n = sceFiosFHReadSync(attr, fh, iov[i].pPtr, (WpFiosSize)iov[i].length);
		if (n < 0) return total > 0 ? total : n;
		total += n;
		if ((size_t)n < iov[i].length) break;
	}
	return total;
}

WpFiosOp sceFiosFHReadv(const WpFiosOpAttr *attr, WpFiosFH fh, const WpFiosBuffer *iov, int32_t iovcnt)
{
	WpFiosSize n = sceFiosFHReadvSync(attr, fh, iov, iovcnt);
	return allocateCompletedOp(attr, n < 0 ? (int32_t)n : WP_FIOS_OK, n < 0 ? 0 : n, n < 0 ? 0 : n, 0, NULL, NULL);
}

WpFiosSize sceFiosFHWritevSync(const WpFiosOpAttr *attr, WpFiosFH fh, const WpFiosBuffer *iov, int32_t iovcnt)
{
	if (!iov || iovcnt < 0)
		return WP_FIOS_ERROR_BAD_IOVCNT;
	WpFiosSize total = 0;
	for (int32_t i = 0; i < iovcnt; ++i) {
		WpFiosSize n = sceFiosFHWriteSync(attr, fh, iov[i].pPtr, (WpFiosSize)iov[i].length);
		if (n < 0) return total > 0 ? total : n;
		total += n;
		if ((size_t)n < iov[i].length) break;
	}
	return total;
}

WpFiosOp sceFiosFHWritev(const WpFiosOpAttr *attr, WpFiosFH fh, const WpFiosBuffer *iov, int32_t iovcnt)
{
	WpFiosSize n = sceFiosFHWritevSync(attr, fh, iov, iovcnt);
	return allocateCompletedOp(attr, n < 0 ? (int32_t)n : WP_FIOS_OK, n < 0 ? 0 : n, n < 0 ? 0 : n, 0, NULL, NULL);
}

WpFiosSize sceFiosFHPreadvSync(const WpFiosOpAttr *attr, WpFiosFH fh, const WpFiosBuffer *iov, int32_t iovcnt, WpFiosOffset offset)
{
	if (!iov || iovcnt < 0)
		return WP_FIOS_ERROR_BAD_IOVCNT;
	WpFiosSize total = 0;
	for (int32_t i = 0; i < iovcnt; ++i) {
		WpFiosSize n = sceFiosFHPreadSync(attr, fh, iov[i].pPtr, (WpFiosSize)iov[i].length, offset + total);
		if (n < 0) return total > 0 ? total : n;
		total += n;
		if ((size_t)n < iov[i].length) break;
	}
	return total;
}

WpFiosOp sceFiosFHPreadv(const WpFiosOpAttr *attr, WpFiosFH fh, const WpFiosBuffer *iov, int32_t iovcnt, WpFiosOffset offset)
{
	WpFiosSize n = sceFiosFHPreadvSync(attr, fh, iov, iovcnt, offset);
	return allocateCompletedOp(attr, n < 0 ? (int32_t)n : WP_FIOS_OK, n < 0 ? 0 : n, n < 0 ? 0 : n, offset, NULL, NULL);
}

WpFiosSize sceFiosFHPwritevSync(const WpFiosOpAttr *attr, WpFiosFH fh, const WpFiosBuffer *iov, int32_t iovcnt, WpFiosOffset offset)
{
	if (!iov || iovcnt < 0)
		return WP_FIOS_ERROR_BAD_IOVCNT;
	WpFiosSize total = 0;
	for (int32_t i = 0; i < iovcnt; ++i) {
		WpFiosSize n = sceFiosFHPwriteSync(attr, fh, iov[i].pPtr, (WpFiosSize)iov[i].length, offset + total);
		if (n < 0) return total > 0 ? total : n;
		total += n;
		if ((size_t)n < iov[i].length) break;
	}
	return total;
}

WpFiosOp sceFiosFHPwritev(const WpFiosOpAttr *attr, WpFiosFH fh, const WpFiosBuffer *iov, int32_t iovcnt, WpFiosOffset offset)
{
	WpFiosSize n = sceFiosFHPwritevSync(attr, fh, iov, iovcnt, offset);
	return allocateCompletedOp(attr, n < 0 ? (int32_t)n : WP_FIOS_OK, n < 0 ? 0 : n, n < 0 ? 0 : n, offset, NULL, NULL);
}

int32_t sceFiosFHCloseSync(const WpFiosOpAttr *attr, WpFiosFH fh)
{
	(void)attr;
	if (isDirectIoFh(fh)) {
		uint32_t slot = (uint32_t)(fh & 0xFF);
		int32_t res = sceIoClose(sDirectFds[slot]);
		sDirectFds[slot] = -1;
		return res;
	}
	FileHandleEntry *entry = lookupFH(fh);
	if (!entry)
		return WP_FIOS_ERROR_BAD_ID;
	int32_t res = sceIoClose(entry->fd);
	entry->inUse = false;
	entry->fd = -1;
	return res;
}

WpFiosOp sceFiosFHClose(const WpFiosOpAttr *attr, WpFiosFH fh)
{
	int32_t err = sceFiosFHCloseSync(attr, fh);
	return allocateCompletedOp(attr, err, 0, 0, 0, NULL, NULL);
}

WpFiosOffset sceFiosFHSeek(WpFiosFH fh, WpFiosOffset offset, int32_t whence)
{
	FileHandleEntry *entry = lookupFH(fh);
	if (!entry)
		return WP_FIOS_ERROR_BAD_ID;
	SceOff res = sceIoLseek(entry->fd, offset, whence);
	if (res >= 0)
		entry->position = res;
	return res;
}

WpFiosOffset sceFiosFHTell(WpFiosFH fh)
{
	FileHandleEntry *entry = lookupFH(fh);
	if (!entry)
		return WP_FIOS_ERROR_BAD_ID;
	return entry->position;
}

WpFiosOffset sceFiosFHGetSize(WpFiosFH fh)
{
	FileHandleEntry *entry = lookupFH(fh);
	if (!entry)
		return -1;
	return entry->size;
}

const char *sceFiosFHGetPath(WpFiosFH fh)
{
	FileHandleEntry *entry = lookupFH(fh);
	return entry ? entry->path : NULL;
}

const WpFiosOpenParams *sceFiosFHGetOpenParams(WpFiosFH fh)
{
	FileHandleEntry *entry = lookupFH(fh);
	return entry ? &entry->openParams : NULL;
}

int32_t sceFiosFHStatSync(const WpFiosOpAttr *attr, WpFiosFH fh, WpFiosStat *outStat)
{
	(void)attr;
	if (!outStat)
		return WP_FIOS_ERROR_BAD_PTR;
	FileHandleEntry *entry = lookupFH(fh);
	if (!entry)
		return WP_FIOS_ERROR_BAD_ID;
	WpSceIoStat st;
	int32_t res = sceIoGetstatByFd(entry->fd, &st);
	if (res < 0)
		return res;
	convertIoStatToFiosStat(&st, outStat);
	return WP_FIOS_OK;
}

WpFiosOp sceFiosFHStat(const WpFiosOpAttr *attr, WpFiosFH fh, WpFiosStat *outStat)
{
	int32_t err = sceFiosFHStatSync(attr, fh, outStat);
	return allocateCompletedOp(attr, err, 0, 0, 0, outStat, NULL);
}

int32_t sceFiosFHTruncateSync(const WpFiosOpAttr *attr, WpFiosFH fh, WpFiosOffset length)
{
	(void)attr;
	FileHandleEntry *entry = lookupFH(fh);
	if (!entry)
		return WP_FIOS_ERROR_BAD_ID;
	WpSceIoStat st;
	sceClibMemset(&st, 0, sizeof(st));
	st.size = length;
	int32_t res = sceIoChstat(entry->path, &st, 0x0008);
	if (res >= 0)
		entry->size = length;
	return res;
}

WpFiosOp sceFiosFHTruncate(const WpFiosOpAttr *attr, WpFiosFH fh, WpFiosOffset length)
{
	int32_t err = sceFiosFHTruncateSync(attr, fh, length);
	return allocateCompletedOp(attr, err, 0, 0, length, NULL, NULL);
}

int32_t sceFiosFHSyncSync(const WpFiosOpAttr *attr, WpFiosFH fh)
{
	(void)attr;
	FileHandleEntry *entry = lookupFH(fh);
	if (!entry)
		return WP_FIOS_ERROR_BAD_ID;
	return sceIoSyncByFd(entry->fd, 0);
}

WpFiosOp sceFiosFHSync(const WpFiosOpAttr *attr, WpFiosFH fh)
{
	int32_t err = sceFiosFHSyncSync(attr, fh);
	return allocateCompletedOp(attr, err, 0, 0, 0, NULL, NULL);
}

int32_t sceFiosFHIoctlSync(const WpFiosOpAttr *attr, WpFiosFH fh, int32_t cmd,
	const void *inBuf, size_t inLen, void *outBuf, size_t outLen)
{
	(void)attr;
	FileHandleEntry *entry = lookupFH(fh);
	if (!entry)
		return WP_FIOS_ERROR_BAD_ID;
	return sceIoIoctl(entry->fd, (uint32_t)cmd, (void *)inBuf, (SceSize)inLen, outBuf, (SceSize)outLen);
}

WpFiosOp sceFiosFHIoctl(const WpFiosOpAttr *attr, WpFiosFH fh, int32_t cmd,
	const void *inBuf, size_t inLen, void *outBuf, size_t outLen)
{
	int32_t err = sceFiosFHIoctlSync(attr, fh, cmd, inBuf, inLen, outBuf, outLen);
	return allocateCompletedOp(attr, err, 0, 0, 0, outBuf, NULL);
}

/* Directory Handles */
int32_t sceFiosDHOpenSync(const WpFiosOpAttr *attr, WpFiosDH *outDH, const char *path, WpFiosBuffer buf)
{
	(void)attr;
	(void)buf;
	if (!outDH || !path)
		return WP_FIOS_ERROR_BAD_PTR;
	*outDH = WP_FIOS_DH_INVALID;
	char resolved[kMaxPathLen];
	resolveOverlays(path, resolved, sizeof(resolved));
	SceUID dd = sceIoDopen(resolved);
	if (dd < 0)
		return dd;
	for (uint32_t i = 0U; i < kMaxDirHandles; ++i) {
		if (!sDirHandles[i].inUse) {
			sDirHandles[i].inUse = true;
			sDirHandles[i].dd = dd;
			localStrncpy(sDirHandles[i].path, resolved, kMaxPathLen - 1U);
			sDirHandles[i].path[kMaxPathLen - 1U] = '\0';
			*outDH = makeHandle(kHandleKindDH, i);
			return WP_FIOS_OK;
		}
	}
	sceIoDclose(dd);
	return WP_FIOS_ERROR_CANT_ALLOCATE_DH;
}

WpFiosOp sceFiosDHOpen(const WpFiosOpAttr *attr, WpFiosDH *outDH, const char *path, WpFiosBuffer buf)
{
	int32_t err = sceFiosDHOpenSync(attr, outDH, path, buf);
	return allocateCompletedOp(attr, err, 0, 0, 0, NULL, path);
}

int32_t sceFiosDHReadSync(const WpFiosOpAttr *attr, WpFiosDH dh, WpFiosDirEntry *outEntry)
{
	(void)attr;
	if (!outEntry)
		return WP_FIOS_ERROR_BAD_PTR;
	DirHandleEntry *entry = lookupDH(dh);
	if (!entry)
		return WP_FIOS_ERROR_BAD_ID;
	WpSceIoDirent dirent;
	sceClibMemset(&dirent, 0, sizeof(dirent));
	int32_t res = sceIoDread(entry->dd, &dirent);
	if (res < 0)
		return res;
	if (res == 0)
		return WP_FIOS_ERROR_EOF;
	sceClibMemset(outEntry, 0, sizeof(*outEntry));
	outEntry->fileSize = dirent.stat.size;
	outEntry->statFlags = (dirent.stat.mode & 0x1000) ? 1U : 0U;
	size_t baseLen = localStrnlen(entry->path, kMaxPathLen);
	int fullLen = sceClibSnprintf(outEntry->fullPath, sizeof(outEntry->fullPath), "%s/%s", entry->path, dirent.name);
	outEntry->fullPathLength = (uint16_t)(fullLen > 0 ? fullLen : 0);
	outEntry->offsetToName = (uint16_t)(baseLen + 1U);
	outEntry->nameOffset = outEntry->offsetToName;
	outEntry->nameLength = (uint16_t)localStrnlen(dirent.name, sizeof(dirent.name));
	return WP_FIOS_OK;
}

WpFiosOp sceFiosDHRead(const WpFiosOpAttr *attr, WpFiosDH dh, WpFiosDirEntry *outEntry)
{
	int32_t err = sceFiosDHReadSync(attr, dh, outEntry);
	return allocateCompletedOp(attr, err, 0, 0, 0, outEntry, NULL);
}

int32_t sceFiosDHCloseSync(const WpFiosOpAttr *attr, WpFiosDH dh)
{
	(void)attr;
	DirHandleEntry *entry = lookupDH(dh);
	if (!entry)
		return WP_FIOS_ERROR_BAD_ID;
	int32_t res = sceIoDclose(entry->dd);
	entry->inUse = false;
	entry->dd = -1;
	return res;
}

WpFiosOp sceFiosDHClose(const WpFiosOpAttr *attr, WpFiosDH dh)
{
	int32_t err = sceFiosDHCloseSync(attr, dh);
	return allocateCompletedOp(attr, err, 0, 0, 0, NULL, NULL);
}

const char *sceFiosDHGetPath(WpFiosDH dh)
{
	DirHandleEntry *entry = lookupDH(dh);
	return entry ? entry->path : NULL;
}

/* Whole-file & path operations */
int32_t sceFiosStatSync(const WpFiosOpAttr *attr, const char *path, WpFiosStat *outStat)
{
	(void)attr;
	if (!path || !outStat)
		return WP_FIOS_ERROR_BAD_PTR;
	char resolved[kMaxPathLen];
	resolveOverlays(path, resolved, sizeof(resolved));
	WpSceIoStat st;
	int32_t res = sceIoGetstat(resolved, &st);
	if (res < 0)
		return res;
	convertIoStatToFiosStat(&st, outStat);
	return WP_FIOS_OK;
}

WpFiosOp sceFiosStat(const WpFiosOpAttr *attr, const char *path, WpFiosStat *outStat)
{
	int32_t err = sceFiosStatSync(attr, path, outStat);
	return allocateCompletedOp(attr, err, 0, 0, 0, outStat, path);
}

int32_t sceFiosChangeStatSync(const WpFiosOpAttr *attr, const char *path, const WpFiosStat *stat, uint32_t cbit)
{
	(void)attr;
	if (!path || !stat)
		return WP_FIOS_ERROR_BAD_PTR;
	char resolved[kMaxPathLen];
	resolveOverlays(path, resolved, sizeof(resolved));
	WpSceIoStat st;
	sceClibMemset(&st, 0, sizeof(st));
	st.size = stat->fileSize;
	st.mode = (int32_t)stat->mode;
	return sceIoChstat(resolved, &st, cbit);
}

WpFiosOp sceFiosChangeStat(const WpFiosOpAttr *attr, const char *path, const WpFiosStat *stat, uint32_t cbit)
{
	int32_t err = sceFiosChangeStatSync(attr, path, stat, cbit);
	return allocateCompletedOp(attr, err, 0, 0, 0, NULL, path);
}

int32_t sceFiosExistsSync(const WpFiosOpAttr *attr, const char *path)
{
	WpFiosStat st;
	return sceFiosStatSync(attr, path, &st) == WP_FIOS_OK ? 1 : 0;
}

WpFiosOp sceFiosExists(const WpFiosOpAttr *attr, const char *path, uint8_t *outExists)
{
	int32_t exists = sceFiosExistsSync(attr, path);
	if (outExists)
		*outExists = exists ? 1U : 0U;
	return allocateCompletedOp(attr, WP_FIOS_OK, 0, 0, 0, outExists, path);
}

int32_t sceFiosFileExistsSync(const WpFiosOpAttr *attr, const char *path)
{
	WpFiosStat st;
	if (sceFiosStatSync(attr, path, &st) != WP_FIOS_OK)
		return 0;
	return (st.statFlags & 1U) == 0U ? 1 : 0;
}

WpFiosOp sceFiosFileExists(const WpFiosOpAttr *attr, const char *path, uint8_t *outExists)
{
	int32_t exists = sceFiosFileExistsSync(attr, path);
	if (outExists)
		*outExists = exists ? 1U : 0U;
	return allocateCompletedOp(attr, WP_FIOS_OK, 0, 0, 0, outExists, path);
}

int32_t sceFiosDirectoryExistsSync(const WpFiosOpAttr *attr, const char *path)
{
	WpFiosStat st;
	if (sceFiosStatSync(attr, path, &st) != WP_FIOS_OK)
		return 0;
	return (st.statFlags & 1U) != 0U ? 1 : 0;
}

WpFiosOp sceFiosDirectoryExists(const WpFiosOpAttr *attr, const char *path, uint8_t *outExists)
{
	int32_t exists = sceFiosDirectoryExistsSync(attr, path);
	if (outExists)
		*outExists = exists ? 1U : 0U;
	return allocateCompletedOp(attr, WP_FIOS_OK, 0, 0, 0, outExists, path);
}

WpFiosSize sceFiosFileGetSizeSync(const WpFiosOpAttr *attr, const char *path)
{
	WpFiosStat st;
	int32_t res = sceFiosStatSync(attr, path, &st);
	if (res < 0)
		return res;
	return st.fileSize;
}

WpFiosOp sceFiosFileGetSize(const WpFiosOpAttr *attr, const char *path)
{
	WpFiosSize sz = sceFiosFileGetSizeSync(attr, path);
	return allocateCompletedOp(attr, sz < 0 ? (int32_t)sz : WP_FIOS_OK, 0, sz < 0 ? 0 : sz, 0, NULL, path);
}

WpFiosSize sceFiosFileReadSync(const WpFiosOpAttr *attr, const char *path, void *buf, WpFiosSize length, WpFiosOffset offset)
{
	WpFiosFH fh = WP_FIOS_FH_INVALID;
	int32_t res = sceFiosFHOpenSync(attr, &fh, path, NULL);
	if (res < 0)
		return res;
	WpFiosSize n = sceFiosFHPreadSync(attr, fh, buf, length, offset);
	sceFiosFHCloseSync(attr, fh);
	return n;
}

WpFiosOp sceFiosFileRead(const WpFiosOpAttr *attr, const char *path, void *buf, WpFiosSize length, WpFiosOffset offset)
{
	WpFiosSize n = sceFiosFileReadSync(attr, path, buf, length, offset);
	return allocateCompletedOp(attr, n < 0 ? (int32_t)n : WP_FIOS_OK, length, n < 0 ? 0 : n, offset, buf, path);
}

WpFiosSize sceFiosFileWriteSync(const WpFiosOpAttr *attr, const char *path, const void *buf, WpFiosSize length, WpFiosOffset offset)
{
	WpFiosOpenParams op;
	sceClibMemset(&op, 0, sizeof(op));
	op.openFlags = WP_FIOS_O_WRONLY | WP_FIOS_O_CREAT;
	WpFiosFH fh = WP_FIOS_FH_INVALID;
	int32_t res = sceFiosFHOpenSync(attr, &fh, path, &op);
	if (res < 0)
		return res;
	WpFiosSize n = sceFiosFHPwriteSync(attr, fh, buf, length, offset);
	sceFiosFHCloseSync(attr, fh);
	return n;
}

WpFiosOp sceFiosFileWrite(const WpFiosOpAttr *attr, const char *path, const void *buf, WpFiosSize length, WpFiosOffset offset)
{
	WpFiosSize n = sceFiosFileWriteSync(attr, path, buf, length, offset);
	return allocateCompletedOp(attr, n < 0 ? (int32_t)n : WP_FIOS_OK, length, n < 0 ? 0 : n, offset, (void *)buf, path);
}

int32_t sceFiosFileTruncateSync(const WpFiosOpAttr *attr, const char *path, WpFiosOffset length)
{
	WpFiosStat st;
	sceClibMemset(&st, 0, sizeof(st));
	st.fileSize = length;
	return sceFiosChangeStatSync(attr, path, &st, 0x0008);
}

WpFiosOp sceFiosFileTruncate(const WpFiosOpAttr *attr, const char *path, WpFiosOffset length)
{
	int32_t err = sceFiosFileTruncateSync(attr, path, length);
	return allocateCompletedOp(attr, err, 0, 0, length, NULL, path);
}

int32_t sceFiosFileDeleteSync(const WpFiosOpAttr *attr, const char *path)
{
	(void)attr;
	if (!path)
		return WP_FIOS_ERROR_BAD_PTR;
	char resolved[kMaxPathLen];
	resolveOverlays(path, resolved, sizeof(resolved));
	return sceIoRemove(resolved);
}

WpFiosOp sceFiosFileDelete(const WpFiosOpAttr *attr, const char *path)
{
	int32_t err = sceFiosFileDeleteSync(attr, path);
	return allocateCompletedOp(attr, err, 0, 0, 0, NULL, path);
}

int32_t sceFiosDirectoryCreateWithModeSync(const WpFiosOpAttr *attr, const char *path, int32_t mode)
{
	(void)attr;
	if (!path)
		return WP_FIOS_ERROR_BAD_PTR;
	char resolved[kMaxPathLen];
	resolveOverlays(path, resolved, sizeof(resolved));
	return sceIoMkdir(resolved, mode ? mode : 0777);
}

WpFiosOp sceFiosDirectoryCreateWithMode(const WpFiosOpAttr *attr, const char *path, int32_t mode)
{
	int32_t err = sceFiosDirectoryCreateWithModeSync(attr, path, mode);
	return allocateCompletedOp(attr, err, 0, 0, 0, NULL, path);
}

int32_t sceFiosDirectoryCreateSync(const WpFiosOpAttr *attr, const char *path)
{
	return sceFiosDirectoryCreateWithModeSync(attr, path, 0777);
}

WpFiosOp sceFiosDirectoryCreate(const WpFiosOpAttr *attr, const char *path)
{
	return sceFiosDirectoryCreateWithMode(attr, path, 0777);
}

int32_t sceFiosDirectoryDeleteSync(const WpFiosOpAttr *attr, const char *path)
{
	(void)attr;
	if (!path)
		return WP_FIOS_ERROR_BAD_PTR;
	char resolved[kMaxPathLen];
	resolveOverlays(path, resolved, sizeof(resolved));
	return sceIoRmdir(resolved);
}

WpFiosOp sceFiosDirectoryDelete(const WpFiosOpAttr *attr, const char *path)
{
	int32_t err = sceFiosDirectoryDeleteSync(attr, path);
	return allocateCompletedOp(attr, err, 0, 0, 0, NULL, path);
}

int32_t sceFiosDeleteSync(const WpFiosOpAttr *attr, const char *path)
{
	if (sceFiosDirectoryExistsSync(attr, path))
		return sceFiosDirectoryDeleteSync(attr, path);
	return sceFiosFileDeleteSync(attr, path);
}

WpFiosOp sceFiosDelete(const WpFiosOpAttr *attr, const char *path)
{
	int32_t err = sceFiosDeleteSync(attr, path);
	return allocateCompletedOp(attr, err, 0, 0, 0, NULL, path);
}

int32_t sceFiosRenameSync(const WpFiosOpAttr *attr, const char *oldPath, const char *newPath)
{
	(void)attr;
	if (!oldPath || !newPath)
		return WP_FIOS_ERROR_BAD_PTR;
	char resOld[kMaxPathLen];
	char resNew[kMaxPathLen];
	resolveOverlays(oldPath, resOld, sizeof(resOld));
	resolveOverlays(newPath, resNew, sizeof(resNew));
	return sceIoRename(resOld, resNew);
}

WpFiosOp sceFiosRename(const WpFiosOpAttr *attr, const char *oldPath, const char *newPath)
{
	int32_t err = sceFiosRenameSync(attr, oldPath, newPath);
	return allocateCompletedOp(attr, err, 0, 0, 0, NULL, oldPath);
}

int32_t sceFiosSyncSync(const WpFiosOpAttr *attr, const char *path)
{
	(void)attr;
	if (!path)
		return WP_FIOS_ERROR_BAD_PTR;
	return sceIoSync(path, 0);
}

WpFiosOp sceFiosSync(const WpFiosOpAttr *attr, const char *path)
{
	int32_t err = sceFiosSyncSync(attr, path);
	return allocateCompletedOp(attr, err, 0, 0, 0, NULL, path);
}

int32_t sceFiosDevctlSync(const WpFiosOpAttr *attr, const char *path, int32_t cmd,
	const void *inBuf, size_t inLen, void *outBuf, size_t outLen)
{
	(void)attr;
	if (!path)
		return WP_FIOS_ERROR_BAD_PTR;
	return sceIoDevctl(path, (uint32_t)cmd, (void *)inBuf, (SceSize)inLen, outBuf, (SceSize)outLen);
}

WpFiosOp sceFiosDevctl(const WpFiosOpAttr *attr, const char *path, int32_t cmd,
	const void *inBuf, size_t inLen, void *outBuf, size_t outLen)
{
	int32_t err = sceFiosDevctlSync(attr, path, cmd, inBuf, inLen, outBuf, outLen);
	return allocateCompletedOp(attr, err, 0, 0, 0, outBuf, path);
}

int32_t sceFiosResolveSync(const WpFiosOpAttr *attr, const WpFiosTuple *inTuple, WpFiosTuple *outTuple)
{
	(void)attr;
	if (!inTuple || !outTuple)
		return WP_FIOS_ERROR_BAD_PTR;
	*outTuple = *inTuple;
	return WP_FIOS_OK;
}

WpFiosOp sceFiosResolve(const WpFiosOpAttr *attr, const WpFiosTuple *inTuple, WpFiosTuple *outTuple)
{
	int32_t err = sceFiosResolveSync(attr, inTuple, outTuple);
	return allocateCompletedOp(attr, err, 0, 0, 0, outTuple, NULL);
}

/* Op management */
int32_t sceFiosOpIsDone(WpFiosOp op)
{
	OpEntry *entry = lookupOp(op);
	return (entry && entry->done) ? 1 : 0;
}

int32_t sceFiosOpIsCancelled(WpFiosOp op)
{
	OpEntry *entry = lookupOp(op);
	return (entry && entry->cancelled) ? 1 : 0;
}

int32_t sceFiosOpWait(WpFiosOp op)
{
	OpEntry *entry = lookupOp(op);
	return entry ? entry->errorCode : WP_FIOS_ERROR_BAD_ID;
}

int32_t sceFiosOpWaitUntil(WpFiosOp op, WpFiosTime deadline)
{
	(void)deadline;
	return sceFiosOpWait(op);
}

void sceFiosOpDelete(WpFiosOp op)
{
	OpEntry *entry = lookupOp(op);
	if (entry)
		entry->inUse = false;
}

int32_t sceFiosOpSyncWait(WpFiosOp op)
{
	OpEntry *entry = lookupOp(op);
	if (!entry)
		return WP_FIOS_ERROR_BAD_ID;
	int32_t err = entry->errorCode;
	entry->inUse = false;
	return err;
}

WpFiosSize sceFiosOpSyncWaitForIO(WpFiosOp op)
{
	OpEntry *entry = lookupOp(op);
	if (!entry)
		return WP_FIOS_ERROR_BAD_ID;
	WpFiosSize retCount = entry->errorCode < 0 ? (WpFiosSize)entry->errorCode : entry->actualCount;
	entry->inUse = false;
	return retCount;
}

int32_t sceFiosOpGetError(WpFiosOp op)
{
	OpEntry *entry = lookupOp(op);
	return entry ? entry->errorCode : WP_FIOS_ERROR_BAD_ID;
}

void sceFiosOpCancel(WpFiosOp op)
{
	OpEntry *entry = lookupOp(op);
	if (entry)
		entry->cancelled = true;
}

WpFiosSize sceFiosOpGetActualCount(WpFiosOp op)
{
	OpEntry *entry = lookupOp(op);
	return entry ? entry->actualCount : 0;
}

WpFiosSize sceFiosOpGetRequestCount(WpFiosOp op)
{
	OpEntry *entry = lookupOp(op);
	return entry ? entry->requestCount : 0;
}

WpFiosOffset sceFiosOpGetOffset(WpFiosOp op)
{
	OpEntry *entry = lookupOp(op);
	return entry ? entry->offset : 0;
}

void *sceFiosOpGetBuffer(WpFiosOp op)
{
	OpEntry *entry = lookupOp(op);
	return entry ? entry->buffer : NULL;
}

const char *sceFiosOpGetPath(WpFiosOp op)
{
	OpEntry *entry = lookupOp(op);
	return entry ? entry->path : NULL;
}

const WpFiosOpAttr *sceFiosOpGetAttr(WpFiosOp op)
{
	OpEntry *entry = lookupOp(op);
	return entry ? &entry->attr : NULL;
}

int32_t sceFiosOpReschedule(WpFiosOp op, WpFiosTime newDeadline)
{
	OpEntry *entry = lookupOp(op);
	if (!entry)
		return WP_FIOS_ERROR_BAD_ID;
	entry->attr.deadline = newDeadline;
	return WP_FIOS_OK;
}

/* Overlays */
int32_t sceFiosOverlayAdd(const WpFiosOverlay *overlay, WpFiosOverlayID *outId)
{
	if (!overlay || !outId)
		return WP_FIOS_ERROR_BAD_PTR;
	for (uint32_t i = 0U; i < kMaxOverlays; ++i) {
		if (!sOverlayUsed[i]) {
			sOverlayUsed[i] = true;
			sOverlays[i] = *overlay;
			sOverlays[i].id = (WpFiosOverlayID)(i + 1U);
			*outId = sOverlays[i].id;
			return WP_FIOS_OK;
		}
	}
	return WP_FIOS_ERROR_TOO_MANY_OVERLAYS;
}

int32_t sceFiosOverlayRemove(WpFiosOverlayID id)
{
	if (id <= 0 || (uint32_t)id > kMaxOverlays || !sOverlayUsed[id - 1])
		return WP_FIOS_ERROR_BAD_OVERLAY;
	sOverlayUsed[id - 1] = false;
	return WP_FIOS_OK;
}

int32_t sceFiosOverlayModify(WpFiosOverlayID id, const WpFiosOverlay *newValue)
{
	if (!newValue)
		return WP_FIOS_ERROR_BAD_PTR;
	if (id <= 0 || (uint32_t)id > kMaxOverlays || !sOverlayUsed[id - 1])
		return WP_FIOS_ERROR_BAD_OVERLAY;
	sOverlays[id - 1] = *newValue;
	sOverlays[id - 1].id = id;
	return WP_FIOS_OK;
}

int32_t sceFiosOverlayGetInfo(WpFiosOverlayID id, WpFiosOverlay *outOverlay)
{
	if (!outOverlay)
		return WP_FIOS_ERROR_BAD_PTR;
	if (id <= 0 || (uint32_t)id > kMaxOverlays || !sOverlayUsed[id - 1])
		return WP_FIOS_ERROR_BAD_OVERLAY;
	*outOverlay = sOverlays[id - 1];
	return WP_FIOS_OK;
}

int32_t sceFiosOverlayGetList(SceUID pid, uint8_t minOrder, uint8_t maxOrder,
	WpFiosOverlayID *outIds, size_t maxIds, size_t *outActualIds)
{
	(void)pid;
	size_t count = 0U;
	for (uint32_t i = 0U; i < kMaxOverlays; ++i) {
		if (!sOverlayUsed[i])
			continue;
		if (sOverlays[i].order < minOrder || sOverlays[i].order > maxOrder)
			continue;
		if (outIds && count < maxIds)
			outIds[count] = sOverlays[i].id;
		++count;
	}
	if (outActualIds)
		*outActualIds = count;
	return WP_FIOS_OK;
}

int32_t sceFiosOverlayResolveSync(SceUID pid, int32_t resolveFlag, const char *inPath, char *outPath, size_t maxPath)
{
	(void)pid;
	(void)resolveFlag;
	if (!inPath || !outPath || maxPath == 0U)
		return WP_FIOS_ERROR_BAD_PTR;
	resolveOverlays(inPath, outPath, maxPath);
	return WP_FIOS_OK;
}

/* Filters & Archives */
int32_t sceFiosIOFilterAdd(int32_t index, void *callback, void *context)
{
	if (index < 0) {
		for (uint32_t i = 0U; i < kMaxFilters; ++i) {
			if (!sFilters[i].inUse) {
				sFilters[i].inUse = true;
				sFilters[i].callback = callback;
				sFilters[i].context = context;
				return (int32_t)i;
			}
		}
		return WP_FIOS_ERROR_BAD_PARAMS;
	}
	if ((uint32_t)index >= kMaxFilters)
		return WP_FIOS_ERROR_BAD_PARAMS;
	sFilters[index].inUse = true;
	sFilters[index].callback = callback;
	sFilters[index].context = context;
	return index;
}

int32_t sceFiosIOFilterRemove(int32_t index)
{
	if (index < 0 || (uint32_t)index >= kMaxFilters || !sFilters[index].inUse)
		return WP_FIOS_ERROR_BAD_PARAMS;
	sFilters[index].inUse = false;
	return WP_FIOS_OK;
}

int32_t sceFiosIOFilterGetInfo(int32_t index, void **outCallback, void **outContext)
{
	if (index < 0 || (uint32_t)index >= kMaxFilters || !sFilters[index].inUse)
		return WP_FIOS_ERROR_BAD_PARAMS;
	if (outCallback) *outCallback = sFilters[index].callback;
	if (outContext) *outContext = sFilters[index].context;
	return WP_FIOS_OK;
}

void sceFiosIOFilterPsarcDearchiver(void *context, void *callback)
{
	(void)context;
	(void)callback;
}

WpFiosSize sceFiosArchiveGetMountBufferSizeSync(const WpFiosOpAttr *attr, const char *archivePath, const void *openParams)
{
	(void)attr;
	(void)archivePath;
	(void)openParams;
	return 4096;
}

WpFiosOp sceFiosArchiveGetMountBufferSize(const WpFiosOpAttr *attr, const char *archivePath, const void *openParams)
{
	WpFiosSize sz = sceFiosArchiveGetMountBufferSizeSync(attr, archivePath, openParams);
	return allocateCompletedOp(attr, WP_FIOS_OK, 0, sz, 0, NULL, archivePath);
}

int32_t sceFiosArchiveMountSync(const WpFiosOpAttr *attr, WpFiosFH *outFH, const char *archivePath,
	const char *mountPoint, WpFiosBuffer mountBuffer, const void *openParams)
{
	(void)mountPoint;
	(void)mountBuffer;
	return sceFiosFHOpenSync(attr, outFH, archivePath, (const WpFiosOpenParams *)openParams);
}

WpFiosOp sceFiosArchiveMount(const WpFiosOpAttr *attr, WpFiosFH *outFH, const char *archivePath,
	const char *mountPoint, WpFiosBuffer mountBuffer, const void *openParams)
{
	int32_t err = sceFiosArchiveMountSync(attr, outFH, archivePath, mountPoint, mountBuffer, openParams);
	return allocateCompletedOp(attr, err, 0, 0, 0, NULL, archivePath);
}

int32_t sceFiosArchiveUnmountSync(const WpFiosOpAttr *attr, WpFiosFH fh)
{
	return sceFiosFHCloseSync(attr, fh);
}

WpFiosOp sceFiosArchiveUnmount(const WpFiosOpAttr *attr, WpFiosFH fh)
{
	int32_t err = sceFiosArchiveUnmountSync(attr, fh);
	return allocateCompletedOp(attr, err, 0, 0, 0, NULL, NULL);
}

/* Handle enumeration & Debug dumps */
size_t sceFiosGetAllFHs(WpFiosFH *outArray, size_t arraySize)
{
	size_t count = 0U;
	for (uint32_t i = 0U; i < kMaxFileHandles; ++i) {
		if (!sFileHandles[i].inUse) continue;
		if (outArray && count < arraySize)
			outArray[count] = makeHandle(kHandleKindFH, i);
		++count;
	}
	return count;
}

size_t sceFiosGetAllDHs(WpFiosDH *outArray, size_t arraySize)
{
	size_t count = 0U;
	for (uint32_t i = 0U; i < kMaxDirHandles; ++i) {
		if (!sDirHandles[i].inUse) continue;
		if (outArray && count < arraySize)
			outArray[count] = makeHandle(kHandleKindDH, i);
		++count;
	}
	return count;
}

size_t sceFiosGetAllOps(WpFiosOp *outArray, size_t arraySize)
{
	size_t count = 0U;
	for (uint32_t i = 0U; i < kMaxOps; ++i) {
		if (!sOps[i].inUse) continue;
		if (outArray && count < arraySize)
			outArray[count] = makeHandle(kHandleKindOp, i);
		++count;
	}
	return count;
}

char *sceFiosDebugDumpError(int32_t err, char *outBuf, size_t bufSize)
{
	if (outBuf && bufSize > 0U)
		sceClibSnprintf(outBuf, bufSize, "0x%08x", (unsigned int)err);
	return outBuf;
}

char *sceFiosDebugDumpOp(WpFiosOp op, char *outBuf, size_t bufSize)
{
	if (outBuf && bufSize > 0U)
		sceClibSnprintf(outBuf, bufSize, "op=0x%08x", (unsigned int)op);
	return outBuf;
}

char *sceFiosDebugDumpFH(WpFiosFH fh, char *outBuf, size_t bufSize)
{
	if (outBuf && bufSize > 0U)
		sceClibSnprintf(outBuf, bufSize, "fh=0x%08x", (unsigned int)fh);
	return outBuf;
}

char *sceFiosDebugDumpDH(WpFiosDH dh, char *outBuf, size_t bufSize)
{
	if (outBuf && bufSize > 0U)
		sceClibSnprintf(outBuf, bufSize, "dh=0x%08x", (unsigned int)dh);
	return outBuf;
}

char *sceFiosDebugDumpDate(WpFiosDate date, char *outBuf, size_t bufSize)
{
	if (outBuf && bufSize > 0U) {
		WpFiosDateComponents c;
		sceFiosDateToComponents(date, &c);
		sceClibSnprintf(outBuf, bufSize, "%04lld-%02u-%02u %02u:%02u:%02u",
			(long long)c.year, c.month, c.day, c.hour, c.minute, c.second);
	}
	return outBuf;
}

} /* extern "C" */
