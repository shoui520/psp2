/*
 * NGP/kermit/src/lib/crt0/cxx_runtime.cpp
 *
 * Minimal freestanding C++ ABI pure-virtual trap.
 * (operator new/delete are imported directly from SceLibc via scetables.S.)
 */

#include "kermit_types.h"

extern "C" void __cxa_pure_virtual(void)
{
	abort();
}
