/* The NP uploader client's parts started and stopped together. */
#include "np_uploader_internal.h"

static int s_initialized = 0;

int npCoreInit(void)
{
	if (s_initialized == 1)
		return SCE_NP_COMMUNITY_ERROR_ALREADY_INITIALIZED;

	int ret = npMemoryInit();
	if (ret >= 0) {
		ret = npClientListInit();
		if (ret >= 0) {
			ret = npTransactionListInit();
			if (ret >= 0) {
				s_initialized = 1;
				return 0;
			}
			npClientListTerm();
		}
		npMemoryTerm();
	}
	return ret;
}

int npCoreTerm(void)
{
	int clientsClosed = 0;

	if (s_initialized == 0)
		return SCE_NP_COMMUNITY_ERROR_NOT_INITIALIZED;

	int ret = npTransactionListTerm();
	if (ret >= 0) {
		ret = npClientListTerm();
		if (ret >= 0) {
			clientsClosed = 1;
			ret = npMemoryTerm();
			if (ret >= 0) {
				s_initialized = 0;
				return 0;
			}
		}
		npTransactionListInit();
		if (clientsClosed == 1)
			npClientListInit();
	}
	return ret;
}

int npCoreIsInitialized(void)
{
	return s_initialized;
}
