/*
 * initialsetup_main: what main and the first-boot plugin share with the rest of initial
 * setup (names ours where no record names them).
 */
#ifndef VSH_APP_INITIALSETUP_INITIALSETUP_MAIN_INITIALSETUP_MAIN_H
#define VSH_APP_INITIALSETUP_INITIALSETUP_MAIN_INITIALSETUP_MAIN_H

#include <stdint.h>
#include <appmgr.h>
#include <framework.h>
#include <plugin.h>

/* firstboot_plugin's callbacks (Plugin::InitParam) */
void firstboot_plugin_set_param(paf::Plugin::InitParam2 *param);
void firstboot_plugin_init(paf::Plugin *plugin);
void firstboot_plugin_start(paf::Plugin *plugin);
void firstboot_plugin_stop(paf::Plugin *plugin);
void firstboot_plugin_exit(paf::Plugin *plugin);

/*
 * The interface initialsetup_plugin registers as its interface 1 (Plugin::SetInterface):
 * the entry points of its controller.
 */
struct InitialSetupPluginInterface {
	void (*setCallback)(void (*callback)(void *), void *userdata);
	int32_t (*clearInitializeBit)(void);
	void (*setBackEnabled)(bool enabled);
	void (*setSkipEnabled)(bool enabled);
	void (*pause)(void);
	void (*resume)(void);
	void (*notifyEvent)(const int32_t *event);
};

/* the effects' renderer factory and draw hooks, given to the framework's environment */
void initialSetupRegisterRendererFactory(paf::Framework *framework);
void initialSetupRegisterDrawHook(paf::Framework *framework);

#endif
