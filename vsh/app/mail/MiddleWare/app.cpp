#include <kernel/sysmodule.h>
#include <kernel/sysmodule_ids.h>
#include <libhttp.h>
#include <libnetctl.h>
#include <libssl.h>
#include <net.h>
#include <np.h>
#include <sqlite3.h>
#include <std/string.h>
#include "app.h"
#include "power_tick.h"
#include "server.h"

extern "C" {
int SceNpWebApi_A11FBA1A(SceSize heapSize, const void *option, const char *name);
int SceNpWebApi_4699EF17(const char *commId, const unsigned char *passphrase);
}

namespace msgmw {

enum {
	SYSMODULE_NP_WEBAPI	= 0x53,
	NET_MEMORY_SIZE		= 0x4000
};

/* the middleware's NP communication ID and its passphrase */
const char *g_commId = "NPXS10063_00";
static unsigned char s_commPassphrase[128] = {
	0xC8, 0x91, 0x57, 0xEE, 0xD2, 0x0B, 0x39, 0xF6, 0xFE, 0xA2, 0xA4, 0xA6,
	0x07, 0x16, 0xF9, 0x6A, 0xCC, 0x51, 0x5C, 0x46, 0x40, 0xAE, 0x13, 0x01,
	0x05, 0xB7, 0x70, 0x82, 0x10, 0xD6, 0x80, 0xC8, 0x86, 0xB4, 0x96, 0x0A,
	0x93, 0x3E, 0xED, 0x6A, 0x00, 0xE9, 0x23, 0xF0, 0xA8, 0xD7, 0x17, 0xA9,
	0x29, 0x46, 0x19, 0x98, 0xB6, 0x5A, 0x71, 0xEA, 0xE0, 0x09, 0xB3, 0x9E,
	0x4B, 0x51, 0x3F, 0x7B, 0xAB, 0x9D, 0x1C, 0x9A, 0x0E, 0x9C, 0xCE, 0xEE,
	0x34, 0xDC, 0x30, 0xD1, 0x59, 0x80, 0x32, 0x34, 0x87, 0x67, 0x22, 0x84,
	0xCF, 0x44, 0x17, 0xCC, 0x46, 0x29, 0x32, 0x5E, 0x0E, 0x79, 0xB9, 0x8C,
	0x9F, 0x96, 0x48, 0x96, 0xA8, 0xD1, 0x76, 0xAC, 0x17, 0x89, 0x35, 0x3C,
	0xEE, 0x5E, 0xFB, 0xE9, 0xEA, 0xBF, 0x23, 0x64, 0x9C, 0x12, 0xE4, 0x03,
	0x9D, 0xEA, 0xF5, 0xA0, 0x0F, 0xC0, 0xDA, 0xEA,
};

static char s_netMemory[NET_MEMORY_SIZE];

App::App() : m_server(NULL), m_powerTick(NULL), m_sqlite(NULL)
{
}

App::~App()
{
}

int App::Init()
{
	if (sceSysmoduleLoadModule(SCE_SYSMODULE_NET) < 0)
		return MSG_ERROR_INIT_FAILED;

	SceNetInitParam netParam;

	netParam.memory = s_netMemory;
	netParam.size = sizeof(s_netMemory);
	netParam.flags = 0;
	if (sceNetInit(&netParam) < 0)
		return MSG_ERROR_INIT_FAILED;
	if (sceNetCtlInit() < 0)
		return MSG_ERROR_INIT_FAILED;
	if (sceSysmoduleLoadModule(SCE_SYSMODULE_HTTP) != 0)
		return MSG_ERROR_INIT_FAILED;
	if (sceHttpInit(0x20000) < 0)
		return MSG_ERROR_INIT_FAILED;
	if (sceSysmoduleLoadModule(SCE_SYSMODULE_SSL) != 0)
		return MSG_ERROR_INIT_FAILED;
	if (sceSslInit(0x49000) < 0)
		return MSG_ERROR_INIT_FAILED;
	if (sceSysmoduleLoadModuleInternal(SYSMODULE_NP_WEBAPI) != 0)
		return MSG_ERROR_INIT_FAILED;
	if (sceSysmoduleLoadModule(SCE_SYSMODULE_NP) != 0)
		return MSG_ERROR_INIT_FAILED;
	if (sceNpInit(NULL, NULL) < 0)
		return MSG_ERROR_INIT_FAILED;

	if (m_sqlite == NULL) {
		m_sqlite = new paf::Module("vs0:sys/external/sqlite.suprx", NULL, 0, NULL);
		sqlite3_initialize();
	}
	if (m_powerTick == NULL)
		m_powerTick = new PowerTick();
	for (int i = 0; i < 2; ++i)
		m_webApiContexts[i] = SceNpWebApi_A11FBA1A(0x2000, NULL, "SceMessages");

	char commId[16];
	unsigned char passphrase[128];

	sce_paf_memset(commId, 0, sizeof(commId));
	sce_paf_memcpy(commId, g_commId, 13);
	sce_paf_memset(passphrase, 0, sizeof(passphrase));
	sce_paf_memcpy(passphrase, s_commPassphrase, sizeof(passphrase));
	if (SceNpWebApi_4699EF17(commId, passphrase) < 0)
		return MSG_ERROR_INIT_FAILED;

	if (m_server == NULL) {
		m_server = new Server();
		m_server->Init();
	}
	return 0;
}

void App::Term()
{
	if (m_server != NULL) {
		m_server->Term();
		delete m_server;
		m_server = NULL;
	}
	if (m_powerTick != NULL) {
		delete m_powerTick;
		m_powerTick = NULL;
	}
	if (m_sqlite != NULL) {
		sqlite3_shutdown();
		delete m_sqlite;
		m_sqlite = NULL;
	}
	if (sceSysmoduleIsLoaded(SCE_SYSMODULE_NP) == 0) {
		sceNpTerm();
		sceSysmoduleUnloadModule(SCE_SYSMODULE_NP);
	}
	if (sceSysmoduleIsLoaded(SCE_SYSMODULE_HTTP) == 0) {
		sceHttpTerm();
		sceSysmoduleUnloadModule(SCE_SYSMODULE_HTTP);
	}
	if (sceSysmoduleIsLoaded(SCE_SYSMODULE_NET) == 0) {
		sceNetCtlTerm();
		sceNetTerm();
		sceSysmoduleUnloadModule(SCE_SYSMODULE_NET);
	}
}

}
