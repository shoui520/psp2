#ifndef WEBKIT_CONFIG_JITBRIDGE_H
#define WEBKIT_CONFIG_JITBRIDGE_H

/*
 * Detached JIT bridge stub for PSP2 (ENABLE_DETACHED_JIT == 0).
 * FastMalloc.h defines DETACHED_JIT_VIRTUAL* when ENABLE_DETACHED_JIT is 0;
 * SuperRegion.h / AbstractMacroAssembler.h unconditionally #include <JITBridge.h>.
 */

#ifndef DETACHED_JIT_MAKE_SHARED_DATA_ALLOCATED
#define DETACHED_JIT_MAKE_SHARED_DATA_ALLOCATED
#endif

#endif /* WEBKIT_CONFIG_JITBRIDGE_H */
