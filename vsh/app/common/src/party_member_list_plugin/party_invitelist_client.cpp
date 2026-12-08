/*
 * Party invite list IPC client of the shell's "SceNpPartyUtil" IPMI service.
 * Sony's source path (from assert strings):
 *   vsh/app/shell/src/np/ipc/npparty/party_invitelist_client/party_invitelist_client.cpp
 * Kept in party_member_list_plugin to avoid modifying vsh/app/shell/.
 */
#include <stddef.h>
#include <string.h>
#include <scetypes.h>
#include <kernel/sysmem/memblock.h>
#include <kernel/threadmgr.h>
#include <libkernel/libkernel.h>
#include "../../../../lowlayer/src/ipmi_wrapper/ipmi_wrapper_client.h"
#include "party_member_list_internal.h"

#if defined(FW_TYPE_CEX)
#define PARTY_INVT_CLIENT_BUILD "J01509657"
#else
#define PARTY_INVT_CLIENT_BUILD "J01509658"
#endif

#define PARTY_INVT_CLIENT_SOURCE_FILE \
	"W:\\Build\\" PARTY_INVT_CLIENT_BUILD \
	"\\vsh\\app\\shell\\src\\np\\ipc\\npparty\\party_invitelist_client\\party_invitelist_client.cpp"

#define PARTY_INVT_ASSERT(cond, line, func)							\
	do {											\
		if (!(cond)) {									\
			sceClibPrintf("%s:%u: [PartyInvtListClient] ASSERION FAILURE in %s\n",	\
				      PARTY_INVT_CLIENT_SOURCE_FILE, line, func);		\
			*(volatile int *)0 = 0;							\
		}										\
	} while (0)

#define PARTY_INVT_SERVICE_NAME		"SceNpPartyUtil"
#define PARTY_INVT_MEMBLOCK_NAME	"SceNpPartyInviteMemBlock"
#define PARTY_INVT_LWMUTEX_NAME		"SceNpPartyInvSystemLwMutex"
#define PARTY_INVT_MEMBLOCK_SIZE	0x1000
#define PARTY_INVT_MSG_QUEUE		0

#define PARTY_INVT_CMD_INIT		0x11001A
#define PARTY_INVT_CMD_GET_MEMBERS	0x11001B
#define PARTY_INVT_CMD_TERM		0x11001C

class PartyInviteSystem {
public:
	PartyInviteSystem()
		: m_initialized(false),
		  m_client(NULL),
		  m_memBlockUid(0),
		  m_mspace(NULL),
		  m_clientMemory(NULL),
		  m_userArg(NULL)
	{
		sceClibMemset(&m_lwMutex, 0, sizeof(m_lwMutex));
	}

	__attribute__((noinline)) void Reset()
	{
		m_initialized = false;
		m_client = NULL;
		m_memBlockUid = 0;
		m_mspace = NULL;
		m_clientMemory = NULL;
		m_userArg = NULL;
		m_callback = NULL;
		sceClibMemset(&m_lwMutex, 0, sizeof(m_lwMutex));
	}

	__attribute__((noinline)) int Clear()
	{
		sceClibMemset(&m_lwMutex, 0, sizeof(m_lwMutex));
		m_initialized = false;
		m_client = NULL;
		m_memBlockUid = 0;
		m_mspace = NULL;
		m_clientMemory = NULL;
		m_callback = NULL;
		m_userArg = NULL;
		return 0;
	}

	__attribute__((noinline)) int CreateMutex()
	{
		return sceKernelCreateLwMutex(&m_lwMutex, PARTY_INVT_LWMUTEX_NAME,
					      0x2000, 0, NULL);
	}

	__attribute__((noinline)) int DeleteMutex()
	{
		return sceKernelDeleteLwMutex(&m_lwMutex);
	}

	bool m_initialized;
	IpmiWrapper::Client *m_client;
	SceUID m_memBlockUid;
	void *m_mspace;
	void *m_clientMemory;
	SceKernelLwMutexWork m_lwMutex;
	PmlInviteListCallback m_callback;
	void *m_userArg;
};

static PartyInviteSystem g_partyInviteSystem;

static __attribute__((noinline)) int partyInviteIpcInit(IPMI::Client *client)
{
	int res = 0;
	int ret = client->invokeSyncMethod(PARTY_INVT_CMD_INIT, NULL, 0, &res, NULL, 0);
	if (ret == 0)
		ret = res;
	return ret;
}

static __attribute__((noinline)) int partyInviteIpcGetMembers(IPMI::Client *client,
							      PmlInviteListResponse *outResp)
{
	int res = 0;
	IPMI::BufferInfo outBuf;
	outBuf.pBuffer = outResp;
	outBuf.bufferSize = sizeof(PmlInviteListResponse);
	int ret = client->invokeSyncMethod(PARTY_INVT_CMD_GET_MEMBERS, NULL, 0, &res, &outBuf, 1);
	if (ret == 0)
		ret = res;
	return ret;
}

static __attribute__((noinline)) int partyInviteIpcTerm(IPMI::Client *client)
{
	int res = 0;
	int ret = client->invokeSyncMethod(PARTY_INVT_CMD_TERM, NULL, 0, &res, NULL, 0);
	if (ret == 0)
		ret = res;
	return ret;
}

static inline int create_mem_block_and_mspace(SceKernelMemBlockType memBlockType)
{
	void *base = NULL;
	int ret;

	PARTY_INVT_ASSERT(g_partyInviteSystem.m_memBlockUid == 0,
			  31, "create_mem_block_and_mspace");
	ret = sceKernelAllocMemBlock(PARTY_INVT_MEMBLOCK_NAME, memBlockType,
				     PARTY_INVT_MEMBLOCK_SIZE, NULL);
	if (ret < 0) {
		g_partyInviteSystem.m_memBlockUid = 0;
		return ret;
	}
	g_partyInviteSystem.m_memBlockUid = ret;
	ret = sceKernelGetMemBlockBase(ret, &base);
	if (ret >= 0) {
		g_partyInviteSystem.m_mspace =
			sceClibMspaceCreate(base, PARTY_INVT_MEMBLOCK_SIZE);
		if (g_partyInviteSystem.m_mspace != NULL)
			return 0;
		ret = PML_ERROR_OUT_OF_MEMORY;
	}
	sceKernelFreeMemBlock(g_partyInviteSystem.m_memBlockUid);
	g_partyInviteSystem.m_memBlockUid = 0;
	return ret;
}

static inline void destroy_mem_block_and_mspace(void)
{
	sceClibMspaceDestroy(g_partyInviteSystem.m_mspace);
	g_partyInviteSystem.m_mspace = NULL;
	sceKernelFreeMemBlock(g_partyInviteSystem.m_memBlockUid);
	g_partyInviteSystem.m_memBlockUid = 0;
}

static inline int create_ipmi_wrapper_client(const IpmiWrapper::Client::Config *config)
{
	int ret;

	PARTY_INVT_ASSERT(g_partyInviteSystem.m_clientMemory == NULL,
			  83, "create_ipmi_wrapper_client");
	g_partyInviteSystem.m_clientMemory =
		sceClibMspaceMalloc(g_partyInviteSystem.m_mspace,
				    IpmiWrapper::Client::getBufferSize(config));
	ret = PML_ERROR_OUT_OF_MEMORY;
	if (g_partyInviteSystem.m_clientMemory != NULL) {
		ret = IpmiWrapper::Client::create(&g_partyInviteSystem.m_client,
						  config,
						  g_partyInviteSystem.m_clientMemory);
		/* Sony's build frees the buffer whatever create returned */
		sceClibMspaceFree(g_partyInviteSystem.m_mspace,
				  g_partyInviteSystem.m_clientMemory);
		g_partyInviteSystem.m_clientMemory = NULL;
	}
	return ret;
}

static inline int destroy_ipmi_wrapper_client(void)
{
	int ret = g_partyInviteSystem.m_client->destroy();
	if (ret < 0)
		return ret;
	g_partyInviteSystem.m_client = NULL;
	sceClibMspaceFree(g_partyInviteSystem.m_mspace,
			  g_partyInviteSystem.m_clientMemory);
	return 0;
}

int sceNpPartyInviteListCheckCallback(void)
{
	if (!g_partyInviteSystem.m_initialized)
		return PML_ERROR_NOT_INITIALIZED;

	for (;;) {
		IPMI::Client *client = g_partyInviteSystem.m_client->getClient();
		if (client == NULL)
			return PML_ERROR_UNKNOWN;

		SceInt32 msgType = 0;
		SceSize msgSize = 0;
		if (client->tryGetMsg(PARTY_INVT_MSG_QUEUE, &msgType, &msgSize,
				      sizeof(msgType)) != 0)
			break;

		if (msgType == 0) {
			PARTY_INVT_ASSERT(msgSize == 4, 198,
					  "sceNpPartyInviteListCheckCallback");
			if (g_partyInviteSystem.m_callback != NULL)
				g_partyInviteSystem.m_callback(g_partyInviteSystem.m_userArg);
		}
	}
	return 0;
}

int sceNpPartyInviteListInit(SceKernelMemBlockType memBlockType,
			     PmlInviteListCallback callback, void *userArg)
{
	IpmiWrapper::Client::Config config;
	int ret;

	if (g_partyInviteSystem.m_initialized)
		return PML_ERROR_ALREADY_INITIALIZED;
	if (memBlockType != SCE_KERNEL_MEMBLOCK_TYPE_USER_RW &&
	    memBlockType != PML_MEMBLOCK_TYPE_USER_CDIALOG_RW)
		return PML_ERROR_INVALID_ARGUMENT;

	g_partyInviteSystem.Reset();
	sceClibStrncpy(config.name, PARTY_INVT_SERVICE_NAME, sizeof(config.name));
	config.callbackCount = 0;
	config.msgQueueCount = 1;
	config.msgQueue[0].msgSize = 4;
	config.msgQueue[0].msgCount = 1;

	ret = create_mem_block_and_mspace(memBlockType);
	if (ret < 0)
		return ret;

	ret = create_ipmi_wrapper_client(&config);
	if (ret >= 0) {
		ret = g_partyInviteSystem.m_client->connect();
		if (ret >= 0) {
			if (g_partyInviteSystem.m_client->getClient() == NULL) {
				ret = PML_ERROR_UNKNOWN;
			} else {
				ret = g_partyInviteSystem.CreateMutex();
				if (ret >= 0) {
					ret = partyInviteIpcInit(g_partyInviteSystem.m_client->getClient());
					if (ret == 0) {
						g_partyInviteSystem.m_callback = callback;
						g_partyInviteSystem.m_userArg = userArg;
						g_partyInviteSystem.m_initialized = true;
						return 0;
					}
					g_partyInviteSystem.DeleteMutex();
				}
			}
			g_partyInviteSystem.m_client->disconnect();
		}
		destroy_ipmi_wrapper_client();
	}
	destroy_mem_block_and_mspace();
	return ret;
}

int sceNpPartyInviteListGetMembers(PmlInviteListResponse *outResponse)
{
	if (!g_partyInviteSystem.m_initialized)
		return PML_ERROR_NOT_INITIALIZED;
	if (outResponse == NULL)
		return PML_ERROR_INVALID_ARGUMENT;

	memset(outResponse, 0, sizeof(PmlInviteListResponse));
	return partyInviteIpcGetMembers(g_partyInviteSystem.m_client->getClient(),
					outResponse);
}

int sceNpPartyInviteListTerm(void)
{
	if (!g_partyInviteSystem.m_initialized)
		return PML_ERROR_NOT_INITIALIZED;
	IPMI::Client *client = g_partyInviteSystem.m_client->getClient();
	if (client == NULL)
		return PML_ERROR_UNKNOWN;

	int ret = partyInviteIpcTerm(client);
	if (ret < 0)
		return ret;

	ret = g_partyInviteSystem.DeleteMutex();
	if (ret < 0)
		return ret;

	if (g_partyInviteSystem.m_client->getClient() == NULL)
		return PML_ERROR_UNKNOWN;

	ret = g_partyInviteSystem.m_client->disconnect();
	if (ret < 0)
		return ret;

	ret = destroy_ipmi_wrapper_client();
	if (ret < 0)
		return ret;

	destroy_mem_block_and_mspace();
	g_partyInviteSystem.Clear();
	return 0;
}
