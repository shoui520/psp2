enable_language(CXX)
set(MODULE_IMPORT_NAMES vsh/paf/exports.yml)
psp2_module(vs0_vsh_common_mtp_client KIND user COMPILER snc SOURCES
	mtp_client_module.c
	mtp_client_api.cpp
	mtp_client_netrpc.cpp
	mtp_client_rpc.cpp
	mtp_client_util.cpp
	mtp_client_context.cpp
	../../../../../sys/sdk/target/src/libsnc/unwind_pr0.c
	../../../../../sys/sdk/target/src/libsnc/unwind_pr1.c
)
target_include_directories(vs0_vsh_common_mtp_client PRIVATE
	"${PSP2_SRC}/vsh/paf/include"
	"${PSP2_SRC}/vsh/paf"
)
target_compile_definitions(vs0_vsh_common_mtp_client PRIVATE PSP2_STRIP_UNUSED)
target_link_options(vs0_vsh_common_mtp_client PRIVATE -Wl,--gc-sections)
