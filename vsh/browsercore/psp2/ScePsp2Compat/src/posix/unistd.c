#include <errno.h>
#include <fcntl.h>
#include <libgen.h>
#include <sched.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <time.h>
#include <unistd.h>

#include <kernel/iofilemgr.h>
#include <kernel/processmgr.h>
#include <kernel/threadmgr.h>
#include <libsfmt19937.h>
#include <rtc.h>

extern int sceAppMgrGrowMemory(unsigned int size, int flag);

typedef struct {
    char key[64];
    char value[128];
} PosixEnvEntry;

static char s_dirnameBuf[1024];
static PosixEnvEntry s_envTable[128];

int close(int fd)
{
    if (sceIoClose(fd) == 0)
        return 0;
    if (closesocket(fd) == 0)
        return 0;
    if (sceKernelDeleteMsgPipe(fd) == 0)
        return 0;
    return -1;
}

ssize_t read(int fd, void *buf, size_t count)
{
    SceSSize ret = sceIoRead(fd, buf, (SceSize)count);
    if (ret < 0) {
        SceSize got = (SceSize)ret;
        if (sceKernelReceiveMsgPipe(fd, buf, (SceSize)count, 0, &got, NULL) != 0)
            return -1;
        return (ssize_t)got;
    }
    return (ssize_t)ret;
}

ssize_t write(int fd, const void *buf, size_t count)
{
    SceSSize ret = sceIoWrite(fd, buf, (SceSize)count);
    if (ret < 0) {
        SceSize sent = (SceSize)ret;
        if (sceKernelSendMsgPipe(fd, (void *)buf, (SceSize)count, 0, &sent, NULL) != 0)
            return -1;
        return (ssize_t)sent;
    }
    return (ssize_t)ret;
}

off_t lseek(int fd, off_t offset, int whence)
{
    SceOff ret = sceIoLseek(fd, offset, whence);
    if (ret < 0)
        return -1;
    return (off_t)ret;
}

int rmdir(const char *pathname)
{
    return sceIoRmdir(pathname) == 0 ? 0 : -1;
}

int ftruncate(int fd, off_t length)
{
    SceIoStat st;

    if (length < 0)
        return -1;
    st.st_size = length;
    return sceIoChstatByFd(fd, &st, SCE_CST_SIZE) == 0 ? 0 : -1;
}

int unlink(const char *pathname)
{
    return sceIoRemove(pathname) == 0 ? 0 : -1;
}

int access(const char *pathname, int mode)
{
    SceIoStat st;

    if (sceIoGetstat(pathname, &st) != 0)
        return -1;
    if (mode == 0)
        return 0;
    if (((((unsigned int)st.st_mode >> 6) & 7u) & (unsigned int)mode) == (unsigned int)mode)
        return 0;
    errno = EACCES;
    return -1;
}

char *getcwd(char *buf, size_t size)
{
    (void)buf;
    (void)size;
    return NULL;
}

int gethostname(char *name, size_t len)
{
    (void)name;
    (void)len;
    errno = EFAULT;
    return -1;
}

int getpagesize(void)
{
    return 0x10000;
}

unsigned int sleep(unsigned int seconds)
{
    uint64_t usec = (uint64_t)seconds * 1000000ULL;
    if (usec == 0)
        usec = 1;
    return (unsigned int)sceKernelDelayThread((SceUInt)usec);
}

int usleep(useconds_t usec)
{
    uint64_t delay = (uint64_t)usec;
    if (delay == 0)
        delay = 1;
    return sceKernelDelayThread((SceUInt)delay);
}

long random(void)
{
    SceSfmt19937Context ctx;
    SceUInt64 now = sceKernelGetProcessTimeWide();

    sceSfmt19937InitGenRand(&ctx, (SceUInt32)((now >> 32) ^ now));
    srand((unsigned int)sceKernelGetProcessTimeWide());
    return (long)sceSfmt19937GenRand32(&ctx);
}

pid_t getpid(void)
{
    return (pid_t)sceKernelGetProcessId();
}

int pipe(int pipefd[2])
{
    SceUID id = sceKernelCreateMsgPipe("psp2-compat-pipe", 0x40, 0x10c, 0x1000, NULL);
    if (id < 0)
        return -1;
    pipefd[0] = id;
    pipefd[1] = id;
    return 0;
}

int open(const char *pathname, int flags, ...)
{
    int sceFlags = flags;
    int acc = flags & O_ACCMODE;
    SceUID fd;

    if (acc == O_RDONLY)
        sceFlags = SCE_O_RDONLY;
    else if (acc == O_WRONLY)
        sceFlags = SCE_O_WRONLY;
    else if (acc == O_RDWR)
        sceFlags = SCE_O_RDWR;

    if (flags & O_APPEND)
        sceFlags |= SCE_O_APPEND;
    if (flags & O_CREAT)
        sceFlags |= SCE_O_CREAT;
    if (flags & O_TRUNC)
        sceFlags |= SCE_O_TRUNC;
    if (flags & O_EXCL)
        sceFlags |= SCE_O_EXCL;

    fd = sceIoOpen(pathname, sceFlags, 0600);
    return fd >= 0 ? (int)fd : -1;
}

char *dirname(char *path)
{
    const char *endp;
    size_t len;

    if (path == NULL || *path == '\0') {
        s_dirnameBuf[0] = '.';
        s_dirnameBuf[1] = '\0';
        return s_dirnameBuf;
    }

    endp = path + strlen(path) - 1;
    while (endp > path && *endp == '/')
        --endp;

    while (endp > path && *endp != '/')
        --endp;

    if (endp == path) {
        s_dirnameBuf[0] = (*endp == '/') ? '/' : '.';
        s_dirnameBuf[1] = '\0';
        return s_dirnameBuf;
    }

    do {
        --endp;
    } while (endp > path && *endp == '/');

    len = (size_t)(endp - path + 1);
    if (len >= sizeof(s_dirnameBuf))
        return NULL;

    memcpy(s_dirnameBuf, path, len);
    s_dirnameBuf[len] = '\0';
    return s_dirnameBuf;
}

int sched_yield(void)
{
    return sceKernelDelayThread(1000);
}

char *getenv(const char *name)
{
    int i;
    for (i = 0; i < 128; ++i) {
        if (strcmp(name, s_envTable[i].key) == 0)
            return s_envTable[i].value;
    }
    return NULL;
}

int setenv(const char *name, const char *value, int overwrite)
{
    int i;

    if (!name || strlen(name) > 64 || !value || strlen(value) > 128)
        return -1;

    for (i = 0; i < 128; ++i) {
        if (strcmp(name, s_envTable[i].key) == 0 && overwrite != 0) {
            strncpy(s_envTable[i].value, value, 127);
            s_envTable[i].value[127] = '\0';
            return 0;
        }
        if (s_envTable[i].key[0] == '\0') {
            strncpy(s_envTable[i].key, name, 63);
            s_envTable[i].key[63] = '\0';
            strncpy(s_envTable[i].value, value, 127);
            s_envTable[i].value[127] = '\0';
            return 0;
        }
    }
    return -1;
}

struct tm *gmtime_r(const time_t *timep, struct tm *result)
{
    *result = *gmtime(timep);
    return result;
}

struct tm *localtime_r(const time_t *timep, struct tm *result)
{
    *result = *localtime(timep);
    return result;
}

int stat(const char *path, struct stat *buf)
{
    SceIoStat st;

    if (sceIoGetstat(path, &st) != 0)
        return -1;
    buf->st_size = st.st_size;
    sceRtcGetTime_t(&st.st_mtime, &buf->st_mtime);
    return 0;
}

int fstat(int fd, struct stat *buf)
{
    SceIoStat st;

    if (sceIoGetstatByFd(fd, &st) != 0)
        return -1;
    buf->st_size = st.st_size;
    sceRtcGetTime_t(&st.st_mtime, &buf->st_mtime);
    return 0;
}

int mkdir(const char *path, mode_t mode)
{
    (void)mode;
    return sceIoMkdir(path, 0700) == 0 ? 0 : -1;
}

int gettimeofday(struct timeval *tv, void *tz)
{
    SceDateTime epoch;
    SceRtcTick nowTick;
    SceRtcTick epochTick;
    uint64_t diff;
    uint64_t sec;

    (void)tz;
    epoch.year = 1970;
    epoch.month = 1;
    epoch.day = 1;
    epoch.hour = 0;
    epoch.minute = 0;
    epoch.second = 0;
    epoch.microsecond = 0;

    if (sceRtcGetCurrentTick(&nowTick) != 0)
        return -1;
    if (sceRtcGetTick(&epoch, &epochTick) != 0)
        return -1;
    if (nowTick.tick < epochTick.tick)
        return -1;

    diff = nowTick.tick - epochTick.tick;
    sec = diff / 1000000ULL;
    tv->tv_sec = (time_t)sec;
    tv->tv_usec = (suseconds_t)(diff - sec * 1000000ULL);
    return 0;
}

int psp2_grow_memory(int size)
{
    if (sceKernelIsGameBudget())
        return -1;
    return sceAppMgrGrowMemory((unsigned int)(size + 0x1FFFFF) & 0xFFE00000u, 1);
}
