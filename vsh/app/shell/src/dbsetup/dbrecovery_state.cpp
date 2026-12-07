/*
 * dbrecovery_state.cpp: what the database check library asks of the memory card's state
 * (0x81360888..0x813608FF). A file of its own in Sony's builds: it calls the state manager's
 * functions (id_dat_manager.cpp) out of line.
 */
#include <stddef.h>
#include <scetypes.h>
#include <std/string>
#include "dbsetup_internal.h"

/* 0x81360888 */
int dbRecoveryCheckIntegrity(void)
{
	if (IdDatStateManager::Instance()->CheckAndSyncMemoryCard() != 0)
		return -1;
	if (dbRecoveryCheckLsdbOverflow() != 0)
		return -2;
	return 0;
}

/* 0x813608B0 */
int dbRecoveryClassifyMemoryCardState(void)
{
	const paf::string &storedMid = IdDatStateManager::Instance()->GetStoredMid();
	const paf::string &cardMid = IdDatStateManager::Instance()->GetCardMid();

	if (storedMid.empty() && cardMid.empty())
		return 0;
	if (IdDatStateManager::Instance()->IsMemoryCardChanged() == 0)
		return 1;
	if (storedMid.empty() && !cardMid.empty())
		return 2;
	if (!storedMid.empty() && cardMid.empty())
		return 3;
	return 4;
}

/* everything the recovery plugin is to do (its, 0x8100567E there) */
int dbRecoveryGetCardTasks(void)
{
	int tasks = IdDatStateManager::Instance()->GetInternalCardTasks();

	tasks |= IdDatStateManager::Instance()->CheckAndSyncMemoryCard();
	return dbRecoveryGetDatabaseTasks() | tasks;
}
