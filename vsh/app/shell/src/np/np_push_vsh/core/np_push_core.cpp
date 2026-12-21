/*
 * np_push_core.cpp
 * Core initialization, protocol version configuration, and public API for np_push_vsh.
 */
#include "../np_push_internal.h"

namespace sce {
namespace Np {
namespace Push {

static SceUInt32 s_initFlags = 0;

static const ProtocolConfig s_protocolConfigs[] = {
	{ "e1-np",  0x00010001u, false, 0x00010001u, true },
	{ "sp-int", 0x00010001u, false, 0x00010001u, true },
	{ NULL,     0x00010001u, false, 0x00010001u, true },
};

static const ProtocolConfig *s_protocol_config = NULL;
static SceUInt32 s_serviceInitFlags = 0;

static const char *const kNpPushCoreFile =
	"W:\\Build\\" NP_PUSH_BUILD_ID "\\vsh\\app\\common\\src\\np\\np_push_vsh\\core\\np_push_core.cpp";

ProtocolVersion::ProtocolVersion()
{
	version = 0;
	sceClibMemset(str, 0, sizeof(str));
}

ProtocolVersion::ProtocolVersion(SceUInt32 ver)
{
	version = ver;
	sceClibSnprintf(str, sizeof(str), "%d.%d", ver >> 16, ver & 0xFFFFu);
}

bool ProtocolVersion::operator==(const ProtocolVersion &rhs) const
{
	return version == rhs.version;
}

static inline __attribute__((always_inline)) int _sceNpPushInitProtocolConfig(void)
{
	char env[17];
	int ret = sceNpCommonGetNpEnviroment(env);
	if (ret < 0)
		return ret;

	env[16] = '\0';
	const ProtocolConfig *cfg = s_protocolConfigs;
	while (cfg->env != NULL) {
		if (sceClibStrncmp(env, cfg->env, 17) == 0)
			break;
		cfg++;
	}
	s_protocol_config = cfg;
	if (cfg == NULL) {
		SceNpCommonPs4_F50BD96A(sceClibPrintf(
			"Assertion in %s(%s:%d): %s(%s)\n",
			"_sceNpPushInitProtocolConfig", kNpPushCoreFile, 236,
			"ASSERT", "s_protocol_config"));
	}
	return 0;
}

ProtocolVersion GetServerAddrProtocolVersion(bool *isBeta)
{
	SceUInt32 ver = s_protocol_config->serverAddrVer;
	if (isBeta != NULL)
		*isBeta = s_protocol_config->serverAddrIsBeta;
	return ProtocolVersion(ver);
}

ProtocolVersion GetPushProtocolVersion(bool *isBeta)
{
	SceUInt32 ver = s_protocol_config->pushVer;
	if (isBeta != NULL)
		*isBeta = s_protocol_config->pushIsBeta;
	return ProtocolVersion(ver);
}

int GetPushProtocolType(void)
{
	bool isBeta = false;
	ProtocolVersion ver = GetPushProtocolVersion(&isBeta);
	return static_cast<int>(ver.version);
}

int InitService(void)
{
	int ret;
	if (s_serviceInitFlags != 0) {
		ret = NP_PUSH_ERROR_ALREADY_INITIALIZED;
	} else {
		ret = InitDispatcherInstance();
		if (ret >= 0) {
			s_serviceInitFlags |= 1u;
			return 0;
		}
	}
	if ((s_serviceInitFlags & 1u) != 0)
		TermDispatcherInstance();
	s_serviceInitFlags = 0;
	return ret;
}

int TermService(void)
{
	if (s_serviceInitFlags == 0)
		return NP_PUSH_ERROR_NOT_INITIALIZED;
	if ((s_serviceInitFlags & 1u) != 0)
		TermDispatcherInstance();
	s_serviceInitFlags = 0;
	return 0;
}

} /* namespace Push */
} /* namespace Np */
} /* namespace sce */

int sceNpPushInit(void)
{
	using namespace sce::Np::Push;

	if (s_initFlags != 0)
		return NP_PUSH_ERROR_ALREADY_INITIALIZED;

	int ret = _sceNpPushInitProtocolConfig();
	if (ret < 0)
		return ret;

	ret = InitHeap(0x20000);
	if (ret < 0)
		return ret;
	s_initFlags |= 1u;

	ret = InitNet();
	if (ret < 0) {
		TermHeap();
		s_initFlags = 0;
		return ret;
	}
	s_initFlags |= 2u;

	ret = InitCallout();
	if (ret < 0) {
		TermNet();
		TermHeap();
		s_initFlags = 0;
		return ret;
	}
	s_initFlags |= 8u;

	ret = InitCtlInstance();
	if (ret < 0) {
		TermCallout();
		TermNet();
		TermHeap();
		s_initFlags = 0;
		return ret;
	}
	s_initFlags |= 4u;

	return 0;
}

int sceNpPushTerm(void)
{
	using namespace sce::Np::Push;

	if (s_initFlags == 0)
		return NP_PUSH_ERROR_NOT_INITIALIZED;

	if ((s_initFlags & 8u) != 0)
		TermCallout();
	if ((s_initFlags & 4u) != 0)
		TermCtlInstance();
	if ((s_initFlags & 2u) != 0)
		TermNet();
	if ((s_initFlags & 1u) != 0)
		TermHeap();
	s_initFlags = 0;
	return 0;
}

int sceNpPushStart(void)
{
	using namespace sce::Np::Push;

	Ctl *ctl = GetCtlInstance();
	if (ctl == NULL)
		return NP_PUSH_ERROR_NOT_INITIALIZED;
	if (CtlIsStarted(ctl))
		return NP_PUSH_ERROR_ALREADY_STARTED;

	int ret = CtlStart(ctl);
	if (ret < 0) {
		CtlStop(ctl);
		return ret;
	}
	return 0;
}
