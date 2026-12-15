#ifndef GAIKAI_USRSCTP_PTHREAD_H
#define GAIKAI_USRSCTP_PTHREAD_H

typedef void *pthread_mutex_t;
typedef void *pthread_cond_t;
typedef void *pthread_t;
typedef int   pthread_mutexattr_t;
typedef int   pthread_condattr_t;
typedef int   pthread_attr_t;

#define PTHREAD_MUTEX_RECURSIVE   1
#define PTHREAD_MUTEX_INITIALIZER ((pthread_mutex_t)0)
#define PTHREAD_COND_INITIALIZER  ((pthread_cond_t)0)

#ifdef __cplusplus
extern "C" {
#endif
int pthread_mutexattr_init(pthread_mutexattr_t *attr);
int pthread_mutexattr_settype(pthread_mutexattr_t *attr, int type);
int pthread_mutexattr_destroy(pthread_mutexattr_t *attr);
int pthread_mutex_init(pthread_mutex_t *mtx, const pthread_mutexattr_t *attr);
int pthread_mutex_destroy(pthread_mutex_t *mtx);
int pthread_mutex_lock(pthread_mutex_t *mtx);
int pthread_mutex_unlock(pthread_mutex_t *mtx);
int pthread_mutex_trylock(pthread_mutex_t *mtx);
int pthread_cond_init(pthread_cond_t *cond, const pthread_condattr_t *attr);
int pthread_cond_destroy(pthread_cond_t *cond);
int pthread_cond_wait(pthread_cond_t *cond, pthread_mutex_t *mtx);
int pthread_cond_signal(pthread_cond_t *cond);
int pthread_cond_broadcast(pthread_cond_t *cond);
int pthread_create(pthread_t *thread, const pthread_attr_t *attr, void *(*start_routine)(void *), void *arg);
int pthread_join(pthread_t thread, void **retval);
int usrsctp_vita_create_thread(const char *name, pthread_t *thread, void *(*start_routine)(void *), void *arg);
int usrsctp_vita_join_thread(pthread_t *thread);
#ifdef __cplusplus
}
#endif

#endif
