#include "CriticalSection.h"
#include "GaikaiCondition.h"
#include "GaikaiTimer.h"
#include "Thread.h"

#include <sys/time.h>
#include <pthread.h>
#include <stdint.h>
#include <string>

extern "C" {

int gettimeofday(struct timeval *tv, void *tz)
{
	(void)tz;
	static GaikaiStopwatch s_timer(GaikaiTimer::UNIT_MICROSECONDS);
	if (tv == NULL) {
		return -1;
	}
	int64_t usec = (int64_t)s_timer.elapsed();
	tv->tv_sec = (long)(usec / 1000000);
	tv->tv_usec = (long)(usec % 1000000);
	return 0;
}

int pthread_cond_init(pthread_cond_t *cond, const pthread_condattr_t *attr)
{
	CriticalSection *cs = *(CriticalSection *const *)attr;
	*cond = new GaikaiCondition(cs);
	return 0;
}

int pthread_cond_destroy(pthread_cond_t *cond)
{
	if (*cond != NULL) {
		delete (GaikaiCondition *)(*cond);
	}
	return 0;
}

int pthread_cond_wait(pthread_cond_t *cond, pthread_mutex_t *mtx)
{
	(void)mtx;
	((GaikaiCondition *)(*cond))->wait();
	return 0;
}

int pthread_cond_broadcast(pthread_cond_t *cond)
{
	((GaikaiCondition *)(*cond))->broadcast();
	return 0;
}

int pthread_mutex_init(pthread_mutex_t *mtx, const pthread_mutexattr_t *attr)
{
	(void)attr;
	*mtx = new CriticalSection();
	return 0;
}

int pthread_mutex_destroy(pthread_mutex_t *mtx)
{
	if (*mtx != NULL) {
		delete (CriticalSection *)(*mtx);
	}
	return 0;
}

int pthread_mutex_lock(pthread_mutex_t *mtx)
{
	((CriticalSection *)(*mtx))->lock();
	return 0;
}

int pthread_mutex_unlock(pthread_mutex_t *mtx)
{
	((CriticalSection *)(*mtx))->unlock();
	return 0;
}

int pthread_mutex_trylock(pthread_mutex_t *mtx)
{
	return ((CriticalSection *)(*mtx))->trylock();
}

int usrsctp_vita_create_thread(const char *name, pthread_t *thread, void *(*start_routine)(void *), void *arg)
{
	GaikaiThread *thr = new GaikaiThread(std::string(name), 0, 0, 0x8000);
	*thread = thr;
	thr->start(start_routine, arg);
	return 0;
}

int usrsctp_vita_join_thread(pthread_t *thread)
{
	GaikaiThread *thr = (GaikaiThread *)(*thread);
	if (thr != NULL) {
		thr->join();
		delete thr;
		*thread = NULL;
	}
	return 0;
}

uint32_t sctp_userspace_get_mtu_from_ifn(uint32_t if_index, int af)
{
	(void)if_index;
	(void)af;
	return 1454;
}

void recv_thread_init(void)
{
}

void recv_thread_destroy(void)
{
}

void *sctp_source_address_selection(void *inp, void *stcb, void *ro, void *net, int non_asoc_addr_ok, uint32_t vrf_id)
{
	(void)inp;
	(void)stcb;
	(void)ro;
	(void)net;
	(void)non_asoc_addr_ok;
	(void)vrf_id;
	return NULL;
}

} /* extern "C" */
