/*
 * dbsetup.h: SceDbSetup interface (content database setup & schema check).
 */
#ifndef VSH_APP_COMMON_DBSETUP_H
#define VSH_APP_COMMON_DBSETUP_H

#include <scetypes.h>

struct DbSetupParam {
	int id;
	const char *path;
	const char *initialPath;
	int copyFlags;
	int dirMode;
	int alignPad;
	SceUInt64 optionalParam;
	int optionalFlags;
	int tailPad;
	SceUInt64 option;
};

struct DbSetupResult {
	SceUInt64 status;
	unsigned int version;
};

#ifdef __cplusplus
extern "C" {
#endif

int SceDbSetup_C148251E(const DbSetupParam *param, DbSetupResult *result);
int dbSetupHandleRecoveryError(int setupError, const char *dbPath, int *outAction);

#ifdef __cplusplus
}
#endif

#endif /* VSH_APP_COMMON_DBSETUP_H */
