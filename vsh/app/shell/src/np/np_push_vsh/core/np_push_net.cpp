/*
 * np_push_net.cpp
 * Push heap, allocator wrappers, and NP HTTP client lifecycle.
 */
#include "../np_push_internal.h"

namespace sce {
namespace Np {
namespace Push {

struct PushHeapState {
	unsigned char pool[0x10];
	unsigned char alloc[0x10];
};

static PushHeapState s_heap;
static unsigned char s_allocator[0x10];
static unsigned char s_allocatorWithErr[0x14];
static void *s_npHttpClient = NULL;

static const char *const kNpPushNetFile =
	"W:\\Build\\" NP_PUSH_BUILD_ID "\\vsh\\app\\common\\src\\np\\np_push_vsh\\core\\np_push_net.cpp";

int InitHeap(SceSize size)
{
	int ret = SceNpCommonPs4_39CF37A2(&s_heap, size, "SceNpPushHeap");
	if (ret < 0)
		return ret;
	return 0;
}

void TermHeap(void)
{
	SceNpCommonPs4_C52C787A(&s_heap);
}

void *GetAllocator(void)
{
	SceNpCommonPs4_EDB4C46E(&s_heap, s_allocator);
	return s_allocator;
}

void *GetAllocatorWithError(void)
{
	SceNpCommonPs4_5A6F85BC(&s_heap, NP_PUSH_ERROR_OUT_OF_MEMORY, s_allocatorWithErr);
	return s_allocatorWithErr;
}

void *HeapAlloc(SceSize size)
{
	return SceNpCommonPs4_EB6E37A8(s_heap.alloc, size);
}

void HeapFree(void *ptr)
{
	SceNpCommonPs4_1514F370(s_heap.alloc, ptr);
}

int InitNet(void)
{
	void *client = NULL;
	void *raw = SceNpCommonPs4_0C922423(20, GetAllocator());
	if (raw != NULL)
		client = SceNpCommonPs4_53D6E2C9(raw, GetAllocatorWithError());

	s_npHttpClient = client;
	if (client == NULL)
		return NP_PUSH_ERROR_OUT_OF_MEMORY;

	int ret = SceNpCommonPs4_100E042E(client, -1, 0);
	if (ret < 0) {
		if (s_npHttpClient != NULL) {
			delete static_cast<CalloutHandlerBase *>(s_npHttpClient);
			s_npHttpClient = NULL;
		}
		return ret;
	}
	return 0;
}

void TermNet(void)
{
	if (s_npHttpClient != NULL) {
		delete static_cast<CalloutHandlerBase *>(s_npHttpClient);
		s_npHttpClient = NULL;
	}
}

void *GetNpHttpClient(void)
{
	if (s_npHttpClient == NULL) {
		SceNpCommonPs4_F50BD96A(sceClibPrintf(
			"Assertion in %s(%s:%d): %s(%s)\n",
			"GetNpHttpClient", kNpPushNetFile, 139,
			"ASSERT", "s_npHttpClient != 0"));
	}
	return s_npHttpClient;
}

} /* namespace Push */
} /* namespace Np */
} /* namespace sce */
