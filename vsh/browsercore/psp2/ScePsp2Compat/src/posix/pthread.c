#include <errno.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <kernel/processmgr.h>
#include <kernel/threadmgr.h>
#include <rtc.h>

#define PTHREAD_MAX_KEYS    64
#define PTHREAD_TLS_KEY     0x42
#define PTHREAD_DEFAULT_PRI 0x10000100
#define PTHREAD_DEFAULT_STK 0x10000

extern int psp2_grow_memory(int size);

typedef struct {
    int inUse;
    void (*destructor)(void *);
} PthreadKeySlot;

typedef struct {
    void *(*startRoutine)(void *);
    void *arg;
} PthreadStartParam;

static SceKernelLwMutexWork s_keyMutex;
static SceKernelLwMutexWork s_onceMutex;
static PthreadKeySlot s_keys[PTHREAD_MAX_KEYS];

static int pthreadThreadEntry(SceSize args, void *argp)
{
    PthreadStartParam *param = (PthreadStartParam *)argp;
    void **tlsSlot;
    void **values;

    (void)args;
    tlsSlot = (void **)sceKernelGetTLSAddr(PTHREAD_TLS_KEY);
    *tlsSlot = NULL;

    param->startRoutine(param->arg);

    tlsSlot = (void **)sceKernelGetTLSAddr(PTHREAD_TLS_KEY);
    values = (void **)*tlsSlot;
    if (values != NULL) {
        int i;
        for (i = 0; i < PTHREAD_MAX_KEYS; ++i) {
            if (s_keys[i].inUse && s_keys[i].destructor && values[i] != NULL) {
                s_keys[i].destructor(values[i]);
            }
        }
        free(values);
    }

    sceKernelExitDeleteThread(0);
    return 0;
}

int ScePsp2Compat_0A76A379(void)
{
    if (sceKernelCreateLwMutex(&s_keyMutex, "SceWebKitPosixPthread", 0x2002u, 0, NULL) < 0)
        return EINVAL;
    if (sceKernelCreateLwMutex(&s_onceMutex, "SceWebKitPosixPthread", 0x2002u, 0, NULL) < 0)
        return EINVAL;
    return 0;
}

int pthread_key_create(pthread_key_t *key, void (*destructor)(void *))
{
    int i;

    sceKernelLockLwMutex(&s_keyMutex, 1, NULL);
    for (i = 0; i < PTHREAD_MAX_KEYS; ++i) {
        if (!s_keys[i].inUse) {
            s_keys[i].inUse = 1;
            s_keys[i].destructor = destructor;
            sceKernelUnlockLwMutex(&s_keyMutex, 1);
            *key = (pthread_key_t)i;
            return 0;
        }
    }
    sceKernelUnlockLwMutex(&s_keyMutex, 1);
    return EAGAIN;
}

int pthread_key_delete(pthread_key_t key)
{
    if (key >= PTHREAD_MAX_KEYS)
        return EINVAL;

    sceKernelLockLwMutex(&s_keyMutex, 1, NULL);
    if (!s_keys[key].inUse) {
        sceKernelUnlockLwMutex(&s_keyMutex, 1);
        return ENOENT;
    }
    s_keys[key].inUse = 0;
    sceKernelUnlockLwMutex(&s_keyMutex, 1);
    return 0;
}

void *pthread_getspecific(pthread_key_t key)
{
    void **values;

    if (key >= PTHREAD_MAX_KEYS)
        return NULL;

    void ***tlsSlot = (void ***)sceKernelGetTLSAddr(PTHREAD_TLS_KEY);
    values = *tlsSlot;
    if (!values)
        return NULL;
    return values[key];
}

int pthread_setspecific(pthread_key_t key, const void *value)
{
    void ***tlsSlot;
    void **values;

    if (key >= PTHREAD_MAX_KEYS)
        return EINVAL;

    tlsSlot = (void ***)sceKernelGetTLSAddr(PTHREAD_TLS_KEY);
    values = *tlsSlot;
    if (!values) {
        values = (void **)malloc(PTHREAD_MAX_KEYS * sizeof(void *));
        *tlsSlot = values;
        if (!values)
            return ENOMEM;
        memset(values, 0, PTHREAD_MAX_KEYS * sizeof(void *));
        values = *tlsSlot;
    }
    values[key] = (void *)value;
    return 0;
}

int pthread_getstack_np(void **stackAddr, size_t *stackSize)
{
    SceKernelThreadInfo info;
    int ret;

    info.size = sizeof(info);
    ret = sceKernelGetThreadInfo(0, &info);
    if (ret >= 0) {
        *stackAddr = info.pStack;
        *stackSize = (size_t)info.stackSize;
        ret = 0;
    }
    return ret;
}

int pthread_create(pthread_t *thread, const pthread_attr_t *attr,
                   void *(*start_routine)(void *), void *arg)
{
    int priority = PTHREAD_DEFAULT_PRI;
    SceSize stackSize = PTHREAD_DEFAULT_STK;
    const char *name = "SceWebKitPosixPthread";
    char nameBuf[32];
    int origPriority;
    SceUID thid;
    PthreadStartParam param;

    if (attr != NULL) {
        pthread_attr_t *mutAttr = (pthread_attr_t *)attr;
        if (strcmp(mutAttr->name, "WebThread") == 0)
            mutAttr->stacksize = 0x100000;
        if (strncmp(mutAttr->name, "Sce", 3) != 0) {
            snprintf(nameBuf, sizeof(nameBuf), "SceWebKit:%s", mutAttr->name);
            name = nameBuf;
        } else {
            name = mutAttr->name;
        }
        priority = mutAttr->priority;
        stackSize = mutAttr->stacksize;
    }

    origPriority = priority;
    if (priority - PTHREAD_DEFAULT_PRI < -31 || priority - PTHREAD_DEFAULT_PRI > 32)
        abort();

    thid = -1;
    if (!sceKernelIsGameBudget()) {
        int mapped = priority - 0x10000024;
        if (mapped < 192)
            mapped = 192;
        else if (mapped > 251)
            mapped = 251;

        thid = sceKernelCreateThread(name, pthreadThreadEntry, mapped, stackSize, 0, 0x70000, NULL);
        if (thid == (SceUID)0x80024302) {
            psp2_grow_memory(0x200000);
            thid = sceKernelCreateThread(name, pthreadThreadEntry, mapped, stackSize, 0, 0x70000, NULL);
        }
    }

    if (thid < 0)
        thid = sceKernelCreateThread(name, pthreadThreadEntry, origPriority, stackSize, 0, 0, NULL);

    if (thid < 0)
        abort();

    *thread = thid;
    param.startRoutine = start_routine;
    param.arg = arg;
    sceKernelStartThread(thid, sizeof(param), &param);
    return 0;
}

int pthread_join(pthread_t thread, void **retval)
{
    return sceKernelWaitThreadEnd(thread, (int *)retval, NULL);
}

int pthread_detach(pthread_t thread)
{
    (void)thread;
    return 0;
}

int pthread_equal(pthread_t threadA, pthread_t threadB)
{
    return threadA == threadB ? 1 : 0;
}

void pthread_exit(void *retval)
{
    sceKernelExitDeleteThread((int)(intptr_t)retval);
}

pthread_t pthread_self(void)
{
    return sceKernelGetThreadId();
}

int pthread_attr_init(pthread_attr_t *attr)
{
    attr->priority = PTHREAD_DEFAULT_PRI;
    attr->stacksize = PTHREAD_DEFAULT_STK;
    attr->name = "SceWebKitPosixPthread";
    return 0;
}

int pthread_attr_destroy(pthread_attr_t *attr)
{
    (void)attr;
    return 0;
}

int pthread_attr_getstack(const pthread_attr_t *attr, void **stackaddr, size_t *stacksize)
{
    (void)attr;
    (void)stackaddr;
    (void)stacksize;
    return -1;
}

int pthread_attr_setname_sce(pthread_attr_t *attr, const char *name)
{
    attr->name = name;
    return 0;
}

int pthread_mutex_init(pthread_mutex_t *mutex, const pthread_mutexattr_t *attr)
{
    (void)attr;
    return sceKernelCreateLwMutex(mutex, "SceWebKitPosixPthread", 0x2000u, 0, NULL);
}

int pthread_mutex_lock(pthread_mutex_t *mutex)
{
    return sceKernelLockLwMutex(mutex, 1, NULL) >= 0 ? 0 : -1;
}

int pthread_mutex_trylock(pthread_mutex_t *mutex)
{
    return sceKernelTryLockLwMutex(mutex, 1) >= 0 ? 0 : EBUSY;
}

int pthread_mutex_unlock(pthread_mutex_t *mutex)
{
    sceKernelUnlockLwMutex(mutex, 1);
    return 0;
}

int pthread_mutex_destroy(pthread_mutex_t *mutex)
{
    sceKernelDeleteLwMutex(mutex);
    return 0;
}

int pthread_mutexattr_init(pthread_mutexattr_t *attr)
{
    (void)attr;
    return 0;
}

int pthread_mutexattr_settype(pthread_mutexattr_t *attr, int type)
{
    (void)attr;
    (void)type;
    return 0;
}

int pthread_mutexattr_destroy(pthread_mutexattr_t *attr)
{
    (void)attr;
    return 0;
}

int pthread_cond_broadcast(pthread_cond_t *cond)
{
    return sceKernelSignalLwCondAll(cond);
}

int pthread_cond_destroy(pthread_cond_t *cond)
{
    return sceKernelDeleteLwCond(cond);
}

int pthread_cond_init_sce(pthread_cond_t *cond, pthread_mutex_t *mutex,
                          const pthread_condattr_t *attr)
{
    (void)attr;
    return sceKernelCreateLwCond(cond, "SceWebKitPosixPthread", 0, mutex, NULL);
}

int pthread_cond_signal(pthread_cond_t *cond)
{
    return sceKernelSignalLwCond(cond);
}

int pthread_cond_timedwait(pthread_cond_t *cond, pthread_mutex_t *mutex,
                           const struct timespec *abstime)
{
    SceDateTime epoch;
    SceRtcTick nowTick;
    SceRtcTick epochTick;
    uint64_t targetUsec;
    uint64_t nowUsec;
    unsigned int timeout;

    (void)mutex;
    epoch.year = 1970;
    epoch.month = 1;
    epoch.day = 1;
    epoch.hour = 0;
    epoch.minute = 0;
    epoch.second = 0;
    epoch.microsecond = 0;

    sceRtcGetCurrentTick(&nowTick);
    sceRtcGetTick(&epoch, &epochTick);

    targetUsec = (uint64_t)(unsigned int)abstime->tv_sec * 1000000ULL +
                 (uint64_t)(int64_t)(abstime->tv_nsec / 1000);
    nowUsec = nowTick.tick - epochTick.tick;

    timeout = 0;
    if (targetUsec > nowUsec)
        timeout = (unsigned int)(targetUsec - nowUsec);

    return sceKernelWaitLwCond(cond, &timeout);
}

int pthread_cond_timedwait_relative_sce(pthread_cond_t *cond, pthread_mutex_t *mutex,
                                        unsigned int timeoutUsec)
{
    unsigned int timeout = timeoutUsec;
    (void)mutex;
    return sceKernelWaitLwCond(cond, &timeout);
}

int pthread_cond_wait(pthread_cond_t *cond, pthread_mutex_t *mutex)
{
    (void)mutex;
    return sceKernelWaitLwCond(cond, NULL);
}

int pthread_rwlock_init(pthread_rwlock_t *rwlock, const pthread_rwlockattr_t *attr)
{
    SceUID id;
    (void)attr;
    rwlock->writeCount = 0;
    id = sceKernelCreateRWLock("SceWebKitPosixPthread", 0x2002u, NULL);
    rwlock->id = id > 0 ? id : -1;
    return 0;
}

int pthread_rwlock_destroy(pthread_rwlock_t *rwlock)
{
    return sceKernelDeleteRWLock(rwlock->id);
}

int pthread_rwlock_rdlock(pthread_rwlock_t *rwlock)
{
    return sceKernelLockReadRWLock(rwlock->id, NULL) == 0 ? 0 : EAGAIN;
}

int pthread_rwlock_tryrdlock(pthread_rwlock_t *rwlock)
{
    return sceKernelTryLockReadRWLock(rwlock->id) == 0 ? 0 : EBUSY;
}

int pthread_rwlock_wrlock(pthread_rwlock_t *rwlock)
{
    volatile unsigned int *cnt;
    unsigned int v;

    if (sceKernelLockWriteRWLock(rwlock->id, NULL) != 0)
        return EBUSY;

    cnt = (volatile unsigned int *)&rwlock->writeCount;
    do {
        v = __ldrex(cnt);
    } while (__strex(v + 1, cnt) != 0);
    return 0;
}

int pthread_rwlock_trywrlock(pthread_rwlock_t *rwlock)
{
    volatile unsigned int *cnt;
    unsigned int v;

    if (sceKernelTryLockWriteRWLock(rwlock->id) != 0)
        return EBUSY;

    cnt = (volatile unsigned int *)&rwlock->writeCount;
    do {
        v = __ldrex(cnt);
    } while (__strex(v + 1, cnt) != 0);
    return 0;
}

int pthread_rwlock_unlock(pthread_rwlock_t *rwlock)
{
    if (rwlock->writeCount > 0) {
        volatile unsigned int *cnt = (volatile unsigned int *)&rwlock->writeCount;
        unsigned int v;
        do {
            v = __ldrex(cnt);
        } while (__strex(v - 1, cnt) != 0);

        if (sceKernelUnlockWriteRWLock(rwlock->id) != 0) {
            do {
                v = __ldrex(cnt);
            } while (__strex(v + 1, cnt) != 0);
            return -1;
        }
        return 0;
    }

    return sceKernelUnlockReadRWLock(rwlock->id) == 0 ? 0 : -1;
}

int pthread_getattr_np(pthread_t thread, pthread_attr_t *attr)
{
    (void)thread;
    (void)attr;
    return -1;
}

int pthread_kill(pthread_t thread, int sig)
{
    (void)thread;
    (void)sig;
    return -1;
}

int pthread_once(pthread_once_t *once_control, void (*init_routine)(void))
{
    sceKernelLockLwMutex(&s_onceMutex, 1, NULL);
    if (*once_control == 0) {
        *once_control = 1;
        init_routine();
    }
    sceKernelUnlockLwMutex(&s_onceMutex, 1);
    return 0;
}
