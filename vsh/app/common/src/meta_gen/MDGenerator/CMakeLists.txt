enable_language(CXX)
set(MODULE_IMPORT_NAMES
	vsh/paf/fw/3.650.011-CEX.exports.yml
	vsh/app/common/src/dbutil/exports.yml
)
psp2_module(vs0_vsh_common_mms_meta_gen KIND user COMPILER snc SOURCES
	md_generator.cpp
	promoter_loader.cpp
	session.cpp
	db_adapter.cpp
	config_util.cpp
	../../../../../../sys/sdk/target/src/libsnc/unwind_pr0.c
)
target_include_directories(vs0_vsh_common_mms_meta_gen PRIVATE
	"${PSP2_SRC}/vsh/paf/include"
	"${PSP2_SRC}/vsh/paf"
	"${PSP2_SRC}/vsh/app/common/src"
	"${PSP2_SRC}/contrib/sqlite-3.7.6.3"
)
target_compile_definitions(vs0_vsh_common_mms_meta_gen PRIVATE PSP2_STRIP_UNUSED)
target_link_options(vs0_vsh_common_mms_meta_gen PRIVATE -Wl,--gc-sections)
set_source_files_properties(
	md_generator.cpp
	promoter_loader.cpp
	session.cpp
	db_adapter.cpp
	config_util.cpp
	PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=28
)
# the string destructor is called out of line (one copy, first in db_adapter)
set_source_files_properties(db_adapter.cpp PROPERTIES COMPILE_DEFINITIONS PAF_STRING_NOINLINE_DTOR)
