enable_language(CXX)
set(MODULE_IMPORT_NAMES
	vsh/paf/fw/3.650.011-CEX.exports.yml
	vsh/app/common/src/dbutil/exports.yml
	vsh/app/common/src/sqlite/exports.yml
	vsh/app/common/src/mms/SensMe/exports.yml
)
psp2_module(vs0_vsh_common_mms_Mp3Promoter KIND user COMPILER snc SOURCES
	id3_parser.cpp
	mp3_promoter.cpp
	../music_heap.cpp
	../music_file_info.cpp
	../music_db_writer.cpp
	../buffered_file_reader.cpp
	../music_module_loader.cpp
	../sensme_client.cpp
	../text_encoding.cpp
	../../../../../../../sys/sdk/target/src/libsnc/i64ops.c
	../../../../../../../sys/sdk/target/src/libsnc/i32ops.c
	../../../../../../../sys/sdk/target/src/libsnc/unwind_pr0.c
	../../../../../../../sys/sdk/target/src/libsnc/unwind_pr1.c
	../../../../../../../sys/sdk/target/src/libsnc/aeabi_div0.c
)
target_include_directories(vs0_vsh_common_mms_Mp3Promoter BEFORE PRIVATE
	"${PSP2_SRC}/vsh/paf/include"
	"${PSP2_SRC}/vsh/paf"
	"${PSP2_SRC}/vsh/app/common/src"
	"${PSP2_SRC}/contrib/sqlite-3.7.6.3"
)
target_compile_definitions(vs0_vsh_common_mms_Mp3Promoter PRIVATE PSP2_STRIP_UNUSED)
target_link_options(vs0_vsh_common_mms_Mp3Promoter PRIVATE -Wl,--gc-sections)
set_source_files_properties(
	../../../../../../../sys/sdk/target/src/libsnc/i64ops.c
	PROPERTIES COMPILE_DEFINITIONS LIBSNC_OMIT_SIGNED_DIVISION
)
set_source_files_properties(
	../../../../../../../sys/sdk/target/src/libsnc/i32ops.c
	PROPERTIES COMPILE_DEFINITIONS LIBSNC_OMIT_MODULO
)
set_source_files_properties(
	../music_module_loader.cpp
	../buffered_file_reader.cpp
	../sensme_client.cpp
	PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=0
)
