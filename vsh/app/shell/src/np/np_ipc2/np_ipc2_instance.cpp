/*
 * np_ipc2_instance.cpp: static NP IPC2 service runtime reference
 * (3.650.011-TOOL: __sti__ 0x813A832C).
 */
#include <stddef.h>

namespace {

struct NpIpc2StaticRef {
	void *instance;
	void *control;

	NpIpc2StaticRef() : instance(NULL), control(NULL) {}
	~NpIpc2StaticRef() {}
};

static NpIpc2StaticRef s_npIpc2StaticRef;

} /* namespace */
