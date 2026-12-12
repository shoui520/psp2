/*
 * A BECore object owning one of the OS layer's mutexes and the condition variables made on it.
 * Every method is inline: the player's components lock and unlock it in place.
 *
 * The class and member names are ours: Sony's binary carries none.
 */
#ifndef BE_MUTEX_H
#define BE_MUTEX_H

#include <scetypes.h>
#include "be_object.h"
#include "be_mem.h"
#include "be_os.h"

class BeMutex : public BeNamedObject {
public:
	BeMutex()
	{
		m_mutex = -1;
		m_conds = 0;
		m_condCount = 0;
		m_created = false;
		m_locked = false;
		g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
	}

	virtual ~BeMutex()
	{
		Delete();
	}

	/* Creates the mutex; 0, or negative when it exists already or the OS has none left. */
	int Create()
	{
		if (m_created)
			return -1;
		m_mutex = beOsMutexCreate();
		if (m_mutex < 0) {
			m_mutex = -1;
			return -1;
		}
		m_condCount = 0;
		m_created = true;
		m_locked = false;
		return 0;
	}

	/* Creates the mutex and count condition variables on it; 0, or negative when any fails. */
	int Create(SceUInt32 count)
	{
		SceUInt32 index;
		SceUInt32 made;

		if (m_created)
			return -1;
		m_mutex = beOsMutexCreate();
		if (m_mutex < 0) {
			m_mutex = -1;
			return -1;
		}
		if (m_conds != 0) {
			beFree(m_conds);
			m_conds = 0;
		}
		m_conds = (int *)beMalloc(count * sizeof(int));
		if (m_conds == 0) {
			beOsMutexDelete(m_mutex);
			m_mutex = -1;
			return -1;
		}
		for (made = 0; made < count; made++) {
			m_conds[made] = beOsCondCreate(m_mutex);
			if (m_conds[made] < 0) {
				for (index = 0; index < made; index++)
					beOsCondDelete(m_conds[index]);
				beOsMutexDelete(m_mutex);
				m_mutex = -1;
				if (m_conds != 0) {
					beFree(m_conds);
					m_conds = 0;
				}
				return -1;
			}
		}
		m_created = true;
		m_locked = false;
		m_condCount = count;
		return 0;
	}

	/*
	 * Waits on condition variable index, which the caller holds the mutex for; the OS layer's
	 * result, or -1 without that condition variable.
	 */
	int Wait(SceUInt32 index, unsigned int timeoutMs)
	{
		if (m_condCount > index)
			return beOsCondTimedWait(m_conds[index], m_mutex, timeoutMs);
		return -1;
	}

	void Signal(SceUInt32 index)
	{
		if (m_condCount > index)
			beOsCondSignal(m_conds[index]);
	}

	/* Deletes the condition variables and the mutex. */
	void Delete()
	{
		SceUInt32 index;

		if (!m_created)
			return;
		for (index = 0; index < m_condCount; index++)
			beOsCondDelete(m_conds[index]);
		if (m_conds != 0) {
			beFree(m_conds);
			m_conds = 0;
		}
		m_condCount = 0;
		beOsMutexDelete(m_mutex);
		m_created = false;
		m_mutex = -1;
	}

	void Lock()
	{
		if (beOsMutexTimedLock(m_mutex, 0) == 0)
			m_locked = true;
	}

	void Unlock()
	{
		beOsMutexUnlock(m_mutex);
		if (m_locked)
			m_locked = false;
	}

	int m_mutex;
	int *m_conds;
	SceUInt32 m_condCount;
	bool m_created;
	bool m_locked;
};

#endif
