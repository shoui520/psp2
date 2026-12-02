#ifndef WP_OPENCV_COMPAT_PTHREAD_H
#define WP_OPENCV_COMPAT_PTHREAD_H

#include <kernel.h>

typedef SceKernelLwMutexWork pthread_mutex_t;
typedef int pthread_mutexattr_t;
typedef SceUID pthread_t;
typedef int pthread_attr_t;

#define PTHREAD_MUTEX_INITIALIZER {{0}}

static inline int pthread_mutex_init(pthread_mutex_t *mutex, const pthread_mutexattr_t *attr) {
	(void)attr;
	return sceKernelCreateLwMutex(mutex, "cv_mtx", SCE_KERNEL_LW_MUTEX_ATTR_TH_FIFO, 0, NULL);
}

static inline int pthread_mutex_destroy(pthread_mutex_t *mutex) {
	return sceKernelDeleteLwMutex(mutex);
}

static inline int pthread_mutex_lock(pthread_mutex_t *mutex) {
	return sceKernelLockLwMutex(mutex, 1, NULL);
}

static inline int pthread_mutex_trylock(pthread_mutex_t *mutex) {
	return sceKernelTryLockLwMutex(mutex, 1);
}

static inline int pthread_mutex_unlock(pthread_mutex_t *mutex) {
	return sceKernelUnlockLwMutex(mutex, 1);
}

static inline pthread_t pthread_self(void) {
	return sceKernelGetThreadId();
}

#endif
