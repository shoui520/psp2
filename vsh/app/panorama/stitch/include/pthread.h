#ifndef STITCH_PTHREAD_COMPAT_H
#define STITCH_PTHREAD_COMPAT_H

#include <stdint.h>

typedef int pthread_mutex_t;
typedef int pthread_spinlock_t;
typedef int pthread_key_t;

static inline int pthread_mutex_init(pthread_mutex_t *m, const void *attr) { (void)attr; if (m) *m = 0; return 0; }
static inline int pthread_mutex_destroy(pthread_mutex_t *m) { (void)m; return 0; }
static inline int pthread_mutex_lock(pthread_mutex_t *m) { (void)m; return 0; }
static inline int pthread_mutex_trylock(pthread_mutex_t *m) { (void)m; return 0; }
static inline int pthread_mutex_unlock(pthread_mutex_t *m) { (void)m; return 0; }

static inline int pthread_spin_init(pthread_spinlock_t *s, int pshared) { (void)pshared; if (s) *s = 0; return 0; }
static inline int pthread_spin_destroy(pthread_spinlock_t *s) { (void)s; return 0; }
static inline int pthread_spin_lock(pthread_spinlock_t *s) { (void)s; return 0; }
static inline int pthread_spin_trylock(pthread_spinlock_t *s) { (void)s; return 0; }
static inline int pthread_spin_unlock(pthread_spinlock_t *s) { (void)s; return 0; }

static inline int pthread_key_create(pthread_key_t *key, void (*dtor)(void *)) { (void)dtor; if (key) *key = 0; return 0; }
static inline void *pthread_getspecific(pthread_key_t key) { (void)key; return (void *)0; }
static inline int pthread_setspecific(pthread_key_t key, const void *val) { (void)key; (void)val; return 0; }

#endif /* STITCH_PTHREAD_COMPAT_H */
