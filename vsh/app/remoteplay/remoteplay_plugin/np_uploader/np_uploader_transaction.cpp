/* The NP uploader client's requests in progress. */
#include "np_uploader_internal.h"

#define NP_TRANSACTION_ID_FIRST	0x20000000
#define NP_TRANSACTION_ID_LAST	0x2FFFFFFF

static SceUInt8 s_initialized = 0;
static int s_count = 0;
static int s_lastId = NP_TRANSACTION_ID_FIRST;

static SceUID s_mutex;
static NpTransaction s_list;

static inline __attribute__((always_inline)) void FreeAllocations(NpAllocation *allocation)
{
	while (allocation != NULL) {
		NpAllocation *next = allocation->next;
		npFree(allocation->ptr);
		npFree(allocation);
		allocation = next;
	}
}

static inline __attribute__((always_inline)) int ReleaseTransaction(NpTransaction *transaction)
{
	int ret = sceKernelLockMutex(s_mutex, 1, NULL);
	if (ret < 0)
		return ret;

	int refCount = transaction->refCount - 1;
	transaction->refCount = refCount;
	if (transaction->removed == 1 && refCount == 0) {
		npHttpClose(transaction);
		npClientRelease(transaction->client);
		NpAllocation *allocations = transaction->allocations;
		transaction->allocations = NULL;
		transaction->client = NULL;
		FreeAllocations(allocations);
		npFree(transaction);
		--s_count;
	}
	return sceKernelUnlockMutex(s_mutex, 1);
}

static inline __attribute__((always_inline)) int AcquireTransaction(int id, NpTransaction **transaction)
{
	*transaction = NULL;
	NpTransaction *found = &s_list;
	if (id == 0)
		return SCE_NP_COMMUNITY_ERROR_INVALID_ID;

	int ret = sceKernelLockMutex(s_mutex, 1, NULL);
	if (ret < 0)
		return ret;

	while (found != NULL) {
		if (found->id == id) {
			ret = 0;
			*transaction = found;
			++found->refCount;
			break;
		}
		if (found->id > id) {
			*transaction = NULL;
			ret = SCE_NP_COMMUNITY_ERROR_INVALID_ID;
			break;
		}
		found = found->next;
	}
	sceKernelUnlockMutex(s_mutex, 1);
	if (found == NULL)
		return SCE_NP_COMMUNITY_ERROR_INVALID_ID;
	return ret;
}

static inline __attribute__((always_inline)) int KeepAllocation(NpTransaction *transaction, void *ptr)
{
	int ret;

	if (ptr == NULL)
		return 0;

	NpAllocation *allocation = (NpAllocation *)npMalloc(sizeof(NpAllocation));
	if (allocation != NULL) {
		ret = sceKernelLockMutex(s_mutex, 1, NULL);
		if (ret >= 0) {
			allocation->ptr = ptr;
			allocation->next = transaction->allocations;
			transaction->allocations = allocation;
			sceKernelUnlockMutex(s_mutex, 1);
			return 0;
		}
	} else {
		ret = SCE_NP_COMMUNITY_ERROR_OUT_OF_MEMORY;
	}
	if (allocation != NULL)
		npFree(allocation);
	return ret;
}

int npTransactionListInit(void)
{
	if (s_initialized != 0)
		return SCE_NP_COMMUNITY_ERROR_ALREADY_INITIALIZED;

	sceClibMemset(&s_list, 0, sizeof(s_list));
	s_list.id = NP_TRANSACTION_ID_FIRST;
	SceUID mutex = sceKernelCreateMutex("SceNpCommunityTransactionList",
					    SCE_KERNEL_MUTEX_ATTR_RECURSIVE, 0, NULL);
	if (mutex < 0)
		return mutex;
	s_mutex = mutex;
	s_initialized = 1;
	return 0;
}

int npTransactionRelease(NpTransaction *transaction)
{
	return ReleaseTransaction(transaction);
}

int npTransactionAcquire(int id, NpTransaction **transaction)
{
	return AcquireTransaction(id, transaction);
}

int npTransactionDelete(int id, int owner)
{
	NpTransaction *transaction;

	int ret = AcquireTransaction(id, &transaction);
	if (ret >= 0) {
		if (transaction->owner != owner) {
			ret = SCE_NP_COMMUNITY_ERROR_INVALID_ID;
		} else {
			npUploaderAbortRequest(id);
			ret = sceKernelLockMutex(s_mutex, 1, NULL);
			if (ret >= 0) {
				if (transaction->prev != NULL)
					transaction->prev->next = transaction->next;
				if (transaction->next != NULL)
					transaction->next->prev = transaction->prev;
				transaction->removed = 1;
				sceKernelUnlockMutex(s_mutex, 1);
				if (transaction != NULL)
					ReleaseTransaction(transaction);
				return 0;
			}
		}
	}
	if (transaction != NULL)
		ReleaseTransaction(transaction);
	return ret;
}

int npTransactionListTerm(void)
{
	if (s_initialized != 1)
		return SCE_NP_COMMUNITY_ERROR_NOT_INITIALIZED;

	NpTransaction *transaction = s_list.next;
	while (transaction != NULL) {
		NpTransaction *next = transaction->next;
		npTransactionDelete(transaction->id, NP_OWNER_UPLOADER);
		transaction = next;
	}
	sceKernelDeleteMutex(s_mutex);
	s_initialized = 0;
	return 0;
}

int npTransactionKeep(NpTransaction *transaction, void *ptr)
{
	return KeepAllocation(transaction, ptr);
}

/* the transaction after the last one */
static inline __attribute__((always_inline)) int AddTransaction(NpTransaction *transaction)
{
	NpTransaction *last = &s_list;

	int ret = sceKernelLockMutex(s_mutex, 1, NULL);
	if (ret < 0)
		return ret;

	for (NpTransaction *next = s_list.next; next != NULL; next = next->next)
		last = next;

	int id = ++s_lastId;
	++s_count;
	if (last->id > NP_TRANSACTION_ID_LAST) {
		id = NP_TRANSACTION_ID_FIRST + 1;
		s_lastId = NP_TRANSACTION_ID_FIRST + 1;
	}
	transaction->id = id;
	transaction->next = NULL;
	transaction->prev = last;
	last->next = transaction;
	sceKernelUnlockMutex(s_mutex, 1);
	return id;
}

int npTransactionCreate(NpClient *client, int type, int owner, void *option)
{
	int ret;

	NpTransaction *transaction = (NpTransaction *)npMalloc(sizeof(NpTransaction));
	if (transaction == NULL) {
		ret = SCE_NP_COMMUNITY_ERROR_OUT_OF_MEMORY;
	} else {
		sceClibMemset(transaction, 0, sizeof(*transaction));
		transaction->client = client;
		transaction->type = type;
		transaction->option = option;
		transaction->owner = owner;
		ret = 0;
		if (option != NULL)
			ret = KeepAllocation(transaction, option);
		if (ret >= 0) {
			ret = AddTransaction(transaction);
			if (ret >= 0)
				return transaction->id;
		}
	}
	if (transaction != NULL) {
		NpAllocation *allocations = transaction->allocations;
		transaction->allocations = NULL;
		FreeAllocations(allocations);
		npFree(transaction);
	}
	return ret;
}
