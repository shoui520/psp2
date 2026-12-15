/*
 * np_signaling_raw_msg.cpp: SceNpImpsUtilRawMsgClient (impsutility/raw_message_client.cpp)
 * and its three IPMI sync method stubs (0x90035, 0x90036, 0x90037).
 */
#include "np_signaling_internal.h"
#include <ipmi_wrapper/ipmi_wrapper_client.h>

extern "C" {
extern SceSize SceIpmi_006EFA9D(const IpmiWrapper::Client::Config *config);
extern int _ZN11IpmiWrapper6Client6createEPPS0_PKNS0_6ConfigEPv(IpmiWrapper::Client **clientOut,
			    const IpmiWrapper::Client::Config *config, void *memory);
extern int _ZN11IpmiWrapper6Client7connectEv(IpmiWrapper::Client *client);
extern int _ZN11IpmiWrapper6Client10disconnectEv(IpmiWrapper::Client *client);
extern int _ZN11IpmiWrapper6Client7destroyEv(IpmiWrapper::Client *client);
extern IPMI::Client *SceIpmi_9EE9496B(IpmiWrapper::Client *client);
}

typedef struct NpSigRawMsgClient {
	int type;
	SceSize maxSize;
	void *clientMemory;
	IpmiWrapper::Client *client;
} NpSigRawMsgClient;

static NpSigRawMsgClient *s_rawClient;
static SceUID s_rawMemBlock;
static SceClibMspace s_rawMspace;

static int sigIpmiRegisterType(IPMI::Client *client, int type) __attribute__((noinline));
static int sigIpmiUnregisterType(IPMI::Client *client, int type) __attribute__((noinline));
static int sigIpmiSendRawMsg(IPMI::Client *client, int type, const void *msg, SceSize size)
	__attribute__((noinline));

static NpSigRawMsgClient *sigRawMsgPlacement(SceSize size, void *where) __attribute__((noinline));
static NpSigRawMsgClient *sigRawMsgPlacement(SceSize size, void *where)
{
	(void)size;
	return (NpSigRawMsgClient *)where;
}

static inline int createMemBlockAndMspace(void) __attribute__((always_inline));
static inline int createMemBlockAndMspace(void)
{
	void *base = NULL;
	int ret;

	if (s_rawMemBlock != 0) {
		sceClibPrintf("## ASSERTION FAILURE in %s(%d): %s() \n",
			      "W:\\Build\\J01509657\\vsh\\app\\common\\src\\np\\impsutility\\raw_message_client.cpp",
			      78, "create_mem_block_and_mspace");
		*(volatile int *)0 = 0;
	}
	ret = sceKernelAllocMemBlock("SceNpImpsUtilRawMsgClient", 0x0C20D060u, 0x1000u, NULL);
	if (ret >= 0) {
		s_rawMemBlock = ret;
		ret = sceKernelGetMemBlockBase(ret, &base);
		if (ret >= 0) {
			s_rawMspace = sceClibMspaceCreate(base, 0x1000u);
			if (s_rawMspace != NULL)
				return 0;
			ret = NP_IMPS_RAW_ERR_MSPACE;
		}
		sceKernelFreeMemBlock(s_rawMemBlock);
	}
	s_rawMemBlock = 0;
	return ret;
}

extern "C" {

int sigRawMsgClientCreate(int type, SceSize maxSize, int queueCount)
{
	int ret;

	if (s_rawClient != NULL)
		return NP_IMPS_RAW_ERR_ALREADY_CREATED;

	IpmiWrapper::Client::Config config;
	ret = createMemBlockAndMspace();
	if (ret < 0)
		return ret;

	void *mem = sceClibMspaceMalloc(s_rawMspace, sizeof(NpSigRawMsgClient));
	if (mem == NULL) {
		ret = NP_IMPS_RAW_ERR_OUT_OF_MEMORY;
	} else {
		NpSigRawMsgClient *c = sigRawMsgPlacement(sizeof(NpSigRawMsgClient), mem);
		s_rawClient = (c != NULL) ? c : NULL;
		sceClibStrncpy(config.name, "SceNpImpsUtil", sizeof(config.name));
		config.callbackCount = 0;
		config.msgQueueCount = 3;
		config.msgQueue[0].msgSize = 1;
		config.msgQueue[0].msgCount = 1;
		config.msgQueue[1].msgSize = 1;
		config.msgQueue[1].msgCount = 1;
		config.msgQueue[2].msgSize = maxSize;
		config.msgQueue[2].msgCount = queueCount;
		s_rawClient->clientMemory = sceClibMspaceMalloc(s_rawMspace, SceIpmi_006EFA9D(&config));
		if (s_rawClient->clientMemory == NULL) {
			ret = NP_IMPS_RAW_ERR_MSPACE;
		} else {
			ret = _ZN11IpmiWrapper6Client6createEPPS0_PKNS0_6ConfigEPv(&s_rawClient->client, &config, s_rawClient->clientMemory);
			if (ret >= 0) {
				ret = _ZN11IpmiWrapper6Client7connectEv(s_rawClient->client);
				if (ret >= 0) {
					ret = sigIpmiRegisterType(
						SceIpmi_9EE9496B(s_rawClient->client), type);
					if (ret >= 0) {
						s_rawClient->type = type;
						s_rawClient->maxSize = maxSize;
						return ret;
					}
					_ZN11IpmiWrapper6Client10disconnectEv(s_rawClient->client);
				}
				_ZN11IpmiWrapper6Client7destroyEv(s_rawClient->client);
			}
			sceClibMspaceFree(s_rawMspace, s_rawClient->clientMemory);
			s_rawClient->clientMemory = NULL;
		}
		sceClibMspaceFree(s_rawMspace, s_rawClient);
		s_rawClient = NULL;
	}
	sceClibMspaceDestroy(s_rawMspace);
	s_rawMspace = NULL;
	sceKernelFreeMemBlock(s_rawMemBlock);
	s_rawMemBlock = 0;
	return ret;
}

int sigRawMsgClientDestroy(void)
{
	if (s_rawClient == NULL)
		return NP_IMPS_RAW_ERR_NOT_CREATED;

	sigIpmiUnregisterType(SceIpmi_9EE9496B(s_rawClient->client), s_rawClient->type);
	_ZN11IpmiWrapper6Client10disconnectEv(s_rawClient->client);
	_ZN11IpmiWrapper6Client7destroyEv(s_rawClient->client);
	sceClibMspaceFree(s_rawMspace, s_rawClient->clientMemory);
	s_rawClient->clientMemory = NULL;
	sceClibMspaceFree(s_rawMspace, s_rawClient);
	s_rawClient = NULL;
	sceClibMspaceDestroy(s_rawMspace);
	s_rawMspace = NULL;
	sceKernelFreeMemBlock(s_rawMemBlock);
	s_rawMemBlock = 0;
	return 0;
}

void *sigRawMsgClientGet(void)
{
	return s_rawClient;
}

int sigRawMsgClientReceive(void *clientUnused, void *buf, SceSize size, int *receivedOut)
{
	(void)clientUnused;
	SceSize received;
	SceSize *out;

	if (s_rawClient == NULL)
		return NP_IMPS_RAW_ERR_NOT_CREATED;
	out = (receivedOut != NULL) ? (SceSize *)receivedOut : &received;
	IPMI::Client *ipmi = SceIpmi_9EE9496B(s_rawClient->client);
	return ipmi->tryGetMsg(2, buf, out, size);
}

int sigRawMsgClientSend(void *clientUnused, const void *msg, SceSize size)
{
	(void)clientUnused;
	if (s_rawClient == NULL)
		return NP_IMPS_RAW_ERR_NOT_CREATED;
	if (s_rawClient->maxSize < size)
		return NP_IMPS_RAW_ERR_OUT_OF_MEMORY;
	IPMI::Client *ipmi = SceIpmi_9EE9496B(s_rawClient->client);
	return sigIpmiSendRawMsg(ipmi, s_rawClient->type, msg, size);
}

} /* extern "C" */

static int sigIpmiRegisterType(IPMI::Client *client, int type)
{
	int result = 0;
	int arg = type;
	IPMI::DataInfo in[1];
	in[0].pData = &arg;
	in[0].dataSize = sizeof(arg);
	int ret = client->invokeSyncMethod(0x90035, in, 1, &result, NULL, 0);
	if (ret == 0)
		ret = result;
	return ret;
}

static int sigIpmiUnregisterType(IPMI::Client *client, int type)
{
	int result = 0;
	int arg = type;
	IPMI::DataInfo in[1];
	in[0].pData = &arg;
	in[0].dataSize = sizeof(arg);
	int ret = client->invokeSyncMethod(0x90036, in, 1, &result, NULL, 0);
	if (ret == 0)
		ret = result;
	return ret;
}

static int sigIpmiSendRawMsg(IPMI::Client *client, int type, const void *msg, SceSize size)
{
	int result = 0;
	struct {
		int type;
		SceSize size;
	} hdr;
	hdr.type = type;
	hdr.size = size;
	IPMI::DataInfo in[2];
	in[0].pData = &hdr;
	in[0].dataSize = sizeof(hdr);
	in[1].pData = msg;
	in[1].dataSize = size;
	int ret = client->invokeSyncMethod(0x90037, in, 2, &result, NULL, 0);
	if (ret == 0)
		ret = result;
	return ret;
}
