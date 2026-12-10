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
		m_conds = 0;
		m_condCount = 0;
		m_mutex = -1;
		m_created = false;
		m_locked = false;
		g_beOsClib.memset(m_objectName, 0, sizeof(m_objectName));
	}

	virtual ~BeMutex()
	{
		Delete();
	}

	/* Creates the mutex; false when it exists already or the OS has none left. */
	bool Create()
	{
		if (m_created)
			return false;
		m_mutex = beOsMutexCreate();
		if (m_mutex < 0) {
			m_mutex = -1;
			return false;
		}
		m_condCount = 0;
		m_created = true;
		m_locked = false;
		return true;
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
