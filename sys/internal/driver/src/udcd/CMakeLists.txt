# SceUdcd: Sony's udcd.c and udcd_udc2.c (the UDC2 controller) and the user syscalls.
# udcd_request.c, udcd_driver.c and udcd_state.c: Sony's file names are unknown; one file per address range
# (separate objects: duplicated string literals and out-of-line calls between the ranges).
psp2_module(os0_kd_bootimage_udcd KIND kernel COMPILER gcc48 SOURCES
	udcd.c
	udcd_request.c
	udcd_driver.c
	udcd_udc2.c
	udcd_state.c
	udcd_user.c
)
# Sony's compiler completely unrolls the small fixed-count loops (endpoint and queue resets);
# -fpeel-loops gives that without the register renaming it would otherwise switch on.
# Partial PRE: GET_STATUS builds its status byte from the constants 2 and 3, not a reload.
# Sony's descriptor and interface searches carry pld prefetches.
target_compile_options(${PSP2_TARGET} PRIVATE -fpeel-loops -fno-rename-registers -fno-web -ftree-partial-pre
	-fprefetch-loop-arrays)
# Sony vectorized these files: the user syscalls' struct copies, the -2 fill of the interface
# table in udcd_request.c and the 8-aligned per-driver count arrays in udcd.c.
set_source_files_properties(udcd.c udcd_request.c udcd_user.c PROPERTIES COMPILE_OPTIONS "-ftree-vectorize;-fvect-cost-model")
# udcd_driver.c: Sony's udcdStartDriver keeps the per-driver counts it would otherwise thread through
# the list search (no dominator-based jump threading in this range).
set_source_files_properties(udcd_driver.c PROPERTIES COMPILE_OPTIONS "-fno-tree-dominator-opts")
