# Wrapped data differs between the debug build and the retail/release pair.
if(FW STREQUAL "4.000.000-DEBUG")
	set(MAGICGATE_WRAPPED_DATA data/wrapped-debug.c)
else()
	set(MAGICGATE_WRAPPED_DATA data/wrapped-retail.c)
endif()
psp2_module(os0_kd_magicgate KIND kernel COMPILER gcc48 SOURCES
	magicgate_lifecycle.c
	magicgate_mutex.c
	magicgate_tree.c
	magicgate_slots.c
	magicgate_record.c
	magicgate_cipher.c
	magicgate_api.c
	magicgate_file.c
	magicgate_crypto.c
	magicgate_keys.c
	${MAGICGATE_WRAPPED_DATA}
)
target_compile_options(os0_kd_magicgate PRIVATE -funroll-loops)
set_source_files_properties(magicgate_crypto.c PROPERTIES COMPILE_OPTIONS "-O3;-funroll-loops")
