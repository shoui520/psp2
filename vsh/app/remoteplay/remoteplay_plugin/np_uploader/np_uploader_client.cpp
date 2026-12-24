/* The NP uploader client's accounts. */
#include "np_uploader_internal.h"

#define NP_USER_AGENT		"PSP2Community-agent/1.0.0"
#define NP_SSL_ENABLE		357
#define NP_SSL_DISABLE		24

#define NP_CLIENT_ID_FIRST	0x10000000
#define NP_CLIENT_ID_LAST	0x20000000

static SceUInt8 s_initialized = 0;

static SceUID s_mutex;
static NpClient s_list;

static inline __attribute__((always_inline)) void FreeAllocations(NpAllocation *allocation)
{
	while (allocation != NULL) {
		NpAllocation *next = allocation->next;
		npFree(allocation->ptr);
		npFree(allocation);
		allocation = next;
	}
}

static inline __attribute__((always_inline)) void RemoveClient(NpClient *client)
{
	if (client->prev != NULL)
		client->prev->next = client->next;
	if (client->next != NULL)
		client->next->prev = client->prev;
	FreeAllocations(client->allocations);
	if (client->httpTemplate > 0) {
		sceHttpDeleteTemplate(client->httpTemplate);
		client->httpTemplate = 0;
	}
	sceKernelDeleteMutex(client->mutex);
	npFree(client);
}

int npClientListInit(void)
{
	if (s_initialized != 0)
		return SCE_NP_COMMUNITY_ERROR_ALREADY_INITIALIZED;

	sceClibMemset(&s_list, 0, sizeof(s_list));
	s_list.id = NP_CLIENT_ID_FIRST;
	SceUID mutex = sceKernelCreateMutex("SceNpCommunityClientList", SCE_KERNEL_MUTEX_ATTR_RECURSIVE,
					    0, NULL);
	if (mutex < 0)
		return mutex;
	s_mutex = mutex;
	s_initialized = 1;
	return 0;
}

int npClientListTerm(void)
{
	if (s_initialized != 1)
		return SCE_NP_COMMUNITY_ERROR_NOT_INITIALIZED;

	int ret = sceKernelLockMutex(s_mutex, 1, NULL);
	if (ret < 0)
		return ret;

	NpClient *client = s_list.next;
	while (client != NULL) {
		NpClient *next = client->next;
		RemoveClient(client);
		client = next;
	}
	sceKernelUnlockMutex(s_mutex, 1);
	sceKernelDeleteMutex(s_mutex);
	s_initialized = 0;
	return 0;
}

static inline __attribute__((always_inline)) int CreateTemplate(NpClient *client)
{
	int ret = sceHttpCreateTemplate(NP_USER_AGENT, SCE_HTTP_VERSION_1_1, SCE_FALSE);
	if (ret < 0) {
		if (client->httpTemplate > 0)
			sceHttpDeleteTemplate(client->httpTemplate);
		return ret;
	}
	client->httpTemplate = ret;
	sceHttpsEnableOptionPrivate(ret, NP_SSL_ENABLE);
	sceHttpsDisableOptionPrivate(ret, NP_SSL_DISABLE);
	return 0;
}

/* the client under the first free ID */
static inline __attribute__((always_inline)) int AddClient(NpClient *client)
{
	NpClient *prev = &s_list;
	NpClient *next = s_list.next;

	while (next != NULL) {
		if (next->id != prev->id + 1)
			break;
		prev = next;
		next = next->next;
	}
	if (prev->id > NP_CLIENT_ID_LAST)
		return SCE_NP_COMMUNITY_ERROR_TOO_MANY_OBJECTS;

	client->id = prev->id + 1;
	client->prev = prev;
	client->next = prev->next;
	if (prev->next != NULL)
		prev->next->prev = client;
	prev->next = client;
	return client->id;
}

static inline __attribute__((always_inline)) int RegisterClient(NpClient *client)
{
	NpClient *other = s_list.next;

	int ret = sceKernelLockMutex(s_mutex, 1, NULL);
	if (ret < 0)
		return ret;

	while (other != NULL) {
		if (sceClibStrncasecmp(other->onlineId.data, client->onlineId.data,
				       sizeof(other->onlineId.data)) == 0 &&
		    other->removed == 0)
			break;
		other = other->next;
	}
	if (other != NULL)
		ret = SCE_NP_COMMUNITY_ERROR_CLIENT_HANDLE_ALREADY_EXISTS;
	else
		ret = AddClient(client);
	sceKernelUnlockMutex(s_mutex, 1);
	return ret;
}

int npClientCreate(const SceNpOnlineId *onlineId, const char *environment, const char *country)
{
	int ret;

	NpClient *client = (NpClient *)npMalloc(sizeof(NpClient));
	if (client == NULL) {
		ret = SCE_NP_COMMUNITY_ERROR_OUT_OF_MEMORY;
	} else {
		sceClibMemset(client, 0, sizeof(*client));
		sceClibMemcpy_safe(&client->onlineId, onlineId, sizeof(client->onlineId));
		ret = sceKernelCreateMutex("SceNpCommunityClient", SCE_KERNEL_MUTEX_ATTR_RECURSIVE, 0,
					   NULL);
		if (ret >= 0)
			client->mutex = ret;
		if (ret >= 0) {
			sceClibStrncpy(client->environment, environment,
				       sizeof(client->environment) - 1);
			sceClibStrncpy(client->country, country, 2);
			ret = CreateTemplate(client);
			if (ret >= 0) {
				ret = RegisterClient(client);
				if (ret >= 0)
					return client->id;
			}
		}
	}
	if (client != NULL) {
		if (client->httpTemplate > 0) {
			sceHttpDeleteTemplate(client->httpTemplate);
			client->httpTemplate = 0;
		}
		if (client->mutex > 0)
			sceKernelDeleteMutex(client->mutex);
		npFree(client);
	}
	return ret;
}

void npClientRelease(NpClient *client)
{
	if (client == NULL)
		return;
	if (sceKernelLockMutex(s_mutex, 1, NULL) < 0)
		return;
	client->refCount--;
	if (client->removed == 1 && client->refCount == 0)
		RemoveClient(client);
	sceKernelUnlockMutex(s_mutex, 1);
}

static inline __attribute__((always_inline)) int AcquireClient(const char *onlineId, NpClient **client)
{
	*client = NULL;
	NpClient *found = s_list.next;
	if (onlineId == NULL)
		return SCE_NP_COMMUNITY_ERROR_INVALID_ARGUMENT;

	int ret = sceKernelLockMutex(s_mutex, 1, NULL);
	if (ret < 0)
		return ret;

	while (found != NULL) {
		if (sceClibStrncasecmp(found->onlineId.data, onlineId, sizeof(found->onlineId.data)) == 0 &&
		    found->removed == 0) {
			ret = 0;
			++found->refCount;
			*client = found;
			break;
		}
		found = found->next;
	}
	sceKernelUnlockMutex(s_mutex, 1);
	if (found == NULL)
		return SCE_NP_COMMUNITY_ERROR_INVALID_ONLINE_ID;
	return ret;
}

int npClientAcquire(const char *onlineId, NpClient **client)
{
	return AcquireClient(onlineId, client);
}

int npClientDelete(const char *onlineId)
{
	NpClient *client;

	int ret = AcquireClient(onlineId, &client);
	if (ret >= 0) {
		ret = sceKernelLockMutex(s_mutex, 1, NULL);
		if (ret >= 0) {
			client->removed = 1;
			sceKernelUnlockMutex(s_mutex, 1);
			npClientRelease(client);
			return 0;
		}
	}
	if (client != NULL)
		npClientRelease(client);
	return ret;
}
