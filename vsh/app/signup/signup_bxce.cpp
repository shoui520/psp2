/*
 * signup_bxce.cpp: bXCe XML allocator registration and module lifecycle
 * (0x810314f8..0x81031576, 0x8105d1c0..0x8105d294).
 */
#include <stddef.h>
#include <stdint.h>
#include <kernel/sysmodule.h>
#include <std/stdlib.h>
#include "bxce_internal.h"

class SignupBxceAllocator : public bXCe::MemAllocator {
public:
	SignupBxceAllocator() {}

	virtual void *allocate(size_t size, void *userData)
	{
		(void)userData;
		return sce_paf_malloc(size);
	}

	virtual void deallocate(void *ptr, void *userData)
	{
		(void)userData;
		sce_paf_free(ptr);
	}
};

static bXCe::MemAllocator *s_bxceAllocator = NULL;

void SignupBxceInit()
{
	if (sceSysmoduleLoadModuleInternal(SCE_SYSMODULE_INTERNAL_BXCE) >= 0) {
		s_bxceAllocator = new SignupBxceAllocator();
		ScebXCe_EB4E6C8D(s_bxceAllocator, NULL);
	}
}

void SignupBxceTerm()
{
	if (s_bxceAllocator != NULL) {
		ScebXCe_EB4E6C8D(NULL, NULL);
		delete s_bxceAllocator;
		s_bxceAllocator = NULL;
		sceSysmoduleUnloadModuleInternal(SCE_SYSMODULE_INTERNAL_BXCE);
	}
}
