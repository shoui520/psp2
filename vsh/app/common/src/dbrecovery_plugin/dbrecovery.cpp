/*
 * SceDbRecoveryPlugin: the recovery itself (SceDbRecovery): the application database is made
 * again when the memory card's state asks for it, then every database that is marked, damaged
 * or older than this system is brought back, each by its recoverer.
 */
#include <stddef.h>
#include <scetypes.h>
#include <std/new>
#include <std/string>
#include <std/vector>
#include <module/module.h>
#include <dbsetup/dbsetup_internal.h>
#include "dbrecovery_plugin.h"
#include "dbrecovery_job.h"
#include "dbrecovery_recoverer.h"

/* where the recovery's steps start and how much of the whole each is (percent) */
#define DBR_PROGRESS_PROMOTE		0.0f
#define DBR_PROGRESS_CHECK		30.0f
#define DBR_PROGRESS_UPGRADE		35.0f
#define DBR_PROGRESS_COUNT		45.0f
#define DBR_PROGRESS_REBUILD		50.0f
#define DBR_PROGRESS_DONE		100.0f

#define DBR_SPAN_ALL			100.0f
#define DBR_SPAN_PROMOTE		30.0f
#define DBR_SPAN_CHECK			5.0f
#define DBR_SPAN_UPGRADE		10.0f
#define DBR_SPAN_COUNT			5.0f
#define DBR_SPAN_REBUILD		50.0f

#define DBR_META_GEN_MODULE		"vs0:vsh/common/mms/meta_gen.suprx"

typedef paf::vector<DbRecoverer *> DbRecovererList;

float g_dbRecoveryProgress;
float g_dbRecoveryProgressBase;
float g_dbRecoveryProgressSpan = DBR_SPAN_ALL;

/* a step of the recovery starts */
static inline void dbRecoveryBeginStep(float base, float span)
{
	g_dbRecoveryProgressBase = base;
	g_dbRecoveryProgressSpan = span;
	g_dbRecoveryProgress = g_dbRecoveryProgressBase + g_dbRecoveryProgressSpan * 0.0f;
}

float dbRecoveryGetProgress(void)
{
	return g_dbRecoveryProgress;
}

/*
 * Recovers the databases: the ones that have their mark, or all of them when the restore of
 * the memory card failed.
 */
int SceDbRecovery_1B626C54(int restoreFailed)
{
	DbRecovererList pending;
	DbRecovererList failed;
	DbRecovererList checked;
	int result;
	DbRecovererList *recoverers = dbRecoveryCreateRecoverers();

	for (DbRecovererList::iterator it = recoverers->begin(); it != recoverers->end(); it = it + 1)
		(*it)->Begin();

	for (DbRecovererList::iterator it = recoverers->begin(); it != recoverers->end(); ++it) {
		DbRecoverer *recoverer = *it;

		if (!restoreFailed) {
			bool marked = false;

			if (recoverer->IsMarked(&marked) != 0 || !marked)
				continue;
		}
		pending.push_back(recoverer);
	}

	float span = DBR_SPAN_ALL;

	if (!pending.empty())
		span = DBR_SPAN_PROMOTE;
	dbRecoveryBeginStep(DBR_PROGRESS_PROMOTE, span);

	if (dbRecoveryCheckIntegrity() == 0) {
		result = 0;
	} else {
		DbrPromoter *promoter = dbRecoveryCreatePromoter();
		int ret = promoter->Init();

		if (ret == 0)
			ret = promoter->Run();
		delete promoter;
		result = ret;
	}

	if (result == 0) {
		if (!restoreFailed) {
			/* the ones that are only marked are not made again: they are brought
			   up to date */
			dbRecoveryBeginStep(DBR_PROGRESS_CHECK, DBR_SPAN_CHECK);

			float total = (float)pending.size();
			int done = 0;

			for (DbRecovererList::iterator it = pending.begin(); it != pending.end(); ++done) {
				dbRecoverySetStepRatio((float)done / total);

				bool corrupt = false;
				DbRecoverer *recoverer = *it;

				recoverer->IsCorrupt(&corrupt);
				if (corrupt) {
					it = it + 1;
				} else {
					checked.push_back(recoverer);
					it = pending.erase(it);
				}
			}
		}

		if (!pending.empty() || !checked.empty()) {
			dbMediaHeapInit();

			paf::Module metaGen(DBR_META_GEN_MODULE, NULL, 0, NULL);
			int done = 0;

			span = DBR_SPAN_UPGRADE / (float)checked.size();

			for (DbRecovererList::iterator it = checked.begin(); it != checked.end(); ++done) {
				int version = 0;

				dbRecoveryBeginStep((float)done * span + DBR_PROGRESS_UPGRADE, span);

				DbRecoverer *recoverer = *it;
				int ret = recoverer->NeedsUpgrade(&version);

				if (ret == 1) {
					ret = recoverer->Upgrade(version);
					if (ret == 0)
						recoverer->ClearMark();
				}
				/* what cannot be brought up to date is made again */
				if (ret != 0)
					pending.push_back(recoverer);
				it = checked.erase(it);
			}

			dbRecoveryBeginStep(DBR_PROGRESS_COUNT, DBR_SPAN_COUNT);

			float total = (float)pending.size();

			done = 0;
			for (DbRecovererList::iterator it = pending.begin(); it != pending.end(); ++done) {
				dbRecoverySetStepRatio((float)done / total);

				int count = 0;
				int countTotal = 0;
				DbRecoverer *recoverer = *it;

				if (recoverer->Count(&count, &countTotal) != 0) {
					failed.push_back(recoverer);
					it = pending.erase(it);
				} else {
					recoverer->m_count = count;
					recoverer->m_total = countTotal;
					it = it + 1;
				}
			}

			span = DBR_SPAN_REBUILD / (float)pending.size();
			done = 0;
			for (DbRecovererList::iterator it = pending.begin(); it != pending.end(); ++done) {
				dbRecoveryBeginStep(span * (float)done + DBR_PROGRESS_REBUILD, span);

				DbRecoverer *recoverer = *it;

				if (recoverer->Recreate() != 0 ||
				    recoverer->Rebuild(recoverer->m_count, recoverer->m_total) != 0) {
					failed.push_back(recoverer);
					it = pending.erase(it);
				} else {
					recoverer->ClearMark();
					it = it + 1;
				}
			}

			/* what could not be put back is left empty */
			for (DbRecovererList::iterator it = failed.begin(); it != failed.end(); ++it) {
				DbRecoverer *recoverer = *it;

				recoverer->Recreate();
				recoverer->ClearMark();
			}

			dbMediaHeapTerm();
		}

		dbRecoveryRemoveErrorFile();
		dbRecoveryBeginStep(DBR_PROGRESS_DONE, 0.0f);
	}

	dbRecoveryDestroyRecoverers(recoverers);
	return result;
}
