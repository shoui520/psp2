/*
 * SceDbRecoveryPlugin: what the application database is set up with once it is made again.
 * Each step is done once: the database's configuration keeps a bit for every step done.
 */
#include <stddef.h>
#include <scetypes.h>
#include <std/string>
#include "../../../shell/src/livespace_db/lsdb_keys.h"
#include "dbrecovery_plugin.h"
#include "dbrecovery_promoter.h"

/* the key of the database's configuration that keeps the steps done */
#define DBR_CONFIG_SETUP_DONE	2

/* a step: what is always done, what is done for a database that was there, what ends it */
struct DbrSetupStep {
	int bit;
	DbrSetupFunc *apply;
	DbrSetupFunc *update;
	DbrSetupFunc *finish;
};

static const DbrSetupStep s_setupSteps[] = {
	{ 0x1, dbRecoveryApplyAppconfBits, dbRecoveryUpdateLaunchedBits,
	  dbRecoveryResetNotifySettings },
	{ 0x2, dbRecoveryRefreshBegin, dbRecoveryRefreshLiveAreas, dbRecoveryRefreshEnd },
};

#define DBR_SETUP_STEPS		(sizeof(s_setupSteps) / sizeof(s_setupSteps[0]))

/* the steps not done yet are done; state is what SceLsdb said of the database it opened */
int dbRecoverySetUpDatabase(AppInfoSClient *client, GamePluginInterface *gamePlugin, int state)
{
	bool existed = false;

	if (state != (int)LSDB_ERROR_NO_DATABASE && state != (int)LSDB_ERROR_OLD_DATABASE &&
	    state != (int)LSDB_ERROR_BROKEN_DATABASE && state != (int)LSDB_ERROR_LOST_DATABASE)
		existed = state != (int)LSDB_ERROR_EMPTY_DATABASE;

	SceInt64 done = SceLsdb_33587611(client, DBR_CONFIG_SETUP_DONE, 0);
	SceInt64 before = done;

	for (SceUInt32 i = 0; i < DBR_SETUP_STEPS; ++i) {
		g_dbrPromoterApp->AddProgress(g_dbrProgressSetup);
		if ((done & s_setupSteps[i].bit) == 0) {
			s_setupSteps[i].apply(client, gamePlugin);
			if (existed)
				s_setupSteps[i].update(client, gamePlugin);
			s_setupSteps[i].finish(client, gamePlugin);
			done |= s_setupSteps[i].bit;
		}
	}
	if (done == before)
		return 0;

	int ret = SceLsdb_B332121A(client, DBR_CONFIG_SETUP_DONE, done, -1);

	if (ret != 0)
		return ret;
	return 0;
}

/* how many steps are not done yet */
int dbRecoveryCountSetupSteps(AppInfoSClient *client, int state)
{
	int count = 0;
	SceInt64 done = SceLsdb_33587611(client, DBR_CONFIG_SETUP_DONE, 0);

	for (SceUInt32 i = 0; i < DBR_SETUP_STEPS; ++i) {
		if ((done & s_setupSteps[i].bit) == 0)
			++count;
	}
	return count;
}
