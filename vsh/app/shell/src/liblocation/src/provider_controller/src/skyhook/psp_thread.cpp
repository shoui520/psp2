#include "wps_spi.h"
#include <kernel/threadmgr.h>

namespace WPS {
namespace SPI {

/* 0x8102410c */
unsigned long currentThreadId()
{
	return (unsigned long)sceKernelGetThreadId();
}

} /* namespace SPI */
} /* namespace WPS */
