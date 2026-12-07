/*
 * SceDbRecoveryPlugin: what the promoter asks of an application's live area.
 */
#include <stddef.h>
#include <scetypes.h>
#include <std/string>
#include "../../../shell/src/livespace_db/lsdb_keys.h"
#include "dbrecovery_plugin.h"
#include "dbrecovery_promoter.h"

/* whether an application has a live area of its own: one whose date the database keeps */
bool dbRecoveryHasLiveArea(const char *titleId)
{
	char reserved[8];
	SceUInt64 date = 0;
	int ret = SceLsdb_D22CFA8C(reserved, &paf::string(titleId), &date);

	return ret == 0 && date != 0;
}
