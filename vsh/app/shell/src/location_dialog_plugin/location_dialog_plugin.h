/*
 * SceLocationPlugin (vs0:vsh/shell/location_dialog_plugin.suprx): internal controller and
 * shared plugin interface definitions.
 */
#ifndef VSH_APP_SHELL_LOCATION_DIALOG_PLUGIN_H
#define VSH_APP_SHELL_LOCATION_DIALOG_PLUGIN_H

#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <liblocation.h>
#include <plugin.h>

struct LocationDialogEntry;

typedef void (*LocationDialogDoneFn)(int result, LocationDialogEntry *entry);
typedef void (*LocationDialogNotifyFn)(int appId, int handle, int dialogType, int result,
				       int canceled);

struct LocationDialogEntry {
	int paused;
	int dialogType;
	bool abortFlag;
	bool shownPrompt;
	bool skipInitialPrompt;
	int step;
	SceLocationDialogStatus status;
	SceLocationDialogResult result;
	int appId;
	SceLocationHandle handle;
	SceUInt32 arg;
	SceUInt32 dataArg;
	wchar_t data[0x400];
	LocationDialogNotifyFn notifyFn;
	int globalPerm;
	int appPerm;
	SceLocationPermissionInfo permInfo;
};

typedef char LocationDialogEntrySizeCheck[sizeof(LocationDialogEntry) == 0x848 ? 1 : -1];

struct LocationDialogPluginInterface {
	int (*Open)(LocationDialogDoneFn doneCb, LocationDialogEntry *entry);
	int (*Dismiss)(void);
	int (*ShowDialog)(LocationDialogDoneFn doneCb, LocationDialogEntry *entry);
	int (*Show)(LocationDialogDoneFn doneCb, LocationDialogEntry *entry);
	int (*GetResult)(void);
	int (*GetStatus)(void);
	int (*Abort)(void);
	int (*Cancel)(void);
	int (*Suspend)(void);
	int (*Close)(void);
};

class LocationDialogController {
public:
	LocationDialogController();
	~LocationDialogController();

	void SetPlugin(paf::Plugin *plugin);
	int Start(paf::Plugin *plugin);
	void Stop(paf::Plugin *plugin);
	void Exit(paf::Plugin *plugin);

	static int Open(LocationDialogDoneFn doneCb, LocationDialogEntry *entry);
	static int Show(LocationDialogDoneFn doneCb, LocationDialogEntry *entry);
	static int GetResult();
	static int GetStatus();
	static int Abort();
	static int Cancel();
	static int Suspend();
	static int Close();
};

#endif
