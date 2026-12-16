#include "wps_spi.h"
#include <kernel/error.h>
#include <kernel/threadmgr.h>

namespace WPS {
namespace SPI {

/* vtable 0x81080360 */
class PspEvent : public Event {
public:
	__attribute__((always_inline))
	PspEvent()
	{
		std::string name = makeKernelObjectName(this, "");
		_evid = sceKernelCreateEventFlag(name.c_str(), SCE_KERNEL_ATTR_MULTI, 0, NULL);
	}

	/* 0x8103995c / 0x81039984 */
	virtual ~PspEvent()
	{
		sceKernelDeleteEventFlag(_evid);
	}

	/* 0x810399c0 */
	virtual void signal()
	{
		sceKernelSetEventFlag(_evid, 1);
	}

	/* 0x810399b4 */
	virtual void clear()
	{
		sceKernelClearEventFlag(_evid, 0);
	}

	/* 0x810399cc */
	virtual int wait(unsigned long timeoutMs)
	{
		SceUInt32 outBits = 0;
		SceUInt timeout = (SceUInt)(timeoutMs * 1000);
		int ret = sceKernelWaitEventFlagCB(_evid, 1, SCE_KERNEL_EVF_WAITMODE_OR, &outBits, &timeout);
		if (ret == (int)SCE_KERNEL_ERROR_WAIT_TIMEOUT)
			return 1;
		if (ret >= 0)
			return 0;
		return ret;
	}

private:
	SceUID _evid;
};

/* 0x8100f718 */
Event *Event::newInstance()
{
	return new PspEvent();
}

} /* namespace SPI */
} /* namespace WPS */
