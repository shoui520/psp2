/*
 * Placeholder bodies for T2 module skeletons.
 *
 * A skeleton links to the module's real export/import tables; each export
 * returns SKELETON_ERROR until the module is reimplemented.
 */

#pragma once

#define SKELETON_ERROR	0x80020001	/* SCE_KERNEL_ERROR_ERROR */

#define STUB(name) \
	int name(void) { return SKELETON_ERROR; }

#define STUB_MAIN(name) \
	int name(unsigned int args, void *argp) { return 0; }

#define STUB_VAR(name) \
	int name;

/* a placeholder with the export's prototype, for an export a shared header declares */
#define STUB_FUNC(ret, name, params) \
	ret name params { return (ret)SKELETON_ERROR; }

/* placeholders for C++ code a module still calls while its callees are being written:
   a void function, a function returning a default value, a constructor and a destructor */
#define STUB_VOID(name, params) \
	void name params {}

#define STUB_DEFAULT(ret, name, params) \
	ret name params { return ret(); }

#define STUB_CTOR(cls, params) \
	cls::cls params {}

#define STUB_DTOR(cls, dtor) \
	cls::~dtor() {}
