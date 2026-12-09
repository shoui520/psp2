/*
 * SceGameCardInstallerPlugin: a param.sfo of the card read whole and looked up.
 */
#ifndef GAMECARD_INSTALLER_SFO_H
#define GAMECARD_INSTALLER_SFO_H

#include <scetypes.h>
#include "gamecard_installer_plugin.h"

struct SfoHandle;

/* the param.sfo library of the shell (sfo.cpp) */
int sfoOpen(const void *sfo, SceSize size, SfoHandle **handle);
int sfoClose(SfoHandle *handle);
int sfoFindParam(SfoHandle *handle, const char *key, void **param);
int sfoGetParamInfo(SfoHandle *handle, void *param, const char **key, SceSize *length,
		    SceSize *maxLength);
int sfoGetParamValue(SfoHandle *handle, void *param, const void **value);

struct GameCardSfoFile {
	char *buffer;		/* +0x00: what the file was read into */
	char *data;		/* +0x04: the same while the file is open */
	SceUInt64 size;		/* +0x08 */
	SfoHandle *handle;	/* +0x10 */
};

/* the file read and opened; a signed one verified first when verify is set (0x81007892) */
int gameCardSfoOpen(const char *path, GameCardSfoFile *sfo, bool verify);
/* a parameter's value and lengths (0x81007972); with the room there is for it (0x810079E8) */
int gameCardSfoGetParam(GameCardSfoFile *sfo, const char *key, const void **value, SceSize *len,
			SceSize *maxLen);
int gameCardSfoGetParamSized(GameCardSfoFile *sfo, const char *key, const void **value,
			     SceSize *len, SceSize *maxLen, SceSize size);
int gameCardSfoClose(GameCardSfoFile *sfo);

/* the keys of the texts in the system language */
const char *gameCardSfoTitleKey(SceInt32 language);
const char *gameCardSfoAcTitleKey(SceInt32 language);
const char *gameCardSfoAcGuideNoAppKey(SceInt32 language);
const char *gameCardSfoAcGuideFinishKey(SceInt32 language);

#endif
