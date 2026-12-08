/*
 * 3.65 SafeMode statically links PAF, but its memory.c still calls
 * sceClibMemcpy_safe / sceClibMemmove / sceClibMemset directly rather than
 * the 2014 NEON wrappers enabled by PAF_STATIC_BUILD.
 */
#undef PAF_STATIC_BUILD
