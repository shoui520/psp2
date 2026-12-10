enable_language(CXX)
set(MODULE_IMPORT_NAMES
	vsh/paf/fw/3.650.011-CEX.exports.yml
)
psp2_module(vs0_vsh_common_mms_SensMe KIND user COMPILER snc SOURCES
	sensme_api.cpp
	sensme_stream.cpp
	sensme_id3.cpp
	sensme_mp4.cpp
	sensme_wma.cpp
	sensme_classify.cpp
	sensme_smfmf.cpp
	../../../../../../sys/sdk/target/src/libsnc/unwind_pr0.c
	../../../../../../sys/sdk/target/src/libsnc/unwind_pr1.c
	../../../../../../sys/sdk/target/src/libsnc/aeabi_div0.c
)
target_include_directories(vs0_vsh_common_mms_SensMe BEFORE PRIVATE
	"${PSP2_SRC}/vsh/paf/include"
	"${PSP2_SRC}/vsh/paf"
)
target_compile_definitions(vs0_vsh_common_mms_SensMe PRIVATE PSP2_STRIP_UNUSED)
target_link_options(vs0_vsh_common_mms_SensMe PRIVATE -Wl,--gc-sections)
set_source_files_properties(
	sensme_id3.cpp
	sensme_mp4.cpp
	sensme_wma.cpp
	sensme_classify.cpp
	sensme_smfmf.cpp
	PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=0
)
