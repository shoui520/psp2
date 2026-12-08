/*
 * ScePartyMemberListPlugin (vs0:sys/external/party_member_list.suprx):
 * module entrypoints, exported plugin lifecycle hooks, interface open entrypoint,
 * and PmlResult wrapper methods.
 */
#include "party_member_list_internal.h"

extern "C" {
#include "../../../../paf/src/std/stdc++/atexit.h"

void *__dso_handle;
extern void (*__start__Zpreinit_array[])(void);
extern void (*__stop__Zpreinit_array[])(void);
extern void (*__start__Zinit_array[])(void);
extern void (*__stop__Zinit_array[])(void);
}

using namespace paf;

PmlTrace *g_pmlTrace = NULL;
static const paf::math::v4 s_pmlModuleDefaultTint(0.6f, 0.6f, 0.6f, 1.0f);
PmlGuiController g_pmlController;

static SceInt32 PmlInterfaceOpen(PmlOpenParam *param)
{
	PmlResult res;
	res = g_pmlController.Open(param);
	return res.GetCode();
}

static PmlPluginInterface s_pmlInterface = {
	PmlInterfaceOpen
};

__attribute__((noinline)) PmlResult::PmlResult() : m_code(0)
{
}

__attribute__((noinline)) PmlResult::~PmlResult()
{
}

__attribute__((noinline)) SceInt32 PmlResult::GetCode() const
{
	return m_code;
}

__attribute__((noinline)) PmlResult &PmlResult::SetCode(SceInt32 code)
{
	m_code = code;
	return *this;
}

extern "C" {

__attribute__((noinline)) void pmlCallInitArray(void)
{
	void (**ctor)(void);

	__dso_handle = &__dso_handle;
	for (ctor = __start__Zpreinit_array; ctor < __stop__Zpreinit_array; ++ctor) {
		if (*ctor != NULL)
			(*ctor)();
	}
	for (ctor = __start__Zinit_array; ctor < __stop__Zinit_array; ++ctor) {
		if (*ctor != NULL)
			(*ctor)();
	}
}

__attribute__((noinline)) void pmlCallFiniArray(void)
{
	__cxa_finalize(&__dso_handle);
}

int module_start(SceSize arglen, const void *argp)
{
	(void)arglen;
	(void)argp;
	pmlCallInitArray();
	return 0;
}

int module_stop(SceSize arglen, const void *argp)
{
	(void)arglen;
	(void)argp;
	pmlCallFiniArray();
	return 0;
}

void ScePartyMemberListPlugin_DCA98292(void)
{
}

void ScePartyMemberListPlugin_948AF6E3(Plugin *plugin)
{
	g_pmlTrace = new PmlTrace();
	if (g_pmlTrace != NULL) {
		PmlResult res;
		plugin->SetInterface(1, &s_pmlInterface);
		res = g_pmlController.Initialize();
	} else {
		sce_paf_printf_dummy();
	}
}

void ScePartyMemberListPlugin_8DA476F3(Plugin *plugin)
{
	(void)plugin;
}

void ScePartyMemberListPlugin_CA3A2524(Plugin *plugin)
{
	(void)plugin;
	PmlResult res;
	res = g_pmlController.Close();
}

void ScePartyMemberListPlugin_852B695D(Plugin *plugin)
{
	(void)plugin;
	PmlResult res;
	res = g_pmlController.Finalize();
	if (g_pmlTrace != NULL) {
		delete g_pmlTrace;
	}
}

}
