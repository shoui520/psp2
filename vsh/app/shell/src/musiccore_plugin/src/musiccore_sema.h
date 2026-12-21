/*
 * musiccore_sema.h: binary semaphore lock wrapper for musiccore_plugin
 * (3.650.011-CEX: 0x811F3AB8..0x811F3BA3).
 */
#ifndef MUSICCORE_SEMA_H
#define MUSICCORE_SEMA_H

#include <scetypes.h>

class MusicCoreSema {
public:
	explicit MusicCoreSema(const char *name);
	virtual ~MusicCoreSema();

	bool IsValid() const;
	int Lock();
	int Unlock();

private:
	volatile SceUID m_semaId;	/* +0x04 */
};

#endif /* MUSICCORE_SEMA_H */
