#include "wps_spi.h"
#include <kernel/threadmgr.h>

namespace WPS {
namespace SPI {

/* vtable 0x810811d4 */
class PspMutex : public Mutex {
public:
	__attribute__((always_inline))
	PspMutex()
	{
		std::string name = makeKernelObjectName(this, "");
		_mutexId = sceKernelCreateMutex(name.c_str(), 0x2002, 0, NULL);
	}

	/* 0x8103bcac / 0x8103bcd4 */
	virtual ~PspMutex()
	{
		sceKernelDeleteMutex(_mutexId);
	}

	/* 0x8103bd04 */
	virtual void lock()
	{
		sceKernelLockMutex(_mutexId, 1, NULL);
	}

	/* 0x8103bd14 */
	virtual void unlock()
	{
		sceKernelUnlockMutex(_mutexId, 1);
	}

private:
	SceUID _mutexId;
};

/* 0x8100f814 */
Mutex *Mutex::newInstance()
{
	return new PspMutex();
}

} /* namespace SPI */
} /* namespace WPS */
