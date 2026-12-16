#ifndef MANX_MUTEX_H
#define MANX_MUTEX_H

#include <pthread.h>

namespace Manx {

class Mutex {
public:
	Mutex();
	virtual ~Mutex();

	void lock();
	bool tryLock();
	void unlock();

private:
	pthread_mutex_t m_mutex;
};

} // namespace Manx

#endif /* MANX_MUTEX_H */
