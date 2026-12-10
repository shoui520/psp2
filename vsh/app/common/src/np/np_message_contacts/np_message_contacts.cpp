/*
 * SceNpMessageContactsPlugin (vs0:sys/external/np_message_contacts.suprx): module entry
 * points (0x81000000..0x8100007a). The rest of the module is the contacts_list_plugin
 * (fl_dlg) that the friend list dialog links as well; the invitation and NP message
 * dialogs load it through this module's exports.
 */
#include <stddef.h>
#include <scetypes.h>
#include <libkernel/libkernel.h>
#include <sysmodule/sysmodule.h>
#include <plugin.h>

extern "C" {
void *__dso_handle;
int __cxa_finalize(void *dso);
extern void (*__start__Zpreinit_array[])(void);
extern void (*__stop__Zpreinit_array[])(void);
extern void (*__start__Zinit_array[])(void);
extern void (*__stop__Zinit_array[])(void);
}

const char paf::s_empty_name[] = "";

/* 0x81000014 */
static __attribute__((noinline)) void runInitArray(void)
{
	void (**init)(void);

	__dso_handle = &__dso_handle;
	for (init = __start__Zpreinit_array; init < __stop__Zpreinit_array; ++init) {
		if (*init != NULL)
			(*init)();
	}
	for (init = __start__Zinit_array; init < __stop__Zinit_array; ++init) {
		if (*init != NULL)
			(*init)();
	}
}

/* 0x8100006a */
static __attribute__((noinline)) void runFini(void)
{
	__cxa_finalize(&__dso_handle);
}

/* 0x81000000 */
extern "C" int module_start(SceSize arglen, const void *argp)
{
	(void)arglen;
	(void)argp;
	runInitArray();
	return SCE_KERNEL_START_SUCCESS;
}

/* 0x8100000a */
extern "C" int module_stop(SceSize arglen, const void *argp)
{
	(void)arglen;
	(void)argp;
	runFini();
	return SCE_KERNEL_STOP_SUCCESS;
}

/*
 * 0x81049090, 0x810490a4: the sysmodule calls with a status pointer, out of line. Nothing
 * in the module calls them; Sony's link keeps them (CMakeLists.txt keeps ours with
 * --undefined).
 */
int loadSysmoduleInternalWithArg(SceUInt32 id, SceSize args, void *argp, SceUInt32 flags,
				 int *status)
{
	SysmoduleUserOpt opt;
	opt.flags = flags;
	opt.status = status;
	return sceSysmoduleLoadModuleInternalWithArg(id, args, argp, &opt);
}

int unloadSysmoduleInternalWithArg(SceUInt32 id, SceSize args, void *argp, SceUInt32 flags,
				   int *status)
{
	SysmoduleUserOpt opt;
	opt.flags = flags;
	opt.status = status;
	return sceSysmoduleUnloadModuleInternalWithArg(id, args, argp, &opt);
}

namespace fl_dlg {

/*
 * 0x8100007c: the contacts_list_plugin's set_param_func, exported beside its init, start,
 * stop and exit functions; the plugin keeps the caller's InitParam2 as it is.
 */
void ContactsListPluginSetParam(paf::Plugin::InitParam2 *param)
{
	(void)param;
}

} /* namespace fl_dlg */
