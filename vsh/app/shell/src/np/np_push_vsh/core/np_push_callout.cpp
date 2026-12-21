/*
 * np_push_callout.cpp
 * Callout context lifecycle for np_push_vsh.
 */
#include "../np_push_internal.h"

namespace sce {
namespace Np {
namespace Push {

static void *s_calloutContext = NULL;

static const char *const kNpPushCalloutFile =
	"W:\\Build\\" NP_PUSH_BUILD_ID "\\vsh\\app\\common\\src\\np\\np_push_vsh\\core\\np_push_callout.cpp";

int InitCallout(void)
{
	if (s_calloutContext != NULL) {
		SceNpCommonPs4_F50BD96A(sceClibPrintf(
			"Assertion in %s(%s:%d): %s(%s)\n",
			"InitCallout", kNpPushCalloutFile, 30,
			"ASSERT", "s_calloutContext == 0"));
	}

	void *ctx = NULL;
	void *raw = SceNpCommonPs4_0C922423(36, GetAllocator());
	if (raw != NULL)
		ctx = SceNpCommonPs4_326EF8D2(raw);

	s_calloutContext = ctx;
	if (ctx == NULL)
		return NP_PUSH_ERROR_OUT_OF_MEMORY;

	int ret = SceNpCommonPs4_70073BD1(ctx, SceNpCommon_659ED07E());
	if (ret < 0) {
		if (s_calloutContext != NULL) {
			delete static_cast<CalloutHandlerBase *>(s_calloutContext);
			s_calloutContext = NULL;
		}
		return ret;
	}
	return 0;
}

void TermCallout(void)
{
	if (s_calloutContext != NULL) {
		delete static_cast<CalloutHandlerBase *>(s_calloutContext);
		s_calloutContext = NULL;
	}
}

void *GetCalloutContext(void)
{
	return s_calloutContext;
}

} /* namespace Push */
} /* namespace Np */
} /* namespace sce */
