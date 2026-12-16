#include <string.h>
#include <sys/time.h>
#include <unistd.h>

#include "sqlite3.h"

static int psp2Open(sqlite3_vfs *pVfs, const char *zName, sqlite3_file *pFile, int flags, int *pOutFlags)
{
    (void)pVfs;
    (void)zName;
    (void)pFile;
    (void)flags;
    (void)pOutFlags;
    return SQLITE_OK;
}

static int psp2Delete(sqlite3_vfs *pVfs, const char *zPath, int dirSync)
{
    (void)pVfs;
    (void)zPath;
    (void)dirSync;
    return SQLITE_OK;
}

static int psp2Access(sqlite3_vfs *pVfs, const char *zPath, int flags, int *pResOut)
{
    (void)pVfs;
    (void)zPath;
    (void)flags;
    (void)pResOut;
    return SQLITE_OK;
}

static int psp2FullPathname(sqlite3_vfs *pVfs, const char *zPath, int nOut, char *zOut)
{
    (void)pVfs;
    (void)zPath;
    (void)nOut;
    (void)zOut;
    return SQLITE_OK;
}

static void *psp2DlOpen(sqlite3_vfs *pVfs, const char *zPath)
{
    (void)pVfs;
    (void)zPath;
    return NULL;
}

static void psp2DlError(sqlite3_vfs *pVfs, int nByte, char *zErrMsg)
{
    (void)pVfs;
    (void)nByte;
    (void)zErrMsg;
}

static void (*psp2DlSym(sqlite3_vfs *pVfs, void *pHandle, const char *zSymbol))(void)
{
    (void)pVfs;
    (void)pHandle;
    (void)zSymbol;
    return NULL;
}

static void psp2DlClose(sqlite3_vfs *pVfs, void *pHandle)
{
    (void)pVfs;
    (void)pHandle;
}

static int psp2Randomness(sqlite3_vfs *pVfs, int nByte, char *zBuf)
{
    struct timeval tv;
    int got;

    (void)pVfs;
    memset(zBuf, 0, (size_t)nByte);
    gettimeofday(&tv, NULL);
    got = (unsigned int)nByte > sizeof(tv) ? (int)sizeof(tv) : nByte;
    memcpy(zBuf, &tv, (size_t)got);
    if (got < nByte) {
        pid_t pid = getpid();
        int rem = nByte - got;
        int take = (unsigned int)rem > sizeof(pid) ? (int)sizeof(pid) : rem;
        memcpy(zBuf + got, &pid, (size_t)take);
        got += take;
    }
    return got;
}

static int psp2Sleep(sqlite3_vfs *pVfs, int microseconds)
{
    (void)pVfs;
    sleep((unsigned int)(microseconds / 1000000));
    return microseconds;
}

static int psp2CurrentTime(sqlite3_vfs *pVfs, double *prNow)
{
    (void)pVfs;
    (void)prNow;
    return SQLITE_OK;
}

static int psp2GetLastError(sqlite3_vfs *pVfs, int nBuf, char *zBuf)
{
    (void)pVfs;
    (void)nBuf;
    (void)zBuf;
    return 0;
}

static sqlite3_vfs s_psp2Vfs = {
    1,
    12,
    256,
    NULL,
    "psp2",
    NULL,
    psp2Open,
    psp2Delete,
    psp2Access,
    psp2FullPathname,
    psp2DlOpen,
    psp2DlError,
    psp2DlSym,
    psp2DlClose,
    psp2Randomness,
    psp2Sleep,
    psp2CurrentTime,
    psp2GetLastError,
    NULL,
    NULL,
    NULL
};

int sqlite3_os_init(void)
{
    sqlite3_vfs_register(&s_psp2Vfs, 1);
    return SQLITE_OK;
}

int sqlite3_os_end(void)
{
    return SQLITE_OK;
}
