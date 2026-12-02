enable_language(CXX)
set(MODULE_IMPORT_NAMES
	vsh/paf/exports.yml
	sys/internal/usermode/src/bXCe/exports.yml
)
psp2_module(vs0_vsh_common_mtpr3 KIND user COMPILER snc SOURCES
	mtpr3.cpp
	../../mtp_client/mtp_client_lib.cpp
	../../mtp_client/mtp_client_context.cpp
	../../../../../../sys/sdk/target/src/libsnc/unwind_pr0.c
	../../../../../../sys/sdk/target/src/libsnc/unwind_pr1.c
)
target_include_directories(vs0_vsh_common_mtpr3 PRIVATE
	"${PSP2_SRC}/vsh/paf/include"
	"${PSP2_SRC}/vsh/paf"
)
target_compile_definitions(vs0_vsh_common_mtpr3 PRIVATE PSP2_STRIP_UNUSED)
target_link_options(vs0_vsh_common_mtpr3 PRIVATE -Wl,--gc-sections)
