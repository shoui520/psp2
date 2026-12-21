/*
 * musiccore_evflag.h: event flag synchronization wrapper for musiccore_plugin
 * (3.650.011-CEX: 0x811F360C..0x811F3743).
 */
#ifndef MUSICCORE_EVFLAG_H
#define MUSICCORE_EVFLAG_H

#include <scetypes.h>

class MusicCoreSema;

class MusicCoreEventFlag {
public:
	explicit MusicCoreEventFlag(const char *name);
	virtual ~MusicCoreEventFlag();

	int WaitWithLock(MusicCoreSema *lock, unsigned int pattern, SceUInt *timeout);
	int Set(unsigned int pattern);
	bool IsValid() const { return m_evid >= 0; }

private:
	SceUID m_evid;	/* +0x04 */
};

#endif /* MUSICCORE_EVFLAG_H */
