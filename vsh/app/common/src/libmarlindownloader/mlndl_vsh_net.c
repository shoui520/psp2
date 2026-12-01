#include <stddef.h>
#include <stdint.h>
#include <sysmodule/sysmodule_ids.h>

typedef struct SceNetInitParam {
	void *memory;
	int size;
	int flags;
} SceNetInitParam;

typedef void (*SceNetCtlCallback)(int eventType, void *arg);

int sceSysmoduleLoadModule(uint16_t id);
int sceSysmoduleUnloadModule(uint16_t id);
int sceNetInit(SceNetInitParam *param);
int sceNetTerm(void);
int sceNetCtlInit(void);
void sceNetCtlTerm(void);
int SceNetCtl_AC326DB7(SceNetCtlCallback func, void *arg, int *cid);
int SceNetCtl_229EAA64(int cid);
int SceNetCtl_C33D7374(int code, void *info);
int sceSslInit(uint32_t poolSize);
int sceSslTerm(void);
int sceHttpInit(uint32_t poolSize);
int sceHttpTerm(void);
int sceNpInit(const void *config, void *opt);
int sceNpTerm(void);
int sceNpCommerce2Init(void);
int sceNpCommerce2Term(void);

typedef struct MlndlVshNetConfig {
	void *memory;
	int size;
	int flags;
	uint32_t sslPoolSize;
	uint32_t httpPoolSize;
} MlndlVshNetConfig;

static int s_netCtlIfType = -1;
static int s_netRefCount;
static int s_npRefCount;
static int s_commerceRefCount;
static MlndlVshNetConfig s_netConfig;
static int s_netCtlCid;
static uint8_t s_netMem[0x4000];

static void mlndlNetCtlCallback(int eventType, void *arg);

int mlndlVshNetInit(void)
{
	SceNetInitParam param;
	uint32_t info[64];
	int ret = 0;

	if (s_netRefCount == 0) {
		ret = sceSysmoduleLoadModule(SCE_SYSMODULE_HTTPS);
		if (ret < 0)
			return ret;

		if (s_netConfig.memory != NULL) {
			param.memory = s_netConfig.memory;
			param.size = s_netConfig.size;
			param.flags = s_netConfig.flags;
		} else {
			param.memory = s_netMem;
			param.size = sizeof(s_netMem);
			param.flags = 0;
		}

		ret = sceNetInit(&param);
		if (ret < 0)
			return ret;

		ret = sceNetCtlInit();
		if (ret < 0)
			return ret;

		ret = SceNetCtl_AC326DB7(mlndlNetCtlCallback, NULL, &s_netCtlCid);
		if (ret < 0)
			return ret;

		if (SceNetCtl_C33D7374(2, info) == 0)
			s_netCtlIfType = (int)info[0];

		ret = sceSslInit(s_netConfig.sslPoolSize != 0 ? s_netConfig.sslPoolSize : 0x4B000);
		if (ret < 0)
			return ret;

		ret = sceHttpInit(s_netConfig.httpPoolSize != 0 ? s_netConfig.httpPoolSize : 0xA000);
		if (ret < 0)
			return ret;
	}

	s_netRefCount++;
	return ret;
}

static int mlndlVshNetTerm(void)
{
	int ret = 0;

	if (s_netRefCount == 1) {
		ret = sceHttpTerm();
		if (ret < 0)
			return ret;

		ret = sceSslTerm();
		if (ret < 0)
			return ret;

		ret = SceNetCtl_229EAA64(s_netCtlCid);
		if (ret < 0)
			return ret;

		sceNetCtlTerm();

		ret = sceNetTerm();
		if (ret < 0)
			return ret;

		ret = sceSysmoduleUnloadModule(SCE_SYSMODULE_HTTPS);
		if (ret < 0)
			return ret;
	}

	s_netRefCount--;
	return ret;
}

int mlndlVshNpTerm(void)
{
	int ret = 0;

	if (s_npRefCount == 1) {
		ret = sceNpTerm();
		if (ret < 0)
			return ret;

		ret = sceSysmoduleUnloadModule(SCE_SYSMODULE_NP);
		if (ret < 0)
			return ret;

		ret = mlndlVshNetTerm();
		if (ret < 0)
			return ret;
	}

	s_npRefCount--;
	return ret;
}

static int mlndlVshNpInit(void)
{
	int ret = 0;

	if (s_npRefCount == 0) {
		ret = mlndlVshNetInit();
		if (ret < 0)
			return ret;

		ret = sceSysmoduleLoadModule(SCE_SYSMODULE_NP);
		if (ret < 0)
			return ret;

		ret = sceNpInit(NULL, NULL);
		if (ret < 0)
			return ret;
	}

	s_npRefCount++;
	return ret;
}

int mlndlVshCommerceInit(void)
{
	int ret = 0;

	if (s_commerceRefCount == 0) {
		ret = mlndlVshNpInit();
		if (ret < 0)
			return ret;

		ret = sceSysmoduleLoadModule(SCE_SYSMODULE_NP_COMMERCE2);
		if (ret < 0)
			return ret;

		ret = sceNpCommerce2Init();
		if (ret < 0)
			return ret;
	}

	s_commerceRefCount++;
	return ret;
}

int mlndlVshCommerceTerm(void)
{
	int ret = 0;

	if (s_commerceRefCount == 1) {
		ret = sceNpCommerce2Term();
		if (ret < 0)
			return ret;

		ret = sceSysmoduleUnloadModule(SCE_SYSMODULE_NP_COMMERCE2);
		if (ret < 0)
			return ret;

		ret = mlndlVshNpTerm();
		if (ret < 0)
			return ret;
	}

	s_commerceRefCount--;
	return ret;
}

int mlndlVshCommerceIsInit(void)
{
	return s_commerceRefCount != 0;
}

static void mlndlNetCtlCallback(int eventType, void *arg)
{
	uint32_t info[64];
	(void)arg;

	if (eventType > 5 && eventType <= 7) {
		if (SceNetCtl_C33D7374(2, info) == 0)
			s_netCtlIfType = (int)info[0];
	}
}
