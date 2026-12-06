/*
 * SceInvitationDlgImplPlugin (vs0:sys/external/libcdlg_invitation_impl.suprx):
 * PRX C++ static constructor / destructor hooks.
 */
#include <stddef.h>
#include <scetypes.h>

typedef void (*SceInitFunc)(void);

extern SceInitFunc __start__Zinit_array[] __attribute__((weak));
extern SceInitFunc __stop__Zinit_array[] __attribute__((weak));
extern void __cxa_finalize(void *dso);

void *__dso_handle;

void siImplCrtInit(void)
{
	SceInitFunc *fn;

	__dso_handle = &__dso_handle;
	for (fn = __start__Zinit_array; fn < __stop__Zinit_array; ++fn) {
		if (*fn != NULL)
			(*fn)();
	}
}

void siImplCrtFini(void)
{
	__cxa_finalize(&__dso_handle);
}
