/*
 * Keeps the system from suspending while something works. Names ours.
 */
#ifndef POWER_LOCK_H
#define POWER_LOCK_H

class PowerLock {
public:
	PowerLock(const char *name);
	~PowerLock();

	void Lock();
	void Unlock();

	const char *m_name;
};

/* locked for as long as it lives */
class PowerLockScope {
public:
	PowerLockScope(PowerLock &lock) : m_lock(lock)
	{
		m_lock.Lock();
	}

	~PowerLockScope()
	{
		m_lock.Unlock();
	}

	PowerLock &m_lock;
};

#endif
