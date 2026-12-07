/*
 * SceDbRecoveryPlugin: what the recovery works with is made here: the recoverers of the
 * databases, in the order they are recovered in, and what makes the application database
 * again.
 */
#include <stddef.h>
#include <scetypes.h>
#include <std/new>
#include <std/string>
#include <std/vector>
#include "dbrecovery_plugin.h"
#include "dbrecovery_recoverer.h"
#include "dbrecovery_promoter.h"

paf::vector<DbRecoverer *> *dbRecoveryCreateRecoverers(void)
{
	paf::vector<DbRecoverer *> *recoverers = new paf::vector<DbRecoverer *>;

	if (recoverers == NULL)
		return NULL;

	recoverers->push_back(new DbMusicRecoverer(DB_RECOVERER_ID_MUSIC, "ux0:/music/", 0x1, 265));
	recoverers->push_back(new DbPhotoRecoverer(DB_RECOVERER_ID_PHOTO, "ux0:/picture/", 0x110, 265));
	recoverers->push_back(new DbVideoRecoverer(DB_RECOVERER_ID_VIDEO, "ux0:/video/", 0x100, 266));
	recoverers->push_back(new DbFriendsRecoverer);
	recoverers->push_back(new DbAddressbookRecoverer);
	recoverers->push_back(new DbMessagesRecoverer);
	recoverers->push_back(new DbGroupMessagesRecoverer);
	recoverers->push_back(new DbCalendarRecoverer);
	return recoverers;
}

void dbRecoveryDestroyRecoverers(paf::vector<DbRecoverer *> *recoverers)
{
	if (recoverers == NULL)
		return;

	for (SceUInt32 i = 0; i < recoverers->size(); ++i)
		delete recoverers->at(i);
	delete recoverers;
}

DbrPromoter *dbRecoveryCreatePromoter(void)
{
	return new DbrPromoterApp;
}
