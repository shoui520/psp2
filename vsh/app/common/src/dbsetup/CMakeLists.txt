enable_language(CXX)
set(MODULE_IMPORT_NAMES
	vsh/paf/fw/3.650.011-CEX.exports.yml
	vsh/app/common/src/sqlite/exports.yml
	vsh/lowlayer/src/shell_svc/exports.yml
)
psp2_module(vs0_vsh_common_dbsetup KIND user COMPILER snc SOURCES
	dbsetup.cpp
	../dbutil/connection.cpp
	../dbutil/dcn_client.cpp
	../dbutil/statement.cpp
	../../../../../sys/sdk/target/src/libsnc/unwind_pr0.c
)
target_include_directories(vs0_vsh_common_dbsetup PRIVATE
	"${PSP2_SRC}/vsh/paf/include"
	"${PSP2_SRC}/vsh/paf"
	"${PSP2_SRC}/vsh/app/common/src"
	"${PSP2_SRC}/vsh/lowlayer/src"
	"${PSP2_SRC}/contrib/sqlite-3.7.6.3"
)
target_compile_definitions(vs0_vsh_common_dbsetup PRIVATE PSP2_STRIP_UNUSED)
target_link_options(vs0_vsh_common_dbsetup PRIVATE -Wl,--gc-sections)
