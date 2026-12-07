/*
 * The DTCP manager object (SwMwManager.cpp): its session lifecycle, the keybin and record
 * setup behind the manager dispatch's commands, and the checked status helper they share.
 * This file starts with the cancel path and the checked status; the session start/stop and
 * the record setup follow.
 */

#include <stddef.h>
#include <stdint.h>
#include <string.h>

/* the SDK's <new> asks std::size_t of the freestanding headers */
namespace std {
using ::size_t;
}
#include <new>
#include <stdlib.h>
#include <scetypes.h>
#include <kernel/threadmgr.h>
#include <rtc.h>
#include "SwMwManager.h"
#include "SwMwMoveSink.h"

#define SWMW_MANAGER_SOURCE	"C:\\work\\svn\\psp2\\dtcpip\\trunk.365\\DTCPIP-MW\\Src\\Mw\\SwMwManager.cpp"

extern "C" {
int swMwTrace(const char *format, ...);

/* the activation and download cancels (dtcpip_activate.c / dtcpip_download.c) */
int _sceDtcpIpCancelActivation(void);
int _sceDtcpIpCancelDownload(void);
int _sceDtcpIpCheckActivation(int *activated);

/* the thread helpers (SwMwCommServer.cpp) */
int SwsGetToolMode(void);
int SwsGetAffinity(void);
int SwMwThreadTrampoline(SceSize args, void *argument);

/* the activation's worker entry and the calls it makes */
int SwMwManagerActivationThread(void *argument);
int SwMwCoreGetPort(unsigned short *port);
int SwMwCoreImportKeyBin(const void *data, int size);
int _sceDtcpIpDownload(unsigned short port, void *buffer, int *size);
int _sceDtcpIpActivate(int *result);
int SwMwManagerParamTblThread(void *argument);

/* the session helpers the manager's ensure path calls (the SWS core and records) */
int SwMwManagerCheckParamTblDownloaded(int mode);
int SwMwManagerInit(struct SwMwManager *manager, int mode);
int SwMwManagerMarkStarted(int *started);
int SwMwManagerStopStarted(int started);
int SwMwManagerOpenRecordA(int *record);
int SwMwManagerOpenRecordB(int *record);
int SwMwManagerOpenRecordC(int *record);
int SwMwManagerOpenRecordD(int *record);
int SwMwManagerCloseRecordA(int record);
int SwMwManagerCloseRecordB(int record);
int SwMwManagerCloseRecordC(int record);
int SwMwManagerCloseRecordD(int record);
int SwMwManagerClearSlots(void *slots);
int SwMwManagerCloseKeyBin(void *keyBin);
struct SwMwManager *SwMwManagerFree(struct SwMwManager *manager);
int SwMwManagerFlushRecords(struct SwMwManager *manager);
int SwMwManagerCancelDownload(void);

/* the SWS support library's URI text helpers (SwMwContent.h) */
struct SwMwUriText;
const char *SwMwUriTextGet(const struct SwMwUriText *text);
int SwMwCoreRecordWrite(void *keyBin, void *data, int size, int type);

/* the shared status mapper (SwMwContent.h) */
int SwMwStatus(int status);

/* the manager's base constructor and the core/key-bin/session calls (the SWS library) */
struct SwMwManager *SwMwManagerBaseConstruct(struct SwMwManager *manager);
void SwMwCoreInitKey(void);
int SwMwCoreKeyBinCreate(void **keyBin);
int SwMwCoreKeyBinWrite(void *keyBin, const void *data, int size);
int SwMwCoreKeyBinRead(void *keyBin, void *data, int size, int *stored);
int SwMwCoreKeyBinReadBlock(void *keyBin, void *data, int size, int *outSize);
int SwMwCoreKeyBinWriteBlock(void *keyBin, const void *data, int size);
int SwMwSessionInit(struct SwMwManager *manager);
int SwModNsCheckerIsValidConnection(int handle, int value);
int SwMwManagerMapDownloadStatus(int status);
int SwMwManagerFilterKeyStatus(int status);
void *SwMwManagerSlotsContent(struct SwMwManagerSinkSlots *slots);
void *SwMwManagerSlotsManager(struct SwMwManagerSinkSlots *slots);
int SwMwManagerRegisterSink(struct SwMwManagerSinkSlots *slots, int sink);
int SwMwManagerUnregisterSink(struct SwMwManagerSinkSlots *slots, int sink);

/* SceRegMgr (the SDK's libregmgr; the tree has no header for it yet) */
int sceRegMgrGetKeyBin(const char *category, const char *name, void *buffer, int size);
int sceRegMgrSetKeyBin(const char *category, const char *name, const void *buffer, int size);
}

/* the manager's configuration word and the certificate template */
static int g_swMwManagerConfig;
extern unsigned char g_swMwCertificateTemplate[];


/* the manager the ensure path keeps for the process */
static struct SwMwManager *g_swMwManager;


extern "C" int SwMwManagerThreadCreate(struct SwMwManagerThread *thread, int (*entry)(void *),
				void *argument, int type)
{
	char name[20];
	SceSize stackSize;
	int priority;
	int affinity;
	int id;
	struct SwMwThreadAttr {
		int reserved[3];
		int priority;
	} attr;

	thread->entry = entry;
	thread->argument = argument;
	stackSize = 0x4000;
	memcpy(name, "SWS_THREAD_NO_NAME", 0x13);
	name[19] = 0;
	attr.reserved[0] = 0;
	attr.reserved[1] = 0;
	attr.reserved[2] = 0;
	attr.priority = 111;
	if (SwsGetToolMode() == 0)
		attr.priority = 0x10000100;
	priority = attr.priority;
	affinity = 0;
	switch (type) {
	case 0:
		strncpy(name, "SWS_THREAD_TYPE_ANONYMOUS", 0x1F);
		break;
	case 1:
		strncpy(name, "SWS_THREAD_TYPE_AKE_CMD_TIMER", 0x1F);
		break;
	case 2:
		strncpy(name, "SWS_THREAD_TYPE_KX_EXP", 0x1F);
		break;
	case 3:
		strncpy(name, "SWS_THREAD_TYPE_SINK_AUTH", 0x1F);
		stackSize = 0x8000;
		break;
	case 4:
		strncpy(name, "SWS_THREAD_TYPE_SINK_AKE_TIMER", 0x1F);
		break;
	case 5:
		strncpy(name, "SWS_THREAD_TYPE_SINK_CKC", 0x1F);
		break;
	case 6:
		strncpy(name, "SWS_THREAD_TYPE_SRC_AUTH", 0x1F);
		stackSize = 0x8000;
		break;
	case 7:
		strncpy(name, "SWS_THREAD_TYPE_SRC_AUTH_SERVER", 0x1F);
		stackSize = 0x8000;
		break;
	case 8:
		strncpy(name, "SWS_THREAD_TYPE_SRC_AKE_TIMER", 0x1F);
		stackSize = 0x8000;
		break;
	case 9:
		strncpy(name, "SWS_THREAD_TYPE_RTT_REG", 0x1F);
		stackSize = 0x8000;
		break;
	case 10:
		strncpy(name, "SWS_THREAD_TYPE_TTL_CHECK", 0x1F);
		break;
	case 11:
		strncpy(name, "SWS_THREAD_TYPE_MEDIA_DISCONNECT", 0x1F);
		break;
	case 16:
		strncpy(name, "SWS_THREAD_TYPE_SW_TIMER", 0x1F);
		break;
	case 17:
		strncpy(name, "SWS_THREAD_TYPE_SW_DEP", 0x1F);
		affinity = SwsGetAffinity();
		if (affinity != 0) {
			affinity |= 0x80000;
			if (affinity != 0x80000)
				priority = 192;
		}
		break;
	case 18:
		stackSize = 0x20000;
		strncpy(name, "SWS_THREAD_TYPE_TOOL", 0x1F);
		break;
	case 19:
		strncpy(name, "SWS_THREAD_TYPE_ANONYMOUS", 0x1F);
		affinity = SwsGetAffinity();
		if (affinity != 0) {
			affinity |= 0x80000;
			if (affinity != 0x80000)
				priority = 192;
		}
		break;
	default:
		break;
	}
	id = sceKernelCreateThread(name, SwMwThreadTrampoline, priority, stackSize, 0,
				   affinity, NULL);
	if (id >= 0) {
		thread->id = id;
		return sceKernelStartThread(id, 0xC, thread);
	}
	return id;
}


/* the manager's error translation: -7..0 map to the manager statuses, anything else to
 * 12001 (, the jump table at ) */
extern "C" int SwMwManagerMapStatus(int status)
{
	switch (status) {
	case 0:
		return 0;
	case -1:
		return 12015;
	case -2:
		return 12003;
	case -3:
		return 13017;
	case -4:
		return 12002;
	case -5:
		return 13003;
	case -6:
		return 13002;
	case -7:
		return 13019;
	default:
		return 12001;
	}
}

/* cancel the activation and the download in flight */
extern "C" int SwMwManagerCancel(void)
{
	int status;

	_sceDtcpIpCancelDownload();
	status = _sceDtcpIpCancelActivation();
	if (status != 0) {
		swMwTrace("[SWMW] Error %d in %s:%d\n", status, SWMW_MANAGER_SOURCE, 2367);
		return SwMwManagerMapStatus(status);
	}
	return 0;
}

/* give a move sink a slot in the device's move table */
extern "C" int SwMwManagerRegisterMoveSink(struct SwMwManagerSinkSlots *slots, int sink)
{
	int i;

	for (i = 0; i < 35; ++i) {
		if (slots->moveSinks[i] == 0) {
			slots->moveSinks[i] = sink;
			return 0;
		}
	}
	return 12008;
}

/* free a move sink's slot in the device's move table */
extern "C" int SwMwManagerUnregisterMoveSink(struct SwMwManagerSinkSlots *slots, int sink)
{
	int i;

	for (i = 0; i < 35; ++i) {
		if (slots->moveSinks[i] == sink) {
			slots->moveSinks[i] = 0;
			return 0;
		}
	}
	return 12008;
}

/* start a session: the support singleton, the content and the manager */
extern "C" int SwMwManagerSessionStart(struct SwMwManagerSinkSlots *slots, int mode)
{
	int status;
	int failed;
	int i;

	if (slots->owner != NULL)
		return 12014;
	slots->owner = (struct SwMwManager *)mode;
	for (i = 0; i < 35; ++i) {
		slots->sinks[i] = 0;
		slots->moveSinks[i] = 0;
	}
	status = SwMwContentSupportCreate((struct SwMwContentSupport **)&slots->support);
	failed = 0;
	if (status != 0) {
		swMwTrace("[SWMW] ERROR in %s:%d\n", SWMW_MANAGER_SOURCE, 284);
		failed = 1;
	}
	if (failed != 0)
		return SwMwManagerMapStatus(status);
	status = ((struct SwMwContentSupport *)slots->support)->createContent(&slots->content,
									      slots);
	failed = 0;
	if (status != 0) {
		swMwTrace("[SWMW] ERROR in %s:%d\n", SWMW_MANAGER_SOURCE, 291);
		failed = 1;
	}
	if (failed != 0)
		return SwMwManagerMapStatus(status);
	status = ((struct SwMwContentSupport *)slots->support)->createManager(&slots->manager);
	failed = 0;
	if (status != 0) {
		swMwTrace("[SWMW] ERROR in %s:%d\n", SWMW_MANAGER_SOURCE, 298);
		failed = 1;
	}
	if (failed == 0)
		return 0;
	status = SwMwManagerMapStatus(status);
	((struct SwMwContentSupport *)slots->support)->releaseContent();
	slots->content = NULL;
	slots->owner = NULL;
	return status;
}

/* whether the device certificate exists: 0 active, 13001 to activate */
extern "C" int SwMwManagerCheckActivation(void)
{
	int activated;
	int status;
	int failed;

	status = _sceDtcpIpCheckActivation(&activated);
	failed = 0;
	if (status != 0) {
		swMwTrace("[SWMW] Error %d in %s:%d\n", status, SWMW_MANAGER_SOURCE, 2385);
		failed = 1;
	}
	if (failed != 0)
		return SwMwManagerMapStatus(status);
	if (activated == 1)
		return 0;
	return 13001;
}

/* the activation's worker state and the thread that runs it */
static struct SwMwManagerActivation g_swMwActivation;
static struct SwMwManagerThread g_swMwActivationThread;

/* wait for a manager thread and delete it */
extern "C" int SwMwManagerJoinThread(struct SwMwManagerThread *thread)
{
	int result;

	result = sceKernelWaitThreadEnd(thread->id, NULL, NULL);
	sceKernelDeleteThread(thread->id);
	return result;
}

/* start the activation's worker thread */
extern "C" int SwMwManagerStartActivation(void)
{
	int status;
	int failed;

	g_swMwActivation.state = 0;
	status = SwMwManagerThreadCreate(&g_swMwActivationThread,
					 SwMwManagerActivationThread,
					 &g_swMwActivation, 0);
	failed = 0;
	if (status != 0) {
		swMwTrace("[SWMW] Error %d in %s:%d\n", status, SWMW_MANAGER_SOURCE, 2317);
		failed = 1;
	}
	if (failed != 0)
		return status;
	return 0;
}

/* the activation's outcome: 12007 while it runs, 12004 if it did not start */
extern "C" int SwMwManagerGetActivationResult(int *result)
{
	int failed;

	if (g_swMwActivation.state == 0)
		return 12007;
	if (g_swMwActivation.state != 1)
		return 12004;
	SwMwManagerJoinThread(&g_swMwActivationThread);
	if (result != NULL)
		*result = g_swMwActivation.result;
	failed = 0;
	if (g_swMwActivation.status != 0) {
		swMwTrace("[SWMW] Error %d in %s:%d\n", g_swMwActivation.status,
			  SWMW_MANAGER_SOURCE, 2340);
		failed = 1;
	}
	if (failed != 0)
		return SwMwManagerMapStatus(g_swMwActivation.status);
	return 0;
}

/* the activation's worker: activate, and on the -3 answer download and import the key
 * bin, then activate again */
extern "C" int SwMwManagerActivationThread(void *argument)
{
	struct SwMwManagerActivation *activation = (struct SwMwManagerActivation *)argument;
	unsigned short port;
	int size;
	unsigned char buffer[612];
	int status;

	activation->state = 0;
	activation->status = _sceDtcpIpActivate(&activation->result);
	if (activation->status == -3) {
		size = 612;
		SwMwCoreGetPort(&port);
		status = _sceDtcpIpDownload(port, buffer, &size);
		if (status >= 0) {
			status = SwMwCoreImportKeyBin(buffer, size);
			if (status == 13002)
				activation->status = -6;
			else if (status != 0)
				activation->status = -7;
			else
				activation->status = _sceDtcpIpActivate(&activation->result);
		} else {
			activation->result = status;
			activation->status = -3;
		}
	}
	activation->state = 1;
	return 0;
}

/* the parameter table's worker: download it and import it */
extern "C" int SwMwManagerParamTblThread(void *argument)
{
	struct SwMwManagerParamTbl *table = (struct SwMwManagerParamTbl *)argument;
	unsigned short port;
	int size;

	size = 612;
	SwMwCoreGetPort(&port);
	table->state = 0;
	table->status = _sceDtcpIpDownload(port, table->data, &size);
	if (table->status >= 0)
		SwMwCoreImportKeyBin(table->data, size);
	table->state = 1;
	return 0;
}

/* the parameter table and the thread that downloads it */
static struct SwMwManagerParamTbl g_swMwParamTbl;
static struct SwMwManagerThread g_swMwParamTblThread;

/* start the parameter table's download in the background */
extern "C" int SwMwManagerDownloadParamTbl(void)
{
	int status;
	int failed;

	swMwTrace("sw mw:SwMwManagerDownloadParamTbl\n");
	g_swMwParamTbl.state = 0;
	status = SwMwManagerThreadCreate(&g_swMwParamTblThread, SwMwManagerParamTblThread,
					 &g_swMwParamTbl, 0);
	failed = 0;
	if (status != 0) {
		swMwTrace("[SWMW] Error %d in %s:%d\n", status, SWMW_MANAGER_SOURCE, 1654);
		failed = 1;
	}
	if (failed != 0)
		return status;
	return 0;
}

/* ensure the manager's session: the parameter table, the manager init, the session start,
 * then the key bin, the started flag and the four records */
extern "C" int SwMwManagerEnsureSession(struct SwMwManager *manager, int mode)
{
	int status;
	int failed;

	if (g_swMwManager == NULL) {
		status = SwMwManagerCheckParamTblDownloaded(mode);
		if (status == 0)
			status = SwMwManagerInit(manager, 0);
		if (status != 0)
			return status;
		g_swMwManager = manager;
	}
	status = SwMwManagerSessionStart(&manager->slots, (int)manager);
	failed = 0;
	if (status != 0) {
		swMwTrace("[SWMW] Error %d in %s:%d\n", status, SWMW_MANAGER_SOURCE, 1257);
		failed = 1;
	}
	if (failed == 0) {
		status = SwMwManagerMarkStarted(&manager->started);
		if (status != 0) {
			swMwTrace("[SWMW] Error %d in %s:%d\n", status, SWMW_MANAGER_SOURCE, 1276);
			failed = 1;
		}
	}
	if (failed == 0) {
		status = SwMwManagerOpenRecordA(&manager->recordA);
		if (status != 12005 && status != 0) {
			swMwTrace("[SWMW] Error %d in %s:%d\n", status, SWMW_MANAGER_SOURCE, 1281);
			failed = 1;
		}
	}
	if (failed == 0) {
		status = SwMwManagerOpenRecordB(&manager->recordB);
		if (status != 12005 && status != 0) {
			swMwTrace("[SWMW] Error %d in %s:%d\n", status, SWMW_MANAGER_SOURCE, 1284);
			failed = 1;
		}
	}
	if (failed == 0 && manager->parameter1 == 0)
		return 0;
	if (failed == 0) {
		status = SwMwManagerOpenRecordC(&manager->recordC);
		if (status != 12005 && status != 0) {
			swMwTrace("[SWMW] Error %d in %s:%d\n", status, SWMW_MANAGER_SOURCE, 1289);
			failed = 1;
		}
	}
	if (failed == 0) {
		status = SwMwManagerOpenRecordD(&manager->recordD);
		if (status != 12005 && status != 0) {
			swMwTrace("[SWMW] Error %d in %s:%d\n", status, SWMW_MANAGER_SOURCE, 1291);
			failed = 1;
		}
	}
	if (failed == 0)
		return 0;
	SwMwManagerClearSlots(&manager->slots);
	if (manager->object != NULL)
		manager->object->close();
	if (manager->keyBin != 0)
		SwMwManagerCloseKeyBin(manager->keyBin);
	if (manager->started != 0)
		SwMwManagerStopStarted(manager->started);
	if (manager->recordA != 0)
		SwMwManagerCloseRecordA(manager->recordA);
	if (manager->recordB != 0)
		SwMwManagerCloseRecordB(manager->recordB);
	if (manager->parameter1 != 0) {
		SwMwManagerCloseRecordC(manager->recordC);
		SwMwManagerCloseRecordD(manager->recordD);
	}
	operator delete(SwMwManagerFree(manager));
	return status;
}

/* tear the manager down: flush the records, close the threads, key bin and slots, cancel
 * the downloads and free the object */
extern "C" int SwMwManagerTeardown(struct SwMwManager *manager)
{
	int status;

	if (manager->object == NULL)
		swMwTrace("[SWMW] Assertion Failed in %s:%d\n", SWMW_MANAGER_SOURCE, 1355);
	if (manager->keyBin == 0)
		swMwTrace("[SWMW] Assertion Failed in %s:%d\n", SWMW_MANAGER_SOURCE, 1356);
	if (manager->keyBin != 0) {
		status = SwMwManagerFlushRecords(manager);
		if (status != 0)
			swMwTrace("[SWMW] Error %d in %s:%d\n", status, SWMW_MANAGER_SOURCE, 1360);
	}
	if (manager->parameter1 != 0) {
		SwMwManagerCloseRecordD(manager->recordD);
		SwMwManagerCloseRecordC(manager->recordC);
	}
	if (manager->recordB != 0)
		SwMwManagerCloseRecordB(manager->recordB);
	if (manager->recordA != 0)
		SwMwManagerCloseRecordA(manager->recordA);
	if (manager->started != 0)
		SwMwManagerStopStarted(manager->started);
	SwMwManagerClearSlots(&manager->slots);
	if (manager->object != NULL)
		manager->object->close();
	if (manager->keyBin != 0)
		SwMwManagerCloseKeyBin(manager->keyBin);
	if (g_swMwParamTbl.state == 0) {
		status = SwMwManagerCancelDownload();
		swMwTrace("sw mw:SwMwManagerCancelDownload err = %d\n", status);
	}
	if (g_swMwParamTbl.state != -1) {
		status = SwMwManagerCheckParamTblDownloaded(0);
		swMwTrace("sw mw:SwMwManagerCheckParamTblDownloaded err = %d\n", status);
	}
	::operator delete(SwMwManagerFree(manager));
	g_swMwManager = NULL;
	return 0;
}

/* write one record through the session */
extern "C" int SwMwManagerWriteRecord(struct SwMwManager *manager, int value, int size)
{
	int status;
	int failed;

	if (manager == NULL)
		swMwTrace("[SWMW] Assertion Failed in %s:%d\n", SWMW_MANAGER_SOURCE, 1454);
	if (manager->object == NULL)
		swMwTrace("[SWMW] Assertion Failed in %s:%d\n", SWMW_MANAGER_SOURCE, 1455);
	status = manager->object->write(value, size);
	failed = 0;
	if (status != 0) {
		swMwTrace("[SWMW] ERROR in %s:%d\n", SWMW_MANAGER_SOURCE, 1458);
		failed = 1;
	}
	if (failed != 0)
		return SwMwStatus(status);
	return 0;
}

/* write one record and mark it done */
extern "C" int SwMwManagerWriteRecordDone(struct SwMwManager *manager, int value, int size,
					  int *done)
{
	int status;

	if (manager->object == NULL)
		swMwTrace("[SWMW] Assertion Failed in %s:%d\n", SWMW_MANAGER_SOURCE, 1432);
	status = manager->object->write(value, size);
	if (status != 0) {
		swMwTrace("[SWMW] ERROR in %s:%d\n", SWMW_MANAGER_SOURCE, 1435);
		return SwMwStatus(status);
	}
	*done = 1;
	return 0;
}

/* exchange a record buffer with the session */
extern "C" int SwMwManagerExchangeRecord(struct SwMwManager *manager, void *buffer,
					 unsigned int size, int *value)
{
	int local;
	int status;
	int failed;

	if (manager == NULL)
		swMwTrace("[SWMW] Assertion Failed in %s:%d\n", SWMW_MANAGER_SOURCE, 1480);
	if (manager->object == NULL)
		swMwTrace("[SWMW] Assertion Failed in %s:%d\n", SWMW_MANAGER_SOURCE, 1481);
	if (size < 0xC10)
		swMwTrace("[SWMW] Assertion Failed in %s:%d\n", SWMW_MANAGER_SOURCE, 1482);
	status = manager->object->exchange(8, buffer, &local, manager);
	failed = 0;
	if (status != 0) {
		swMwTrace("[SWMW] ERROR in %s:%d\n", SWMW_MANAGER_SOURCE, 1488);
		failed = 1;
	}
	if (failed != 0)
		return SwMwStatus(status);
	*value = local;
	return 0;
}

/* flush the session's records into the key bin */
extern "C" int SwMwManagerFlushRecords(struct SwMwManager *manager)
{
	unsigned char *buffer;
	int value;
	int status;
	int failed;

	buffer = (unsigned char *)malloc(0x1000);
	failed = 0;
	if (buffer == NULL) {
		swMwTrace("[SWMW] ERROR in %s:%d\n", SWMW_MANAGER_SOURCE, 1546);
		failed = 1;
	}
	if (failed != 0) {
		status = 12008;
	} else {
		status = SwMwManagerExchangeRecord(manager, buffer, 4096, &value);
		failed = 0;
		if (status != 0) {
			swMwTrace("[SWMW] Error %d in %s:%d\n", status,
				  SWMW_MANAGER_SOURCE, 1549);
			failed = 1;
		}
		if (failed == 0) {
			status = SwMwCoreRecordWrite(manager->keyBin, buffer, value, 3);
			failed = 0;
			if (status != 0) {
				swMwTrace("[SWMW] Error %d in %s:%d\n", status,
					  SWMW_MANAGER_SOURCE, 1554);
				failed = 1;
			}
		}
		if (buffer != NULL)
			free(buffer);
	}
	return status;
}

/* create the manager: its base, the key bin, the certificate descriptor's template and
 * device certificate, then the session, the init and the parameter table */
extern "C" int SwMwManagerCreate(struct SwMwManager **out, const int *config,
				 struct SwMwManagerCertificate *certificate, int argument)
{
	struct SwMwManager *manager;
	int status;
	int failed;
	int type;
	int i;
	int j;

	manager = (struct SwMwManager *)::operator new(sizeof(struct SwMwManager),
						       std::nothrow);
	if (manager != NULL)
		manager = SwMwManagerBaseConstruct(manager);
	failed = 0;
	if (manager == NULL) {
		swMwTrace("[SWMW] ERROR in %s:%d\n", SWMW_MANAGER_SOURCE, 1089);
		failed = 1;
	}
	if (failed != 0)
		return 12008;
	manager->parameter0 = config[0];
	manager->parameter1 = config[1];
	g_swMwManagerConfig = config[2];
	if (config[3] != 0)
		SwMwCoreInitKey();
	status = SwMwCoreKeyBinCreate(&manager->keyBin);
	failed = 0;
	if (status != 0) {
		swMwTrace("[SWMW] Error %d in %s:%d\n", status, SWMW_MANAGER_SOURCE, 1101);
		failed = 1;
	}
	type = 0;
	if (failed == 0 && certificate != NULL)
		type = certificate->type;
	if (failed == 0 && type > 2) {
		if (type <= 3) {
			if (certificate->device[0] != 0 || certificate->device[1] != 0 ||
			    certificate->device[2] != 0) {
				if (certificate != NULL) {
					status = sceRegMgrSetKeyBin("/CONFIG/DTCPIP", "devcert",
								   certificate->device, 3);
					failed = 0;
					if (status < 0) {
						swMwTrace("[SWMW] ERROR in %s:%d\n",
							  SWMW_MANAGER_SOURCE, 1149);
						failed = 1;
					}
					if (failed == 0) {
						status = SwMwCoreKeyBinWrite(manager->keyBin,
									     certificate, argument);
						if (status != 12005 && status != 0) {
							swMwTrace("[SWMW] Error %d in %s:%d\n",
								  status, SWMW_MANAGER_SOURCE, 1152);
							failed = 1;
						}
					}
				}
			} else {
				status = sceRegMgrGetKeyBin("/CONFIG/DTCPIP", "devcert",
							    certificate->device, 3);
				failed = 0;
				if (status < 0) {
					swMwTrace("[SWMW] ERROR in %s:%d\n",
						  SWMW_MANAGER_SOURCE, 1130);
					failed = 1;
				}
				for (i = 0; i < 3; ++i) {
					if (certificate->device[i] != 0)
						break;
				}
				if (i == 3) {
					status = 13001;
					failed = 1;
				}
				if (failed == 0) {
					certificate->type = 3;
					certificate->templatePtr = g_swMwCertificateTemplate;
					status = SwMwCoreKeyBinWrite(manager->keyBin, certificate, 140);
					if (status != 12005 && status != 0) {
						swMwTrace("[SWMW] Error %d in %s:%d\n", status,
							  SWMW_MANAGER_SOURCE, 1144);
						failed = 1;
					}
				}
			}
		}
	} else if (failed == 0 && type != 0) {
		status = 12003;
		failed = 1;
	} else if (failed == 0) {
		status = sceRegMgrGetKeyBin("/CONFIG/DTCPIP", "devcert", certificate->device, 3);
		failed = 0;
		if (status < 0) {
			swMwTrace("[SWMW] ERROR in %s:%d\n", SWMW_MANAGER_SOURCE, 1115);
			failed = 1;
		}
		for (j = 0; j < 3; ++j) {
			if (certificate->device[j] != 0)
				break;
		}
		if (j == 3) {
			status = 13001;
			failed = 1;
		}
	}
	if (failed == 0) {
		status = SwMwSessionInit(manager);
		failed = 0;
		if (status != 0) {
			swMwTrace("[SWMW] ERROR in %s:%d\n", SWMW_MANAGER_SOURCE, 1171);
			failed = 1;
		}
	}
	if (failed == 0) {
		status = manager->object->start();
		failed = 0;
		if (status != 0) {
			swMwTrace("[SWMW] ERROR in %s:%d\n", SWMW_MANAGER_SOURCE, 1176);
			failed = 1;
		}
	}
	if (failed == 0) {
		g_swMwParamTbl.state = -1;
		status = SwMwManagerInit(manager, 1);
		if (status != 0) {
			if (status == 13002 || status == 13017 || status == 13018 ||
			    status == 13019)
				status = SwMwManagerDownloadParamTbl();
		} else {
			g_swMwManager = manager;
		}
		if (status != 0) {
			swMwTrace("[SWMW] Error %d in %s:%d\n", status,
				  SWMW_MANAGER_SOURCE, 1194);
			failed = 1;
		}
	}
	if (failed == 0) {
		*out = manager;
		return 0;
	}
	status = SwMwStatus(status);
	if (manager->object != NULL)
		manager->object->close();
	if (manager->keyBin != 0)
		SwMwManagerCloseKeyBin(manager->keyBin);
	SwMwManagerStopStarted(manager->started);
	SwMwManagerCloseRecordA(manager->recordA);
	SwMwManagerCloseRecordB(manager->recordB);
	if (manager->parameter1 != 0) {
		SwMwManagerCloseRecordC(manager->recordC);
		SwMwManagerCloseRecordD(manager->recordD);
	}
	::operator delete(SwMwManagerFree(manager));
	return status;
}

/* the SWS core's SRM update callback (vtable 's +0x18 slot): trace the
 * address and size, then flush the manager's records */
extern "C" int SwMwManagerSrmUpdated(struct SwMwManagerSinkSlots *device, struct SwMwUri *uri,
				     int unused, int size)
{
	int status;
	struct SwMwUriText text;

	SwMwUriFormatText(&text, uri);
	swMwTrace("sw mw:SINK SRM UPDATED: %s, srm size = %d\n", SwMwUriTextGet(&text), size);
	SwMwUriDone(&text);
	status = SwMwManagerFlushRecords(device->owner);
	if (status != 0) {
		swMwTrace("[SWMW] Error %d in %s:%d\n", status, SWMW_MANAGER_SOURCE, 476);
		status = 1;
	}
	return status;
}

/* compare the session's records with the key bin's and rewrite it when they differ
 * */
extern "C" int SwMwManagerSyncKeyBin(struct SwMwManager *manager)
{
	unsigned char *record;
	unsigned char *stored;
	unsigned int size;
	int storedSize;
	int status;
	int failed;

	record = (unsigned char *)malloc(0x1000);
	failed = 0;
	if (record == NULL) {
		swMwTrace("[SWMW] ERROR in %s:%d\n", SWMW_MANAGER_SOURCE, 1795);
		failed = 1;
	}
	if (failed != 0)
		return 12008;
	stored = (unsigned char *)malloc(0x1000);
	failed = 0;
	if (stored == NULL) {
		swMwTrace("[SWMW] ERROR in %s:%d\n", SWMW_MANAGER_SOURCE, 1798);
		failed = 1;
	}
	if (failed != 0)
		return 12008;
	status = SwMwManagerExchangeRecord((struct SwMwManager *)(void *)manager->keyBin,
					   record, 0x1000, (int *)&size);
	failed = 0;
	if (status != 0) {
		swMwTrace("[SWMW] Error %d in %s:%d\n", status, SWMW_MANAGER_SOURCE, 1801);
		failed = 1;
	}
	if (failed == 0) {
		status = SwMwCoreKeyBinRead(manager->keyBin, stored, 0x1000, &storedSize);
		failed = 0;
		if (status != 0) {
			swMwTrace("[SWMW] Error %d in %s:%d\n", status,
				  SWMW_MANAGER_SOURCE, 1804);
			failed = 1;
		}
		if (failed == 0 && (size != (unsigned int)storedSize ||
				    memcmp(record, stored, size) != 0)) {
			status = SwMwCoreRecordWrite(manager->keyBin, record, (int)size, 2);
			failed = 0;
			if (status != 0) {
				swMwTrace("[SWMW] Error %d in %s:%d\n", status,
					  SWMW_MANAGER_SOURCE, 1808);
				failed = 1;
			}
		}
	}
	if (record != NULL)
		free(record);
	if (stored != NULL)
		free(stored);
	return status;
}

extern "C" {
int SwModNsCheckerIsInterfaceConnected(int checker);
int SwModNsCheckerSetState(int checker, int connected, int valid);
int SwMwMoveListGet(int store, struct SwMwMoveRecord **records, unsigned int *count);
int SwMwMoveListFree(int store, struct SwMwMoveRecord *records);
int SwMwMoveRecordAppend(int store, const struct SwMwMoveRecord *record);
int SwMwMoveListClear(int store);
int SwMwSourceResumeListGet(int store, struct SwMwMoveRecord **records, unsigned int *count);
int SwMwSourceResumeListFree(int store, struct SwMwMoveRecord *records);
int SwMwSourceResumeAppend(int store, const struct SwMwMoveRecord *record);
int SwMwSourceResumeClear(int store);
int SwMwLabelStoreSet(int store, int label, int status);
int SwMwLabelStoreClear(int store);
int SwMwSinkGetUriState(int sink);
void SwMwSinkSetStatus(int sink, int status);
}

/* return the active process-wide manager instance */
extern "C" struct SwMwManager *SwMwManagerGetInstance(void)
{
	return g_swMwManager;
}

/* return the manager's recordA handle */
extern "C" int SwMwManagerGetRecordA(struct SwMwManager *manager)
{
	return manager->recordA;
}

/* return the global manager configuration word */
extern "C" int SwMwManagerGetConfig(void)
{
	return g_swMwManagerConfig;
}

/* cancel download wrapper */
extern "C" int SwMwManagerCancelDownloadWrap(void)
{
	return SwMwManagerCancelDownload();
}

/* unsupported operation stub returning 12014 */
extern "C" int SwMwManagerUnsupported(void)
{
	return 12014;
}

/* update the device SRM and flush key-bin records */
extern "C" int SwMwManagerSetSrm(struct SwMwManager *manager, const void *srm, int size)
{
	int status;
	int flushStatus;
	int failed;

	if (manager == NULL)
		swMwTrace("[SWMW] Assertion Failed in %s:%d\n", SWMW_MANAGER_SOURCE, 1512);
	if (manager->object == NULL)
		swMwTrace("[SWMW] Assertion Failed in %s:%d\n", SWMW_MANAGER_SOURCE, 1513);
	status = manager->object->setSrm(srm, (size_t)size);
	if (status != 0 && status != 1015) {
		swMwTrace("[SWMW] Error %d in %s:%d\n", status, SWMW_MANAGER_SOURCE, 1518);
		return SwMwStatus(status);
	}
	flushStatus = SwMwManagerFlushRecords(manager);
	failed = 0;
	if (flushStatus != 0) {
		swMwTrace("[SWMW] Error %d in %s:%d\n", flushStatus, SWMW_MANAGER_SOURCE, 1525);
		failed = 1;
	}
	if (failed == 0)
		return 0;
	return flushStatus;
}

/* trigger key re-initialization */
extern "C" int SwMwManagerInitKey(int device)
{
	(void)device;
	SwMwCoreInitKey();
	return 0;
}

/* no-op manager callback returning 0 */
extern "C" int SwMwManagerNoop(void)
{
	return 0;
}

/* current RTC tick converted to milliseconds */
extern "C" unsigned int SwMwManagerGetTimeMs(void)
{
	SceRtcTick tick;

	sceRtcGetCurrentTick(&tick);
	return (unsigned int)(tick.tick / 1000ULL);
}

/* notify the content object when the network interface is disconnected */
extern "C" int SwMwManagerSlotsOnNetworkLost(struct SwMwManagerSinkSlots *slots)
{
	if (slots->content != NULL)
		((struct SwMwManagerContentInterface *)slots->content)->onNetworkDisconnected();
	return 0;
}

/* check network interface connectivity and notify slots on disconnect */
extern "C" int SwMwManagerCheckNetwork(struct SwMwManager *manager)
{
	if (manager != NULL && manager->started != 0 &&
	    SwModNsCheckerIsInterfaceConnected(manager->started) == 0)
		SwMwManagerSlotsOnNetworkLost(&manager->slots);
	return 0;
}

/* periodic keepalive: poll network connectivity every 30 seconds */
extern "C" int SwMwDeviceKeepalive(struct SwMwManager *manager)
{
	unsigned int nowMs;

	nowMs = SwMwManagerGetTimeMs();
	if (nowMs < manager->lastNetCheckMs || nowMs - manager->lastNetCheckMs > 30000U) {
		manager->lastNetCheckMs = nowMs;
		SwMwManagerCheckNetwork(manager);
	}
	return 0;
}

/* override network checker state */
extern "C" int SwMwManagerSetNetworkState(struct SwMwManager *manager, int connected, int valid)
{
	if (SwModNsCheckerSetState(manager->started, connected, valid) != 0)
		return 12014;
	return 0;
}

/* record a label status notification on recordB */
extern "C" int SwMwCoreNotifyLabel(struct SwMwManager *manager, int label, int status)
{
	if (manager->recordB != 0 && label != -1 &&
	    SwMwLabelStoreSet(manager->recordB, label, status) != 0)
		return 12007;
	return 0;
}

/* load the sink or source resume record list */
extern "C" int SwMwManagerStartResumeList(struct SwMwManager *manager, int isSink)
{
	int status;

	if (isSink != 0) {
		if (manager->sinkResumeList != NULL)
			return 12004;
		status = SwMwMoveListGet(manager->recordD, &manager->sinkResumeList,
					 &manager->sinkResumeCount);
		if (status != 0)
			return status;
	} else {
		if (manager->sourceResumeList != NULL)
			return 12004;
		status = SwMwSourceResumeListGet(manager->recordC, &manager->sourceResumeList,
						 &manager->sourceResumeCount);
		if (status != 0)
			return status;
	}
	return 0;
}

/* return the first or next resume record after contentId */
extern "C" int SwMwManagerGetResumeData(struct SwMwManager *manager, int isSink, int contentId,
					struct SwMwMoveRecord *out)
{
	unsigned int index;

	if (isSink != 0) {
		if (out == NULL)
			return 12003;
		if (manager->sinkResumeCount == 0)
			return 12016;
		if (manager->sinkResumeList == NULL)
			return 12004;
		if (contentId != 0) {
			index = 0;
			while (index < manager->sinkResumeCount) {
				if (manager->sinkResumeList[index].requested == contentId) {
					++index;
					break;
				}
				++index;
			}
			if (index == manager->sinkResumeCount)
				return 12016;
		} else {
			index = 0;
		}
		memcpy(out, &manager->sinkResumeList[index], sizeof(*out));
		swMwTrace("sw mw:GetSinkResumeData contentID=%d kxmLabel=0x%x resumeId=%d\n",
			  out->requested, out->label, out->id);
	} else {
		if (out == NULL)
			return 12003;
		if (manager->sourceResumeCount == 0)
			return 12016;
		if (manager->sourceResumeList == NULL)
			return 12004;
		if (contentId != 0) {
			index = 0;
			while (index < manager->sourceResumeCount) {
				if (manager->sourceResumeList[index].requested == contentId) {
					++index;
					break;
				}
				++index;
			}
			if (index == manager->sourceResumeCount)
				return 12016;
		} else {
			index = 0;
		}
		memcpy(out, &manager->sourceResumeList[index], sizeof(*out));
		swMwTrace("sw mw:GetSourceResumeData contentID=%d kxmLabel=0x%x resumeId=%d\n",
			  out->requested, out->label, out->id);
	}
	return 0;
}

/* release the loaded sink or source resume record list */
extern "C" int SwMwManagerEndResumeList(struct SwMwManager *manager, int isSink)
{
	int status;

	if (isSink != 0) {
		manager->sinkResumeCount = 0;
		if (manager->sinkResumeList != NULL) {
			status = SwMwMoveListFree(manager->recordD, manager->sinkResumeList);
			if (status != 0)
				return status;
			manager->sinkResumeList = NULL;
		}
	} else {
		manager->sourceResumeCount = 0;
		if (manager->sourceResumeList != NULL) {
			status = SwMwSourceResumeListFree(manager->recordC,
							  manager->sourceResumeList);
			if (status != 0)
				return status;
			manager->sourceResumeList = NULL;
		}
	}
	return 0;
}

/* append/clear resume records and label notifications */
extern "C" int SwMwManagerAddSinkResumeData(struct SwMwManager *manager,
					    const struct SwMwMoveRecord *record)
{
	int status = SwMwMoveRecordAppend(manager->recordD, record);

	return status != 0 ? status : 0;
}

extern "C" int SwMwManagerClearSinkResumeData(struct SwMwManager *manager)
{
	int status = SwMwMoveListClear(manager->recordD);

	return status != 0 ? status : 0;
}

extern "C" int SwMwManagerAddSourceResumeData(struct SwMwManager *manager,
					      const struct SwMwMoveRecord *record)
{
	int status = SwMwSourceResumeAppend(manager->recordC, record);

	return status != 0 ? status : 0;
}

extern "C" int SwMwManagerClearSourceResumeData(struct SwMwManager *manager)
{
	int status = SwMwSourceResumeClear(manager->recordC);

	return status != 0 ? status : 0;
}

extern "C" int SwMwManagerNotifyLabel(struct SwMwManager *manager, int label, int statusVal)
{
	int status = SwMwLabelStoreSet(manager->recordB, label, statusVal);

	return status != 0 ? status : 0;
}

extern "C" int SwMwManagerClearLabels(struct SwMwManager *manager)
{
	int status = SwMwLabelStoreClear(manager->recordB);

	return status != 0 ? status : 0;
}

/* SWS sink authentication and move callbacks (vtable ) */
extern "C" void SwMwManagerOnSinkAuthSuccess(struct SwMwManagerSinkSlots *device,
					     struct SwMwUri *uri, struct SwMwUriText *info,
					     int authId)
{
	struct SwMwUriText text;
	int i;

	SwMwUriFormatText(&text, uri);
	swMwTrace("sw mw:SINK AUTH SUCCESS: %s, %s, authid=%d\n",
		  SwMwUriTextGet(&text), SwMwUriTextGet(info), authId);
	SwMwUriDone(&text);
	for (i = 0; i < 35; ++i) {
		if (device->sinks[i] != 0 && SwMwSinkGetUriState(device->sinks[i]) == authId) {
			SwMwSinkSetStatus(device->sinks[i], SwMwStatus(0));
			break;
		}
	}
}

extern "C" void SwMwManagerOnSinkAuthFailed(struct SwMwManagerSinkSlots *device,
					    struct SwMwUri *uri, int authId, int error)
{
	struct SwMwUriText text;
	int i;

	SwMwUriFormatText(&text, uri);
	swMwTrace("sw mw:SINK AUTH FAILED: %s, error = %d, authid=%d\n",
		  SwMwUriTextGet(&text), error, authId);
	SwMwUriDone(&text);
	for (i = 0; i < 35; ++i) {
		if (device->sinks[i] != 0 && SwMwSinkGetUriState(device->sinks[i]) == authId) {
			SwMwSinkSetStatus(device->sinks[i], SwMwStatus(error));
			break;
		}
	}
}

extern "C" void SwMwManagerOnSinkSrmTxFailed(struct SwMwManagerSinkSlots *device,
					     struct SwMwUri *uri, int error)
{
	struct SwMwUriText text;

	(void)device;
	SwMwUriFormatText(&text, uri);
	swMwTrace("sw mw:SINK SRM TXFAILED: %s, error = %d\n", SwMwUriTextGet(&text), error);
	SwMwUriDone(&text);
}

extern "C" void SwMwManagerOnMoveAuthSucceeded(struct SwMwManagerSinkSlots *device,
					       struct SwMwUri *uri, struct SwMwUriText *info,
					       int kxmLabel, int authId)
{
	struct SwMwUriText text;
	unsigned char labelByte;
	int i;

	labelByte = (unsigned char)kxmLabel;
	SwMwUriFormatText(&text, uri);
	swMwTrace("sw mw:Sink MoveAuthenticationSucceeded: %s, %s, kxm = 0x%x, authid=%d\n",
		  SwMwUriTextGet(&text), SwMwUriTextGet(info), labelByte, authId);
	SwMwUriDone(&text);
	for (i = 0; i < 35; ++i) {
		struct SwMwMoveSink *sink = (struct SwMwMoveSink *)(uintptr_t)device->moveSinks[i];

		if (sink != NULL && SwMwMoveSinkGetAuthId(sink) == authId) {
			SwMwMoveSinkOnAuthResult(sink, 0, labelByte);
			break;
		}
	}
}

extern "C" void SwMwManagerOnMoveAuthFailed(struct SwMwManagerSinkSlots *device,
					    struct SwMwUri *uri, int authId, int error)
{
	struct SwMwUriText text;
	int i;

	SwMwUriFormatText(&text, uri);
	swMwTrace("sw mw:Sink MoveAuthenticationFailed: %s, error = %d, authid=%d\n",
		  SwMwUriTextGet(&text), error, authId);
	SwMwUriDone(&text);
	for (i = 0; i < 35; ++i) {
		struct SwMwMoveSink *sink = (struct SwMwMoveSink *)(uintptr_t)device->moveSinks[i];

		if (sink != NULL && SwMwMoveSinkGetAuthId(sink) == authId) {
			SwMwMoveSinkOnAuthResult(sink, SwMwStatus(error), 0);
			break;
		}
	}
}

extern "C" void SwMwManagerOnMoveFinalizeAccepted(struct SwMwManagerSinkSlots *device,
						  struct SwMwUri *uri, int kxmLabel)
{
	struct SwMwUriText text;
	unsigned char labelByte;
	int i;

	labelByte = (unsigned char)kxmLabel;
	SwMwUriFormatText(&text, uri);
	swMwTrace("sw mw:Sink MoveFinalizeAcceptedReceived: %s, kxm_label = 0x%x\n",
		  SwMwUriTextGet(&text), labelByte);
	SwMwUriDone(&text);
	for (i = 0; i < 35; ++i) {
		struct SwMwMoveSink *sink = (struct SwMwMoveSink *)(uintptr_t)device->moveSinks[i];

		if (sink != NULL && SwMwMoveSinkGetKxmLabel(sink) == labelByte) {
			SwMwMoveSinkOnFinalizeResult(sink, 0);
			break;
		}
	}
}

extern "C" void SwMwManagerOnMoveFinalizeFailed(struct SwMwManagerSinkSlots *device,
						struct SwMwUri *uri, int kxmLabel, int error)
{
	struct SwMwUriText text;
	unsigned char labelByte;
	int i;

	labelByte = (unsigned char)kxmLabel;
	SwMwUriFormatText(&text, uri);
	swMwTrace("sw mw:Sink MoveFinalizeFailed: %s, kxm_label = 0x%x, error = %d\n",
		  SwMwUriTextGet(&text), labelByte, error);
	SwMwUriDone(&text);
	for (i = 0; i < 35; ++i) {
		struct SwMwMoveSink *sink = (struct SwMwMoveSink *)(uintptr_t)device->moveSinks[i];

		if (sink != NULL && SwMwMoveSinkGetKxmLabel(sink) == labelByte) {
			SwMwMoveSinkOnFinalizeResult(sink, SwMwStatus(error));
			break;
		}
	}
}

extern "C" void SwMwManagerOnMoveCompleteAccepted(struct SwMwManagerSinkSlots *device,
						  struct SwMwUri *uri, int kxmLabel)
{
	struct SwMwUriText text;
	unsigned char labelByte;
	int i;

	labelByte = (unsigned char)kxmLabel;
	SwMwUriFormatText(&text, uri);
	swMwTrace("sw mw:Sink MoveCompleteAcceptedReceived: %s, kxm_label = 0x%x\n",
		  SwMwUriTextGet(&text), labelByte);
	SwMwUriDone(&text);
	for (i = 0; i < 35; ++i) {
		struct SwMwMoveSink *sink = (struct SwMwMoveSink *)(uintptr_t)device->moveSinks[i];

		if (sink != NULL && SwMwMoveSinkGetKxmLabel(sink) == labelByte) {
			SwMwMoveSinkOnCompleteResult(sink, 0);
			break;
		}
	}
}

extern "C" void SwMwManagerOnMoveCompleteFailed(struct SwMwManagerSinkSlots *device,
						struct SwMwUri *uri, int kxmLabel, int error)
{
	struct SwMwUriText text;
	unsigned char labelByte;
	int i;

	labelByte = (unsigned char)kxmLabel;
	SwMwUriFormatText(&text, uri);
	swMwTrace("sw mw:Sink MoveCompleteFailed: %s, kxm_label = 0x%x, error = %d\n",
		  SwMwUriTextGet(&text), labelByte, error);
	SwMwUriDone(&text);
	for (i = 0; i < 35; ++i) {
		struct SwMwMoveSink *sink = (struct SwMwMoveSink *)(uintptr_t)device->moveSinks[i];

		if (sink != NULL && SwMwMoveSinkGetKxmLabel(sink) == labelByte) {
			SwMwMoveSinkOnCompleteResult(sink, SwMwStatus(error));
			break;
		}
	}
}

extern "C" void SwMwManagerOnMoveCancelReceived(struct SwMwManagerSinkSlots *device,
						struct SwMwUri *uri, int kxmLabel)
{
	struct SwMwUriText text;
	unsigned char labelByte;
	int i;

	labelByte = (unsigned char)kxmLabel;
	SwMwUriFormatText(&text, uri);
	swMwTrace("sw mw:Sink MoveCancelReceived: %s, kxm_label = 0x%x\n",
		  SwMwUriTextGet(&text), labelByte);
	SwMwUriDone(&text);
	for (i = 0; i < 35; ++i) {
		struct SwMwMoveSink *sink = (struct SwMwMoveSink *)(uintptr_t)device->moveSinks[i];

		if (sink != NULL && SwMwMoveSinkGetKxmLabel(sink) == labelByte) {
			SwMwMoveSinkOnCancel(sink);
			break;
		}
	}
}

/* register/unregister standard sink slots */
extern "C" int SwMwManagerRegisterSink(struct SwMwManagerSinkSlots *slots, int sink)
{
	int i;

	for (i = 0; i < 35; ++i) {
		if (slots->sinks[i] == 0) {
			slots->sinks[i] = sink;
			return 0;
		}
	}
	return 12008;
}

extern "C" int SwMwManagerUnregisterSink(struct SwMwManagerSinkSlots *slots, int sink)
{
	int i;

	for (i = 0; i < 35; ++i) {
		if (slots->sinks[i] == sink) {
			slots->sinks[i] = 0;
			return 0;
		}
	}
	return 12008;
}

/* accessors for the slots' SWS content and manager objects */
extern "C" void *SwMwManagerSlotsContent(struct SwMwManagerSinkSlots *slots)
{
	return slots->content;
}

extern "C" void *SwMwManagerSlotsManager(struct SwMwManagerSinkSlots *slots)
{
	return slots->manager;
}

/* map _sceDtcpIpDownload error codes to middleware status */
extern "C" int SwMwManagerMapDownloadStatus(int status)
{
	switch (status) {
	case 0:
		return 0;
	case -7:
		return 12002;
	case -6:
		return 12003;
	case -5:
		return 12015;
	default:
		return 13017;
	}
}

/* filter key-manager status codes for session init */
extern "C" int SwMwManagerFilterKeyStatus(int status)
{
	switch (status) {
	case 0:
		return 0;
	case 13001:
	case 13002:
	case 13003:
	case 13004:
	case 13005:
	case 13008:
	case 13009:
	case 13011:
	case 13012:
	case 13017:
	case 13018:
	case 13019:
		return status;
	default:
		return 12001;
	}
}

static void SwMwManagerSlotsDestroy(struct SwMwManagerSinkSlots *slots)
{
	slots->table = NULL;
}

static void SwMwManagerSlotsDispose(struct SwMwManagerSinkSlots *slots)
{
	SwMwManagerSlotsDestroy(slots);
	::operator delete(slots);
}

static void SwMwManagerSlotsLegacyAuthNoop(void)
{
}

extern "C" int SwMwCoreNotifyDevice(int device, int value);

static int SwMwManagerSlotsIsValidConn(struct SwMwManagerSinkSlots *slots, int sock)
{
	if (slots->owner == NULL)
		return 0;
	return SwMwCoreNotifyDevice((int)(uintptr_t)slots->owner, sock) != 0;
}

/* observer callback table for SwMwManagerSinkSlots (16 slots) */
static void *g_swMwManagerSlotsVtable[16] = {
	(void *)SwMwManagerSlotsDestroy,
	(void *)SwMwManagerSlotsDispose,
	(void *)SwMwManagerSlotsLegacyAuthNoop,
	(void *)SwMwManagerSlotsLegacyAuthNoop,
	(void *)SwMwManagerOnSinkSrmTxFailed,
	(void *)SwMwManagerSlotsIsValidConn,
	(void *)SwMwManagerSrmUpdated,
	(void *)SwMwManagerOnMoveAuthSucceeded,
	(void *)SwMwManagerOnMoveAuthFailed,
	(void *)SwMwManagerOnMoveFinalizeAccepted,
	(void *)SwMwManagerOnMoveFinalizeFailed,
	(void *)SwMwManagerOnMoveCompleteAccepted,
	(void *)SwMwManagerOnMoveCompleteFailed,
	(void *)SwMwManagerOnMoveCancelReceived,
	(void *)SwMwManagerOnSinkAuthSuccess,
	(void *)SwMwManagerOnSinkAuthFailed,
};

extern "C" void _ZN17SwAkeObserverBaseC2Ev(void *self);

/* the sink-slots base constructor: the observer vptr and a null owner */
extern "C" void *SwMwManagerSinkSlotsConstruct(struct SwMwManagerSinkSlots *slots)
{
	_ZN17SwAkeObserverBaseC2Ev(slots);
	slots->table = g_swMwManagerSlotsVtable;
	slots->owner = NULL;
	return slots;
}

/* construct and tear down the SwMwManager base fields */
extern "C" struct SwMwManager *SwMwManagerBaseConstruct(struct SwMwManager *manager)
{
	memset(manager, 0, sizeof(*manager));
	manager->slots.table = g_swMwManagerSlotsVtable;
	return manager;
}

extern "C" struct SwMwManager *SwMwManagerFree(struct SwMwManager *manager)
{
	manager->slots.table = NULL;
	return manager;
}

/* clear the manager's sink slots and release content/manager objects */
extern "C" int SwMwManagerClearSlots(void *slotsPtr)
{
	struct SwMwManagerSinkSlots *slots = (struct SwMwManagerSinkSlots *)slotsPtr;
	struct SwMwContentSupport *support;

	if (slots->owner == NULL)
		return 12014;
	slots->owner = NULL;
	support = (struct SwMwContentSupport *)slots->support;
	if (support != NULL) {
		if (support->releaseManager() != 0)
			swMwTrace("[SWMW] Assertion Failed in %s:%d\n", SWMW_MANAGER_SOURCE, 323);
		slots->content = NULL;
		if (support->releaseContent() != 0)
			swMwTrace("[SWMW] Assertion Failed in %s:%d\n", SWMW_MANAGER_SOURCE, 327);
		slots->manager = NULL;
	}
	slots->support = NULL;
	return 0;
}

/* check whether the background param_tbl download completed */
extern "C" int SwMwManagerCheckParamTblDownloaded(int mode)
{
	int *outStatus = (int *)(uintptr_t)mode;

	if (g_swMwParamTbl.state == 0)
		return 12007;
	if (g_swMwParamTbl.state != 1)
		return 12004;
	SwMwManagerJoinThread(&g_swMwParamTblThread);
	if (outStatus != NULL)
		*outStatus = g_swMwParamTbl.status;
	g_swMwParamTbl.state = 0xFF;
	if (g_swMwParamTbl.status >= 0)
		return 0;
	return SwMwManagerMapDownloadStatus(g_swMwParamTbl.status);
}

/* cancel an in-flight parameter table download */
extern "C" int SwMwManagerCancelDownload(void)
{
	int status;

	if (g_swMwParamTbl.state != 0)
		return 0;
	status = _sceDtcpIpCancelDownload();
	if (status >= 0)
		return 0;
	return SwMwManagerMapDownloadStatus(status);
}

/* load keybin blocks and initialize the session's records */
extern "C" int SwMwManagerInit(struct SwMwManager *manager, int mode)
{
	void *buffer;
	int status;
	int size = 0;
	int dirty = 0;

	buffer = malloc(0x1000u);
	if (buffer == NULL) {
		swMwTrace("[SWMW] ERROR in %s:%d\n", SWMW_MANAGER_SOURCE, 1740);
		return 12008;
	}
	status = SwMwCoreKeyBinReadBlock(manager->keyBin, buffer, 0x1000, &size);
	if (status == 13016) {
		if (mode != 0) {
			swMwTrace("sw mw:DownloadParamTbl in background\n");
			SwMwManagerDownloadParamTbl();
		}
		status = 0;
	}
	if (status != 0) {
		swMwTrace("[SWMW] Error %d in %s:%d\n", status, SWMW_MANAGER_SOURCE, 1750);
		status = SwMwManagerFilterKeyStatus(status);
	} else {
		status = SwMwManagerWriteRecordDone(manager, (int)(uintptr_t)buffer, size, &dirty);
		if (status != 0) {
			swMwTrace("[SWMW] Error %d in %s:%d\n", status, SWMW_MANAGER_SOURCE, 1756);
		} else {
			int writeStatus = 0;

			if (dirty != 0) {
				writeStatus = SwMwCoreKeyBinWriteBlock(manager->keyBin, buffer,
								       size);
				if (writeStatus != 0) {
					swMwTrace("[SWMW] Error %d in %s:%d\n", writeStatus,
						  SWMW_MANAGER_SOURCE, 1760);
					status = SwMwManagerFilterKeyStatus(writeStatus);
				}
			}
			if (writeStatus == 0) {
				writeStatus = SwMwCoreKeyBinRead(manager->keyBin, buffer, 0x1000,
								 &size);
				if (writeStatus != 0) {
					swMwTrace("[SWMW] Error %d in %s:%d\n", writeStatus,
						  SWMW_MANAGER_SOURCE, 1767);
					status = SwMwManagerFilterKeyStatus(writeStatus);
				} else {
					status = SwMwManagerWriteRecord(manager,
									(int)(uintptr_t)buffer,
									size);
					if (status != 0)
						swMwTrace("[SWMW] Error %d in %s:%d\n", status,
							  SWMW_MANAGER_SOURCE, 1772);
				}
			}
		}
	}
	free(buffer);
	return status;
}

/* SWS core accessors on SwMwManager */
extern "C" void *SwMwCoreContent(int device)
{
	struct SwMwManager *manager = (struct SwMwManager *)(uintptr_t)device;

	return SwMwManagerSlotsContent(&manager->slots);
}

extern "C" int SwMwCoreContentManager(int device)
{
	struct SwMwManager *manager = (struct SwMwManager *)(uintptr_t)device;

	return (int)(uintptr_t)SwMwManagerSlotsManager(&manager->slots);
}

extern "C" int SwMwCoreMoveManager(int device)
{
	struct SwMwManager *manager = (struct SwMwManager *)(uintptr_t)device;

	return manager->recordD;
}

extern "C" int SwMwCoreDataLabel(int device)
{
	struct SwMwManager *manager = (struct SwMwManager *)(uintptr_t)device;

	return manager->recordB;
}

extern "C" int SwMwCoreRegisterSink(int device, void *sink)
{
	struct SwMwManager *manager = (struct SwMwManager *)(uintptr_t)device;

	return SwMwManagerRegisterSink(&manager->slots, (int)(uintptr_t)sink);
}

extern "C" void SwMwCoreUnregisterSink(int device, void *sink)
{
	struct SwMwManager *manager = (struct SwMwManager *)(uintptr_t)device;

	SwMwManagerUnregisterSink(&manager->slots, (int)(uintptr_t)sink);
}

extern "C" int SwMwCoreRegisterMoveSink(int device, void *sink)
{
	struct SwMwManager *manager = (struct SwMwManager *)(uintptr_t)device;

	return SwMwManagerRegisterMoveSink(&manager->slots, (int)(uintptr_t)sink);
}

extern "C" void SwMwCoreUnregisterMoveSink(int device, void *sink)
{
	struct SwMwManager *manager = (struct SwMwManager *)(uintptr_t)device;

	SwMwManagerUnregisterMoveSink(&manager->slots, (int)(uintptr_t)sink);
}

extern "C" int SwMwCoreCheckMoveSink(int device)
{
	struct SwMwManager *manager = (struct SwMwManager *)(uintptr_t)device;

	return manager->parameter1;
}

extern "C" int SwMwCoreIsSinkConnected(int device)
{
	struct SwMwManager *manager = (struct SwMwManager *)(uintptr_t)device;

	return manager->parameter0;
}

extern "C" int SwMwCoreNotifyDevice(int device, int value)
{
	struct SwMwManager *manager = (struct SwMwManager *)(uintptr_t)device;

	if (manager->started != 0)
		return SwModNsCheckerIsValidConnection(manager->started, value);
	return 1;
}
