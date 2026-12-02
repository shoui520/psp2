# SceNpGriefReport (vs0:vsh/common/np_grief_report.suprx), built by Sony with SNC 3.57.
set(MODULE_IMPORT_NAMES vsh/paf/exports.yml)
psp2_module(vs0_vsh_common_np_grief_report KIND user COMPILER snc SOURCES
	grief_report.c
	grief_client.c
	grief_xml.c
	grief_xml_util.c
	../../../../../../sys/sdk/target/src/sha1/libsha1.c
	../../../../../../sys/internal/kernel/src/sysmem/sha1_transform.S
	../../../../../../sys/sdk/target/src/libsnc/i64ops.c
	../../../../../../sys/sdk/target/src/libsnc/i32ops.c
	../../../../../../sys/sdk/target/src/libsnc/unwind_pr0.c
	../../../../../../sys/sdk/target/src/libsnc/aeabi_div0.c
)
target_link_options(vs0_vsh_common_np_grief_report PRIVATE -Wl,--gc-sections)
# Sony kept helper functions out-of-line across small TUs; disable SNC auto-inlining
set_source_files_properties(grief_report.c grief_client.c grief_xml.c grief_xml_util.c
	PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=0)
# the SDK's libSceSha1, which Sony built with GCC and without stack guards
set_source_files_properties(../../../../../../sys/sdk/target/src/sha1/libsha1.c
	PROPERTIES COMPILE_DEFINITIONS PSP2_COMPILER_GCC48
	COMPILE_OPTIONS "-fno-stack-protector;-ffunction-sections")
set_source_files_properties(../../../../../../sys/internal/kernel/src/sysmem/sha1_transform.S
	PROPERTIES COMPILE_DEFINITIONS PSP2_COMPILER_GCC48)
set_source_files_properties(../../../../../../sys/sdk/target/src/libsnc/i64ops.c
	PROPERTIES COMPILE_DEFINITIONS LIBSNC_OMIT_SIGNED_DIVISION)
set_source_files_properties(../../../../../../sys/sdk/target/src/libsnc/i32ops.c
	PROPERTIES COMPILE_DEFINITIONS "LIBSNC_OMIT_SIGNED_DIVISION;LIBSNC_OMIT_MODULO")
